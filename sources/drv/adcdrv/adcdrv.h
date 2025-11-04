#ifndef ADC_DRV_H
#define ADC_DRV_H

#include <stdbool.h>

//!< status and type of ADC values validity
typedef enum {
    ADC_CALCULATING_OFFSET,
    ADC_CALCULATING_FIRST_RMS,
    ADC_READY
} adc_status_t;

extern adc_status_t adc_status_initialization;

typedef union {
  float byindex[16];

  struct {
    float mains_rd_dsp; // A0
    float cable_capacity;// B0
    float v12_psu_sns;  // A1
    float lock_isense;  // B1
    float rsvd1;        // A2
    float __3;          // B2
    float vnegpwm;      // A3
    float vpospwm;      // B3
    float rsvd2;        // A4
    float __5;          // B4
    float out_acs_dsp;  // A5
    float temp_an_1;    // B5
    float rsvd3;        // A6
    float __7;          // B6
    float out_acs_dsp_t;// A7
    float out_acs_dsp_s;// B7
  } byname;
} adc_t;

extern float filtered_temp_an_1;

typedef union {
  float byindex[3];

  struct {
    float mains_rd_dsp; // A0
    float out_acs_dsp;  // A5
    float out_acs_dsp_t;// A7
    float out_acs_dsp_s;// B7
  } byname;
} adc_rms_t;

typedef struct _ {
    enum {
        CAVO_DA_APERTO = 0,
        CAVO_DA_13A = 13,
        CAVO_DA_20A = 20,
        CAVO_DA_32A = 32,
        CAVO_DA_63A = 63,
        CAVO_DA_CORTO = 100,
    } cable_capacity;
} adc_discrete_t;

extern adc_t adc_read;
extern adc_rms_t adc_rms_read;
extern adc_discrete_t adc_discrete_read;

void adcdrv_init(void);

extern bool adc_offset_update();

extern void adc_read_update(void);

extern void adc_rms_calculate(void);

extern void adc_discrete_conversion(void);

extern bool is_vaux_valid(void);

extern float lmt87_totemp(float v);

#endif // ADC_DRV_H
