// -heap 0x400

#if defined(USE_F28035)
#define BOOTLOADER_ADDRESS 			0x3F6000 // 035
#define SEGMENT_APPL_ADDRESS 		0x3E8000 // FLASHH 035
#elif defined(USE_F28069)
#define BOOTLOADER_ADDRESS 			0x3F4000 // 069
#define SEGMENT_APPL_ADDRESS		0x3D8000 // FLASHH 069
#else
#error add option: "Project Properties -> C2000 Linker -> Advanced Options -> Command File Preprocessing -> --define=USE_F28035"
#endif

MEMORY
{
PAGE 0 :   /* Program Memory */
   APPL_DESCRIPTOR        : origin = SEGMENT_APPL_ADDRESS, length = 0x000040     /* on-chip FLASH */

PAGE 1 :   /* Data Memory */
   BOOTLOADER_DESCRIPTOR  : origin = BOOTLOADER_ADDRESS, length = 0x40     /* on-chip FLASH */
   BOARD_PARAMS     : origin = 0x3F4040, length = 0x000070     			   /* on-chip FLASH-A */
   BOOTLOADER_BOOT_KEY    : origin = 0x0087FE, length = 2
}

SECTIONS
{
   codestart           : > BEGIN,      								PAGE = 0, TYPE = NOLOAD
   appl_descriptor     : > APPL_DESCRIPTOR,							PAGE = 0
   boot_key_section    : > BOOTLOADER_BOOT_KEY START(_boot_key_start), PAGE = 1
   bootloader_descr    : > BOOTLOADER_DESCRIPTOR, 					PAGE = 1, TYPE = NOLOAD
   bl_board_parameters    : > BOARD_PARAMS, START(_bl_board_parameters),  PAGE = 1, TYPE = NOLOAD
}

