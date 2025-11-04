/*
 * lock_engine.h
 *
 *  Created on: 19 apr 2021
 *      Author: giulio.marescotti
 */

#ifndef SOURCES_BSW_FSM_LOCK_ENGINE_FSM_H_
#define SOURCES_BSW_FSM_LOCK_ENGINE_FSM_H_

/**
 * FSM per comandare il motorino di chiusura del connettore verso la macchina
 */
void lock_engine_fsm();

void cmd_close_lock(void);

void cmd_open_lock(void);

/**
 * list of status of the FSM
 */
typedef enum {
    FSM_LOCK_ENGINE_IDLE=0,

    FSM_LOCK_ENGINE_CLOSING,
    FSM_LOCK_ENGINE_OPENING,
    FSM_LOCK_ENGINE_SAFE_OPENING,

    FSM_LOCK_ENGINE_OPENED,
    FSM_LOCK_ENGINE_CLOSED,

    FSM_LOCK_ENGINE_ERROR,
} lock_engine_status_fsm_t;

extern lock_engine_status_fsm_t lock_engine_status_fsm;

lock_engine_status_fsm_t GetLockEngine_fsm();

static inline void reset_lock_fsm() { lock_engine_status_fsm = FSM_LOCK_ENGINE_IDLE; }

#endif /* SOURCES_BSW_FSM_LOCK_ENGINE_FSM_H_ */
