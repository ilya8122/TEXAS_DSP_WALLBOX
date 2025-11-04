/**
 * Dati da power meter non usati:
 *
 * (TOLTI PER AUMENTARE "VELOCITA LETTURA" DATI POWERMETER)
 *
 * PM_FREQUENCY,
 * PM_PHASE_ANGLE,
 * PM_PHASE_ANGLE_PHASE2,
 * PM_PHASE_ANGLE_PHASE3,
 * PM_REACTIVE_POWER,
 * PM_REACTIVE_POWER_PHASE2,
 * PM_REACTIVE_POWER_PHASE3,
 * PM_TOTAL_ACTIVE_ENERGY,
 * PM_TOTAL_REACTIVE_ENERGY,
 *
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define POWERMETER_DOMESTIC 0
#define POWERMETER_CAR 1
#define NUMOF_PERIPHERALS 2

#define READ_HOLDING_REGISTERS_FUNCTION_CODE  0x03
#define READ_INPUT_REGISTERS_FUNCTION_CODE    0x04
#define WRITE_FUNCTION_CODE 0x06


#define REG_FLOAT_32    0
#define REG_UINT_32     1
#define REG_UINT_16     2


#define SDM120      1
#define SDM360      2
#define MMD9_C      3
#define EM500       4
#define MPM_34      5
#define EM511       6
#define MPM_12P     7
//////////////////---------------------------------READ ADRESSES-----------------------------------///////////////////////////////////
#define FW_DATA_REG_ADDR                (5)

/**
 * registers for BY70DR-MID (mono-phase) and BY55DR-MID (three-phase)
 */
typedef enum {
    PM_VOLTAGE = 0,
    PM_CURRENT,
    PM_ACTIVE_POWER,

    PM2_VOLTAGE,
    PM2_CURRENT,
    PM2_ACTIVE_POWER,
    PM2_TOTAL_ACTIVE_ENERGY,

    // FROM HERE STARTS THREE_PHASE MID DATA

    PM_VOLTAGE_PHASE2, // first 3-phase (used as a mark!)
    PM_VOLTAGE_PHASE3,
    PM_CURRENT_PHASE2,
    PM_CURRENT_PHASE3,
    PM_ACTIVE_POWER_PHASE2,
    PM_ACTIVE_POWER_PHASE3,

    PM2_VOLTAGE_PHASE2,
    PM2_VOLTAGE_PHASE3,
    PM2_CURRENT_PHASE2,
    PM2_CURRENT_PHASE3,
    PM2_ACTIVE_POWER_PHASE2,
    PM2_ACTIVE_POWER_PHASE3,

    NUMOF_POWERMETER_TRIPHASE_DATA,
} powermeter_id_t;

// +INT32 typedef struct { const int modbus_peripheral_id; const int slave_address; const int id; float value; } powermeter_data_t;
typedef struct { const int modbus_peripheral_id; const int slave_address; const unsigned int id; float value; const int register_type;} powermeter_data_t;

extern bool powermeter_is_present[NUMOF_PERIPHERALS];

/**
 * timeout dei powermeter, tempo massimo in cui il PM non risponde e dare un allarme.
 *
 * pm_start_timeout_sec è usato alla prima partenza,
 * dopo, se il PM viene rilevato, viene usato un tempo più lungo
 *
 * il task viene chiamato @ 40KHz -> 3s = 3*40000
 */
#define PM_START_TIMEOUT_Sec    (3.0f*40000.0f)     //! 3 secondi
#define PM_TIMEOUT_Sec          (60.0f*40000.0f)     //! 30 secondi

extern float powermeter_not_respond[NUMOF_PERIPHERALS];

extern powermeter_data_t powermeter_data[];

typedef enum {
    PARSE_RCV_MSG_IDLE          =0,
    PARSE_RCV_MSG_READ_CHECK    =1,
    PARSE_RCV_MSG_WRITE_CHECK   =2,
    PARSE_RCV_MSG_PARSE         =3,
    PARSE_RCV_MSG_ERROR         =4,
} parse_rcv_msg_status_t;

void powermeter_init(uint16_t baudrate, uint16_t pm_selection);
void XEV22D_init( void );
void compose_new_modbus_msg(void);
void fsm_modbus_parse_rcv_msg(void);

extern uint16_t f_PMchange_init;
