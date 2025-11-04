#ifndef _CLA_SHARED_H
#define _CLA_SHARED_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>

extern volatile uint16_t adc_result_6, adc_result_7;
extern volatile uint16_t cla_counter;

__interrupt void Cla1Task1(void);
__interrupt void Cla1Task2(void);
__interrupt void Cla1Task3(void);
__interrupt void Cla1Task4(void);
__interrupt void Cla1Task5(void);
__interrupt void Cla1Task6(void);
__interrupt void Cla1Task7(void);
__interrupt void Cla1Task8(void);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // _CLA_SHARED_H
