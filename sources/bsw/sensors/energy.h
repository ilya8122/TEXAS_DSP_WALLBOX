/*
 * energy.h
 *
 *  Created on: 14 ott 2021
 *      Author: giulio.marescotti
 *
 * Calculate energy consumed by vehicle during charge cycles,
 * for metering and payment reasons
 *
 */

#pragma once

#include "pwm_charge_fsm.h"
#include "driverlib/debug.h"

void poll_calculate_energy_per_user(PWM_CTRL_FSM_TYPE pwm_ctrl_status, float power_calculated_rpm);

