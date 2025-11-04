/*
 * led_strip.c
 *
 *  Created on: 16 apr 2021
 *      Author: giulio.marescotti
 */

#include "led_strip.h"
#include "driverlib/epwm.h"
#include "pwmdrv.h"
#include "bsw/errors/interface.h"
#include "drv/candrv/cantools_c2000.h"
#include "device.h" // driverlib
#include "bsw/Configuration/configuration.h"
#include "driverlib/hrpwm.h"
//#include "DSP28x_Project.h"

static __attribute__((aligned(4))) uint16_t txMsgData[8];

#define BRIGHTNESS(percentange, factor) (PWM_1KHZ * percentange * factor)


Color_t colorLed;

void EPWM_setColor(float red, float green, float blue, float brightness) {

    colorLed.brightnessMax.B = BRIGHTNESS(blue, brightness);
    colorLed.brightnessNow.B = 0.0;//colorLed.brightnessMax.B;
    colorLed.step_on.B = colorLed.brightnessMax.B * colorLed.one_div_period_on;
    colorLed.step_off.B = colorLed.brightnessMax.B * colorLed.one_div_period_off;
    EPWM_setCounterCompareValue(
            EPWM4_BASE,
            EPWM_COUNTER_COMPARE_A,
            colorLed.brightnessMax.B);

    colorLed.brightnessMax.R = BRIGHTNESS(red, brightness);
    colorLed.brightnessNow.R = 0.0;//colorLed.brightnessMax.R;
    colorLed.step_on.R = colorLed.brightnessMax.R * colorLed.one_div_period_on;
    colorLed.step_off.R = colorLed.brightnessMax.R * colorLed.one_div_period_off;
    EPWM_setCounterCompareValue(
            EPWM3_BASE,
            EPWM_COUNTER_COMPARE_B,
            colorLed.brightnessMax.R);

    colorLed.brightnessMax.G = BRIGHTNESS(green, brightness);
    colorLed.brightnessNow.G = 0.0;//colorLed.brightnessMax.G;
    colorLed.step_on.G = colorLed.brightnessMax.G * colorLed.one_div_period_on;
    colorLed.step_off.G = colorLed.brightnessMax.G * colorLed.one_div_period_off;
    EPWM_setCounterCompareValue(
            EPWM3_BASE,
            EPWM_COUNTER_COMPARE_A,
            colorLed.brightnessMax.G);
/*RV
    EPWM_setCounterCompareValue(
            EPWM4_BASE,
            EPWM_COUNTER_COMPARE_A,
            BRIGHTNESS(blue, brightness));
    EPWM_setCounterCompareValue(
            EPWM3_BASE,
            EPWM_COUNTER_COMPARE_B,
            BRIGHTNESS(red, brightness));
    EPWM_setCounterCompareValue(
            EPWM3_BASE,
            EPWM_COUNTER_COMPARE_A,
            BRIGHTNESS(green, brightness));
*/
}

led_blink_t can_led_blinking=NO_BLINK;

bool led_is_blinking(void) {
    return can_led_blinking != 0;
}

led_color_t can_led_color=QT_LED_OFF;
led_intensity_t can_led_intensity=INTENSITY_LOW;
float can_led_brightness = 0;

// variables used for set led for specific duration
static led_color_t static_color;
static led_intensity_t static_intensity=INTENSITY_INVALID;
static led_blink_t static_blinking_type=BLINK;
static int static_duration=-1;

/**
 * make the led blinking, eventually
 * called every 1 msec
 * blinking every 2/3 sec
 */
void task_led_blinking() {

    static uint32_t counter_ms = 0;

    // call with INVALID params to manage the set_color_for transition/restored colors
    led_set_color_for(QT_LED_OFF, INTENSITY_INVALID, BLINK, -1);

    if (can_led_blinking == 0)
    {
        if(colorLed.step_on.R > 0.0f)
        {
            colorLed.brightnessNow.R += colorLed.step_on.R;
            if(colorLed.brightnessNow.R > colorLed.brightnessMax.R)
            {
                colorLed.brightnessNow.R = colorLed.brightnessMax.R;
            }
            EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_B, __f32toui16r(colorLed.brightnessNow.R));
        }

        if(colorLed.step_on.G > 0.0f)
        {
            colorLed.brightnessNow.G += colorLed.step_on.G;
            if(colorLed.brightnessNow.G > colorLed.brightnessMax.G)
            {
                colorLed.brightnessNow.G = colorLed.brightnessMax.G;
            }
            EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_A, __f32toui16r(colorLed.brightnessNow.G));
        }

        if(colorLed.step_on.B > 0.0f)
        {
            colorLed.brightnessNow.B += colorLed.step_on.B;
            if(colorLed.brightnessNow.B > colorLed.brightnessMax.B)
            {
                colorLed.brightnessNow.B = colorLed.brightnessMax.B;
            }
            EPWM_setCounterCompareValue(EPWM4_BASE, EPWM_COUNTER_COMPARE_A, __f32toui16r(colorLed.brightnessNow.B));
        }

        return;
    }

    if (counter_ms++ < (can_led_blinking == FAST_BLINK ? conf.led_light_on_time_fast : conf.led_light_on_time)) {
        if(colorLed.step_on.R > 0.0f)
        {
            colorLed.brightnessNow.R += colorLed.step_on.R;
            if(colorLed.brightnessNow.R > colorLed.brightnessMax.R)
            {
                colorLed.brightnessNow.R = colorLed.brightnessMax.R;
            }
            EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_B, __f32toui16r(colorLed.brightnessNow.R));
        }

        if(colorLed.step_on.G > 0.0f)
        {
            colorLed.brightnessNow.G += colorLed.step_on.G;
            if(colorLed.brightnessNow.G > colorLed.brightnessMax.G)
            {
                colorLed.brightnessNow.G = colorLed.brightnessMax.G;
            }
            EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_A, __f32toui16r(colorLed.brightnessNow.G));
        }

        if(colorLed.step_on.B > 0.0f)
        {
            colorLed.brightnessNow.B += colorLed.step_on.B;
            if(colorLed.brightnessNow.B > colorLed.brightnessMax.B)
            {
                colorLed.brightnessNow.B = colorLed.brightnessMax.B;
            }
            EPWM_setCounterCompareValue(EPWM4_BASE, EPWM_COUNTER_COMPARE_A, __f32toui16r(colorLed.brightnessNow.B));
        }

    }
    else if (counter_ms < (can_led_blinking == FAST_BLINK ? (conf.led_light_on_time_fast + conf.led_light_off_time_fast) : (conf.led_light_on_time + conf.led_light_off_time))) {

        if(colorLed.step_off.R > 0.0f)
        {
            colorLed.brightnessNow.R -= colorLed.step_off.R;
            if(colorLed.brightnessNow.R < 0.0f)
            {
                colorLed.brightnessNow.R = 0.0f;
            }
            EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_B, __f32toui16r(colorLed.brightnessNow.R));
        }

        if(colorLed.step_off.G > 0.0f)
        {
            colorLed.brightnessNow.G -= colorLed.step_off.G;
            if(colorLed.brightnessNow.G < 0.0f)
            {
                colorLed.brightnessNow.G = 0.0f;
            }
            EPWM_setCounterCompareValue(EPWM3_BASE, EPWM_COUNTER_COMPARE_A, __f32toui16r(colorLed.brightnessNow.G));
        }

        if(colorLed.step_off.B > 0.0f)
        {
            colorLed.brightnessNow.B -= colorLed.step_off.B;
            if(colorLed.brightnessNow.B < 0.0f)
            {
                colorLed.brightnessNow.B = 0.0f;
            }
            EPWM_setCounterCompareValue(EPWM4_BASE, EPWM_COUNTER_COMPARE_A, __f32toui16r(colorLed.brightnessNow.B));
        }

//RV        switch_led_onoff(false);
    }
    else {
        colorLed.brightnessNow.R = 0.0f;
        colorLed.brightnessNow.G = 0.0f;
        colorLed.brightnessNow.B = 0.0f;
        counter_ms = 0;
    }
}

void switch_led_onoff(bool onoff) {

    if (onoff) {
        EPWM_clearTripZoneFlag(EPWM4_BASE, EPWM_TZ_FLAG_OST);
        EPWM_clearTripZoneFlag(EPWM3_BASE, EPWM_TZ_FLAG_OST);
    } else {
        EPWM_forceTripZoneEvent(EPWM4_BASE, EPWM_TZ_FORCE_EVENT_OST);
        EPWM_forceTripZoneEvent(EPWM3_BASE, EPWM_TZ_FORCE_EVENT_OST);
    }
}

/**
 * apply saved color when brightness factor changes
 */
void led_reset_color(void) {
    led_set_color(QT_LED_OFF, INTENSITY_INVALID, NO_BLINK); // apply saved color when brightness factor changes
}

/**
 * switch led on with specific color, brightness and blinking duration.
 *
 * blinking_type can be:
 *   -1: blink indefinitely
 *   -2: blink indefinitely faster
 *    0: no blinking, persistently on
 *
 *   if @color is -1 means re-set same color with new brightness factor
 */
void led_set_color(led_color_t color, led_intensity_t intensity, led_blink_t blinking_type)
{
    float brightness;

    // if a led_for is running delay this led set to the end of duration (see led_set_color_for)
    if (static_duration > 0) {
        if (intensity != INTENSITY_INVALID) {
            static_color=color;
            static_intensity=intensity;
            static_blinking_type=blinking_type;
        }
        return;
    }

    /**
     * apply saved color when brightness factor changes
     */
    if (intensity == INTENSITY_INVALID) {
        color = can_led_color;
        intensity = can_led_intensity;
        blinking_type = can_led_blinking;
    } else {
        // avoid replicated same info
        if ((can_led_color == color) && (can_led_intensity == intensity) && (can_led_blinking == blinking_type))
            return;
    }

    can_led_color = color;
    can_led_intensity = intensity;

    // when blinking goes off => switch led on
    // (otherwise led would stay off)
    if ((can_led_blinking!=0) && (blinking_type==0)) {
        can_led_blinking = blinking_type; // here cause of switch_led_on ...
        switch_led_onoff(true);
    } else {
        can_led_blinking = blinking_type;
    }

    switch (intensity) {
    case INTENSITY_HIGH:
        brightness = 1.5 * (4.0 * conf.led_intensity_factor / 150.0);
        break;
    case INTENSITY_MEDIUM:
        brightness = 1.0 * (4.0 * conf.led_intensity_factor / 150.0);
        break;
    case INTENSITY_LOW:
        brightness = 0.5 * (4.0 * conf.led_intensity_factor / 150.0);
        break;
    }

    can_led_brightness = brightness;

    cantools_other_states_pack(txMsgData, &can_datastore.other_states);
    CAN_sendMessage(CANA_BASE, CANTOOLS_OTHER_STATES_TX_MAILBOX,
                    CANTOOLS_OTHER_STATES_LENGTH, txMsgData);

    colorLed.one_div_period_on = __einvf32(blinking_type == FAST_BLINK ? conf.led_light_on_time_fast : conf.led_light_on_time);
    colorLed.one_div_period_off = __einvf32(blinking_type == FAST_BLINK ? conf.led_light_off_time_fast : conf.led_light_off_time);

    // emit event of led change
    switch (color)
    {
        case QT_LED_BLUE:
            EPWM_setColor(
                    0,          // RED
                    0.0625,     // GREEN
                    0.25,//036, // BLUE
                    brightness);
            break;
        case QT_LED_GREEN:
            EPWM_setColor(
                    0,          // RED
                    0.25,       // GREEN
                    0,          // BLUE
                    brightness);
            break;
        case QT_LED_YELLOW:
            EPWM_setColor(
                    0.38,       // RED
                    0.25,       // GREEN
                    0.015,      // BLUE
                    brightness);
            break;
        case QT_LED_RED:
            EPWM_setColor(
                    0.25,       // RED
                    0,          // GREEN
                    0,          // BLUE
                    brightness);
            break;
        case QT_LED_WHITE:
            EPWM_setColor(
                    0.25,       // RED
                    0.25,       // GREEN
                    0.1,        // BLUE
                    brightness);
            break;
        case QT_LED_ORANGE:
            EPWM_setColor(
                    0.25,       // RED
                    0.05,       // GREEN
                    0,          // BLUE
                    brightness);
            break;
        case QT_LED_PINK:
            EPWM_setColor(
                    0.25,       // RED
                    0.10,       // GREEN
                    0.036,      // BLUE
                    brightness);
            break;
        case QT_LED_CYAN:
            EPWM_setColor(
                    0.0,        // RED
                    0.25,       // GREEN
                    0.036,      // BLUE
                    brightness);
            break;
        case QT_LED_PURPLE:
            EPWM_setColor(
                    0.25,       // RED
                    0,          // GREEN
                    0.045,      // BLUE
                    brightness);
            break;
        case QT_LED_MAGENTA:
            EPWM_setColor(
                    0.25,       // RED
                    0,          // GREEN
                    0.25,       // BLUE
                    brightness);
            break;
        case QT_LED_LIGHTBLUE:
            EPWM_setColor(
                    0,          // RED
                    0.060,      // GREEN
                    0.060,      // BLUE
                    brightness);
            break;
        case QT_LED_OFF:
            EPWM_setColor(
                    0,          // RED
                    0,          // GREEN
                    0,          // BLUE
                    0);
            break;
        default:
            EPWM_setColor(
                    0,          // RED
                    0,          // GREEN
                    0,          // BLUE
                    0);
            break;
    }
}

/**
 * switch led to specific color for a specific <duration>,
 * after that return to previous color.
 *
 * called by pwm FSM and as task (every 1ms) with -1 parameters
 */
void led_set_color_for(led_color_t color, led_intensity_t intensity, led_blink_t blinking_type, int duration)
{
    if (intensity == INTENSITY_INVALID) { // called by task 1ms
        if (static_duration == 0) {
            led_set_color(static_color, static_intensity, static_blinking_type); // restore previous color
            static_duration = -1; // stop restoring previous color
        } else if (static_duration > 0){
            static_duration--;
        }
    } else { // called by PWM FSM to apply color for a specific duration
        // save previous color
        static_color=can_led_color;
        static_intensity=can_led_intensity;
        static_blinking_type=can_led_blinking;

        led_set_color(color, intensity, blinking_type);
        static_duration=duration;
    }
}

void can_test_set_led_color(void) {
    EPWM_setColor(
            can_datastore.test_led_colors.test_color_red,          // RED
            can_datastore.test_led_colors.test_color_green,          // GREEN
            can_datastore.test_led_colors.test_color_blue, //036,      // BLUE
            can_datastore.test_led_colors.test_color_brightness);
}
