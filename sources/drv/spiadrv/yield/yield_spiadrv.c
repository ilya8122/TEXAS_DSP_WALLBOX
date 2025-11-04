//#############################################################################
//
// FILE:   yield_spiadrvfifo.c
//
// TITLE:  SPI Digital with FIFO Interrupts
//
//! \addtogroup periphericals
//! <h1>SPI Digital with FIFO Interrupts</h1>
//!
//! This program uses the SPI module. Both
//! the SPI FIFOs and their interrupts are used.
//!
//! \b External \b Connections \n
//!  - None
//!
//! \b Watch \b Variables \n
//!  - \b sData - Data to send
//!  - \b rData - Received data
//!
//
//#############################################################################

//
// Included Files
//
#include "yield_spiadrv.h"

#include <stdbool.h>
#include "../spiadrv.h"

#include "coroutine.h"


/**
 * yield_spi_transmit
 * \brief FIFO functions push
 *
 * sData[10] - Send data buffer
 * sDataCount - Send data still to send
 *
 * @return -1 if busy, 0 otherwise
 */

v_bool yield_spi_transmit(/*v_uint16_t chipselect,*/ const v_uint16_t data, v_uint16_t *ret)
{
    yieldable;
    ASSERT((data&0xFF00) == 0);

    v_uint16_t chipselect = CS_RFID;

    while(SPI_getTxFIFOStatus(SPIA_BASE) == SPI_FIFO_TXFULL) {
        yield();
    }
    SPI_writeDataNonBlocking(SPIA_BASE, data << 8);

    while(SPI_getRxFIFOStatus(SPIA_BASE) == SPI_FIFO_RXEMPTY) {
        yield();
    }
    if (ret) {
        *ret = SPI_readDataNonBlocking(SPIA_BASE);
    } else {
        SPI_readDataNonBlocking(SPIA_BASE);
    }
    return false;
}

v_bool yield_spi_transmit2(/*v_uint16_t chipselect,*/ const v_uint16_t data, const v_uint16_t data2, v_uint16_t *ret)
{
    yieldable;
    ASSERT((data&0xFF00) == 0);
    ASSERT((data2&0xFF00) == 0);
    v_uint16_t chipselect = CS_RFID;
    while(SPI_getTxFIFOStatus(SPIA_BASE) == SPI_FIFO_TXFULL) {
        yield();
    }
    SPI_writeDataNonBlocking(SPIA_BASE, data << 8);

    while(SPI_getTxFIFOStatus(SPIA_BASE) == SPI_FIFO_TXFULL) {
        yield();
    }
    SPI_writeDataNonBlocking(SPIA_BASE, data2 << 8);

    while(SPI_getRxFIFOStatus(SPIA_BASE) == SPI_FIFO_RXEMPTY) {
        yield();
    }
    SPI_readDataNonBlocking(SPIA_BASE);

    while(SPI_getRxFIFOStatus(SPIA_BASE) == SPI_FIFO_RXEMPTY) {
        yield();
    }
    if (ret) {
        *ret = SPI_readDataNonBlocking(SPIA_BASE);
    } else {
        SPI_readDataNonBlocking(SPIA_BASE);
    }
    return false;
}

v_bool yield_spi_transmit_array(uint16_t chipselect, volatile const uint16_t *data, uint16_t count)
{
    yieldable;

    static v_int16_t i;
    for (i=0; i<count; i++) {
        while (SPI_getTxFIFOStatus(SPIA_BASE) + (SPI_getRxFIFOStatus(SPIA_BASE) >= SPI_FIFO_RXFULL)) {
            yield();
        }
        SPI_writeDataNonBlocking(SPIA_BASE, data ? data[i] << 8 : 0);
    }

    return false;
}

v_bool yield_spi_transmit_packed_array(/*uint16_t chipselect,*/ volatile const uint16_t *data, uint16_t count)
{
    yieldable;
//    uint16_t chipselect = CS_FERAM;
    uint16_t tmpdata;
    static v_int16_t i;
    for (i=0; i<count; i++) {
        while (SPI_getTxFIFOStatus(SPIA_BASE) + (SPI_getRxFIFOStatus(SPIA_BASE) >= SPI_FIFO_RXFULL)) {
            yield();
        }
        tmpdata = data ? __byte((int*)data, i) << 8 : 0;
        SPI_writeDataNonBlocking(SPIA_BASE, tmpdata);
    }

    return false;
}

#if 0
v_bool yield_yield_spi_transmit_array(v_uint16_t chipselect, const v_uint16_t *data, v_uint16_t count)
{
    yieldable;

    volatile int i;

    for (i=0; i<count; i++) {
        v_uint16_t ret=0;
        while (yield_spi_transmit(chipselect, data[i], &ret)) {
            yield();
        }
    }

    return false;
}
#endif
