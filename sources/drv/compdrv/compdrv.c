#include "compdrv.h"

#include "DSP28x_Project.h"

static void CompDrvInitComp1(void);
static void CompDrvInitComp2(void);
static void CompDrvInitComp3(void);

void compdrv_init(void) {
	CompDrvInitComp1();
	CompDrvInitComp2();
	CompDrvInitComp3();
}

static void CompDrvInitComp1(void) {
	volatile struct COMP_REGS * const real_reg = &Comp1Regs;
	struct COMP_REGS dummyreg;

	EALLOW;
	dummyreg.COMPCTL.all = 0U;
	dummyreg.COMPCTL.bit.COMPDACEN = 1U;
	dummyreg.COMPCTL.bit.SYNCSEL = 1U;
	dummyreg.COMPCTL.bit.QUALSEL = 0xF;
	real_reg->COMPCTL.all = dummyreg.COMPCTL.all;

	dummyreg.DACCTL.all = 0U;
	dummyreg.DACCTL.bit.DACSOURCE = 1U;
	dummyreg.DACCTL.bit.RAMPSOURCE = 0U;
	dummyreg.DACCTL.bit.FREE_SOFT = 3U;
	real_reg->DACCTL.all = dummyreg.DACCTL.all;

	real_reg->RAMPMAXREF_SHDW = 65535;
	real_reg->RAMPDECVAL_SHDW = 60;
	EDIS;
}

static void CompDrvInitComp2(void) {
	volatile struct COMP_REGS * const real_reg = &Comp2Regs;
	struct COMP_REGS dummyreg;

	EALLOW;
	dummyreg.COMPCTL.all = 0U;
	dummyreg.COMPCTL.bit.COMPDACEN = 1U;
	dummyreg.COMPCTL.bit.SYNCSEL = 1U;
	dummyreg.COMPCTL.bit.QUALSEL = 0xF;
	real_reg->COMPCTL.all = dummyreg.COMPCTL.all;

	dummyreg.DACCTL.all = 0U;
	dummyreg.DACCTL.bit.DACSOURCE = 1U;
	dummyreg.DACCTL.bit.RAMPSOURCE = 0U;
	dummyreg.DACCTL.bit.FREE_SOFT = 3U;
	real_reg->DACCTL.all = dummyreg.DACCTL.all;

	real_reg->RAMPMAXREF_SHDW = 65535;
	real_reg->RAMPDECVAL_SHDW = 60;
	EDIS;
}

static void CompDrvInitComp3(void) {
	volatile struct COMP_REGS * const real_reg = &Comp3Regs;
	struct COMP_REGS dummyreg;

	EALLOW;
	dummyreg.COMPCTL.all = 0U;
	dummyreg.COMPCTL.bit.COMPDACEN = 1U;
	dummyreg.COMPCTL.bit.SYNCSEL = 1U;
	dummyreg.COMPCTL.bit.QUALSEL = 0xF;
	real_reg->COMPCTL.all = dummyreg.COMPCTL.all;

	dummyreg.DACCTL.all = 0U;
	dummyreg.DACCTL.bit.DACSOURCE = 1U;
	dummyreg.DACCTL.bit.RAMPSOURCE = 0U;
	dummyreg.DACCTL.bit.FREE_SOFT = 3U;
	real_reg->DACCTL.all = dummyreg.DACCTL.all;

	real_reg->RAMPMAXREF_SHDW = 65535;
	real_reg->RAMPDECVAL_SHDW = 60;
	EDIS;
}
