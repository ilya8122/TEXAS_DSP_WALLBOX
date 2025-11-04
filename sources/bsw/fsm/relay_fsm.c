/*
 * relay_fsm.c
 *
 *  Created on: 09 apr 2021
 *      Author: giulio.marescotti
 */

#include "relay_fsm.h"
#include <stdbool.h>
#include "driverlib/gpio.h"
#include "portdrv.h"
#include "bsw/errors/interface.h"
#include "drv/candrv/cantools_c2000.h"
#include "bsw/Configuration/configuration.h"
#include "uid.h"

relay_status_t relay_status = STATUS_RELAY_OPENED;

relay_status_fsm_t relay_status_fsm = FSM_RELAY_IDLE;
bool relays_safely_closed = false;

// relay command => 0: closed, 1: opened
#define port_close_main_relay(onoff)      GPIO_writePin(GPIO_EN_MAIN_RELAY_DSP, onoff)
#define port_open_main_relay(onoff)       GPIO_writePin(GPIO_DISABLE_MAIN_RELAY_DSP, onoff)
#define port_close_secondary_relay(onoff) GPIO_writePin(GPIO_EN_SECONDARY_RELAY_DSP, onoff)
#define port_open_secondary_relay(onoff)  GPIO_writePin(GPIO_DISABLE_SECONDARY_RELAY_DSP, onoff)



#define MAX_WAIT_RELAY_OPENCLOSE 5000 //!< maximum delay for relay to open/close [ms]


/**
 * feedback read of main relay status
 *
 * @param
 *  is_open: expected state of relay (0 closed, 1 opened)
 *
 * @return true if relay is properly opened or closed
 */
static inline bool port_read_main_check(bool is_open) {
    // force check replay ok
    if (get_unique_device_number()->without_230V_power) {
        return true;
    }
    if (is_open) // return true if cmd and output are zero voltage
        return (GPIO_readPin(GPIO_MAIN_RELAY_CMD_CHECK) == 1) && (GPIO_readPin(GPIO_MAIN_FAIL_DSP) == 1);
    else         // return true if cmd and output are hi voltage
        return (GPIO_readPin(GPIO_MAIN_RELAY_CMD_CHECK) == 0) && (GPIO_readPin(GPIO_MAIN_FAIL_DSP) == 0);
}

/**
 * feedback read of secondary relay status
 *
 * @param
 *  is_open: expected state of relay (0 closed, 1 opened)
 *
 * @return true if relay is properly opened or closed
 */
static inline bool port_read_secondary_check(bool is_open) {

    bool ret;

    if (get_unique_device_number()->without_230V_power) {
        return true;
    }

    if(!conf.has_plug_lockengine)
    {
        if (is_open) // return true if cmd and output are zero voltage
        {
            ret = (GPIO_readPin(GPIO_SECONDARY_RELAY_CMD_CHECK) == 1) && (GPIO_readPin(GPIO_SECONDARY_FAIL_DSP) == 1);
        }
        else         // return true if cmd and output are hi voltage
        {
            ret = (GPIO_readPin(GPIO_SECONDARY_RELAY_CMD_CHECK) == 0) && (GPIO_readPin(GPIO_SECONDARY_FAIL_DSP) == 0);
        }
    }
    else
    {
        ret = true; //(is_open == true) ? (ret = true) : (ret = false);
    }

/*RV
    if(conf.phase_is_triphase)
    {
        if (is_open) // return true if cmd and output are zero voltage
        {
            ret = (GPIO_readPin(GPIO_SECONDARY_RELAY_CMD_CHECK) == 1) && (GPIO_readPin(GPIO_SECONDARY_FAIL_DSP) == 1);
        }
        else         // return true if cmd and output are hi voltage
        {
            ret = (GPIO_readPin(GPIO_SECONDARY_RELAY_CMD_CHECK) == 0) && (GPIO_readPin(GPIO_SECONDARY_FAIL_DSP) == 0);
        }
    }
    else
    {
        ret = true; //(is_open == true) ? (ret = true) : (ret = false);
    }
*/
    return ret;
}//port_read_secondary_check

//#define port_read_main_fail_dsp()  GPIO_readPin(GPIO_MAIN_FAIL_DSP)
//#define port_read_secondary_fail_dsp()  GPIO_readPin(GPIO_SECONDARY_FAIL_DSP)

typedef enum {
    CMD_CLOSE_RELAYS,
    CMD_OPEN_RELAYS,
    CMD_NONE_RELAYS,
} cmd_relays_t;

static cmd_relays_t cmd_relays = CMD_NONE_RELAYS;
static int switch_delay = 0;

/**
 * comando di chiusura rele'
 * si applica un ritardo in ms
 */
void cmd_close_relay(int _switch_delay) {
    cmd_relays = CMD_CLOSE_RELAYS;
    switch_delay = _switch_delay;
}

/**
 * comando di apertura rele'
 * si applica un ritardo in ms
 */
void cmd_open_relay(int _switch_delay) {
    if (relay_status != STATUS_RELAY_OPENED) {
        relays_safely_closed = false;
        cmd_relays = CMD_OPEN_RELAYS;
        switch_delay = _switch_delay;
    }
}

static inline release_all_relays() {
    //!< release all relays
    if(IS_OLD_BOARD_TYPE()) {
        port_close_main_relay(1);
        port_open_main_relay(1);
        port_close_secondary_relay(1);
        port_open_secondary_relay(1);
    } else {
        Set_main_relay(RELAY_OPEN);
        Set_secondary_relay(RELAY_OPEN);
    }
}

STATIC INLINE CHECK_STATE_IS_TRANSITING(uint32_t state_peristency, uint32_t max_persistency) {
    if (state_peristency > max_persistency) {
        // signal error reason
        relay_status_fsm = FSM_RELAY_ERROR; // relay are not in a known state

        release_all_relays(); //!< release all relays
    }
}

/**
 * when FSM is IDLE continuously checks
 * that return signals are as expected
 */
STATIC INLINE bool fail_safety_check() {
    static int persistent_error_counter = 0;
    bool ret;

    // check that relay is previously open
    if (relay_status == STATUS_RELAY_CLOSED) {
        if (port_read_main_check(0 /* is_open */) && port_read_secondary_check(0 /* is_open */)) { // SWREQ003
            ret = true;
        } else {
            ret = false;
        }
    }
    else if (relay_status == STATUS_RELAY_OPENED) {
        if (port_read_main_check(1 /* is_open */) && port_read_secondary_check(1 /* is_open */)) { // SWREQ003
            ret = true;
        } else {
            ret = false;
        }
    } else {
        ret = true; // during transitions declare relay as working safely
    }

    if (!ret) {
        if (persistent_error_counter > 5) {
            ret = false;
        } else {
            ret = true;
        }
    } else {
        persistent_error_counter = 0;
    }
    return ret;
}

/**
 * FSM per comandare chiusura rele' verso il carico
 *  chiamata ogni millisecondo
 */
void old_relay_fsm() {
    static relay_status_fsm_t old_status = (relay_status_fsm_t)-1;
    static uint32_t state_peristency=0;
    bool entry;

    if (old_status != relay_status_fsm) {
        entry = true;
        state_peristency=0;
        old_status = relay_status_fsm;
        send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
        emit_error(INFO_CHANGE_RELAY_STATUS, relay_status_fsm);
    } else {
        entry = false;
        state_peristency++;
    }

    switch (relay_status_fsm) {

    case FSM_RELAY_IDLE:
        if (entry) {
            release_all_relays(); //!< release all relays
        }

        if (!fail_safety_check()) {
            relay_status_fsm = FSM_RELAY_ERROR;
        }

        if (switch_delay <= 0) {
            switch (cmd_relays) {
            case CMD_CLOSE_RELAYS:
                relay_status_fsm = FSM_RELAY_CLOSING_MAIN;
                cmd_relays = CMD_NONE_RELAYS;
                break;
            case CMD_OPEN_RELAYS:
                relay_status_fsm = FSM_RELAY_OPENING_SECONDARY;
                cmd_relays = CMD_NONE_RELAYS;
                break;
            }
        } else {
            switch_delay--;
        }
        break;

    ////////// MAIN TRANSITION STATUS

    case FSM_RELAY_CLOSING_MAIN:
        if (entry) {
            port_close_main_relay(0); // start impulse to close relay
            break;
        }

        // check that relay is actually closed
        if (port_read_main_check(0 /* is_open */)) { // SWREQ003: Se tutto va bene leggera' 1 se relay aperto e  0 se relay chiuso
            port_close_main_relay(1); // stop impulse to release relay
            relay_status_fsm = FSM_RELAY_CLOSING_SECONDARY;
        }
        CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
        break;

    case FSM_RELAY_OPENING_MAIN:
        if (entry) {
            port_open_main_relay(0); // start impulse to close relay
            break;
        }

        port_open_main_relay(1); // stop impulse to release relay
        // check that relay is actually opened
        if (port_read_main_check(1 /* is_open */)) { // SWREQ003: Se tutto va bene si legger� 1 se rel� aperto e  0 se rel� � chiuso
            relay_status_fsm = FSM_RELAY_OPENED;
        }
        CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
        break;

    ////////// SECONDARY TRANSITION STATUS

    case FSM_RELAY_CLOSING_SECONDARY:
        if (entry) {
            port_close_secondary_relay(0); // start impulse to close relay
            break;
        }

        // check that relay is actually closed
        if (port_read_secondary_check(0 /* is_open */)) { // SWREQ003: Se tutto va bene si legger� 1 se rel� aperto e  0 se rel� � chiuso
            port_close_secondary_relay(1); // stop impulse to release relay
            relay_status_fsm = FSM_RELAY_CLOSED;
        }
        CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
        break;

    case FSM_RELAY_OPENING_SECONDARY:
        if (entry) {
            port_open_secondary_relay(0); // start impulse to close relay
            break;
        }

        port_open_secondary_relay(1); // stop impulse to release relay

        // check that relay is actually opened
        if (port_read_secondary_check(1 /* is_open */)) { // SWREQ003: Se tutto va bene si leggera' 1 se relay aperto e  0 se relay chiuso
            relay_status_fsm = FSM_RELAY_OPENING_MAIN;
        }
        CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
        break;

    ///////// OVERALL STATUS OUT => relay_status

    case FSM_RELAY_CLOSED:
        relay_status = STATUS_RELAY_CLOSED;
        relay_status_fsm = FSM_RELAY_IDLE;
        //emit_error(INFO_CHANGE_RELAY_STATUS, FSM_RELAY_CLOSED);
        relays_safely_closed = true;
        break;

    case FSM_RELAY_OPENED:
        relay_status = STATUS_RELAY_OPENED;
        relay_status_fsm = FSM_RELAY_IDLE;
        //emit_error(INFO_CHANGE_RELAY_STATUS, FSM_RELAY_OPENED);
        break;

    case FSM_RELAY_ERROR:
        relays_safely_closed = false;
        if (entry) {
            port_open_main_relay(0); // start impulse to open relay
            port_open_secondary_relay(0); // start impulse to open relay
            emit_error(ERROR_RELAY);
            break;
        }
        port_open_main_relay(1); // stop impulse to release relay
        port_open_secondary_relay(1); // stop impulse to release relay

        // signal this error somehow
        relay_status = STATUS_RELAY_ERROR;
        //!< restart FSM and emit the error
        //! no aspetto che reset globale resetti lo stato di tutte le FSM
        // relay_status_fsm = FSM_RELAY_IDLE;
        // APRIRE I RELAY!
        break;

        default:
            break;
    }
}//old_relay_fsm

#define WAITING_TIME_ms     100  //! tempo di attesa in [ms] per segnale stabile
void new_relay_fsm() {
    static relay_status_fsm_t old_status = (relay_status_fsm_t)-1;
    static uint32_t state_peristency=0;
    bool entry;

    if (old_status != relay_status_fsm) {
        entry = true;
        state_peristency=0;
        old_status = relay_status_fsm;
        send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
        emit_error(INFO_CHANGE_RELAY_STATUS, relay_status_fsm);
    } else {
        entry = false;
        state_peristency++;
    }

    switch (relay_status_fsm) {

        case FSM_RELAY_IDLE:

            if (!fail_safety_check()) {
                relay_status_fsm = FSM_RELAY_ERROR;
            }

            if (--switch_delay <= 0) {
                switch_delay = 0;
                switch (cmd_relays) {
                case CMD_CLOSE_RELAYS:
                    relay_status_fsm = FSM_RELAY_CLOSING_MAIN;
                    cmd_relays = CMD_NONE_RELAYS;
                    break;
                case CMD_OPEN_RELAYS:
                    if (!conf.has_plug_lockengine) {
                        relay_status_fsm = FSM_RELAY_OPENING_SECONDARY;
                    } else {
                        relay_status_fsm = FSM_RELAY_OPENING_MAIN;
                    }
                    cmd_relays = CMD_NONE_RELAYS;
                    break;
                }
            }
            break;

        ////////// MAIN TRANSITION STATUS

        case FSM_RELAY_CLOSING_MAIN:
            if (entry) {
                Set_main_relay(RELAY_CLOSE);
                break;
            }

            // check that relay is actually closed
            if (port_read_main_check(0 /* is_open */) && (state_peristency > WAITING_TIME_ms)) { // SWREQ003: Se tutto va bene leggera' 1 se relay aperto e  0 se relay chiuso
                relay_status_fsm = FSM_RELAY_CLOSING_SECONDARY;
            }
            CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
            break;

        case FSM_RELAY_OPENING_MAIN:
            if (entry) {
                Set_main_relay(RELAY_OPEN);
                break;
            }

            // check that relay is actually opened
            if (port_read_main_check(1 /* is_open */) && (state_peristency > WAITING_TIME_ms)) { // SWREQ003: Se tutto va bene leggera' 1 se relay aperto e  0 se relay chiuso
                relay_status_fsm = FSM_RELAY_OPENED;
            }
            CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
            break;

        ////////// SECONDARY TRANSITION STATUS

        case FSM_RELAY_CLOSING_SECONDARY:
            if (entry) {
                Set_secondary_relay(RELAY_CLOSE); // start impulse to close relay
                break;
            }

            // check that relay is actually closed
            if (port_read_secondary_check(0 /* is_open */) && (state_peristency > WAITING_TIME_ms)) { // SWREQ003: Se tutto va bene leggera' 1 se relay aperto e  0 se relay chiuso
                relay_status_fsm = FSM_RELAY_CLOSED;
                Set_secondary_relay(RELAY_CLOSE);
            }
            CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
            break;

        case FSM_RELAY_OPENING_SECONDARY:
            if (entry) {
                Set_secondary_relay(RELAY_OPEN); // start impulse to close relay
                break;
            }

            // check that relay is actually opened
            if (port_read_secondary_check(1 /* is_open */) && (state_peristency > WAITING_TIME_ms)) { // SWREQ003: Se tutto va bene si leggera' 1 se relay aperto e  0 se relay chiuso
                relay_status_fsm = FSM_RELAY_OPENING_MAIN;
                Set_secondary_relay(RELAY_OPEN);
            }
            CHECK_STATE_IS_TRANSITING(state_peristency, MAX_WAIT_RELAY_OPENCLOSE);
            break;

        ///////// OVERALL STATUS OUT => relay_status

        case FSM_RELAY_CLOSED:
            relay_status = STATUS_RELAY_CLOSED;
            relay_status_fsm = FSM_RELAY_IDLE;
            //emit_error(INFO_CHANGE_RELAY_STATUS, FSM_RELAY_CLOSED);

            Set_main_relay(RELAY_CLOSE);
            Set_secondary_relay(RELAY_CLOSE);

            relays_safely_closed = true;
            break;

        case FSM_RELAY_OPENED:
            relay_status = STATUS_RELAY_OPENED;
            relay_status_fsm = FSM_RELAY_IDLE;

            Set_main_relay(RELAY_OPEN);
            Set_secondary_relay(RELAY_OPEN);
            relays_safely_closed = false;
            //emit_error(INFO_CHANGE_RELAY_STATUS, FSM_RELAY_OPENED);
            break;

        case FSM_RELAY_ERROR:
            relays_safely_closed = false;
            if (entry) {
                Set_main_relay(RELAY_OPEN); // start impulse to open relay
                Set_secondary_relay(RELAY_OPEN); // start impulse to open relay
                emit_error(ERROR_RELAY);
                break;
            }
            // signal this error somehow
            relay_status = STATUS_RELAY_ERROR;
            //!< restart FSM and emit the error
            //! no aspetto che reset globale resetti lo stato di tutte le FSM
            // relay_status_fsm = FSM_RELAY_IDLE;
            // APRIRE I RELAY!
            break;

        default:
            break;
    }
}//new_relay_fsm

