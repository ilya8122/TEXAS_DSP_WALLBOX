/**
  ******************************************************************************
  * @file    FlashCfg.c
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    1-Nov-2017
  * @brief   Flash Driver configuration file.
  ******************************************************************************
  */

#include "DSP28x_Project.h"
//#include "BswCommon.h"
#include "FlashCfg.h"

/*******************************
 * Defines and Typedefs Section
 *******************************/

/*********************************
 * Global Variables section
 *********************************/

/*************************
 * User Function Section
 *************************/

/**
 * @brief   Check whether a size referred to the memory is valid or not.
 *          This function performs a simplified check to detect illegal memory size
 * @param   size    Dimension (unit:words - 16 bits) of the memory region.
 * @param   type    Type of sector used to map the memory region.
 * @return  false   If dimension is up of max type sector dim.
 *          TRUE    Otherwise.
 */
bool CheckFlashMemorySize(uint32_t size, FlashSector_t type)
{
    bool retVal = false;

    switch (type)
    {
        case flash_booloader_sect:
            retVal = (size <= FLASH_SECTOR_SIZE);
            break;
        case flash_appl_sect:
            retVal = (size <= FLASH_TWOSECTORS_SIZE);
            break;
        case flash_cla_prog_sect:
            retVal = (size <= FLASH_SECTOR_SIZE);
            break;
        case flash_calib_sect:
            retVal = (size <= FLASH_SECTOR_SIZE);
            break;
        case flash_cla_math_sect:
            retVal = (size <= FLASH_SECTOR_SIZE);
            break;
        default:
            retVal = false;
            break;
    }
    return retVal;
}

/**
 * @brief   Check whether an address is available for direct writing (RAM).
 *          This function performs a simplified check to detect illegal memory access.
 * @param   addr    Memory Address will be access.
 * @return  false   If memory address input is over physical memory range.
 *          TRUE    Otherwise
 */
bool CheckRamMemoryAddress(uint32_t addr)
{
    bool retVal = false;

    retVal = ( ((addr >= RAM_M0_START) && (addr <= RAM_M1_END))             // RAM M0, M1
                || ((addr >= RAM_L0_START) && (addr <= RAM_L8_END)) );      // RAM L0, L1, L2, L3, L4, L5, L6, L7, L8

#ifdef DEVELOPMENT
    if ( ! retVal )
    {
        DEBUG_SoftwareBreakpoint;;
    }
#endif      // DEVELOPMENT

    return retVal;
}

/**
 * @brief   Check whether an address is available for direct reading (FLASH).
 *          This function performs a simplified check to detect illegal memory access.
 * @param   addr    Memory Address will be access.
 * @param   type    Type of sector used to map the memory region.
 * @return  false   If memory address input is over physical memory range of the relative memory region.
 *          TRUE    Otherwise.
 */
bool CheckFlashMemoryAddress(uint32_t addr, FlashSector_t type)
{
    bool retVal = false;

    switch (type)
    {
        case flash_booloader_sect:
            retVal = ((addr >= FLASH_SECTORA_START) && (addr <= FLASH_SECTORA_END));        // FLASH_A
            break;
        case flash_appl_sect:
            retVal = ((addr >= FLASH_SECTORH_START) && (addr <= FLASH_SECTORG_END));        // FLASH_H, FLASH_G
            break;
        case flash_cla_prog_sect:
            retVal = ((addr >= FLASH_SECTORE_START) && (addr <= FLASH_SECTORE_END));        // FLASH_E
            break;
        case flash_calib_sect:
            retVal = ((addr >= FLASH_SECTORD_START) && (addr <= FLASH_SECTORC_END));        // FLASH_D, FLASH_C
            break;
        case flash_cla_math_sect:
            retVal = ((addr >= FLASH_SECTORB_START) && (addr <= FLASH_SECTORB_END));        // FLASH_B
            break;
        default:
            retVal = false;
            break;
    }

#ifdef DEVELOPMENT
    if ( ! retVal )
    {
        DEBUG_SoftwareBreakpoint;;
    }
#endif      // DEVELOPMENT

    return retVal;
}
