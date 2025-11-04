/*
 * interface.h
 *
 *  Created on: 16 apr 2021
 *      Author: giulio.marescotti
 */

#ifndef SOURCES_BSW_ERRORS_INTERFACE_H_
#define SOURCES_BSW_ERRORS_INTERFACE_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "driverlib/debug.h"

/**
 * events types: do not change order!
 * events can have a parameter associated
 */
typedef enum {
    INFO_NONE=0,
    INFO_BEGIN_MAIN_LOOP=1,
    INFO_CHANGE_PWM_STATE=2,
    INFO_CHANGE_RELAY_STATUS=3,
    INFO_CHANGE_LOCK_STATUS=4,
    INFO_CHANGE_LEAKAGE_STATUS=5,
    WARNING_VEHICLE_DONTSTOPCHARGE_AFTERSTOP=6,
    ERROR_ASSERT=7,
    ERROR_OVERCURRENT=8,
    ERROR_SPI=9,
    ERROR_I2C=10,
    ERROR_LOCK_ENGINE=11,
    ERROR_MODBUS=12,
    ERROR_CANBUS=13,
    ERROR_IDLETIME_LOW=14,
    ERROR_IDLETIME_LOST=15,
    ERROR_WRONG_SW=16,
    ERROR_LEAKAGE=17,
    ERROR_VEHICLE_CHARGING=18,
    INFO_TEST_LEAKAGE_OK=19,
    INFO_RFID_CARD_INSERTED=20,
    INFO_USERSTOP_PRESSED=21,
    ERROR_OVER_TEMPERATURE=22,
    ERROR_OVER_VOLTAGE=23,
    ERROR_UNDER_VOLTAGE=24,
    ERROR_SHORT_CIRCUIT=25,
    ERROR_REQ_VENTILATED_D_STATE=26,
    ERROR_RELAY=27,
    INFO_RESET_FACTORY_DEFAULT=28,
    ERROR_RFID=29,
    ERROR_CAPACITY_CABLE_MISMATCH=30,
    ERROR_PM_VEHICLE_NOT_PRESENT=31,
    ERROR_PM_DOMESTIC_NOT_PRESENT=32,
    ERROR_POWER_IS_DOWN=33,
    ERROR_PWM_VOLTAGE_WRONG_STATE=34,
    ERROR_INVALID_TRANSITION=35,
    ERROR_COUNT
} alarm_id_t;

/**
 * severities, higher severity higher value
 */
typedef enum {
    SEVERITY_NONE=0,
    SEVERITY_INFO,
    SEVERITY_WARNING,
    SEVERITY_ERROR,
    SEVERITY_FATAL,
    SEVERITY_COUNT
} alarm_severity_t;

typedef enum {
    ACTION_PERSISTENT_UNTIL_RESET,
    ACTION_EVERY_TIME,
    ACTION_EVERY_TIME_WITH_PARAM,
    ACTION_ON_PARAM_CHANGE,
    ACTION_PERSISTENT_UNTIL_RESET_WITH_PARAM,
} alarm_action_type_t;

// alarm_id_t alarm_id;
typedef struct ___ {
    alarm_severity_t alarm_severity;
    alarm_action_type_t alarm_action_type;
#ifdef DEBUG
#endif
} alarm_t;

typedef struct {
    bool status;
    int param;
} alarm_status_t;

typedef alarm_status_t all_alarm_status_t[ERROR_COUNT];

// extern all_alarm_status_t all_alarm_status;

typedef struct {
    alarm_id_t alarm_id;
    char *filename;
    uint32_t line;
    int param; // optional
} log_t;

extern log_t logs[];

extern alarm_t alarms_status_store[];

extern const alarm_t alarms_definitions[];

/**
 * store errors
 *
 * called when any error raises
 */
#define emit_error(error, ...)                  _emit_error(true, false, error, __FILE__, __LINE__, ##__VA_ARGS__)
#define emit_error_silent(error, ...)           _emit_error(true, false, error, NULL,     0,        ##__VA_ARGS__)
#define emit_error_on_param_change(error, ...)  _emit_error(true, true,  error, __FILE__, __LINE__, ##__VA_ARGS__)
#define suppress_error(error, ...)              _emit_error(false,false, error, __FILE__, __LINE__, ##__VA_ARGS__)

#ifdef DEBUG
#define ASSERT_EMIT(expr) ASSERT(expr)
#else
#define ASSERT_EMIT(expr) { if (expr) emit_error(ERROR_ASSERT, __LINE__); }
#endif

void _emit_error(const bool status, bool force_on_param_change, alarm_id_t error, char *filename, uint32_t line, ...);
bool check_errors();
void reset_global_errors(bool full);
alarm_status_t get_alarm_status(alarm_id_t alarm_id);
bool is_alarm_param(alarm_id_t alarm_id, int param);

bool get_single_alarm_status(alarm_id_t);
void set_single_alarm_status(alarm_id_t, bool);
void set_single_alarm_param(alarm_id_t, int);
bool get_single_alarm_param(alarm_id_t alarm_id);

void reset_single_alarm_status(alarm_id_t);

alarm_severity_t get_global_severity(void);

#ifdef USE_STORE_LOGS
void flush_logs();
#endif

#endif /* SOURCES_BSW_ERRORS_INTERFACE_H_ */
