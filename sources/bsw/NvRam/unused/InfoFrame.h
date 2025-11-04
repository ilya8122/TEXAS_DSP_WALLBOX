/**
  ******************************************************************************
  * @file    InfoFrame.h
  * @author  Davide Di Baccio & Giuseppe Serano (Evidence srl)
  * @version V1.0.0
  * @date    25-Jul-2017
  * @brief   InfoFrame structure for NV-Data header file.
  ******************************************************************************
  */

#ifndef INFOFRAME_H
#define INFOFRAME_H

//#include "BswCommon.h"
//#include "NvRamCfg.h"
#include "crc.h"
#include <stdbool.h>

/***************************************
 * Defines and Typedefs section
 ***************************************/

typedef struct
{
#if	0 	/* [GS]: TO FILL... */
    /* Allocazione dinamica (Log) 24h ( 86400000 msec ) o fine trip*/
    sint8 absMinTemp;				///< ABSOLUTE minimal temperature (Unit: °C - Delta: 120, -40) of battery lifecycle.
    uint8_t absMinTempSensId;			///< Sensor Identifier number that sensed absolute minimal temperature.
    uint32_t absMinTempTimeStamp;			///< ABSOLUTE timestamp last minimal temperature.

    sint8 absMaxTemp;				///< ABSOLUTE maximal temperature (Unit: °C - Delta: 120, -40) of battery lifecycle.
    uint8_t absMaxTempSensId;			///< Sensor Identifier number that sensed absolute maximal temperature.
    uint32_t absMaxTempTimeStamp;			///< ABSOLUTE timestamp last maximal temperature.

    uint16 absMinVoltage;			///< ABSOLUTE minimal valtage (Unit: mV) of battery lifecycle.
    uint8_t absMinVoltageCellId;			///< Cell Identifier number that sensed absolute minimal valtage.
    uint32_t absMinVoltageTimeStamp;		///< ABSOLUTE timestamp last minimal valtage.

    uint16 absMaxVoltage;			///< ABSOLUTE maximal valtage (Unit: mV) of battery lifecycle.
    uint8_t absMaxVoltageCellId;			///< Cell Identifier number that sensed absolute maximal valtage.
    uint32_t absMaxVoltageTimeStamp;		///< ABSOLUTE timestamp last maximal valtage.

    sint8 absMaxChargeCurrent;			///< ABSOLUTE maximal charge current (Unit: A) of battery lifecycle.
    uint32_t absMaxChargeCurrentTimeStamp;	///< ABSOLUTE timestamp last maximal charge current.

    sint8 absMaxDischargeCurrent;		///< ABSOLUTE maximal discharge current (Unit: A) of battery lifecycle.
    uint32_t absMaxDischargeCurrentTimeStamp;	///< ABSOLUTE timestamp last maximal discharge current.
#else	/* 0 - [GS]: TO FILL... */
#ifdef	NVRAM_UNIT_TESTS
    uint8_t	dummy[32];
#else	/* NVRAM_UNIT_TESTS */
    uint8_t	dummy;
#endif	/* NVRAM_UNIT_TESTS */
#endif	/* 0 - [GS]: TO FILL... */
} InfoFrameData_t;

typedef struct {
    crc32_t		crc;		///< CRC-32.
    uint32_t		timestamp;	///< Asbolute Time (unit: 128msec).
    InfoFrameData_t	    data;		        ///< Data.
} InfoFrame_t;

#define	INFO_FRAME_SIZE		    sizeof(InfoFrame_t)
#define	INFO_FRAMES_MAX_NUMBER	( (INFO_FRAME_SECTOR_SIZE - NVVARS_SEGMENT_SIZE) / INFO_FRAME_SIZE )

/*********************************
 * Global Prototype Declarations
 *********************************/

extern void InfoFrameInit( void );
extern void SwitchAllInfoFrames( void );
extern void SwitchesInfoFrameSetAndStore( void );
extern void InfoFrameSetAndStore( void );
extern void InfoFrameClear( void );
extern void InfoFrameGet(size_t idx, InfoFrame_t * ptr);
extern bool InfoFramesAreEmpty( void );
extern bool InfoFramesAreFull( void );
extern size_t InfoFrameGetNumber( void );

#endif	/* _INFOFRAME_H_ */
