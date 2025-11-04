#ifndef PORTDRV_H
#define PORTDRV_H

#include <stdbool.h>
#include "pin_map.h"

#define _JOIN(A, B, C, D, ...) A ## B ## C ## D ## __VA_ARGS__

#define GPIO_PIN(PIN) _JOIN(GPIO_, PIN, _GPIO, PIN) // GPIO_ ## PIN ## _GPIO ## PIN
#define GPIO_PIN2(PIN) _JOIN(GPIO_, PIN, _GPIO, PIN, _VFBSW) // GPIO_ ## PIN ## _GPIO ## PIN

#define GPIO_DISABLE_MAIN_RELAY_DSP 39
#define GPIO_EN_MAIN_RELAY_DSP 11
#define GPIO_EN_SECONDARY_RELAY_DSP 22
#define GPIO_DISABLE_SECONDARY_RELAY_DSP 23

#define GPIO_MODBUS_485_RE_ISOLATED_DOMESTIC 26
#define GPIO_MODBUS_485_DE_ISOLATED_DOMESTIC 25
#define GPIO_MODBUS_485_RE_INT 24
#define GPIO_MODBUS_485_DE_INT 27

#define GPIO_MAIN_FAIL_DSP 58            // GPIO58,PIN94  0-> presenza tensione tra i due relay
#define GPIO_SECONDARY_FAIL_DSP 57       // GPIO57,PIN 89 0-> presenza tensione su presa EV
#define GPIO_MAIN_RELAY_CMD_CHECK 21     // GPIO21,PIN 7  1-> presenza tensione dopo bob.relay (*)
#define GPIO_SECONDARY_RELAY_CMD_CHECK 7 // GPIO7, PIN 57 1-> presenza tensione dopo bob.relay (*)

#define GPIO_TEST_LEAKAGE_DSP 20        // GPIO20, PIN 6      0->avvia il test (si veda datasheet per timing)
#define GPIO_LEAK_ERROR_DSP 3           // GPIO3,PIN 83       1->GUASTO [REV 0 ERA SU PIN68 ERRORE]
#define GPIO_DC_30MA_DSP 52             // GPIO 52,TZ3,PIN53  1-> allarme . nota � su TZ, non c�� latch!
#define GPIO_DC_6MA_DSP 43              // GPIO 43,TZ2, pin 8 1-> allarme . nota � su TZ, non c�� latch!

#define GPIO_LOCK_OPEN 0                // GPIO0 | GPIO-OUTPUT | Blocco presa: lock_in1
#define GPIO_LOCK_CLOSE 1               // GPIO1 | GPIO-OUTPUT | Blocco presa: lock_in2, 1 chiude
#define GPIO_INTERLOCK_DSP 54           // GPIO54 | INTERLOCK | zero a pernetto estratto

#define PULS_EMERG_DSP 44               // GPIO44 | GPIO-INPUT | PULS_EMERG_DSP | attivo basso
#define BOARD_TYPE_KEY 15               // GPIO15 input = 0 scheda nuova / 1 = scheda vecchia
#define MOTOR_TYPE_KEY 13               // GPIO13 input = motor drive --> no=0 / 1=yes
#define PHASE_TYPE_KEY 12               // GPIO12 input = 0 three-ph / 1 = mono-ph

extern void portdrv_init(void);

//#define RESET_PUSHBUTTON_COUNTER -1
//#define RESET_PUSHBUTTON_COUNTER_WITHOUT_RELASE -2

typedef enum {
    USERSTOP_RELEASED=0,
    USERSTOP_SHORT_PRESS,
    USERSTOP_LONG_PRESS,
    USERSTOP_VERYLONG_PRESS,
    USERSTOP_DOUBLE_PRESS,
} userstop_press_t;

/**
 * check if user request to stop charging vehicle
 *
 * @param
 *  persistency: time to consider pressed/released state valid (-1 means reset counter)
 */
userstop_press_t read_userstop_request();

void userstop_button_fsm();

#define MONO_PHASE_KEY    12
void ConfigurationKeyPort_Init(void);

#endif // PORTDRV_H
