/*
 * debug_errors.h
 *
 *  Created on: 16 apr 2021
 *      Author: giulio.marescotti
 */

#pragma once

#include <stdio.h>

#include "interface.h"

#define ESTR(x) [x] = #x

const char *error_strings[/* alarm_id_t */ ] = {
    ESTR(INFO_NONE),
    ESTR(INFO_BEGIN_MAIN_LOOP),
    ESTR(INFO_CHANGE_PWM_STATE),
    ESTR(INFO_CHANGE_RELAY_STATUS),
    ESTR(INFO_CHANGE_LOCK_STATUS),
    ESTR(INFO_CHANGE_LEAKAGE_STATUS),
    ESTR(INFO_TEST_LEAKAGE_OK),
    ESTR(INFO_RFID_CARD_INSERTED),
    ESTR(INFO_USERSTOP_PRESSED),
    ESTR(INFO_RESET_FACTORY_DEFAULT),

    ESTR(WARNING_VEHICLE_DONTSTOPCHARGE_AFTERSTOP),

    ESTR(ERROR_ASSERT),
    ESTR(ERROR_OVERCURRENT),
    ESTR(ERROR_SPI),
    ESTR(ERROR_I2C),
    ESTR(ERROR_LOCK_ENGINE),
    ESTR(ERROR_RELAY),
    ESTR(ERROR_MODBUS),
    ESTR(ERROR_CANBUS),
    ESTR(ERROR_IDLETIME_LOW),
    ESTR(ERROR_IDLETIME_LOST),
    ESTR(ERROR_WRONG_SW),
    ESTR(ERROR_VEHICLE_CHARGING),
    ESTR(ERROR_LEAKAGE),
    ESTR(ERROR_OVER_TEMPERATURE),
    ESTR(ERROR_OVER_VOLTAGE),
    ESTR(ERROR_UNDER_VOLTAGE),
    ESTR(ERROR_SHORT_CIRCUIT),
    ESTR(ERROR_REQ_VENTILATED_D_STATE),
    ESTR(ERROR_RFID),
    ESTR(ERROR_CAPACITY_CABLE_MISMATCH),
    ESTR(ERROR_PM_VEHICLE_NOT_PRESENT),
    ESTR(ERROR_PM_DOMESTIC_NOT_PRESENT),
    ESTR(ERROR_POWER_IS_DOWN),
    ESTR(ERROR_RFID),
    ESTR(ERROR_PWM_VOLTAGE_WRONG_STATE),
    ESTR(ERROR_INVALID_TRANSITION),
};

const char *severity_strings[] = {
    ESTR(SEVERITY_NONE),
    ESTR(SEVERITY_INFO),
    ESTR(SEVERITY_WARNING),
    ESTR(SEVERITY_ERROR),
    ESTR(SEVERITY_FATAL),
};

void debug_emit_error(alarm_id_t error, char *filename, uint32_t line) {
    ASSERT(sizeof(error_strings) / sizeof(error_strings[0]) == ERROR_COUNT);
    ASSERT(sizeof(severity_strings) / sizeof(severity_strings[0]) == SEVERITY_COUNT);
#ifdef HAS_PRINTF
    printf("error %s [%s]: %s:%ld\n",
           error_strings[error],
           severity_strings[alarms_definitions[error].alarm_severity],
           filename,
           line
           );
#endif
}
