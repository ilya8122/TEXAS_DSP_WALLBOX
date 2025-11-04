#include "powermeter.h"
#include <stdbool.h>
#include "sci.h"
#include "DSP28x_Project.h"
#include "drv/candrv/cantools_c2000.h"
#include "bsw/Configuration/configuration.h"
#include "relay_fsm.h"
#include <assert.h>
#include <debug.h>

#ifdef _DEBUG
#include <stdio.h>
#endif

static Uint16 Modbus_Calccrc(Uint16 *Frame ,Uint16 LenFrame);
static void read_register_request(Uint16 slave_address, Uint16 function_code, Uint16 reg_address, Uint16 reg_number);
static void read_byte_content(void);
uint16_t f_PMchange_init;

#define SIZE_OF_PACKET      8
#define MODBUS_GENERATOR    0xA001

#define swap16(x) x = (x<<8)|(x>>8)

powermeter_data_t powermeter_data[] = {
                                 [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_FLOAT_32}, // 0x00
                                 [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_FLOAT_32}, // 0x02
                                 [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_FLOAT_32}, // 0x04
                                 [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30017, 0.0, REG_FLOAT_32},

                                 [PM2_VOLTAGE] =         {POWERMETER_CAR, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE2] =  {POWERMETER_CAR, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE3] =  {POWERMETER_CAR, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT] =         {POWERMETER_CAR, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE2] =  {POWERMETER_CAR, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE3] =  {POWERMETER_CAR, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER] =    {POWERMETER_CAR, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE2] = {POWERMETER_CAR, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE3] = {POWERMETER_CAR, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM2_TOTAL_ACTIVE_ENERGY] = {POWERMETER_CAR, 1, 30343, 0.0, REG_FLOAT_32},
};



powermeter_data_t powermeter_data_1[] = {
                                 [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30017, 0.0, REG_FLOAT_32},

                                 [PM2_VOLTAGE] =         {POWERMETER_CAR, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE2] =  {POWERMETER_CAR, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE3] =  {POWERMETER_CAR, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT] =         {POWERMETER_CAR, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE2] =  {POWERMETER_CAR, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE3] =  {POWERMETER_CAR, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER] =    {POWERMETER_CAR, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE2] = {POWERMETER_CAR, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE3] = {POWERMETER_CAR, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM2_TOTAL_ACTIVE_ENERGY] = {POWERMETER_CAR, 1, 30343, 0.0, REG_FLOAT_32},       // usato

};


/*
 *
 * 0x06 float Phase voltage-V1 V R
 * 0x08 float Phase voltage-V2 V R
 * 0x0A float Phase voltage-V3 V R
 *
 * 0x12 float Phase current-I1 A R
 * 0x14 float Phase current-I2 A R
 * 0x16 float Phase current-I3 A R
 *
 * 0x18 float Active power-P1 kW R
 * 0x1A float Active power-P2 kW R
 * 0x1C float Active power-P3 kW R
 *
 * */

powermeter_data_t powermeter_data_MDM9_C[] = {   // MMD9-C
                                 [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30019, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30021, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30023, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30025, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30027, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30029, 0.0, REG_FLOAT_32},

                                 [PM2_VOLTAGE] =         {POWERMETER_CAR, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE2] =  {POWERMETER_CAR, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE3] =  {POWERMETER_CAR, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT] =         {POWERMETER_CAR, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE2] =  {POWERMETER_CAR, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE3] =  {POWERMETER_CAR, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER] =    {POWERMETER_CAR, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE2] = {POWERMETER_CAR, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE3] = {POWERMETER_CAR, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM2_TOTAL_ACTIVE_ENERGY] = {POWERMETER_CAR, 1, 30343, 0.0, REG_FLOAT_32},

};



/*
 * EM500
 *
 * */

powermeter_data_t powermeter_data_EM500[] = {
                                 [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_UINT_32},
                                 [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_UINT_32},
                                 [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_UINT_32},
                                 [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30013, 0.0, REG_UINT_32},
                                 [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30015, 0.0, REG_UINT_32},
                                 [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30017, 0.0, REG_UINT_32},
                                 [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30019, 0.0, REG_UINT_32},
                                 [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30021, 0.0, REG_UINT_32},
                                 [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30023, 0.0, REG_UINT_32},

                                 [PM2_VOLTAGE] =         {POWERMETER_CAR, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE2] =  {POWERMETER_CAR, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE3] =  {POWERMETER_CAR, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT] =         {POWERMETER_CAR, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE2] =  {POWERMETER_CAR, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE3] =  {POWERMETER_CAR, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER] =    {POWERMETER_CAR, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE2] = {POWERMETER_CAR, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE3] = {POWERMETER_CAR, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM2_TOTAL_ACTIVE_ENERGY] = {POWERMETER_CAR, 1, 30343, 0.0, REG_FLOAT_32},

};




/*
 * MPM34P
 *
 * #define MPM_34      5*/
powermeter_data_t powermeter_data_MPM_34[] = {
                                 [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30019, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30021, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30023, 0.0, REG_FLOAT_32},

                                 [PM2_VOLTAGE] =         {POWERMETER_CAR, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE2] =  {POWERMETER_CAR, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE3] =  {POWERMETER_CAR, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT] =         {POWERMETER_CAR, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE2] =  {POWERMETER_CAR, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE3] =  {POWERMETER_CAR, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER] =    {POWERMETER_CAR, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE2] = {POWERMETER_CAR, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE3] = {POWERMETER_CAR, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM2_TOTAL_ACTIVE_ENERGY] = {POWERMETER_CAR, 1, 30343, 0.0, REG_FLOAT_32},

};


/*
 * EM511 monofase
 *
 * */

powermeter_data_t powermeter_data_EM511[] = {
                                 [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_UINT_32},
                                 [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_UINT_32},
                                 [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_UINT_32},
                                 [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_UINT_32},
                                 [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_UINT_32},
                                 [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_UINT_32},
                                 [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_UINT_32},
                                 [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_UINT_32},
                                 [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_UINT_32},

                                 [PM2_VOLTAGE] =         {POWERMETER_CAR, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE2] =  {POWERMETER_CAR, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE3] =  {POWERMETER_CAR, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT] =         {POWERMETER_CAR, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE2] =  {POWERMETER_CAR, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE3] =  {POWERMETER_CAR, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER] =    {POWERMETER_CAR, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE2] = {POWERMETER_CAR, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE3] = {POWERMETER_CAR, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM2_TOTAL_ACTIVE_ENERGY] = {POWERMETER_CAR, 1, 30343, 0.0, REG_FLOAT_32},

};


/*
 * MPM_12P
 * */
powermeter_data_t powermeter_data_MPM_12P[] = {
                                 [PM_VOLTAGE] =         {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM_VOLTAGE_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT] =         {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE2] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM_CURRENT_PHASE3] =  {POWERMETER_DOMESTIC, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER] =    {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE2] = {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM_ACTIVE_POWER_PHASE3] = {POWERMETER_DOMESTIC, 1, 30005, 0.0, REG_FLOAT_32},

                                 [PM2_VOLTAGE] =         {POWERMETER_CAR, 1, 30001, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE2] =  {POWERMETER_CAR, 1, 30003, 0.0, REG_FLOAT_32},
                                 [PM2_VOLTAGE_PHASE3] =  {POWERMETER_CAR, 1, 30005, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT] =         {POWERMETER_CAR, 1, 30007, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE2] =  {POWERMETER_CAR, 1, 30009, 0.0, REG_FLOAT_32},
                                 [PM2_CURRENT_PHASE3] =  {POWERMETER_CAR, 1, 30011, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER] =    {POWERMETER_CAR, 1, 30013, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE2] = {POWERMETER_CAR, 1, 30015, 0.0, REG_FLOAT_32},
                                 [PM2_ACTIVE_POWER_PHASE3] = {POWERMETER_CAR, 1, 30017, 0.0, REG_FLOAT_32},
                                 [PM2_TOTAL_ACTIVE_ENERGY] = {POWERMETER_CAR, 1, 30343, 0.0, REG_FLOAT_32},

};
bool powermeter_is_present[NUMOF_PERIPHERALS];
float powermeter_not_respond[NUMOF_PERIPHERALS];

STATIC parse_rcv_msg_status_t parse_rcv_msg_status = PARSE_RCV_MSG_IDLE;

STATIC MODBUS_MSG_TYPE last_modbus_sent_message = {
     .function_code = READ_HOLDING_REGISTERS_FUNCTION_CODE,
    .slave_address = 1,
    .data =  0
};

STATIC powermeter_id_t modbus_msg_id = (powermeter_id_t)0;


void powermeter_init(uint16_t baudrate, uint16_t pm_sel) {

    if ( pm_sel == MMD9_C )
        memcpy((void*) &powermeter_data, (const void*)powermeter_data_MDM9_C ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
    else if ( pm_sel == EM500 )
        memcpy((void*) &powermeter_data, (const void*)powermeter_data_EM500 ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
    else if ( pm_sel == EM511 )
        memcpy((void*) &powermeter_data, (const void*)powermeter_data_EM511 ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
    else if ( pm_sel == MPM_34 )
        memcpy((void*) &powermeter_data, (const void*)powermeter_data_MPM_34 ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
    else if ( pm_sel == MPM_12P )
        memcpy((void*) &powermeter_data, (const void*)powermeter_data_MPM_12P ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
    else
        memcpy((void*) &powermeter_data, (const void*)powermeter_data_1 ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));

    f_PMchange_init = 0;
    Sci_modbus_init(&SciaRegs, baudrate);
    sci_var_init( );
    XEV22D_init( );
}

void XEV22D_init( void ){
    modbus_msg_id = (powermeter_id_t)0;
    parse_rcv_msg_status = PARSE_RCV_MSG_IDLE;

    powermeter_is_present[0] = false;
    powermeter_is_present[1] = false;
    powermeter_not_respond[0] =  PM_START_TIMEOUT_Sec;
    powermeter_not_respond[1] =  PM_START_TIMEOUT_Sec;
}

static Uint16 Modbus_Calccrc(Uint16 *Frame ,Uint16 LenFrame){
    Uint16 CRC= 0xffff;
    Uint16 Cntbyte;
    Uint16 j;
    Uint16 bit_val;
    Uint16 ret;

    for (Cntbyte = 0; Cntbyte < LenFrame; Cntbyte++)
    {

        CRC ^= *(Frame + Cntbyte);
        for (j = 0; j < 8; j++)
        {
            bit_val = CRC & 0x0001;
            CRC = CRC >> 1;
            if (bit_val == 1)
            {
                CRC ^= MODBUS_GENERATOR;
            }
        }
    }

    ret = CRC;

   return ret;
}

static void read_register_request(Uint16 slave_address, Uint16 function_code, Uint16 reg_address, Uint16 reg_number) {

    Uint16 crc;

    data_to_send[0] = slave_address;
    data_to_send[1] = function_code;
    data_to_send[2] = (reg_address & 0xFF00) >> 8;
    data_to_send[3] = (reg_address & 0x00FF);
    data_to_send[4] = (reg_number  & 0xFF00) >> 8;
    data_to_send[5] = (reg_number  & 0x00FF);

    crc = Modbus_Calccrc(data_to_send, SIZE_OF_PACKET-2);

    data_to_send[7] = (crc & 0xFF00) >> 8;//(crc & 0x00FF)lsb
    data_to_send[6] = (crc & 0x00FF);//(crc & 0xFF00) >> 8msb

}

/**
 *
 */
static void select_next_powermeter_data() {
    modbus_msg_id++;
    // skip 3-phase PM values for monophase system
    if ((modbus_msg_id == PM_VOLTAGE_PHASE2 /* first 3-phase enum */) && !conf.phase_is_triphase) {
        modbus_msg_id = (powermeter_id_t)0; // if monophase skip phase2/phase3 enum data
    }

    if(modbus_msg_id >= NUMOF_POWERMETER_TRIPHASE_DATA){
        modbus_msg_id = (powermeter_id_t)0;
    }

    // ------------------------------------------------------------------------------------
    // fino a che non modifico la lettura dei power meter
    // e uso il PM interno (car) solo per la lettura della total active energy
    // posso - anche nel trifase - evitare di interrogare i registri di fase 2 e 3 del
    // PM interno
    if(modbus_msg_id >= PM2_VOLTAGE_PHASE2){
        modbus_msg_id = (powermeter_id_t)0;
    }
    // ------------------------------------------------------------------------------------


}

/**
 * ciclicamente richiede tutti dati dalla periferica modbus
 *
 *  chiama read_register_request con id dei dati
 *
 * variabili globali:
 *
 *   modbus_msg_id:
 *      id del messaggio da inviare
 *
 *   sending_data_flag:
 *      true quando sci in stato running
 */
void compose_new_modbus_msg(){

    uint16_t register_addr = 0;
    uint16_t num_reg;

    select_next_powermeter_data();

    if (sending_data_flag) return; // se periferica busy esco

    // if powermeter (relative to message being txed) is not configured => exit
    if (
            ((powermeter_data[modbus_msg_id].modbus_peripheral_id == POWERMETER_CAR) && (!conf.has_car_powermeter_mid)) ||
            ((powermeter_data[modbus_msg_id].modbus_peripheral_id == POWERMETER_DOMESTIC) && (!conf.has_domestic_powermeter))) {
        return;
    }

    //!< dont communicate with PM vehicle when PM is not powered on
    if (!relays_safely_closed) {
        if (powermeter_data[modbus_msg_id].modbus_peripheral_id == POWERMETER_CAR) {
            powermeter_is_present[POWERMETER_CAR] = false; //!< force absent because automatic recognition only works when system is interrogating powermeter
            return;
        }
    }

    //!< set modbus peripheral
    set_modbus_peripheral(powermeter_data[modbus_msg_id].modbus_peripheral_id);

    register_addr = powermeter_data[modbus_msg_id].id; // PM_VOLTAGE_REG_ADDR;

    if (( powermeter_data[modbus_msg_id].register_type == REG_FLOAT_32 ) || ( powermeter_data[modbus_msg_id].register_type == REG_UINT_32 ))
        num_reg = 2;
    else
        num_reg = 1;


    if (register_addr > 40000) {
        last_modbus_sent_message.function_code = READ_HOLDING_REGISTERS_FUNCTION_CODE;
        register_addr -= 40001;
    } else if (register_addr > 30000) {
        last_modbus_sent_message.function_code = READ_INPUT_REGISTERS_FUNCTION_CODE;
        register_addr -= 30001;
    } else {
        DEBUG_SoftwareBreakpoint;
        return;
    }

    last_modbus_sent_message.slave_address = powermeter_data[modbus_msg_id].slave_address; // POWERMETER_SLAVE_ADDRESS;

    // fill data to send buffer, then enable sci (sending_data_flag => true)
    read_register_request(last_modbus_sent_message.slave_address, last_modbus_sent_message.function_code, register_addr, num_reg);
    sending_data_flag = true;
}

/**
 * parse data managed by sci fsm
 *
 * variabili globali:
 *
 *   sending_data_flag:
 *      true quando sci in stato running
 *
 *   read_data_number, read_data_buffer:
 *      buffer e numero di dati letti da periferica modbus
 *
 */
void fsm_modbus_parse_rcv_msg(void){

    Uint16 crc = 0;
    Uint16 received_crc = 0;

    switch (parse_rcv_msg_status) {

        case PARSE_RCV_MSG_IDLE:

            if ( f_PMchange_init ){
                f_PMchange_init = 0;
                if ( conf.pm_selection == MMD9_C )
                    memcpy((void*) &powermeter_data, (const void*)powermeter_data_MDM9_C , NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
                else if ( conf.pm_selection == EM500 )
                    memcpy((void*) &powermeter_data, (const void*)powermeter_data_EM500 , NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
                else if ( conf.pm_selection == EM511 )
                    memcpy((void*) &powermeter_data, (const void*)powermeter_data_EM511 , NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
                else if ( conf.pm_selection == MPM_34 )
                    memcpy((void*) &powermeter_data, (const void*)powermeter_data_MPM_34 ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
                else if ( conf.pm_selection == MPM_12P )
                    memcpy((void*) &powermeter_data, (const void*)powermeter_data_MPM_12P ,  NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
                else
                    memcpy((void*) &powermeter_data, (const void*)powermeter_data_1 , NUMOF_POWERMETER_TRIPHASE_DATA*sizeof(powermeter_data_t));
            }
            if(!sending_data_flag) {
                if (read_data_number < 0) { // read_data_number = -1 when periph. not answering (see sci.c)
                    // here it should be invalidated correspondent powermeter_is_present valid flag
                    powermeter_is_present[get_modbus_peripheral()] = false;
                } else if ((read_data_number < 5) || (read_data_number < 5 + (read_data_buffer[2]))) {
                    // discard non acknowledged messages (device not answering..)
                    // waiting for data...
                } else {
                    if ((read_data_buffer[1] == 3) || (read_data_buffer[1] == 4)) { // READ MESSAGE
                        parse_rcv_msg_status = PARSE_RCV_MSG_READ_CHECK;
                    } else if(read_data_buffer[1] == 6){ // WRITE MESSAGE
                        parse_rcv_msg_status = PARSE_RCV_MSG_WRITE_CHECK;
                    } else {
                        // here it should be invalidated correspondent powermeter_is_present valid flag
                        powermeter_is_present[get_modbus_peripheral()] = false;
                    }
                }
            }
            break;

        case PARSE_RCV_MSG_READ_CHECK:
            received_crc = read_data_buffer[read_data_number - 1] << 8 | read_data_buffer[read_data_number - 2];
            crc = Modbus_Calccrc(read_data_buffer, read_data_number - 2);
            if(received_crc == crc){
                if(read_data_buffer[0] == last_modbus_sent_message.slave_address){
                    if(read_data_buffer[1] == last_modbus_sent_message.function_code){
                        parse_rcv_msg_status = PARSE_RCV_MSG_PARSE;
                    } else {
                        parse_rcv_msg_status = PARSE_RCV_MSG_ERROR;
                    }
                } else {
                    parse_rcv_msg_status = PARSE_RCV_MSG_ERROR;
                }
            } else {
                parse_rcv_msg_status = PARSE_RCV_MSG_ERROR;
            }
            break;

        case PARSE_RCV_MSG_WRITE_CHECK:
            DEBUG_SoftwareBreakpoint;
            parse_rcv_msg_status = PARSE_RCV_MSG_IDLE;
            break;

        case PARSE_RCV_MSG_PARSE:
            read_byte_content();
            read_data_number = 0;
            parse_rcv_msg_status = PARSE_RCV_MSG_IDLE;
            powermeter_is_present[powermeter_data[modbus_msg_id].modbus_peripheral_id] = true;
            break;

        case PARSE_RCV_MSG_ERROR:
            parse_rcv_msg_status = PARSE_RCV_MSG_IDLE;
            powermeter_is_present[powermeter_data[modbus_msg_id].modbus_peripheral_id] = false;
            break;

        default:
            break;
    }

    /**
     * check domestic PM timeout
     */
    if(conf.has_domestic_powermeter) {
        if(powermeter_is_present[POWERMETER_DOMESTIC] == 0) {
            if(--powermeter_not_respond[POWERMETER_DOMESTIC] <= 0.0f) {
                powermeter_not_respond[POWERMETER_DOMESTIC] = 0.0f;
            }
        } else {
            powermeter_not_respond[POWERMETER_DOMESTIC] = PM_TIMEOUT_Sec;
        }
    }
    /**
     * check car PM timeout
     */
    if(conf.has_car_powermeter_mid) {
        if(relays_safely_closed && (powermeter_is_present[POWERMETER_CAR] == 0))  {
            if(--powermeter_not_respond[POWERMETER_CAR] <= 0.0f) {
                powermeter_not_respond[POWERMETER_CAR] = 0.0f;
            }
        } else {
            powermeter_not_respond[POWERMETER_CAR] = PM_TIMEOUT_Sec;
        }
    }
}

static void read_byte_content(void){

    unsigned long tmp = 0;
    float val;

//    if (read_data_number != 9) {
//        // DEBUG_SoftwareBreakpoint;
//    }
//
//    tmp = ((((unsigned long)read_data_buffer[3] & 0xFF) << 24) | ((unsigned long)read_data_buffer[4] << 16) | ((unsigned long)read_data_buffer[5] << 8) | (unsigned long)read_data_buffer[6]);
//    val = *(float*)&tmp;
//
//    if (!get_owner_for_power_meter_id(modbus_msg_id)) {
//        powermeter_data[modbus_msg_id].value = val;
//    }


    if (!get_owner_for_power_meter_id(modbus_msg_id)) {


        if ( powermeter_data[modbus_msg_id].register_type == REG_UINT_16 ){
            tmp = ((((unsigned long)read_data_buffer[3] & 0xFF) << 8) | ((unsigned long)read_data_buffer[4]));
            powermeter_data[modbus_msg_id].value = (float)tmp;
        }
        else if ( powermeter_data[modbus_msg_id].register_type == REG_UINT_32 ){
            tmp = ((((unsigned long)read_data_buffer[3] & 0xFF) << 24) | ((unsigned long)read_data_buffer[4] << 16) | ((unsigned long)read_data_buffer[5] << 8) | (unsigned long)read_data_buffer[6]);

            if (( conf.pm_selection == EM500 ) || ( conf.pm_selection == EM511 )){
                switch ( modbus_msg_id ){
                    case PM_VOLTAGE:
                    case PM_VOLTAGE_PHASE2:
                    case PM_VOLTAGE_PHASE3:
                        powermeter_data[modbus_msg_id].value = (float)tmp * 0.1;
                        break;
                    case PM_CURRENT:
                    case PM_CURRENT_PHASE2:
                    case PM_CURRENT_PHASE3:
                        powermeter_data[modbus_msg_id].value = (float)tmp * 0.001;
                        break;
                    case PM_ACTIVE_POWER:
                    case PM_ACTIVE_POWER_PHASE2:
                    case PM_ACTIVE_POWER_PHASE3:
                        powermeter_data[modbus_msg_id].value = (float)tmp * 0.1;
                        break;
                }
            }
            else
                powermeter_data[modbus_msg_id].value = (float)tmp;
        }
        else{
            tmp = ((((unsigned long)read_data_buffer[3] & 0xFF) << 24) | ((unsigned long)read_data_buffer[4] << 16) | ((unsigned long)read_data_buffer[5] << 8) | (unsigned long)read_data_buffer[6]);
            val = *(float*)&tmp;

            if (( conf.pm_selection == MPM_34 ) || ( conf.pm_selection == MPM_12P )) {
                switch ( modbus_msg_id ){
                    case PM_VOLTAGE:
                    case PM_VOLTAGE_PHASE2:
                    case PM_VOLTAGE_PHASE3:
                    case PM_CURRENT:
                    case PM_CURRENT_PHASE2:
                    case PM_CURRENT_PHASE3:
                        powermeter_data[modbus_msg_id].value = (float)tmp;
                        break;
                    case PM_ACTIVE_POWER:
                    case PM_ACTIVE_POWER_PHASE2:
                    case PM_ACTIVE_POWER_PHASE3:
                        powermeter_data[modbus_msg_id].value = (float)tmp * 1000;
                        break;
                }
            }
            else
                powermeter_data[modbus_msg_id].value = val;

            powermeter_data[modbus_msg_id].value = val;
        }
    }
}

/**
 * disable sending can messages with powermeter data when
 * powermeter has invalid data (not polled/answering because disconnected or disabled).
 *
 * @return true if powermeter has valid data, false otherwise
 */
bool can_disable_send_powermeterdata_while_invalid_data(const struct cantools_power_meter_1_t *src_p) {
    return powermeter_is_present[POWERMETER_DOMESTIC];
}

bool can_disable_send_powermeterdata_while_invalid_data_2(const struct cantools_power_meter_2_t *src_p) {
    return powermeter_is_present[POWERMETER_CAR];
}
