/*
 * uid.c
 *
 *  Created on: 01 dic 2021
 *      Author: giulio.marescotti
 */

#include "uid.h"
#include <stddef.h>

static hw_map_t UID_DATABASE[] = {
   {.hw_type=HW1_ACS720_35_AMPERE, .uid=0xAD09170D, .without_230V_power=true, .device_nickname=DEVICE_GIULIO},       // quello smontato: 02208, 1321 DK02003 00 00004, con sensori corrente "vecchi"
   {.hw_type=HW1_ACS720_65_AMPERE, .uid=0xAD0A0E19, .device_nickname=DEVICE_NERO_1},       // quello chiuso nero finito 04:91:62:41:b6:c3
   {.hw_type=HW1_ACS720_65_AMPERE, .uid=0} // default for all other devices
};


hw_map_t* get_unique_device_number() {
    static hw_map_t *hw_map=NULL;

    if (hw_map!=NULL) return hw_map;

    __asm(" EALLOW");
    uint32_t uid = *(uint32_t*)0x900;       // uid univoco del micro Texas
    __asm(" EDIS");

    for (hw_map=&UID_DATABASE[0]; hw_map->uid != 0; hw_map++) {
        if (hw_map->uid == uid) {
            break;
        }
    }

    hw_map->uid = uid;

    return hw_map;
}

