#include "task.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>


#include "bsw/main/main.h"
#include "bsw/fsm/pwm_charge_fsm.h"
#include "drv/scidrv/sci.h"
#include "drv/scidrv/powermeter.h"
#include "drv/leds/led_strip.h"
#include "drv/candrv/cantools_c2000.h"
#include "drv/candrv/cantools.h"
#include "drv/scidrv/serial_protocol.h"
#include "bsw/Configuration/configuration.h"
#include "drv/adcdrv/adcdrv.h"
#include "drv/portdrv/portdrv.h"
#include "drv/spiadrv/mfrc522.h"
#include "uid.h"
#include "drv/timerdrv/timerdrv.h"


extern uint32_t READ_SAME_CARD_timer;


uint16_t spi_rx_data[4];
uint16_t spi_tx_data[]={0x0100, 0x0200, 0x0300, 0x0400};
uint32_t cancounter = 0;

struct dsp_send_data can_send_data;
struct dsp_send_uid can_send_uid;
struct s_config_data can_config_data;
struct dsp_can_uiID can_rx_UID;
struct dsp_respo_data can_respo_data;
struct s_powercandata powercandata;
STATIC bool can_flag_needs_restart = false;

float power=0, currentR=0, currentS=0, currentT=0, voltage=0;


void task_check_temperature_with_hysteresis();
void task_check_over_under_voltage();
void task_check_v12_psu_sns();
void timer1msec();
void check_can_order(void);

STATIC int FILTER_CONDITION_FOR(int *counter, bool condition_activate, bool condition_deactivate, const int persistence);

void task_1ms(void) {

    timer1msec(); // part moved here out of interrupt scope because "emit()" is not pre-emptable

	task_led_blinking();


	// 1 ms task

#ifdef COMM_UART
 //   serial_command_message_task(); //!< manages serial messages packed via interrupt
#endif

    // 50 msec task
    if ((task_counter % 50) == 0) {
        compose_new_modbus_msg();
    }

    // 100msec task
    if ((task_counter % 100) == 0) {
        //can_periodic_send_200msec();

        can_periodic_send_100msec();

        task_check_v12_psu_sns();
        task_check_over_under_voltage();

        task_check_temperature_with_hysteresis(); //!< Check Over Temperature
    }

    if ((task_counter % 200) == 0) {
        can_periodic_send_200msec();
    }

    // 10 sec

    if ((task_counter % 10000) == 0) {
        if (get_recharge_enabled()) {   // se ho la carica abilitata uso QT_DSP_ACTIVE_USER
            if ( can_send_uid.state == 0 ){
                    can_send_uid.message = QT_DSP_ACTIVE_USER;
                    can_send_uid.send_UID = uid;
                    can_send_uid.state = 1;
            } else {
                if ( can_send_uid.state == 0 ){
                    can_send_uid.send_UID.size = 0;


                    memset((void*)&(can_send_uid.send_UID.uidbyte), 0, 10);


                    can_send_uid.message = QT_DSP_ACTIVE_USER;
                    can_send_uid.state = 1;
                }
            }
        }
    }

    // 1sec task
    if ((task_counter % 1000) == 0) {
        //!< launch mqtt task every sec

        // --------------------------------------------------------



        if ( READ_SAME_CARD_timer > 0 ) READ_SAME_CARD_timer--;

        // --------------------------------------------------------
        // this used to be in the serial_mqtt_polling_task
        // it is needed to calculate the value of som variables which need to be sent
        // there might be some some thing to delete



        // every <conf> seconds
        if (cancounter >= conf.polling_period_realtime_mqtt_data) {
            cancounter = 0;
            power=0;
            currentR=0;
            currentS=0;
            currentT=0;
            voltage=0;

            get_drawing_power_to_vehicle(&power, &currentR, &currentS, &currentT,
                                     &voltage);

            uint16_t wallbox_state=0;
            uint32_t worktime=0;
            get_worktime_wallbox_state(&wallbox_state, &worktime, 0);


            powercandata.power = ((power>200.0) ? power : (voltage * ((currentR > 0.2F ? currentR : 0.0F) + (currentS > 0.2F ? currentS : 0.0F) + (currentT > 0.2F ? currentT : 0.0F))));                                // float power draws by the vehicle
            powercandata.currentR = (currentR > 0.2F ? currentR : 0.0F); // float current on phase R or line
            powercandata.currentS = (currentS > 0.2F ? currentS : 0.0F); // float current on phase S
            powercandata.currentT = (currentT > 0.2F ? currentT : 0.0F); // float current on phase T

            can_datastore.voltage_discrete_states.wallbox_state = (uint8_t)wallbox_state;
            can_datastore.power_variables.worktime = worktime;
        }
        cancounter++;

        // --------------------------------------------------------
        // --------------------------------------------------------

#ifdef COMM_UART
    //    serial_mqtt_polling_task(); // should respect TELEMETRY_POLLING_PERIOD macro
#endif



        //!< update RFID worktime
        if (get_recharge_enabled()) { // card is valid
            uid.worktime++;
        } else {
            uid.worktime = 0;
        }

        //! PM presence check: Feature #132
        if(conf.has_domestic_powermeter) {
            if(powermeter_not_respond[POWERMETER_DOMESTIC] <= 0.0) {
                emit_error(ERROR_PM_DOMESTIC_NOT_PRESENT);
            }
        }
        if(conf.has_car_powermeter_mid) {
            if(powermeter_not_respond[POWERMETER_CAR] <= 0.0) {
                emit_error(ERROR_PM_VEHICLE_NOT_PRESENT);
            }
        }
    }
}

/**
 * check whether to emit ERROR_OVER_TEMPERATURE
 *
 * @global: conf.max_temperature_on, conf.min_temperature_off
 *
 * called by 100msec task
 */
void task_check_temperature_with_hysteresis() {

    static int counter=0;

//    static bool alarm = false;
    int cond;

//    if ((filtered_temp_an_1 > conf.max_temperature_on) || (alarm == true)) {
//        if(!get_single_alarm_status(ERROR_OVER_TEMPERATURE) || (get_global_severity() < SEVERITY_WARNING)) {
//            emit_error(ERROR_OVER_TEMPERATURE);
//            alarm = true;
//        }
//    } else if (filtered_temp_an_1 < conf.min_temperature_off) {
//        alarm = false;
//        if(get_single_alarm_status(ERROR_OVER_TEMPERATURE)) {
//            set_single_alarm_status(ERROR_OVER_TEMPERATURE, false);
//        }
//    }

    cond = (FILTER_CONDITION_FOR(
            &counter,
            filtered_temp_an_1 > conf.max_temperature_on  /* degree hysteresis*/ , // condition to activate
            filtered_temp_an_1 < conf.min_temperature_off /* degree hysteresis */, // condition to deactivate
            20                                                                      // persistence x [100 ms] => 2 seconds
            ));

    if (cond == 1) {
        emit_error(ERROR_OVER_TEMPERATURE);
    }

    if (cond == -1) {
        suppress_error(ERROR_OVER_TEMPERATURE);
    }
}

/**
 * check wallbox input voltage to be in a expected range
 *
 * @global: conf.min_under_voltage, conf.max_over_voltage
 */
void task_check_over_under_voltage() {

    int cond;
    static int counter=0;
    static bool voltage_was_good = false; // avoid emit UNDER VOLTAGE on test boards without power 220V

//    // ignore warning on debug boards powered by 12V
//    if (get_unique_device_number()->without_230V_power) {
//        return;
//    }

    if (adc_rms_read.byname.mains_rd_dsp > conf.max_voltage) {
        emit_error(ERROR_OVER_VOLTAGE);
    }

    cond = (FILTER_CONDITION_FOR(
            &counter,
            adc_rms_read.byname.mains_rd_dsp < (conf.min_voltage - 10) /* volt hysteresis*/ , // condition to activate
            adc_rms_read.byname.mains_rd_dsp > (conf.min_voltage + 10) /* volt hysteresis */, // condition to deactivate
            3                                                                               // persistence x [100 ms]
            ));

    if (cond == 1) {
        if (voltage_was_good) {
            emit_error(ERROR_UNDER_VOLTAGE);
        }
    }

    if (cond == -1) {
        suppress_error(ERROR_UNDER_VOLTAGE);
        voltage_was_good=true;
    }
}

/**
 * chiamata ogni 100ms, se tensione 12v bassa (power off)
 * si invia messaggio a microchip.
 */
void task_check_v12_psu_sns() {
    static int persistency = 0;
    if (adc_read.byname.v12_psu_sns < 7) {
        persistency++;
    } else {
        persistency = 0;
    }

    if (persistency > 10) {
        emit_error(ERROR_POWER_IS_DOWN, true);
        persistency--;
    }

    if (adc_read.byname.v12_psu_sns > 9) {
        emit_error(ERROR_POWER_IS_DOWN, false);
    }
}

/**
 * filter a condition with persistence
 *
 * @return
 *      1 if condition persistently true
 *      -1 if condition persistently false
 *      0 if condition non yet persistent
 *
 */
STATIC int FILTER_CONDITION_FOR(int *counter, bool condition_activate, bool condition_deactivate, const int persistence) {
    if (condition_activate) (*counter)++;
    if (condition_deactivate) (*counter)--;

    if (*counter >= persistence) {
        *counter=persistence; // avoid rolling-over integer
        return 1;
    }
    if (*counter <= -persistence) {
        *counter=-persistence; // avoid rolling-over integer
        return -1;
    }
    return 0;
}


// -------------------------------------------------------------------------------------------------------------
// can communication function
// can messages are received in irq, in the 1 ms task the variables are read and used

void init_can_variables(void){

    memset( (void*)&can_config_data, 0, sizeof(can_config_data));
    memset( (void*)&can_rx_UID, 0, sizeof(can_rx_UID));
    memset( (void*)&can_respo_data, 0, sizeof(can_respo_data));
    memset( (void*)&can_send_uid, 0, sizeof(can_send_uid));
    memset( (void*)&can_send_data, 0, sizeof(can_send_data));


}


void can_send_swiped_rfid_code(void)
{
    switch ( can_send_uid.state ){

        case 0: // idle

            break;


        case 1: // start
           // CANTOOLS_DSP_RESPONSE_TX_MAILBOX
            can_send_data.message = can_send_uid.message;
            can_send_data.counter++;
            can_datastore.dsp_async.dsp_async_message = (enum enum_dsp_async_message_t)can_send_data.message;
            can_datastore.dsp_async.dsp_async_counter = can_send_data.counter;
            send_asynchronous_mailbox(CANTOOLS_DSP_ASYNC_TX_MAILBOX);
            can_send_uid.state = 2;
            can_send_uid.timeout = 20;
            break;
        case 2:
            can_send_uid.timeout--;
            if ( can_send_uid.timeout == 0 ){

                can_datastore.dsp_response_ui_id.re_counter_ui_id = can_send_data.counter;
                send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_UI_ID_TX_MAILBOX);
                can_send_uid.timeout = 20;
                can_send_uid.state = 3;
            }
            break;
        case 3:
            can_send_uid.timeout--;
            if ( can_send_uid.timeout == 0 ){

                send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_UI_ID_TX_MAILBOX);
                can_send_uid.timeout = 20;
                can_send_uid.state = 4;
            }
            break;
        case 4:
            can_send_uid.timeout--;
            if ( can_send_uid.timeout == 0 ){

                send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_UI_ID_TX_MAILBOX);
                can_send_uid.timeout = 0;
                can_send_uid.state = 0;
            }
            break;
    }

}
/*
 * get all the messages needed to get the U id
 * @ check_can_order
 * @1ms
 *
 * *
 * */
void get_U_id(void){

    bool ok=false;
    uint16_t app_part;
    enum enum_response_t ret = QT_RESPONSE_MESSAGE_FAILED;

    if ( can_rx_UID.state != 0 ){
        can_rx_UID.timeout--;
        if ( can_rx_UID.timeout == 0 )                                      // we cannot wait forever, all messages need to be received in less than 500ms
        {
            can_rx_UID.new_UID.size = 0;
            can_rx_UID.state = 0;
            can_rx_UID.timeout = 0;

            // time to send the response for the order
            can_respo_data.responce = QT_RESPONCE_TIMEOUT;
            can_respo_data.counter = can_rx_UID.counter;
            send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
        }

        if ( can_datastore.command_ui_id.ui_id_part != 0 ){
            if ( can_rx_UID.counter == can_datastore.command_ui_id.ui_id_counter ){ // check the order and the uid have the same counter

                app_part = can_datastore.command_ui_id.ui_id_part;
                if ( app_part == 1 ){
                    can_rx_UID.new_UID.size = can_datastore.command_ui_id.number_of_byte;
                    can_rx_UID.new_UID.uidbyte[0] = can_datastore.command_ui_id.idbyte0;
                    can_rx_UID.new_UID.uidbyte[1] = can_datastore.command_ui_id.idbyte1;
                    can_rx_UID.new_UID.uidbyte[2] = can_datastore.command_ui_id.idbyte2;
                }
                else if ( app_part == 2 ){
                    can_rx_UID.new_UID.uidbyte[3] = can_datastore.command_ui_id.idbyte3;
                    can_rx_UID.new_UID.uidbyte[4] = can_datastore.command_ui_id.idbyte4;
                    can_rx_UID.new_UID.uidbyte[5] = can_datastore.command_ui_id.idbyte5;
                    can_rx_UID.new_UID.uidbyte[6] = can_datastore.command_ui_id.idbyte6;
                }
                else if ( app_part == 3 ){
                    can_rx_UID.new_UID.uidbyte[7] = can_datastore.command_ui_id.idbyte7;
                    can_rx_UID.new_UID.uidbyte[8] = can_datastore.command_ui_id.idbyte8;
                    can_rx_UID.new_UID.uidbyte[9] = can_datastore.command_ui_id.idbyte9;
                }

                can_datastore.command_ui_id.ui_id_part = 0;
                can_rx_UID.state++;
                if ( can_rx_UID.state == 4 ){                                   // all messages have been received

                    if ( can_rx_UID.order == QT_ADD_AUTHORIZED_USER ){
                        ok = conf_rfid_add((const Uid *)&can_rx_UID.new_UID);       // add rfid user
                        ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;

                        can_respo_data.responce = ret;
                        can_respo_data.counter = can_rx_UID.counter;
                        send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
                    }
                    else if ( can_rx_UID.order == QT_REMOVE_USER ){

                        ok = conf_rfid_remove((Uid *)&can_rx_UID.new_UID);         //  rfid user
                        ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;

                        can_respo_data.responce = ret;
                        can_respo_data.counter = can_rx_UID.counter;
                        send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
                    }
                    else if ( can_rx_UID.order == QT_DEBUG_LOGIN_RFID ){

                        if (pwm_is_waiting_rfid_card() && conf.has_rfid_reader) {

                            ret = QT_RESPONSE_MESSAGE_OK;
                            debug_force_rfid_authenticated((void*)&can_rx_UID.new_UID);

                        } else {
                            ret = QT_RESPONSE_MESSAGE_NOT_APPLICABLE; // command valid only while waiting rfid card
                        }

                        can_respo_data.responce = ret;
                        can_respo_data.counter = can_rx_UID.counter;
                        send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
                    }
                    else{
                        can_respo_data.responce = QT_RESPONSE_MESSAGE_PROTOCOL_ERROR;
                        can_respo_data.counter = can_rx_UID.counter;
                        send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);

                    }

                    can_rx_UID.state = 0;
                }
            }
            else {                                                              // something went wrong, I'm expecting the wrong counter..
                can_rx_UID.new_UID.size = 0;
                can_rx_UID.state = 0;
                can_rx_UID.timeout = 0;

                // time to send the response for the order
                can_respo_data.responce = QT_RESPONCE_COUNTER_NOT_OK;
                can_respo_data.counter = can_rx_UID.counter;
                send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
            }
        }
    }
}


/*
 *
 * get_config_from_can
 *
 * @check_can_order
 * @1ms
 * get all the configuration info from the confif messages
 *
 *
 * */
void get_config_from_can ( void ) {

    static  recv_bits  app_multiplex;

    if ( can_config_data.state != 0 ){

        if ( can_config_data.state == 1 ){

            app_multiplex.recv_M1 = 0;
        }

        can_config_data.timeout--;
        if ( can_config_data.timeout == 0 ){

            can_config_data.state = 0;
            can_config_data.timeout = 0;

            // time to send the response for the order
            can_respo_data.multiplex = app_multiplex;
            can_respo_data.responce = QT_RESPONCE_TIMEOUT;
            can_respo_data.counter = can_config_data.counter;
            send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
        }

        if ( can_datastore.conf_init.multiplexer != 0 ){

            if ( can_datastore.conf_init.counter_conf != can_config_data.counter ){
                can_config_data.state = 0;
                can_config_data.timeout = 0;

                // time to send the response for the order
                can_respo_data.multiplex = app_multiplex;
                can_respo_data.responce = QT_RESPONCE_COUNTER_NOT_OK;
                can_respo_data.counter = can_config_data.counter;
                send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
            }
            else {

                can_config_data.state++;

                switch ( can_datastore.conf_init.multiplexer ){

                    case 1:

                        app_multiplex.recv_M1 = 1;
                        conf.home_power_total = can_datastore.conf_init.home_power_total;
                        break;

                    case 2:
                        app_multiplex.recv_M2 = 1;
                        //conf.wallbox_rated_power = can_datastore.conf_init.wallbox_rated_power;

                        break;

                    case 3:
                        app_multiplex.recv_M3 = 1;
                        conf.led_intensity_factor = can_datastore.conf_init.led_intensity_factor;
                        break;

                    case 4:
                        app_multiplex.recv_M4 = 1;
                        conf.rfid_validity_timeout = can_datastore.conf_init.rfid_validity_timeout;
                        break;

                    case 5:
                        app_multiplex.recv_M5 = 1;
                        conf.meter_power_rating = can_datastore.conf_init.meter_power_rating;
                        break;

                    case 6:
                        app_multiplex.recv_M6 = 1;
                        conf.has_plug_lockengine = can_datastore.conf_init.has_plug_lockengine;
                        conf.enable_fixed_power_inhibit_mid = can_datastore.conf_init.enable_fixed_power_inhibit_mid;
                        conf.has_domestic_powermeter = can_datastore.conf_init.has_domestic_powermeter;
                        conf.has_car_powermeter_mid = can_datastore.conf_init.has_car_powermeter_mid;
                        conf.has_rfid_reader = can_datastore.conf_init.has_rfid_reader;
                        conf.force_plug_lockengine = can_datastore.conf_init.force_plug_lockengine;
                        conf.force_phase = can_datastore.conf_init.force_phase;
                        conf.phase_is_triphase = can_datastore.conf_init.phase_is_triphase;
                        conf.board_initial_collaudo = can_datastore.conf_init.board_initial_collaudo;
                        conf.charge_paused_at_startup = can_datastore.conf_init.charge_paused_at_startup;
                        conf.pm_selection = (uint16_t)can_datastore.conf_init.pm_selection;

#ifdef UID_DATABASE_ON_MICROCHIP
                        conf.get_uidenable_from_master = 1;//can_datastore.conf_init.get_uidenable_from_master;
#endif
                        // 30/03/2023 - fix su toggle rfid enable
                        if ( conf.has_rfid_reader == 0)
                            logout_and_start_scanning_new_rfid();
                        break;

                    default:    // if we receive a multiplexer value NOT expected
                        can_config_data.state = 0;
                        can_config_data.timeout = 0;

                        // time to send the response for the order
                        can_respo_data.multiplex = app_multiplex;
                        can_respo_data.responce = QT_RESPONSE_MESSAGE_PROTOCOL_ERROR;
                        can_respo_data.counter = can_config_data.counter;
                        send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);
                        break;
                }
            }

            can_datastore.conf_init.multiplexer = 0;
        }

        if ( can_config_data.state == 7 ){
            can_config_data.state = 0;
            can_config_data.timeout = 0;


            // time to send the response for the order
            can_respo_data.multiplex = app_multiplex;
            can_respo_data.responce = QT_RESPONSE_MESSAGE_OK;
            can_respo_data.counter = can_config_data.counter;
            send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);

            adjust_configuration_data_after_synchronization();

        }

    }

}

void can_reset_dsp() {
    can_flag_needs_restart = true;
}



/*
 * @1ms
 * read the structure in input from canbus
 * with orders from Mqtt
 *
 * */
void check_can_order (void){

    extern volatile bool flag_wait_ack_reset_factory_default;
    int pause_stop;
    bool pause_start_stop_rfid_user(int param); // don't mess with include

    enum enum_response_t ret = QT_RESPONSE_MESSAGE_OK;

    bool ok = false;


    if ( can_flag_needs_restart) {           // this logic was implemented for uart comm -> for now we replicate it here
        if (timerdrv_timeout(1000)) {       // wait 1 sec for ack message to flush
            // reset the board!
            SysCtl_resetDevice();       // device is rebooting...
        }
    }


    // send a swiped rfid to microchip
    can_send_swiped_rfid_code();


    // ----------------------------------------------------------------------------
    // if a command QT_ADD_AUTHORIZED_USER or QT_REMOVE_USER or ,  has been received
    // we wait for the uid:
    get_U_id();
    // ----------------------------------------------------------------------------


    // ----------------------------------------------------------------------------
    // if a command QT_CONFIG,  has been received
    // we wait for all the messages:
    get_config_from_can();
    // ----------------------------------------------------------------------------



    if ( can_datastore.issue_command.command != QT_NO_ORDER ){ // new message ISSUE COMMAND

        switch ( can_datastore.issue_command.command ){

            case QT_NO_ORDER:
                break;
            case QT_ENABLE_WALLBOX: // aziona_wallbox=3000,

                /*
                 *  param = 0 -> resume.
                    param = 1 -> stop.
                    param = 2 -> pause.
                 *
                 * */

                if ( can_datastore.issue_command.enable_wallbox) pause_stop = 0;
                else if ( can_datastore.issue_command.stop_wallbox ) pause_stop = 1;
                else if ( can_datastore.issue_command.pause_wallbox ) pause_stop = 2;
                ok = pause_start_stop_rfid_user(pause_stop);
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;

                break;
            case QT_RESERVE_A_WALLBOX:                          //prenota_wallbox=3001,
                ret = QT_RESPONSE_MESSAGE_TODO;
                break;
            case QT_CANCEL_RESERVATION:                         // annulla_prenotazione=3002,
                ret = QT_RESPONSE_MESSAGE_TODO;
                break;
            case QT_SET_MAX_POWER:                              // imposta_potenza_massima=3003,
                conf.meter_power_rating = can_datastore.issue_command.power_rating;
                ret = QT_RESPONSE_MESSAGE_OK;
                break;

            // OCPP COMMAND:

            case QT_OCPP_STOP:
                ok = change_OCPP_command(1);
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;
                break;

            case QT_OCPP_LOCK:
                ok = change_OCPP_command(2);
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;
                break;


            case QT_OCPP_UNLOCK:
                ok = change_OCPP_command(3);
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;
                break;

            //  --------------------------  protocollo per id card
            case QT_ADD_AUTHORIZED_USER:                        // aggiungi_utente_autorizzato=3004,
                                                                //scommand_aggiungi_rfid: 9001

                can_rx_UID.order = QT_ADD_AUTHORIZED_USER;
                can_rx_UID.new_UID.size = 0;                    // reset and wait for value on next message
                can_rx_UID.state = 1;                           // start to wait for uid
                can_rx_UID.timeout = 50000;                       // all the messages need to be received in less than 500 ms
                can_datastore.command_ui_id.ui_id_part = 0;     // reset and wait for values on canbus
                can_rx_UID.counter = can_datastore.issue_command.counter;

                // ret does not need to be set: it will be set and sent after the reception of all messages
                break;
            case QT_REMOVE_USER:                                //rimuovi_utente_autorizzato=3005,
                                                                // scommand_rimuovi_rfid = 9002,

                can_rx_UID.order = QT_REMOVE_USER;
                can_rx_UID.new_UID.size = 0;                    // reset and wait for value on next message
                can_rx_UID.state = 1;                           // start to wait for uid
                can_rx_UID.timeout = 500;                       // all the messages need to be received in less than 500 ms
                can_datastore.command_ui_id.ui_id_part = 0;     // reset and wait for values on canbus
                can_rx_UID.counter = can_datastore.issue_command.counter;

                // ret does not need to be set: it will be set and sent after the reception of all messages
                break;
            //  --------------------------


            case QT_FIXED_POWER:                                // funzionamento_potenza_fissa=3006,
                conf.enable_fixed_power_inhibit_mid = (bool)can_datastore.issue_command.enable_fixed_power;
                ret = QT_RESPONSE_MESSAGE_OK;
                break;
            case QT_ENABLE_RFID:                                // abilita_disabilita_controllo_rfid=3007,
                enable_rfid_reader((bool)can_datastore.issue_command.enable_rfid);

                // prova - la microchip agisce in due modi diversi sulla stessa variabile di
                // configurazione. facciamo lo stesso sul DSP, riportiamo la modifica anche
                // su conf.has_rfid_reader che ha impatto sulla macchina a stati dei pwm
                conf.has_rfid_reader = (bool)can_datastore.issue_command.enable_rfid;

                // 30/03/2023 - fix su toggle rfid enable
                if ( conf.has_rfid_reader == 0)
                    logout_and_start_scanning_new_rfid();

                ret = QT_RESPONSE_MESSAGE_OK;
                break;
            case QT_EN_LOAD_BAL:
                ret = QT_RESPONSE_MESSAGE_TODO;
                break;
            case QT_EN_OCCP:
                ret = QT_RESPONSE_MESSAGE_TODO;
                break;
            case QT_EN_MODBUS:
                ret = QT_RESPONSE_MESSAGE_TODO;
                break;
            case QT_INFO_REQUEST:
                ret = QT_RESPONSE_MESSAGE_OK;
                break;
            case QT_RESET_ALLARM:
                ok = reset_alarms_restore_to_normal_condition();
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;
                break;
            case QT_SWIPE_RFID:                                // scommand_swipe_rfid = 9000,
                ok = start_swipe_new_card();
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;
                break;

            case QT_REMOVE_ALL_I_DS:
                ok = conf_rfid_remove_all(); // remove all rfid codes
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;
                break;
            case QT_CHECK_EMPTY_SPACE:
                ok = conf_rfid_is_empty();
                ret = ok ? QT_RESPONSE_MESSAGE_OK : QT_RESPONSE_MESSAGE_FAILED;
                break;



            case QT_DEBUG_LOGIN_RFID:


                pause_stop = 0;
                ok = pause_start_stop_rfid_user(pause_stop); // CHARGE_ENABLED

                can_rx_UID.order = QT_DEBUG_LOGIN_RFID;
                can_rx_UID.new_UID.size = 0;                    // reset and wait for value on next message
                can_rx_UID.state = 1;                           // start to wait for uid
                can_rx_UID.timeout = 500;                       // all the messages need to be received in less than 500 ms
                can_rx_UID.counter = can_datastore.issue_command.counter;
                can_datastore.command_ui_id.ui_id_part = 0;     // reset and wait for values on canbus
                // ret does not need to be set: it will be set and sent after the reception of all messages
                break;


            case QT_CONFIG:                                             // mccommand_configuration_set = 7002,
                                                                        // all configuration messages will follow
                can_config_data.state = 1;                              // receiving configuration messages
                can_config_data.counter = can_datastore.issue_command.counter;
                can_config_data.timeout = 6000;                         // all the messages need to be received in less than 6000 ms
                break;

            case QT_COMMAND_START:                                      // mccommand_start = 7000,
                start_pwm_fsm();
                ret = QT_RESPONSE_MESSAGE_OK;
                break;
            case QT_COMMAND_RESTART:                                    // mccommand_start = 7001,
                can_flag_needs_restart = true;
                ret = QT_RESPONSE_MESSAGE_OK;
                break;

#ifdef UID_DATABASE_ON_MICROCHIP

            case QT_INVALID_CARD:
                if ((conf.get_uidenable_from_master) && pwm_is_waiting_rfid_card()){
                    card_is_invalid();          // card_is_invalid() mette swiping_new_rfid_card = SWIPE_INVALID_CARD, cosi' che poi la pwm_charge_fsm faccia lampeggiare il led rosso e poi torni in attesa
                    ret = QT_RESPONSE_MESSAGE_OK;
                }
                break;
#endif




            case QT_RESET_FACTORY_DEFAULT:
                flag_wait_ack_reset_factory_default = true;
                ret = QT_RESPONSE_MESSAGE_OK;
                break;
            default:
                ret = QT_RESPONSE_MESSAGE_PROTOCOL_ERROR;
                break;
        }



        if (( can_datastore.issue_command.command != QT_ADD_AUTHORIZED_USER)
                && ( can_datastore.issue_command.command != QT_REMOVE_USER)
                && ( can_datastore.issue_command.command != QT_CONFIG )){
            can_respo_data.responce = ret;
            can_respo_data.counter = can_datastore.issue_command.counter;
            send_asynchronous_mailbox(CANTOOLS_DSP_RESPONSE_TX_MAILBOX);

        }

        can_datastore.issue_command.command = QT_NO_ORDER;
    }


}
