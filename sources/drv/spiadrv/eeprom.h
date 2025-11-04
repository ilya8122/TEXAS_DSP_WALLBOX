/*
 * eprom.h
 *
 *  Created on: 29 apr 2021
 *      Author: giulio.marescotti
 */

#ifndef SOURCES_DRV_SPIADRV_EEPROM_H_
#define SOURCES_DRV_SPIADRV_EEPROM_H_

/*
 * eeprom.c
 *
 *  Created on: 28 apr 2021
 *      Author: giulio.marescotti
 */

//
// Included Files
//
#include <stdbool.h>

#include "yield/yield_spiadrv.h"

void initSPI(void);

bool task_eeprom();

#if 0
//
// Function to send RDSR opcode and return the status of the EEPROM
//
bool yield_readStatusRegister(v_uint16_t*);

//
// Function to send the WREN opcode
//
bool enableWrite(bool);

//
// Function to write data to the EEPROM
// - address is the byte address of the EEPROM
// - data is a pointer to an array of data being sent
// - length is the number of characters in the array to send
//
bool writeData(uint16_t address, uint16_t * data, uint16_t length);

//
// Function to read data from the EEPROM
// - address is the byte address of the EEPROM
// - data is a pointer to an array of data being received
// - length is the number of characters in the array to receive
//
bool readData(uint16_t address, uint16_t * data, uint16_t length);
#endif

#endif /* SOURCES_DRV_SPIADRV_EEPROM_H_ */
