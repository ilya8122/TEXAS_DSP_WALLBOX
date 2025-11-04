#include "adcdrv.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <math.h>

#include "DSP28x_Project.h"
#include "bsw/cla/cla_shared.h"
#include "drv/candrv/cantools.h"
#include "uid.h"
#include "bsw/Configuration/configuration.h"

//#ifdef USING_EVALUATION_BOARD
//#include "drv/candrv/cantools_c2000.h"
//#endif

#define ACQPS_DEFAULT   8
#define NUMBER_OF_SAMPLES ((1000 / 50) * 2) // FREQUENZA PWM % 50 = 800 => 1600

#define squaref(a) (a*a)

enum {
	TRIG_SOFT = 0x00,
	TRIG_PWM1SOCA = 0x05,
	TRIG_PWM3SOCA = 0x09,
	TRIG_PWM5SOCA = 0x0d,
	TRIG_PWM6SOCA = 0x0f
};

enum {
	CH_A0 = 0,
	CH_A1,
	CH_A2,
	CH_A3,
	CH_A4,
	CH_A5,
	CH_A6,
	CH_A7,
	CH_B0,
	CH_B1,
	CH_B2,
	CH_B3,
	CH_B4,
	CH_B5,
	CH_B6,
	CH_B7
};

float filtered_temp_an_1=0.0f;

/**
 * set to start a new offset calculations
 * (default to ADC_CALC_OFFSET to start the calculation on startup)
 */
adc_status_t adc_status_initialization = ADC_CALCULATING_OFFSET;

/**
 * Letture di corrente: ACS720KLATR
 *
+-----------------------+----------------+-------------------+-----------------+
|Part Number            | Sensing Range, | Sensitivity,      | Fast Fault Mask |
|                       | IPR (A)        | Sens (Typ) (mV/A) | Time (Typ) (us) |
+-----------------------+----------------+-------------------+-----------------+
|ACS720KLATR-15AB-T-4   | +/-15          | 90                | 1.5             |
|ACS720KLATR-35AB-T     | +/-35          | 38.5              | 0               |
|ACS720KLATR-35AB-T-4(*)| +/-35          | 38.5              | 1.5             |
|ACS720KLATR-65AB-T     | +/-65          | 20.5              | 0               |
|ACS720KLATR-65AB-T-4   | +/-65          | 20.5              | 1.5             |
|ACS720KLATR-80AB-T     | +/-80          | 16                | 0               |
|ACS720KLATR-80AB-T-4   | +/-80          | 16                | 1.5             |
+-----------------------+----------------+-------------------+-----------------+

    (*) per ora usiamo questi

 */
adc_t adc_scale = { //
		.byname.vpospwm = 12 / 4096.0 * (3.0F / 2.44898), // partitore 39kohm/10kohm era 2.3), // 2.44
        .byname.vnegpwm = 12 / 4096.0 * (3.0F / 2.44898), // era 2.3), // 2.44

        .byname.mains_rd_dsp = 1, // A0
        .byname.cable_capacity = 1,// B0
        .byname.v12_psu_sns = 1,  // A1
        .byname.lock_isense = 3.0F / 1.927F * (3.0 / 4096),  // B1 a 1.927 v corrisponde 3 ampere
        .byname.temp_an_1 = 1,    // B5

//#ifdef OLD_SENSORE_CORRENTE
//        .byname.out_acs_dsp   = (1000.0F / 38.5F) * (3.0F / 4096), // A5 => uscita  in ampere
//        .byname.out_acs_dsp_t = (1000.0F / 38.5F) * (3.0F / 4096), // A7 valido solo per trifase
//        .byname.out_acs_dsp_s = (1000.0F / 38.5F) * (3.0F / 4096), // B7 valido solo per trifase
//#else
//        .byname.out_acs_dsp   = (1000.0F / 20.5F) * (3.0F / 4096), // A5 => uscita  in ampere
//        .byname.out_acs_dsp_t = (1000.0F / 20.5F) * (3.0F / 4096), // A7 valido solo per trifase
//        .byname.out_acs_dsp_s = (1000.0F / 20.5F) * (3.0F / 4096), // B7 valido solo per trifase
//#endif

        .byname.mains_rd_dsp = 2 * 385.0F / 4096, // Lettura di tensione: 270 a fondo scala

        .byname.cable_capacity = 3.0F / 4096, // Lettura capacita' cavo: 3v a fondo scala

        .byname.temp_an_1 = (3.0F / 4096) * ( 50 / (1.958F - 2.633) ), // misura volt/gradi, Lettura temperatura interna LMT87: vedere datasheet, out in gradi

        .byname.v12_psu_sns = 12 / 2.55F * (3.0F / 4096), // Lettura tensione di alimentazione: 2.55 volt per 12 volt di alimentazione
};

#if 0
adc_t adc_offset = {
        .byname.vpospwm = 0, //
		.byname.vnegpwm = 0, // 683, //

        .byname.out_acs_dsp   = 4096.0F / 2, //!< vedere tabella [Letture di corrente: ACS720KLATR]
        .byname.out_acs_dsp_s = 4096.0F / 2, //!< vedere tabella [Letture di corrente: ACS720KLATR]
        .byname.out_acs_dsp_t = 4096.0F / 2, //!< vedere tabella [Letture di corrente: ACS720KLATR]

        .byname.mains_rd_dsp = 4096.0F / 2, // Lettura di tensione

        .byname.cable_capacity = 0, // Lettura capacita' cavo

        .byname.temp_an_1 = (2.633 / 3.0) * 4096, // Lettura temperatura interna LMT87: zero quando 2.633 volt

        .byname.v12_psu_sns = 0, // Lettura tensione di alimentazione

        .byname.lock_isense = 0,
};
#else
adc_t adc_offset = {0};
#endif

adc_t adc_read = { 0 };
adc_rms_t adc_rms_read = { 0 };
adc_discrete_t adc_discrete_read = {.cable_capacity = CAVO_DA_APERTO};

void adcdrv_init(void) {
	union ADCSOCxCTL_REG dummy;

	InitAdc();

	// https://www.allegromicro.com/~/media/Files/Datasheets/ACS720-Datasheet.ashx
	if (get_unique_device_number()->hw_type == HW1_ACS720_35_AMPERE) {
        adc_scale.byname.out_acs_dsp   = (1000.0F / 38.5F) * (3.0F / 4096); // A5 => uscita  in ampere
        adc_scale.byname.out_acs_dsp_t = (1000.0F / 38.5F) * (3.0F / 4096); // A7 valido solo per trifase
        adc_scale.byname.out_acs_dsp_s = (1000.0F / 38.5F) * (3.0F / 4096); // B7 valido solo per trifase
	} else {
	    // HW1_ACS720_65_AMPERE
        adc_scale.byname.out_acs_dsp   = (1000.0F / 20.5F) * (3.0F / 4096); // A5 => uscita  in ampere
        adc_scale.byname.out_acs_dsp_t = (1000.0F / 20.5F) * (3.0F / 4096); // A7 valido solo per trifase
        adc_scale.byname.out_acs_dsp_s = (1000.0F / 20.5F) * (3.0F / 4096); // B7 valido solo per trifase
	}

	__eallow();

	GpioCtrlRegs.AIOMUX1.all = 0xFFFFFFFF;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN0 = 1U;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_A0;
	AdcRegs.ADCSOC0CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B0;
	AdcRegs.ADCSOC1CTL.all = dummy.all;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN2 = 1U;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_A1;
	AdcRegs.ADCSOC2CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B1;
	AdcRegs.ADCSOC3CTL.all = dummy.all;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN4 = 0U;
	dummy.bit.TRIGSEL = TRIG_SOFT;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.CHSEL = CH_A2;
	AdcRegs.ADCSOC4CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B2;
	AdcRegs.ADCSOC5CTL.all = dummy.all;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN6 = 1U;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_A3;
	AdcRegs.ADCSOC6CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B3;
	AdcRegs.ADCSOC7CTL.all = dummy.all;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN8 = 0U;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_SOFT;
	dummy.bit.CHSEL = CH_A4;
	AdcRegs.ADCSOC8CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B4;
	AdcRegs.ADCSOC9CTL.all = dummy.all;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN10 = 1U;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_A5;
	AdcRegs.ADCSOC10CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B5;
	AdcRegs.ADCSOC11CTL.all = dummy.all;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN12 = 0U;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_SOFT;
	dummy.bit.CHSEL = CH_A6;
	AdcRegs.ADCSOC12CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B6;
	AdcRegs.ADCSOC13CTL.all = dummy.all;

	AdcRegs.ADCSAMPLEMODE.bit.SIMULEN14 = 0U;
	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_A7;
	AdcRegs.ADCSOC14CTL.all = dummy.all;

	dummy.bit.ACQPS = ACQPS_DEFAULT;
	dummy.bit.TRIGSEL = TRIG_PWM5SOCA;
	dummy.bit.CHSEL = CH_B7;
	AdcRegs.ADCSOC15CTL.all = dummy.all;

	AdcRegs.ADCINTSOCSEL1.all = 0;
	AdcRegs.ADCINTSOCSEL2.all = 0;

	AdcRegs.INTSEL1N2.all = 0;
	AdcRegs.INTSEL3N4.all = 0;
	AdcRegs.INTSEL5N6.all = 0;
	AdcRegs.INTSEL7N8.all = 0;
	AdcRegs.INTSEL9N10.all = 0;

	/* Clear Flags */
	AdcRegs.ADCINTFLGCLR.all = 0xFFFFU;
	AdcRegs.ADCINTOVFCLR.all = 0xFFFFU;
	AdcRegs.ADCSOCFLG1.all = 0xFFFFU;

	__edis();
}

/**
 * calculate of offsets of adc
 * @return
 *  true when finished calculation
 */
bool adc_offset_update() {
	volatile uint16_t * const result = (volatile uint16_t*) &(AdcResult.ADCRESULT0);
	const int sample_max = 128;
	static adc_t shadow = { 0 };
	static int sample_count = 0;
	int i;

	if (sample_count < sample_max) {
		sample_count++;

		// shadow.byname.mains_rd_dsp      += (float)result[0];  // A0
		//shadow.byname.cable_capacity  += (float)result[1];  // B0
		// shadow.byname.v12_psu_sns       += (float)result[2];  // A1
		shadow.byname.lock_isense       += (float)result[3];  // B1
		//shadow.byname.rsvd1           += (float)result[4];  // A2
		//shadow.byname.__3             += (float)result[5];  // B2
		//shadow.byname.vnegpwm         += (float)result[6];  // A3
		//shadow.byname.vpospwm         += (float)result[7];  // B3
		//shadow.byname.rsvd2           += (float)result[8];  // A4
	    //float __5;          // B4
	    shadow.byname.out_acs_dsp       += (float)result[10]; // A5
	    shadow.byname.temp_an_1         += (float)result[11]; // B5
	    //float rsvd3;        // A6
	    //float __7;          // B6
	    shadow.byname.out_acs_dsp_t     += (float)result[14]; // A7
	    shadow.byname.out_acs_dsp_s     += (float)result[15]; // B7


	} else if (sample_count == sample_max) {

		for (i = 0; i < 16; i++) {
			adc_offset.byindex[i] = shadow.byindex[i] * (1.0 / sample_max);
		}

		adc_offset.byname.mains_rd_dsp = 4096.0F / 2, // Lettura di tensione
		adc_offset.byname.v12_psu_sns = 0, // Lettura tensione di alimentazione
        adc_offset.byname.temp_an_1 = (2.633 / 3.0) * 4096, // Lettura temperatura interna LMT87: zero quando 2.633 volt

        sample_count = 0;
        memset(&shadow, 0, sizeof(shadow));

        //!< OK CALCULATION FINISHED!
        adc_status_initialization = ADC_CALCULATING_FIRST_RMS;
        return true;
	}

	return false;
}

// wrapper for adc read
// \warn ADCRESULT6-7 are read from CLA
// \param [in] idx      Index of ADC SOC
// \return ADCRESULT value
#pragma CODE_SECTION(get_result, "ramfuncs")
static inline uint16_t get_result(uint16_t idx)
{
    volatile uint16_t * const result =
            (volatile uint16_t*) &(AdcResult.ADCRESULT0);
    uint16_t retval;

    switch (idx)
    {
        case 6U:
            retval = adc_result_6;
            break;

        case 7U:
            retval = adc_result_7;
            break;

        default:
            retval = result[idx];
            break;
    }

    return retval;
}

#pragma CODE_SECTION(adc_read_update, "ramfuncs")
void adc_read_update(void) {
    int i;

	for (i = 0; i < 16; i++)
	{
	    if (!get_owner_for_adc_id(i))
	    {
            adc_read.byindex[i] = ((float) get_result(i) - adc_offset.byindex[i])
                    * adc_scale.byindex[i];
	    }
	}

    if(!conf.phase_is_triphase)
    {
        adc_read.byname.out_acs_dsp_s = 0.0f;
        adc_read.byname.out_acs_dsp_t = 0.0f;
    }
}//adc_read_update

/**
 * calcolo del valore RMS a 50Hz
 *
 * chiamata da pwm2 a 1khz,  deve fare la media quadratica ogni 1000 / 50 = NUMBER_OF_SAMPLES campioni
 *          +-------------------------------
 *         /    sommatoria quadrato campioni
 * RMS =  / ------------------------------
 *       V        numero campioni
 */
#pragma CODE_SECTION(adc_rms_calculate, "ramfuncs")
void adc_rms_calculate(void) {
    static adc_rms_t _tmp_adc_rms_read = { 0 }; //!< temporary storage over 50Hz cycle
    static int numero_campione = 0;
    int i;

    _tmp_adc_rms_read.byname.mains_rd_dsp += squaref(adc_read.byname.mains_rd_dsp) * (1.0F / NUMBER_OF_SAMPLES);
    _tmp_adc_rms_read.byname.out_acs_dsp += squaref(adc_read.byname.out_acs_dsp) * (1.0F / NUMBER_OF_SAMPLES);
    _tmp_adc_rms_read.byname.out_acs_dsp_s += squaref(adc_read.byname.out_acs_dsp_s) * (1.0F / NUMBER_OF_SAMPLES);
    _tmp_adc_rms_read.byname.out_acs_dsp_t += squaref(adc_read.byname.out_acs_dsp_t) * (1.0F / NUMBER_OF_SAMPLES);

    if (++numero_campione >= NUMBER_OF_SAMPLES) {
        numero_campione = 0;
        adc_status_initialization = ADC_READY;

        if (!get_owner_for_adc_id(/* multiplexor */ 0)) adc_rms_read.byname.mains_rd_dsp = sqrtf(_tmp_adc_rms_read.byname.mains_rd_dsp);
        if (!get_owner_for_adc_id(/* multiplexor */ 10)) adc_rms_read.byname.out_acs_dsp  = sqrtf(_tmp_adc_rms_read.byname.out_acs_dsp);
        if (!get_owner_for_adc_id(/* multiplexor */ 15)) adc_rms_read.byname.out_acs_dsp_s = sqrtf(_tmp_adc_rms_read.byname.out_acs_dsp_s);
        if (!get_owner_for_adc_id(/* multiplexor */ 14)) adc_rms_read.byname.out_acs_dsp_t = sqrtf(_tmp_adc_rms_read.byname.out_acs_dsp_t);

        for (i=0; i<sizeof(_tmp_adc_rms_read)/sizeof(_tmp_adc_rms_read.byindex[0]); i++)
            _tmp_adc_rms_read.byindex[i] = 0.0F;
    }

}

/**
 * conversione da adc_read a adc_enumerated_read
 *
 *
 *  cavo da aperto 2,977443609
 *  cavo da 13A 2,191398496
 *  cavo da 20A 1,80773362
 *  cavo da 32A 1,366695427
 *  cavo da 64A 1,190977444
 *  cavo da corto 1,012330827
 *
 * cable_capacity:
 *  aperto : 3V *        -----middle = "2,6V"
 *  cavo da 13A ->2.20V  -----middle = "2,0105"
 *  cavo da 20A ->1.821V -----middle = "1,599"
 *  cavo da 32A ->1.377v -----middle = "1,2885"
 *  cavo da 63A ->1.2v   -----middle = "1,11"
 *  corto : 1.02
 *
 * [SWREQ008] Se la colonnina e' provvista di cavo e non di presa, il valore sara'  fisso di fabbrica
 */
#define CAVO_APERTO_ADC_VOLTAGE    2.977443609F
#define CAVO_DA_13A_ADC_VOLTAGE    2.191398496F
#define CAVO_DA_20A_ADC_VOLTAGE    1.80773362F
#define CAVO_DA_32A_ADC_VOLTAGE    1.366695427F
#define CAVO_DA_64A_ADC_VOLTAGE    1.190977444F
#define CAVO_DA_CORTO_ADC_VOLTAGE  1.012330827F
#define media_tra(x, y) ((x+y)/2.0f)

void adc_discrete_conversion(void) {
#ifdef FACTORYDATA_CABLE_CAPACITY
    adc_discrete_read.cable_capacity = FACTORYDATA_CABLE_CAPACITY;
#else
    if (adc_read.byname.cable_capacity < media_tra(CAVO_DA_CORTO_ADC_VOLTAGE, CAVO_DA_64A_ADC_VOLTAGE))
        adc_discrete_read.cable_capacity = CAVO_DA_CORTO;
    else if (adc_read.byname.cable_capacity < media_tra(CAVO_DA_64A_ADC_VOLTAGE, CAVO_DA_32A_ADC_VOLTAGE))
        adc_discrete_read.cable_capacity = CAVO_DA_63A;
    else if (adc_read.byname.cable_capacity < media_tra(CAVO_DA_32A_ADC_VOLTAGE, CAVO_DA_20A_ADC_VOLTAGE))
        adc_discrete_read.cable_capacity = CAVO_DA_32A;
    else if (adc_read.byname.cable_capacity < media_tra(CAVO_DA_20A_ADC_VOLTAGE, CAVO_DA_13A_ADC_VOLTAGE))
        adc_discrete_read.cable_capacity = CAVO_DA_20A;
    else if (adc_read.byname.cable_capacity < media_tra(CAVO_DA_13A_ADC_VOLTAGE, CAVO_APERTO_ADC_VOLTAGE))
        adc_discrete_read.cable_capacity = CAVO_DA_13A;
    else
        adc_discrete_read.cable_capacity = CAVO_DA_APERTO;
#endif
}

//bool is_vaux_valid(void) {
//	const float hys_lo = 14.0;
//	const float hys_hi = 16.0;
//
//	static bool value = false;
//
//	if (adc_read.byname.vaux < hys_lo) {
//		value = false;
//	} else if (adc_read.byname.vaux > hys_hi) {
//		value = true;
//	}
//
//	return value;
//}
//
//float lmt87_totemp(float v) {
//	// lowest temperature coordinates (celsius degrees, volts)
//	const float t1 = 15.0, v1 = 2.433;
//	// highest temperature coordinates (celsius degrees, volts)
//	const float t2 = 100.0, v2 = 1.257;
//
//	return ((v - v1) * ((t2 - t1) / (v2 - v1))) + t1;
//}
