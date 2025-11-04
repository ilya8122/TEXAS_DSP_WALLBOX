/**
  ******************************************************************************
  * @file    InfoFrame.c
  * @author  Davide Di Baccio & Giuseppe Serano (Evidence srl)
  * @version V1.0.0
  * @date    31-Jul-2017
  * @brief   This file implements the DiagService_Component component for the
  * part related to the saving/retrieving of time sequence of a specific data
  * of the application.
  * Data is saved to RAM and can be read from an external tool by using diagnostic commands.
  * - REQ: Save the content of given CAN messages to the CAN freeze frame.
  * Example of usage of the 'CAN Info Frame' function.
  * -# Call InfoFrameInit() to initialize the 'CAN Info Frame' function.
  * -# Call SetCanDrvInfoFrame() (in CanDrv.c) to enable/disable specific CAN messages.
  * -# Call SetCanInfoFrame() to globally enable/disable the 'CAN Info Frame' function.
  * From now on, the specified messages will be saved in the 'CAN Info Frame' memory.
  * -# Call SetCanDrvInfoFrameCountdown() to save a given number of messages and then stop the saving.
  * The function can be called in case of errors, in order to save in the 'CAN Info Frame' memory some
  *  messages before the event, and some messages after the event.
  *
  * Example of usage of the 'Data freeze frame' function.
  * -# Call InfoFrameInit() to initialize the 'Data freeze frame' function.
  * -# Call SetAcqVariable() to set the variable to be acquired.
  * -# Call StartAcq() to start the acquisition.
  * -# Call AcqCountdown() to stop the acquisition after a delay or call StartAcq() to stop the acquisition immediately.
  *
  ******************************************************************************
  */

#include <drv/flashdrv/FlashDrv.h>
#include <string.h>
//#include "BswCommon.h"
#include "InfoFrame.h"
//#include "Error.h"
#include "NvRam.h"
#include "crc.h"
//#include "ApplManager.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/

#define MODULE_ID   (23)

#define INFO_FRAME_ARRAY_POINTER    NVVARS_SEGMENT_SIZE         // EEPROM pointer of ErrorFrame items

/***************************
 * Static Data Definitions
 ***************************/

#ifdef	DEVELOPMENT
static InitializationStateType initializationState = COMPONENT_STATE_NOT_INIZIALIZED;           // Internal state of the component
#endif	/* DEVELOPMENT */

static size_t       InfoFrame_index;                             // Frame Indexes.
static InfoFrame_t  InfoFrame_buffer;                            // Frame Buffer.

// Info Frame Context.
static const NvRamFrameCtx_t InfoFrame_ctx = { (const uint8_t *)INFO_FRAME_ARRAY_POINTER,
                                                 INFO_FRAME_SIZE,
                                                 INFO_FRAMES_MAX_NUMBER };

/***************************
 * Static Function
 ***************************/

/**
 * @brief Set-up an 'Info Frame'.
 */
static void InfoFrameSet(void)
{
#ifdef  DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState == COMPONENT_STATE_NOT_INIZIALIZED) );
#endif  /* DEVELOPMENT */
    /* [GS}: UTILIZZARE Swap32_word() per grandezze a 32 bit?!? */
#if 0   /* [GS]: TODO, Info Frame Fill Data. */
    InfoFrame_buffer.data.absMinTemp  =
    sint8 absMinTemp;                       ///<  1 5 ABSOLUTE minimal temperature (Unit: °C - Delta: 120, -40) of battery lifecycle.
    uint8_t absMinTempSensId;                 ///<  2 5 Sensor Identifier number that sensed absolute minimal temperature.
    uint32 absMinTempTimeStamp;             ///<  6 5 ABSOLUTE timestamp last minimal temperature.

    sint8 absMaxTemp;                       ///<  7 5 ABSOLUTE maximal temperature (Unit: °C - Delta: 120, -40) of battery lifecycle.
    uint8_t absMaxTempSensId;                 ///<  8 5 Sensor Identifier number that sensed absolute maximal temperature.
    uint32 absMaxTempTimeStamp;             ///< 12 5 ABSOLUTE timestamp last maximal temperature.

    uint16 absMinVoltage;                   ///< 14 5 ABSOLUTE minimal valtage (Unit: mV) of battery lifecycle.
    uint8_t absMinVoltageCellId;              ///< 15 5 Cell Identifier number that sensed absolute minimal valtage.
    uint32 absMinVoltageTimeStamp;          ///< 19 5 ABSOLUTE timestamp last minimal valtage.

    uint16 absMaxVoltage;                   ///< 21 5 ABSOLUTE maximal valtage (Unit: mV) of battery lifecycle.
    uint8_t absMaxVoltageCellId;              ///< 22 5 Cell Identifier number that sensed absolute maximal valtage.
    uint32 absMaxVoltageTimeStamp;          ///< 26 5 ABSOLUTE timestamp last maximal valtage.

    sint8 absMaxChargeCurrent;              ///< 27 5 ABSOLUTE maximal charge current (Unit: A) of battery lifecycle.
    uint32 absMaxChargeCurrentTimeStamp;    ///< 31 5 ABSOLUTE timestamp last maximal charge current.

    sint8 absMaxDischargeCurrent;           ///< 32 5 ABSOLUTE maximal discharge current (Unit: A) of battery lifecycle.
    uint32 absMaxDischargeCurrentTimeStamp; ///< 36 5 ABSOLUTE timestamp last maximal discharge current.
#else   /* 0 -[GS]: TODO, Info Frame Fill Data. */
#ifdef  NVRAM_UNIT_TESTS
    InfoFrame_buffer.data.dummy[0]  = 0xA5U;
#else   /* NVRAM_UNIT_TESTS */
    InfoFrame_buffer.data.dummy     = 0xA5U;
#endif  /* NVRAM_UNIT_TESTS */
#endif  /* 0 -[GS]: TODO, Info Frame Fill Data. */

    InfoFrame_buffer.timestamp = GetClock10Msec();
    InfoFrame_buffer.crc = ComputeCrcCompact_Skip4( (const uint8_t *)&InfoFrame_buffer, InfoFrame_ctx.frameSize );
}/* InfoFrameSet() */


/******************************
 * Interface Module Functions
 ******************************/

/**
 * @brief Initializes 'Info frame' Logging System.
 */
void InfoFrameInit(void)
{
/*
 *  If DEVELOPMENT is defined (i.e. during system development),
 * then every function provides stronger checks (see 'Extended error detection')
 */
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */

    (void)NvRamFrameInitIndex(&InfoFrame_ctx, &InfoFrame_index);

#ifdef	DEVELOPMENT
    initializationState = COMPONENT_STATE_INIZIALIZED;
#endif	/* DEVELOPMENT */
}/* InfoFrameInit() */


/**
 * @brief Tests if 'Info Frame' Logging System is Empty.
 * @return TRUE
 *         FALSE
 */
bool InfoFramesAreEmpty(void)
{
/*
 *  If DEVELOPMENT is defined (i.e. during system development),
 * then every function provides stronger checks (see 'Extended error detection')
 */
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */

    return NvRamFramesAreEmpty(&InfoFrame_ctx, &InfoFrame_index);
}


/**
 * @brief Tests if 'Info Frame' Logging System is Full.
 * @return
 */
bool InfoFramesAreFull(void)
{
/*
 *  If DEVELOPMENT is defined (i.e. during system development),
 * then every function provides stronger checks (see 'Extended error detection')
 */
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */

    return NvRamFramesAreFull(&InfoFrame_ctx, &InfoFrame_index);
}/* InfoFramesAreFull() */


/**
 * @brief Switches All Frames in 'Info Frame' Logging System to a clean EEPROM Sector.
 */
void SwitchAllInfoFrames(void)
{
/*
 *  If DEVELOPMENT is defined (i.e. during system development),
 * then every function provides stronger checks (see 'Extended error detection')
 */
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */

    NvRamSwitchAllFrames(&InfoFrame_ctx, &InfoFrame_index);
}/* SwitchAllInfoFrames() */


/**
 * @brief Switches All Frames from 'Info Frame' Logging System to a clean EEPROM
 *  Sector and finally Set-up a new 'Info frame' and Store it into switched
 *  Logging System.
 */
void SwitchesInfoFrameSetAndStore(void)
{
/*
 *  If DEVELOPMENT is defined (i.e. during system development),
 * then every function provides stronger checks (see 'Extended error detection')
 */
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */

    (void)InfoFrameSet();

    (void)NvRamSwitchFramesAndStore(&InfoFrame_ctx, &InfoFrame_index, (const uint8_t *)&InfoFrame_buffer);
}/* SwitchesInfoFrameSetAndStore() */


/**
 * @brief Set-up a new 'Info frame' and Store it into Logging System.
 */
void InfoFrameSetAndStore( void )
{
/*
 *  If DEVELOPMENT is defined (i.e. during system development),
 * then every function provides stronger checks (see 'Extended error detection')
 */
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */

    (void)InfoFrameSet();

    (void)NvRamFrameStore(	&InfoFrame_ctx,	&InfoFrame_index, (const uint8_t *)&InfoFrame_buffer );
}/* InfoFrameSetAndStore() */


/**
 * @brief Clear 'Info Frame' Logging System and Erase ALL stored Frames.
 */
void InfoFrameClear( void )
{
/*
 *  If DEVELOPMENT is defined (i.e. during system development),
 * then every function provides stronger checks (see 'Extended error detection')
 */
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */

    (void)NvRamFrameClear(&InfoFrame_ctx, &InfoFrame_index);
}/* InfoFrameClear() */


/**
 * @brief Retrieves the Number of Frames stored into 'Info Frames' Logging System.
 * @return Number of elements into the frame.
 */
size_t InfoFrameGetNumber(void)
{
    size_t ret;
    
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );
#endif	/* DEVELOPMENT */
    
    (void)NvRamFrameGetNumber(&InfoFrame_ctx, &InfoFrame_index, &ret);
    
    return (ret);
}/* InfoFrameGetNumber() */


/**
 * @brief Retrieves a specific Frame, identified by Index, from 'Info Frame' Logging System.
 * @param idx
 * @param ptr
 */
void InfoFrameGet(size_t idx, InfoFrame_t * ptr)
{
#ifdef	DEVELOPMENT
    SetErrorFatal( ERR_ID_Development, (initializationState != COMPONENT_STATE_NOT_INIZIALIZED) );

    SetErrorFatal( ERR_ID_Development, (idx >= InfoFrame_ctx.frameMaxNumber) );
#endif	/* DEVELOPMENT */

    (void)NvRamFrameGet(&InfoFrame_ctx, &InfoFrame_index, idx, (const uint8_t *)ptr);
}/* InfoFrameGet() */
