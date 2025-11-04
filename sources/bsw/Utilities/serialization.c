/*
 * serialization.c
 *
 *  Created on: 09 nov 2021
 *      Author: giulio.marescotti
 */

#include "serialization.h"
#include <stddef.h>
#include <assert.h>
#include <string.h>

static uint16_t txbuf[120];
static uint16_t rxbuf[120];

#define max(a,b) (a>b?a:b)

/**
 * @brief  serialize "packs" the buffer and
 *         returns the bundle to be transmitted
 *         on the serial line.
 * @return bundle as pointer to local buffer and length
 */
void serialize(
        const uint16_t id, const void *data, const uint16_t wsize,   // INPUT
        void **ppbundle, uint16_t *plength                         // OUTPUT
        ) {
    *ppbundle = txbuf;
    *plength = (wsize + 2) * 2;

    txbuf[0] = *plength;
    txbuf[1] = id;

    memcpy(txbuf + 2, data, wsize);
}

/**
 * @brief  deserialize serial data into message buffer.
 *         Any chunk is pushed into buffer, when finished
 *         it is "unpacked" and marked as complete.
 * @return length when buffer complete, zero otherwise
 *         as arguments: the id and buffer read
 * @params chunk the byte just read from the serial line
 */
int deserialize(
        const uint16_t chunk,               // INPUT
        uint16_t *pid, void **ppmessage,    // OUTPUT
        uint16_t *message_counter
        ) {

    static int buffer_index = 0;

    static uint16_t header[3]; // voglio vedere se quel *** del DSP mette array a caso

    #define header_message_counter  header[0]
    #define header_length           header[1]
    #define header_id               header[2]

    if (ppmessage == NULL) { // RESET
        buffer_index = 0;
        header[0] = 0;
        header[1] = 0;
        header[2] = 0;

        return 0;
    }

    if (buffer_index < 6) {        // the second chunk [2,3] contains the length of entire message
        __byte((int*)header, buffer_index) = chunk;
    } else {                        // the remaining contains the data
        __byte((int*)rxbuf, buffer_index - 6) = chunk;
    }

    *pid = 0; // zero means incomplete message
    buffer_index++;

    if ((buffer_index >= (sizeof(header) * 2)) && (buffer_index >= header_length)) { // at least header minimum msg size
        *ppmessage = rxbuf;
        *pid = header_id;
        header_id = buffer_index = 0; // reset status

        *message_counter = header_message_counter;

        assert (header_length > 0);
        assert (header_length < 300);
        assert (*pid != 0);
        return header_length;
    }

    return 0;
}
