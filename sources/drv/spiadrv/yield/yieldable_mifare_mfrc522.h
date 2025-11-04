/**
 * Library to use Arduino MFRC522 module.
 *
 * @authors Dr.Leong, Miguel Balboa, Søren Thing Andersen, Tom Clement, many more! See GitLog.
 *
 * For more information read the README.
 *
 * Please read this file for an overview and then MFRC522.cpp for comments on the specific functions.
 */
#ifndef YIELDABLE_CPPMFRC522_h
#define YIELDABLE_CPPMFRC522_h

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "../mifare_mfrc522.h"
#include "yield_spiadrv.h"

/**
 * contatore ms "rubato" da task.c
 */
extern volatile uint32_t task_counter;

#define yield_wait_ms(x) { \
    volatile uint32_t tmp; \
    tmp=task_counter; \
    while (task_counter < tmp + x/2) { \
        yield(); \
    } \
}


v_bool yield_PCD_GetAntennaGain(v_uint16_t *gain);
v_bool yield_PCD_SetAntennaGain(v_uint16_t mask);
v_bool yield_PCD_Init();
v_bool yield_PICC_IsNewCardPresent(v_bool use_pin_irq, volatile StatusCode *ret);
v_bool yield_PICC_ReadCardSerial(v_bool use_pin_irq, volatile StatusCode *ret);
v_bool yield_PCD_AntennaOn();
v_bool yield_PCD_AntennaOff();
v_bool yield_PCD_CommunicateWithPICC(v_uint16_t command,///< The command to execute. One of the PCD_Command enums.
        v_uint16_t waitIRq,///< The bits in the ComIrqReg register that signals successful completion of the command.
        v_uint16_t *sendData, ///< Pointer to the data to transfer to the FIFO.
        v_uint16_t sendLen,       ///< Number of bytes to transfer to the FIFO.
        v_uint16_t *backData, ///< nullptr or pointer to buffer if data should be read back after executing the command.
        v_uint16_t *backLen,///< In: Max number of bytes to write to *backData. Out: The number of bytes returned.
        v_uint16_t *validBits,///< In/Out: The number of valid bits in the last v_uint16_t. 0 for 8 valid bits.
        v_uint16_t rxAlign,///< In: Defines the bit position in backData[0] for the first bit received. Default 0.
        v_bool checkCRC,///< In: True => The last two bytes of the response is assumed to be a CRC_A that must be validated.
        v_bool use_pin_irq,
        volatile StatusCode *ret
        );
v_bool yield_PICC_REQA_or_WUPA(v_uint16_t command, ///< The command to send - PICC_CMD_REQA or PICC_CMD_WUPA
        v_uint16_t *bufferATQA,///< The buffer to store the ATQA (Answer to request) in
        v_uint16_t *bufferSize,///< Buffer size, at least two bytes. Also number of bytes returned if STATUS_OK.
        v_bool use_pin_irq,
        volatile StatusCode *ret
        );

#endif
