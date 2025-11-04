#include "mcu.h"

#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "bsw/main/main.h"
#include "drv/cladrv/cladrv.h"
#include "DSP28x_Project.h"
#include "driverlib/interrupt.h"

extern uint16_t RamfuncsLoadSize;
extern uint16_t RamfuncsLoadStart;
extern uint16_t RamfuncsRunStart;
extern uint16_t Cla1ProgLoadStart; //!< CLA functions section load start address.
extern uint16_t Cla1ProgLoadSize; //!< CLA functions section size.
extern uint16_t Cla1ProgRunStart; //!< CLA functions section run start address.
extern uint16_t CLA1mathTablesLoadStart; //!< CLAmath Tables section load start address.
extern uint16_t CLA1mathTablesLoadSize; //!< CLAmath tables section size.
extern uint16_t CLA1mathTablesRunStart; //!< CLAmath tables section run start address.
extern uint16_t Cla1DataRam0Start;
extern uint16_t Cla1DataRam0Size;
extern uint16_t Cla1DataRam1Start;
extern uint16_t Cla1DataRam1Size;
extern uint16_t Cla1DataRam2Start;
extern uint16_t Cla1DataRam2Size;

bool InitMcu(void) {
	memcpy(&RamfuncsRunStart, &RamfuncsLoadStart, (size_t) &RamfuncsLoadSize);

	InitSysCtrl();
	InitFlash();

	// For CLA, copy program code from FLASH to RAM after CLA reset
	// It is set after MCU PLL and internal FLASH to speed up the procedure.
	cladrv_deinit();
	memcpy(&Cla1ProgRunStart, &Cla1ProgLoadStart, (size_t) &Cla1ProgLoadSize);
	memcpy(&CLA1mathTablesRunStart, &CLA1mathTablesLoadStart, (size_t) &CLA1mathTablesLoadSize);
	cladrv_init();

    InitAdc();
#if 0 // moved to driverlib
	InitPieCtrl();
	IER = 0;
	IFR = 0;
	InitPieVectTable();

	__eallow();
	PieVectTable.EPWM5_INT = &epwm_isr;
	PieVectTable.EPWM2_INT = &One_kHzpwm_isr;
	__edis();

	PieCtrlRegs.PIEIER3.bit.INTx5 = 1; // ePWM5
	PieCtrlRegs.PIEIER3.bit.INTx2 = 1; // ePWM2

    PieCtrlRegs.PIEIER6.bit.INTx1 = 1; // SPIA RX
    PieCtrlRegs.PIEIER6.bit.INTx2 = 1; // SPIA RX

	IER = M_INT3;
#endif
	return true;
}

void EnableInterruptWrapper(void) {
	EnableInterrupts();
	ERTM;
}
