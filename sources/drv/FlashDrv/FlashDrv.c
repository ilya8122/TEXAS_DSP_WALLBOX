/**
  ******************************************************************************
  * @file    FlashDrv.c
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    1-Nov-2017
  * @brief   Flash API driver.
  ******************************************************************************
  */

#include "FlashDrv.h"
#include <stddef.h>

#define CPU_RATE        11.111L                     //!< valid for a 90MHz CPU clock speed (SYSCLKOUT)

#include "F2806x_Device.h"

// Platform level includes
//#include "BswCommon.h"
// Configuration/interface level includes
#include "FlashCfg.h"
// Driver level includes
#include "Flash2806x_API_Library.h"
//#include "Mcu.h"
// Bsw level includes
//#include "Error.h"
#include "Utilities.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/
#define MODULE_ID   (5)

/*********************************
 * Static Variables section
 *********************************/
#ifdef	DEVELOPMENT
static InitializationStateType initializationState = COMPONENT_STATE_NOT_INIZIALIZED;
#endif	/* DEVELOPMENT */

/*********************************
 * Global Variables section
 *********************************/
FLASH_ST flashStatus;

/*********************************
 * Global Prototype Declarations
 *********************************/
extern void InitFlash(void);

/*********************************
 * API section
 *********************************/

/**
 * @brief   Read from EEPROM a block of data.
 * @note    This function can be used to read any scalar variable that is mapped into EEPROM.
 * @param   dest        Destination address in RAM.
 * @param   source      Source data address in EEPROM memory space.
 * @param   length      Any value less or equal to EEPROM_SECTOR_SIZE
 * @return  STD_OK      If params are correct.
 *          STD_NOT_OK  Otherwise.
 */
StdReturnType EepromReadData(uint16_t *dest, const uint16_t *source, uint16_t length)
{
#ifdef  DEVELOPMENT
    if (initializationState != COMPONENT_STATE_INIZIALIZED)
    {
        DEBUG_SoftwareBreakpoint;
        return( STD_NOT_OK );
    }
#endif  /* DEVELOPMENT */

    /* Check parameters */
    if (CheckFlashMemorySize(length, flash_calib_sect) == false)
    {
        DEBUG_SoftwareBreakpoint;
        return( STD_NOT_OK );
    }
    if (CheckFlashMemoryAddress((uint32_t)source, flash_calib_sect) == false)
    {
        DEBUG_SoftwareBreakpoint;
        return( STD_NOT_OK );
    }
    if (CheckFlashMemoryAddress((uint32_t)source + length - 1, flash_calib_sect) == false)
    {
        DEBUG_SoftwareBreakpoint;
        return( STD_NOT_OK );
    }

    /* Read Data */
    while (length--)
    {
        *(dest++) = *(source++);
    }

    return( STD_OK );
}

/**
 * @brief   The function erase the specified flash sector.
 * @note    The Global Interrupts are disable while execution of that API.
 * @param   addr    Start address of the sector will be erase.
 * @param   size    Size of erasing sector.
 * @return  STD_NOT_OK  If sector address and size are not correct or erasing procedure fail.
 *          STD_OK      Otherwise
 */
StdReturnType FlashDrvErase( uint32_t addr, uint32_t size )
{
    StdReturnType retVal = STD_OK;
    uint16_t  res=0;
    __attribute__((unused)) uint16_t sectorMask = 0U;
	
	if ( (addr == FLASH_SECTORH_START) && (size == FLASH_TWOSECTORS_SIZE) )
    {
        sectorMask = SECTORH | SECTORG;
    }
	else if ( (addr == FLASH_SECTORH_START) && (size == FLASH_SECTOR_SIZE) )
	{
		sectorMask = SECTORH;
	}
	else if ( (addr == FLASH_SECTORG_START) && (size == FLASH_SECTOR_SIZE) )
    {
        sectorMask = SECTORG;
    }
	else if ( (addr == FLASH_SECTORF_START) && (size == FLASH_SECTOR_SIZE) )
	{
		sectorMask = SECTORF;
	}
	else if ( (addr == FLASH_SECTORE_START) && (size == FLASH_SECTOR_SIZE) )
	{
		sectorMask = SECTORE;
	}
	else if ( (addr == FLASH_SECTORD_START) && (size == FLASH_SECTOR_SIZE) )
    {
        sectorMask = SECTORD;
    }
	else if ( (addr == FLASH_SECTORC_START) && (size == FLASH_SECTOR_SIZE) )
    {
        sectorMask = SECTORC;
    }
	else if ( (addr == FLASH_SECTORB_START) && (size == FLASH_SECTOR_SIZE) )
	{
		sectorMask = SECTORB;
	}
	else
	{
		// Parameters addr + size not managed
        retVal = STD_NOT_OK;
		DEBUG_SoftwareBreakpoint;
	}

	if (retVal == STD_OK)
	{
		DINT;
	    res = Flash_Erase(sectorMask, &flashStatus);
	    EINT;
		if(res != STATUS_SUCCESS)
		{
			retVal = STD_NOT_OK;
		}
	}
    
#ifdef ENABLE_WATCHDOG
    EnableDog();    // Re-enable watchdog, because FlashAPI disables it
#endif      // ENABLE_WATCHDOG
    
    return retVal;    
}

/**
 * @brief   Program a flash area using a given buffer of data.
 * @note    Several checks are doing on size and space address to avoid erroneous writings.
 * @note    The Global Interrupts are disable while execution of that API.
 * @param   dest        Destination flash address where copy the source Ram buffer.
 * @param   source      Ram address that is the source buffer.
 * @param   length      Length of buffer (unit: word)
 * @param   type        Which flash sector the destination address falls in.
 * @return  STD_NOT_OK  If size, space address and programming phase checks fail.
 *          STD_OK      Otherwise.
 */
StdReturnType FlashDrvWrite(uint16_t *dest, uint16_t *source, uint32_t length, FlashSector_t type)
{
	uint16_t res=0;
    StdReturnType retVal = STD_OK;

#ifdef	DEVELOPMENT
    if (initializationState != COMPONENT_STATE_INIZIALIZED)
    {
        // SetErrorFatal(ERR_ID_Development, TRUE);  // Component not initialized.
        return(STD_NOT_OK);
    }
#endif	/* DEVELOPMENT */
    
    // Check parameters
    if (CheckFlashMemorySize(length, type) == false)
    {
    	DEBUG_SoftwareBreakpoint;
        return(STD_NOT_OK);
    }
    if (CheckFlashMemoryAddress((uint32_t)dest, type) == false)
    {
    	DEBUG_SoftwareBreakpoint;
        return(STD_NOT_OK);
    }
    if (CheckFlashMemoryAddress((uint32_t)dest + length - 1, type) == false)
    {
    	DEBUG_SoftwareBreakpoint;
        return(STD_NOT_OK);
    }
    /* Flash Program Phase */
    DINT;
	res = Flash_Program((uint16_t *)dest, (uint16_t *)source, length, &flashStatus);
	EINT;
    if(res != STATUS_SUCCESS)
	{
    	DEBUG_SoftwareBreakpoint;
        retVal = STD_NOT_OK;
	}
	/* Verify Flash Phase */
    if (retVal == STD_OK)
    {
        DINT;
        res = Flash_Verify((uint16_t *)dest, (uint16_t *)source, length, &flashStatus);
        EINT;
        if(res != STATUS_SUCCESS)
        {
            DEBUG_SoftwareBreakpoint;
            retVal = STD_NOT_OK;
        }
    }
    
#ifdef ENABLE_WATCHDOG
    EnableDog();    // Re-enable watchdog, because FlashAPI disables it
#endif      // ENABLE_WATCHDOG

	return(retVal);
}


/**
 * @brief   Initialize the FlashDrv module.
 * @return  STD_OK  Always
 */
StdReturnType FlashDrvInit(void)
{
#ifdef	DEVELOPMENT
    if (initializationState == COMPONENT_STATE_INIZIALIZED)
    {
        // SetErrorFatal(ERR_ID_Development, TRUE);      // Component already initialized.
        return(STD_WRONG_SEQUENCE);
    }
    initializationState = COMPONENT_STATE_NOT_INIZIALIZED;
#endif	/* DEVELOPMENT */

/*  Following operation it's not needed because of APIs Flash are loaded in ROM.
 *
 *  memcpy( (uint16_t*)&Flash28_API_LoadStart , (uint16_t*)&Flash28_API_LoadEnd , (Uint32)&Flash28_API_RunStart );
 *
 */
	EALLOW;
	Flash_CPUScaleFactor = SCALE_FACTOR;
	Flash_CallbackPtr = NULL;
	EDIS;
	InitFlash();
    
#ifdef	DEVELOPMENT
    initializationState = COMPONENT_STATE_INIZIALIZED;
#endif	/* DEVELOPMENT */

	return( STD_OK );
}

/*********************************
 * UNIT Tests section
 *********************************/

#ifdef PORTDRV_UNIT_TEST
StdReturnType FlashDrvUnitTest( void )
{}
#endif /* PORTDRV_UNIT_TEST */
