/*
 * relay_fsm.h
 *
 *  Created on: 09 apr 2021
 *      Author: giulio.marescotti
 */

#include <stdbool.h>

#ifndef SOURCES_BSW_FSM_RELAY_FSM_H_
#define SOURCES_BSW_FSM_RELAY_FSM_H_

#define RELAY_CLOSE                 1
#define RELAY_OPEN                  0
#define IS_OLD_BOARD_TYPE()         GPIO_readPin(BOARD_TYPE_KEY)
#define Set_main_relay(x)           GPIO_writePin(GPIO_EN_MAIN_RELAY_DSP, x)
#define Set_secondary_relay(x)      GPIO_writePin(GPIO_EN_SECONDARY_RELAY_DSP, x)


extern void old_relay_fsm(void);
extern void new_relay_fsm(void);
extern void cmd_close_relay(int);
extern void cmd_open_relay(int);

typedef enum {
//    FSM_RELAY_IDLE,
    STATUS_RELAY_OPENED,
    STATUS_RELAY_CLOSED,
    STATUS_RELAY_ERROR,
    // STATUS_RELAY_NONE,
} relay_status_t;

typedef enum {
    FSM_RELAY_IDLE=0,

    FSM_RELAY_CLOSING_MAIN,
    FSM_RELAY_OPENING_MAIN,

    FSM_RELAY_CLOSING_SECONDARY,
    FSM_RELAY_OPENING_SECONDARY,

    FSM_RELAY_OPENED,
    FSM_RELAY_CLOSED,
    FSM_RELAY_ERROR,
} relay_status_fsm_t;

extern bool relays_safely_closed;
extern relay_status_t relay_status;
extern relay_status_fsm_t relay_status_fsm;

static inline void reset_relay_fsm() { relay_status_fsm = FSM_RELAY_IDLE; }

#endif /* SOURCES_BSW_FSM_RELAY_FSM_H_ */
