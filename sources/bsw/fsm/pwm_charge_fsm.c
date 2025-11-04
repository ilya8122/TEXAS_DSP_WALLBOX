#include "pwm_charge_fsm.h"

#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

#include "bsw/simulator/gpio_simulation.h"
#include "driverlib/debug.h"
#include "driverlib/gpio.h"
#include "bsw/main/task.h"
#include "DSP28x_Project.h"
#include "pwmdrv.h"
#include "portdrv.h"
#include "powermeter.h"
#include "relay_fsm.h"
#include "drv/adcdrv/adcdrv.h"
#include "bsw/sensors/leakage.h"
#include "bsw/fsm/lock_engine_fsm.h"
#include "bsw/errors/interface.h"
#include "drv/leds/led_strip.h"
#include "drv/spiadrv/mfrc522.h"
#include "drv/candrv/cantools_c2000.h"
#include "bsw/Configuration/configuration.h"
#include "bsw/sensors/energy.h"
#include "serial_protocol.h"

#define fmaxf3(a, b, c) fmaxf(a, (fmaxf(b, c)))
#ifndef min
#define min(a,b) (a<b?a:b)
#endif

#define REAL_RATED_POWER min(conf.wallbox_rated_power, conf.meter_power_rating)


PWM_CTRL_FSM_TYPE pwm_ctrl_status = PWM_IDLE;
struct PWM_VOLTAGE pwm_voltage_state;

STATIC bool flag_simplified_control_pilot_mode = false;
STATIC float power_calculated_rpm;      // [Watt]
STATIC float current_calculated_rpm_r;    // [Watt]
STATIC float current_calculated_rpm_s;    // [Watt]
STATIC float current_calculated_rpm_t;    // [Watt]
STATIC float voltage_calculated_rpm;    // [Watt]
STATIC bool led_change_color_for_collaudo();
STATIC void try_to_recover_from_error();


// ------------------ OCPP ---------------

// quando arriva un comando di stop transaction da OCPP,
// lo eseguo nella macchina a stati e rimetto a null la variabile di controllo
enum {
    OCPP_NULL,
    OCPP_STOP,
    OCPP_LOCK,
    OCPP_UNLOCK
} OCPP_command = OCPP_NULL;
// ---------------------------------------


enum {
    CHARGE_ENABLED,
    CHARGE_PAUSED,
    CHARGE_DISABLED
} flag_recharge_enabled = CHARGE_DISABLED;

STATIC volatile bool flag_pwm_fsm_can_start = false;
STATIC bool duty_cycle_just_changed=false;

/**
 * flag for reset factory default acknowledged from MC
 */
volatile bool flag_wait_ack_reset_factory_default = false;

//!< pwm sampling period
#define PWM_DIGITAL_FILTER_VALUE    70

#define PWM_THRESHOLD 1.25 // threshold for voltage recognitions
#define decrementa(x) x = (x==0?0:x-1)
#define AGGIORNA_COUNTERS(volt, a,b,c,d) \
        pwm_voltage_state.counter_pwm_value.counter_ ## volt++; \
        decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## a); \
        decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## b); \
        decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## c); \
        decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## d)

STATIC void poll_calculate_drawing_power_to_vehicle();
STATIC bool is_vehicle_drawing_current();
STATIC bool vehicle_drawing_too_much_current_or_low_voltage(bool, bool);
STATIC bool vehicle_singlephase_drawing_too_much_current();
STATIC bool waiting_for_action_to_be_completed();
STATIC bool PWM_percentage (bool);
STATIC bool has_available_power_or_low_voltage();
STATIC inline void check_over_current();



bool change_OCPP_command(int command){

    bool result = 0;

    if ( OCPP_command == OCPP_NULL){
        switch ( command ){
            case 1:
                OCPP_command = OCPP_STOP;
                result = 1;
                break;
            case 2:
                if (( pwm_ctrl_status == PWM_B1 ) || ( pwm_ctrl_status == PWM_B2 )
                        || ( pwm_ctrl_status == PWM_C1 ))
                {
                    OCPP_command = OCPP_LOCK;
                    result = 1;
                }
                break;
            case 3:
                if (( pwm_ctrl_status == PWM_B1 ) || ( pwm_ctrl_status == PWM_B2 ))
                {
                    OCPP_command = OCPP_UNLOCK;
                    result = 1;
                }
                break;
        }
    }
    return (result);
}

/*
 *  -------------- OCPP -----------------
 * ricevo i comandi specifici da OCPP ed eseguo tutte le operazioni necessarie
 * poi resetto la variabile di controllo e restituisco ok/not ok
 * */
void execute_STOP_OCPP( void ){

    // sullo stop devo:
    // - disabilitare la carica
    // - aprire il lock
    // - fare logout dell'user
    // - chiamare la start scanning (nel caso non sia la versione che legge sempre rfid)
    // - mandare a microchip active = nobody
    // - fare reset del timer

    // - ogni stato poi deciderà dove deve tornare (da C2 va in C1, da B2 va in B1, da A2 va in A1)


    flag_recharge_enabled = CHARGE_DISABLED;                // disabilito la carica

    cmd_open_lock();
    cmd_open_relay(0); // Seq. 2.2 unplug


    logout_and_start_scanning_new_rfid();                   // start scanning
    if ( can_send_uid.state == 0 ){                         //mando active user NOBODY
        can_send_uid.send_UID.size = 0;
        memset((void*)&(can_send_uid.send_UID.uidbyte), 0, 10);
        can_send_uid.message = QT_DSP_ACTIVE_USER;
        can_send_uid.state = 1;
    }
    uint16_t wallbox_state=0;
    uint32_t worktime=0;
    get_worktime_wallbox_state(&wallbox_state, &worktime, 1);// resetto il worktime

    OCPP_command = OCPP_NULL;
}

void execute_LOCK_OCPP( void ){

    cmd_close_lock();
    OCPP_command = OCPP_NULL;
}

void execute_UNLOCK_OCPP( void ){

    cmd_open_lock();
    OCPP_command = OCPP_NULL;
}
/**
 * Reset alarm and restore normal condition:
 * ritorno in stato A1 solo se:
 * - viene tolto il cavo
 * - viene premuto il tasto di stop per x secondi
 * - viene ricevuto comando 3014 da cloud/web
 *
 * @return:
 *  true  - OK
 *  false - wrong condition (non correct state)
 */
bool reset_alarms_restore_to_normal_condition() {
    if ((pwm_ctrl_status == PWM_E) || (pwm_ctrl_status == PWM_F)) {
        // if (pwm_voltage_state.current_state.state_0V)
        {
            // EPwm2Regs.CMPB = PWM_1KHZ;
            // SysCtl_resetDevice(); don't reset straight away, use flag (bug #240)

           // reset_dsp();

            can_reset_dsp();

            return true;
        }
    }
    return false;
}

bool get_flag_simplified_control_pilot_mode() {
    return flag_simplified_control_pilot_mode;
}

bool pwm_is_waiting_rfid_card() {
    return (pwm_ctrl_status == PWM_A1_WAITING_RFID_CARD) || (pwm_ctrl_status == PWM_IDLE);
}

void pwm_voltage_fsm_init(void)
{
    pwm_voltage_state.current_state = state_0V;
    pwm_voltage_state.current_state_integrity = state_Ok;

    pwm_voltage_state.counter_pwm_value = (struct COUNTER_PWM){0};
    pwm_voltage_state.counter_pwm_value_integrity = (struct COUNTER_PWM_INTEGRITY){0};
}

/**
 * per quei valori di tensione nelle zone indefinite, cioè a metà tra
 * soglie definite dalla normativa: 0,3,6,9,12 volt):
 *   aumento il contatore relativo alla tensione appena superiore
 *   o appena inferiore alla tensione attuale (trigger di shmitt)
 */
#define AGGIORNA_PRECEDENTE_COUNTERS(piualto, piubasso, b,c,d) \
    if (pwm_voltage_state.current_state >= state_ ## piualto) { \
        pwm_voltage_state.counter_pwm_value.counter_ ## piualto++; \
        decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## piubasso); \
    } else { \
        pwm_voltage_state.counter_pwm_value.counter_ ## piubasso++; \
        decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## piualto); \
    } \
    decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## b); \
    decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## c); \
    decrementa(pwm_voltage_state.counter_pwm_value.counter_ ## d)


void pwm_voltage_fsm(void)
{

    // Aggiorna counters
    // if (V_pos_pwm  > 12.0 + PWM_THRESHOLD) {
    if (V_pos_pwm  > 15.0) {
        // maggiore 15 volt => errore!
    } else if (V_pos_pwm > 12.0 - PWM_THRESHOLD) {
        // 11-13 volt => 12V
        AGGIORNA_COUNTERS(12V, 0V, 3V, 6V, 0V);
    } else if (V_pos_pwm > 9.0 + PWM_THRESHOLD) {
        // 10-11 volt => trigger schmitt
        AGGIORNA_PRECEDENTE_COUNTERS(
                12V, 9V,
                0V, 3V, 6V // da decrementare
                );
    } else if (V_pos_pwm > 9.0 - PWM_THRESHOLD) {
        // 8-10 volt => 9V
        AGGIORNA_COUNTERS(9V, 0V, 3V, 6V, 12V);
    } else if (V_pos_pwm > 6.0 + PWM_THRESHOLD) {
        // 7-8 volt => trigger schmitt
        AGGIORNA_PRECEDENTE_COUNTERS(
                9V, 6V,
                0V, 3V, 12V // da decrementare
                );
    } else if (V_pos_pwm > 6.0 - PWM_THRESHOLD) {
        // 5-7 volt => 6V
        AGGIORNA_COUNTERS(6V, 0V, 3V, 9V, 12V);
    } else if (V_pos_pwm > 3.0 + PWM_THRESHOLD) {
        // 4-5 volt => trigger schmitt
        AGGIORNA_PRECEDENTE_COUNTERS(
                6V, 3V,
                0V, 9V, 12V // da decrementare
                );
    } else if (V_pos_pwm > 3.0 - PWM_THRESHOLD) {
        // 2-4 volt => 3V
        AGGIORNA_COUNTERS(3V, 0V, 6V, 9V, 12V);
    } else if (V_pos_pwm >= 0.0 + PWM_THRESHOLD) {
        // 1-2 volt => trigger schmitt
        AGGIORNA_PRECEDENTE_COUNTERS(
                3V, 0V,
                6V, 9V, 12V // da decrementare
                );
    } else {
        // minore 1 volt => 0V
        AGGIORNA_COUNTERS(0V, 3V, 6V, 9V, 12V);
    }


    // APPLY COUNTER DECISION
    if (pwm_voltage_state.counter_pwm_value.counter_0V
            >= PWM_DIGITAL_FILTER_VALUE)
    {
        pwm_voltage_state.current_state = state_0V;
        pwm_voltage_state.counter_pwm_value = (struct COUNTER_PWM){0};
    }
    if (pwm_voltage_state.counter_pwm_value.counter_3V
            >= (PWM_DIGITAL_FILTER_VALUE*5))
    {
        pwm_voltage_state.current_state = state_3V;
        pwm_voltage_state.counter_pwm_value = (struct COUNTER_PWM){0};
    }
    if (pwm_voltage_state.counter_pwm_value.counter_6V
            >= PWM_DIGITAL_FILTER_VALUE)
    {
        pwm_voltage_state.current_state = state_6V;
        pwm_voltage_state.counter_pwm_value = (struct COUNTER_PWM){0};
    }
    if (pwm_voltage_state.counter_pwm_value.counter_9V >= (PWM_DIGITAL_FILTER_VALUE/2))
    {
        pwm_voltage_state.current_state = state_9V;
        pwm_voltage_state.counter_pwm_value = (struct COUNTER_PWM){0};
    }
    if (pwm_voltage_state.counter_pwm_value.counter_12V >= PWM_DIGITAL_FILTER_VALUE) {
        pwm_voltage_state.current_state = state_12V;
        pwm_voltage_state.counter_pwm_value = (struct COUNTER_PWM){0};
    }


    if (V_pos_pwm < 1.0) {
        // Bug #206
        if (V_neg_pwm > 11.0) {
            pwm_voltage_state.counter_pwm_value_integrity.counter_Neg++;

            if (pwm_voltage_state.counter_pwm_value_integrity.counter_Neg >= PWM_DIGITAL_FILTER_VALUE * 20)
            {
                pwm_voltage_state.current_state_integrity = state_Neg;
                pwm_voltage_state.counter_pwm_value_integrity = (struct COUNTER_PWM_INTEGRITY){0};
            }
        } else {
            pwm_voltage_state.counter_pwm_value_integrity.counter_Neg = 0;
        }

        // Bug #101 Quando pwm in cto.cto. --> Vneg = Vpos = 0V --> Errore --> in stato E
        if (V_neg_pwm < 1.0) {
            pwm_voltage_state.counter_pwm_value_integrity.counter_Invalid++;

            if (pwm_voltage_state.counter_pwm_value_integrity.counter_Invalid == PWM_DIGITAL_FILTER_VALUE * 20) {
                pwm_voltage_state.current_state_integrity = state_Invalid;
                pwm_voltage_state.counter_pwm_value_integrity = (struct COUNTER_PWM_INTEGRITY){0};
            }
        } else {
            pwm_voltage_state.counter_pwm_value_integrity.counter_Invalid = 0;
        }
    } else {
        pwm_voltage_state.current_state_integrity = state_Ok;
        pwm_voltage_state.counter_pwm_value_integrity = (struct COUNTER_PWM_INTEGRITY){0};
    }
}

#ifndef DEBUG
#pragma CODE_SECTION(pwm_charge_fsm, "ramfuncs");
#endif
void pwm_charge_fsm(void)
{
    Uint16 entry = 0;
    PWM_CTRL_FSM_TYPE state_new = pwm_ctrl_status;
    static PWM_CTRL_FSM_TYPE tmp_previous_state = PWM_INVALID;
    static PWM_CTRL_FSM_TYPE previous_state = PWM_INVALID;
    static Uint16 state_persistency_ms = 0;
    static Uint16 substate_persistency_ms = 0;

//    GpioDataRegs.GPASET.bit.GPIO14 = 1;

    //!< calculate current drawing power
    poll_calculate_drawing_power_to_vehicle();

    //!< calculate current drawing power
    poll_calculate_energy_per_user(pwm_ctrl_status, power_calculated_rpm);

    userstop_button_fsm();

    /**
     * Bug #194
     * Il motorino si chiude successivamente all' attivazione dei rele'
     */
    if (waiting_for_action_to_be_completed()) {
        return;
    }

    if (pwm_ctrl_status != tmp_previous_state)
    {
        entry = 1;
        previous_state = tmp_previous_state;
        tmp_previous_state = pwm_ctrl_status;
        send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
        emit_error(INFO_CHANGE_PWM_STATE, pwm_ctrl_status);
        state_persistency_ms = 0;
    } else {
        state_persistency_ms++;

        // #194
//        if ((waiting_for_action_to_be_completed()) /*|| (state_persistency_ms<10)*/) {
////            GpioDataRegs.GPACLEAR.bit.GPIO14 = 1;
//            return;
//        }
    }

    if (pwm_ctrl_status != PWM_IDLE) {
        check_over_current(); // eventually emit error inside

        if ((pwm_ctrl_status != PWM_E) && (pwm_ctrl_status != PWM_F)) {
            if (check_errors()) {
                if (get_global_severity() == SEVERITY_ERROR) {

                    entry = 1;
                    tmp_previous_state = pwm_ctrl_status;
                    pwm_ctrl_status = PWM_E;
                    state_new = pwm_ctrl_status;
                    send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
                    emit_error(INFO_CHANGE_PWM_STATE, pwm_ctrl_status);
                    state_persistency_ms = 0;




                } else {
                   // state_new = PWM_F;

                    entry = 1;
                    tmp_previous_state = pwm_ctrl_status;
                    pwm_ctrl_status = PWM_F;
                    state_new = pwm_ctrl_status;
                    send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
                    emit_error(INFO_CHANGE_PWM_STATE, pwm_ctrl_status);
                    state_persistency_ms = 0;



                }
            }
            if (pwm_voltage_state.current_state_integrity == state_Invalid) { // pos=neg=0
                emit_error(ERROR_PWM_VOLTAGE_WRONG_STATE, 1);
                //state_new = PWM_E;

                entry = 1;
                tmp_previous_state = pwm_ctrl_status;
                pwm_ctrl_status = PWM_E;
                state_new = pwm_ctrl_status;
                send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
                emit_error(INFO_CHANGE_PWM_STATE, pwm_ctrl_status);
                state_persistency_ms = 0;
            }
            if (pwm_voltage_state.current_state_integrity == state_Neg) { // pos=0,neg=12
                emit_error(ERROR_PWM_VOLTAGE_WRONG_STATE, 2);
               // state_new = PWM_F;

                entry = 1;
                tmp_previous_state = pwm_ctrl_status;
                pwm_ctrl_status = PWM_F;
                state_new = pwm_ctrl_status;
                send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
                emit_error(INFO_CHANGE_PWM_STATE, pwm_ctrl_status);
                state_persistency_ms = 0;
            }
        }

        if((flag_recharge_enabled != CHARGE_DISABLED) && (pwm_ctrl_status >= PWM_B1) && (pwm_ctrl_status <= PWM_C1)) { // B1 B2 C1
            if(adc_discrete_read.cable_capacity == CAVO_DA_APERTO) {
                emit_error(ERROR_CAPACITY_CABLE_MISMATCH);              // Feature #72
            }
        }
    }

    switch (pwm_ctrl_status)
    {

    case PWM_IDLE:    //
        if (entry)
        {
            EPwm2Regs.CMPB = PWM_1KHZ;
            cmd_open_relay(0); // SWREQ001: start with relays opened
            start_leakage_test(); //!< perform test for leakage component
            led_set_color(QT_LED_YELLOW, INTENSITY_HIGH, NO_BLINK);

            // send to microchip the system info to forward to cloud

#ifdef COMM_UART
 //           serial_mqtt_emit_system_info();
#endif
            // CANTOOLS_VOLTAGE_DISCRETE_STATES_TX_MAILBOX periodic -
            can_datastore.dsp_async.dsp_async_message = QT_DSP_INFO;
            can_datastore.dsp_async.dsp_meter_power_rating = (uint16_t)conf.meter_power_rating;
            can_datastore.dsp_async.dsp_wallbox_rated_power = (uint16_t)conf.wallbox_rated_power;
            can_datastore.dsp_async.dsp_async_counter++;
            send_asynchronous_mailbox(CANTOOLS_DSP_ASYNC_TX_MAILBOX);

        }

        if ((relay_status == STATUS_RELAY_OPENED) && (state_persistency_ms > 500))
        { // SWREQ001
            state_new = PWM_A1_WAITING_RFID_CARD;
        }

        break;

    case PWM_A1_SWIPING_RFID_CARD:    // WAIT CARD RFID
        if (entry)
        {
            led_set_color(QT_LED_GREEN, INTENSITY_HIGH, FAST_BLINK); // 21/02/2023 RICHIESTA GIUSEPPE LUCE VERDE LAMPEGGIANTE (e non GIALLA)
            substate_persistency_ms = 0;
        }

        // change state after 1 sec that swipped new card or timeout
        // with a flashing led light response
        if (state_persistency_ms > conf.rfid_swipe_validity_timeout) {
            state_new = PWM_A1_WAITING_RFID_CARD;
        } else if (get_rfid_card_swipe_status() == SWIPE_STOPPED_LAST_OK) { // new card swiped just validated and added to store!
            led_set_color_for(QT_LED_GREEN, INTENSITY_HIGH, FAST_BLINK, 1000);
            substate_persistency_ms = 1000; // wait 1sec before change state
        } else if (get_rfid_card_swipe_status() == SWIPE_STOPPED_LAST_FAIL) { // new card swiped invalid: // already in DB or invalid
            led_set_color_for(QT_LED_RED, INTENSITY_HIGH, FAST_BLINK, 1000);
            substate_persistency_ms = 1000; // wait 1sec before change state
        }

        if (substate_persistency_ms > 0) {
            if (--substate_persistency_ms == 0) {
                state_new = PWM_A1_WAITING_RFID_CARD;
            }
        }

        break;

    case PWM_A1_WAITING_RFID_CARD:    // WAIT CARD RFID
        if (entry)
        {
            stop_swipe_new_card();
            EPwm2Regs.CMPB = PWM_1KHZ;
            cmd_open_lock(); //
            cmd_open_relay(0); // SWREQ001: start with relays opened

            led_set_color(QT_LED_GREEN, INTENSITY_HIGH, NO_BLINK);

            if (!valid_rfid_read()) { // go straight to A1 when loggedin from microchip at startup
                logout_and_start_scanning_new_rfid(); // invalidate present rfid card

                //mando active user NOBODY e resetto il worktime
                 if ( can_send_uid.state == 0 ){
                     can_send_uid.send_UID.size = 0;
                     memset((void*)&(can_send_uid.send_UID.uidbyte), 0, 10);
                     can_send_uid.message = QT_DSP_ACTIVE_USER;
                     can_send_uid.state = 1;
                 }
                 uint16_t wallbox_state=0;
                 uint32_t worktime=0;
                 get_worktime_wallbox_state(&wallbox_state, &worktime, 1);
            }
            flag_recharge_enabled = CHARGE_DISABLED;
            flag_simplified_control_pilot_mode = false;
        }

        led_change_color_for_collaudo();

        /**
         * check if a reset factory default is requested
         * by pressing button during login (with persistence)
         *
        if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_VERYLONG_PRESS)) {
            state_new = PWM_A1_RESETTING_FACTORY_DEFAULT;
        }

         */

        if (get_rfid_card_swipe_status() == SWIPE_IS_RUNNING) {
            state_new = PWM_A1_SWIPING_RFID_CARD;
        }
        if (get_rfid_card_swipe_status() == SWIPE_INVALID_CARD) {
            stop_swipe_new_card();
            led_set_color_for(QT_LED_RED, INTENSITY_HIGH, FAST_BLINK, 1000);
        }

        // if ((previous_state != PWM_A1_SWIPING_RFID_CARD) || (state_persistency_ms > 2000)) { // delay passing to A1 if coming from swipe
            if (valid_rfid_read() || (conf.has_rfid_reader==false)) {
                state_new = PWM_A1;
            }
        // }
        break;

    case PWM_A1_RESETTING_FACTORY_DEFAULT:
        /**
         * when reset factory default if requested then
         * 1) send info_reset_factory_default then
         * 2) wait for acknowledge from MC, and
         * 3) when acknowledged switch led (blink) red and
         * 4) wait for button to be released and
         * 5) reset the board (watchdog reset)
         *
         */
        if (entry)
        {
            led_set_color(QT_LED_RED, INTENSITY_HIGH, FAST_BLINK);
            emit_error(INFO_RESET_FACTORY_DEFAULT);
        }

        if (
                (state_persistency_ms > 1000) &&                                 // let led blink for at least 1 sec
                (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_RELEASED)) &&   // button released
                (flag_wait_ack_reset_factory_default)) {                        // received ack via serial line
                    // reset the board!
                    SysCtl_resetDevice(); // device is rebooting...
        }

        if (state_persistency_ms > 10000) { // abort reset after 10 sec (error condition!)
            // reset the board!
            SysCtl_resetDevice(); // device is rebooting...
        }

        break;

    case PWM_A1:    // RFID Acknowlegded
        if (entry)
        {

             uint16_t wallbox_state=0;
             uint32_t worktime=0;
             get_worktime_wallbox_state(&wallbox_state, &worktime, 1);

            //start with charge pause if flag charge_paused_at_startup is true.
            flag_recharge_enabled = conf.charge_paused_at_startup ? CHARGE_PAUSED : CHARGE_ENABLED;
            reset_global_errors(true);
            EPwm2Regs.CMPB = PWM_1KHZ;
            cmd_open_lock(); //

            if ( can_send_uid.state == 0 ){
                can_send_uid.message = QT_DSP_ACTIVE_USER;
                can_send_uid.state = 1;
            }
        }

        if (!led_change_color_for_collaudo()) {                         // questo deve essere chiamato fuori da entry per cambiare colore in collaudo
            if (state_persistency_ms > 4000)                            // dopo 4 secondi voglio verde fisso .. attenzione che state_persistency_ms overlappa
                led_set_color(QT_LED_GREEN, INTENSITY_HIGH, NO_BLINK);
            else if (entry)                                             // se sono in ingresso allo stato blinko 4 secondi
                led_set_color(QT_LED_GREEN, INTENSITY_HIGH, FAST_BLINK);
        }

        if ((state_persistency_ms > conf.rfid_validity_timeout) && (conf.has_rfid_reader==true)) {
        //if ((state_persistency_ms > conf.rfid_validity_timeout)){

            state_new = PWM_A1_WAITING_RFID_CARD;
            logout_and_start_scanning_new_rfid();


           //mando active user NOBODY e resetto il worktime

            if ( can_send_uid.state == 0 ){
                can_send_uid.send_UID.size = 0;
                memset((void*)&(can_send_uid.send_UID.uidbyte), 0, 10);
                can_send_uid.message = QT_DSP_ACTIVE_USER;
                can_send_uid.state = 1;
            }
            uint16_t wallbox_state=0;
            uint32_t worktime=0;
            get_worktime_wallbox_state(&wallbox_state, &worktime, 1);
        }

        /**
         * check if a reset factory default is requested
         * by pressing button during login (with persistence)
         */
        if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_VERYLONG_PRESS)) {
            state_new = PWM_A1_RESETTING_FACTORY_DEFAULT;
        }

        // ****************** normal transitions *********************

        if (pwm_voltage_state.current_state == state_9V)
        {
            cmd_close_lock();
            state_new = PWM_B1;
        }
        else if (pwm_voltage_state.current_state == state_6V)
        {
            cmd_close_lock();
            state_new = PWM_C1; // Simplified Control Pilot Mode
            flag_simplified_control_pilot_mode = true;
        }
        else if (pwm_voltage_state.current_state == state_3V)
        {
            state_new = PWM_D1;
        }

        // ********************** OCPP TRANSITION ********************
        // se disconnettono il cavo lato macchina, e ricevo uno STOP OCPP, lo eseguo
        if ( OCPP_command == OCPP_STOP ){
            execute_STOP_OCPP();
        }

        break;

    case PWM_A2:    // Only comes from B2 or C2 states
        if (entry)
        {
            cmd_open_lock();
            break;
        }
//        if(relays_safely_closed) {
////            cmd_open_relay(0);
//            break;
//        }

        if(GetLockEngine_fsm() == FSM_LOCK_ENGINE_OPENED)
        {
            led_set_color(QT_LED_GREEN, INTENSITY_HIGH, BLINK);
        }
        else
        {
            led_set_color(QT_LED_BLUE, INTENSITY_HIGH, NO_BLINK);
        }

        if (state_persistency_ms > conf.rfid_validity_timeout) {
            state_new = PWM_A1_WAITING_RFID_CARD;
            logout_and_start_scanning_new_rfid();
        }

        if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_SHORT_PRESS)) {
            state_new = PWM_A1_WAITING_RFID_CARD;
        }

        // ****************** normal transitions *********************

        if (pwm_voltage_state.current_state == state_9V)
        {
            cmd_close_lock();
            state_new = PWM_B2;
        }
        else if (pwm_voltage_state.current_state == state_6V)
        {
            if (flag_simplified_control_pilot_mode) {
                cmd_close_lock();
                state_new = PWM_C2;
            } else {
                emit_error(ERROR_INVALID_TRANSITION, 1 /* TRANSITIONERROR_A2_C2 */);
                state_new = PWM_F; //!< invalid transition (see specifics)
            }
        }
        else if (pwm_voltage_state.current_state == state_3V)
        {
            // cmd_close_lock();
            state_new = PWM_D2;
        }

        // ********************** OCPP TRANSITION ********************

        if ( OCPP_command == OCPP_STOP){
            execute_STOP_OCPP();
            state_new = PWM_A1_WAITING_RFID_CARD;
        }

        break;

    case PWM_B1:
        if (entry)
        {

            EPwm2Regs.CMPB = PWM_1KHZ;
            start_leakage_test(); //!< perform test for leakage component


            if (/* vengo da A1 */ previous_state == PWM_A1) {
                //cmd_close_lock();
            } else {
                //cmd_open_lock();
            }
            break;
        }

        led_set_color(QT_LED_BLUE, INTENSITY_HIGH, NO_BLINK);

        if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_SHORT_PRESS)) //!< when press emergency button stay in B1 until cable unplugged (B1=>A1)
        {
            /**
             * avoid B1 => pressed-button => car-start-6volt => B2
             *      note: better to advise user that when pressed button he MUST unplug cable
             *            for example using led blinking
             * prefer B1 => pressed-button => wait-cable-unplug => A1
             */
            flag_recharge_enabled = CHARGE_DISABLED;
        }

        // Seq 3.1: if available power
        if (has_available_power_or_low_voltage() && (flag_recharge_enabled == CHARGE_ENABLED)) {
            state_new = PWM_B2;
        }

        // ****************** normal transitions *********************

        if (pwm_voltage_state.current_state == state_12V)
        {
            state_new = (flag_recharge_enabled != CHARGE_DISABLED) ? PWM_A1 : PWM_A1_WAITING_RFID_CARD;
        }
        else if (pwm_voltage_state.current_state == state_6V)
        {
            //!< changing from B1 -> Cx is not admitted!
            emit_error(ERROR_INVALID_TRANSITION, 2 /* TRANSITIONERROR_B1_C2 */);
            state_new = PWM_F; //!< invalid transition (see specifics)
        }
        else if (pwm_voltage_state.current_state == state_3V)
        {
            state_new = PWM_D1;
        }




        // ********************** OCPP TRANSITION/ COMMANDS ********************
        if ( OCPP_command == OCPP_LOCK){
            execute_LOCK_OCPP();
        }
        if ( OCPP_command == OCPP_UNLOCK){
            execute_UNLOCK_OCPP();
        }
        // se disconnettono il cavo lato macchina, e ricevo uno STOP OCPP, lo eseguo
        if ( OCPP_command == OCPP_STOP ){
            execute_STOP_OCPP();
        }

        break;

    case PWM_B2:    //
        if (entry)
        {
            led_set_color(QT_LED_BLUE, INTENSITY_HIGH, NO_BLINK);
            // Reset flag here (forget pause command), start&pause makes sense only during charging (C1/C2)
            //  reset only if paused
            if (flag_recharge_enabled == CHARGE_PAUSED) {
                flag_recharge_enabled = conf.charge_paused_at_startup ? CHARGE_PAUSED : CHARGE_ENABLED;
            }
        }
        led_set_color(QT_LED_BLUE, INTENSITY_HIGH, NO_BLINK);
        PWM_percentage(true /* force */);

        // Seq 3.1: if available power
        if ((!has_available_power_or_low_voltage()) || (flag_recharge_enabled == CHARGE_DISABLED)) {
            state_new = PWM_B1;
        }

        // Seq 9.2 If from Seq3.1 wait 3 sec
        if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_SHORT_PRESS)) //!< when press emergency button stay in B1 until cable unplugged (B1=>A1)
        {
#if 1       // Quando premo pulsante
            // metto flag_recharge_enabled=false e aspetto che utente tolga la "pompa" (A1).
            cmd_open_lock();
            flag_recharge_enabled = CHARGE_DISABLED;
            state_new = PWM_B1;
#else
            if ((previous_state != PWM_B1) || (state_persistency_ms > 3000)) { // In case sequence 3.1 will follow sequence 9.2, the EV
                                                                  // supply equipment shall wait at least 3 s: B1 -> B2 -> B1 -> B2 (standby/resume)
                cmd_open_lock();
                flag_recharge_enabled = false;
                state_new = PWM_B1;
            }
#endif
        }

        // ****************** normal transitions *********************

        if (pwm_voltage_state.current_state == state_12V)
        {
            // Seq 2.1 unplug
            state_new = PWM_A2;
        }
        else if (pwm_voltage_state.current_state == state_6V)
        {
            state_new = PWM_C2;
        }
        else if (pwm_voltage_state.current_state == state_3V)
        {
            state_new = PWM_D2;
        }



        // ********************** OCPP TRANSITION/ COMMANDS ********************

        if ( OCPP_command == OCPP_STOP ){
            execute_STOP_OCPP();
            state_new = PWM_B1;
        }

        if ( OCPP_command == OCPP_LOCK ){
            execute_LOCK_OCPP();
        }
        if ( OCPP_command == OCPP_UNLOCK ){
            execute_UNLOCK_OCPP();
        }

        break;

    case PWM_C1:    //
        if (entry)
        {
            EPwm2Regs.CMPB = PWM_1KHZ; // si deve fermare il pwm nello stato alto...
            led_set_color(QT_LED_BLUE, INTENSITY_HIGH, NO_BLINK); // Redmine #187

            if (get_single_alarm_status(ERROR_UNDER_VOLTAGE)) {
                cmd_open_relay(0);
                cmd_open_lock();
            }
        }

        // Seq 10.2 dopo seq 9.1
        if (state_persistency_ms == 6000) {
            if (is_vehicle_drawing_current() || (flag_recharge_enabled == CHARGE_DISABLED)) {
                cmd_open_relay(0);
                emit_error(WARNING_VEHICLE_DONTSTOPCHARGE_AFTERSTOP, 1); // to reset unplug/plug
            }
        }

        // Seq 3.2: if available power and charge enabled (not in pause!)
        if ( (flag_recharge_enabled == CHARGE_ENABLED) && has_available_power_or_low_voltage()) {
            //!< se vengo da C2 aspetto 12 sec
            if ((previous_state != PWM_C2) || state_persistency_ms > 12000) {
                if (!vehicle_drawing_too_much_current_or_low_voltage(false, true /* skip led */ )) {
                    state_new = PWM_C2;
                    break;
                }
            }
        }

        // ****************** normal transitions *********************

        if (pwm_voltage_state.current_state == state_12V)
        {
            if (flag_simplified_control_pilot_mode) {
                state_new = (flag_recharge_enabled != CHARGE_DISABLED) ? PWM_A1 : PWM_A1_WAITING_RFID_CARD;
            } else {
                emit_error(ERROR_INVALID_TRANSITION, 3 /* TRANSITIONERROR_C1_A1 */);
                state_new = PWM_F; //! invalid transition (see specific)
            }
        }
        else if (pwm_voltage_state.current_state == state_9V)
        {
            cmd_open_relay(0); // Seq. 8.2 Open S2
            cmd_open_lock();
            state_new = PWM_B1;
        }
        else if (pwm_voltage_state.current_state == state_3V)
        {
            state_new = PWM_D1;
        }



        // ********************** OCPP TRANSITION/ COMMANDS ********************
        if ( OCPP_command == OCPP_LOCK){
            execute_LOCK_OCPP();
        }


        break;

    case PWM_C2:    //
        if (entry)
        {
            cmd_close_lock(); // no effect if already closed

            //! Bug #59: manca il delay tra la chiusura dell' S2 e la chiusura dei rele' di 100mS
            cmd_close_relay(100/*ms*/); // max 3 sec
            led_set_color(QT_LED_BLUE, INTENSITY_HIGH, NO_BLINK/*BLINK*/);
            break;
        }

        // duty cycle has just been changed (Sequence 6 Current change)
        duty_cycle_just_changed = PWM_percentage(false /* force */);

        if(!relays_safely_closed) {
            break;
        }

        if(power_calculated_rpm > 500.0f) {
            led_set_color(QT_LED_BLUE, INTENSITY_HIGH, BLINK);
        }
        else {
            led_set_color(QT_LED_BLUE, INTENSITY_HIGH, NO_BLINK);
        }

        if (pwm_voltage_state.current_state == state_12V)
        {
            cmd_open_relay(0); // Seq. 2.2 unplug
            state_new = PWM_A2;
        }
        else if (pwm_voltage_state.current_state == state_9V)
        {
            cmd_open_relay(0/*ms*/); // Seq. 8.1 unplug: max 100ms
            state_new = PWM_B2;
        }
        else if (pwm_voltage_state.current_state == state_3V)
        {
            state_new = PWM_D2;
        }
        else
        {


            // ********************** OCPP TRANSITION ********************

            if ( OCPP_command == OCPP_STOP){
                execute_STOP_OCPP();
                state_new = PWM_C1;
            }

            // Seq 9.1: if not available power or charge disabled (or in pause!)
            if (
                    ((!duty_cycle_just_changed) && (!has_available_power_or_low_voltage())) || // Sequence 6 Current change
                    (flag_recharge_enabled != CHARGE_ENABLED)) {
                emit_error(WARNING_VEHICLE_DONTSTOPCHARGE_AFTERSTOP, 2);
                state_new = PWM_C1;
                if(adc_discrete_read.cable_capacity == CAVO_DA_APERTO) {
                    cmd_open_relay(0); // Seq. 2.2 unplug
                    state_new = PWM_A2;
                }
            }

//            if ((!duty_cycle_just_changed) && (vehicle_drawing_too_much_current_or_low_voltage(state_persistency_ms==1, false /* dont skip led */ )))
//            {
//                emit_error(WARNING_VEHICLE_DONTSTOPCHARGE_AFTERSTOP, 3);
//                state_new = PWM_C1;
//                break;
//            }

            if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_SHORT_PRESS)) //!< when press emergency button stay in B1 until cable unplugged (B1=>A1)
            {
                flag_recharge_enabled = CHARGE_DISABLED;
                state_new = PWM_C1;
                break;
            }

            if (get_single_alarm_status(ERROR_UNDER_VOLTAGE)) //!< when press emergency button stay in B1 until cable unplugged (B1=>A1)
            {
                flag_recharge_enabled = CHARGE_DISABLED;
                state_new = PWM_E;
                break;
            }
        }
        break;

    //!< forbid ventilated environment recharge
    case PWM_D1:    //
    case PWM_D2:    //
        emit_error(ERROR_REQ_VENTILATED_D_STATE);
        state_new = PWM_F;
        break;

    // ERROR CONDITION:
    //      state_Invalid => vpos=vneg=0
    //      or SEVERITY_ERROR
    case PWM_E:
        if (entry)
        {
            EPwm2Regs.CMPB = 0;
            cmd_open_lock(); //
            cmd_open_relay(0);
            stop_swipe_new_card(); // ensure not adding new rfid card here
        }

        led_set_color(QT_LED_RED, INTENSITY_HIGH, NO_BLINK);

        flag_recharge_enabled = CHARGE_DISABLED;

        if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_LONG_PRESS)) {
            reset_alarms_restore_to_normal_condition(); // CMPB => 1KHZ on reset
        }

        if (get_global_severity() < SEVERITY_FATAL) { // error persist
            try_to_recover_from_error();
        }
        break;

    case PWM_F:    // EV SUPPLY EQUIPMENT ERROR
        if (entry)
        {
            EPwm2Regs.CMPB = 0;
            cmd_open_lock(); //
            cmd_open_relay(0);
            stop_swipe_new_card(); // ensure not adding new rfid card here
        }

        led_set_color(QT_LED_RED, INTENSITY_HIGH, NO_BLINK);

        flag_recharge_enabled = CHARGE_DISABLED;

        if (is_alarm_param(INFO_USERSTOP_PRESSED, USERSTOP_LONG_PRESS)) {
            reset_alarms_restore_to_normal_condition(); // CMPB => 1KHZ on reset
        }

//        // keep stopped the persistence until restore-to-normal-condition is called
//        if ((EPwm2Regs.CMPB != PWM_1KHZ)) {
//            state_persistency_ms = 0;
//        }
//
//        if (EPwm2Regs.CMPB == PWM_1KHZ) {
//            if (state_persistency_ms > 110) {
//                reset_global_errors();
//
//                //! reset leakage/lock/relay Finite State Machines
//                reset_leakage_fsm();
//                reset_lock_fsm();
//                reset_relay_fsm();
//
//                // reset voltage fsm
//                pwm_voltage_fsm_init();
//
//                state_new = PWM_A1_WAITING_RFID_CARD;
//            }
//        }

        break;

    default:
        break;
    }

//    GpioDataRegs.GPACLEAR.bit.GPIO14 = 1;

    pwm_ctrl_status = state_new;

}
/**
 * return actual active power used by domestic loads
 * it is provided by powermeter
 */
STATIC float get_power_domestic(void)
{
    float power_domestic;
    float check_power;

    /**
     * retrieve MID domestic powermeter
     *
     * Used to limit the power available to charge the vehicle.
     * return zero when such limitation is inhibited by:
     *  1) missing MID device
     *  2) configuration (fixed power) enable_max_rated_power_limit_using_mid is true
     */
    if (conf.has_domestic_powermeter && !conf.enable_fixed_power_inhibit_mid) {
        power_domestic = powermeter_data[PM_ACTIVE_POWER].value + powermeter_data[PM_ACTIVE_POWER_PHASE2].value + powermeter_data[PM_ACTIVE_POWER_PHASE3].value;


        /*powermeter_data[] = {
                                     [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30001, 0.0},
                                     [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0},
                                     [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30005, 0.0},
                                     [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30007, 0.0},
                                     [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30009, 0.0},
                                     [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30011, 0.0},
                                     [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30013, 0.0},
                                     [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30015, 0.0},
                                     [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30017, 0.0},
         * */
        // controlli che il set di dati da power meter sia coerente
        // se coerente fai power_domestic = power_domestic - power_calculated_rpm; quale che sia il valore letto
        //
        check_power = (powermeter_data[PM_VOLTAGE].value * powermeter_data[PM_CURRENT].value ) +
                (powermeter_data[PM_VOLTAGE_PHASE2].value * powermeter_data[PM_CURRENT_PHASE2].value ) +
                (powermeter_data[PM_VOLTAGE_PHASE3].value * powermeter_data[PM_CURRENT_PHASE3].value );

        if ( fabs ( check_power - power_domestic ) < 500 ){
            power_domestic = power_domestic - power_calculated_rpm;
        }
        else
            power_domestic = 0;
    }
    else {
        power_domestic = 0;
    }

    // Domestic power-meter measures the entire power consumption: domestic + self-power-vehicle
    // to return actual domestic consumption it must be subtracted self-power
//    if (power_domestic > power_calculated_rpm) {
//        power_domestic = power_domestic - power_calculated_rpm;
//    } else {
//        power_domestic = 0.0;
//    }


    can_datastore.power_variables.power_domestic = power_domestic; // for debug via canbus

    return power_domestic;
}

/**
 * calculate the maximum current that system can draw.
 *
 * for safety return at least a minimum current minimum_current_available_vehicle
 * present in configuration
 */
STATIC float get_available_current(bool use_domestic_powermeter) {
    float current, available_current;

    if (use_domestic_powermeter) {
        // to do - aggiungere info di potenza massima del contatore
        // potenza disponibile = MINV ( REAL_RATED_POWER, (conf.home_power_total - get_power_domestic()))

        // #define REAL_RATED_POWER min(conf.wallbox_rated_power, conf.meter_power_rating)
        current =  (min ( REAL_RATED_POWER, (conf.home_power_total - get_power_domestic())) ) * INV_MAINS_VOLTAGE;
        //current = (REAL_RATED_POWER - get_power_domestic()) * INV_MAINS_VOLTAGE;
    } else {
        current = REAL_RATED_POWER * INV_MAINS_VOLTAGE;
    }

    can_datastore.power_variables.real_rated_power = REAL_RATED_POWER; // for debug via canbus

    // if suncharger is present use its commanded power (via canbus)
    if(can_datastore.sun_charger_msg.max_available_power != 0xffff) {
        current = min(current, ((float)can_datastore.sun_charger_msg.max_available_power * INV_MAINS_VOLTAGE));
    }

    if (conf.phase_is_triphase) {
        // current = fminf(current, 5000 * INV_MAINS_VOLTAGE);
        current = current / 3;
    }

    /**
     * SWREQ007: limitazione di corrente in base al cavo usato
     */
    current = fminf(current, (int) adc_discrete_read.cable_capacity);

    available_current = fmax(conf.minimum_current_available_vehicle, current);

    can_datastore.power_variables.available_current = available_current; // for debug via canbus

    return available_current;
}

/**
 * ritorna duty cycle PWM
 * mantiene un minimo del 10%
 *
 * SWREQ007: verificare la portata del cavo per limitare l' uscita
 *
 * @return wheter or not pwm has been "just" changed (<5sec since last change)
 *
 * Bug #58: cambiare CMPB al massimo ogni 5 secondi
 *       non ad ogni ciclo. (vedere tabella a.6 sequenza 6 - normativa)
 *
 */
STATIC bool PWM_percentage(bool force)
{
    static Uint16 cmpb = 0;
    static Uint32 persistency = 0;
    Uint16 temp;

    static uint32_t real_rated_power = 0;

    if (real_rated_power != REAL_RATED_POWER) {
        real_rated_power = REAL_RATED_POWER;
        force = true;
    }

    float current = get_available_current(true /* use_domestic_powermeter */);

    /**
     * In simplified mode, la corrente erogata dev'essere <= 10A
     */
    if((flag_simplified_control_pilot_mode) && (current > 10.0f)){
        current = 10.0f;
    }

    /**
     * limitazione di corrente minima:
     *  alla minima corrente di 6 ampere corrisponde
     *  10% duty cycle (minimo duty cycle)
     *
     * 6 x 0.85 / 51 = 0.10
     */
    if (current >= 6.0f)
    {
        temp = __f32toui16r((current * INV_MAX_CURRENT) * PWM_1KHZ);
    }
    else
    {
        temp = __f32toui16r(PWM_1KHZ * 0.10);
    }

    /**
     * limitazione di corrente massima:
     *  85% duty cycle
     */
    temp = min(PWM_1KHZ * 0.85, temp);

    //! return stored value when:
    //! - not on first call,
    //! - when calling state persists (not just changed => state_persistency_ms == 0,1),
    //! - not every 5 seconds
    if (
            (cmpb==0) ||                       // not first run
            (cmpb==PWM_1KHZ) ||                // boh
            (force)) {                          // not B2
        persistency = 0; // start count 5sec for next change
        cmpb = temp;

    } else { // C2
        if (persistency > 10000) {             // keep value for >5 seconds
            // newly changed duty cycle
            if (abs(cmpb-temp) > 10) { // changed "enough"
                persistency = 0; // start count 5sec for next change
                cmpb = temp;
            }
        } else {
            persistency++;
        }
    }

    EPwm2Regs.CMPB = cmpb; // apply calculated duty cycle

    return persistency < 9000;
}

/**
 * return whether or not the system has available power to start
 * charging the vehicle, this is 6 Ampere as for 10% of duty cycle.
 *
 * the threshold is 6A the minimum current considered for recharges vehicle
 */
STATIC bool has_available_power_or_low_voltage()  {
    float current = get_available_current(true /* use_domestic_powermeter */);

    if (get_single_alarm_status(ERROR_UNDER_VOLTAGE)) {
        return false;
    }

    return current >= 6.0f; // conf.minimum_current_available_vehicle;
}

/**
 * blink blue led if vehicle is drawing minimum current
 * (use hysteresis)
 */
#define POWER_DRAWING_HISTERESYS (vehicle_is_drawing_current ? -30 : +30)
STATIC void blink_blue_led(float power_calculated_rpm, bool firstcall) {
    static bool vehicle_is_drawing_current;

    if (firstcall) vehicle_is_drawing_current=false;

    if ((vehicle_is_drawing_current==true) != (power_calculated_rpm > 100 + POWER_DRAWING_HISTERESYS)) {
        vehicle_is_drawing_current = !vehicle_is_drawing_current;
        led_set_color(QT_LED_BLUE, INTENSITY_MEDIUM, vehicle_is_drawing_current ? BLINK : NO_BLINK);
    }
}

/**
 * return the power in watt, current in Ampere, voltage in Volt of current drawing toward vehicle
 */
void get_drawing_power_to_vehicle(float *p_power_calculated_rpm,
                                  float *p_I_R_calculated_rpm,
                                  float *p_I_S_calculated_rpm,
                                  float *p_I_T_calculated_rpm,
                                  float *p_voltage_calculated_rpm) {
    extern float power_calculated_rpm, current_calculated_rpm_r,current_calculated_rpm_s,current_calculated_rpm_t, voltage_calculated_rpm;

    *p_power_calculated_rpm = power_calculated_rpm;
    *p_I_R_calculated_rpm = current_calculated_rpm_r;
    *p_I_S_calculated_rpm = current_calculated_rpm_s;
    *p_I_T_calculated_rpm = current_calculated_rpm_t;
    *p_voltage_calculated_rpm = voltage_calculated_rpm;
}

/**
 * @brief
 *  calculate quantities to measure the drawing power toward vehicle
 */
STATIC void poll_calculate_drawing_power_to_vehicle() {
    /**
     * potenza = somma ( tensione rpm x corrent rpm ) per le 3 fasi.
     */
    current_calculated_rpm_r = adc_rms_read.byname.out_acs_dsp ;
    current_calculated_rpm_s = adc_rms_read.byname.out_acs_dsp_s ;
    current_calculated_rpm_t =  adc_rms_read.byname.out_acs_dsp_t;

    power_calculated_rpm = adc_rms_read.byname.mains_rd_dsp * (current_calculated_rpm_r + current_calculated_rpm_s + current_calculated_rpm_t );

    voltage_calculated_rpm = adc_rms_read.byname.mains_rd_dsp;

    can_datastore.power_variables.power_calculated_rpm = power_calculated_rpm; // for debug via canbus
}


/**
 * get wallbox state and worktime for microchip
 * called from pwm polling task
 */
void get_worktime_wallbox_state(uint16_t *p_wallbox_state, uint32_t *p_worktime, uint16_t reset) {
    typedef enum {
        wallbox_state_ready=0,
        wallbox_state_connected=1,
        wallbox_state_charging=2,
        wallbox_state_locked=3,
        wallbox_state_error=4,
        wallbox_state_charging_pause=5,
    } wallbox_state_t;

    static wallbox_state_t wallbox_state = wallbox_state_ready;
    static uint32_t worktime = 0; //!< time from when user is logged in (seconds)
    wallbox_state_t next_wallbox_state;
    static uint32_t PAUSED_worktime = 0; //!< time from when user is logged in (seconds)

    if ( reset == 1 ){
        worktime = 0;
        PAUSED_worktime = 0; // quando termina la transaction resetto questo valore
    }
    else
    {
        // Calculate next wallbox state
        if ((pwm_ctrl_status == PWM_E) || (pwm_ctrl_status == PWM_F)) {
            next_wallbox_state = wallbox_state_error;
            PAUSED_worktime = 0;
        } else if (flag_recharge_enabled == CHARGE_DISABLED) { // when WB stopped => state disabled
            next_wallbox_state = wallbox_state_ready;
            PAUSED_worktime = 0;                                // reset della variabile di appoggio PAUSED_worktime quando sono in charge disabled
        } else {
            if ((pwm_ctrl_status == PWM_C1) || (pwm_ctrl_status == PWM_C2)) {
                next_wallbox_state = (flag_recharge_enabled == CHARGE_PAUSED) ? wallbox_state_charging_pause : wallbox_state_charging;
            } else if ((pwm_ctrl_status == PWM_B1) || (pwm_ctrl_status == PWM_B2)) {
                // cable inserted and user enabled
                // era valid_rfid_read()
                next_wallbox_state = wallbox_state_connected;
            } else if (false) { // user management todo
                // Colonnina prenotata per un utente (che deve arrivare)
                next_wallbox_state = wallbox_state_locked;
            } else {
                next_wallbox_state = wallbox_state_ready;
            }
        }

    //    state_change = (next_wallbox_state != wallbox_state);
    //    wallbox_state = next_wallbox_state;
//
//        if ((next_wallbox_state == wallbox_state_connected) || (next_wallbox_state == wallbox_state_charging)) {
//            if ((wallbox_state != wallbox_state_connected) && (wallbox_state != wallbox_state_charging)) {

        //  03/03/2023 Pavel asks for worktime to run only if state charging
        if ( (next_wallbox_state == wallbox_state_charging)) {
            if ((wallbox_state != wallbox_state_charging)) {
               // worktime = 0; // reset if entering login/charging state

                worktime = PAUSED_worktime;     // parto da PAUSED_worktime. 0 se partivo da CHARGE_DISABLED, altrimenti rimane al valore precedente
            }
            else {
                worktime += conf.polling_period_realtime_mqtt_data; // telemetry polling period
            }
        }

        PAUSED_worktime = worktime;

        wallbox_state = next_wallbox_state;

        *p_wallbox_state = next_wallbox_state;
        *p_worktime = worktime;
    }
}

/**
 * Check vehicle is drawing current
 *
 * power loading vehicle is provided by on-board sensors by calculating irpm x vrpm
 * (the vehicle powermeter value is used only for accounting activity.)
 *
 */
STATIC bool is_vehicle_drawing_current()
{
    return power_calculated_rpm > conf.minimum_available_power;
}

/**
 * Check if current loading the vehicle > current/power available
 *
 * power loading vehicle is provided by on-board sensors by calculating irpm x vrpm
 * (the vehicle powermeter value is used only for accounting activity.)
 *
 * return true even when under voltage condition (i.e. when power is shutting down...)
 *
 */
STATIC bool vehicle_drawing_too_much_current_or_low_voltage(bool firstcall, bool skip_led)
{
    bool check = false;
    static Uint16 counter_check;

    if (!skip_led) {
        blink_blue_led(power_calculated_rpm, firstcall);
    }

    if (get_single_alarm_status(ERROR_UNDER_VOLTAGE)) {
        return true;
    }

    // available power, 30watt minimum power
    // float available_power = fmaxf(conf.minimum_available_power /* 70w */, REAL_RATED_POWER - get_power_domestic());

    // to do - aggiungere info di potenza massima del contatore
    // potenza disponibile = MINV ( REAL_RATED_POWER, (totale - power carichi domestici))


    float available_power = min ( REAL_RATED_POWER, (conf.home_power_total - get_power_domestic())) ;

   // float available_power = REAL_RATED_POWER - get_power_domestic();

    //!< se la potenza usata dal veicolo supera la potenza disponibile +10%
    //!< genero un allarme (se persiste)
    if (power_calculated_rpm > available_power * 1.1)
    {
        counter_check++;
    }
    else
    {
        counter_check = 0;
    }

    if (counter_check > 100)
    {
        check = true;
        counter_check--;
    }
    return check;
}

/**
 * Check if single phase draw too much current
 *
 * power loading vehicle is provided by on-board sensors by calculating irpm x vrpm
 * (the vehicle powermeter value is used only for accounting activity.)
 *
 */
STATIC bool vehicle_singlephase_drawing_too_much_current()
{
    bool check = false;
    static Uint16 counter_check;

    float available_current = get_available_current(false /* use_domestic_powermeter */);
    float current = fmaxf3(adc_rms_read.byname.out_acs_dsp, adc_rms_read.byname.out_acs_dsp_s, adc_rms_read.byname.out_acs_dsp_t);

    if (current > (available_current * (1.1F))) {
        counter_check++;
    }
    else
    {
        counter_check = 0;
    }

    if (counter_check > 100) //if (counter_check > 150) // 22/02/2023 TEST 15 secondi per problemi con loadbalancing
    {
        check = true;
        counter_check--;
    }
    return check;
}

/**
 * return true if action needs to be completed
 * possible actions are:
 *  - latching/unlatching lock
 *  - opening/closing relay
 *  - performing leakage test
 */
STATIC bool waiting_for_action_to_be_completed() {
    if ((lock_engine_status_fsm == FSM_LOCK_ENGINE_CLOSING) || (lock_engine_status_fsm == FSM_LOCK_ENGINE_OPENING))
        return true;

    if ((leakage_fsm_status != FSM_LEAKAGE_IDLE) && (leakage_fsm_status != FSM_LEAKAGE_ERROR))
        return true;

    if ((relay_status_fsm == FSM_RELAY_CLOSING_MAIN)
            || (relay_status_fsm == FSM_RELAY_OPENING_MAIN)
            || (relay_status_fsm == FSM_RELAY_CLOSING_SECONDARY)
            || (relay_status_fsm == FSM_RELAY_OPENING_SECONDARY))
        return true;

    return false;
}

/**
 * return true if overcurrent happens
 */
void check_over_current() {
    static uint16_t persistency = 0;
    static uint16_t ipersistency = 0;

    // Converto "overcurrent" in consumo a relay aperto
    if ((relay_status != STATUS_RELAY_CLOSED) &&
        is_vehicle_drawing_current()) {
        persistency++;
    } else if ((!duty_cycle_just_changed) && vehicle_singlephase_drawing_too_much_current()) {
        persistency++;
    } else {
        persistency = 0;
    }

    /**
     * Bug #103
     * Errore di cortocircuito.
     * Legge i valori istantanei delle 3 correnti, ne prende il valore max e se la condizione persiste x ipersistency campioni -> emette l'errore
     */
    float icurrent = fmaxf3(fabs(adc_read.byname.out_acs_dsp), fabs(adc_read.byname.out_acs_dsp_s), fabs(adc_read.byname.out_acs_dsp_t));
    if (icurrent > conf.short_circuit_current) {
        if(++ipersistency > 5) {
            emit_error(ERROR_SHORT_CIRCUIT);
            // return false; // downgraded alarm
        }
    }
    else {
        ipersistency = 0;
    }

    if (persistency > 100) {
        persistency = 100;
        emit_error(ERROR_OVERCURRENT);
        // return true;
    }
    // return false;
}

/**
 * start PWM, unlock from IDLE state
 *
 * (stop happens via 7001 with reset)
 */
void start_pwm_fsm(void) {
    flag_pwm_fsm_can_start = true;
}

/**
 * return the status of started flag
 */
bool has_started_pwm_fsm(void) {
    return flag_pwm_fsm_can_start;
}

/**
 * export (simplified) state of recharge enabled flag
 */
bool get_recharge_enabled() {
    // extern bool flag_recharge_enabled;
    return flag_recharge_enabled != CHARGE_DISABLED;
}


bool is_charge_paused (void){

    bool result;
    if (flag_recharge_enabled == CHARGE_PAUSED){
        result = true;
    }
    else{
        result = false;
    }
    return result;
}


/**
 * pause/stop/resume the charge of connected rfid user
 *
 * @param:
 *  param can be:
 *      resume [0]: restart charge
 *      stop [1]: disconnect user
 *      pause [2]: stop charge until disconnection or resume
 */
bool pause_start_stop_rfid_user(int param) {
    bool ret;
    switch (param) {
    case 0: // resume
        ret = flag_recharge_enabled == CHARGE_PAUSED; // ok only if was paused
        flag_recharge_enabled = CHARGE_ENABLED;
        break;
    case 1: // stop
        ret = flag_recharge_enabled != CHARGE_DISABLED; // ok only if was not already disabled
        flag_recharge_enabled = CHARGE_DISABLED;
        break;
    case 2: // pause
        ret = flag_recharge_enabled == CHARGE_ENABLED; // ok only if was enabled
        flag_recharge_enabled = CHARGE_PAUSED;
        break;
    default:
        ret = false;
        break;
    }
    return ret;
}

/**
 * In collaudo mode, change colors to verify the step of collaudo done
 */
STATIC bool led_change_color_for_collaudo() {
    if (conf.board_initial_collaudo) {
        static int static_size =- 1;
        int size = conf_rfid_size();
        led_color_t color;
        led_blink_t blink;
        switch (size % 6) {
        case 0:
            color = QT_LED_PINK;
            blink = FAST_BLINK;
            break;
        case 1:
            color = QT_LED_CYAN;
            blink = FAST_BLINK;
            break;
        case 2:
            color = QT_LED_ORANGE;
            blink = FAST_BLINK;
            break;
        case 3:
            color = QT_LED_PURPLE;
            blink = FAST_BLINK;
            break;
        case 4:
            color = QT_LED_LIGHTBLUE;
            blink = FAST_BLINK;
            break;
        case 5:
            color = QT_LED_MAGENTA;
            blink = FAST_BLINK;
            break;
        }
        if (static_size!= size) {
            led_set_color(color, INTENSITY_HIGH, blink);
            static_size= size;
        }
        return true;
    }
    return false;
}

/**
 * automatically return from recoverable errors
 *
 *   check for errors that can be automatically reset (SEVERITY_ERROR)
 * and perform a reset when errors "disappear" (persistently for 3 seconds)
 *
 */
STATIC void try_to_recover_from_error() {
    static int persistency=0;

    if (get_global_severity() == SEVERITY_ERROR) {
        // ######### error persist ###########
        reset_global_errors(false); // reset just "global severity"
        persistency=0;
    } else {
        // ########## error disappeared ######
        if (persistency++ > 3000) { // if no error for > 3sec restart wallbox!
            reset_alarms_restore_to_normal_condition();
        }
    }
}
