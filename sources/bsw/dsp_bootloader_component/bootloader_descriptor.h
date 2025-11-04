/// \file descriptors.h
/*
 * FlashSegmCreate program
 * Author: Francesco Esposito
 * Company: Evidence SRL
 * Date: January 2013
 */
#ifndef DESCRIPTOR_H
#define DESCRIPTOR_H

#include <stdint.h>
#include <stdbool.h>

#define uint8 unsigned char
#define uint16 uint16_t
#define uint32 uint32_t

#define SEGM_DESCRIPTOR_SIZE                (128)	///< Size of FlashSegmentDescriptorType. This macro is used only for documentation and for robustness with respect to code modifications (i.e. there's a check that ensures sizeof(FlashSegmentDescriptorType)=SEGM_DESCRIPTOR_SIZE)

/// Values for the compression field in 'compressEncrypt' in FlashSegmentDescriptorType.
/// CompressionType and EncryptionType must be compliant regarding to the presence or not of the sub-blocks structure (i.e. NO_COMPRESSION is not compliant with ENCRYPTION_FLAT_IMAGE).
typedef enum
{
    NO_COMPRESSION = 0,				///< Sub-blocks are not compressed. Sub-blocks structure is present.
    COMPRESSION_TYPE_0 = 1,			///< Sub-blocks are compressed using algorithm type 0. Sub-blocks structure is present.
    COMPRESSION_APPL_SPECIFIC = 2,	///< Binary image is compressed using a not specified algorithm. Sub-blocks structure is not present.
	COMPRESSION_FLAT_IMAGE = 3		///< Binary image is not compressed and sub-blocks structure is not present.
} CompressionType;

/// Values for the encryption field in 'compressEncrypt' in FlashSegmentDescriptorType.
/// CompressionType and EncryptionType must be compliant regarding to the presence or not of the sub-blocks structure (i.e. NO_COMPRESSION is not compliant with ENCRYPTION_FLAT_IMAGE).
typedef enum
{
    NO_ENCRYPTION = 0,				///< Sub-blocks are not encrypted. Sub-blocks structure is present.
    ENCRYPTION_TYPE_0 = 1,          ///< Sub-blocks are encrypted using algorithm type 0. Sub-blocks structure is present.
	ENCRYPTION_APPL_SPECIFIC = 2,   ///< Binary image is encrypted using a not specified algorithm. Sub-blocks structure is not present.
	ENCRYPTION_FLAT_IMAGE = 3       ///< Binary image is not encrypted and sub-blocks structure is not present.
} EncryptionType;

/// Descriptor of the 'flash segment'.
/// The descriptor is located at the start of each 'flash segment'.
/// The size of the descriptor is \ref SEGM_DESCRIPTOR_SIZE = 128 bytes.
/// The endianness of the data is target dependent (see \ref PPC56XX_ENDIANNESS, \ref TMS320_ENDIANNESS etc.).
///
/// For example the typedef on TMS320 is different from the typedef on PPC56xx, in order to consider the different endianness and data size.
typedef struct {
    uint32 crc;                 ///< (bytes 0..3) CRC of the whole flash segment, calculated after decompression and decryption. The calculation area includes the 128 bytes descriptor and do not includes the CRC itself - see ComputeCrc_Skip4(). \n The value is calculated during the realease file preparation.
    uint8 description[16];      ///< (bytes 4..35) Description of the release of the flash segment (ex. "Fixed bug in error DiagService"). Coding: ASCII coded, zero-termination is absent if the length is exactly 32. \n The original value is written in the .descr file.
    uint32 date;                ///< (bytes 36..51) Date of the release. This is a text field, and the syntax is not specified (ex. "18/01/2013 15:44"). Coding: ASCII coded, zero-termination is absent if the length is exactly 16. \n The original value is written in the .descr file.
    uint16 swVersion[7];        ///< (bytes 52..53) Version of the master flash segment. Display type: hex HH.HH. The counter starts from 00.01. \n The original value is written in the .descr file.
    uint16 segmentVersion;      ///< (bytes 54..55) Version of the flash segment. Display type: hex HH.HH. \n The counter re-starts from 00.01 each time 'swVersion' changes. \n For the master flash segment the only valid value is 00.01. \n The original value is written in the .descr file.
    uint8 compressEncrypt:8;    ///< (byte 57) Bits 0..3 'compressionType', possible values: 0=NO_COMPRESSION, 1=COMPRESSION_TYPE_0, 2=COMPRESSION_APPL_SPECIFIC, 3=COMPRESSION_FLAT_IMAGE. \n Bits 4..7 'encryptionType', possible values: 0=NO_ENCRYPTION, 1=ENCRYPTION_TYPE_0, 2=ENCRYPTION_APPL_SPECIFIC, 3=ENCRYPTION_FLAT_IMAGE. \n The original value is written in the .descr file.
    uint8 segmentId:8;          ///< (byte 56) Identifier of the segment. Possible values are 0=APPL, 1=CALIB_RAM, 2=CALIB_FLASH, 3=APPL_CP1. \n In multicore applications APPL is intended for core 0, and APPL_CP1 is for core processor 1. \n For bootloaders, there's one only flash segment with segmentId=0. \n The original value is written in the .descr file.
    uint16 minLoaderVers;       ///< (bytes 58..59) The version of the bootloader currently installed on the ECU must be at least 'minLoaderVers'. Display type: hex HH.HH. \n The original value is written in the .descr file.
    uint32 masterSegmCrc;       ///< (bytes 60..63) It's the CRC of the master flash segment. \n Used to link every flash segment with the related master flash segment. \n If the current flash segment is the master then the fields 'masterSegmCrc' must be 0. \n The value is calculated during the realease file preparation.
    uint32 startAddr;           ///< (bytes 64..67) Start address in flash. Must be always 4 byes long. \n The original value is written in the .descr file.
    uint32 maxEndAddr;          ///< (bytes 68..71) Maximum end address in flash for the segment (not included) (i.e. it's the first location after the end of the block). Must be always 4 byes long. \n The original value is written in the .descr file.
    uint32 sizeInFlash;         ///< (bytes 72..75) Actual size of the binary image in flash (i.e. uncompressed). Unit: bytes - 8 bits. \n Must be maxEndAddr >= startAddr + sizeInFlash (on TMS320 it's sizeInFlash/2 because sizeInFlash is expressed in 8 bit bytes). Include the descriptor, if descriptorInFlash==1. \n The value is calculated during the realease file preparation.
    uint32 compressedSize;      ///< (bytes 76..79) Size of the compressed segment. Unit: bytes - 8 bits. Always includes the 128 bytes descriptor (because the descriptor is always present in the release file) and the 16 bytes sub-block descriptors (if present). \n The value is calculated during the realease file preparation.
    uint8 addrSpId:8;           ///< (byte 81) Address Space Identifier. Used to identify the target device when there are multiple reprogrammable devices. Values are application dependant. \n The original value is written in the .descr file.
    uint8 loaderConfig:8;       ///< (byte 80) Bit0(LSB)='descriptorInFlash', possible values: 0=descriptor_not_copied_in_flash, 1=descriptor_copied_in_flash. \n Bit1='binaryPresent', if 0 the file doesn't contain the binary image. The original value is written in the .descr file.
    uint8 padding2:8;           ///< (byte 83) Padding
    uint8 endianness:8;         ///< (byte 82) Endianness type. Possible values: 1=PC_ENDIAN_IDX, 2=PPC56XX_ENDIAN_IDX, 3=TMS320_ENDIAN_IDX.
    uint16 hwId;                ///< (bytes 84..85) Used to link the 'release packet' to a compatible hardware. Display type: hex. \n Possible values are written in the documentation. The bootloader checks the 'hwId' and inhibit the programming if the 'hwId' doesn't match. \n The original value is written in the .descr file.
    uint16 swId;                ///< (bytes 86..87) Used to identify the type of the sw. Display type: hex. \n Possible values are written in the documentation. \n The original value is written in the .descr file.
    uint32 entryPoint;          ///< (bytes 88..91) Address of the entry point. The value is calculated by the compiler and then is copied during the realease file preparation.
    uint32 tempStartAddr;       ///< (bytes 92..95) If tempStartAddr!=0xFFFFFFFF, then this address overrides 'startAddr' during programming. Used for bootloader reprogramming, because the bootloader image is first copied to a temporary area. \n The original value is written in the .descr file.
    uint16 product_code[16];    ///< (bytes 96..127) Padding to reach the size of SEGM_DESCRIPTOR_SIZE=128 bytes.
} FlashSegmentDescriptorType;

/// Descriptor of the 'compressed sub-block'.
/// The descriptor is located at the start of each 'compressed sub-block'.
/// The descriptor is not used if compression is not used.
typedef struct {
    uint32 crcZ;                ///< CRC of the 'compressed sub-block' (the field itself (i.e. the first 4 bytes of the 'compressed sub-block') is not included in the calculation of the CRC - see ComputeCrc_Skip4()).
    uint32 crcU;            	///< CRC of the 'uncompressed sub-block'.
    uint32 comprDataSize;       ///< Size of the binary part of the 'compressed sub-block' (16 bytes descriptor not included). Max allowed value COMPR_DATA_MAX_SIZE.
    uint32 dataBlockSize;       ///< Size of the 'uncompressed sub-block' ('dataBlock'). The usual value is DATA_SUB_BLOCK_SIZE, except for the last 'sub-block' which size can be lesser.
} ComprSubBlockDescriptorType;

/**
 * data specific of the board
 */
//typedef struct _BoardParameterType BoardParameterType;
typedef struct _BoardParameterType {
    uint16 canid_target;          ///< CAN identifier of the target Node
    uint16 canid_tester;          ///< CAN identifier of the Tester Node
    uint16 kwp2000address_target; ///< Keyword 2000 address relative to the Target Node
    uint16 kwp2000address_tester; ///< Keyword 2000 address relative to the Tester Node
    uint16 can_speed;             ///< Can speed, typical 250K or 500K
    uint16 userdata;              ///< application specific data
    bool use_polarization;        ///< 1: with polarization method, 0: without
#ifdef USE_BOOTLOADER_POLARIZATION
    int (*update_board_parameters)(void*);
    uint16 padding[7];    //<   padding was zero in the non-polarization previous SW
#else
    uint16 padding[9];    //<   padding was zero in the non-polarization previous SW
#endif

} BoardParameterType;

typedef enum
{
    SEGMENT_APPL=0,
    SEGMENT_CALIB_RAM=1,
    SEGMENT_CALIB_FLASH=2,
    SEGMENT_APPL_CP1=3,  // In multiple-core applications APPL is intended for core 0, and APPL_CP1 is for core processor 1.
    SEGMENT_BL=4,
    SEGMENT_CLA_PROG=5,
    SEGMNET_CLA_MATH=6,
    SEGMENT_LAST
} SegmentIdType;

#ifdef USE_BOOTLOADER_POLARIZATION
extern BoardParameterType board_parameters;
extern const BoardParameterType bootloader_board_parameters;
#else
extern const BoardParameterType board_parameters;
#endif
extern const FlashSegmentDescriptorType bootloaderDescriptor;
extern const FlashSegmentDescriptorType * all_descriptors[];

#endif

