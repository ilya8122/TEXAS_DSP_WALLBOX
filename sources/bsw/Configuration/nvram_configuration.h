/*
 * configuration.h
 *
 *  Created on: 06 set 2021
 *      Author: giulio.marescotti
 *
 *  Configuration Data means the Facility-specific data that is used in conjunction with the Software,
 *  including without limitation, tuning and set point constants, pictorial and text files, that instantiate
 *  the Software for the specific Facility environment.
 *
 */

#include <stdbool.h>
#include <stdint.h>
#include "drv/spiadrv/mifare_mfrc522.h"

#pragma once

typedef struct {
    int dato_permanente_prova;
} nvram_conf_t;

extern nvram_conf_t nvram_conf;
extern nvram_conf_t nvram_conf_default;

/**
 * area storage definition for any single RFID card
 */
typedef struct {
    Uid uid;
    char name[20];
    bool enabled;
} nvram_rfid_item_t;

