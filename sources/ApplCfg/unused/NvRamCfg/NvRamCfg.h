/**
  ******************************************************************************
  * @file    NvRamCfg.h
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    05-Jun-2017
  * @brief   NVRAM configuration file
  ******************************************************************************
  */

#ifndef NVRAMCFG_H
#define NVRAMCFG_H

#include <stddef.h>

// Platform level includes
//#include "BswCommon.h"
//#include "ExchangeVariables.h"
// Configuration/interface level includes
#include "FlashCfg.h"
//#include "ErrorCfg.h"
//#include "CanCfg.h"
//#include "DiagCfg.h"
// Bsw level includes
#include "crc.h"

typedef uint16_t modeDiag_t;
typedef uint16_t DiagCfgDTCState_t;
typedef uint16_t ErrorIdType;

/*******************************
 * Defines and Typedef Section
 *******************************/

/*
 * EEPROM mapping parameters (FLASH is used as EEPROM)
 */
#define EEPROM_SECTOR_INVALID       ( 0xFFFFU )
#define EEPROM_SECTOR_0             ( 0x0000U )
#define EEPROM_SECTOR_1             ( 0x0001U )
#define EEPROM_SECTOR_SIZE          ( 0x00003FC0U )
#define EEPROM_SECTOR_0_ADDR        ( &calib_ram_1_start )
#define EEPROM_SECTOR_1_ADDR        ( &calib_ram_2_start )
//#define EEPROM_SECTOR_1_ADDR    ( EEPROM_SECTOR_0_ADDR + EEPROM_SECTOR_SIZE )

/*
 * NvVars,Info and Error Sector Configuration
 */
#define NVVARS_SEGMENT_SIZE         (0x0080U)           /* 128 bytes */
#define INFO_FRAME_SECTOR_SIZE      (0x1000U)           /* 4K */
#define ERROR_FRAME_SECTOR_SIZE     (0x1000U)           /* 4K */

/*
 * NvRamTask Timing Parameters
 */
#ifdef  NVRAM_TASK_25MSEC
#define NVRAM_TASK_PERIOD           (0x00000019U)       /* 25 msec. */
#define NVRAM_SAVE_PERIOD           (0x0034BC00U)       /* 34560000 * 25 msec = 24h */
#else   /* NVRAM_TASK_25MSEC */
#define NVRAM_TASK_PERIOD           (0x000000FAU)       /* 250 msec. */
#define NVRAM_SAVE_PERIOD           (0x00054600U)       /* 345600 * 250 msec = 24h */
#endif  /* NVRAM_TASK_25MSEC */

/*
 * NvVars Flash Sector Index
 */
typedef enum {
    calib_flash_sector_1,           //!< Used to select Flash Sector-D.
    calib_flash_sector_2,           //!< Used to select Flash Sector-C.
    MAX_CALIB_FLASH_SECTOR          //!< MAX_CALIB_FLASH_SECTOR
} CalibFlashSector_t;

typedef struct{
    int prova;
} NVVars_data_t;

typedef struct{
    crc32_t			 crc;
    NVVars_data_t    data;
} NVVars_t;

typedef struct{
    const uint8_t *	frameArray;	                    //!< EEPROM copy of Frame items
    size_t		    frameSize;	                    //!< Size of the Frame in bytes.
    size_t		    frameMaxNumber;	                //!< Max Number of Frame items that EEPROM can store.
} NvRamFrameCtx_t;

/***************************
 * Global Data Definitions
 ***************************/
extern uint32_t calib_ram_1_start;                    //!< Declaration of symbols defined by the compiler (see .cmd file)
extern uint32_t calib_ram_2_start;                    //!< Declaration of symbols defined by the compiler (see .cmd file)
extern uint32_t *nVVarsFlashSectorAddr[];             //!< Array with flash addresses used to memorize calibration and its copy.
extern NVVars_data_t nVVars;                        //!< Copy in Ram of the Non-Volatile variables.
extern const NVVars_data_t nVVarsDefault;

/*********************************
 * Global Prototype Declarations
 *********************************/

/**
 * @brief Used to update the NvVars structure with new value.
 * @note  To be used before to save in flash the NvVars.
 */
extern void NvVarsUpdate( void );

/**
 * @brief   Used to clear diagnostic field of the current nVVars session.
 * @param   diag_mode_scooter    Select the diagnostic errors checks in the scooter modality.
 *          diag_mode_recharge   Select the diagnostic errors checks in the re-charge modality.
 */
extern void NvVarsDiagnosisClear(modeDiag_t);

/**
 * @brief   Used to flow the DTCs memorized into nVVars Diagnosis array.
 * @param   diag_mode_scooter    Select the array used to save the diagnostic errors present in the scooter modality.
 *          diag_mode_recharge   Select the array used to save the diagnostic errors present in the re-charge modality.
 * @param   true                 Reset the internal index of the current array to zero.
 *          false                Otherwise
 * @return  DiagCfgDTCState_t    Structure used to save the [dtc,keyCounter,eraseCounter] values for each saved DTC.
 */
extern DiagCfgDTCState_t NvVarsDiagnosisRead_Next(modeDiag_t, bool);

/**
 * @brief   Used to know the current value of KeyCounter field for each DTC stored.
 * @param   diag_mode_scooter    Select the array used to stored the diagnostic errors present in the scooter modality.
 *          diag_mode_recharge   Select the array used to save the diagnostic errors present in the re-charge modality.
 * @param   ERR_ID_xxx           Select the DTC which KeyCounter filed is returned.
 * @return  uint32_t               Value of the KeyCounter field of the selected DTC.
 */
extern uint32_t NvVarsDiagnosisGet_KeyCounter(modeDiag_t, ErrorIdType);

/**
 * @brief   Used to increment the current value of the keyOnCounter filed in nVVars.vehicle_status structure.
 */
extern void NvVarsVehicleStatusInc_KeyOn( void );

/**
 * @brief   Used to increment the current value of the chargeOnCounter filed in nVVars.vehicle_status structure.
 */
extern void NvVarsVehicleStatusInc_ChargeOn( void );

#endif	/* _NVRAMCFG_H_ */
