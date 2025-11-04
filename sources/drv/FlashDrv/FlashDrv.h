/**
  ******************************************************************************
  * @file    FlashDrv.h
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    1-Nov-2017
  * @brief   Flash Memory driver header file.
  ******************************************************************************
  */

#ifndef FLASHDRV_H
#define FLASHDRV_H

// Platform level includes
//#include "BswCommon.h"
// Configuration/interface level includes
#include "FlashCfg.h"
#include "Utilities.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/

#define EepromWriteData(dest, src, len)     FlashDrvWrite((dest), (src), (len), flash_calib_sect)

#define EepromEraseData(dest, len)          FlashDrvErase((uint32_t)(dest), (uint32_t)(len))

/*********************************
 * Global Prototype Declarations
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
extern StdReturnType EepromReadData(uint16_t *dest, const uint16_t *source, uint16_t length);

/**
 * @brief   Initialize the FlashDrv module.
 * @return  STD_OK  Always
 */
extern StdReturnType FlashDrvInit( void );

/**
 * @brief   The function erase the specified flash sector.
 * @param   addr    Start address of the sector will be erase.
 * @param   size    Size of erasing sector.
 * @return  STD_NOT_OK  If sector address and size are not correct or erasing procedure fail.
 *          STD_OK      Otherwise
 */
extern StdReturnType FlashDrvErase(uint32_t addr, uint32_t size);

/**
 * @brief   Program a flash area using a given buffer of data.
 * @note    Several checks are doing on size and space address to avoid erroneous writings.
 * @param   dest        Destination flash address where copy the source Ram buffer.
 * @param   source      Ram address that is the source buffer.
 * @param   length      Length of buffer (unit: word)
 * @param   type        Which flash sector the destination address falls in.
 * @return  STD_NOT_OK  If size, space address and programming phase checks fail.
 *          STD_OK      Otherwise.
 */
extern StdReturnType FlashDrvWrite(uint16_t *dest, uint16_t *source, uint32_t length, FlashSector_t type);

/*********************************
 * UNIT Tests section
 *********************************/

#ifdef FLASHDRV_UNIT_TEST
StdReturnType FlashDrvUnitTest( void );
#endif //FLASHDRV_UNIT_TEST

#endif      // FLASHDRV_H
