#ifndef DRV_MCU_H
#define DRV_MCU_H

#include <stdbool.h>

extern void EnableInterruptWrapper(void);

extern void DeinitCla_local(void);

extern void DeinitCla_local_1(void);

extern void DeinitCla_local_2(void);

extern void InitCla_local(void);

extern bool InitMcu(void);

#endif // DRV_MCU_H
