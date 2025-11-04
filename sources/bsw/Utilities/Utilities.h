/**
  ******************************************************************************
  * @file    Utilities.h
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    05-Jun-2017
  * @brief   Header file for Utilities Component.
  ******************************************************************************
  */

#ifndef UTILITIES_H
#define UTILITIES_H

#include <stdint.h>
#include <stdbool.h>

#pragma diag_suppress 303 // avoid typedef redefined warning
typedef uint16_t uint8_t;
#pragma diag_default 303

//#include "BswCommon.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/

#ifdef ENABLE_PRINT
extern void Print(void * str);
extern void PrintHeader(void);
extern void PrintDec(uint32_t n);
extern void PrintHex8(uint8_t n);
extern void PrintHex8_(uint8_t n);
extern void PrintHex16(uint16_t n);
extern void PrintHex32(uint32_t n);
extern void PrintLogTask();
extern void PrintInit(void);
extern void SetPrintChannel(int channel);
#else
#define Print(a)
#define PrintHeader()
#define PrintDec(a)
#define PrintHex8(a)
#define PrintHex8_(a)
#define PrintHex16(a)
#define PrintHex32(a)
#define PrintLogTask()
#define PrintInit()
#define SetPrintChannel(s)
#endif

typedef uint16_t   StdReturnType;          // Generic return type - Autosar reference: Std_ReturnType

// Values for StdReturnType
#define STD_OK                      ((StdReturnType) 0x00)      ///< The routine terminates without errors.
#define STD_NO_DATA                 ((StdReturnType) 0x01)      ///< The requested data are not present.
#define STD_BUSY                    ((StdReturnType) 0x02)      ///< The routine cannot do the job because some resource is occupied.
#define STD_ILLEGAL                 ((StdReturnType) 0x03)      ///< The request contains not valid data,
#define STD_NOT_COMPLETE            ((StdReturnType) 0x04)      ///< The routine worked fine, but the job is not completed. This is not an error, this is a status.
#define STD_NOT_INITIALIZED         ((StdReturnType) 0x05)      ///< The routine cannot do the job because the resource is not initialized.
#define STD_WRONG_SEQUENCE          ((StdReturnType) 0x06)      ///< The routine has been called with a wrong sequence.
#define STD_NOTHING_TO_DO           ((StdReturnType) 0x07)      ///< The requested service is not necessary. This is not an error, it's just an information for the caller.
#define STD_ABORT_PREVIUOS          ((StdReturnType) 0x08)      ///< The routine worked fine, but, in order to complete the current job, the previous job has been aborted.
#define STD_ERR_PERIPHERAL          ((StdReturnType) 0x09)      ///< The routine cannot do the job because the peripheral has hardware errors.
#define STD_ERR_OVERFLOW            ((StdReturnType) 0x0A)      ///< There is a data overflow in the called component.
#define STD_NOT_OK                  ((StdReturnType) 0x99)      ///< Generic error. The called component is in error state.

/********************************
 * Global Functions Declaration
 ********************************/
extern bool BufferOverlap(uint32_t aLow, uint32_t aHigh, uint32_t bLow, uint32_t bHigh);
extern uint16_t FilterIIR_uint16_64(uint16_t filtered, uint16_t curr);
extern StdReturnType CompactBuffer_8_to_16(uint16_t * dest, uint32_t * ptrDestLength_b, uint8_t * source, uint32_t sourceLength_w);
extern StdReturnType ExpandBuffer_16_to_8(uint8_t * dest, uint32_t maxDestLength_w, uint16_t * source, uint32_t sourceLength_b);
extern uint32_t Swap32_word(uint32_t value);
extern void MemCopy(uint16_t *SourceAddr, uint16_t* SourceEndAddr, uint16_t* DestAddr);

#ifdef DEBUG
#define DEVELOPMENT
#endif

#define InitializationStateType InitState_t

#ifdef  DEVELOPMENT
#ifndef DEBUG_SoftwareBreakpoint
#define DEBUG_SoftwareBreakpoint    \
    asm("    ESTOP0");      \
    asm("    SB 0, UNC");       ///< Implement a software breakpoint.
#endif
#else
#define DEBUG_SoftwareBreakpoint
#endif  /* DEVELOPMENT */

/**
 * Type for the initialization state of the component
 */
typedef enum
{
    COMPONENT_STATE_NOT_INIZIALIZED,    ///< The component is not initialized.
    COMPONENT_STATE_INIZIALIZED,        ///< The component is initialized.
    COMPONENT_STATE_DATA_LOADED,        ///< The component has loaded all necessary data.
    COMPONENT_STATE_SHUTDOWN,           ///< The component is shutting down.
    COMPONENT_BUS_OFF                   ///< (if applicable) The bus is in BUS OFF state.
} InitState_t;

#endif// _UTILITIES_H_
