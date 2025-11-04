#ifndef TIMERDRV_H
#define TIMERDRV_H

#include <stdint.h>

extern volatile uint32_t task_counter;

//#include "timerdrv.h"

#include <stdbool.h>

//#include "DSP28x_Project.h"

extern void timerdrv_setup(void);

extern void timerdrv_start(void);

extern void timerdrv_stop(void);

extern int timerdrv_expired(void);

extern int timerdrv_timeout(int timeout);

extern uint32_t timerdrv_get(void);

//extern void timerdrv_clear(void);

#endif // TIMERDRV_H
