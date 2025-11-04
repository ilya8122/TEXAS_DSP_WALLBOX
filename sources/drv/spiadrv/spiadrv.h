#include <stdint.h>

#include "driverlib.h"
#include "device.h"
#include "yield/coroutine.h"

//
// Function to configure SPI A in FIFO mode.
//
void initSPI();

uint16_t spi_transmit(uint16_t chipselect, const uint16_t data);
uint16_t spi_transmit_array(uint16_t chipselect, const uint16_t *data, uint16_t count);
uint16_t yield_spi_transmit_bundle(uint16_t chipselect, const uint16_t *data, uint16_t count);

//
// Defines for Chip Select toggle.
//
#define CS_RFID 10
#define CS_FERAM 19
#define CS_EEPROM1 8
#define CS_EEPROM2 9

//
// Defines for Chip Select toggle.
//
#define CS_LOW(CS)                      GPIO_writePin(CS, 0)
#define CS_HIGH(CS)                     GPIO_writePin(CS, 1)
#define READ_CS(CS)                     GPIO_readPin(CS)

//#define SYNCH_CS_LOW(CS) \
//    while ((GPIO_readPin(CS_RFID) == 0) ||  \
//            (GPIO_readPin(CS_FERAM) == 0) || \
//            (GPIO_readPin(CS_EEPROM1) == 0) || \
//            (GPIO_readPin(CS_EEPROM2) == 0)); \
//    CS_LOW(CS)

/**
 * keep waiting (yield) until CS is free (not zero)
 */
#define YIELD_CS_LOW(CS) { \
    while ((GPIO_readPin(CS_RFID) == 0) ||  \
            (GPIO_readPin(CS_FERAM) == 0) || \
            (GPIO_readPin(CS_EEPROM1) == 0) || \
            (GPIO_readPin(CS_EEPROM2) == 0)) yield(); \
    CS_LOW(CS); \
}
