#pragma once

#include <stdio.h>
#include "yield_spiadrv.h"
#include "../mfrc522.h"
#include "coroutine.h"



//
#define RFID_ALWAYS_ON
#define READ_SAME_CARD



#define YIELD_DELAY(x) for (j=0;j<x;j++) { yield(); }

#define yield_mfrc522_write(reg, data) \
{ \
    static v_uint16_t j; \
    YIELD_CS_LOW(CS_RFID); \
    while (yield_spi_transmit2(/*CS_RFID,*/ (reg & 0x7E), data, NULL)) { yield(); } \
    CS_HIGH(CS_RFID); \
    YIELD_DELAY(1L); \
}

// Write sendData to the FIFO
#define yield_mfrc522_write_buff(reg, count, pdata) \
{ \
    static v_uint16_t j; \
    YIELD_CS_LOW(CS_RFID); \
    while (yield_spi_transmit(/*CS_RFID,*/ reg & 0x7E, NULL)) { yield(); } \
    for (j = 0; j < count; j++) \
    { \
        while (yield_spi_transmit(/*CS_RFID,*/ pdata[j], NULL)) { yield(); } \
    } \
    CS_HIGH(CS_RFID); \
    YIELD_DELAY(1L); \
}

#define yield_mfrc522_read(reg, pdata) \
{ \
    static v_uint16_t j; \
    YIELD_CS_LOW(CS_RFID); \
    while (yield_spi_transmit2(/*CS_RFID,*/ (reg & 0x7E) | 0x80, 0x00, pdata)) { yield(); } \
    CS_HIGH(CS_RFID); \
    YIELD_DELAY(1L); \
}

#define yield_mfrc522_read_buff(reg, count, data, rxAlign) \
{ \
    static v_uint16_t j; \
    static v_uint8_t index; \
    index = 0; \
    if (count>0) { \
        YIELD_CS_LOW(CS_RFID); \
        count--;  \
        while (yield_spi_transmit(/*CS_RFID,*/ reg | 0x80, NULL)) { yield(); } \
        if (rxAlign) { \
            uint8_t mask = (0xFF << rxAlign) & 0xFF; \
            static v_uint8_t value=0; \
            while (yield_spi_transmit(/*CS_RFID,*/ reg | 0x80, &value)) { yield(); } \
            data[0] = (data[0] & ~mask) | (value & mask); \
            index++; \
        } \
        while (index < count) { \
            while (yield_spi_transmit(/*CS_RFID,*/ reg | 0x80, &data[index])) { yield(); } \
            index++; \
        } \
        while (yield_spi_transmit(/*CS_RFID,*/ 0, &data[index])) { yield(); } \
        CS_HIGH(CS_RFID); \
        YIELD_DELAY(1L); \
    } \
}
