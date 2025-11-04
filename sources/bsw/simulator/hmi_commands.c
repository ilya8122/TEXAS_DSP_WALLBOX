/*
 * hmi_commands.c
 *
 *  Created on: 18 ott 2021
 *      Author: giulio.marescotti
 */

#include "drv/candrv/cantools.h"
#include "device.h"

void debug_force_rfid_authenticated(void*);
bool start_swipe_new_card();
bool reset_alarms_restore_to_normal_condition();

/**
 *
 * manages the command message coming from CANBUS HMI
 *
 *     dst_p->onoff
 *     dst_p->standby
 *     dst_p->restart
 *
 */
void hmi_switch_on(struct cantools_command_t *dst_p) {
    if (dst_p->restart) {
        SysCtl_resetDevice();
    }
    if (dst_p->insert_rfid_card) {
        debug_force_rfid_authenticated(0);
    }
    if (dst_p->swipe_rfid_card) {
        start_swipe_new_card();
    }
    if (dst_p->reset_alarms) {
        reset_alarms_restore_to_normal_condition();
    }
}
