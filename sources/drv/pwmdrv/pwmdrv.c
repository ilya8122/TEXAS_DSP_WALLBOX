#include "pwmdrv.h"

#include <stdbool.h>
#include "driverlib/hrpwm.h"
#include "DSP28x_Project.h"

#define PWM_ACQ                     1125    // 40kHz per acquisizione
#define INV_TBPRDVAL                2250
#define INV_DBREDVAL                180     // HALFCLK = 1, 1us
#define INV_DBFEDVAL                180     // HALFCLK = 1, 1us

#define DCDC_COMPARE_WINDOW 42
#define DCDC_PERIOD         562//! dcdc pwm period ( in clocks )
#define STEPUP_DUTY_MAX     281//! maximum step-up pilot up-time (in clocks)
#define STEPUP_DUTY_MIN     90 //! minimum step-up pilot up-time (in clocks)
#define STEPDOWN_DUTY_MIN   0//! maximum step-down pilot up-time (in clocks) at reset ramp
#define STEPDOWN_DUTY_MAX   448//! maximum step-down pilot up-time (in clocks) at end ramp

/*
 * TBPRD: Time Base Period Register calculation
 *
 *           DESIRED_PWM_PERIOD     1                      1
 * TBPRD = --------------------- x --- = ------------------------------------------
 *              SYSTEM_TICK         2      CPU_RATE(ns) x DESIRED_PWM_FREQ(khz) x 2
 *
 * Example: desidered_pwm_period=20KHz, CPU_RATE=11.111 => TBPRD=
 *
 */

#define FREQ_TO_TBPRD(pwm_frequency) ((uint16_t)(1000000L / (CPU_RATE * pwm_frequency * 2)))

static void PwmDrvInitPwm2(void);
static void PwmDrvInitPwmLeds(void);
static void PwmDrvInitPwm5(void);
#if 0
static void PwmDrvInitPwm6(void);
static void PwmDrvInitPwm7(void);
static void PwmDrvInitPwm8(void);
#endif

/**
 * Set up PWM peripheral and GPIO
 */
void pwmdrv_init(void) {
	__eallow();
	pSysCtrlRegs->PCLKCR0.bit.TBCLKSYNC = 0;
	__edis();

	PwmDrvInitPwm2(); //!< PWM di uscita verso veicolo
	PwmDrvInitPwmLeds();
	PwmDrvInitPwm5(); //!< usato come synch per operazioni sincrone a pwm2

	__eallow();
	pSysCtrlRegs->PCLKCR0.bit.TBCLKSYNC = 1;
	__edis();
}

/**
 * Questo e' il PWM a 1khz che usiamo per controllare il veicolo
 */
static void PwmDrvInitPwm2(void) {
	volatile struct EPWM_REGS * const real_reg = &EPwm2Regs;
	struct EPWM_REGS dummyreg;
	// pwm1-a: base
	// pwm1-b: chopper-hv-cmp

	__eallow();
	dummyreg.TBCTL.all = 0U;
	dummyreg.TBCTL.bit.CTRMODE = TB_COUNT_UP;    // up mode
	dummyreg.TBCTL.bit.PHSEN = TB_DISABLE;       // no sync
	dummyreg.TBCTL.bit.PRDLD = TB_SHADOW;
	dummyreg.TBCTL.bit.CLKDIV = 0x01;
	dummyreg.TBCTL.bit.HSPCLKDIV = TB_DIV1;
	dummyreg.TBCTL.bit.SYNCOSEL = TB_CTR_ZERO;
	dummyreg.TBCTL.bit.FREE_SOFT = 0U; // stop when breakpoint
	real_reg->TBCTL.all = dummyreg.TBCTL.all;

	real_reg->TBPHS.all = 0U;

	real_reg->TBCTR = 0U;

	real_reg->TBPRD = PWM_1KHZ; //1kHz

	dummyreg.CMPCTL.all = 0U;
	dummyreg.CMPCTL.bit.LOADAMODE = CC_CTR_ZERO;
	dummyreg.CMPCTL.bit.SHDWAMODE = CC_SHADOW;
	dummyreg.CMPCTL.bit.LOADBMODE = CC_CTR_ZERO;
	dummyreg.CMPCTL.bit.SHDWBMODE = CC_SHADOW;
	real_reg->CMPCTL.all = dummyreg.CMPCTL.all;

	dummyreg.CMPA.all = 0;
	dummyreg.CMPA.half.CMPA = 27;
	real_reg->CMPA.all = dummyreg.CMPA.all;

	real_reg->CMPB = PWM_1KHZ;

	dummyreg.AQCTLA.all = 0;
	dummyreg.AQCTLA.bit.ZRO = AQ_SET;
	dummyreg.AQCTLA.bit.CAD = AQ_NO_ACTION;
	dummyreg.AQCTLA.bit.CAU = AQ_NO_ACTION;

	dummyreg.AQCTLA.bit.CBD = AQ_NO_ACTION;
	dummyreg.AQCTLA.bit.CBU = AQ_CLEAR;
	dummyreg.AQCTLA.bit.PRD = AQ_NO_ACTION;
	real_reg->AQCTLA.all = dummyreg.AQCTLA.all;

	dummyreg.AQCTLB.all = 0U;
	dummyreg.AQCTLB.bit.ZRO = AQ_SET;
	dummyreg.AQCTLB.bit.CAD = AQ_NO_ACTION;
	dummyreg.AQCTLB.bit.CAU = AQ_NO_ACTION;
	dummyreg.AQCTLB.bit.CBD = AQ_NO_ACTION;
	dummyreg.AQCTLB.bit.CBU = AQ_CLEAR;
	dummyreg.AQCTLB.bit.PRD = AQ_NO_ACTION;
	real_reg->AQCTLB.all = dummyreg.AQCTLB.all;

	real_reg->DBCTL.all = 0U;

	real_reg->DBRED = 0U;

	real_reg->DBFED = 0U;

	dummyreg.TZSEL.all = 0U;
	real_reg->TZSEL.all = dummyreg.TZSEL.all;

	dummyreg.TZDCSEL.all = 0U;
	real_reg->TZDCSEL.all = dummyreg.TZDCSEL.all;

	dummyreg.TZCTL.all = 0xFFFF;
	real_reg->TZCTL.all = dummyreg.TZCTL.all;

	real_reg->TZEINT.all = 0U;

	real_reg->TZCLR.all = 0xFFFFU;

	dummyreg.ETSEL.all = 0U;
	dummyreg.ETSEL.bit.INTSEL = ET_CTR_ZERO;
	dummyreg.ETSEL.bit.INTEN = 1;
	real_reg->ETSEL.all = dummyreg.ETSEL.all;

	dummyreg.ETPS.all = 0;
	dummyreg.ETPS.bit.INTPRD = ET_1ST;
	real_reg->ETPS.all = dummyreg.ETPS.all;

	real_reg->ETCLR.all = 0xFFFFU;

	real_reg->PCCTL.all = 0U;

	dummyreg.DCTRIPSEL.all = 0U;
	real_reg->DCTRIPSEL.all = dummyreg.DCTRIPSEL.all;

	dummyreg.DCACTL.all = 0U;
	real_reg->DCACTL.all = dummyreg.DCACTL.all;

	dummyreg.DCFCTL.all = 0U;
	real_reg->DCFCTL.all = dummyreg.DCFCTL.all;

	real_reg->DCBCTL.all = 0U;

	real_reg->DCCAPCTL.all = 0U;

	real_reg->DCFWINDOW = 0;
	real_reg->DCFOFFSET = 0;
	real_reg->DCFOFFSETCNT = 0U;
	real_reg->DCFWINDOWCNT = 0U;
	real_reg->DCCAP = 0U;

	real_reg->HRCNFG.all = 0U;

	real_reg->HRPWR.all = 0U;

	real_reg->HRPCTL.all = 0U;

	real_reg->HRMSTEP = 0U;
	EDIS;
}

/**
 * gestione LED:
 *  PWM3A - led rosso
 *  PWM3B - led verde
 *  PWM4A - led blue
 */
static void PwmDrvInitPwmLeds(void) {

    //! - Disable SOCA
    //EPWM_disableADCTrigger(EPWM4_BASE, EPWM_SOC_A);

    //! - Configure the SOC to occur on the first up-count event
    //EPWM_setADCTriggerSource(EPWM4_BASE, EPWM_SOC_A, EPWM_SOC_TBCTR_U_CMPA);
    //EPWM_setADCTriggerEventPrescale(EPWM4_BASE, EPWM_SOC_A, 1);

    // ******************* LED BLUE PWM4A ************************

    //! - Set the compare A value to 2048 and the period to 4096
    //! That is a duty cycle of 50%
    EPWM_setCounterCompareValue(EPWM4_BASE, EPWM_COUNTER_COMPARE_A, 0); //2% blue
    EPWM_setTimeBasePeriod(EPWM4_BASE, FREQ_TO_TBPRD(1 /* khz */)); // freq=1khz

    //! - Set Actions Qualifier for output pin of PWM1A:
    //! 1) drive High when counter=0
    //! 2) and driver low when counter=CMPA
    EPWM_setActionQualifierAction(EPWM4_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH, EPWM_AQ_OUTPUT_ON_TIMEBASE_ZERO);
    EPWM_setActionQualifierAction(EPWM4_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW, EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);

    //! - count up counter
    EPWM_setTimeBaseCounterMode(EPWM4_BASE, EPWM_COUNTER_MODE_UP);

    //! Let the PWM Stop after next Time Base counter increment or decrement
    EPWM_setEmulationMode(EPWM4_BASE, EPWM_EMULATION_STOP_AFTER_NEXT_TB);

    // ******************* LED GREEN-PWM3B AND RED-PWM3A ************************

    //! - Set the compare A value to 2048 and the period to 4096
    //! That is a duty cycle of 50%
    EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_A, 0); //25%
    EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_B, 0); //25%
    EPWM_setTimeBasePeriod(EPWM3_BASE, FREQ_TO_TBPRD(1 /* khz */)); // freq=1khz

    //! - Set Actions Qualifier for output pin of PWM1A:
    //! 1) drive High when counter=0
    //! 2) and driver low when counter=CMPA
    EPWM_setActionQualifierAction(EPWM3_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH, EPWM_AQ_OUTPUT_ON_TIMEBASE_ZERO);
    EPWM_setActionQualifierAction(EPWM3_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW, EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);

    EPWM_setActionQualifierAction(EPWM3_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_HIGH, EPWM_AQ_OUTPUT_ON_TIMEBASE_ZERO);
    EPWM_setActionQualifierAction(EPWM3_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_LOW, EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB);

    //! - count up counter
    EPWM_setTimeBaseCounterMode(EPWM3_BASE, EPWM_COUNTER_MODE_UP);

    //! Let the PWM Stop after next Time Base counter increment or decrement
    EPWM_setEmulationMode(EPWM3_BASE, EPWM_EMULATION_STOP_AFTER_NEXT_TB);

}

/**
 * pwm a 40khz usato per eseguire azioni in riferimento a pwm2 (per esempio dopo 5/40 cicli di pwm5)
 * non ci sono output per questo pwm (aqctlx=0)
 */
static void PwmDrvInitPwm5(void) {
	EALLOW;
	EPwm5Regs.TBCTL.all = 0U;
	EPwm5Regs.TBCTL.bit.CTRMODE = TB_COUNT_UPDOWN;
	EPwm5Regs.TBCTL.bit.PHSEN = TB_ENABLE;
	EPwm5Regs.TBCTL.bit.PRDLD = TB_SHADOW;
	EPwm5Regs.TBCTL.bit.CLKDIV = TB_DIV1;
	EPwm5Regs.TBCTL.bit.HSPCLKDIV = TB_DIV1;
	EPwm5Regs.TBCTL.bit.SYNCOSEL = TB_SYNC_DISABLE;
	EPwm5Regs.TBCTL.bit.FREE_SOFT = 0U; // stop when breakpoint

	EPwm5Regs.TBPHS.all = 0U;

	EPwm5Regs.TBCTR = 0U;

	EPwm5Regs.TBPRD = PWM_ACQ; // 40khz period

	EPwm5Regs.CMPCTL.all = 0U;
	EPwm5Regs.CMPCTL.bit.LOADAMODE = CC_CTR_ZERO;
	EPwm5Regs.CMPCTL.bit.SHDWAMODE = CC_SHADOW;
	EPwm5Regs.CMPCTL.bit.LOADBMODE = CC_CTR_ZERO;
	EPwm5Regs.CMPCTL.bit.SHDWBMODE = CC_SHADOW;

	EPwm5Regs.CMPA.all = 0U;
	EPwm5Regs.CMPB = 0U;

	EPwm5Regs.AQCTLA.all = 0U;
	EPwm5Regs.AQCTLA.bit.ZRO = 0U;

	EPwm5Regs.AQCTLB.all = 0U;

	EPwm5Regs.DBCTL.all = 0U;

	EPwm5Regs.DBRED = INV_DBREDVAL;

	EPwm5Regs.DBFED = INV_DBFEDVAL;

	EPwm5Regs.TZSEL.all = 0U;

	EPwm5Regs.TZDCSEL.all = 0U;

	EPwm5Regs.TZCTL.all = 0xFFFF;

	EPwm5Regs.TZEINT.all = 0U;

	EPwm5Regs.TZCLR.all = 0xFFFFU;

	EPwm5Regs.ETSEL.all = 0U;
	EPwm5Regs.ETSEL.bit.SOCASEL = ET_CTR_ZERO;
	EPwm5Regs.ETSEL.bit.SOCAEN = 1;
	EPwm5Regs.ETSEL.bit.INTSEL = ET_CTR_ZERO;
	EPwm5Regs.ETSEL.bit.INTEN = 1;

	EPwm5Regs.ETPS.all = 0U;
	EPwm5Regs.ETPS.bit.SOCAPRD = ET_1ST;
	EPwm5Regs.ETPS.bit.INTPRD = ET_1ST;

	EPwm5Regs.ETCLR.all = 0xFFFFU;

	EPwm5Regs.PCCTL.all = 0U;

	EPwm5Regs.DCTRIPSEL.all = 0U;

	EPwm5Regs.DCACTL.all = 0U;

	EPwm5Regs.DCFCTL.all = 0U;

	EPwm5Regs.DCBCTL.all = 0U;

	EPwm5Regs.DCCAPCTL.all = 0U;

	EPwm5Regs.DCFWINDOW = 0U;
	EPwm5Regs.DCFOFFSET = 0U;
	EPwm5Regs.DCFOFFSETCNT = 0U;
	EPwm5Regs.DCFWINDOWCNT = 0U;
	EPwm5Regs.DCCAP = 0U;

	EPwm5Regs.HRCNFG.all = 0U;

	EPwm5Regs.HRPWR.all = 0U;

	EPwm5Regs.HRPCTL.all = 0U;

	EPwm5Regs.HRMSTEP = 0U;
	EDIS;
}


