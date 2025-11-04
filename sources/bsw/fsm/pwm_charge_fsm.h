/*
 * pwm_charge_fsm.h
 *
 *  Created on: 26 ago 2020
 *      Author: paolo.capozzella
 */

#ifndef SOURCES_BSW_FSM_PWM_CHARGE_FSM_H_
#define SOURCES_BSW_FSM_PWM_CHARGE_FSM_H_

#include <stdbool.h>
#include <stdint.h>

#ifndef USE_CANTOOLS
#include "main.h"
#else
#define Uint16 uint16_t
#endif

extern void pwm_voltage_fsm_init(void);
extern void pwm_voltage_fsm(void);
extern void pwm_voltage_fsm(void);
extern void pwm_charge_fsm(void);
extern void pwm_voltage_fsm_init(void);
bool pwm_is_waiting_rfid_card();
bool change_OCPP_command(int);
void execute_STOP_OCPP(void);

extern void start_pwm_fsm(void);
extern bool has_started_pwm_fsm(void);
extern bool reset_alarms_restore_to_normal_condition(void);
extern bool get_flag_simplified_control_pilot_mode(void);

typedef enum PWM_CTRL_FSM
{
    PWM_INVALID = -1,
    PWM_IDLE = 0,
    PWM_A1_SWIPING_RFID_CARD,
    PWM_A1_WAITING_RFID_CARD,
    PWM_A1_RESETTING_FACTORY_DEFAULT,
    PWM_A1,
    PWM_A2,
    PWM_B1,
    PWM_B2,
    PWM_C1,
    PWM_C2,
    PWM_D1,
    PWM_D2,
    PWM_E,
    PWM_F,
} PWM_CTRL_FSM_TYPE;

struct COUNTER_PWM
{
    Uint16 counter_12V;
    Uint16 counter_9V;
    Uint16 counter_6V;
    Uint16 counter_3V;
    Uint16 counter_0V;
};

struct COUNTER_PWM_INTEGRITY
{
    Uint16 counter_Neg;
    Uint16 counter_Invalid;
};

enum PWM_STATE
{
    state_12V=12,
    state_9V=9,
    state_6V=6,
    state_3V=3,
    state_0V=0,
};

enum PWM_STATE_INTEGRITY
{
    state_Ok,
    state_Neg,
    state_Invalid
};

struct PWM_VOLTAGE
{
    struct COUNTER_PWM counter_pwm_value;
    enum PWM_STATE current_state;

    struct COUNTER_PWM_INTEGRITY counter_pwm_value_integrity;
    enum PWM_STATE_INTEGRITY current_state_integrity;
    // Uint16 validate_pos_voltage;
};

extern struct PWM_VOLTAGE pwm_voltage_state;
extern float last_charge_cycle_energy_consumed;
extern float total_energy_PM;

void get_drawing_power_to_vehicle(float *p_power_calculated_rpm,
                                  float *p_I_R_calculated_rpm,
                                  float *p_I_S_calculated_rpm,
                                  float *p_I_T_calculated_rpm,
                                  float *p_voltage_calculated_rpm);
void get_worktime_wallbox_state(uint16_t *p_wallbox_state, uint32_t *p_worktime, uint16_t reset);

bool get_recharge_enabled();
bool is_charge_paused (void);

#endif /* SOURCES_BSW_FSM_PWM_CHARGE_FSM_H_ */
