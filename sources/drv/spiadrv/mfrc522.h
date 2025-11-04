/*
 * mfrc522.h
 * 
 * Copyright 2013 Shimon <shimon@monistit.com>
 * 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston,
 * MA 02110-1301, USA.
 * 
 * 
 */
#ifndef MFRC522_H
#define MFRC522_H

#include <stdint.h>
#include <stdbool.h>

#include "mifare_mfrc522.h"
#include "spiadrv.h"
#include "configuration.h"

typedef enum {
    SWIPE_IS_RUNNING,
    SWIPE_STOPPED_LAST_OK,
    SWIPE_STOPPED_LAST_FAIL,
    SWIPE_INVALID_CARD,
} swipe_status_t;

Uid *task_read_rfid();
void logout_and_start_scanning_new_rfid();
bool valid_rfid_read();
bool start_swipe_new_card();
//bool change_name_rfid_card(uint16_t *uidbyte, char *newname);
void stop_swipe_new_card();
swipe_status_t get_rfid_card_swipe_status();

void debug_force_rfid_authenticated(void*);

//extern volatile uint16_t timerToRfidPoll;

void enable_rfid_reader(bool enable);
bool get_enable_rfid_reader();



#ifdef UID_DATABASE_ON_MICROCHIP
void card_is_invalid();
#endif


extern volatile unsigned long rfid_lazytimer;

#pragma diag_suppress 303 // avoid typedef redefined warning
typedef uint16_t uint8_t;
#pragma diag_default 303

//#define ENABLE_CHIP() CS_LOW(CS_RFID)
//#define DISABLE_CHIP() CS_HIGH(CS_RFID)

#define GPIO_RFID_IRQ 55
#define GPIO_RFID_RESET 56

// #define HAS_PRINTF

#if defined(DEBUG) && defined (HAS_PRINTF)
#define debug_printf printf
#else
#define debug_printf(...)
#endif

#endif
