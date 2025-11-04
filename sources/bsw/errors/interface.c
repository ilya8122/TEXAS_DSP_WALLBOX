/*
 * interface.c
 *
 *  Created on: 16 apr 2021
 *      Author: giulio.marescotti
 */

#include "interface.h"
#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include "drv/leds/led_strip.h"
#include "drv/candrv/cantools_c2000.h"
#include "device.h" // driverlib

#include "serial_protocol.h"

#ifdef DEBUG
#include "debug_errors.h"
#else
#define debug_emit_error(...)
#endif

#define EMPTYLOG (log_t){.alarm_id=INFO_NONE, .filename=NULL, .line=0}

static all_alarm_status_t all_alarm_status = {0};

#define LOGSIZE 100
log_t logs[LOGSIZE] = {};

static __attribute__((aligned(4))) uint16_t txMsgData[8];

/**
 * Designated Initializers
 */
const alarm_t alarms_definitions[] = {
     [INFO_CHANGE_PWM_STATE] =        {SEVERITY_INFO, ACTION_ON_PARAM_CHANGE},
     [INFO_CHANGE_RELAY_STATUS] =     {SEVERITY_INFO, ACTION_ON_PARAM_CHANGE},
     [INFO_CHANGE_LOCK_STATUS] =      {SEVERITY_INFO, ACTION_ON_PARAM_CHANGE},
     [INFO_CHANGE_LEAKAGE_STATUS] =   {SEVERITY_INFO, ACTION_ON_PARAM_CHANGE},
     [INFO_BEGIN_MAIN_LOOP] =         {SEVERITY_INFO, ACTION_EVERY_TIME/*ACTION_PERSISTENT_UNTIL_RESET*/},
     [INFO_TEST_LEAKAGE_OK] =         {SEVERITY_INFO, ACTION_EVERY_TIME},
     [INFO_RFID_CARD_INSERTED] =      {SEVERITY_INFO, ACTION_ON_PARAM_CHANGE},
     [INFO_USERSTOP_PRESSED] =        {SEVERITY_INFO, ACTION_ON_PARAM_CHANGE},
     [INFO_RESET_FACTORY_DEFAULT] =   {SEVERITY_INFO, ACTION_EVERY_TIME},

     [WARNING_VEHICLE_DONTSTOPCHARGE_AFTERSTOP] = {SEVERITY_INFO, ACTION_EVERY_TIME_WITH_PARAM},

     [ERROR_ASSERT] =                 {SEVERITY_FATAL, ACTION_EVERY_TIME_WITH_PARAM}, // STILL FATAL
     [ERROR_OVERCURRENT] =            {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET}, // era WARNING
     [ERROR_SPI] =                    {SEVERITY_FATAL, ACTION_EVERY_TIME},
     [ERROR_I2C] =                    {SEVERITY_WARNING, ACTION_EVERY_TIME_WITH_PARAM},
     [ERROR_LOCK_ENGINE] =            {SEVERITY_FATAL, ACTION_EVERY_TIME},
     [ERROR_RELAY] =                  {SEVERITY_FATAL, ACTION_EVERY_TIME},
     [ERROR_MODBUS] =                 {SEVERITY_WARNING, ACTION_EVERY_TIME},
     [ERROR_CANBUS] =                 {SEVERITY_WARNING, ACTION_EVERY_TIME},
     [ERROR_IDLETIME_LOW] =           {SEVERITY_WARNING, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_IDLETIME_LOST] =          {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_WRONG_SW] =               {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET}, // STILL FATAL
     [ERROR_VEHICLE_CHARGING] =       {SEVERITY_WARNING, ACTION_EVERY_TIME},
     [ERROR_LEAKAGE] =                {SEVERITY_FATAL, ACTION_EVERY_TIME}, // STILL FATAL
     [ERROR_OVER_TEMPERATURE] =       {SEVERITY_ERROR, ACTION_PERSISTENT_UNTIL_RESET}, // second ERROR
     [ERROR_OVER_VOLTAGE] =           {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_UNDER_VOLTAGE] =          {SEVERITY_ERROR, ACTION_PERSISTENT_UNTIL_RESET}, // first ERROR
     [ERROR_SHORT_CIRCUIT] =          {SEVERITY_WARNING, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_REQ_VENTILATED_D_STATE] = {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_RFID] =                   {SEVERITY_WARNING, ACTION_EVERY_TIME_WITH_PARAM},
     [ERROR_CAPACITY_CABLE_MISMATCH]= {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_PM_VEHICLE_NOT_PRESENT] = {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_PM_DOMESTIC_NOT_PRESENT]= {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET},
     [ERROR_POWER_IS_DOWN] =          {SEVERITY_WARNING, ACTION_ON_PARAM_CHANGE},
     //   [ERROR_POWER_IS_DOWN] =          {SEVERITY_ERROR, ACTION_PERSISTENT_UNTIL_RESET}, // avrei voluto cambiare qui, ma se lo mettiamo ERROR & PERSISTENT va in fault all'accensione - aggiungiamo la gestione nella macchina astati
     [ERROR_PWM_VOLTAGE_WRONG_STATE]= {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET_WITH_PARAM},
     [ERROR_INVALID_TRANSITION]=      {SEVERITY_FATAL, ACTION_PERSISTENT_UNTIL_RESET_WITH_PARAM},
};

#ifdef USE_STORE_LOGS
static int log_index;
#endif

STATIC alarm_severity_t global_severity = SEVERITY_NONE;

bool check_errors()
{
    if (global_severity >= SEVERITY_ERROR)
    {
        return true;
    }
    return false;
}

void reset_global_errors(bool full) {
    global_severity = SEVERITY_NONE;
    if (full) {
        memset(all_alarm_status, 0, sizeof(all_alarm_status));
    }
}

alarm_severity_t get_global_severity(void) {
    return global_severity;
}

/**
 * store errors
 *
 * called when an error raises
 */
void _emit_error(
        const bool status,              // true for "emit", false for "suppress"
        bool force_on_param_change,     // true behave like a ACTION_ON_PARAM_CHANGE alarm
        alarm_id_t error,               // id of alarm to be emitted
        char *filename,                 // <filename> where emitted
        uint32_t line,                  // <line> where emitted
        ...                             // parameter detail (if alarm contains a parameter)
        ) {
    int alarm_param = 0;
    ASSERT(sizeof(alarms_definitions) / sizeof(alarms_definitions[0]) == ERROR_COUNT);

    alarm_t alarm_def = alarms_definitions[error];

    /**
     * Added worst (>severity) error that caused RED alarm to spot the reason
     * for alarms during BURST TESTS....
     * (After a failure where canbus can be unreachable the reason
     * for the failure can be read.)
     */
    if ((status) && (alarm_def.alarm_severity > alarms_definitions[can_datastore.pwm_voltage.worst_alarm_id].alarm_severity)) {
        can_datastore.pwm_voltage.worst_alarm_id = (enum enum_worst_alarm_id_t)error;
    }

    // always evaluate "global severity" even if alarm already on (because of recoverable errors feature...)
    if ((status) && (alarms_definitions[error].alarm_severity > global_severity)) {
        global_severity = alarms_definitions[error].alarm_severity;
    }

    if (alarm_def.alarm_action_type == ACTION_PERSISTENT_UNTIL_RESET) {
        if (all_alarm_status[error].status == status) // allarme gia' gestito => ignore
            return;
    }

    if ((alarm_def.alarm_action_type == ACTION_EVERY_TIME_WITH_PARAM) || (alarm_def.alarm_action_type == ACTION_ON_PARAM_CHANGE) || (alarm_def.alarm_action_type == ACTION_PERSISTENT_UNTIL_RESET_WITH_PARAM)) {
        va_list argp;
        va_start(argp, line);
        alarm_param = va_arg(argp, int);
        va_end(argp);
    }

    // don't emit same param alarm when ACTION_ON_PARAM_CHANGE
    if ((alarm_def.alarm_action_type == ACTION_ON_PARAM_CHANGE) || force_on_param_change || (alarm_def.alarm_action_type == ACTION_PERSISTENT_UNTIL_RESET_WITH_PARAM) ) {
        if ((all_alarm_status[error].status == status) && (all_alarm_status[error].param == alarm_param)) {
            return;
        }
    }

    all_alarm_status[error] = (alarm_status_t){status, alarm_param};

    assert(error != INFO_NONE);

    if (status==false) {
        return; // error suppressed => nothing to do after: not serial nor canbus sending..
    }

//    if (alarms_definitions[error].alarm_severity > global_severity) {
//        global_severity = alarms_definitions[error].alarm_severity;
//    }

    if (filename==NULL) return; // called as emit_silent

#ifdef COMM_UART
//    serial_mqtt_emit_event(error, alarm_param);
#endif

    // send event to hmi
    can_datastore.events_message.alarm_id = (enum enum_alarm_id_t)error;
    can_datastore.events_message.alarm_param = alarm_param;
    can_datastore.events_message.alarm_severity = alarm_def.alarm_severity;
    can_datastore.events_message.alarm_action_type = alarm_def.alarm_action_type;
    cantools_events_message_pack(txMsgData, &can_datastore.events_message);
    CAN_sendMessage(CANA_BASE, CANTOOLS_EVENTS_MESSAGE_TX_MAILBOX, CANTOOLS_EVENTS_MESSAGE_LENGTH, txMsgData);

#ifdef USE_STORE_LOGS
    logs[log_index] = (log_t){
        .alarm_id=error,
        .filename=filename,
        .line=line,
        .param=alarm_param
    };

    log_index = (log_index+1) % LOGSIZE;

    logs[log_index] = EMPTYLOG;
#endif
}

//void apply_severity_to_strip_led(alarm_severity_t severity) {
//    switch (severity) {
//    case SEVERITY_INFO:
//        break;
//    case SEVERITY_WARNING:
//        led_set_color(LED_YELLOW, 1.0, -1 /* blink indeterminately */);
//        break;
//    case SEVERITY_ERROR:
//        led_set_color(LED_RED, 1.0, 0 /* no blink */);
//        break;
//    case SEVERITY_FATAL:
//        led_set_color(LED_RED, 1.5, 0 /* no blink */);
//        break;
//    default:
//        break;
//    }
//}

#define get_previous_index(x) (x > 0 ? x-1 : LOGSIZE-1)

#ifdef USE_STORE_LOGS
void flush_logs() {
    int previous_index = get_previous_index(log_index);

    // iterate backward the logs list, then manages every *log entry
    // then remove the entry
    for (; logs[previous_index].alarm_id != INFO_NONE; previous_index = get_previous_index(previous_index))  {
        log_t *log = &logs[previous_index];

//        if (alarms_definitions[log->alarm_id].alarm_severity > global_severity) {
//            global_severity = alarms_definitions[log->alarm_id].alarm_severity;
//        }

        debug_emit_error(log->alarm_id, log->filename, log->line);
        *log = EMPTYLOG;
    }
}
#endif

/**
 * read alarm status
 */
alarm_status_t get_alarm_status(alarm_id_t alarm_id) {
    return all_alarm_status[alarm_id];
}

bool is_alarm_param(alarm_id_t alarm_id, int param) {
    return all_alarm_status[alarm_id].param == param;
}

bool get_single_alarm_status(alarm_id_t alarm_id) {
    return all_alarm_status[alarm_id].status;
}
void set_single_alarm_status(alarm_id_t alarm_id, bool value) {
    all_alarm_status[alarm_id].status = value;
}
bool get_single_alarm_param(alarm_id_t alarm_id) {
    return all_alarm_status[alarm_id].param;
}
void set_single_alarm_param(alarm_id_t alarm_id, int param) {
    all_alarm_status[alarm_id].param = param;
}

/**
 * reset a single alarm
 */
void reset_single_alarm_status(alarm_id_t alarm_id) {
    all_alarm_status[alarm_id].status = false;
}
