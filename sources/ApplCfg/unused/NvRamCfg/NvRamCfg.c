/**
  ******************************************************************************
  * @file    NvRamCfg.c
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    05-Jun-2017
  * @brief   NVRAM Configuration data for the Error function.
  ******************************************************************************
  */

// Platform level includes
//#include "BswCommon.h"
// Configuration/interface level includes
#include "NvRamCfg.h"
// Bsw level includes
//#include "ApplManager.h"
//#include "Error.h"

#define NR_OF_ERRORS 10 // TODO

/*******************************
 * Defines and Typedef Section
 *******************************/

#define MODULE_ID   (27)

/***************************
 * Constant Data Definitions
 ***************************/

const NVVars_data_t nVVarsDefault = {
		                             .general.totalTimeStamp = 0,
#ifdef SW_EM_CALIB_ENABLE
									 .em_parameters.em_angleoffset = 0,
									 .em_parameters.em_signal_sin = 0,
									 .em_parameters.em_signal_cos = 0,
#else // SW_EM_CALIB_ENABLE
									 .em_parameters.em_angleoffset = 0,
									 .em_parameters.em_signal_sin = 2048,
									 .em_parameters.em_signal_cos = 2048,
#endif // SW_EM_CALIB_ENABLE
#ifdef SW_EM_CALIB_ENABLE
									 .vehicle_status.emCalibrated = FALSE,
#else
		                             .vehicle_status.emCalibrated = true,
#endif // SW_EM_CALIB_ENABLE
		                             .vehicle_status.keyOnCounter = 0,
		                             .vehicle_status.chargeOnCounter = 0
                                    };

/***************************
 * Global Data Definitions
 ***************************/

#ifdef SW_NVRAM_ENABLE
uint32_t *nVVarsFlashSectorAddr[MAX_CALIB_FLASH_SECTOR] = { &calib_ram_1_start, &calib_ram_2_start };
#else
uint32_t *nVVarsFlashSectorAddr[MAX_CALIB_FLASH_SECTOR] = {0x003E8000, 0x003E8000};
#endif

/*
 * RAM copy of the non-volatile variables.
 * This data structure has to be initialized using that LoadAllNvVars() function.
 * Data can be saved permanently using SaveAllNvVars() or SaveSingleNvVar().
 */
NVVars_data_t nVVars = { 0 };

/***************************
 * API
 ***************************/

/**
 * @brief  Used to update Non-Volatile Ram context (nVVars global object).
 */
void NvVarsUpdate( void )
{
    nVVars.general.totalTimeStamp = GetClock10Msec();
    /* Save into nVVars the Errors statistics */
    ErrorToNvVarsStore(modeDiag);
}

/**
 * @brief   Used to clear diagnostic field of the current nVVars session.
 * @param   mode    diag_mode_scooter    Select the diagnostic errors checks in the scooter modality.
 *                  diag_mode_recharge   Select the diagnostic errors checks in the re-charge modality.
 */
void NvVarsDiagnosisClear(modeDiag_t mode)
{
//    uint8_t i;
//    for (i = 0; i < NR_OF_ERRORS; i++)
//    {
//        nVVars.diagnosis[mode].eraseCounter[i] = 0x00;
//        nVVars.diagnosis[mode].keyCounter[i] = 0x00000000;
//        nVVars.diagnosis[mode].stored[i] = 0x0;
//    }
}

DiagCfgDTCState_t NvVarsDiagnosisRead_Next(modeDiag_t mode, bool reset)
{
    DiagCfgDTCState_t ret = {0x0000, 0x0000, 0x00};
    static uint8_t count = 0;

    count = (reset) ? 0 : count;
    while(count < NR_OF_ERRORS)
    {
        count++;
        if (nVVars.diagnosis[mode].stored[count-1] == 1)
        {
            ret.dtc = errorConfig[count-1].dtc;
            ret.keyCounter = nVVars.diagnosis[mode].keyCounter[count-1];
            ret.eraseCounter = nVVars.diagnosis[mode].eraseCounter[count-1];
            break;
        }
    }
    return ret;
}

uint32_t NvVarsDiagnosisGet_KeyCounter(modeDiag_t mode, ErrorIdType errId)
{
    return nVVars.diagnosis[mode].keyCounter[((uint8_t)errId)];
}

void NvVarsVehicleStatusInc_KeyOn( void )
{
    uint32_t tmp = nVVars.vehicle_status.keyOnCounter;
    tmp = ((tmp + 1) & 0x7FFFFFFF);
    tmp = (tmp == 0) ? 1 : tmp;
    nVVars.vehicle_status.keyOnCounter = tmp;
}

void NvVarsVehicleStatusInc_ChargeOn( void )
{
    uint32_t tmp = nVVars.vehicle_status.chargeOnCounter;
    tmp = ((tmp | 0x80000000) + 1);
    nVVars.vehicle_status.chargeOnCounter = tmp;
}
