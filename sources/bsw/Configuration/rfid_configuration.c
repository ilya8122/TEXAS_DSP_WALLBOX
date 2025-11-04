// *****************************************************************************************************

#include "rfid_configuration.h"

//#include "NvRam.h"
#include "uid.h"

#include <stdarg.h>
#include <string.h>
#include <debug.h>

#define max(a,b) (a>b?a:b)

#ifndef min
#define min(a,b) (a<b?a:b)
#endif

/**
 * array di rfid abilitati, i dettagli sono memorizzato su sched microchip.
 * metto come default la chiave RFID piccola blu rotonda
 */
#define NO_PERSISTENT_RFID_CARDS

#ifndef NO_PERSISTENT_RFID_CARDS
#define PERSISTENT_RFID_CONF { \
    {.uidbyte={0x9A,0xAE,0xE8,0x80}, .size=4, .sak=0x7f}, \
    {.uidbyte={0x04, 0xa4, 0x13, 0x5a, 0x48, 0x70, 0x80}, .size=7, .sak=0x7f}, /* DEMO RUSSIA #1 */ \
    {.uidbyte={0x04, 0xd4, 0x2d, 0x5a, 0x48, 0x70, 0x80}, .size=7, .sak=0x7f}, /* DEMO RUSSIA #2 */ \
    {.uidbyte={0x04, 0xbb, 0x32, 0x5a, 0x48, 0x70, 0x80}, .size=7, .sak=0x7f}, /* DEMO RUSSIA #3 */ \
 \
    {.uidbyte={0x04, 0xC9, 0x22, 0x5A, 0x48, 0x70, 0x80}, .size=7, .sak=0x7f}, /* bianca no russia #1 */ \
    {.uidbyte={0x04, 0x52, 0x31, 0x5A, 0x48, 0x70, 0x81}, .size=7, .sak=0x7f}, /* bianca no russia #2 */ \
    {.uidbyte={0x04, 0xda, 0x2d, 0x5A, 0x48, 0x70, 0x80}, .size=7, .sak=0x7f}, /* bianca no russia #3 */ \
    /* other non-configured RFID are automatically zero */ \
}
#define NUMOF_PERSISTENT_RFID_CARDS 7
#else
#define PERSISTENT_RFID_CONF {{0}}
#define NUMOF_PERSISTENT_RFID_CARDS 0
#endif

STATIC rfid_conf_t rfid_conf = PERSISTENT_RFID_CONF;


void clear_rf_db(void){
    memset ((void*)rfid_conf,0,sizeof(rfid_conf));
}
/**
 * // 9A:AE:E8:80
 * // if (memcmp((void*)uid.uidbyte, "\x9A\xAE\xE8\x80", 4) == 0) {
 *
 */
bool conf_rfid_is_enabled(Uid *uid) {
    bool get_enable_rfid_reader(); // hack to avoid messing with includes

    Uid *rfid_item;
    int i=0;

    // skip check if RFID card reader is disabled
    if (!get_enable_rfid_reader()) {
        return true;
    }

    // HACK: device BIANCO pass all the rfid card
    if ((uid->size > 0) && get_unique_device_number()->device_nickname == DEVICE_NERO_1) {
        return true;
    }

    for (i=0; i<NUMOF_RFID; i++) {
        rfid_item=&rfid_conf[i];

        if (
                (uid->size > 0) &&
                (rfid_item->size == uid->size) &&
                (memcmp((void*)rfid_item->uidbyte, (void*)uid->uidbyte, min(uid->size, sizeof(uid->uidbyte)) ) == 0)
           ) {
            return true;
        }
    }
    return false;
}

//STATIC Uid* string_to_uuid(const char *id_str, int size) {
//    static Uid uid={0};
//    int i;
//
//    memset((void*)&uid, 0, sizeof(uid));
//
//    for (i=0; i<size ; i++) {
//        uid.uidbyte[i] = __byte((int*)id_str, i); // pack buffer
//    }
//    uid.size = size;
//    return &uid;
//}

///**
// * Add a rfid id-string to the list of enabled card
// * @return true when ok, false on failure
// */
//bool conf_rfid_add_string(const char *id_str, int size) {
//    return conf_rfid_add(string_to_uuid(id_str, size));
//}
//
///**
// * Add a rfid id-string to the list of enabled card
// * @return true when ok, false on failure
// */
//bool conf_rfid_remove_string(const char *id_str, int size) {
//    return conf_rfid_remove(string_to_uuid(id_str, size));
//}

/**
 * Add a rfid uid to the list of enabled card
 * @return true when ok, false on failure
 */
bool conf_rfid_add(const Uid *uid) {
    Uid *rfid_item;
    int i=0, vacant_i = -1;
    for (i=0; i<NUMOF_RFID; i++) {
        rfid_item=&rfid_conf[i];
        if ((vacant_i < 0) && (rfid_item->size == 0)) { // unused
            vacant_i = i; // found free vacant place for the new card
        }
        if (
                (rfid_item->size == uid->size) &&
                (memcmp((void*)rfid_item->uidbyte, (void*)uid->uidbyte, max(uid->size, sizeof(uid->uidbyte))) == 0)
           ) {
            vacant_i = -1; // card already registered or name already used!
            break;
        }
    }

    if (vacant_i >= 0) { // found place for card
        rfid_item=&rfid_conf[vacant_i];
        *rfid_item = *uid;

        return true;
    }

    return false; // no more room for another RFID card or card already registered
}

/**
 * remove card with uid
 */
bool conf_rfid_remove(Uid *uid) {
    Uid *rfid_item = rfid_conf;
    int i=0;
    for (i=0; i<NUMOF_RFID; i++, rfid_item++) {
        if (
                (rfid_item->size == uid->size) &&
                (memcmp((void*)rfid_item->uidbyte, (void*)uid->uidbyte, max(uid->size, sizeof(uid->uidbyte))) == 0)
           ) {
            // card registered found => remove!
            *rfid_item = (Uid){0};
            break;
        }
    }

    if (i == NUMOF_RFID) { // card not found!
        return false;
    }

    return true;
}

/**
 *
 * @brief:
 *      check if RFID storage is "empty" (or only persistent RFID card)
 *
 * @return:
 *      true if storage contains only persistent RFID
 *      false otherwise
 */
bool conf_rfid_is_empty() {
    Uid *rfid_item = rfid_conf;

    int counter=0;
    int i;

    for (i=0; i<NUMOF_RFID; i++, rfid_item++) {
        if (rfid_item->size!=0) counter++;
    }
    return counter == NUMOF_PERSISTENT_RFID_CARDS;
}

/**
 * remove all rfid cards from storage
 */
bool conf_rfid_remove_all() {
   // static const rfid_conf_t persistent_rfid_conf = PERSISTENT_RFID_CONF;
   // memcpy((void*)rfid_conf, (const void*)persistent_rfid_conf, sizeof(rfid_conf));

    clear_rf_db();
    return true;
}

//Uid *conf_rfid_update_list() {
//    return rfid_conf;
//}

int conf_rfid_size() {
    Uid *rfid_item = rfid_conf;

    int counter=0;
    int i;

    for (i=0; i<NUMOF_RFID; i++, rfid_item++) {
        if (rfid_item->size!=0) counter++;
    }
    return counter;
}
