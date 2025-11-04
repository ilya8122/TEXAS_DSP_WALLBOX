#pragma once

#include <stdint.h>

#include "driverlib.h"
#include "device.h"
#include "../spiadrv.h"

//
// Function to configure SPI A in FIFO mode.
//

typedef volatile uint32_t v_uint32_t;
typedef volatile uint16_t v_uint16_t;
typedef volatile int16_t v_int16_t;
typedef volatile uint16_t v_uint8_t;
typedef volatile bool v_bool;

// v_bool yield_yield_spi_transmit_array(v_uint16_t chipselect, const v_uint16_t *data, v_uint16_t count);
v_bool yield_spi_transmit(/*v_uint16_t chipselect,*/ const v_uint16_t data, v_uint16_t *ret);
v_bool yield_spi_transmit2(/*v_uint16_t chipselect,*/ const v_uint16_t data, const v_uint16_t data2, v_uint16_t *ret);
v_bool yield_spi_transmit_array(uint16_t chipselect, volatile const uint16_t *data, uint16_t count);
v_bool yield_spi_transmit_packed_array(/*uint16_t chipselect,*/ volatile const uint16_t *data, uint16_t count);
