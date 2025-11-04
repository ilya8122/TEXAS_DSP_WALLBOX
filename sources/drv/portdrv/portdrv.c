#include "portdrv.h"

#include <stdint.h>
#include <stdbool.h>

#include "DSP28x_Project.h"

#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "device.h"

#include "bsw/errors/interface.h"

#include "bsw/Configuration/configuration.h"

enum {
	GPxDIR_INPUT = 0, GPxDIR_OUTPUT = 1
};

enum {
	GPxPUD_PULLUP = 0, GPxPUD_NOPULLUP = 1
};

#ifndef min
#define min(a,b) (a<b?a:b)
#endif

void portdrv_init(void) {

    /**
     * sci-a per modbus (powermeters)
     */
    GPIO_setPinConfig(GPIO_28_SCIA_RX);
    GPIO_setPinConfig(GPIO_29_SCIA_TX);

    /**
     * segnali per blocco presa
     */

    // GPIO0 | GPIO-OUTPUT | Blocco presa: lock_in1
    GPIO_setPinConfig(GPIO_PIN(GPIO_LOCK_OPEN));
    GPIO_writePin(GPIO_LOCK_OPEN, 0);
    GPIO_setDirectionMode(GPIO_LOCK_OPEN, GPIO_DIR_MODE_OUT);

    // GPIO1 | GPIO-OUTPUT | Blocco presa: lock_in2, 1 chiude
    GPIO_setPinConfig(GPIO_PIN(GPIO_LOCK_CLOSE));
    GPIO_writePin(GPIO_LOCK_CLOSE, 0);
    GPIO_setDirectionMode(GPIO_LOCK_CLOSE, GPIO_DIR_MODE_OUT);

    /**
     * allarmi
     */

    // GPIO42 | GPIO-INPUT | ALARM_OVERCURRENT
    GPIO_setPinConfig(GPIO_42_GPIO42);
    GPIO_setDirectionMode(42, GPIO_DIR_MODE_IN);

    /**
     * pulsanti fisici di arresto carica
     */

    // GPIO44 | GPIO-INPUT | PULS_EMERG_DSP | attivo basso
    GPIO_setPinConfig(GPIO_PIN(PULS_EMERG_DSP));
    GPIO_setDirectionMode(PULS_EMERG_DSP, GPIO_DIR_MODE_IN);

    // GPIO53 | GPIO-INPUT | PULS_STOP_CAR_DSP | attivo basso
    GPIO_setPinConfig(GPIO_53_GPIO53);
    GPIO_setDirectionMode(53, GPIO_DIR_MODE_IN);

    /**
     * segnali sensore di dispersione
     */
    // GPIO20 | GPIO-OUTPUT | START_TEST_LEAKAGE_DSP | attivo basso
    GPIO_setPinConfig(GPIO_PIN(GPIO_TEST_LEAKAGE_DSP));
    GPIO_writePin(GPIO_TEST_LEAKAGE_DSP, 1);
    GPIO_setDirectionMode(GPIO_TEST_LEAKAGE_DSP, GPIO_DIR_MODE_OUT);

    // GPIO3 | GPIO-INPUT | ALLARME_ERROR_LEAK_DSP | attivo alto
    GPIO_setPinConfig(GPIO_PIN(GPIO_LEAK_ERROR_DSP));
    GPIO_setDirectionMode(GPIO_LEAK_ERROR_DSP, GPIO_DIR_MODE_IN);

    // GPIO52 | GPIO-INPUT | ALLARME_DC_30MA_DSP | attivo alto
    GPIO_setPinConfig(GPIO_PIN(GPIO_DC_30MA_DSP));
    GPIO_setDirectionMode(GPIO_DC_30MA_DSP, GPIO_DIR_MODE_IN);

    // GPIO43 | GPIO-INPUT | ALLARME_DC_6MA_DSP | attivo alto
    GPIO_setPinConfig(GPIO_PIN(GPIO_DC_6MA_DSP));
    GPIO_setDirectionMode(GPIO_DC_6MA_DSP, GPIO_DIR_MODE_IN);

    /**
     * gestione rele'
     */

    // GPIO23 | GPIO-OUTPUT | PIN2 DISABLE_SECONDARY_RELAY_DSP alto, impulso a zero 5mS per aprire
    GPIO_setPinConfig(GPIO_PIN(GPIO_DISABLE_SECONDARY_RELAY_DSP));
    GPIO_writePin(GPIO_DISABLE_SECONDARY_RELAY_DSP, 0);
    GPIO_setDirectionMode(GPIO_DISABLE_SECONDARY_RELAY_DSP, GPIO_DIR_MODE_OUT);

    // GPIO22 | GPIO-OUTPUT | PIN98    EN_SECONDARY_RELAY_DSP  alto,impulso a zero 5mS per chiudere
    GPIO_setPinConfig(GPIO_PIN2(GPIO_EN_SECONDARY_RELAY_DSP));
    GPIO_writePin(GPIO_EN_SECONDARY_RELAY_DSP, 0);  //1
    GPIO_setDirectionMode(GPIO_EN_SECONDARY_RELAY_DSP, GPIO_DIR_MODE_OUT);

    // GPIO39 | GPIO_OUTPUT | PIN 66   DISABLE_MAIN_RELAY_DSP  alto, impulso a zero 5mS per aprire
    GPIO_setPinConfig(GPIO_PIN(GPIO_DISABLE_MAIN_RELAY_DSP));
    GPIO_writePin(GPIO_DISABLE_MAIN_RELAY_DSP, 0);
    GPIO_setDirectionMode(GPIO_DISABLE_MAIN_RELAY_DSP, GPIO_DIR_MODE_OUT);

    // GPIO 11 | GPIO_INPUT | PIN 73 EN_MAIN_RELAY_DSP         alto, impulso a zero 5mS per chiudere
    GPIO_setPinConfig(GPIO_PIN(GPIO_EN_MAIN_RELAY_DSP));
    GPIO_writePin(GPIO_EN_MAIN_RELAY_DSP, 0);   //1
    GPIO_setDirectionMode(GPIO_EN_MAIN_RELAY_DSP, GPIO_DIR_MODE_OUT);

    // GPIO58 | GPIO_INPUT |PIN94    MAIN_FAIL_DSP             0-> presenza tensione tra i due relay
    GPIO_setPinConfig(GPIO_58_GPIO58);
    GPIO_setDirectionMode(58, GPIO_DIR_MODE_IN);

    // GPIO57 | GPIO_INPUT |PIN 89   SECONDARY_FAIL_DSP        0-> presenza tensione su presa EV
    GPIO_setPinConfig(GPIO_57_GPIO57);
    GPIO_setDirectionMode(57, GPIO_DIR_MODE_IN);

    // GPIO21 | GPIO_INPUT |PIN 7    MAIN_RELAY_CMD_CHECK      1-> presenza tensione dopo bob.relay (*)
    GPIO_setPinConfig(GPIO_21_GPIO21);
    GPIO_setDirectionMode(21, GPIO_DIR_MODE_IN);

    // GPIO7 | GPIO_INPUT |PIN 57   SECONDARY_RELAY_CMD_CHECK  1-> presenza tensione dopo bob.relay (*)
    GPIO_setPinConfig(GPIO_7_GPIO7);
    GPIO_setDirectionMode(7, GPIO_DIR_MODE_IN);

    /**
     * segnali stato presa
     */

    // GPIO51 | GPIO_INPUT | PIN 48  SHUTTER_OPEN_DSP         1-> shutter aperti (non presente su duosida)
    GPIO_setPinConfig(GPIO_51_GPIO51);
    GPIO_setDirectionMode(51, GPIO_DIR_MODE_IN);

    // GPIO50 | GPIO_INPUT | PIN 42  PLUG_IN_DSP              1-> presa estratta (non presente su duosida)
    GPIO_setPinConfig(GPIO_50_GPIO50);
    GPIO_setDirectionMode(50, GPIO_DIR_MODE_IN);

    // GPIO54 | GPIO_INPUT | PIN69 INTERLOCK_DSP               0-> pernetto inserito (presa bloccata).
    GPIO_setPinConfig(GPIO_PIN(GPIO_INTERLOCK_DSP));
    GPIO_setDirectionMode(GPIO_INTERLOCK_DSP, GPIO_DIR_MODE_IN);

    /**
     * modbus select signals
     */
    // GPIO26 | GPIO_OUTPUT | PIN78    485_RE_ISO  ABILITAZIONE RX ISOLATO // SCIARX attivo basso
    GPIO_setPinConfig(GPIO_PIN(GPIO_MODBUS_485_RE_ISOLATED_DOMESTIC));
    GPIO_writePin(GPIO_MODBUS_485_RE_ISOLATED_DOMESTIC, 1); // disabilitato
    GPIO_setDirectionMode(GPIO_MODBUS_485_RE_ISOLATED_DOMESTIC, GPIO_DIR_MODE_OUT);

    // GPIO25 | GPIO_OUTPUT | PIN 39   485_DE_ISO  ABILITAZIONE TX ISOLATO // SCIATX attivo alto
    GPIO_setPinConfig(GPIO_PIN(GPIO_MODBUS_485_DE_ISOLATED_DOMESTIC));
    GPIO_writePin(GPIO_MODBUS_485_DE_ISOLATED_DOMESTIC, 0); // disabilitato
    GPIO_setDirectionMode(GPIO_MODBUS_485_DE_ISOLATED_DOMESTIC, GPIO_DIR_MODE_OUT);

    // GPIO24 | GPIO_OUTPUT | PIN97    485_RE_INT  ABILITAZIONE RX LOCALE // SCIARX attivo basso
    GPIO_setPinConfig(GPIO_PIN(GPIO_MODBUS_485_RE_INT));
    GPIO_writePin(GPIO_MODBUS_485_RE_INT, 1); // disabilitato
    GPIO_setDirectionMode(GPIO_MODBUS_485_RE_INT, GPIO_DIR_MODE_OUT);

    // GPIO27 | GPIO_OUTPUT | PIN77    485_DE_INT  ABILITAZIONE TX LOCALE // SCIATX attivo alto
    GPIO_setPinConfig(GPIO_PIN(GPIO_MODBUS_485_DE_INT));
    GPIO_writePin(GPIO_MODBUS_485_DE_INT, 0); // disabilitato
    GPIO_setDirectionMode(GPIO_MODBUS_485_DE_INT, GPIO_DIR_MODE_OUT);

    /**
     * configurazione PWM
     */

    // GPIO0 | PWM2A
    GPIO_setPinConfig(GPIO_2_EPWM2_A);
//    ctrl_regs.GPAMUX1.bit.GPIO2 = 1;
//    ctrl_regs.GPAPUD.bit.GPIO2 = GPxPUD_NOPULLUP;

    /**
     * configurazione PWM LED
     */

    // GPIO4 | GPIO_OUTPUT | PWM3A PIN9    LED_Green_PWM_DSP
    GPIO_setPinConfig(GPIO_4_EPWM3_A);

    // GPIO5 | GPIO_OUTPUT | PWM3B PIN10   LED_Red_PWM_DSP
    GPIO_setPinConfig(GPIO_5_EPWM3_B);

    // GPIO6 | GPIO_OUTPUT | PWM4A PIN58   LED_Blue_PWM_DSP
    GPIO_setPinConfig(GPIO_6_EPWM4_A);

    /**
     * configurazione Seriale Microchip Linux via SCI-B
     */

    //
    // GPIO41 is the SCI Rx pin.
    //
    //GPIO_setMasterCore(DEVICE_GPIO_PIN_SCIRXDB, GPIO_CORE_CPU1);
    GPIO_setPinConfig(GPIO_41_SCIB_RX);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCIRXDB, GPIO_DIR_MODE_IN);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_SCIRXDB, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SCIRXDB, GPIO_QUAL_ASYNC);

    //
    // GPIO40 is the SCI Tx pin.
    //
    // GPIO_setMasterCore(DEVICE_GPIO_PIN_SCITXDB, GPIO_CORE_CPU1);
    GPIO_setPinConfig(GPIO_40_SCIB_TX);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCITXDB, GPIO_DIR_MODE_OUT);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_SCITXDB, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SCITXDB, GPIO_QUAL_ASYNC);

}

/**
 * start_pressing_userstop_request
 *
 * @params
 *  conf.userstop_long_press:
 *  conf.userstop_short_press = 500 msec
 *  conf.userstop_long_press = 5 sec
 *  conf.userstop_verylong_press = 10 sec
 *
 * @brief
 *  read button press state, called every cycle in PWM FSM,
 *  every 1 MSEC.
 *
 * @return
 *  1: if pressed and released
 *  0: if released
 *  2: if pressed for a long time
 */
void userstop_button_fsm()
{
    static int persistency_pressed_cnt = -1; // -1 means wait for button release (button stuck issue)
    static int persistenty_released_cnt = 0;

    if (GPIO_readPin(PULS_EMERG_DSP)) { //! BUTTON is PRESSED

        if (persistency_pressed_cnt != -1) {
            if ((persistenty_released_cnt > 0) && (persistenty_released_cnt < 300)) { // fase di "appena" rilasciato
                emit_error(INFO_USERSTOP_PRESSED, USERSTOP_DOUBLE_PRESS);
                persistency_pressed_cnt = -1; // wait for button release
            } else {
                persistency_pressed_cnt++;
            }

            persistenty_released_cnt=0;
        }
    } else { //! BUTTON is RELEASED
        persistenty_released_cnt = min(persistenty_released_cnt + 1, 10000);
        if (persistency_pressed_cnt > 0) {
            emit_error_silent(INFO_USERSTOP_PRESSED, USERSTOP_RELEASED);
        }
        persistency_pressed_cnt = 0; // reset counter
    }

    if (persistency_pressed_cnt > (int)conf.userstop_verylong_press) {
        emit_error(INFO_USERSTOP_PRESSED, USERSTOP_VERYLONG_PRESS);
    } else if (persistency_pressed_cnt > (int)conf.userstop_long_press) {
        emit_error(INFO_USERSTOP_PRESSED, USERSTOP_LONG_PRESS);
    } else if (persistency_pressed_cnt > (int)conf.userstop_short_press) {
        emit_error(INFO_USERSTOP_PRESSED, USERSTOP_SHORT_PRESS);
    }
}

/**
 * Configuration's key
 * I/O configuration = input
 *
 * GPIO 12 -> TRI-PHASE = 0/1 = MONO-PHASE
 */
void ConfigurationKeyPort_Init(void)
{
    EALLOW;
    GpioCtrlRegs.GPAMUX1.bit.GPIO12 = 0;    //! GPIO general purpose
    GpioCtrlRegs.GPAPUD.bit.GPIO12 = 1;     //! Internal pull-up disabled
    GpioCtrlRegs.GPADIR.bit.GPIO12 = 0;     //! input

    GpioCtrlRegs.GPAMUX1.bit.GPIO13 = 0;    //! GPIO general purpose
    GpioCtrlRegs.GPAPUD.bit.GPIO13 = 1;     //! Internal pull-up disabled
    GpioCtrlRegs.GPADIR.bit.GPIO13 = 0;     //! input

    GpioCtrlRegs.GPAMUX1.bit.GPIO14 = 0;    //! GPIO general purpose
    GpioCtrlRegs.GPAPUD.bit.GPIO14 = 1;     //! Internal pull-up disabled
    GpioCtrlRegs.GPADIR.bit.GPIO14 = 0;     //! input

    GpioCtrlRegs.GPAMUX1.bit.GPIO15 = 0;    //! GPIO general purpose
    GpioCtrlRegs.GPAPUD.bit.GPIO15 = 1;     //! Internal pull-up disabled
    GpioCtrlRegs.GPADIR.bit.GPIO15 = 0;     //! input
    EDIS;
}//ConfigurationKeyPort_Init



/**
 * return managed status of button, one of:
 *  USERSTOP_RELEASED,
 *  USERSTOP_SHORT_PRESS,
 *  USERSTOP_LONG_PRESS,
 *  USERSTOP_VERYLONG_PRESS,
 *
 */
//userstop_press_t read_userstop_request() {
//    return userstop_press;
//}

#if 0

// GPIO PORT: A
static const uint32_t GPAMUX1_DEFAULT = 0x00000000;
static const uint32_t GPAMUX2_DEFAULT = 0x00000000;
static const uint32_t GPADIR_DEFAULT = 0x00000000;
static const uint32_t GPAPUD_DEFAULT = 0x00000fff;
static const uint32_t GPACTRL_DEFAULT = 0x00000000;
static const uint32_t GPAQSEL1_DEFAULT = 0x00000000;
static const uint32_t GPAQSEL2_DEFAULT = 0x00000000;

static const uint32_t GPASET_DEFAULT = 0x00000000;
static const uint32_t GPACLEAR_DEFAULT = 0x00000000;

// GPIO PORT: B
static const uint32_t GPBMUX1_DEFAULT = 0x00000000;
static const uint32_t GPBMUX2_DEFAULT = 0x00000000;
static const uint32_t GPBDIR_DEFAULT = 0x00000000;
static const uint32_t GPBPUD_DEFAULT = 0x00030000;
static const uint32_t GPBCTRL_DEFAULT = 0x00000000;
static const uint32_t GPBQSEL1_DEFAULT = 0x00000000;
static const uint32_t GPBQSEL2_DEFAULT = 0x00000000;

static const uint32_t GPBSET_DEFAULT = 0x00000000;
static const uint32_t GPBCLEAR_DEFAULT = 0x00000000;

// AIO PORT
static const uint32_t AIOMUX1_DEFAULT = 0x22202220;

void portdrv_init(void) {
	struct GPIO_CTRL_REGS ctrl_regs;
	struct GPIO_DATA_REGS data_regs;

	// GPIO PORT: A
	data_regs.GPASET.all = GPASET_DEFAULT;
	data_regs.GPACLEAR.all = GPACLEAR_DEFAULT;

	ctrl_regs.GPAMUX1.all = GPAMUX1_DEFAULT;
	ctrl_regs.GPAMUX2.all = GPAMUX2_DEFAULT;

	ctrl_regs.GPADIR.all = GPADIR_DEFAULT;
	ctrl_regs.GPAPUD.all = GPAPUD_DEFAULT;
	ctrl_regs.GPACTRL.all = GPACTRL_DEFAULT;
	ctrl_regs.GPAQSEL1.all = GPAQSEL1_DEFAULT;
	ctrl_regs.GPAQSEL2.all = GPAQSEL2_DEFAULT;

	// GPIO PORT: B
	data_regs.GPBSET.all = GPBSET_DEFAULT;
	data_regs.GPBCLEAR.all = GPBCLEAR_DEFAULT;

	ctrl_regs.GPBMUX1.all = GPBMUX1_DEFAULT;
	ctrl_regs.GPBMUX2.all = GPBMUX2_DEFAULT;

	ctrl_regs.GPBDIR.all = GPBDIR_DEFAULT;
	ctrl_regs.GPBPUD.all = GPBPUD_DEFAULT;
	ctrl_regs.GPBCTRL.all = GPBCTRL_DEFAULT;
	ctrl_regs.GPBQSEL1.all = GPBQSEL1_DEFAULT;
	ctrl_regs.GPBQSEL2.all = GPBQSEL2_DEFAULT;

	// AIO PORT
	ctrl_regs.AIOMUX1.all = AIOMUX1_DEFAULT;

	// USER EDITABLE CODE
	// END USER EDITABLE CODE


	GpioDataRegs.GPASET.all = data_regs.GPASET.all;
	GpioDataRegs.GPACLEAR.all = data_regs.GPACLEAR.all;
	__eallow();
	// GPIO PORT: A
	GpioCtrlRegs.GPAMUX1.all = ctrl_regs.GPAMUX1.all;
	GpioCtrlRegs.GPAMUX2.all = ctrl_regs.GPAMUX2.all;

	GpioCtrlRegs.GPADIR.all = ctrl_regs.GPADIR.all;
	GpioCtrlRegs.GPAPUD.all = ctrl_regs.GPAPUD.all;
	GpioCtrlRegs.GPACTRL.all = ctrl_regs.GPACTRL.all;
	GpioCtrlRegs.GPAQSEL1.all = ctrl_regs.GPAQSEL1.all;
	GpioCtrlRegs.GPAQSEL2.all = ctrl_regs.GPAQSEL2.all;

	GpioCtrlRegs.GPBDIR.all = ctrl_regs.GPBDIR.all;
	GpioCtrlRegs.GPBPUD.all = ctrl_regs.GPBPUD.all;

	GpioCtrlRegs.GPBCTRL.all = ctrl_regs.GPBCTRL.all;
	GpioCtrlRegs.GPBQSEL1.all = ctrl_regs.GPBQSEL1.all;
	GpioCtrlRegs.GPBQSEL2.all = ctrl_regs.GPBQSEL2.all;

	// AIO PORT
	GpioCtrlRegs.AIOMUX1.all = ctrl_regs.AIOMUX1.all;

    portdrv_driverlib();

	__edis();
}
#endif

