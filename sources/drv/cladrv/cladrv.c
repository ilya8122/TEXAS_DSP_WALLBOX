#include "cladrv.h"

#include "bsw/cla/cla_shared.h" // include Cla1TaskX prototypes

#include "DSP28x_Project.h"
#include "F2806x_Cla_defines.h"

enum {
    CLA_PROG_ENABLE = 1 << 0,
    CLARAM0_ENABLE = 1 << 1,
    CLARAM1_ENABLE = 1 << 2,
    CLARAM2_ENABLE = 1 << 3,
    CLA_RAM0CPUE = 1 << 4,
    CLA_RAM1CPUE = 1 << 5,
    CLA_RAM2CPUE = 1 << 6
};

// intrinsic function for asm("  NOP")
void _nop(void);

void cladrv_init(void)
{
    extern uint16_t Cla1ProgRunStart; //!< CLA functions section run start address.

    __eallow();

    // Set the task 'entry point' (offset from the start of CLA_PROG RAM).
    Cla1Regs.MVECT1 = (uint16_t) ((uint32_t) &Cla1Task1 - (uint32_t) &Cla1ProgRunStart);
    Cla1Regs.MVECT2 = (uint16_t) ((uint32_t) &Cla1Task2 - (uint32_t) &Cla1ProgRunStart);
    Cla1Regs.MVECT3 = (uint16_t) ((uint32_t) &Cla1Task3 - (uint32_t) &Cla1ProgRunStart);
    Cla1Regs.MVECT4 = (uint16_t) ((uint32_t) &Cla1Task4 - (uint32_t) &Cla1ProgRunStart);
    Cla1Regs.MVECT5 = (uint16_t) ((uint32_t) &Cla1Task5 - (uint32_t) &Cla1ProgRunStart);
    Cla1Regs.MVECT6 = (uint16_t) ((uint32_t) &Cla1Task6 - (uint32_t) &Cla1ProgRunStart);
    Cla1Regs.MVECT7 = (uint16_t) ((uint32_t) &Cla1Task7 - (uint32_t) &Cla1ProgRunStart);
    Cla1Regs.MVECT8 = (uint16_t) ((uint32_t) &Cla1Task8 - (uint32_t) &Cla1ProgRunStart);

    // Enable IACK to use Cla1ForceTaskX or Cla1ForceTask1andWait macros.
    Cla1Regs.MCTL.bit.IACKE = CLA_IACK_ENABLE;

    //
    // Switch the CLA program space to the CLA and enable software forcing
    // Also switch over CLA data ram 0,1 and 2
    // CAUTION: The RAMxCPUE bits can only be enabled by writing to the
    // register and not the individual bit field. Furthermore, the status of
    // these bitfields is not reflected in either the watch or register views -
    // they always read as zeros. This is a known bug and the user is advised
    // to test CPU accessibilty first before proceeding
    Cla1Regs.MMEMCFG.all = CLA_PROG_ENABLE|CLARAM0_ENABLE|CLARAM1_ENABLE|CLARAM2_ENABLE;

    Cla1Regs.MPISRCSEL1.bit.PERINT1SEL = CLA_INT1_NONE;
    Cla1Regs.MPISRCSEL1.bit.PERINT2SEL = CLA_INT2_EPWM2INT;
    Cla1Regs.MPISRCSEL1.bit.PERINT3SEL = CLA_INT3_NONE;
    Cla1Regs.MPISRCSEL1.bit.PERINT4SEL = CLA_INT4_NONE;
    Cla1Regs.MPISRCSEL1.bit.PERINT5SEL = CLA_INT5_EPWM5INT;
    Cla1Regs.MPISRCSEL1.bit.PERINT6SEL = CLA_INT6_NONE;
    Cla1Regs.MPISRCSEL1.bit.PERINT7SEL = CLA_INT7_NONE;
    Cla1Regs.MPISRCSEL1.bit.PERINT8SEL = CLA_INT8_NONE;

    Cla1Regs.MIER.all = 0U;
    Cla1Regs.MIER.bit.INT2 = CLA_INT_ENABLE;
    Cla1Regs.MIER.bit.INT5 = CLA_INT_ENABLE;
    Cla1Regs.MIER.bit.INT8 = CLA_INT_ENABLE;

    // clear flags.
    Cla1Regs.MICLR.all = 0xFFFFU;
    Cla1Regs.MICLROVF.all = 0xFFFFU;

    __edis();

    Cla1ForceTask8andWait();
}

void cladrv_deinit(void)
{
    EALLOW;
    Cla1Regs.MCTL.bit.HARDRESET = CLA_FORCE_RESET;
    EDIS;

    _nop();
    _nop();
}
