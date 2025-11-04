/*
 * configuration.c
 *
 *  Created on: 06 set 2021
 *      Author: giulio.marescotti
 */

#include "nvram_configuration.h"
#include <stdarg.h>
#include <string.h>
#include "NvRam.h"

nvram_conf_t nvram_conf;

/**
 * metto come default la chiave RFID piccola blu rotonda
 */
nvram_conf_t nvram_conf_default = {
        // {.uid={.uidbyte={0x9A,0xAE,0xE8,0x80}, .size=4, .sak=0x7f}, .name="default", .enabled=true},
        .dato_permanente_prova=2,
        // other non-configured RFID are automatically zero
};

#ifdef USE_NVRAM_RFID

#define max(a,b) (a>b?a:b)

/**
 * read flash and update the configuration data
 * based on the content.
 */
void read_configuration_from_flash() {

}

void write_configuration_to_flash(int id, ...) {
    __attribute__((unused)) va_list argp;
    va_start(argp, id);

    // argument = va_arg(argp, int);

    va_end(argp);
}

// *****************************************************************************************************

/**
 * // 9A:AE:E8:80
 * // if (memcmp((void*)uid.uidbyte, "\x9A\xAE\xE8\x80", 4) == 0) {
 *
 */
bool nram_conf_rfid_is_enabled(Uid *uid) {
    rfid_item_t *rfid_item;
    int i=0;
    for (i=0; i<NUMOF_RFID; i++) {
        rfid_item=&nvram_conf.rfm_items[i];

        if (
                rfid_item->enabled &&
                (rfid_item->uid.size == uid->size) &&
                (memcmp((void*)rfid_item->uid.uidbyte, (void*)uid->uidbyte, max(uid->size, sizeof(uid->uidbyte)) ) == 0)
           ) {
            return true;
        }
    }
    return false;
}

/**
 * Add a just swipen new rfid card to system flash
 * @return true when ok, false on failure
 */
bool nvram_conf_rfid_add(Uid *uid, char *name) {
    rfid_item_t *rfid_item;
    int i=0, vacant_i = -1;
    for (i=0; i<NUMOF_RFID; i++) {
        rfid_item=&nvram_conf.rfm_items[i];
        if ((vacant_i < 0) && (rfid_item->uid.size == 0)) { // unused
            vacant_i = i; // found free vacant place for the new card
        }
        if (
                rfid_item->enabled &&
                (rfid_item->uid.size == uid->size) &&
                (memcmp((void*)rfid_item->uid.uidbyte, (void*)uid->uidbyte, max(uid->size, sizeof(uid->uidbyte))) == 0) &&
                (strcmp((void*)rfid_item->name, name) == 0)
           ) {
            vacant_i = -1; // card already registered or name already used!
            break;
        }
    }

    if (vacant_i > 0) { // found place for card
        rfid_item=&nvram_conf.rfm_items[vacant_i];
        rfid_item->uid = *uid;
        rfid_item->enabled = true;
        strncpy(rfid_item->name, name, sizeof(rfid_item->name));

        NvRamSwitchAll(); // store the new card into non-volatile memory

        return true;
    }

    return false; // no more room for another RFID card or card already registered
}

bool nvram_conf_rfid_remove(char *name) {
    return true;
}
#endif
