#ifndef PWMDRV_H
#define PWMDRV_H

#include <stdbool.h>

#define PWM_1KHZ                    44960
#define INV_MAX_CURRENT             0.85f/51 //!< fondo scala 85% a max 51 ampere
#define INV_MAINS_VOLTAGE           1.0f/adc_rms_read.byname.mains_rd_dsp // 230.0f

extern void pwmdrv_init(void);

#endif // PWMDRV_H
