//#############################################################################
//
// FILE:   spiadrvfifo.c
//
// TITLE:  SPI Digital with FIFO Interrupts
//
//! \addtogroup periphericals
//! <h1>SPI Digital with FIFO Interrupts</h1>
//!
//! This program uses the SPI module. Both
//! the SPI FIFOs and their interrupts are used.
//!
//! \b External \b Connections \n
//!  - None
//!
//! \b Watch \b Variables \n
//!  - \b sData - Data to send
//!  - \b rData - Received data
//!
//
//#############################################################################

//
// Included Files
//
#include "spiadrv.h"

// #include <setjmp.h>
#include "drv/spiadrv/yield/coroutine.h"

#define _JOIN(A, B, C, D, ...) A ## B ## C ## D ## __VA_ARGS__
#define GPIO_PIN(PIN) _JOIN(GPIO_, PIN, _GPIO, PIN) // GPIO_ ## PIN ## _GPIO ## PIN

//
// Globals
//
//uint16_t sData[4];                 // Send data buffer
//volatile uint16_t sDataCount;                // Send data still to send
//uint16_t rData[4];                 // Receive data buffer
//volatile bool rDataValid;

//
// Function Prototypes
//
static void initSPIFIFO(void);
// __interrupt void spiTxFIFOISR(void);
__interrupt void spiRxFIFOISR(void);

// CHIP SELECT INITIALISATION GPIO
#define INIT_CHIP_SELECT(CS) {\
    GPIO_setPadConfig(CS, GPIO_PIN_TYPE_PULLUP); \
    GPIO_setPinConfig(GPIO_PIN(CS)); \
    GPIO_writePin(CS, 1);  \
    GPIO_setDirectionMode(CS, GPIO_DIR_MODE_OUT); \
}

//
// initGpioSPI
//
static void initGpioSPI(void)
{
    //
    // Initialize GPIOs 8,9,10,11 (16,56,17,11 on LaunchPad)
    // for SPISIMO, SPICLK, SPISOMI, CS respectively
    //
    GPIO_setPadConfig(DEVICE_GPIO_PIN_SPISIMOA, GPIO_PIN_TYPE_PULLUP);
    GPIO_setPinConfig(DEVICE_GPIO_CFG_SPISIMOA);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SPISIMOA, GPIO_QUAL_ASYNC);

    GPIO_setPadConfig(DEVICE_GPIO_PIN_SPICLKA, GPIO_PIN_TYPE_PULLUP);
    GPIO_setPinConfig(DEVICE_GPIO_CFG_SPICLKA);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SPICLKA, GPIO_QUAL_ASYNC);

    GPIO_setPadConfig(DEVICE_GPIO_PIN_SPISOMIA, GPIO_PIN_TYPE_STD);
    GPIO_setPinConfig(DEVICE_GPIO_CFG_SPISOMIA);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SPISOMIA, GPIO_QUAL_ASYNC);

#ifdef USE_SPI_CHIIP_SELECT
    GPIO_setPadConfig(19, GPIO_PIN_TYPE_PULLUP);
    GPIO_setPinConfig(GPIO_19_SPIA_STE);
    GPIO_setDirectionMode(19, GPIO_DIR_MODE_OUT);
#else
    // CHIP SELECT EEPROM FERAM
    INIT_CHIP_SELECT(CS_FERAM);

    // CHIP SELECT RFID MRFC522
    INIT_CHIP_SELECT(CS_RFID);

    // CHIP SELECT EXTERN EEPROM1 1 GB (not mounted)
    INIT_CHIP_SELECT(CS_EEPROM1);

    // CHIP SELECT EXTERN EEPROM2 1 GB (not mounted)
    INIT_CHIP_SELECT(CS_EEPROM2);

#endif

}

//
// Main
//
void initSPI(void)
{
//    uint16_t i;

    initGpioSPI();

    //
    // Interrupts that are used in this example are re-mapped to ISR functions
    // found within this file.
    //
    // Interrupt_register(INT_SPIA_TX, &spiTxFIFOISR);
    Interrupt_register(INT_SPIA_RX, &spiRxFIFOISR);

    //
    // Set up SPI, initializing it for FIFO mode
    //
    initSPIFIFO();

    //
    // Initialize the data buffers
    //
//    for (i = 0; i < sizeof(rData); i++)
//        rData[i] = 0;
//
//    for (i = 0; i < sizeof(sData); i++)
//        sData[i] = 0;
//
//    sDataCount = 0;

    //
    // Enable interrupts required for this example
    //
//    Interrupt_enable(INT_SPIA_TX);
    Interrupt_enable(INT_SPIA_RX);

}

//
// Function to configure SPI A in FIFO mode.
//
static void initSPIFIFO()
{
    //
    // Must put SPI into reset before configuring it
    //
    SPI_disableModule(SPIA_BASE);

    //
    // SPI configuration. Use a 500kHz SPICLK and 8-bit word size.
    //
    SPI_setConfig(SPIA_BASE, DEVICE_LSPCLK_FREQ, SPI_PROT_POL1PHA0,
                  SPI_MODE_MASTER, 2'000'000, 8);
    // SPI_enableLoopback(SPIA_BASE);
    SPI_setEmulationMode(SPIA_BASE, SPI_EMULATION_FREE_RUN); // SPI_EMULATION_STOP_AFTER_TRANSMIT);

    //
    // SPI delay feature
    //
    SPI_setTxFifoTransmitDelay(SPIA_BASE, 1); // 4 bit delay in between transmissions

    //
    // FIFO and interrupt configuration
    //
    SPI_enableFIFO(SPIA_BASE);
    SPI_clearInterruptStatus(SPIA_BASE, SPI_INT_RXFF | SPI_INT_TXFF | SPI_INT_RX_OVERRUN | SPI_INT_RXFF_OVERFLOW);
    /**
     *  SPI_FIFO_TX1: 1h (R/W) = A TX FIFO interrupt request is generated when there is
     *    1 word or no words remaining in the TX buffer
     *  SPI_FIFO_RX1: 1h (R/W) = A RX FIFO interrupt request is generated when there
     *    are 1 or more words in the RX buffer
     */
    SPI_setFIFOInterruptLevel(SPIA_BASE, SPI_FIFO_TXFULL, SPI_FIFO_RX1);
//    SPI_enableInterrupt(SPIA_BASE, SPI_INT_RXFF); //  | SPI_INT_TXFF);

    //
    // Configuration complete. Enable the module.
    //
    SPI_enableModule(SPIA_BASE);
}

/**
 * spi_push
 * \brief FIFO functions push
 *
 * sData[10] - Send data buffer
 * sDataCount - Send data still to send
 *
 * @return -1 if busy, 0 otherwise
 */

uint16_t spi_transmit(uint16_t chipselect, const uint16_t data)
{
    uint16_t ret=0;
    ASSERT((data&0xFF00) == 0);
    SPI_writeDataBlockingFIFO(SPIA_BASE, data << 8);

//    while(SPI_getTxFIFOStatus(base) != SPI_FIFO_TXEMPTY);
//    while(SPI_getRxFIFOStatus(SPIA_BASE) != SPI_FIFO_RXEMPTY)

    // asm(" RPT #28 || NOP");
    // while(SPI_getTxFIFOStatus(SPIA_BASE) != SPI_FIFO_TXEMPTY);

    asm(" RPT #8 || NOP");
    ret = SPI_readDataBlockingFIFO(SPIA_BASE);

    return ret;
}

uint16_t spi_transmit_array(uint16_t chipselect, const uint16_t *data, uint16_t count)
{
    int i;
    for (i=0; i<count; i++) {
        SPI_writeDataBlockingFIFO(SPIA_BASE, data[i] << 8);
        // SPI_readDataNonBlocking(SPIA_BASE);
    }

    SPI_readDataBlockingFIFO(SPIA_BASE);
    // while(SPI_getTxFIFOStatus(SPIA_BASE) != SPI_FIFO_TXEMPTY);
    while(SPI_getRxFIFOStatus(SPIA_BASE) != SPI_FIFO_RXEMPTY)
        SPI_readDataBlockingFIFO(SPIA_BASE);
    return 0;
}

//int spi_send(const uint16_t *data, int count)
//{
//    int i;
//
//    if (SPI_isBusy(SPIA_BASE)) return -1;
//
//    ASSERT(0 < count < 5);
//
//    sDataCount = count;
//
//    SPI_enableInterrupt(SPIA_BASE, 0); // disable interrupt
//    SPI_setFIFOInterruptLevel(SPIA_BASE, SPI_FIFO_TXFULL, /* SPI_FIFO_RX<n> */ (SPI_RxFIFOLevel)sDataCount);
//    SPI_enableInterrupt(SPIA_BASE, SPI_INT_RXFF);
//
//    for (i = 0; i < sDataCount; i++)
//        SPI_writeDataNonBlocking(SPIA_BASE, data[i]);
//
//    return 0;
//}

///**
// * spi_receive
// * \brief SPI POP data from spi buffer
// *
// * rData[10] - Receive data buffer
// * rDataCount - Receive data reference index inside buffer
// *
// */
//int spi_receive(uint16_t *data)
//{
//    if (rDataValid==false)
//        return -1;
//
//    memcpy(data, rData, sDataCount);
//    rDataValid=false;
//    return 0;
//}

//
// SPI A Receive FIFO ISR (FIFO is a 4-word buffer FIFO)
//
__interrupt void spiRxFIFOISR(void)
{
    void feram_spi_isr(void);
    if (GPIO_readPin(CS_FERAM) == 0) {

        //
        // Read data
        //
        // SPI_readDataNonBlocking(SPIA_BASE);
        feram_spi_isr();
    }

    //
    // Clear interrupt flag and issue ACK
    //
    SPI_clearInterruptStatus(SPIA_BASE, SPI_INT_RXFF | SPI_INT_RX_OVERRUN | SPI_INT_RXFF_OVERFLOW);
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP6);
}

#if 0
//
// SPI A Transmit FIFO ISR (FIFO is a 4-word buffer FIFO)
//
__interrupt void spiTxFIFOISR(void)
{
    //
    // Send data
    //
    /////SPI_writeDataNonBlocking(SPIA_BASE, sData);

    sDataCount--;

    //
    // Clear interrupt flag and issue ACK
    //
    SPI_clearInterruptStatus(SPIA_BASE, SPI_INT_TXFF);
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP6);
}
#endif
