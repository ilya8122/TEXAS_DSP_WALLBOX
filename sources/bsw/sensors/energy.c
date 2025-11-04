/*
 * energy.c
 *
 *  Created on: 14 ott 2021
 *      Author: giulio.marescotti
 */

#include "energy.h"
#include "drv/scidrv/powermeter.h"
#include "bsw/Configuration/configuration.h"

float last_charge_cycle_energy_consumed = 0;
float total_energy_PM = 0;

STATIC bool flag_measuring = false;

// variables related to on-board current ADCs measures
STATIC float energy_sec_so_far;
STATIC float energy_so_far;
STATIC uint32_t counter_msec;

// variables related to vehicle MID measures
STATIC float mid_total_energy_offset;

/**
 * when energy cycle starts, reset all
 * measurements variables.
 */
STATIC void reset_energy_cycle() {
    last_charge_cycle_energy_consumed = 0;

    // variables related to on-board current ADCs measures
    energy_sec_so_far = 0;
    energy_so_far = 0;
    counter_msec = 0;

    // variables related to vehicle MID measures
    if (conf.has_car_powermeter_mid) {
        mid_total_energy_offset = powermeter_data[PM2_TOTAL_ACTIVE_ENERGY].value;
    } else {
        mid_total_energy_offset = 0; // MID has not yet valid data
    }
}

/**
 * calculate energy related to on-board current ADCs measures
 */
STATIC void integrate_power_energy_cycle(float power_calculated_rpm, bool flag_every_sec) {
    if (flag_every_sec) {
        // here every seconds
        energy_sec_so_far /= 1000; // watt  x 1000 msec => watt x 1sec

        energy_so_far += energy_sec_so_far; // watt per sec
        last_charge_cycle_energy_consumed = energy_so_far / 60 / 60 / 1000; // [kWh]

        if ( last_charge_cycle_energy_consumed < 0.0 )
            last_charge_cycle_energy_consumed = 0.0;

        energy_sec_so_far = 0;
    }

    // here every 1 msec
    energy_sec_so_far += power_calculated_rpm; // watt x n msec
}

/**
 * calculate energy related to vehicle mid measure
 *
 * @called every seconds
 * @output: last_charge_cycle_energy_consumed
 */
STATIC void calculate_mid_energy() {
    if (!conf.has_car_powermeter_mid) {
        return;
    }

    if (mid_total_energy_offset <= 0) {
        mid_total_energy_offset = powermeter_data[PM2_TOTAL_ACTIVE_ENERGY].value;
    } else {
        last_charge_cycle_energy_consumed = powermeter_data[PM2_TOTAL_ACTIVE_ENERGY].value - mid_total_energy_offset;
        if ( last_charge_cycle_energy_consumed < 0.0 )
            last_charge_cycle_energy_consumed = 0.0;
    }
}

/**
 * @brief
 *  calculate the energy consumed per every charge cycle
 *
 * called every 1 msec
 *
 * @params
 *  pwm_ctrl_status status needed to follow the charge cycle
 *  power_calculated_rpm: drawing power toward vehicle
 *
 */
void poll_calculate_energy_per_user(PWM_CTRL_FSM_TYPE pwm_ctrl_status, float power_calculated_rpm) {

    if ((pwm_ctrl_status == PWM_C1) || (pwm_ctrl_status == PWM_C2)) {
        // charge cycle
        if (!flag_measuring) { // do only when entering charge cycle fisrt time
            flag_measuring = true;

            reset_energy_cycle();
        }
    } else if (
            (pwm_ctrl_status == PWM_A1) ||
            (pwm_ctrl_status == PWM_A2) ||
            (pwm_ctrl_status == PWM_A1_WAITING_RFID_CARD)) {
        // exit energy cycle
        flag_measuring = false;
    }

    if (flag_measuring) {
        counter_msec++;
        bool flag_every_sec = false;
        if (counter_msec >= 1000) {
            counter_msec = 0;
            flag_every_sec = true;
        }

        // calculate energy related to on-board current ADCs measures
        integrate_power_energy_cycle(power_calculated_rpm, flag_every_sec);

        // calculate energy related to vehicle MID measures, every seconds
        if (flag_every_sec) {
            calculate_mid_energy();
            total_energy_PM = powermeter_data[PM2_TOTAL_ACTIVE_ENERGY].value;
        }
    }
}
