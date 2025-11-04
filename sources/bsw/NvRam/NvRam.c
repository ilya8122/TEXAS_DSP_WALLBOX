/**
  ******************************************************************************
  * @file    NvRam.c
  * @author  Davide Di Baccio & Giuseppe Serano (Evidence srl)
  * @version V1.0.0
  * @date    25-Jul-2017
  * @brief   NonVolatile RAM component and interface (API).
  ******************************************************************************
  */

#include <drv/flashdrv/FlashDrv.h>
#include <string.h>
#include "NvRam.h"
#include "crc.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/

/***************************
 * Global Data Definitions
 ***************************/

/*
 * RAM copy of the non-volatile variables.
 * This data structure has to be initialized using that LoadAllNvVars() function.
 * Data can be saved permanently using SaveAllNvVars() or SaveSingleNvVar().
 */
//NVVars_data_t nVVars = { 0 };
//const NVVars_data_t nVVarsDefault = {0};

static void *p_nVVars;
static void *p_nVVarsDefault;
static int sizeof_nVVars;

static const void *nVVarsFlashSectorAddr[MAX_CALIB_FLASH_SECTOR] = { &calib_ram_1_start, &calib_ram_2_start };

/***************************
 * Static Data Definitions
 ***************************/
static CalibFlashSector_t NvRamSectorSelected = MAX_CALIB_FLASH_SECTOR;          //!< Used to memorize the current flash sector used.
static CalibFlashSector_t NvRamSectorFree = MAX_CALIB_FLASH_SECTOR;              //!< Used to memorize the flash sector free.
__attribute__((unused)) static uint32_t NvRamSavingTimeCounter = 0;              //!< Counter used to period saving of NvVars into flash.

/*********************
 * Static Functions
 *********************/
/**
 * @brief  Used to update Non-Volatile Ram context (nVVars global object).
 */
static void NvVarsUpdate( void )
{
//    nVVars.general.totalTimeStamp = GetClock10Msec();
//    /* Save into nVVars the Errors statistics */
//    ErrorToNvVarsStore(modeDiag);
}

/*****************
 * API Functions
 *****************/

/**
 * @brief   Switches the current NvRam Sector and erases that.
 * @note    Multithread: NO.
 * @return  STD_OK          If FlashDrv module executes correctly the erasing procedure.
 *          STD_NOT_OK      Otherwise
 */
StdReturnType SwitchNvRamSector( void )
{
    NvRamSectorFree = (CalibFlashSector_t)(((uint16_t)NvRamSectorSelected + 1) % MAX_CALIB_FLASH_SECTOR);
    StdReturnType ret = FlashDrvErase( (uint32_t)nVVarsFlashSectorAddr[NvRamSectorFree], FLASH_SECTOR_SIZE );

    if (ret != STD_OK)
    {
//        NvRamErrors.errorToSwitch = 0x1;GGG
    }
    return (ret);
}

/**
 * @brief   Read all non-volatile variables (nVVars) from EEPROM.
 * @note    Should be called at startup.
 * @return  STD_OK          If Crc check of NvRam sector is correct.
 *          STD_NOT_OK      Otherwise
 */
StdReturnType LoadAllNvVars( void )
{
    StdReturnType	    ret;
    uint8_t             count = 0;
    const void   *nVVars_ptr;
    do
    {
        nVVars_ptr = (const void *)(nVVarsFlashSectorAddr[NvRamSectorSelected]);
        ret = VerifyCrcCompact( nVVars_ptr, sizeof_nVVars + sizeof(crc32_t)	);
        if (ret != STD_OK)
        {
            NvRamSectorSelected = (CalibFlashSector_t)(((uint16_t)NvRamSectorSelected + 1) % MAX_CALIB_FLASH_SECTOR);
            count++;
        }
    } while ((ret != STD_OK) && (count < MAX_CALIB_FLASH_SECTOR));
    
    if (ret == STD_OK)
    {
		(void)EepromReadData( p_nVVars, (const void*)((uint16_t*)nVVars_ptr+2), sizeof_nVVars );
    } else {
        NvRamSectorSelected = MAX_CALIB_FLASH_SECTOR;
        memcpy(p_nVVars, (const uint16_t *)p_nVVarsDefault, sizeof_nVVars);
    }
    SwitchNvRamSector();
    NvRamSavingTimeCounter = 0L;

    return (ret);
}

/**
 * @brief   Save to EEPROM all non-volatile variables (nVVars).
 * @note    Should be called at shutdown. - Multithread: NO.
 * @return  STD_OK          If FlashDrv module executes correctly the writing procedure.
 *          STD_NOT_OK      Otherwise
 */
StdReturnType SaveAllNvVars( void )
{
    const void *nVVars_ptr = nVVarsFlashSectorAddr[NvRamSectorFree];
    crc32_t		             crc = ComputeCrcCompact(p_nVVars, sizeof_nVVars);
    StdReturnType	         ret = FlashDrvWrite((void*)nVVars_ptr, (void*)&crc, sizeof(crc), flash_calib_sect);
    
    if (ret == STD_OK)
    {
        ret = FlashDrvWrite((uint16_t*)nVVars_ptr + 2, p_nVVars, sizeof_nVVars, flash_calib_sect);
        if (ret == STD_OK)
        {
            ret = VerifyCrcCompact( nVVars_ptr, sizeof_nVVars + sizeof(crc32_t) );
            if (ret == STD_OK)
            {
                NvRamSectorSelected = NvRamSectorFree;
            }
        }
    } else {
        DEBUG_SoftwareBreakpoint;
    }
    SwitchNvRamSector();

    return (ret);
}

/**
 * @brief   Save the Non-Volatile container (nVVars) into free NVRAM Flash-sector (execution time 100ms).
 * @return  STD_ILLEGAL     If the NVRAM flash sector is not free (may be the previous erasing is fail).
 *          STD_NOT_OK      If the write or erase procedure fail.
 *          STD_OK          Otherwise.
 */
StdReturnType NvRamSwitchAll( void )
{
	StdReturnType ret = STD_OK;

    /* Switches All Error Frames. */
    //SwitchAllErrorFrames();
    
    /* Store Info Frame. */
    //SwitchesInfoFrameSetAndStore();
    
    /* Update the nVVars container.  */
	NvVarsUpdate();

	/* Prepare sector free for nVVars container. */
	SwitchNvRamSector();

    /* Store All NvVars. */
    if (SaveAllNvVars() != STD_OK)
    {
        ret = STD_ILLEGAL;
    }

    return ret;
}

void NvRamInit( void *_p_nVVars, void *_p_nVVarsDefault, const int _sizeof_nVVars)
{
    p_nVVars = _p_nVVars;
    p_nVVarsDefault = _p_nVVarsDefault;
    sizeof_nVVars = _sizeof_nVVars;

    NvRamSectorSelected = calib_flash_sector_1;
    NvRamSectorFree = MAX_CALIB_FLASH_SECTOR;
    NvRamSavingTimeCounter = 0L;
}
