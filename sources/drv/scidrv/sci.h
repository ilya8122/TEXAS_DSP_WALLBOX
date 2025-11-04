#pragma once

#include "DSP28x_Project.h"

// Use DEBUG Configuration to enable Software Breakpoint feature (execution stops indefinitely)
#ifdef  DEBUG
#define DEBUG_SoftwareBreakpoint    \
    asm("    ESTOP0");      \
    asm("    SB 0, UNC");       ///< Implement a software breakpoint.
#else
#define DEBUG_SoftwareBreakpoint
#endif  /* DEVELOPMENT */

#define DATA_TO_SEND_MAX                (8)
#define DATA_TO_READ_MAX                (16)

typedef enum FSM_REC_MSG{
    SERIAL_IDLE                 = 0,
    SERIAL_SET_DE               = 1,
    SERIAL_CLR_DE               = 2,
    SERIAL_SEND_DATA            = 3,
    SERIAL_RECEIVE_DATA         = 4,
    SERIAL_COMPOSE_NEW_MSG      = 5,
} rec_msg_t;

#define POWERMETER_DOMESTIC 0
#define POWERMETER_CAR 1
#define NUMOF_PERIPHERALS 2

typedef struct MODBUS_MSG {
    Uint16 function_code:8;
    Uint16 slave_address:8;
    int modbus_peripheral_id;
    Uint16 data;
} MODBUS_MSG_TYPE;

///*
// * Queue of #10 modbus TX messages to send to sanhua
// */

void Sci_modbus_init(volatile struct SCI_REGS *_sciregs, uint16_t baudrate);
void sci_var_init(void);
void fsm_sci_modbus_serial(void);
void set_modbus_peripheral(int new_modbus_peripheral);
int get_modbus_peripheral();

extern bool     sending_data_flag;
extern int      read_data_number;
extern Uint16   data_to_send[DATA_TO_SEND_MAX];
extern Uint16   read_data_buffer[DATA_TO_READ_MAX];
