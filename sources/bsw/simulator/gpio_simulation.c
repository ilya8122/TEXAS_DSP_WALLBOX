/*
 * gpio_simulation.c
 *
 *  Created on: 18 ott 2021
 *      Author: giulio.marescotti
 */

#include "gpio_simulation.h"
#include "drv/candrv/cantools.h"
#include "driverlib/gpio.h"

/*
 * Every bit in the mask represents whether the pin is simulated
 * or read on hardware (default)
 */
uint64_t faked_pins_mask = 0;
uint64_t faked_pins_value = 0;

/**
 *
 * HMI gpio messages commands that pin <gpio_pin> should be set to value <gpio_value>
 *
 *  If the pin is an input it is commanded in simulation mode,
 * (until the next reboot), then the value is stored in local storage
 * used to return the "fake" value.
 *
 *  If the pin is an output it is driver as specified in value.
 * the value will be overridden whenever the software will write
 * the same pin.
 *
 * gpio_pin
 * gpio_value
 *
 */
void gpio_after_unpack(const struct cantools_gpio_t *dst_p) {
    if (GPIO_getDirectionMode(dst_p->gpio_pin) == GPIO_DIR_MODE_OUT) {
        GPIO_writePin(dst_p->gpio_pin, dst_p->gpio_value);
    } else {
        // GPIO_DIR_MODE_IN
        faked_pins_mask |= 1ull<<dst_p->gpio_pin; // set as simulated pin (UNTIL NEXT REBOOT!)
        if (dst_p->gpio_value) {
            faked_pins_value |= 1ull<<dst_p->gpio_pin;
        } else {
            faked_pins_value &= ~(1ull<<dst_p->gpio_pin);
        }
    }
}

/**
 *
 * gpio_pin
 * gpio_value
 *
 */
void gpio_before_pack(struct cantools_gpio_t *src_p)
{
}
