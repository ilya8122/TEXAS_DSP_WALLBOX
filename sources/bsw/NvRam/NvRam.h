/**
  ******************************************************************************
  * @file    NvRam.h
  * @author  Davide Di Baccio & Giuseppe Serano (Evidence srl)
  * @version V1.0.0
  * @date    15-Feb-2018
  * @brief   NonVolatile RAM header file.
  ******************************************************************************
  */

#ifndef NVRAM_H
#define NVRAM_H

// Platform level includes
// Configuration/interface level includes
#include "bsw/Utilities/Utilities.h"
// #include "crc.h"

// #include "bsw/Configuration/configuration.h"

//#define NVVars_data_t conf_t
//#define nVVars conf
//#define nVVarsDefault conf_default

//typedef void* NVVars_data_t;
//#define sizeofNVVars_data 40
//#define nVVars nonVolatileConfiguration
//#define nVVarsDefault nonVolatileConfigurationDefault

//extern NVVars_data_t nVVars = { 0 };
//extern const NVVars_data_t nVVarsDefault = {0};

//typedef struct{
//    int prova;
//} NVVars_data_t;
//
//typedef struct{
//    crc32_t          crc;
//    NVVars_data_t    data;
//} NVVars_t;

/*
 * NvVars Flash Sector Index
 */
typedef enum {
    calib_flash_sector_1,           //!< Used to select Flash Sector-D.
    calib_flash_sector_2,           //!< Used to select Flash Sector-C.
    MAX_CALIB_FLASH_SECTOR          //!< MAX_CALIB_FLASH_SECTOR
} CalibFlashSector_t;

extern uint32_t calib_ram_1_start;                    //!< Declaration of symbols defined by the compiler (see .cmd file)
extern uint32_t calib_ram_2_start;                    //!< Declaration of symbols defined by the compiler (see .cmd file)

/***************************************
 * Defines and Typedefs section
 ***************************************/

/**
 * Data-type used to define the NvRam module errors.
 */
typedef struct{
    uint16_t errorToLoad:1;
    uint16_t errorToSave:1;
    uint16_t errorToSwitch:1;
} NvRamErrors_t;

/*********************************
 * Global Prototype Declarations
 *********************************/

/**
 * @brief   Switches NvRam Sector.
 * @note    Multithread: NO.
 * @return  STD_OK          If FlashDrv module executes correctly the erasing procedure.
 *          STD_NOT_OK      Otherwise
 */
extern StdReturnType SwitchNvRamSector( void );

/**
 * @brief   Read all non-volatile variables from EEPROM.
 * @note    Should be called at startup.
 * @return  STD_OK          If Crc check of NvRam sector is correct.
 *          STD_NOT_OK      Otherwise
 */
extern StdReturnType LoadAllNvVars( void );

/**
 * @brief   Save to EEPROM all non-volatile variables (nVVars).
 * @note    Should be called at shutdown. - Multithread: NO.
 * @return  STD_OK          If FlashDrv module executes correctly the writing procedure.
 *          STD_NOT_OK      Otherwise
 */
extern StdReturnType SaveAllNvVars( void );

/**
 * @brief   Save the Non-Volatile container (nVVars) into free NVRAM Flash-sector (execution time 100ms).
 * @return  STD_ILLEGAL     If the NVRAM flash sector is not free (mey be the previous erasing is fail).
 *          STD_NOT_OK      If the write or erase procedure fail.
 *          STD_OK          Otherwise.
 */
extern StdReturnType NvRamSwitchAll( void );

/**
 * @brief   NonVolatile Manager Task used to save periodically (NVRAM_SAVE_PERIOD) the NvVars structure.
 * @note    Task period recommended: NVRAM_TASK_PERIOD = 250 msec.
 */
extern void NvRamTask( void );

extern void NvRamInit( void *_p_nVVars, void *_p_nVVarsDefault, const int _sizeof_nVVars);

#endif	/* _NVRAM_H_ */
