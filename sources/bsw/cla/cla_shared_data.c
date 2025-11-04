#include <stdint.h>

#pragma DATA_SECTION(adc_result_6,"Cla1ToCpuMsgRAM")
#pragma DATA_SECTION(adc_result_7,"Cla1ToCpuMsgRAM")
volatile uint16_t adc_result_6, adc_result_7;

#pragma DATA_SECTION(cla_counter,"Cla1ToCpuMsgRAM")
volatile uint16_t cla_counter;

