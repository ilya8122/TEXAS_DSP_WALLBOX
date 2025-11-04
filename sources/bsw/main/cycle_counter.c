/*
 * cycle_counter.c
 *
 *  Created on: 16 apr 2021
 *      Author: giulio.marescotti
 *
 *  copiato da [https://software-dl.ti.com/C2000/docs/optimization_guide/phase2.html]
 *
 */


#include "cycle_counter.h"
#include "driverlib/cputimer.h"

#include "bsw/errors/interface.h"

#define CPUTIMER_MAX_PERIOD (0xFFFFFFFFUL)

#define CPUTIMER_BASE CPUTIMER2_BASE

void CycleCounter_Init(void)
{
    CPUTimer_clearOverflowFlag(CPUTIMER_BASE);

    CPUTimer_setPeriod(CPUTIMER_BASE, CPUTIMER_MAX_PERIOD);

    CPUTimer_setPreScaler(CPUTIMER_BASE, 0UL);

    CPUTimer_reloadTimerCounter(CPUTIMER_BASE);

    CPUTimer_stopTimer(CPUTIMER_BASE);
}

/**
 * called from the start of isr
 * check if delta time is within acceptable ranges
 */
void CycleCounter_Stop_And_Check(void)
{
    CPUTimer_stopTimer(CPUTIMER_BASE);

    uint32_t ticks = CycleCounter_Read();

    if (ticks < 50)
        emit_error(ERROR_IDLETIME_LOST);
    else if (ticks < 150)
        emit_error(ERROR_IDLETIME_LOW);
}

/**
 * called from the end of isr
 */
void CycleCounter_Start(void)
{
    CPUTimer_startTimer(CPUTIMER_BASE);
}

// With higher levels of optimization, it’s possible that the compiler moves
// application code before the first call to CycleCounter_Read() or after the
// second call to CycleCounter_Read(). This can result in the reported cycle
// count being lower than the actual cycle count.
// Disabling inlining of CycleCounter_Read prevents this from occurring.
#pragma FUNC_CANNOT_INLINE(CycleCounter_Read)
uint32_t CycleCounter_Read(void)
{
    return CPUTIMER_MAX_PERIOD - CPUTimer_getTimerCount(CPUTIMER_BASE);
}

