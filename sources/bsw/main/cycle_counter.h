#ifndef _CYCLE_COUNTER_H_
#define _CYCLE_COUNTER_H_

#include <stdint.h>

void     CycleCounter_Init(void);
uint32_t CycleCounter_Read(void);
void     CycleCounter_Start(void);
void     CycleCounter_Stop_And_Check(void);

#endif
