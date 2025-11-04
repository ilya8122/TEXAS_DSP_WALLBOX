/*
 * gpio_simulation.h
 *
 *  Created on: 18 ott 2021
 *      Author: giulio.marescotti
 *
 *  Simulation of GPIO works simply replacing DriverLib
 * function GPIO_readPin with the simulated function
 * returning the fake value.
 *
 *   static inline uint32_t GPIO_readPin(uint32_t pin)
 *
 *  The module should be included BEFORE the driverlib/gpio.h
 * because the original function must be "overridden"
 *
 */

#pragma once


#define GPIO_readPin orig_GPIO_readPin
#include "driverlib/gpio.h"
#undef GPIO_readPin

extern uint64_t faked_pins_mask;
extern uint64_t faked_pins_value;

static INLINE uint32_t
GPIO_readPin(uint32_t pin)
{
    // pin is simulated
    if (faked_pins_mask & (1ull<<pin)) {
        //
        return (faked_pins_value & (1ull<<pin)) ? 1 : 0;
    }
    return orig_GPIO_readPin(pin);
}
