/*
 * bootloader_descriptor.c
 *
 *  Created on: 20 nov 2019
 *      Author: bingo bongo
 */

#include <stdlib.h>
#include "bootloader_descriptor.h"

extern uint32 c_int00;
extern uint32 wd_disable;
#pragma DATA_SECTION(applDescriptor,"appl_descriptor")
const FlashSegmentDescriptorType applDescriptor = {
                                                 0x11111111U,            // uint32 crc;                 (bytes 0..3)
                                                 {0},                    // uint8 description[16];      (bytes 4..35)
                                                 0x01020304U,            // uint32 date;                (bytes 36..39)
                                                 {0},                    // uint8 swVersion[7];         (bytes 40..53)
                                                 0x2222U,                // uint16 segmentVersion;      (bytes 54..55)
                                                 0x11U,                  // uint8 compressEncrypt:8;    (byte 57)
                                                 0x0U,                   // uint8 segmentId:8;          (byte 56) APP (era 0x22)
                                                 0x0100U,                // uint16 minLoaderVers;       (bytes 58..59)
                                                 0x55555555U,            // uint32 masterSegmCrc;       (bytes 60..63)
                                                 0x66666666U,            // uint32 startAddr;           (bytes 64..67)
                                                 0x77777777U,            // uint32 maxEndAddr;          (bytes 68..71)
                                                 0x88888888U,            // uint32 sizeInFlash;         (bytes 72..75)
                                                 0x99999999U,            // uint32 compressedSize;      (bytes 76..79)
                                                 0xBBU,                  // uint8 addrSpId:8;           (byte 81)
                                                 0x03U,                  // uint8 loaderConfig:8;       (byte 80)
                                                 0xCAU,                  // uint16 padding2:8;          (byte 83)
                                                 0x01U,                  // uint16 endianness:8;        (byte 82)
                                                 0x0000U,                // uint16 hwId;                (bytes 84..85)
                                                 0x0101U,                // uint16 swId;                (bytes 86..87)
                                                 (uint32)(&wd_disable),  // uint32 entryPoint;          (bytes 88..91)
                                                 0xFFFFFFFFU,            // uint32 tempStartAddr        (bytes 92..95)
};                              //!< Descriptor of the main flash segment of the current program.


#pragma DATA_SECTION(bootloaderDescriptor,"bootloader_descr")
const FlashSegmentDescriptorType bootloaderDescriptor;
const FlashSegmentDescriptorType * all_descriptors[SEGMENT_LAST] = {&applDescriptor, NULL, NULL, NULL, &bootloaderDescriptor, NULL, NULL};

#ifdef USE_BOOTLOADER_POLARIZATION
#pragma DATA_SECTION(bootloader_board_parameters, "bl_board_parameters");
const BoardParameterType bootloader_board_parameters;
BoardParameterType board_parameters; // = bootloader_board_parameters;
#else
#pragma DATA_SECTION(board_parameters, "bl_board_parameters");
const BoardParameterType board_parameters;
#endif
