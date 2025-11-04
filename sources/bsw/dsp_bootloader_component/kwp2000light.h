/*
 * kwp2000light.h
 *
 *  Created on: 25 mar 2020
 *      Author: giulio.marescotti
 */

#ifndef SRC_BSW_MAIN_KWP2000LIGHT_H_
#define SRC_BSW_MAIN_KWP2000LIGHT_H_

#include <stdint.h>

struct MBOX;

typedef void(*p_func)(void);

void set_before_jump_to_bootloader_callback(p_func callback);

#ifndef USE_DRIVERLIB
void kwp2000_init(int rx_id_mbox, int tx_id_mbox);
void kwp2000_light_manager(uint16_t idmbox);
#else
void kwp2000_init();
#endif

#endif /* SRC_BSW_MAIN_KWP2000LIGHT_H_ */
