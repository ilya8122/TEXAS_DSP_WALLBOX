/*
 * led_strip.h
 *
 *  Created on: 16 apr 2021
 *      Author: giulio.marescotti
 */

#ifndef SOURCES_DRV_LEDS_LED_STRIP_H_
#define SOURCES_DRV_LEDS_LED_STRIP_H_

#include <stdbool.h>
#include "drv/candrv/cantools.h"

/**
* can_led_blinking can be:
*   -1: blink indefinitely
*   -2: blink indefinitely faster
*    0: no blinking, persistently on
*   >0: blink for specific time [ms]
*/
typedef enum { NO_BLINK=0, BLINK=-1, FAST_BLINK=-2 } led_blink_t;

typedef enum { INTENSITY_INVALID, INTENSITY_HIGH, INTENSITY_MEDIUM, INTENSITY_LOW } led_intensity_t;

typedef enum enum_led_color_t led_color_t;

typedef struct {
    float    R;      //!< brightness Red led: pwm cmp register value
    float    G;      //!< brightness Green led: pwm cmp register value
    float    B;      //!< brightness Blue led: pwm cmp register value
} Brightness_t;

typedef struct {
    Brightness_t    brightnessMax;      //!< brightness Red led: pwm cmp register value
    Brightness_t    brightnessNow;      //!< brightness Red led: pwm cmp register value
    Brightness_t    step_on;            //!< step to add to pwm cmp
    Brightness_t    step_off;           //!< step to sub to pwm cmp
    float           one_div_period_on;
    float           one_div_period_off;
} Color_t;

void led_set_color(led_color_t color, led_intensity_t intensity, led_blink_t blinking_duration);
void led_reset_color(void);
void led_set_color_for(led_color_t color, led_intensity_t intensity, led_blink_t blinking_type, int duration);
void task_led_blinking();
void switch_led_onoff(bool onoff);
bool led_is_blinking(void);

#endif /* SOURCES_DRV_LEDS_LED_STRIP_H_ */
