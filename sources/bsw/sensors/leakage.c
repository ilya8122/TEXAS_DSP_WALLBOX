/*
 * leakage.c
 *
 * Differential Current Sensor for IC-CPD: VAC-VACUUMSCHMELZE
 *  Item no.: T60404-N4641-X900
 *  [https://vacuumschmelze.de/Assets-Web/4641-X900.pdf]
 * acc. to the standard IEC62752-2016
 *
 * INPUT:
 *
 *      +--------+----------------------------------------------------------------------------+
 *      | PIN 2  | TEST_LEAKAGE_DSP/TEST-IN (refer to Fig. 2)                                 |
 *      |        |  A function test including an offset measurement (this value is stored in  |
 *      |        |  EEPROM for further calculation) is activated if this PIN is connected to  |
 *      |        |  GND for a period of 30ms to 1.2s. If the PIN is set to GND less than      |
 *      |        |  30ms or more than 1.2s, no function test will be performed.               |
 *      |        |  Attention: During the functional test and offset measurement, no          |
 *      |        |  differential current may flow.                                            |
 *      |        |  To ensure high accuracy of the sensor this test should be activated at    |
 *      |        |  regular intervals (e.g. at startup, before measuring�).                   |
 *      |        |  If a push-pull switch is used, the voltage range must be 0V�5V.           |
 *      +--------+----------------------------------------------------------------------------+
 *
 * OUTPUT:
 *
 *      +--------+---------------------------------------------------------------------------------------------------------------+
 *      | PIN 1  | LEAK_ERROR_DSP/ERROR-OUT (open collector output)                                                              |
 *      |        |  If no system fault is detected, the output PIN 1 is a low level (GND). If a                                  |
 *      |        |  system fault is detected, PIN 1 is high impedance. In this case, PINs 3                                      |
 *      |        |  and 4 will be set to a high impedance state (see tab. 1).                                                    |
 *      +--------+---------------------------------------------------------------------------------------------------------------+
 *      | PIN 3  | DC_6MA_DSP/X6-OUT (open collector output)                                                                     |
 *      |        |  If the residual current is below 6mA dc and no system fault occurs the                                       |
 *      |        |  output on PIN 3 is a low level (GND). In any other case output PIN 3 is                                      |
 *      |        |  in a high impedance state. If PIN 4 is high impedance, PIN 3 will also be                                    |
 *      |        |  set to high impedance (see tab. 1).                                                                          |
 *      +--------+---------------------------------------------------------------------------------------------------------------+
 *      | PIN 4  | AC_30MA_DSP/X30-OUT (open collector output)                                                                   |
 *      |        |  If the residual current is below the 30mA rms and no system fault                                            |
 *      |        |  occurs the output on PIN 4 is a low level (GND). In any other case PINs                                      |
 *      |        |  3 and 4 is in a high impedance state (see tab. 1).                                                           |
 *      +--------+---------------------------------------------------------------------------------------------------------------+
 *
 *
 * GPIO available for accessing chip:
 *
 *  GPIO_TEST_LEAKAGE_DSP OUT (attivo basso)
 *  GPIO_LEAK_ERROR_DSP   IN
 *  GPIO_DC_30MA_DSP      IN
 *  GPIO_DC_6MA_DSP       IN
 *
 *  Created on: 14 apr 2021
 *      Author: giulio.marescotti
 */

#include "leakage.h"

#include <stdbool.h>
#include "driverlib/gpio.h"

#include "drv/portdrv/portdrv.h"
#include "bsw/errors/interface.h"
#include "drv/candrv/cantools_c2000.h"

static bool flag_start_test_leakage = false;

typedef enum ____ {
    TEST_STATUS_M1,
    TEST_STATUS_M1_M2,
    TEST_STATUS_IDLE,
} test_status_t;

leakage_fsm_status_t leakage_fsm_status = FSM_LEAKAGE_IDLE;

static bool b_reset_leakage_fsm = false;

static bool check_runtime_fault() {
    if (GPIO_readPin(GPIO_LEAK_ERROR_DSP)) return true;
    if (GPIO_readPin(GPIO_DC_30MA_DSP)) return true;
    if (GPIO_readPin(GPIO_DC_6MA_DSP)) return true;
    return false;
}

static bool check_status(test_status_t status) {
    bool ret;
    switch (status) {
    case TEST_STATUS_M1: //!< 6ma !30ma
        ret = GPIO_readPin(GPIO_DC_6MA_DSP) & !GPIO_readPin(GPIO_DC_30MA_DSP);
        break;
    case TEST_STATUS_M1_M2: //!< 6ma & 30ma
        ret = GPIO_readPin(GPIO_DC_6MA_DSP) & GPIO_readPin(GPIO_DC_30MA_DSP);
        break;
    case TEST_STATUS_IDLE: //!< !6ma & !30ma
        ret = !GPIO_readPin(GPIO_DC_6MA_DSP) & !GPIO_readPin(GPIO_DC_30MA_DSP);
        break;
    }
    return ret;
}
/**
 * check that test status is evolving as expected
 *
 * return:
 *  1: status has evolved properly
 *  0: status not changed yet
 *  -1: error when:
 *    - timeout waiting for next_status
 *    - initial status not pre_status
 */
static int has_test_status_transited_within_timeout(int status_persistency, test_status_t pre_status, test_status_t next_status, int timeout) {
    timeout += 500; //!< time margin to typical value

//    if (status_persistency == 0) { // first time
//        if (!check_status(pre_status)) { //!< pre-status should be true at beginning
//            return -1;
//        }
//    }

    if (status_persistency > timeout)
        return -1;

    if ((status_persistency > 1) && (check_status(next_status)))
        return 1;

    if (!check_status(pre_status))
        return -1;

    return 0;
}

/**
 * start the autotest function for leakage
 */
void start_leakage_test() {
    flag_start_test_leakage = true;
}

void reset_leakage_fsm(void) {
    b_reset_leakage_fsm = true;
}

/**
 * run finite state machine for leakage control
 *
 * chiamata ogni 1msec (1khz)
 */
void run_leakage_fsm(void) {
    static bool entry = false;
    static leakage_fsm_status_t old_leakage_fsm_status = (leakage_fsm_status_t)-1;
    static int status_persistency = 0; // number of ms status does not change

    entry = (leakage_fsm_status != old_leakage_fsm_status);
    old_leakage_fsm_status = leakage_fsm_status;

    if (entry) {
        status_persistency = 0;
        send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
        emit_error(INFO_CHANGE_LEAKAGE_STATUS, leakage_fsm_status);
    } else {
        status_persistency++;
    }

    switch (leakage_fsm_status) {

    case FSM_LEAKAGE_IDLE:
        // check for 6ma/30ma errors even when not performing leakage test
        if (check_runtime_fault()) {
            leakage_fsm_status = FSM_LEAKAGE_ERROR;
            break;
        }
        if (flag_start_test_leakage) {
            GPIO_writePin(GPIO_TEST_LEAKAGE_DSP, 0);
            flag_start_test_leakage = false;
            leakage_fsm_status = FSM_LEAKAGE_START_TEST;
        }
        break;

    case  FSM_LEAKAGE_START_TEST:
        //!< if passed time t1 (set to halfway limits of leakage test signal validity, 40ms - 1,2s)
        //!< (msec unit for every numbers)
        if ((status_persistency+1) >= (1200-30)/2) {
            GPIO_writePin(GPIO_TEST_LEAKAGE_DSP, 1); // end of start-test stimulus
            leakage_fsm_status = FSM_LEAKAGE_WAIT_FOR_M1;
        }
        break;

    case FSM_LEAKAGE_WAIT_FOR_M1:
        //!< M1 should start within timeout t2=700ms
        switch (has_test_status_transited_within_timeout(status_persistency, TEST_STATUS_IDLE, TEST_STATUS_M1, 900 /* 700 / * t1 */)) {
        case 1: // ok
            leakage_fsm_status = FSM_LEAKAGE_WAIT_FOR_M2;
            break;
        case -1:
            leakage_fsm_status = FSM_LEAKAGE_ERROR;
            break;
        }
        break;

    case FSM_LEAKAGE_WAIT_FOR_M2:
        //!< M2 should start within timeout t3=700ms
        switch (has_test_status_transited_within_timeout(status_persistency, TEST_STATUS_M1, TEST_STATUS_M1_M2, 900 /* 700 / * t3 */)) {
        case 1:
            leakage_fsm_status = FSM_LEAKAGE_WAIT_FOR_TEST_TO_FINISH;
            break;
        case -1: // timeout
            leakage_fsm_status = FSM_LEAKAGE_ERROR;
            break;
        }
        break;

    case FSM_LEAKAGE_WAIT_FOR_TEST_TO_FINISH:
        //!< M1|M2 should stop within timeout t4=600ms
        switch (has_test_status_transited_within_timeout(status_persistency, TEST_STATUS_M1_M2, TEST_STATUS_IDLE, 800 /* 600 / * t4 */)) {
        case 1:
            leakage_fsm_status = FSM_LEAKAGE_IDLE;
            emit_error(INFO_TEST_LEAKAGE_OK);
            break;
        case -1: // timeout
            leakage_fsm_status = FSM_LEAKAGE_ERROR;
            break;
        }
        break;

     case FSM_LEAKAGE_ERROR:
         if (entry) {
             emit_error(ERROR_LEAKAGE);
         }

         if (b_reset_leakage_fsm) {
             b_reset_leakage_fsm = false;
             leakage_fsm_status = FSM_LEAKAGE_IDLE;
         }
         break;

     default:
         break;
    }
}

