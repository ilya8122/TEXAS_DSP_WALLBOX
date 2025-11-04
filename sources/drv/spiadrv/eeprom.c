/*
 * eeprom.c
 *
 *  Created on: 28 apr 2021
 *      Author: giulio.marescotti
 */

//
// Included Files
//
#include "eeprom.h"

#ifdef DEBUG
#include <stdio.h>
#endif

#include "yield/coroutine.h"
#include "drv/candrv/cantools_c2000.h"

#define QUEUE_ELEMENT_TYPE uint64_t
#include "drv/queue/queue.h"

void feram_spi_isr(void);

//
// Opcodes for the EEPROM (8-bit)
//
//                CODE    Name                      W-BYTES  R-BYTES
#define RDSR      0x05 // Read Status Register      1        1
#define READ      0x03 // Read Memory Code          4        1+
#define WRITE     0x02 // Write Memory Code         5+       0
#define WREN      0x06 // Set Write Enable Latch    1        0
#define WRDI      0x04 // Reset Write Enable Latch  1        0
#define WRSR      0x01 // Write Status Register     2        0

#define RDID      0x9F // Read Device ID            1        4
#define FSTRD     0x0B // Fast Read Memory Code     5        1+
#define SLEEP     0xB9 // Sleep Mode                1        0

#define QUEUE_SIZE 8

void *feram_store[QUEUE_SIZE];

static queue_t feram_queue = {0, 0, QUEUE_SIZE, (void**)&feram_store};

static __attribute__((aligned(4))) uint16_t txMsgData[8];

typedef struct {
    volatile bool running:1;
    enum {
        FERAM_CAN_OWNER,
        FERAM_DSP_OWNER,
        FERAM_TEST_OWNER
    } command_owner;
    volatile uint16_t byteindex;
    uint16_t data[100];
    uint16_t write_count;
    uint16_t read_count;
} feram_command_t;

/**
 * timeout feature
 * if check is called after timeout function exists and assertion is raised
 */
#define TIMEOUT_INSTANTIATE() static uint32_t counter_start=0
#define TIMEOUT_RESET() counter_start = 0
#define TIMEOUT_EXPIRED(timeout) (counter_start++ > timeout)

//!< current command served
static volatile feram_command_t *p_feram_command;

/**
 * task FeRAM, called every 1 msec
 */
bool task_eeprom() {
    yieldable;

    TIMEOUT_INSTANTIATE();

#ifdef TEST_FERAM
    /**
     * send a command (RDID/RDSR) to FeRAM every 2 sec
     */
    TIMEOUT_RESET();

    //!< send testing S.R. every 2 seconds
    if (TIMEOUT_EXPIRED(2000)) {
        // static feram_command_t command;
        // command = (feram_command_t){.index=0, .data={0}, .write_count=1, .read_count=1};
        // command.data[0] = RDSR;
        // queue_write(&feram_queue, &command);
        static volatile feram_command_t command;
        command = (feram_command_t){.running=true, .command_owner=FERAM_TEST_OWNER, .byteindex=0, .data={0}, .write_count=1, .read_count=4};
        command.data[0] = RDID;
        queue_write(&feram_queue, &command);
    }
#endif

    p_feram_command = queue_read(&feram_queue);

    if (p_feram_command == NULL) {
        return false; // clear stack
    }

    //
    // Pull chip select low.
    //
    YIELD_CS_LOW(CS_FERAM);

    //!< "On the fly" Enable SPI RX Interrupt
    SPI_resetRxFIFO(SPIA_BASE);
    SPI_resetTxFIFO(SPIA_BASE);
    SPI_enableInterrupt(SPIA_BASE, SPI_INT_RXFF | SPI_INT_RXFF_OVERFLOW);

    //
    // Send the  opcode and optional data
    //
    while (yield_spi_transmit_packed_array(/*CS_FERAM,*/ p_feram_command->data, p_feram_command->write_count)) {
        feram_spi_isr();
        yield();
    }

    //
    // Send the  dummy data to clock reception of data
    //
    TIMEOUT_RESET();
    while (yield_spi_transmit_packed_array(/*CS_FERAM,*/ NULL, p_feram_command->read_count)) {
        feram_spi_isr();
        if (TIMEOUT_EXPIRED(300)) { // after 30 ms reset and restart from queue_read
            assert(false);

            SPI_disableInterrupt(SPIA_BASE, SPI_INT_RXFF);
            CS_HIGH(CS_FERAM);
            return false;
        }
        yield();
    }

    TIMEOUT_RESET();
    //!< Wait for all data to be received, SYNC with "feram_isp_isr" functions
    while (p_feram_command->running) {
        if (TIMEOUT_EXPIRED(300)) { // after 30 ms reset and restart from queue_read
            assert(false);

            SPI_disableInterrupt(SPIA_BASE, SPI_INT_RXFF);
            CS_HIGH(CS_FERAM);
            return false;
        }

        yield();
    }

    //!< "On the fly" Disable SPI RX Interrupt
    SPI_disableInterrupt(SPIA_BASE, SPI_INT_RXFF);

    //
    // Pull chip select high.
    //
    CS_HIGH(CS_FERAM);

    // manage SPI response
    switch (p_feram_command->command_owner) {
    case FERAM_CAN_OWNER:
        break;
    case FERAM_DSP_OWNER:
        break;
    case FERAM_TEST_OWNER:
        break;
    }

    return false;
}

/**
 * ISR Called upon reception of SPI data from FeRAM chip
 * when FIFO RX contains at least 1 element
 *
 * global p_feram_command contains current FeRAM command
 */
void feram_spi_isr(void) {
    uint16_t data;
    int block_index;
    volatile uint16_t *block_data;

    assert((SPI_getInterruptStatus(SPIA_BASE) & SPI_INT_RXFF_OVERFLOW) == 0);

    if (SPI_getRxFIFOStatus(SPIA_BASE) == SPI_FIFO_RXDEFAULT) return;

    while(SPI_getRxFIFOStatus(SPIA_BASE) != SPI_FIFO_RXEMPTY)  {
        data = SPI_readDataNonBlocking(SPIA_BASE);

        assert(p_feram_command->running);

        block_index = p_feram_command->byteindex / 6;
        block_data = &p_feram_command->data[block_index * 3];

        __byte((int*)p_feram_command->data, p_feram_command->byteindex++) = data & 0xff;

        if (p_feram_command->byteindex >= p_feram_command->write_count + p_feram_command->read_count) {
            p_feram_command->running = false;
        }

        // FeRAM READ is (if owner is CAN) sent back to CANBUS
        // CANBUS need to send data fragmented by blocks (max 6 bytes per block)
        if (/* (p_feram_command->read_count > 0) && */ (p_feram_command->command_owner == FERAM_CAN_OWNER)) {
            // when last byte of a block (6 bytes) is read, or is the last block
            if ((p_feram_command->running == false) || ((p_feram_command->byteindex % 6) == 0)) {
                can_datastore.feram_tester = (struct cantools_feram_tester_t) {
                    .feram_index = block_index,
                    .feram_write_count = 0,
                    .feram_read_count = p_feram_command->running ? 0 : p_feram_command->byteindex==0?6:p_feram_command->byteindex,
                    .feram_data = *(uint64_t*)block_data
                };
                cantools_feram_tester_pack(txMsgData, &can_datastore.feram_tester);
                // CAN_sendMessage(CANA_BASE, CANTOOLS_FERAM_TESTER_TX_MAILBOX, CANTOOLS_FERAM_TESTER_LENGTH, txMsgData);
            }
        }
    }
}

/**
 * callback called upon reception of a can message
 * from HMI with a SPI RX/TX command to be forwarded to SPI FERAM.
 * Result, eventually, will be transmitted back with a can message on the same CANID.
 */
void feram_candata_received(void) {
#ifdef USE_FERAM
    /*
    can_datastore.feram_tester.feram_continuation;
    can_datastore.feram_tester.feram_read_count;
    can_datastore.feram_tester.feram_write_count;
    can_datastore.feram_tester.feram_data;
    */
    struct cantools_feram_tester_t *ft = &can_datastore.feram_tester;

    static volatile feram_command_t command = {0};

    assert(!command.running);
    assert(ft->feram_index == 0);

    if (ft->feram_index == 0) { // first of a block
        command = (feram_command_t){.running=true, .command_owner=FERAM_CAN_OWNER, .byteindex=0, .data={0}, .write_count=ft->feram_write_count, .read_count=ft->feram_read_count};
    }

    // word copy of buffer of feram_data (6 bytes)
    memcpy(
            (void*)&command.data[ft->feram_index*3],    // dest
            1+(uint16_t*)ft,                     // source: feram_data
            ((ft->feram_write_count ? ft->feram_write_count:6) + 1) / 2 // word count (from byte count: 1b,2b->1w 3b,4b->2w, 5b,6b->3w..)
            );

    // write count!=0 means last block, =zero means other blocks follows
    if (ft->feram_write_count != 0) {
        queue_write(&feram_queue, (void*)&command);
    }
#endif
}

#if 0
//
// Function to send RDSR opcode and return the status of the EEPROM
//
bool yield_readStatusRegister(v_uint16_t *p_status_reg)
{
    yieldable;
    //
    // Pull chip select low.
    //
    YIELD_CS_LOW(CS_FERAM);

    //
    // Send RDSR opcode
    //
    spi_transmit(CS_FERAM, RDSR);

    //
    // Send dummy data to receive the status.
    //
    *p_status_reg = spi_transmit(CS_FERAM, 0x00);

    //
    // Pull chip select high.
    //
    CS_HIGH(CS_FERAM);

    //
    // Read the status from the receive buffer
    //
    return false;
}

//
// Function to send the WREN opcode
//
bool enableWrite(bool enable)
{
    yieldable;
    //
    // Pull chip select low.
    //
    YIELD_CS_LOW(CS_FERAM);

    //
    // Send the WREN/WRDI opcode.
    //
    spi_transmit(CS_FERAM, enable ? WREN:WRDI);

    //
    // Pull chip select high.
    //
    CS_HIGH(CS_FERAM);
    return false;
}

//
// Function to write data to the EEPROM
// - address is the byte address of the EEPROM
// - data is a pointer to an array of data being sent
// - length is the number of characters in the array to send
//
bool writeData(uint16_t address, uint16_t * data, uint16_t length)
{
    yieldable;
    uint16_t i;

    //
    // Pull chip select low.
    //
    YIELD_CS_LOW(CS_FERAM);

    //
    // Send the WRITE opcode.
    //
    spi_transmit(CS_FERAM, WRITE);

    //
    // Send the MSB of the address of the EEPROM.
    //
    spi_transmit(CS_FERAM, (address >> 8));

    //
    // Send the LSB of the address to the EEPROM.
    //
    spi_transmit(CS_FERAM, address & 0xFF);

    //
    // Send the data.
    //
    for(i = 0; i < length; i++)
    {
        //
        // Send the data.
        //
        spi_transmit(CS_FERAM, data[i]);
    }

    //
    // Pull chip select high.
    //
    CS_HIGH(CS_FERAM);
    return false;
}

//
// Function to read data from the EEPROM
// - address is the byte address of the EEPROM
// - data is a pointer to an array of data being received
// - length is the number of characters in the array to receive
//
bool readData(uint16_t address, uint16_t * data, uint16_t length)
{
    yieldable;
    uint16_t i;

    YIELD_CS_LOW(CS_FERAM);

    //
    // Send the READ opcode
    //
    spi_transmit(CS_FERAM, READ);

    //
    // Send the MSB of the address of the EEPROM
    //
    spi_transmit(CS_FERAM, (address >> 8));

    //
    // Send the LSB of the address of the EEPROM
    //
    spi_transmit(CS_FERAM, (address & 0xFF));

    //
    // Read the data from the EEPROM
    //
    for(i = 0; i < length; i++)
    {
        //
        // Send dummy data to receive the EEPROM data
        //
        data[i] = spi_transmit(CS_FERAM, 0x00);
    }

    CS_HIGH(CS_FERAM);
    return false;
}
#endif

//
// End of File
//

