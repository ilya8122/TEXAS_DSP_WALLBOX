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
#include "NvRamFrame.h"
#include "InfoFrame.h"
#include "crc.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/

//#define	MODULE_ID		(18)

#define	NVRAM_TMP_BUFFER_LEN	    (0x20)	                                                /* Length of local buffer used by SwitchFrame function (32 bytes). */
#define FRAME_TS_OFFSET             ((size_t)0x0002)                                        /* Timestamp offset */
#define NVRAM_FRAME_IDX_FULL        (0x8000U)                                               /* Frame Index Full Bit. */
#define NVRAM_FRAME_IDX_EMPTY       (0x4000U)                                               /* Frame Index Empty Bit. */
#define NVRAM_FRAME_IDX_MASK        ( NVRAM_FRAME_IDX_FULL + NVRAM_FRAME_IDX_EMPTY )        /* Frame Index Mask. */

#define NVRAM_FRAME_ARRAY_PTR(C, S) ((const uint8_t*)( (uint32_t)(C)->frameArray + (uint32_t)nVVarsFlashSectorAddr[S] ))


/***************************
 * Global Data Definitions
 ***************************/

/*********************
 * Static Functions
 *********************/

/**
 * @brief   Switches Frames in Frame Logging System to a clean EEPROM Sector.
 * @param   ctxPtr        Frame Log Context.
 * @param   fromIdx       Source Frame Log Index.
 * @param   toIdx         Sink Frame Log Index.
 */
static void NvRamSwitchFrames( const NvRamFrameCtx_t *ctxPtr, size_t fromIdx, size_t toIdx)
{
    uint16_t tmp_buffer[NVRAM_TMP_BUFFER_LEN];
    uint16_t *fromPtr;
    uint16_t *toPtr;
    size_t len;
    size_t ofs;

    len = ( toIdx - fromIdx + 1 ) * ctxPtr->frameSize;
    ofs = ( fromIdx * ctxPtr->frameSize );
    fromPtr = (uint16_t *)( NVRAM_FRAME_ARRAY_PTR(ctxPtr, NvRamSectorSelected) + ofs );
    toPtr = (uint16_t *)( NVRAM_FRAME_ARRAY_PTR(ctxPtr, NvRamSectorFree) + ofs );

    while ( len )
    {
        ofs = ( len >= NVRAM_TMP_BUFFER_LEN )? NVRAM_TMP_BUFFER_LEN: len;
        memcpy(tmp_buffer, fromPtr, ofs);
        EepromWriteData(toPtr, tmp_buffer, ofs);
        toPtr += ofs;
        fromPtr += ofs;
        len -= ofs;
    }
}

/**
 * @brief Updates the Frame Index of Frame Logging System after a Frame Store.
 * @param ctxPtr
 * @param frameIndex
 */
static void NvRamFrameIndexUpdate(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex)
{
    size_t idx = ((*frameIndex) & ~NVRAM_FRAME_IDX_MASK);

    (*frameIndex) = (idx < ctxPtr->frameMaxNumber - 1) ? (((*frameIndex) & NVRAM_FRAME_IDX_FULL) | (idx + 1)) : NVRAM_FRAME_IDX_FULL;
}

/*****************
 * API Functions
 *****************/

/**
 * @brief   Initializes Frame Logging System.
 * @note    If NvRam Sector is populated with old Frames, then the frameIndex is incremented.
 * @param   ctxPtr          Frame Log Context.
 * @param   frameIndex      Frame Log Index.
 * @return  STD_OK          Always
 */
StdReturnType NvRamFrameInitIndex(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex)
{
    const uint8_t *frameNextPtr;
    const uint8_t *frameCurrPtr;
    uint32_t		frameCurrTs;
    uint32_t		frameNextTs;
    uint8_t		frameCrc;

    frameNextPtr = NVRAM_FRAME_ARRAY_PTR(ctxPtr, NvRamSectorSelected);
    if ( VerifyCrcCompact(frameNextPtr, ctxPtr->frameSize) == STD_OK )      /* The call to VerifyCrcCompact should be modified, crc module not initialized. */
    {
        *frameIndex = 0x0000U;
        do
        {
            frameCurrPtr = frameNextPtr;
            frameNextPtr += ctxPtr->frameSize;
            (void)EepromReadData( (uint16_t *)&frameCurrTs, (uint16_t *)(frameCurrPtr + FRAME_TS_OFFSET), sizeof(frameCurrTs) );
            (void)EepromReadData( (uint16_t *)&frameNextTs, (uint16_t *)(frameNextPtr + FRAME_TS_OFFSET), sizeof(frameNextTs) );
            frameCrc = VerifyCrcCompact( frameNextPtr, ctxPtr->frameSize );
        }while( (++(*frameIndex) < ctxPtr->frameMaxNumber - 1) && (frameCrc == STD_OK) && (frameCurrTs < frameNextTs) );

        if ( (*frameIndex) >= ctxPtr->frameMaxNumber - 1 )
        {
            (*frameIndex) = NVRAM_FRAME_IDX_FULL;
        }else
        {
            if ( frameCrc == STD_OK )
            {
                (*frameIndex) |= NVRAM_FRAME_IDX_FULL;
            }
            frameNextTs = frameCurrTs;
        }

//        if (GetClock10Msec() < frameNextTs)
//        {
//            SetClock10Msec(frameNextTs);
//        }GGG
    }else
    {
        (*frameIndex) = NVRAM_FRAME_IDX_EMPTY;
    }
    return (STD_OK);
}

/**
 * @brief   Checks if Frame Logging System is Empty.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @return  TRUE          The frame is empty.
 *          FALSE         Otherwise.
 */
bool NvRamFramesAreEmpty(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex)
{
    return((*frameIndex) & NVRAM_FRAME_IDX_EMPTY);
}

/**
 * @brief   Checks if Frame Logging System is Full.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @return  TRUE          The frame is full.
 *          FALSE         Otherwise.
 */
bool NvRamFramesAreFull(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex)
{
    return((*frameIndex) & NVRAM_FRAME_IDX_FULL);
}

/**
 * @brief   Switches All Frames in Logging System to a clean EEPROM Sector.
 * @param   ctxPtr          Frame Log Context.
 * @param   frameIndex      Frame Log Index.
 * @return  STD_OK          Always.
 */
StdReturnType NvRamSwitchAllFrames(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex)
{
    size_t idx;
    idx = (*frameIndex);

    if ( !(idx & NVRAM_FRAME_IDX_EMPTY) )
    {
        idx = ( idx & NVRAM_FRAME_IDX_FULL ) ? ( ctxPtr->frameMaxNumber - 1 ) : ( idx - 1 );
        NvRamSwitchFrames(ctxPtr, 0, idx);
    }
    return (STD_OK);
}
    

/**
 * @brief   Switches All Frames from Logging System to a clean EEPROM Sector.
 *          Set-up a new Frame and Store it into switched Logging System.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @param   framePtr      Frame Pointer.
 * @return  STD_NOT_OK    If the storing procedure fail.
 *          STD_OK        Otherwise.
 */
StdReturnType NvRamSwitchFramesAndStore(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex, const uint8_t *framePtr)
{
    StdReturnType ret = STD_OK;
    size_t idx;

    idx = ((*frameIndex) & ~NVRAM_FRAME_IDX_MASK);
    if ( idx )
    {
        NvRamSwitchFrames(ctxPtr, 0, (idx - 1));
    }

    ret = FlashDrvWrite((uint16_t *)(NVRAM_FRAME_ARRAY_PTR(ctxPtr, NvRamSectorFree) + (ctxPtr->frameSize * idx)),
                        (uint16_t *)framePtr, ctxPtr->frameSize, flash_calib_sect);

    if (((*frameIndex) & NVRAM_FRAME_IDX_FULL ) && ((ctxPtr->frameMaxNumber - 1) > idx))
    {
        NvRamSwitchFrames(ctxPtr, idx + 1, (ctxPtr->frameMaxNumber - 1));
    }
    NvRamFrameIndexUpdate(ctxPtr, frameIndex);

    return (ret);
}

/**
 * @brief   Store a new Frame into Logging Context.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Destination Frame Log Index.
 * @param   framePtr      Source Frame Pointer.
 * @return  STD_NOT_OK    If the flash writing phase fail.
 *          STD_OK        Otherwise.
 */
StdReturnType NvRamFrameStore(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex, const uint8_t *framePtr)
{
    StdReturnType ret = STD_OK;
    size_t idx;

    idx = ((*frameIndex) & ~NVRAM_FRAME_IDX_MASK);

    ret = FlashDrvWrite((uint16_t *)(NVRAM_FRAME_ARRAY_PTR(ctxPtr, NvRamSectorFree) + (ctxPtr->frameSize * idx)),
                        (uint16_t *)framePtr, ctxPtr->frameSize, flash_calib_sect );
    NvRamFrameIndexUpdate(ctxPtr, frameIndex);

    return (ret);
}

/**
 * @brief   Clear Frame Logging System, the frameIndex is cleared.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @return  STD_OK       Always.
 */
StdReturnType NvRamFrameClear(const NvRamFrameCtx_t *ctxPtr, size_t *frameIndex)
{

    /* Set Empty Index. */
    (*frameIndex) = NVRAM_FRAME_IDX_EMPTY;

    return ( STD_OK );
}

/**
 * @brief   Retrieves the Number of Frames stored into Logging System.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @param   frameNum      Frame Number pointer, used to memorize the .
 * @return  STD_OK        Always.
 */
StdReturnType NvRamFrameGetNumber(const NvRamFrameCtx_t *ctxPtr, const size_t *frameIndex, size_t *frameNum)
{
    size_t		    idx;
    StdReturnType	ret = STD_OK;

    idx = (*frameIndex);

    (*frameNum) = ( (idx & NVRAM_FRAME_IDX_FULL) ? ctxPtr->frameMaxNumber :
                        (!(idx & NVRAM_FRAME_IDX_EMPTY) ? (idx & ~NVRAM_FRAME_IDX_MASK) : 0x0000U) );
    return (ret);
}

/**
 * @brief   Retrieves a specific Frame, identified by frameIndex, from Logging System.
 * @param   ctxPtr        Frame Log Context.
 * @param   frameIndex    Frame Log Index.
 * @param   frameNum      Frame Number requested.
 * @param   framePtr      Frame Pointer used to memorize the requested frame of the Log Context.
 * @return  STD_NOT_OK    If the Frame Log Context reading fail (address or size incorrect).
 *          STD_OK        Otherwise.
 */
StdReturnType NvRamFrameGet(const NvRamFrameCtx_t *ctxPtr, const size_t *frameIndex, size_t frameNum, const uint8_t *framePtr)
{
    size_t		    n=0;
    size_t		    idx;
    StdReturnType	ret = STD_OK;

    /*  Retrieves current Number of Frames stored. */
    (void)NvRamFrameGetNumber(ctxPtr, frameIndex, &n);

    if ((n != 0x0000U) && (frameNum < n))
    {
        idx = frameNum;
        frameNum = (*frameIndex);
        if (frameNum & NVRAM_FRAME_IDX_FULL)
        {
            idx += (frameNum & ~NVRAM_FRAME_IDX_MASK);
        }
        frameNum = ctxPtr->frameMaxNumber;
        if ((n == frameNum) && (idx > frameNum - 1))
        {
            idx -= frameNum;
        }

        ret = EepromReadData((uint16_t *)framePtr,
                             (uint16_t *)(NVRAM_FRAME_ARRAY_PTR(ctxPtr, NvRamSectorSelected) + (idx * ctxPtr->frameSize)),
                             ctxPtr->frameSize );
    }

    return (ret);
}

/**
 * @brief   NonVolatile Manager Task used to save periodically (NVRAM_SAVE_PERIOD) the NvVars structure.
 * @note    1) Task period recommended: NVRAM_TASK_PERIOD = 250 msec.
 * @note    2) In this application it is been chosen to save NvVars Context at the keyOff event.
 */
#define NVRAM_SAVE_PERIOD           (0x00054600U)       /* 345600 * 250 msec = 24h */
void NvRamTask( void )
{
    NvRamSavingTimeCounter++;
    if (NvRamSavingTimeCounter >= NVRAM_SAVE_PERIOD)
    {
        /* Save the NvVars Context in EEPROM and switches to clean EEPROM Sector. */
        NvRamSwitchAll();

        /* Counter Reset */
        NvRamSavingTimeCounter = 0x00000000U;
    }
}
