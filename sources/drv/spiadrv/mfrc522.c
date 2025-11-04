/*
 * mfrc522.c
 * 
 * Copyright 2013 Shimon <shimon@monistit.com>
 * 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston,
 * MA 02110-1301, USA.
 * 
 * 
 */
#include "mfrc522.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h> // ltoa

#include "portdrv.h"
#include "spiadrv.h"
#include "yield/coroutine.h"
#include "yield/yieldable_mifare_mfrc522.h"
#include "yield/yield_mfrc522.h"
#include "bsw/Configuration/rfid_configuration.h"
#include "bsw/errors/interface.h"
#include "bsw/Configuration/configuration.h"
#include "drv/spiadrv/mfrc522.h"
#include "drv/candrv/cantools.h"
#include "bsw/main/task.h"

//#define PREFIX_RFID_CARD_NAME "rfid-"

static volatile bool rfid_authenticated = false;

static volatile bool LOCAL_rfid_authenticated = false;

static volatile swipe_status_t swiping_new_rfid_card = SWIPE_STOPPED_LAST_OK;
static bool force_rfid_reader_enabled = true;
//volatile uint16_t timerToRfidPoll;                      //! timer [ms] per on/off antenna RFID
//uint16_t serial_out[4];

/**
 * @brief   for debugging purposes, HMI feature to force RFID inserted
 */
void debug_force_rfid_authenticated(void *uid_copy)
{
    if (uid_copy == NULL) {
        // use rfid user "nobody"
        // uid=(Uid){.size=4, .uidbyte={0x9A,0xAE,0xE8,0x80}, .sak=0x7f };
    } else {
        uid = *(Uid*)uid_copy;
    }
    rfid_authenticated = true;
}

/**
 * @brief  start a registration of a new RFID card,
 *         user is asked to swipe the card in <timeout> seconds.
 */
bool start_swipe_new_card()
{
    extern bool pwm_is_waiting_rfid_card(); // hack: don't want to mess with include
    if ((!rfid_authenticated) && pwm_is_waiting_rfid_card())
    {
        swiping_new_rfid_card = SWIPE_IS_RUNNING; // 1: swipe running
        return true;
    }
    return false;
}

///**
// * @brief  change the name of the rfid card identified by uidbyte
// * @return  true if name is available
// *          false if uidbyte not found or name is already taken
// */
//bool change_name_rfid_card(uint16_t *uidbyte, char *newname) {
//    // ciao
//    return true;
//}

void stop_swipe_new_card()
{
    swiping_new_rfid_card = SWIPE_STOPPED_LAST_OK; // swipe stopped
}




#ifdef UID_DATABASE_ON_MICROCHIP

/*
 * ottobre 2023 - richiesta di avere la possibilita di spostare il database delle carte valide/invalide sulla microchip
 * per non cambiare completamente il codice, mandiamo l'uid alla microchip ogni volta che una carta viene letta (se da
 * configurazione è abilitata questa feature), e prendiamo il riconoscimento o meno dell'uid da canbus invece che
 * confrontando il valore letto con il "database" interno
 *
 * */
void card_is_invalid()
{
    swiping_new_rfid_card = SWIPE_INVALID_CARD; // swipe stopped
}
#endif

swipe_status_t get_rfid_card_swipe_status()
{
    return swiping_new_rfid_card;
}

void print_uuid()
{
    // ok ho il codice correttamente letto in uid
    int i;
    debug_printf("UUID=");
    for (i = 0; i < uid.size; i++)
        debug_printf("%02X", uid.uidbyte[i]);debug_printf("\n");
}

/**
 * this is a coroutine
 *
 * @return
 *  true: coroutine not yet finished
 *  false: coroutine finished with a valid rfid card
 */
volatile unsigned long rfid_lazytimer;
volatile unsigned long rfid_lazytimer_const = 200;

#define yield_const_timers
static int yield_rfid_fixed_waitstates[4] = { 0, 0, 0, 0 };
void init_timers()
{

//new values
#define MID_YLDTM 10
#define SHORT_YLDTM 1

    yield_rfid_fixed_waitstates[0] = SHORT_YLDTM; // pre - reset
    yield_rfid_fixed_waitstates[1] = SHORT_YLDTM; // post - reset
    yield_rfid_fixed_waitstates[2] = SHORT_YLDTM; // post - init
    yield_rfid_fixed_waitstates[3] = MID_YLDTM; // end-of-cycle

}



static bool yield_read_rfid()
{
    if (yield_rfid_fixed_waitstates[0] == 0)
        init_timers();
    yieldable;

    static v_uint16_t irqmask;
    static volatile StatusCode ret;

    irqmask = 0;
    ret = STATUS_OK;
    if (rfid_lazytimer <= task_counter)
    {

        // OCPP: richiede che il lettore rfid sia sempre on,
        // per prova forzo il passaggio del codice dall'if come se
        // non avesse carte n memoria e dovesse provare a rileggerle...

#ifdef RFID_ALWAYS_ON
        LOCAL_rfid_authenticated = false;
#else
        LOCAL_rfid_authenticated = rfid_authenticated;
#endif

        if (!LOCAL_rfid_authenticated)
        {

            GPIO_writePin(GPIO_RFID_RESET, 0); // KEEP HW RESET RFID

            yield_wait_ms(yield_rfid_fixed_waitstates[0]);

            GPIO_writePin(GPIO_RFID_RESET, 1); // RELEASE HW RESET RFID

            yield_wait_ms(yield_rfid_fixed_waitstates[1]);

            while (yield_PCD_Init())
            {
                yield();
            }
            yield_wait_ms(yield_rfid_fixed_waitstates[2]);
        }

        if (LOCAL_rfid_authenticated)
        {

            while (yield_PCD_AntennaOff())
            { // Disable the antenna driver pins TX1 and TX2 (they were disabled by the reset)
                yield();
            }
            return false;
        }

        do
        {
            while (yield_PICC_IsNewCardPresent(true /* use pin irq */, &ret))
            {
                yield();
            }
        }
        while (ret == STATUS_TIMEOUT);

        if (ret == STATUS_OK || ret == STATUS_COLLISION)
        {
            while (yield_PICC_ReadCardSerial(true, &ret))
            {
                yield();
            }
            if (ret == STATUS_OK)
            {
                print_uuid();
                while (yield_PCD_AntennaOff())
                { //Disable the antenna driver pins TX1 and TX2 (they were disabled by the reset)
                    yield();
                }

            }
            else if (ret == STATUS_TIMEOUT)
            {   //post timeout off antenna and wait for reset
                while (yield_PCD_AntennaOff())
                { //Disable the antenna driver pins TX1 and TX2 (they were disabled by the reset)
                    yield();
                }
                rfid_lazytimer = (unsigned long) ((unsigned long) task_counter
                        + (unsigned long) rfid_lazytimer_const);

                //   yield_wait_ms(500);
            }
        }
        else
        {
            emit_error(ERROR_RFID, ret);
        }
    }
    yield_wait_ms(yield_rfid_fixed_waitstates[3]);

    return false;
}

//  GIULIO:
//static bool yield_read_rfid()
//{
//    if (yield_rfid_fixed_waitstates[0] == 0)
//        init_timers();
//    yieldable;
//
//    static v_uint16_t irqmask;
//    static volatile StatusCode ret;
//
//    irqmask = 0;
//    ret = STATUS_OK;
//    if (rfid_lazytimer <= task_counter)
//    {
//        if (!rfid_authenticated)
//        {
//
//            GPIO_writePin(GPIO_RFID_RESET, 0); // KEEP HW RESET RFID
//
//            yield_wait_ms(yield_rfid_fixed_waitstates[0]);
//
//            GPIO_writePin(GPIO_RFID_RESET, 1); // RELEASE HW RESET RFID
//
//            yield_wait_ms(yield_rfid_fixed_waitstates[1]);
//
//            while (yield_PCD_Init())
//            {
//                yield();
//            }
//            yield_wait_ms(yield_rfid_fixed_waitstates[2]);
//        }
//
//        if (rfid_authenticated)
//        {
//
//            while (yield_PCD_AntennaOff())
//            { // Disable the antenna driver pins TX1 and TX2 (they were disabled by the reset)
//                yield();
//            }
//            return false;
//        }
//
//        do
//        {
//            while (yield_PICC_IsNewCardPresent(true /* use pin irq */, &ret))
//            {
//                yield();
//            }
//        }
//        while (ret == STATUS_TIMEOUT);
//
//        if (ret == STATUS_OK || ret == STATUS_COLLISION)
//        {
//            while (yield_PICC_ReadCardSerial(true, &ret))
//            {
//                yield();
//            }
//            if (ret == STATUS_OK)
//            {
//                print_uuid();
//                while (yield_PCD_AntennaOff())
//                { //Disable the antenna driver pins TX1 and TX2 (they were disabled by the reset)
//                    yield();
//                }
//
//            }
//            else if (ret == STATUS_TIMEOUT)
//            {   //post timeout off antenna and wait for reset
//                while (yield_PCD_AntennaOff())
//                { //Disable the antenna driver pins TX1 and TX2 (they were disabled by the reset)
//                    yield();
//                }
//                rfid_lazytimer = (unsigned long) ((unsigned long) task_counter
//                        + (unsigned long) rfid_lazytimer_const);
//
//                //   yield_wait_ms(500);
//            }
//        }
//        else
//        {
//            emit_error(ERROR_RFID, ret);
//        }
//    }
//    yield_wait_ms(yield_rfid_fixed_waitstates[3]);
//
//    return false;
//}

void logout_and_start_scanning_new_rfid()
{
    //!< remove last rfid card
    uid = (Uid ) { .size = 0, .uidbyte = { 0 }, .sak = 0x7f };

    rfid_authenticated = false;
}

bool valid_rfid_read()
{
    return rfid_authenticated;
    // return conf_rfid_is_enabled(&uid);
}

/**
 * enable/disable RFID card reader
 *
 * when disabled RFID behave as card would be always valid
 * when enabled RFID behave normally reading RFID swipe
 */
void enable_rfid_reader(bool enable)
{
    force_rfid_reader_enabled = enable;
}

bool get_enable_rfid_reader()
{
    return force_rfid_reader_enabled;
}

/**
 * read the RFID card task
 *
 *  if successfully read of a new card is done during swiping_new_rfid_card
 *  then returns the new RFID code.
 */
Uid* task_read_rfid()
{
    Uid* ret = NULL;
    if (!force_rfid_reader_enabled)
    {
        uid.sak = 0x88; // mark as always valid
        rfid_authenticated = true;
        return NULL;
    }

    // poll rfid card only (return false when new card is read)
    if (!yield_read_rfid())
    { //!< managemenet of RFID
        PICC_Type card_type = PICC_GetType(uid.sak);

        // rfid succesfull read
        if ((card_type != PICC_TYPE_UNKNOWN)
                && (card_type != PICC_TYPE_NOT_COMPLETE))
        {
            if ((swiping_new_rfid_card == SWIPE_IS_RUNNING)     // SWIPE_IS_RUNNING è uno "stato" in cui il DSP viene mandato per leggere carte da aggiungere al database
                    || (conf.board_initial_collaudo))
            { // running
                bool ok = conf_rfid_add(&uid);
                if (ok)
                {
                    swiping_new_rfid_card = SWIPE_STOPPED_LAST_OK; // stop swipe with success
                    ret = &uid; // return newly swiped card, caller should send it to MC via serial line

                }
                else
                {
                    swiping_new_rfid_card = SWIPE_STOPPED_LAST_FAIL; // stop swipe with error
                }
                uid.sak = 0x7F; // reset sak so card_type will be evaluated only when another card will be inserted
            }
            else
            {


#ifdef UID_DATABASE_ON_MICROCHIP
                if (conf.get_uidenable_from_master){

                    ret = &uid;     // send uid to Master for identification
                    uid.sak = 0x7F;
                }
                else if (conf_rfid_is_enabled(&uid))
#else
                if (conf_rfid_is_enabled(&uid))
#endif
                {
                    // proceed only if card type has been accepted (only one..)
                    // uid = (Uid) { .size=0, .uidbyte=0, uid.sak=0 }; // reset uid rfid
                    // led_set_color(LED_BLUE, 1.5, /* blink_duration [ms] */ 2000); // blink blue for 2 seconds
                    // state_new = PWM_A1;
                    rfid_authenticated = true;
                    uid.sak = 0x7F; // reset sak so card_type will be evaluated only when another card will be inserted
                }
                else
                {
                    swiping_new_rfid_card = SWIPE_INVALID_CARD;
                    uid.sak = 0x7F; // reset sak so card_type will be evaluated only when another card will be inserted
                }
            }
        }
    }

    return ret;
}

#ifdef USE_INTERRUPT
__interrupt void gpio_rfid_InterruptHandler(void)
{
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
    card_present = true;
}
#endif

// RFID PIN GPIO INITIALISATION
void mfrc522_gpio_init()
{
    GPIO_setPadConfig(GPIO_RFID_RESET, GPIO_PIN_TYPE_PULLUP);
    GPIO_setPinConfig(GPIO_PIN(GPIO_RFID_RESET));
    GPIO_writePin(GPIO_RFID_RESET, 1); // KEEP HW RESET RFID
    GPIO_setDirectionMode(GPIO_RFID_RESET, GPIO_DIR_MODE_OUT);

    GPIO_setPadConfig(GPIO_RFID_IRQ, GPIO_PIN_TYPE_STD);
    GPIO_setPinConfig(GPIO_PIN(GPIO_RFID_IRQ));
    GPIO_setDirectionMode(GPIO_RFID_IRQ, GPIO_DIR_MODE_IN);

#ifdef USE_INTERRUPT
    GPIO_setInterruptPin(GPIO_RFID_IRQ, GPIO_INT_XINT1);
    GPIO_setInterruptType(GPIO_INT_XINT1, GPIO_INT_TYPE_RISING_EDGE);

    Interrupt_enable(INT_XINT1);
    GPIO_enableInterrupt(GPIO_INT_XINT1);
    Interrupt_register(INT_XINT1, &gpio_rfid_InterruptHandler);
#endif
}

#if 0
void mfrc522_reset()
{
//    SPI_disableModule(SPIA_BASE);
//    SPI_enableModule(SPIA_BASE);
    SPI_resetTxFIFO(SPIA_BASE);
    SPI_resetRxFIFO(SPIA_BASE);
    SPI_clearInterruptStatus(
            SPIA_BASE,
            SPI_INT_RX_OVERRUN | SPI_INT_RX_DATA_TX_EMPTY | SPI_INT_RXFF
            | SPI_INT_TXFF | SPI_INT_RXFF_OVERFLOW);
}

void mfrc522_write(uint8_t reg, uint8_t data)
{
    ENABLE_CHIP();
    spi_transmit(CS_RFID, reg & 0x7E);
    spi_transmit(CS_RFID, data);
    //debug_printf("write reg-%x <= %x\n", reg, data);
    DISABLE_CHIP();
    DELAY_US(1L);
}

// Write sendData to the FIFO
void mfrc522_write_buff(uint8_t reg, int count, uint8_t *data)
{
    ENABLE_CHIP();
    spi_transmit(CS_RFID, reg & 0x7E);
#if 1
    int i;
    for (i = 0; i < count; i++)
    {
        spi_transmit(CS_RFID, data[i]);
    }
    //debug_printf("write reg-%x <= %x\n", reg, data);
#else
    spi_transmit_array(CS_RFID, data, count);
#endif
    DISABLE_CHIP();
    DELAY_US(1L);
}

uint8_t mfrc522_read(uint8_t reg)
{
    volatile uint8_t data;
    ENABLE_CHIP();
    spi_transmit(CS_RFID, (reg & 0x7E) | 0x80);
    data = spi_transmit(CS_RFID, 0x00);
    DISABLE_CHIP();
    DELAY_US(1L);
    //debug_printf("read reg-%x => %x\n", reg, data);
    return data;
}

void mfrc522_read_buff(uint8_t reg, uint8_t count, uint8_t *data,
        uint8_t rxAlign)
{
    uint8_t index = 0;
    ENABLE_CHIP();
    count--;                        // One read is performed outside of the loop
    spi_transmit(CS_RFID, reg | 0x80);// Tell MFRC522 which address we want to read
    if (rxAlign)
    {      // Only update bit positions rxAlign..7 in values[0]
           // Create bit mask for bit positions rxAlign..7
        uint8_t mask = (0xFF << rxAlign) & 0xFF;
           // Read value and tell that we want to read the same address again.
        uint8_t value = spi_transmit(CS_RFID, reg | 0x80);
           // Apply mask to both current value of values[0] and the new data in value.
        data[0] = (data[0] & ~mask) | (value & mask);
        index++;
    }
    while (index < count)
    {
        data[index] = spi_transmit(CS_RFID, reg | 0x80); // Read value and tell that we want to read the same address again.
        index++;
    }
    data[index] = spi_transmit(CS_RFID, 0); // Read the final byte. Send 0 to stop reading.
    DISABLE_CHIP();
    DELAY_US(1L);
}
#endif
