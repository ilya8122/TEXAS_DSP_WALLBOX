#ifndef MAIN_H
#define MAIN_H

#include <stdbool.h>

#include "F2806x_Cla_typedefs.h"
extern interrupt void epwm_isr(void);
extern interrupt void One_kHzpwm_isr(void);
extern Uint16 fw_version_byte2;
extern Uint16 fw_version_byte1;
extern Uint16 fw_version_byte0;
extern volatile float V_pos_pwm;
extern volatile float V_neg_pwm;
extern float power_max_ref;


extern void adjust_configuration_data_after_synchronization();

#endif // MAIN_H
