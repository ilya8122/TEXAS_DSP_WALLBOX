/**
  ******************************************************************************
  * @file    Utilities.c
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    05-Jun-2017
  * @brief   Implementation file of the Utilities Component.
  ******************************************************************************
  */

#include <file.h>
#include <stdio.h>
#include "DSP28x_Project.h"
//#include "BswCommon.h"
//#include "CanCfg.h"
//#include "CanDrv.h"
#include "Utilities.h"

#include <stdbool.h>

/***************************************
 * Defines and Typedefs section
 ***************************************/

#define MODULE_ID   (13)

#ifdef ENABLE_PRINT
// Buffer for 'Print Log' function
#define PRINT_BUFFER_MAX_SIZE       (256)

typedef struct
{
    uint8_t buffer[PRINT_BUFFER_MAX_SIZE];
    sint16 size;
    sint16 head;                ///< First free location
    sint16 tail;                ///< Last used location
    bool waitForFlushed;     ///< If true, the buffer doesn't accept any string until it's empty. Used to get a better print quality when the buffer is full.
} PrintBufferType;
static PrintBufferType printBuffer;

#define TMPSTR_SIZE     (11)

static uint8_t tmpStr[TMPSTR_SIZE];	///< Temporary buffer used by the 'Print Log' function
static const uint8_t dec2hex[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
#endif/* ENABLE_PRINT */

/************************
 * Interface Functions
 ************************/

/// Detect buffers overlap.
/// \param uint32_t aLow : Low limit of area 'a'.
/// \param uint32_t aHigh : High limit of area 'a'. Must be aHigh >= aLow.
/// \param uint32_t bLow : Low limit of area 'b'.
/// \param uint32_t bHigh : High limit of area 'b'. Must be bHigh >= bLow.
/// \return true if there's a buffer overlap, or if parameters are illegal.
bool BufferOverlap(uint32_t aLow, uint32_t aHigh, uint32_t bLow, uint32_t bHigh)
{
    if ( (aLow > aHigh) || (bLow > bHigh) )
    {
		return(true);                // Error: illegal parameters
    }

    return(!( (aHigh < bLow) || (aLow > bHigh) ) );
}

/// IIR filter with decay time = 64 ticks.
/// Working variables are 16 bits unsigned.
/// \param uint16_t filtered : old filtered value.
/// \param uint16_t curr : variable to filtered.
/// \return uint16_t : new filtered value.
uint16_t FilterIIR_uint16_64(uint16_t filtered, uint16_t curr)
{
    uint16_t filtered_old = filtered;
    
    filtered = (((uint32_t)filtered << 6) - filtered + 32 + curr) >> 6;
    
    // Avoid stuck due to rounded values (down direction)
    if ( (filtered==filtered_old) && (curr<filtered) && (filtered>0) )
    {
        filtered--;
    }
    
    // Avoid stuck due to rounded values (up direction)
    if ( (filtered==filtered_old) && (curr>filtered) && (filtered<0xFFFFU) )
    {
        filtered++;
    }
    
    return(filtered);
}

/// Copy an 8 bits array (expanded array) to a 16 bits array (compact array).
/// In the source array only the lower 8 bits are used (higher 8 bits should be zero).
/// In the target array the whole word (16 bits) is used.
/// \param uint16_t * dest : destination buffer. The whole word (16 bits) is used.
/// \param uint32_t * ptrDestLength_w : (input/output) As input it's the max allowed size of the destination buffer (unit:words - 16 bits). As output it's the actual size of the destination buffer.
/// \param uint8_t * source : source buffer. Only the lower 8 bits are used.
/// \param uint32_t sourceLength_w : size of the source buffer (unit:words - 16 bits). If 'sourceLength_w' is an odd number, then the lower part of the last destination word is not overwritten.
/// \return StdReturnType : see BswCommon.h. Possible values STD_OK or STD_ILLEGAL (illegal parameters).
///
/// On a TMS320 uint8_t is mapped to a 16 bit type, where only the lower 8 bits are used.
///
/// Example: source='00AA 00BB 00CC 00DD 00EE' and sourceLength_w=5, then dest='AABB CCDD EExx' and *ptrDestLength_w=3.
/// 
/// Source and destination buffer either must not overlap or they can have the same start adress (source==dest).
/// The case source==dest is not an error: this feature can be used to save memory.
StdReturnType CompactBuffer_8_to_16(uint16_t * dest, uint32_t * ptrDestLength_w, uint8_t * source, uint32_t sourceLength_w)
{
	uint32_t i;
	uint32_t aLow;    // Low limit of area 'a' - used to detect buffer overlap.
	uint32_t aHigh;   // High limit of area 'a' - used to detect buffer overlap.
	uint32_t bLow;    // Low limit of area 'b' - used to detect buffer overlap.
	uint32_t bHigh;   // High limit of area 'b' - used to detect buffer overlap.
	uint32_t destLength_w;   // Necessary size of the destination buffer
    bool overlap = true;
    
    if (sourceLength_w == 0)
    {
        return(STD_OK);                     // Nothing to do
    }

	destLength_w = (sourceLength_w >> 1) + (sourceLength_w & 1);   // Necessary size of the destination buffer

	if (destLength_w > *ptrDestLength_w)
	{
		return(STD_ILLEGAL);            // Error: destination buffer overflow
	}

	*ptrDestLength_w = destLength_w;        // Actual size of the destination buffer
    
    aLow = (uint32_t)dest;
    aHigh = (uint32_t)(dest+destLength_w-1);
    bLow = (uint32_t)source;
    bHigh = (uint32_t)(source+sourceLength_w-1);

    if ( (aLow > aHigh) || (bLow > bHigh) )
    {
		return(STD_ILLEGAL);                // Error: calculation overflow
    }

    overlap =  BufferOverlap(aLow, aHigh, bLow, bHigh);
    
    if ( (overlap)                              // If overlap ...
        && ((void *)dest != (void *)source) )   // ... and destination and source address differs ...
    {
		return(STD_ILLEGAL);                // Error: buffer overlap
    }
    
    // Copy sourceLength_w-1 bytes
    for (i=0; i<(destLength_w-1); i++)
    {
        dest[i] = ((source[i<<1] & 0xFF) << 8) | (source[(i<<1) + 1] & 0xFF);
    }
    i = destLength_w-1;         // Not necessary
    if (sourceLength_w & 1)		// If odd number of bytes ...
    {
        // ... manage last byte
        dest[i] = ((source[i<<1] & 0xFF) << 8) | (dest[i] & 0xFF);      // Lower 8 bits of the destination are preserved
    }
    else                        // If even number of bytes ...
    {
        // ... manage last byte
        dest[i] = ((source[i<<1] & 0xFF) << 8) | (source[(i<<1) + 1] & 0xFF);
    }

	return(STD_OK);
}

/// Copy a 16 bits array (compact array) to an 8 bits array (expanded array).
/// In the source array the whole word (16 bits) is used.
/// In the target array only the lower 8 bits are used (higher 8 bits are set to zero).
/// \param uint8_t * dest : destination buffer. Only the lower 8 bits are used.
/// \param uint32_t maxDestLength_w : Max allowed size of the destination buffer (unit:words - 16 bits).
/// \param uint16_t * source : source buffer. The whole word (16 bits) is used.
/// \param uint32_t sourceLength_b : size of the source buffer (unit:bytes - 8 bits). If 'sourceLength_b' is an odd number, then the lower part of the last source word is ignored.
/// \return StdReturnType : see BswCommon.h. Possible values STD_OK or STD_ILLEGAL (illegal parameters).
///
/// On a TMS320 uint8_t is mapped to a 16 bit type, where only the lower 8 bits are used.
///
/// Example: source='AABB CCDD EExx' and sourceLength_b=5, then dest='00AA 00BB 00CC 00DD 00EE' and destLength_w=5.
/// 
/// Source and destination buffer either must not overlap or they can have the same start adress (source==dest).
/// The case source==dest is not an error: this feature can be used to save memory.
StdReturnType ExpandBuffer_16_to_8(uint8_t * dest, uint32_t maxDestLength_w, uint16_t * source, uint32_t sourceLength_b)
{
	uint32_t i;
	uint32_t aLow;    // Low limit of area 'a' - used to detect buffer overlap.
	uint32_t aHigh;   // High limit of area 'a' - used to detect buffer overlap.
	uint32_t bLow;    // Low limit of area 'b' - used to detect buffer overlap.
	uint32_t bHigh;   // High limit of area 'b' - used to detect buffer overlap.
	uint32_t sourceLength_w;      // Size of the source buffer (unit:words - 16 bits).
	uint32_t destLength_w;        // Necessary size of the destination buffer
    bool overlap = true;
    
    if (sourceLength_b == 0)
    {
        return(STD_OK);                         // Nothing to do
    }

	sourceLength_w = (sourceLength_b >> 1) + (sourceLength_b & 1);   // Size of the source buffer (unit:words - 16 bits).

	destLength_w = sourceLength_b;              // Necessary size of the destination buffer

	if (destLength_w > maxDestLength_w)        
	{
		return(STD_ILLEGAL);                    // Error: estination buffer overflow
	}
    
    aLow = (uint32_t)dest;
    aHigh = (uint32_t)(dest+destLength_w-1);
    bLow = (uint32_t)source;
    bHigh = (uint32_t)(source+sourceLength_w-1);
    
    if ( (aLow > aHigh) || (bLow > bHigh) )
    {
		return(STD_ILLEGAL);                    // Error: calculation overflow            
    }
    
    overlap =  BufferOverlap(aLow, aHigh, bLow, bHigh);
    
    if ( (overlap)                              // If overlap ...
        && ((void *)dest != (void *)source) )   // ... and destination and source address differs ...
    {
		return(STD_ILLEGAL);                    // Error: buffer overlap
    }

    if (sourceLength_b & 1)		                // If odd number of bytes ...
    {
        i = sourceLength_w - 1;                 // ... manage last byte
        dest[i<<1] = (source[i] >> 8) & 0xFF;   
    }
    else // If even number of bytes ...
    {
        i = sourceLength_w;
    }
    while (i>0)
    {
        i--;        // Loop backward to manage both cases (no overlap and same buffer)
        dest[(i<<1) + 1] = source[i] & 0xFF;
        dest[i<<1] = (source[i] >> 8) & 0xFF;
    };

	return(STD_OK);
}

/// This function will copy the specified memory contents from
/// one location to another.
///	uint16_t *SourceAddr        Pointer to the first word to be moved
///                          SourceAddr < SourceEndAddr
///	uint16_t* SourceEndAddr     Pointer to the last word to be moved
///	uint16_t* DestAddr          Pointer to the first destination word
/// No checks are made for invalid memory locations or that the
/// end address is > then the first start address.
void MemCopy(uint16_t *SourceAddr, uint16_t* SourceEndAddr, uint16_t* DestAddr)
{
    while(SourceAddr < SourceEndAddr)
    {
        *DestAddr++ = *SourceAddr++;
    }
    return;
}

#ifdef ENABLE_PRINT

/// Print a generic string.
/// Send the string on the 'log' channel.
/// Enqueue the string in the log buffer (the string will be sent asynchronously).
/// \param void * str : null-terminted string.
/// Multithread: non thread-safe.
void Print(void * str)
{
    sint16 len;
    sint16 oldHead;
    sint16 rollingSize;
    sint16 nonRollingSize;
    
    // If must wait until the buffer is empty ...
    if (printBuffer.waitForFlushed)
    {
        if (printBuffer.size == 0)
        {
            printBuffer.waitForFlushed = FALSE;
        }
        else
        {
            return;     // ... discard the new string
        }
    }
    
    // Calculate string length
    len = 0;
    while ( (((uint8_t*)str)[len] != 0 )
        && (len < PRINT_BUFFER_MAX_SIZE))
    {
        len++;
    }
    
    // Check buffer overflow
    if ( (printBuffer.size + len) > PRINT_BUFFER_MAX_SIZE )         // If 'str' is too big ...
    {   
        if (printBuffer.head>0)
        {
            printBuffer.buffer[printBuffer.head - 1] = 'Q';         // Uses 'Q' character to signal a buffer overflow.
        }
        else
        {
            printBuffer.buffer[printBuffer.head + PRINT_BUFFER_MAX_SIZE - 1] = 'Q';
        }
        printBuffer.waitForFlushed = true;                          // Don't accept any string until the buffer is empty. Used to get a better print quality when the buffer is full.
        return;
    }
    
    // Copy data into the buffer
    printBuffer.size += len;
    oldHead = printBuffer.head;
    printBuffer.head += len;
    if (printBuffer.head < PRINT_BUFFER_MAX_SIZE)                   // If no rolling ...
    {
        memcpy( &(printBuffer.buffer[oldHead]), str, len );
    }
    else
    {
        rollingSize = printBuffer.head - PRINT_BUFFER_MAX_SIZE;     // Number of bytes that rolls at the start of the buffer
        nonRollingSize = len-rollingSize;                           // Number of bytes that doesn't roll
        memcpy( &(printBuffer.buffer[oldHead]), str, nonRollingSize );          // Copy part1
        printBuffer.head -= PRINT_BUFFER_MAX_SIZE;
        memcpy( &(printBuffer.buffer[0]), &(((uint8_t*)str)[nonRollingSize]), rollingSize );   // Copy part2
    }
}

void PrintHeader(void)
{
    Print("\n\nProject: " PROJECT_NAME);
    Print("\nSw Identifier:    ");   PrintHex8_(myDescriptor.swId >> 8);   Print(".");   PrintHex8_(myDescriptor.swId);
    Print("\nSw Version:       ");   PrintHex8_(myDescriptor.swVersion >> 8);   Print(".");   PrintHex8_(myDescriptor.swVersion);
    Print("\nBuild date time:  " BUILD_TIME_DATE);
    Print("\nOther Variants:");
#ifdef DEVELOPMENT
    Print(" DEVELOPMENT");
#endif
    Print("\n");
}

/// Print using a decimal representation (ASCII format).
void PrintDec(uint32_t n)
{
    int i;
    uint32_t p = 0;       // Previous value
    uint32_t r = 0;       // Remainder

    p = n;
    for (i=0; i<TMPSTR_SIZE; i++)    // 0xFFFFFFFF = 4294967295 = 10 characters = TMPSTR_SIZE-1 (for the zero-termination)
    {
        n = n/10;
        r = p - (n*10);
        tmpStr[TMPSTR_SIZE-1-i] = '0' + r;
        p = n;
        if (n==0)
        {
            break;
        }
    }
    n = i+1;                // Now 'n' is the number of digits
    if (n>=TMPSTR_SIZE)     // Must be n = 0..TMPSTR_SIZE-1
    {
        return;             // Only for robustness: this should never happen
    }
    // Ex. Print(378)
    // i=0 => n=37, r=8
    // i=1 => n=3, r=7
    // i=2 => n=0, r=3 => tmpStr[] = [0, 0, 0, 0, 0, 0, 0, 0, 3, 7, 8] and i=2 and n=3
    for (i=0; i<n; i++)
    {
        tmpStr[i] = tmpStr[i+TMPSTR_SIZE-n];
    }
    tmpStr[n] = '\0';  // Null-termination of the string
    
    Print(tmpStr);
}

/// Print a 8 bits number in the hex ASCII format.
/// Prepend a '0x'.
void PrintHex8(uint8_t n)
{
    n &= 0x00FFU;
    tmpStr[0] = '0';
    tmpStr[1] = 'x';
    tmpStr[2] = dec2hex[n >> 4];
    n <<= 4;
    n &= 0x00FFU;
    tmpStr[3] = dec2hex[n >> 4];
    tmpStr[4] = '\0';  // Null-termination of the string
    
    Print(tmpStr);
}

/// Print a 8 bits number in the hex ASCII format.
/// Doesn't prepend a '0x'.
void PrintHex8_(uint8_t n)
{
    n &= 0x00FFU;
    tmpStr[0] = dec2hex[n >> 4];
    n <<= 4;
    n &= 0x00FFU;
    tmpStr[1] = dec2hex[n >> 4];
    tmpStr[2] = '\0';  // Null-termination of the string
    
    Print(tmpStr);
}

/// Print a 16 bits number in the hex ASCII format.
/// Prepend a '0x'.
void PrintHex16(uint16_t n)
{
    int i;
    
    tmpStr[0] = '0';
    tmpStr[1] = 'x';
    for (i=0; i<4; i++)
    {
        tmpStr[i+2] = dec2hex[n >> 12];
        n <<= 4;
    }
    tmpStr[6] = '\0';  // Null-termination of the string
    
    Print(tmpStr);
}

/// Print a 32 bits number in the hex ASCII format.
/// Prepend a '0x'.
void PrintHex32(uint32_t n)
{
    int i;
    
    tmpStr[0] = '0';
    tmpStr[1] = 'x';
    for (i=0; i<8; i++)
    {
        tmpStr[i+2] = dec2hex[n >> 28];
        n <<= 4;
    }
    tmpStr[10] = '\0';  // Null-termination of the string
    
    Print(tmpStr);
}

#endif      // ENABLE_PRINT

#ifdef ENABLE_PRINT
/// Send the content of the 'printBuffer' on the CAN network.
/// Called by Task_20msec, ApplStateSafe.
void PrintLogTask()
{
    sint32 i;
    uint32_t len;
    uint8_t tmpBuff[CAN_DATA_SIZE_8_BYTES];
    uint8_t * canMsgPtr = (uint8_t *)CanOut_PrintLog;
    CanTxMsgIndexType canMsgIndex = PrintLog;
    
    if (printBuffer.size <= 0)          // If 'printBuffer' is empty ...
    {
        return;
    }
    
    // Copy data from 'printBuffer' to the CAN message
    for (i=0; i<CAN_DATA_SIZE_8_BYTES; i++)
    {
        if (printBuffer.size > 0) 
        {
            tmpBuff[i] = printBuffer.buffer[printBuffer.tail];
            printBuffer.tail++;
            if (printBuffer.tail >= PRINT_BUFFER_MAX_SIZE)      
            {
                printBuffer.tail = 0;                           // 'tail' rolling
            }
            printBuffer.size--;
        }
        else
        {
            tmpBuff[i] = NOT_VALID_UINT8;    // Unused bytes are set to 0xFF
        }
    }

    CompactBuffer_8_to_16(
	(uint16_t *)canMsgPtr, &len, tmpBuff, CAN_DATA_SIZE_8_BYTES
    );
    
    CanTransmit(canMsgIndex);
}
#endif      // ENABLE_PRINT

#ifdef ENABLE_PRINT
/// Send the content of the 'printBuffer' on the CAN network.
void PrintInit(void)
{
    printBuffer.size = 0;
    printBuffer.head = 0;
    printBuffer.tail = 0;
    printBuffer.waitForFlushed = FALSE;
}
#endif      // ENABLE_PRINT

/// Swap a 32 byte value using a 16 bits basis.
/// Used to translate from big-endian to little-endian and vice-versa.
uint32_t Swap32_word(uint32_t value)
{
	uint32_t swapped = 0U;

    swapped = ((value>>16)&0xffff)      /* move word high to word low */
        | ((value<<16)&0xffff0000);     /* move low to word high */

    return swapped;
}

