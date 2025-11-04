/**
  ******************************************************************************
  * @file    FlashCfg.h
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    1-Nov-2017
  * @brief   Flash Driver configuration header file.
  ******************************************************************************
  */

#ifndef FLASHCFG_H
#define FLASHCFG_H

#include <stdbool.h>
#include <stdint.h>

/*******************************
 * Defines and Typedefs Section
 *******************************/
#define RAM_M0_START                0x000040
#define RAM_M0_END                  0x0003FF
#define RAM_M1_START                0x000400
#define RAM_M1_END                  0x0007FF
#define RAM_L0_START                0x008000
#define RAM_L0_END                  0x0087FF
#define RAM_L1_START                0x008800
#define RAM_L1_END                  0x008BFF
#define RAM_L2_START                0x008C00
#define RAM_L2_END                  0x008FFF
#define RAM_L3_START                0x009000
#define RAM_L3_END                  0x009FFF
#define RAM_L4_START                0x00A000
#define RAM_L4_END                  0x00BFFF
#define RAM_L5_START                0x00C000
#define RAM_L5_END                  0x00DFFF
#define RAM_L6_START                0x00E000
#define RAM_L6_END                  0x00FFFF
#define RAM_L7_START                0x010000
#define RAM_L7_END                  0x011FFF
#define RAM_L8_START                0x012000
#define RAM_L8_END                  0x013FFF

#define FLASH_SECTORA_START         0x3F4000
#define FLASH_SECTORA_END           0x3F7FFF
#define FLASH_SECTORB_START         0x3F0000
#define FLASH_SECTORB_END           0x3F3FFF
#define FLASH_SECTORC_START         0x3EC000
#define FLASH_SECTORC_END           0x3EFFFF
#define FLASH_SECTORD_START         0x3E8000
#define FLASH_SECTORD_END           0x3EBFFF
#define FLASH_SECTORE_START         0x3E4000
#define FLASH_SECTORE_END           0x3E7FFF
#define FLASH_SECTORF_START         0x3E0000
#define FLASH_SECTORF_END           0x3E3FFF
#define FLASH_SECTORG_START         0x3DC000
#define FLASH_SECTORG_END           0x3DFFFF
#define FLASH_SECTORH_START         0x3D8000
#define FLASH_SECTORH_END           0x3DBFFF
#define FLASH_SECTOR_SIZE           0x004000
#define FLASH_TWOSECTORS_SIZE       0x008000
#define FLASH_ENTRYPOINT_START      0x3F7FF6
#define FLASH_ENTRYPOINT_END        0x3F7FF7
#define FLASH_READ_REGION1_START    0x000000
#define FLASH_READ_REGION1_END      0x00157F
#define FLASH_READ_REGION2_START    0x004000
#define FLASH_READ_REGION2_END      0x013FFF
#define FLASH_READ_REGION3_START    0x3D8000
#define FLASH_READ_REGION3_END      0x3FBFFF

typedef enum {
    flash_booloader_sect,
    flash_appl_sect,
    flash_cla_prog_sect,
    flash_calib_sect,
    flash_cla_math_sect,
    flash_sect_max
} FlashSector_t;


/*********************************
 * Global Prototype Declarations
 *********************************/

bool CheckFlashMemorySize(uint32_t, FlashSector_t);
bool CheckRamMemoryAddress( uint32_t );
bool CheckFlashMemoryAddress(uint32_t, FlashSector_t);

#endif /* FLASHCFG_H */
