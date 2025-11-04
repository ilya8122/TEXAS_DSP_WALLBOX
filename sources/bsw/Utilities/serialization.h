/*
 * serialization.h
 *
 *  Created on: 09 nov 2021
 *      Author: giulio.marescotti
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

void serialize(const uint16_t id, const void *data, const uint16_t size, void **bundle, uint16_t *length);

int deserialize(uint16_t chunk, uint16_t *pid, void **ppmessage, uint16_t *message_counter);
