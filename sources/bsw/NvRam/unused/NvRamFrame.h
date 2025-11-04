/**
  ******************************************************************************
  * @file    NvRam.h
  * @author  Davide Di Baccio & Giuseppe Serano (Evidence srl)
  * @version V1.0.0
  * @date    15-Feb-2018
  * @brief   NonVolatile RAM header file.
  ******************************************************************************
  */

#pragma once

// Platform level includes
//#include "BswCommon.h"
// Configuration/interface level includes
//#include "NvRamCfg.h"
#include "bsw/Utilities/Utilities.h"
#include "crc.h"

/**
 * @brief   Initializes Frame Logging System.
 * @note    If NvRam Sector is populated with old Frames, then the frameIndex is incremented.
 * @param   ctxPtr          Frame Log Context.
 * @param   frameIndex      Frame Log Index.
 * @return  STD_OK          Always
 */
extern StdReturnType NvRamFrameInitIndex( const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex );

/**
 * @brief   Checks if Frame Logging System is Empty.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @return  TRUE          The frame is empty.
 *          FALSE         Otherwise.
 */
extern bool NvRamFramesAreEmpty( const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex );

/**
 * @brief   Checks if Frame Logging System is Full.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @return  TRUE          The frame is full.
 *          FALSE         Otherwise.
 */
extern bool NvRamFramesAreFull( const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex );

/**
 * @brief   Switches All Frames in Logging System to a clean EEPROM Sector.
 * @param   ctxPtr          Frame Log Context.
 * @param   frameIndex      Frame Log Index.
 * @return  STD_OK          Always.
 */
extern StdReturnType NvRamSwitchAllFrames( const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex );

/**
 * @brief   Switches All Frames from Logging System to a clean EEPROM Sector.
 *          Set-up a new Frame and Store it into switched Logging System.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @param   framePtr      Frame Pointer.
 * @return  STD_NOT_OK    If the storing procedure fail.
 *          STD_OK        Otherwise.
 */
extern StdReturnType NvRamSwitchFramesAndStore( const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex, const uint8_t *framePtr );

/**
 * @brief   Store a new Frame into Logging Context.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Destination Frame Log Index.
 * @param   framePtr      Source Frame Pointer.
 * @return  STD_NOT_OK    If the flash writing phase fail.
 *          STD_OK        Otherwise.
 */
extern StdReturnType NvRamFrameStore( const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex, const uint8_t *framePtr );

/**
 * @brief   Clear Frame Logging System, the frameIndex is cleared.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @return  STD_OK       Always.
 */
extern StdReturnType NvRamFrameClear( const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex );

/**
 * @brief   Retrieves the Number of Frames stored into Logging System.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @param   frameNum      Frame Number.
 * @return  STD_OK        Always.
 */
extern StdReturnType NvRamFrameGetNumber( const NvRamFrameCtx_t *ctxPtr, const size_t *frameIndex, size_t *frameNum );

/**
 * @brief   Retrieves a specific Frame, identified by frameIndex, from Logging System.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @param   frameNum      Frame Number requested.
 * @param   framePtr      Frame Pointer used to memorize the requested frame of the Log Context.
 * @return  STD_NOT_OK    If the Frame Log Context reading fail (address or size incorrect).
 *          STD_OK        Otherwise.
 */
extern StdReturnType NvRamFrameGet( const NvRamFrameCtx_t *ctxPtr, const size_t *frameIndex, size_t frameNum, const uint8_t *framePtr );

/**
 * @brief   Save the Non-Volatile container (nVVars) into free NVRAM Flash-sector (execution time 100ms).
 * @return  STD_ILLEGAL     If the NVRAM flash sector is not free (mey be the previous erasing is fail).
 *          STD_NOT_OK      If the write or erase procedure fail.
 *          STD_OK          Otherwise.
 */
extern StdReturnType NvRamSwitchAll( void );

