/*
 * uid.h
 *
 * retrieve the Unique Device Number
 *
 * https://www.ti.com/lit/an/spracd0b/spracd0b.pdf
 *
 *  Created on: 01 dic 2021
 *      Author: giulio.marescotti
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    DEVICE_UNKNOWN=0, // default
    DEVICE_NERO_1,
    DEVICE_GIULIO,
} device_nickname_t;

typedef enum {
    HW1_ACS720_65_AMPERE=0, // default
    HW1_ACS720_35_AMPERE,
} hw_type_t;

typedef struct {
    hw_type_t hw_type;
    bool missing_lock_engine;           // consider this device without lock engine hardware
    bool without_230V_power;            // test hw without 230v, only 12v test
    uint32_t uid;
    device_nickname_t device_nickname;
} hw_map_t;

hw_map_t* get_unique_device_number(void);

