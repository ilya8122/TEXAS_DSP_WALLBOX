/*
 * leakage.h
 *
 *  Created on: 14 apr 2021
 *      Author: giulio.marescotti
 */

#ifndef SOURCES_BSW_SENSORS_LEAKAGE_H_
#define SOURCES_BSW_SENSORS_LEAKAGE_H_

typedef enum __ {
    FSM_LEAKAGE_IDLE=0,
    FSM_LEAKAGE_START_TEST,
    FSM_LEAKAGE_WAIT_FOR_M1,
    FSM_LEAKAGE_WAIT_FOR_M2,
    FSM_LEAKAGE_WAIT_FOR_TEST_TO_FINISH,
    FSM_LEAKAGE_ERROR,
} leakage_fsm_status_t;

extern leakage_fsm_status_t leakage_fsm_status;

/**
 * start the autotest function for leakage
 */
void start_leakage_test();

/**
 * run finite state machine for leakage control
 */
void run_leakage_fsm(void);

/**
 * reset the status of FSM
 *
 * called to exit error status
 */
void reset_leakage_fsm(void);

#endif /* SOURCES_BSW_SENSORS_LEAKAGE_H_ */
