#include "timerdrv.h"
#include <stdbool.h>
// #include "DSP28x_Project.h"

#include "driverlib.h"
#include "device.h"

//#include "task.h"

//struct CPUTIMER_VARS * const reg = &CpuTimer0;

volatile uint32_t task_counter = 0;

//
// Function Prototypes
//
static __interrupt void cpuTimer0ISR(void);
static void initCPUTimers(void);
static void configCPUTimer(uint32_t, float, float);

void timerdrv_setup(void) {
//	reg->RegsAddr = &CpuTimer0Regs;
//	ConfigCpuTimer(reg, 90.0F /* MHz */, 1000.0 /* uS */);

    //
    // ISRs for each CPU Timer interrupt
    //
    Interrupt_register(INT_TIMER0, &cpuTimer0ISR);

    //
    // Initializes the Device Peripheral. For this example, only initialize the
    // Cpu Timers.
    //
    initCPUTimers();

    //
    // Configure CPU-Timer 0 to interrupt every 1 mseconds:
    // 1000 Period (in uSeconds)
    //
    configCPUTimer(CPUTIMER0_BASE, DEVICE_SYSCLK_FREQ, 1000);

    //
    // To ensure precise timing, use write-only instructions to write to the
    // entire register. Therefore, if any of the configuration bits are changed
    // in configCPUTimer and initCPUTimers, the below settings must also
    // be updated.
    //
    CPUTimer_enableInterrupt(CPUTIMER0_BASE);

    //
    // Enables CPU int1, int13, and int14 which are connected to CPU-Timer 0,
    // CPU-Timer 1, and CPU-Timer 2 respectively.
    // Enable TINT0 in the PIE: Group 1 interrupt 7
    //
    Interrupt_enable(INT_TIMER0);

//    //
//    // Starts CPU-Timer 0, CPU-Timer 1, and CPU-Timer 2.
//    //
//    CPUTimer_startTimer(CPUTIMER0_BASE);
}


//
// initCPUTimers - This function initializes all three CPU timers
// to a known state.
//
static void
initCPUTimers(void)
{
    //
    // Initialize timer period to maximum
    //
    CPUTimer_setPeriod(CPUTIMER0_BASE, 0xFFFFFFFF);

    //
    // Initialize pre-scale counter to divide by 1 (SYSCLKOUT)
    //
    CPUTimer_setPreScaler(CPUTIMER0_BASE, 0);

    //
    // Make sure timer is stopped
    //
    CPUTimer_stopTimer(CPUTIMER0_BASE);

    //
    // Reload all counter register with period value
    //
    CPUTimer_reloadTimerCounter(CPUTIMER0_BASE);

}

//
// configCPUTimer - This function initializes the selected timer to the
// period specified by the "freq" and "period" parameters. The "freq" is
// entered as Hz and the period in uSeconds. The timer is held in the stopped
// state after configuration.
//
static void
configCPUTimer(uint32_t cpuTimer, float freq, float period)
{
    uint32_t temp;

    //
    // Initialize timer period:
    //
    temp = (uint32_t)((freq / 1000000) * period);
    CPUTimer_setPeriod(cpuTimer, temp);

    //
    // Set pre-scale counter to divide by 1 (SYSCLKOUT):
    //
    CPUTimer_setPreScaler(cpuTimer, 0);

    //
    // Initializes timer control register. The timer is stopped, reloaded,
    // free run disabled, and interrupt enabled.
    // Additionally, the free and soft bits are set
    //
    CPUTimer_stopTimer(cpuTimer);
    CPUTimer_reloadTimerCounter(cpuTimer);
    CPUTimer_setEmulationMode(cpuTimer,
//                              CPUTIMER_EMULATIONMODE_STOPAFTERNEXTDECREMENT
                              CPUTIMER_EMULATIONMODE_RUNFREE
                              );
    CPUTimer_enableInterrupt(cpuTimer);

}

void timerdrv_start(void) {
//	reg->RegsAddr->TCR.bit.TRB = 1U;
//	reg->RegsAddr->TCR.bit.TSS = 0U;
	//
	// Starts CPU-Timer 0
	//
	CPUTimer_startTimer(CPUTIMER0_BASE);
}

void timerdrv_stop(void) {
//	reg->RegsAddr->TCR.bit.TSS = 1U;
    //
    // Stops CPU-Timer 0
    //
    CPUTimer_stopTimer(CPUTIMER0_BASE);
}

/**
 * return the number of [ms] passed since last call
 * note: usable only by one caller
 */
int timerdrv_expired(void) {
    static uint32_t copy_task_counter = 0;
    int delta = task_counter - copy_task_counter;
    copy_task_counter = task_counter;
    return delta;
}

//void timerdrv_clear(void) {
//	reg->RegsAddr->TCR.bit.TIF = 1U;
//}

uint32_t timerdrv_get(void) {
    return task_counter;
}

/**
 * return true when "timeout" milliseconds are passed
 * note: usable only by one caller
 */
int timerdrv_timeout(int timeout) {
    static uint32_t copy_task_counter = 0;
    if (copy_task_counter == 0) {
        copy_task_counter = task_counter;
    }
    int delta = task_counter - copy_task_counter;
    if (delta >= timeout) {
        copy_task_counter = task_counter;
        return true;
    } else {
        return false;
    }
}

static __interrupt void cpuTimer0ISR(void) {
    task_counter++;

    //
    // Acknowledge this interrupt to receive more interrupts from group 1
    //
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
}
