/*
 * lock_engine.c
 *
 *  Created on: 19 apr 2021
 *      Author: giulio.marescotti
 */



#include "lock_engine_fsm.h"
#include <stdbool.h>
#include "driverlib/gpio.h"
#include "portdrv.h"
#include "bsw/errors/interface.h"
#include "drv/candrv/cantools_c2000.h"
#include "bsw/Configuration/configuration.h"
#include "uid.h"

#include "relay_fsm.h"

lock_engine_status_fsm_t lock_engine_status_fsm = FSM_LOCK_ENGINE_OPENING;

static enum {
    command_apri_lock,
    command_chiudi_lock,
    command_none
} command = command_none;

void cmd_close_lock(void) {
    command = command_chiudi_lock;
}

void cmd_open_lock(void) {
    command = command_apri_lock;
}

inline void release_lock(void) {
    GPIO_writePin(GPIO_LOCK_CLOSE, 0);
    GPIO_writePin(GPIO_LOCK_OPEN, 0);
}

static bool is_lock_closed(void) {
    return GPIO_readPin(GPIO_INTERLOCK_DSP) == 0;
}

lock_engine_status_fsm_t GetLockEngine_fsm() { return lock_engine_status_fsm; }

/**
 * FSM per comandare il motorino di chiusura del connettore verso la macchina
 */
void lock_engine_fsm() {
    static lock_engine_status_fsm_t old_status = (lock_engine_status_fsm_t)-1;
    static uint32_t state_persistency=0;
    bool entry;

    if (old_status!=lock_engine_status_fsm) {
        entry = true;
        state_persistency=0;
        old_status = lock_engine_status_fsm;
        send_asynchronous_mailbox(CANTOOLS_FINITE_STATE_MACHINES_TX_MAILBOX);
        emit_error(INFO_CHANGE_LOCK_STATUS, lock_engine_status_fsm);
    } else {
        entry = false;
        state_persistency++;
    }

    switch (lock_engine_status_fsm) {
    case FSM_LOCK_ENGINE_IDLE:
        if (entry) {
            release_lock();
        }
        if (command == command_chiudi_lock) {
            lock_engine_status_fsm = FSM_LOCK_ENGINE_CLOSING;
        }
        if (command == command_apri_lock) {
            lock_engine_status_fsm = FSM_LOCK_ENGINE_OPENING;
        }
        command = command_none;
        break;

    case FSM_LOCK_ENGINE_CLOSING:
        if ((!conf.has_plug_lockengine) || (get_unique_device_number()->missing_lock_engine))
        {
            lock_engine_status_fsm = FSM_LOCK_ENGINE_CLOSED;
        }
        else
        {
            if (entry) {
                GPIO_writePin(GPIO_LOCK_CLOSE, 1);
            }
            if (is_lock_closed()) {
                lock_engine_status_fsm = FSM_LOCK_ENGINE_CLOSED;
            }
            if (state_persistency > 5000) { // 5 seconds max time for lock to close
                lock_engine_status_fsm = FSM_LOCK_ENGINE_ERROR;
            }
        }
        break;

    case FSM_LOCK_ENGINE_OPENING:
        if ((!conf.has_plug_lockengine) || (get_unique_device_number()->missing_lock_engine))
        {
            lock_engine_status_fsm = FSM_LOCK_ENGINE_OPENED;
        }
        else
        {
            if ((relay_status == STATUS_RELAY_OPENED) || (relay_status == STATUS_RELAY_ERROR) || (state_persistency > 1000)) {
                lock_engine_status_fsm = FSM_LOCK_ENGINE_SAFE_OPENING;
            }
        }
        break;

    case FSM_LOCK_ENGINE_SAFE_OPENING:
        if (entry) {
            GPIO_writePin(GPIO_LOCK_OPEN, 1);
        }
        if (state_persistency > 2500) { // era 5 seconds..
            lock_engine_status_fsm = FSM_LOCK_ENGINE_OPENED;
        }
        break;

    case FSM_LOCK_ENGINE_CLOSED:
        if (entry) {
            release_lock();
            //emit_error(INFO_CHANGE_LOCK_STATUS, FSM_LOCK_ENGINE_CLOSED);
        }
        if (command == command_apri_lock) {
            lock_engine_status_fsm = FSM_LOCK_ENGINE_OPENING;
        }
        command = command_none;
        break;

    case FSM_LOCK_ENGINE_OPENED:
        if (entry) {
            release_lock();
            //emit_error(INFO_CHANGE_LOCK_STATUS, FSM_LOCK_ENGINE_OPENED);
        }
        if (command == command_chiudi_lock) {
            lock_engine_status_fsm = FSM_LOCK_ENGINE_CLOSING;
        }
        command = command_none;
        break;

    case FSM_LOCK_ENGINE_ERROR:
        if (entry) {
            release_lock();
            emit_error(ERROR_LOCK_ENGINE);
        }
        break;
    }
}



