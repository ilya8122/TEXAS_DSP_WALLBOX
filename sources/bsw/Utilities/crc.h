/**
  ******************************************************************************
  * @file    crc.h
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    05-Jun-2017
  * @brief   Header file for CRC functionalities.
  ******************************************************************************
  */

#ifndef CRC_H
#define CRC_H

#include <stdint.h>

#include "Utilities.h"

//#include "BswCommon.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/

#define POLYNOMIAL      0x04C11DB7U                          //!< Standard CRC-32 polynomial
#define WIDTH           (CHAR_BIT * sizeof(crc32_t))
#define TOPBIT          ((uint32_t)1U << (WIDTH - 1))	        // MODIFICA IMPORTANTE; cast a uint32_t necessario

// handling architectures with byte composed by 16 bits (check CHAR_BIT compiler macro for find out this info)
#if defined(CHAR_BIT) && (CHAR_BIT == 16)
#define EXTRACT_DATA_FROM_COMPACT_ARRAY(message, byte)  ( ( (message[byte/2]) >> ((~(byte%2))*8) ) & 0x00FF )
#else
#define EXTRACT_DATA_FROM_COMPACT_ARRAY(message, byte)  ( message[byte] )
#endif

/* bit by bit
 * The width of the CRC calculation and result.
 * Modify the typedef for a 16 or 32-bit CRC standard.
 */
typedef uint32_t  crc32_t;                                    //!< Standard CRC-32 type


/********************************
 * Global Functions Declaration
 ********************************/

extern crc32_t ComputeCrc( uint8_t const message[], size_t length );
extern crc32_t ComputeCrc_partial( uint8_t const message[], size_t length, crc32_t base );
extern crc32_t ComputeCrcCompact( uint8_t const message[], size_t length_w );
extern crc32_t ComputeCrcCompact_Skip4( uint8_t const message[], size_t length_w );
extern crc32_t ComputeCrc_Skip4( uint8_t const message[], size_t length );
extern StdReturnType VerifyCrc( uint8_t const message[], size_t length );
extern StdReturnType VerifyCrcCompact( uint8_t const message[], size_t length_w );
#ifdef	CRC_RAM_AUTOGENETED_TABLE
extern void CrcInit( void );
#endif	/* CRC_RAM_AUTOGENETED_TABLE */

#endif
