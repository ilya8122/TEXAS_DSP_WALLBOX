#include "main.h"

#include <stdbool.h>
#include <stdint.h>
#ifdef DEBUG
#include <stdio.h>
#endif
#include <string.h>

#include "driverlib/can.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/epwm.h"

#include "drv/cladrv/cladrv.h"
#include "drv/scidrv/sci.h"
#include "drv/scidrv/powermeter.h"
#include "drv/timerdrv/timerdrv.h"
#include "drv/mcu/mcu.h"
#include "drv/portdrv/portdrv.h"
#include "drv/spiadrv/spiadrv.h"
#include "drv/pwmdrv/pwmdrv.h"
#include "drv/compdrv/compdrv.h"
#include "drv/adcdrv/adcdrv.h"
#include "drv/spiadrv/mfrc522.h"
#include "drv/spiadrv/yield/yieldable_mifare_mfrc522.h"
#include "pwm_charge_fsm.h"
#include "relay_fsm.h"
#include "lock_engine_fsm.h"
#include "drv/candrv/cantools_c2000.h"
#include "bsw/sensors/leakage.h"
#include "bsw/main/task.h"
#include "bsw/errors/interface.h"
#include "cycle_counter.h"

#include "serial_protocol.h"

#include "drv/spiadrv/eeprom.h"

#include "bsw/dsp_bootloader_component/bootloader_descriptor.h"
#include "bsw/dsp_bootloader_component/kwp2000light.h"

#ifdef USE_NVRAM
#include "NvRam.h"
#include "drv/FlashDrv/FlashDrv.h"
#include "bsw/Configuration/nvram_configuration.h"
#endif

#include "drv/leds/led_strip.h"
#include "uid.h"
#include "task.h"

volatile float V_pos_pwm = 0;
volatile float V_neg_pwm = 0;

//uint32_t idUnique = 0;

//#define DEBUG
int userDataOffset;

void set_led_color_for_upgrade();

static void wait_microchip_synchronization_process(void);

#if 0
/**
 * send packets for testing purposed
 * 10 message over can bus
 */
void can_test_send(uint64_t buf) {
    static int numcantx = 10;
    if (numcantx > 0) {
        CAN_sendMessage(
                CANA_BASE,
                CANTOOLS_PWM_VOLTAGE_TX_MAILBOX,
                CANTOOLS_PWM_VOLTAGE_LENGTH,
                (uint16_t *)&buf
        );
        numcantx--;
    }
}
#endif

/*
 * Deinit procedure before jump to bootloader
 */
void deinit_before_bootloader(void) {
    struct ECAN_REGS ECanaShadow;

    set_led_color_for_upgrade();

    // CLA reserves RAMs so it must be deinitialized before jump to bootloader.
    cladrv_deinit();

    EALLOW;     // EALLOW enables access to protected bits
    // CANMC: Master Control Register
    ECanaShadow.CANMC.all = pECanaRegs->CANMC.all;
    ECanaShadow.CANMC.bit.DBO = 0;  //!< Intel Endianness!
    pECanaRegs->CANMC.all = ECanaShadow.CANMC.all;
    EDIS;

}

void send_wall_box_type(void ){

    conf.phase_is_triphase = GPIO_readPin(MONO_PHASE_KEY) ? false : true;

    if ( conf.phase_is_triphase )
        can_datastore.gpio.wall_box_type = QT_TRIPHASE;
    else
        can_datastore.gpio.wall_box_type =  QT_MONOPHASE;
    send_asynchronous_mailbox( CANTOOLS_GPIO_TX_MAILBOX);
}


extern void clear_rf_db(void);


int main(void) {
   // int delta;
//    idUnique = *(uint32_t*)0x900;

	InitMcu();

    DINT; // for debugger
    DRTM;

    //
    // Initialize PIE and clear PIE registers. Disables CPU interrupts.
    //
    Interrupt_initModule();

    //
    // Initialize the PIE vector table with pointers to the shell Interrupt
    // Service Routines (ISR).
    //
    Interrupt_initVectorTable();

    Interrupt_register(INT_EPWM2, &One_kHzpwm_isr);
    Interrupt_register(INT_EPWM5, &epwm_isr);

    /* ****************** */
    portdrv_init();
    pwmdrv_init();
    compdrv_init();
    adcdrv_init();


    Set_main_relay(RELAY_OPEN);
    Set_secondary_relay(RELAY_OPEN);

    GPIO_setPinConfig(GPIO_30_CANA_RX);
    GPIO_setPinConfig(GPIO_31_CANA_TX);
    /* ****************** */


    clear_rf_db();



    initSPI();

    userDataOffset = 0;
    if ( board_parameters.kwp2000address_target == 0x87 )
        userDataOffset = 0x50;
    else
        userDataOffset = 0;
    init_can_variables();
    initialize_can_driver(CANA_BASE, /* DEVICE_SYSCLK_FREQ */ 90'000'000/2, 500'000, 15);
    can_datastore.sun_charger_msg.max_available_power = 0xffff;

    /**
    * Mailboxes 10rx 20tx: gestione messaggi per bootloader kwp2000 (upload nuovo software)
    */
#ifdef WITHOUT_DRIVERLIB
    kwp2000_init(15 /* reserved mailbox for kwp2000 RX */, 16 /* reserved mailbox for kwp2000 TX */);
#endif

    Interrupt_enable(INT_EPWM2);
    Interrupt_enable(INT_EPWM5);

    EPWM_enableInterrupt(EPWM5_BASE);
    EPWM_enableInterrupt(EPWM2_BASE);


#ifdef COMM_UART
    // microchip serial communication initialization
 //   Scib_init();
#endif

	// exchange_variable_init();

	timerdrv_setup();

//	CycleCounter_Init(); //!< profile execution of EPWM_ISR interrupt (equal to idle-time for main) using CPUTIMER2

	timerdrv_start();

    //XXX EnableInterruptWrapper();
	mfrc522_gpio_init();

	ConfigurationKeyPort_Init();    //! io pinout port for key configuration

#ifdef USE_NVRAM
    FlashDrvInit();
    NvRamInit( &nvram_conf, &nvram_conf_default, sizeof(nvram_conf));
    LoadAllNvVars();
#endif

    //
    // Enable Global Interrupt (INTM) and realtime interrupt (DBGM)
    //
    EINT;
    ERTM;

    if(IS_OLD_BOARD_TYPE()) {
        GPIO_writePin(GPIO_EN_MAIN_RELAY_DSP, 1);
        GPIO_writePin(GPIO_EN_SECONDARY_RELAY_DSP, 1);
    }

	pwm_voltage_fsm_init();

	// color for waiting microchip board connection
    led_set_color(QT_LED_YELLOW, INTENSITY_HIGH, NO_BLINK);

    // restore can bus endianness before jump to bootloader
    // p.s. no needed when reset of board as "jump to bootloader"
    set_before_jump_to_bootloader_callback(deinit_before_bootloader);

    debug_printf("UID=0x%lX\n", get_unique_device_number()->uid);




    //!< SYNCHRONIZATION PROCESS WAIT
    //!< after here "conf" struct can be used
    //!< functions that use "conf" should be called after
    wait_microchip_synchronization_process();

    adjust_configuration_data_after_synchronization();

    send_wall_box_type();       // send a can message  (id = 0x03) with wall box type based on gpio

    // modbus initialization
    powermeter_init(conf.powermeter_vehicle_baudrate, 0);

    // timerToRfidPoll = 0;        //! timer per on/off antenna RFID
    rfid_lazytimer = task_counter + 1000UL;

	for (;;) {
	    if (conf.has_rfid_reader) {
            Uid *uid = task_read_rfid();
            if (uid) { // if task has just read a new rfid card code => send to microchip

            //    serial_send_swiped_rfid_code(uid);


                if ( can_send_uid.state == 0 ){
                    can_send_uid.message = QT_DSP_MESSAGE_JUST_SWIPED_RFID_CODE;
                    can_send_uid.send_UID = *uid;
                    can_send_uid.state = 1;
                }
            }
	    }

#ifdef USE_STORE_LOGS
        flush_logs();
#endif

        //!< run task yieldable eeprom
        //task_eeprom();
/*
        delta = timerdrv_expired();
        if (delta > 1) {
            // error: interrupt last more then 1ms and a cycle was lost
            emit_error(ERROR_IDLETIME_LOW);
        }

		if (delta > 0) {
			task_1ms();
		}*/
	}
}

#include "DSP28x_Project.h"

// Uint16 test_counter = 0;

/**
 * chiamata sul ciclo del pwm5 a freq = 40khz -> T = 25us
 */
#pragma CODE_SECTION(epwm_isr, "ramfuncs")
interrupt void epwm_isr(void) {
    if(conf.has_car_powermeter_mid || conf.has_domestic_powermeter) {
        fsm_sci_modbus_serial();
        fsm_modbus_parse_rcv_msg();
    }
    EPwm5Regs.ETCLR.bit.INT = 1;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP3;
}

#pragma CODE_SECTION(One_kHzpwm_isr, "ramfuncs")
interrupt void One_kHzpwm_isr(void) {
    // test_counter = counter_step_interrupt;
    if (adc_status_initialization == ADC_CALCULATING_OFFSET) {
        adc_offset_update();
    } else {
        // ERA IN 40khz
        adc_read_update(); //!< perform reading of all AD and store results into adc_read global variable
        // IMPIEGA TROPPO TEMPO=> LO SPOSTO (:D
        // adc_read_update(); //!< perform reading of all AD and store results into adc_read global variable
        if (!get_owner_for_pwm_voltage_id(0)) {
            V_pos_pwm = adc_read.byname.vpospwm;
        }

        if (!get_owner_for_pwm_voltage_id(1)) {
            V_neg_pwm = adc_read.byname.vnegpwm;
        }
    }

    /**
     * adc conversions
     */
    if (adc_status_initialization != ADC_CALCULATING_OFFSET) {
        adc_rms_calculate(); //!< perform root mean square over specifi AD and store results in adc_rms_read
    }

    if (adc_status_initialization == ADC_READY) {
        const float T=10.0;
        const float TC=0.001;
        const float A0=(T/(T+TC));
        const float B0=(TC/(T+TC));

        if (filtered_temp_an_1==0.0) {
            filtered_temp_an_1 = adc_read.byname.temp_an_1;
        }

        filtered_temp_an_1 = A0 * filtered_temp_an_1 + B0 * adc_read.byname.temp_an_1;
    }


    check_can_order();  // this need to start as soon as the dsp is alive, to receive start messages and config messages -> cannot be inside task_1ms

    if (has_started_pwm_fsm()) {
        task_1ms();
    }

    EPwm2Regs.ETCLR.bit.INT = 1;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP3;
}

#pragma CODE_SECTION(timer1msec, "ramfuncs")
void timer1msec() {
    if (has_started_pwm_fsm() && (adc_status_initialization == ADC_READY)) {
        /**
         * feed main FSM for applying ISOXXX
         */
        pwm_voltage_fsm();
        pwm_charge_fsm();

        /**
         * feed of Relay Finite State Machine
         */
        if(IS_OLD_BOARD_TYPE()) {
            old_relay_fsm();
        } else {
            new_relay_fsm();
        }
        /**
         * feed of Leakage Manager Finite State Machine
         */
        run_leakage_fsm();

        /**
         * feed of Lock Engine Finite State Machine
         */
        lock_engine_fsm();

        /**
         * perform conversion from analog value and enumerated discrete value and store results in adc_enumerated_read
         */
        adc_discrete_conversion();
    }
}

void set_led_color_for_upgrade() {
    led_set_color(QT_LED_WHITE, INTENSITY_MEDIUM, NO_BLINK);
}

static void wait_microchip_synchronization_process(void) {
    static uint32_t int_counter_1Hz = 0;

//    timerToRfidPoll++;




    while ((adc_status_initialization != ADC_READY) || (!has_started_pwm_fsm())) {

#ifdef COMM_UART
 //       serial_command_message_task(); //!< manages serial messages packed via interrupt
#endif

        if (timerdrv_expired() > 0) {
            int_counter_1Hz++;

            if (int_counter_1Hz % 5000 == 0) { // wait 1000ms to start sync-req
                if (!has_started_pwm_fsm()) {  // should not be already synced...

                    emit_error(INFO_BEGIN_MAIN_LOOP);
                }
            }
        }
    }
}


/**
 * pack flags for HMI,
 * and fill state_0V..state_12V
 */
bool pack_flags_for_hmi(struct cantools_voltage_discrete_states_t *src_p) {
    // fill flags
    src_p->flag_enable_fixed_pw_inhibit_mid = conf.enable_fixed_power_inhibit_mid;
    src_p->flag_has_car_powermeter_mid = conf.has_car_powermeter_mid;
    src_p->flag_has_domestic_powermeter = conf.has_domestic_powermeter;
    src_p->flag_has_plug_lockengine = conf.has_plug_lockengine;
    src_p->flag_has_rfid_reader = conf.has_rfid_reader;
    src_p->flag_inverter_presence = conf.inverter_presence;
    src_p->flag_phase_is_trifase = conf.phase_is_triphase;
    src_p->flag_has_started_pwm_fsm = has_started_pwm_fsm();
    src_p->flag_simplified_pilot_mode = get_flag_simplified_control_pilot_mode();
    src_p->flag_old_board_type = IS_OLD_BOARD_TYPE();
    src_p->flag_board_initial_collaudo = conf.board_initial_collaudo;

    // fill states 0v-12v
    src_p->state_0_v = pwm_voltage_state.current_state == state_0V;
    src_p->state_3_v = pwm_voltage_state.current_state == state_3V;
    src_p->state_6_v = pwm_voltage_state.current_state == state_6V;
    src_p->state_9_v = pwm_voltage_state.current_state == state_9V;
    src_p->state_12_v = pwm_voltage_state.current_state == state_12V;

    src_p->state_invalid = pwm_voltage_state.current_state_integrity == state_Invalid;
    src_p->state_neg = pwm_voltage_state.current_state_integrity == state_Neg;
    return true;
}

/**
 * ADJUST CONFIGURATION DEFAULTS
 * after configuration has been loaded via serial line from the
 * microchip database, the configuration is changed
 * based on default and specific behavior (i.e. override values)
 */
void adjust_configuration_data_after_synchronization() {
    if (!conf.force_phase) {
        conf.phase_is_triphase = GPIO_readPin(MONO_PHASE_KEY) ? false : true;
    }

    if (!conf.force_plug_lockengine) {
        //RV        conf.has_plug_lockengine = conf.phase_is_triphase ? true : false;
        conf.has_plug_lockengine = GPIO_readPin(MOTOR_TYPE_KEY) ? true : false;
    }

    // 37% default led intensity
    conf.led_intensity_factor = conf.led_intensity_factor == 0 ? 37 : conf.led_intensity_factor;

    // 9600 default baudrate
    conf.powermeter_vehicle_baudrate =     conf.powermeter_vehicle_baudrate == 0 ? 9600 : conf.powermeter_vehicle_baudrate;
    f_PMchange_init = 1;
    //powermeter_init(conf.powermeter_vehicle_baudrate, conf.pm_selection);

    // wallbox rated power is the maximum power supplied by wallbox
    if (conf.phase_is_triphase) {
        conf.wallbox_rated_power = 22000.0f; // 22Kw

    } else {
        conf.wallbox_rated_power = 7400.0f; // 7.4Kw
    }

    // max power single/three phase (0 means maximum power)
    if(conf.meter_power_rating == 0.0f) {
        // Feature #139
        conf.meter_power_rating = conf.wallbox_rated_power;
    }

    if ( conf.home_power_total == 0.0f){
        conf.home_power_total = conf.wallbox_rated_power;
    }
}
