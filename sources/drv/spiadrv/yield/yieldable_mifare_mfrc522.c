/*
 * MFRC522.cpp - Library to use ARDUINO RFID MODULE KIT 13.56 MHZ WITH TAGS SPI W AND R BY COOQROBOT.
 * NOTE: Please also check the comments in MFRC522.h - they provide useful hints and background information.
 * Released into the public domain.
 */

#include "yieldable_mifare_mfrc522.h"

#include <string.h>

#include "driverlib.h" // for ASSERT
#include "yield_mfrc522.h"
#include "coroutine.h"
#include "bsw/errors/interface.h"



uint32_t READ_SAME_CARD_timer = 0;



#pragma diag_suppress 1416 // unconditional break statement
#pragma diag_suppress 179

#define RFID_TIMEOUT_PERIOD 50 //!< rfid timeout period [msec]
#define _MIFARE_CLOCK 40 //!< 40khz clock MIFARE [khz]
#define _CONVERT_TRELOAD(period) (period * _MIFARE_CLOCK)
#define _CONVERT_TRELOAD_H(period) (_CONVERT_TRELOAD(period) >> 8)
#define _CONVERT_TRELOAD_L(period) (_CONVERT_TRELOAD(period) & 0xFF)

Uid uid={.size=0, .uidbyte={0}, .sak=0x7f };

v_bool yield_PCD_SoftPowerDown();
v_bool yield_PCD_SoftPowerUp();

/////////////////////////////////////////////////////////////////////////////////////
// Basic interface functions for communicating with the MFRC522
/////////////////////////////////////////////////////////////////////////////////////

/**
 * Sets the bits given in mask in register reg.
 */
v_bool yield_PCD_SetRegisterBitMask(volatile PCD_Register reg,///< The register to update. One of the PCD_Register enums.
        v_uint16_t mask			///< The bits to set.
        )
{
    yieldable;

    static v_uint16_t tmp;

    tmp = 0;
    yield_mfrc522_read(reg, &tmp);
    yield_mfrc522_write(reg, tmp | mask);			// set bit mask
    return false;
} // End PCD_SetRegisterBitMask()

///**
// * Clears the bits given in mask from register reg.
// */
v_bool yield_PCD_ClearRegisterBitMask(volatile PCD_Register reg,	///< The register to update. One of the PCD_Register enums.
        v_uint16_t mask			///< The bits to clear.
        )
{
    yieldable;

    static v_uint16_t tmp;

    yield_mfrc522_read(reg, &tmp);
    yield_mfrc522_write(reg, tmp & (~mask));		// clear bit mask

    return false;
} // End PCD_ClearRegisterBitMask()

/**
 * Use the CRC coprocessor in the MFRC522 to calculate a CRC_A.
 *
 * @return STATUS_OK on success, STATUS_??? otherwise.
 */
v_bool yield_PCD_CalculateCRC(v_uint16_t *data,	///< In: Pointer to the data to transfer to the FIFO for CRC calculation.
        v_uint16_t length,	///< In: The number of bytes to transfer.
        v_uint16_t *result,   ///< Out: Pointer to result buffer. Result is written to result[0..1], low v_uint16_t first.
        volatile StatusCode *ret
        )
{
    yieldable;

    static v_uint16_t i;
    yield_mfrc522_write(CommandReg, PCD_Idle);		// Stop any active command.
    yield_mfrc522_write(DivIrqReg, 0x04);	// Clear the CRCIRq interrupt request bit
    yield_mfrc522_write(FIFOLevelReg, 0x80);	// FlushBuffer = 1, FIFO initialization

    yield_mfrc522_write_buff(FIFODataReg, length, data);	// Write data to the FIFO

    yield_mfrc522_write(CommandReg, PCD_CalcCRC);		// Start the calculation

    // Wait for the CRC calculation to complete. Each iteration of the while-loop takes 17.73μs.
    // TODO check/modify for other architectures than Arduino Uno 16bit

    // Wait for the CRC calculation to complete. Each iteration of the while-loop takes 17.73us.
    for (i = 5000; i > 0; i--)
    {
        // DivIrqReg[7..0] bits are: Set2 reserved reserved MfinActIRq reserved CRCIRq reserved reserved
        v_uint16_t n=0;
        yield_mfrc522_read(DivIrqReg, &n);
        if (n & 0x04)
        {									// CRCIRq bit set - calculation done
            yield_mfrc522_write(CommandReg, PCD_Idle);// Stop calculating CRC for new content in the FIFO.
            // Transfer the result from the registers to the result buffer
            yield_mfrc522_read(CRCResultRegL, &result[0]);
            yield_mfrc522_read(CRCResultRegH, & result[1]);
            *ret = STATUS_OK;
            return false;
        }
    }
    // 89ms passed and nothing happend. Communication with the MFRC522 might be down.
    *ret = STATUS_TIMEOUT;
    return false;
} // End PCD_CalculateCRC()

/////////////////////////////////////////////////////////////////////////////////////
// Functions for manipulating the MFRC522
/////////////////////////////////////////////////////////////////////////////////////
/**
 * Initializes the MFRC522 chip.
 */
v_bool yield_PCD_Init()
{
    yieldable;

    // PCD_Reset();
    // Reset baud rates
    yield_mfrc522_write(TxModeReg, 0x00);
    yield_mfrc522_write(RxModeReg, 0x00);
    // Reset ModWidthReg
    yield_mfrc522_write(ModWidthReg, 0x26);

    // When communicating with a PICC we need a timeout if something goes wrong.
    // f_timer = 13.56 MHz / (2*TPreScaler+1) where TPreScaler = [TPrescaler_Hi:TPrescaler_Lo].
    // TPrescaler_Hi are the four low bits in TModeReg. TPrescaler_Lo is TPrescalerReg.
    yield_mfrc522_write(TModeReg, 0x80);// TAuto=1; timer starts automatically at the end of the transmission in all communication modes at all speeds
    yield_mfrc522_write(TPrescalerReg, 0xA9);   // TPreScaler = TModeReg[3..0]:TPrescalerReg, ie 0x0A9 = 169 => f_timer=40kHz, ie a timer period of 25μs.
    // yield_mfrc522_write(TReloadRegH, 0x03); // Reload timer with 0x3E8 = 1000, ie 25ms before timeout.
    // yield_mfrc522_write(TReloadRegL, 0xE8);
//    yield_mfrc522_write(TReloadRegH, 0x9c); // Reload timer with 0x9c40 = 40000, ie 1s before timeout.
//    yield_mfrc522_write(TReloadRegL, 0x40);

    yield_mfrc522_write(TReloadRegH, _CONVERT_TRELOAD_H(RFID_TIMEOUT_PERIOD));  //!< configure timeout prescaler every # seconds
    yield_mfrc522_write(TReloadRegL, _CONVERT_TRELOAD_L(RFID_TIMEOUT_PERIOD));

    yield_mfrc522_write(TxASKReg, 0x40);// Default 0x00. Force a 100 % ASK modulation independent of the ModGsPReg register setting
    yield_mfrc522_write(ModeReg, 0x3D);// Default 0x3F. Set the preset value for the CRC coprocessor for the CalcCRC command to 0x6363 (ISO 14443-3 part 6.2.4)

    /* ENABLE PIN IRQ */
    yield_mfrc522_write(ComIrqReg, 0x80); // Clear all seven interrupt request bits + Set1 acknowledge
    yield_mfrc522_write(ComIrqReg, 0x7f); // Clear all seven interrupt request bits + Set1 acknowledge

    yield_mfrc522_write(ComIEnReg, /* RXIRQ */ 0x00); // ComIrqReg[7..0] bits are: Set1 TxIRq [RxIRq] IdleIRq | HiAlertIRq LoAlertIRq ErrIRq [TimerIRq]
    yield_mfrc522_write(DivIEnReg, 0x80); /* IRQPushPull res6 res5 MfinActIEn | res3 CRCIEn res1 res */
    yield_mfrc522_write(ComIEnReg, /* RXIRQ */ 0x21); // ComIrqReg[7..0] bits are: Set1 TxIRq [RxIRq] IdleIRq | HiAlertIRq LoAlertIRq ErrIRq [TimerIRq]

    while (yield_PCD_AntennaOn()) { // Enable the antenna driver pins TX1 and TX2 (they were disabled by the reset)
        yield();
    }

    return false;
} // End PCD_Init()

/**
 * Performs a soft reset on the MFRC522 chip and waits for it to be ready again.
 */
v_bool yield_PCD_Reset()
{
    yieldable;

    yield_mfrc522_write(CommandReg, PCD_SoftReset);	// Issue the SoftReset command.
    // The datasheet does not mention how long the SoftRest command takes to complete.
    // But the MFRC522 might have been in soft power-down mode (triggered by bit 4 of CommandReg)
    // Section 8.8.2 in the datasheet says the oscillator start-up time is the start up time of the crystal + 37,74μs. Let us be generous: 50ms.
    static v_uint8_t count;

    count = 0;
    // Wait for the PowerDown bit in CommandReg to be cleared (max 3x50ms)
    // yield_DELAY_US(500L);
    yield(); // corrisponde a 1 msec (chiamato in catena da ciclo task 1ms)
    static v_uint16_t ret;
    do {
        yield_mfrc522_read(CommandReg, &ret);
    } while ((ret & (1 << 4)) && (++count) < 3);

    return false;
} // End PCD_Reset()

/**
 * Turns the antenna on by enabling pins TX1 and TX2.
 * After a reset these pins are disabled.
 */
v_bool yield_PCD_AntennaOn()
{
    yieldable;

    static v_uint16_t value;

    value = 0;
    yield_mfrc522_read(TxControlReg, &value);
    if ((value & 0x03) != 0x03)
    {
        yield_mfrc522_write(TxControlReg, value | 0x03);
    }
    return false;
} // End PCD_AntennaOn()

/**
 * Turns the antenna off by disabling pins TX1 and TX2.
 */
v_bool yield_PCD_AntennaOff()
{
    yieldable;

    while (yield_PCD_ClearRegisterBitMask(TxControlReg, 0x03)) {
        yield();
    }
    return false;
} // End PCD_AntennaOff()

/**
 * Get the current MFRC522 Receiver Gain (RxGain[2:0]) value.
 * See 9.3.3.6 / table 98 in http://www.nxp.com/documents/data_sheet/MFRC522.pdf
 * NOTE: Return value scrubbed with (0x07<<4)=01110000b as RCFfgReg may use reserved bits.
 *
 * @return Value of the RxGain, scrubbed to the 3 bits used.
 */
v_bool yield_PCD_GetAntennaGain(v_uint16_t *gain)
{
    yieldable;
    yield_mfrc522_read(RFCfgReg, gain);
    *gain &= 0x07 << 4;
    return false;
} // End PCD_GetAntennaGain()

/**
 * Set the MFRC522 Receiver Gain (RxGain) to value specified by given mask.
 * See 9.3.3.6 / table 98 in http://www.nxp.com/documents/data_sheet/MFRC522.pdf
 * NOTE: Given mask is scrubbed with (0x07<<4)=01110000b as RCFfgReg may use reserved bits.
 */
v_bool yield_PCD_SetAntennaGain(v_uint16_t mask)
{
    yieldable;

    static v_uint16_t gain;

    gain = 0;

    while (yield_PCD_GetAntennaGain(&gain)) {
        yield();
    }
    if (gain != mask)
    {						// only bother if there is a change
        while (yield_PCD_ClearRegisterBitMask(RFCfgReg, (0x07 << 4))) { // clear needed to allow 000 pattern
            yield();
        }
        while (yield_PCD_SetRegisterBitMask(RFCfgReg, mask & (0x07 << 4))) { // only set RxGain[2:0] bits
            yield();
        }
    }
    return false;
} // End PCD_SetAntennaGain()

/////////////////////////////////////////////////////////////////////////////////////
// Power control
/////////////////////////////////////////////////////////////////////////////////////

//IMPORTANT NOTE!!!!
//Calling any other function that uses CommandReg will disable soft power down mode !!!
//For more details about power control, refer to the datasheet - page 33 (8.6)

v_bool yield_PCD_SoftPowerDown()
{ //Note : Only soft power down mode is available throught software
    yieldable;
    static v_uint16_t val;
    val = 0;
    yield_mfrc522_read(CommandReg, &val); // Read state of the command register
    val |= (1 << 4); // set PowerDown bit ( bit 4 ) to 1
    yield_mfrc522_write(CommandReg, val); //write new value to the command register
    return false;
}

#define millis() 100 // TODO: ?

v_bool yield_PCD_SoftPowerUp()
{
    yieldable;
    static v_uint16_t val;

    val = 0;
    yield_mfrc522_read(CommandReg, &val); // Read state of the command register
    val &= ~(1 << 4); // set PowerDown bit ( bit 4 ) to 0
    yield_mfrc522_write(CommandReg, val); //write new value to the command register
    // wait until PowerDown bit is cleared (this indicates end of wake up procedure)

    static const uint32_t timeout = (uint32_t) millis() + 500;	// create timer for timeout (just in case)

    while (millis() <= timeout)
    { // set timeout to 500 ms
        yield_mfrc522_read(CommandReg, &val); // Read state of the command register
        if (!(val & (1 << 4)))
        { // if powerdown bit is 0
            break; // wake up procedure is finished
        }
    }
    return false;
}

/////////////////////////////////////////////////////////////////////////////////////
// Functions for communicating with PICCs
/////////////////////////////////////////////////////////////////////////////////////

/**
 * Executes the Transceive command.
 * CRC validation can only be done if backData and backLen are specified.
 *
 * @return STATUS_OK on success, STATUS_??? otherwise.
 */
v_bool yield_PCD_TransceiveData(v_uint16_t *sendData,///< Pointer to the data to transfer to the FIFO.
        v_uint16_t sendLen,		///< Number of bytes to transfer to the FIFO.
        v_uint16_t *backData,	///< nullptr or pointer to buffer if data should be read back after executing the command.
        v_uint16_t *backLen,///< In: Max number of bytes to write to *backData. Out: The number of bytes returned.
        v_uint16_t *validBits,///< In/Out: The number of valid bits in the last v_uint16_t. 0 for 8 valid bits. Default nullptr.
        v_uint16_t rxAlign,///< In: Defines the bit position in backData[0] for the first bit received. Default 0.
        v_bool checkCRC,///< In: True => The last two bytes of the response is assumed to be a CRC_A that must be validated.
        v_bool use_pin_irq,
        volatile StatusCode *ret
        )
{
    yieldable;
    static const v_uint16_t waitIRq = 0x30;       // RxIRq and IdleIRq

    while (yield_PCD_CommunicateWithPICC(PCD_Transceive, waitIRq, sendData, sendLen,
                                   backData, backLen, validBits, rxAlign,
                                   checkCRC, use_pin_irq, ret)) {
        yield();
    }
    return false;
} // End PCD_TransceiveData()

/**
 * Transfers data to the MFRC522 FIFO, executes a command, waits for completion and transfers data back from the FIFO.
 * CRC validation can only be done if backData and backLen are specified.
 *
 * @return STATUS_OK on success, STATUS_??? otherwise.
 */
v_bool yield_PCD_CommunicateWithPICC(v_uint16_t command,///< The command to execute. One of the PCD_Command enums.
        v_uint16_t waitIRq,///< The bits in the ComIrqReg register that signals successful completion of the command.
        v_uint16_t *sendData,	///< Pointer to the data to transfer to the FIFO.
        v_uint16_t sendLen,		///< Number of bytes to transfer to the FIFO.
        v_uint16_t *backData,	///< nullptr or pointer to buffer if data should be read back after executing the command.
        v_uint16_t *backLen,///< In: Max number of bytes to write to *backData. Out: The number of bytes returned.
        v_uint16_t *validBits,///< In/Out: The number of valid bits in the last v_uint16_t. 0 for 8 valid bits.
        v_uint16_t rxAlign,///< In: Defines the bit position in backData[0] for the first bit received. Default 0.
        v_bool checkCRC,///< In: True => The last two bytes of the response is assumed to be a CRC_A that must be validated.
        v_bool use_pin_irq,
        volatile StatusCode *ret
        )
{
    yieldable;

    static v_uint16_t txLastBits;
    static v_uint16_t bitFraming;
    static v_uint16_t irqmask;

    // Prepare values for BitFramingReg
    txLastBits = validBits ? *validBits : 0;
    bitFraming = (rxAlign << 4) + txLastBits;// RxAlign = BitFramingReg[6..4]. TxLastBits = BitFramingReg[2..0]

    yield_mfrc522_write(CommandReg, PCD_Idle);		// Stop any active command.
    yield_mfrc522_write(ComIrqReg, 0x7F);	        // Clear all seven interrupt request bits
    yield_mfrc522_write(FIFOLevelReg, 0x80);	    // FlushBuffer = 1, FIFO initialization
    yield_mfrc522_write_buff(FIFODataReg, sendLen, sendData); // Write sendData to the FIFO
    yield_mfrc522_write(BitFramingReg, bitFraming);	// Bit adjustments
    yield_mfrc522_write(CommandReg, command);		// Execute the command
    if (command == PCD_Transceive)
    {
        while (yield_PCD_SetRegisterBitMask(BitFramingReg, 0x80)) { // StartSend=1, transmission of data starts
            yield();
        }
    }

    // Wait for the command to complete.
    // In PCD_Init() we set the TAuto flag in TModeReg. This means the timer automatically starts when the PCD stops transmitting.
    // Each iteration of the do-while-loop takes 17.86μs.
    // TODO check/modify for other architectures than Arduino Uno 16bit

    /**
     * ErrorReg
     * +-------+------+--------+---------+-----------+   +----------+----------+----------+-----------+
     * | Bit   |  7   |   6    |    5    |     4     |   |    3     |   2      |    1     |     0     |
     * |       |WrErr |TempErr |reserved |BufferOvfl |   |CollErr   |CRCErr    |ParityErr |ProtocolErr|
     * +-------+------+--------+---------+-----------+   +----------+----------+----------+-----------+
     * ComIrqReg
     * +-------+------+--------+---------+-----------+   +----------+----------+----------+-----------+
     * | Bit   |  7   |   6    |    5    |     4     |   |    3     |   2      |    1     |     0     |
     * |       |Set1  |TxIRq   |RxIRq    |IdleIRq    |   |HiAlertIRq|LoAlertIRq|ErrIRq    |TimerIRq   |
     * +-------+------+--------+---------+-----------+   +----------+----------+----------+-----------+
     */
    static v_uint32_t i;

    if (!use_pin_irq) { // polling
        for (i = 20000; i > 0; i--)
        {
            yield_mfrc522_read(ComIrqReg, &irqmask);// ComIrqReg[7..0] bits are: Set1 TxIRq RxIRq IdleIRq HiAlertIRq LoAlertIRq ErrIRq TimerIRq
            if (irqmask & waitIRq)
            {			// One of the interrupts that signal success has been set.
                break;
            }
            if (irqmask & 0x01)
            {						// Timer interrupt - nothing received in 25ms
                *ret = STATUS_TIMEOUT;
                return false;
            }
            for (i=0; i<5; i++) { yield(); }
        }
        // 35.7ms and nothing happend. Communication with the MFRC522 might be down.
        if (i == 0)
        {
            ASSERT(false);
            *ret = STATUS_TIMEOUT;
            return false;
        }
    } else {

        /**
         * Irq should be off now
         */
        if (GPIO_readPin(GPIO_RFID_IRQ)) {
            *ret = STATUS_INVALID;
            return false;
        }

        for (i=30000L * RFID_TIMEOUT_PERIOD; i>0; i--) {
            if (GPIO_readPin(GPIO_RFID_IRQ)) break;
            yield();
        }

        if (i==0) {
            *ret = STATUS_INTERNAL_ERROR; // sarebbe una specie di timeout della GPIO_readPin
            return false;
        }

        yield_mfrc522_read(ComIrqReg, &irqmask);// ComIrqReg[7..0] bits are: Set1 TxIRq RxIRq IdleIRq HiAlertIRq LoAlertIRq ErrIRq TimerIRq

//        yield_mfrc522_write(ComIrqReg, 0x7F); // Clear all seven interrupt request bits
//        yield_mfrc522_write(ComIrqReg, 0x80); // Clear all seven interrupt request bits

        if (irqmask & waitIRq) {
            // OK READ OK
        } else {
            if (irqmask & 1) {
                *ret = STATUS_TIMEOUT;
                return false;
            }
        }
    }

    yield();
    yield();

    // Stop now if any errors except collisions were detected.
    static v_uint16_t errorRegValue;
    errorRegValue=0;
    yield_mfrc522_read(ErrorReg, &errorRegValue); // ErrorReg[7..0] bits are: WrErr TempErr reserved BufferOvfl CollErr CRCErr ParityErr ProtocolErr
    if (errorRegValue & 0x13)
    {	 // BufferOvfl ParityErr ProtocolErr
        *ret = STATUS_ERROR;
        return false;
    }

    static v_uint16_t _validBits;
    _validBits = 0;

    // If the caller wants data back, get it from the MFRC522.
    if (backData && backLen)
    {
        static v_uint16_t n;
        n = 0;
        yield_mfrc522_read(FIFOLevelReg, &n);// Number of bytes in the FIFO
        if ((n <= 0) || (n > *backLen))
        {
            *ret = STATUS_NO_ROOM;
            return false;
        }
        *backLen = n;								// Number of bytes returned
        ASSERT(0 < n < 15);
        yield_mfrc522_read_buff(FIFODataReg, n, backData, rxAlign);// Get received data from FIFO
        yield_mfrc522_read(ControlReg, &_validBits);
        _validBits &= 0x07;// RxLastBits[2:0] indicates the number of valid bits in the last received v_uint16_t. If this value is 000b, the whole v_uint16_t is valid.
        if (validBits)
        {
            *validBits = _validBits;
        }
    }

    // Tell about collisions
    if (errorRegValue & 0x08)
    {		// CollErr
        *ret = STATUS_COLLISION;
        return false;
    }

    // Perform CRC_A validation if requested.
    if (backData && backLen && checkCRC)
    {
        // In this case a MIFARE Classic NAK is not OK.
        if (*backLen == 1 && _validBits == 4)
        {
            *ret = STATUS_MIFARE_NACK;
            return false;
        }
        // We need at least the CRC_A value and all 8 bits of the last v_uint16_t must be received.
        if (*backLen < 2 || _validBits != 0)
        {
            *ret = STATUS_CRC_WRONG;
            return false;
        }
        // Verify CRC_A - do our own calculation and store the control in controlBuffer.
        static v_uint16_t controlBuffer[2];
        controlBuffer[0]  = controlBuffer[1] = 0;
        static volatile StatusCode status;
        while (yield_PCD_CalculateCRC(&backData[0], *backLen - 2,
                                             &controlBuffer[0], &status)) {
            yield();
        }
        if (status != STATUS_OK)
        {
            *ret = status;
            return false;
        }
        if ((backData[*backLen - 2] != controlBuffer[0])
                || (backData[*backLen - 1] != controlBuffer[1]))
        {
            *ret = STATUS_CRC_WRONG;
            return false;
        }
    }

    *ret = STATUS_OK;
    return false;
} // End PCD_CommunicateWithPICC()

/**
 * Transmits a REQuest command, Type A. Invites PICCs in state IDLE to go to READY and prepare for anticollision or selection. 7 bit frame.
 * Beware: When two PICCs are in the field at the same time I often get STATUS_TIMEOUT - probably due do bad antenna design.
 *
 * @return STATUS_OK on success, STATUS_??? otherwise.
 */
//v_bool yield_PICC_RequestA(v_uint16_t *bufferATQA,///< The buffer to store the ATQA (Answer to request) in
//        v_uint16_t *bufferSize,///< Buffer size, at least two bytes. Also number of bytes returned if STATUS_OK.
//        v_bool use_pin_irq,
//        volatile StatusCode *ret
//        )
//{
//    yieldable;
//    while (yield_PICC_REQA_or_WUPA(PICC_CMD_REQA, bufferATQA, bufferSize, use_pin_irq, ret)) {
//        yield();
//    }
//    return false;
//} // End PICC_RequestA()

/**
 * Transmits a Wake-UP command, Type A. Invites PICCs in state IDLE and HALT to go to READY(*) and prepare for anticollision or selection. 7 bit frame.
 * Beware: When two PICCs are in the field at the same time I often get STATUS_TIMEOUT - probably due do bad antenna design.
 *
 * @return STATUS_OK on success, STATUS_??? otherwise.
 */
v_bool yield_PICC_WakeupA(v_uint16_t *bufferATQA,///< The buffer to store the ATQA (Answer to request) in
        v_uint16_t *bufferSize, ///< Buffer size, at least two bytes. Also number of bytes returned if STATUS_OK.
        volatile StatusCode *ret
        )
{
    yieldable;
    while (yield_PICC_REQA_or_WUPA(PICC_CMD_WUPA, bufferATQA, bufferSize, false, ret)) {
        yield();
    }
    return false;
} // End PICC_WakeupA()


/**
 * Transmits REQA or WUPA commands.
 * Beware: When two PICCs are in the field at the same time I often get STATUS_TIMEOUT - probably due do bad antenna design.
 *
 * @return STATUS_OK on success, STATUS_??? otherwise.
 */
v_bool yield_PICC_REQA_or_WUPA(v_uint16_t command, ///< The command to send - PICC_CMD_REQA or PICC_CMD_WUPA
        v_uint16_t *bufferATQA,///< The buffer to store the ATQA (Answer to request) in
        v_uint16_t *bufferSize,///< Buffer size, at least two bytes. Also number of bytes returned if STATUS_OK.
        v_bool use_pin_irq,
        volatile StatusCode *ret
        )
{
    yieldable;

    static v_uint16_t validBits;

    ret = STATUS_OK;

    if (bufferATQA == nullptr || *bufferSize < 2)
    {	// The ATQA response is 2 bytes long.
        *ret = STATUS_NO_ROOM;
        return false;
    }
    while (yield_PCD_ClearRegisterBitMask(CollReg, 0x80)) { // ValuesAfterColl=1 => Bits received after collision are cleared.
        yield();
    }
    validBits = 7;// For REQA and WUPA we need the short frame format - transmit only 7 bits of the last (and only) v_uint16_t. TxLastBits = BitFramingReg[2..0]
    while (yield_PCD_TransceiveData(&command, 1, bufferATQA, bufferSize, &validBits,
                                0, false, use_pin_irq, ret)) {
        yield();
    }
    if (ret != STATUS_OK)
    {
        return false;
    }
    if ((*bufferSize != 2) || (validBits != 0))
    {		// ATQA must be exactly 16 bits.
        *ret = STATUS_ERROR;
        return false;
    }
    return false;
} // End PICC_REQA_or_WUPA()

/**
 * Transmits SELECT/ANTICOLLISION commands to select a single PICC.
 * Before calling this function the PICCs must be placed in the READY(*) state by calling PICC_RequestA() or PICC_WakeupA().
 * On success:
 * 		- The chosen PICC is in state ACTIVE(*) and all other PICCs have returned to state IDLE/HALT. (Figure 7 of the ISO/IEC 14443-3 draft.)
 * 		- The UID size and value of the chosen PICC is returned in *uid along with the SAK.
 *
 * A PICC UID consists of 4, 7 or 10 bytes.
 * Only 4 bytes can be specified in a SELECT command, so for the longer UIDs two or three iterations are used:
 * 		UID size	Number of UID bytes		Cascade levels		Example of PICC
 * 		========	===================		==============		===============
 * 		single				 4						1				MIFARE Classic
 * 		double				 7						2				MIFARE Ultralight
 * 		triple				10						3				Not currently in use?
 *
 * @return STATUS_OK on success, STATUS_??? otherwise.
 */
v_bool yield_PICC_Select(Uid *uid,///< Pointer to Uid struct. Normally output, but can also be used to supply a known UID.
        v_uint16_t validBits,///< The number of known UID bits supplied in *uid. Normally 0. If set you must also supply uid->size.
        v_bool use_pin_irq,
        volatile StatusCode *ret
        )
{
    yieldable;

    static v_bool uidComplete;
    static v_bool bytesUnchanged;
    static v_bool selectDone;
    static v_bool useCascadeTag;
    static v_uint16_t cascadeLevel;
    static volatile StatusCode result;
    static v_uint16_t count;
    static v_uint16_t checkBit;
    static v_uint16_t index;
    static v_uint16_t uidIndex;// The first index in uid->uidbyte[] that is used in the current Cascade Level.
    //  int8_t currentLevelKnownBits;       // The number of known UID bits in the current Cascade Level.
    static v_int16_t currentLevelKnownBits; // The number of known UID bits in the current Cascade Level.
    static v_uint16_t buffer[9];	// The SELECT/ANTICOLLISION commands uses a 7 v_uint16_t standard frame + 2 bytes CRC_A
    static v_uint16_t bufferUsed;// The number of bytes used in the buffer, ie the number of bytes to transfer to the FIFO.
    static v_uint16_t rxAlign;// Used in BitFramingReg. Defines the bit position for the first bit received.
    static v_uint16_t txLastBits;// Used in BitFramingReg. The number of valid bits in the last transmitted v_uint16_t.
    static v_uint16_t *responseBuffer;
    static v_uint16_t responseLength;

    memset((void*)buffer, 0, sizeof(buffer));
    cascadeLevel = 1;

    // Description of buffer structure:
    //		v_uint16_t 0: SEL 				Indicates the Cascade Level: PICC_CMD_SEL_CL1, PICC_CMD_SEL_CL2 or PICC_CMD_SEL_CL3
    //		v_uint16_t 1: NVB					Number of Valid Bits (in complete command, not just the UID): High nibble: complete bytes, Low nibble: Extra bits.
    //		v_uint16_t 2: UID-data or CT		See explanation below. CT means Cascade Tag.
    //		v_uint16_t 3: UID-data
    //		v_uint16_t 4: UID-data
    //		v_uint16_t 5: UID-data
    //		v_uint16_t 6: BCC					Block Check Character - XOR of bytes 2-5
    //		v_uint16_t 7: CRC_A
    //		v_uint16_t 8: CRC_A
    // The BCC and CRC_A are only transmitted if we know all the UID bits of the current Cascade Level.
    //
    // Description of bytes 2-5: (Section 6.5.4 of the ISO/IEC 14443-3 draft: UID contents and cascade levels)
    //		UID size	Cascade level	uint16_t2	uint16_t3	uint16_t4	uint16_t5
    //		========	=============	=====	=====	=====	=====
    //		 4 bytes		1			uid0	uid1	uid2	uid3
    //		 7 bytes		1			CT		uid0	uid1	uid2
    //						2			uid3	uid4	uid5	uid6
    //		10 bytes		1			CT		uid0	uid1	uid2
    //						2			CT		uid3	uid4	uid5
    //						3			uid6	uid7	uid8	uid9

    // Sanity checks
    if (validBits > 80)
    {
        *ret = STATUS_INVALID;
        return false;
    }

    // Prepare MFRC522
    while (yield_PCD_ClearRegisterBitMask(CollReg, 0x80)) { // ValuesAfterColl=1 => Bits received after collision are cleared.
        yield();
    }

    // Repeat Cascade Level loop until we have a complete UID.
    uidComplete = false;
    bytesUnchanged = true;

    while (!uidComplete)
    {
        // Set the Cascade Level in the SEL v_uint16_t, find out if we need to use the Cascade Tag in v_uint16_t 2.
        switch (cascadeLevel)
        {
        case 1:
            buffer[0] = PICC_CMD_SEL_CL1;
            uidIndex = 0;
            useCascadeTag = validBits && uid->size > 4;	// When we know that the UID has more than 4 bytes
            break;

        case 2:
            buffer[0] = PICC_CMD_SEL_CL2;
            uidIndex = 3;
            useCascadeTag = validBits && uid->size > 7;	// When we know that the UID has more than 7 bytes
            break;

        case 3:
            buffer[0] = PICC_CMD_SEL_CL3;
            uidIndex = 6;
            useCascadeTag = false;						// Never used in CL3.
            break;

        default:
            *ret = STATUS_INTERNAL_ERROR;
            return false;
        }

        // How many UID bits are known in this Cascade Level?
        currentLevelKnownBits = validBits - (8 * uidIndex);
        if (currentLevelKnownBits < 0)
        {
            currentLevelKnownBits = 0;
        }
        // Copy the known bits from uid->uidbyte[] to buffer[]
        index = 2; // destination index in buffer[]
        if (useCascadeTag)
        {
            buffer[index++] = PICC_CMD_CT;
        }
        static v_uint16_t bytesToCopy;
        bytesToCopy = currentLevelKnownBits / 8
                + (currentLevelKnownBits % 8 ? 1 : 0); // The number of bytes needed to represent the known bits for this level.
        if (bytesToCopy)
        {
            static v_uint16_t maxbytes;
            maxbytes = useCascadeTag ? 3 : 4; // Max 4 bytes in each Cascade Level. Only 3 left if we use the Cascade Tag
            if (bytesToCopy > maxbytes)
            {
                bytesToCopy = maxbytes;
            }
            for (count = 0; count < bytesToCopy; count++)
            {
                buffer[index++] = uid->uidbyte[uidIndex + count];
            }
        }
        // Now that the data has been copied we need to include the 8 bits in CT in currentLevelKnownBits
        if (useCascadeTag)
        {
            currentLevelKnownBits += 8;
        }

        // Repeat anti collision loop until we can transmit all UID bits + BCC and receive a SAK - max 32 iterations.
        selectDone = false;
        while (!selectDone)
        {
            // Find out how many bits and bytes to send and receive.
            if (currentLevelKnownBits >= 32)
            { // All UID bits in this Cascade Level are known. This is a SELECT.
                //Serial.print(F("SELECT: currentLevelKnownBits=")); Serial.println(currentLevelKnownBits, DEC);
                buffer[1] = 0x70; // NVB - Number of Valid Bits: Seven whole bytes
                // Calculate BCC - Block Check Character
                buffer[6] = buffer[2] ^ buffer[3] ^ buffer[4] ^ buffer[5];
                // Calculate CRC_A
                while (yield_PCD_CalculateCRC(buffer, 7, &buffer[7], &result)) {
                    yield();
                }
                if (result != STATUS_OK)
                {
                    *ret = result;
                    return false;
                }
                txLastBits = 0; // 0 => All 8 bits are valid.
                bufferUsed = 9;
                // Store response in the last 3 bytes of buffer (BCC and CRC_A - not needed after tx)
                responseBuffer = &buffer[6];
                responseLength = 3;
            }
            else
            { // This is an ANTICOLLISION.
              //Serial.print(F("ANTICOLLISION: currentLevelKnownBits=")); Serial.println(currentLevelKnownBits, DEC);
                txLastBits = currentLevelKnownBits % 8;
                count = currentLevelKnownBits / 8;// Number of whole bytes in the UID part.
                index = 2 + count;	// Number of whole bytes: SEL + NVB + UIDs
                buffer[1] = (index << 4) + txLastBits;// NVB - Number of Valid Bits
                bufferUsed = index + (txLastBits ? 1 : 0);
                ASSERT(bufferUsed <= sizeof(buffer));
                // Store response in the unused part of buffer
                responseBuffer = &buffer[index];
                responseLength = sizeof(buffer) - index;
            }

            // Set bit adjustments
            rxAlign = txLastBits;// Having a separate variable is overkill. But it makes the next line easier to read.
            yield_mfrc522_write(BitFramingReg, (rxAlign << 4) + txLastBits);// RxAlign = BitFramingReg[6..4]. TxLastBits = BitFramingReg[2..0]

            // Transmit the buffer and receive the response.
            while (yield_PCD_TransceiveData(buffer, bufferUsed, responseBuffer,
                                        &responseLength, &txLastBits, rxAlign,
                                        false, use_pin_irq, &result)) {
                yield();
            }
            if (result == STATUS_COLLISION)
            { // More than one PICC in the field => collision.
                static v_uint16_t valueOfCollReg;
                valueOfCollReg=0;
                yield_mfrc522_read(CollReg, &valueOfCollReg); // CollReg[7..0] bits are: ValuesAfterColl reserved CollPosNotValid CollPos[4:0]
                if (valueOfCollReg & 0x20)
                { // CollPosNotValid
                    *ret = STATUS_COLLISION; // Without a valid collision position we cannot continue
                    return false;
                }
                static v_uint16_t collisionPos;
                collisionPos = valueOfCollReg & 0x1F; // Values 0-31, 0 means bit 32.
                if (collisionPos == 0)
                {
                    collisionPos = 32;
                }
                if (collisionPos <= currentLevelKnownBits)
                { // No progress - should not happen
                    *ret = STATUS_INTERNAL_ERROR;
                    return false;
                }
                // Choose the PICC with the bit set.
                currentLevelKnownBits = collisionPos;
                count = currentLevelKnownBits % 8; // The bit to modify
                checkBit = (currentLevelKnownBits - 1) % 8;
                index = 1 + (currentLevelKnownBits / 8) + (count ? 1 : 0); // First v_uint16_t is index 0.
                buffer[index] |= (1 << checkBit);
            }
            else if (result != STATUS_OK)
            {
                *ret = result;
                return false;
            }
            else
            { // STATUS_OK
                if (currentLevelKnownBits >= 32)
                { // This was a SELECT.
                    selectDone = true; // No more anticollision
                    // We continue below outside the while.
                }
                else
                { // This was an ANTICOLLISION.
                  // We now have all 32 bits of the UID in this Cascade Level
                    currentLevelKnownBits = 32;
                    // Run loop again to do the SELECT.
                }
            }
        } // End of while (!selectDone)

        // We do not check the CBB - it was constructed by us above.

        // Copy the found UID bytes from buffer[] to uid->uidbyte[]
        index = (buffer[2] == PICC_CMD_CT) ? 3 : 2; // source index in buffer[]
        bytesToCopy = (buffer[2] == PICC_CMD_CT) ? 3 : 4;
        for (count = 0; count < bytesToCopy; count++)
        {
            if (uid->uidbyte[uidIndex + count] != buffer[index]) {
                bytesUnchanged = false;
            }
            uid->uidbyte[uidIndex + count] = buffer[index++];
        }

        // Check response SAK (Select Acknowledge)
        if (responseLength != 3 || txLastBits != 0)
        { // SAK must be exactly 24 bits (1 v_uint16_t + CRC_A).
            *ret = STATUS_ERROR;
            return false;
        }
        // Verify CRC_A - do our own calculation and store the control in buffer[2..3] - those bytes are not needed anymore.
        while (yield_PCD_CalculateCRC(responseBuffer, 1, &buffer[2], &result)) {
            yield();
        }
        if (result != STATUS_OK)
        {
            *ret = result;
            return false;
        }
        if ((buffer[2] != responseBuffer[1])
                || (buffer[3] != responseBuffer[2]))
        {
            *ret = STATUS_CRC_WRONG;
            return false;
        }
        if (responseBuffer[0] & 0x04)
        { // Cascade bit set - UID not complete yes
            cascadeLevel++;
        }
        else
        {


#ifdef READ_SAME_CARD

            // leggo la stessa carta ma solo a 5 secondi di distanza dalla prima lettura
            if ( READ_SAME_CARD_timer == 0 ){
                uid->sak = responseBuffer[0];
                READ_SAME_CARD_timer = 5; //
            }
#else
            if (!bytesUnchanged) { // don't evaluate same card twice
                uid->sak = responseBuffer[0];
            }
#endif



            uidComplete = true;
        }
    } // End of while (!uidComplete)

    // Set correct uid->size
    uid->size = 3 * cascadeLevel + 1;

    *ret = STATUS_OK;
    return false;
} // End PICC_Select()


/////////////////////////////////////////////////////////////////////////////////////
// Convenience functions - does not add extra functionality
/////////////////////////////////////////////////////////////////////////////////////

/**
 * Translates the SAK (Select Acknowledge) to a PICC type.
 *
 * @return PICC_Type
 */
PICC_Type PICC_GetType(uint16_t sak ///< The SAK uint16_t returned from PICC_Select().
        )
{
    // http://www.nxp.com/documents/application_note/AN10833.pdf
    // 3.2 Coding of Select Acknowledge (SAK)
    // ignore 8-bit (iso14443 starts with LSBit = bit 1)
    // fixes wrong type for manufacturer Infineon (http://nfc-tools.org/index.php?title=ISO14443A)
    sak &= 0x7F;
    switch (sak)
    {
    case 0x04:
        return PICC_TYPE_NOT_COMPLETE;  // UID not complete
    case 0x09:
        return PICC_TYPE_MIFARE_MINI;
    case 0x08:
        return PICC_TYPE_MIFARE_1K;
    case 0x18:
        return PICC_TYPE_MIFARE_4K;
    case 0x00:
        return PICC_TYPE_MIFARE_UL;
    case 0x10:
    case 0x11:
        return PICC_TYPE_MIFARE_PLUS;
    case 0x01:
        return PICC_TYPE_TNP3XXX;
    case 0x20:
        return PICC_TYPE_ISO_14443_4;
    case 0x40:
        return PICC_TYPE_ISO_18092;
    case 0x88: // mark as always valid
        return PICC_TYPE_ALWAYS_VALID;
    default:
        return PICC_TYPE_UNKNOWN;
    }
} // End PICC_GetType()

/**
 * Returns true if a PICC responds to PICC_CMD_REQA.
 * Only "new" cards in state IDLE are invited. Sleeping cards in state HALT are ignored.
 *
 * @return v_bool
 */
v_bool yield_PICC_IsNewCardPresent(v_bool use_pin_irq, volatile StatusCode *result)
{
    yieldable;

    static v_uint16_t bufferATQA[2];
    static v_uint16_t bufferSize;
    bufferATQA[0] = bufferATQA[1] = 0;
    result=STATUS_OK;
    bufferSize = sizeof(bufferATQA);

    // Reset baud rates
    yield_mfrc522_write(TxModeReg, 0x00);
    yield_mfrc522_write(RxModeReg, 0x00);
    // Reset ModWidthReg
    yield_mfrc522_write(ModWidthReg, 0x26);

//    while (yield_PICC_RequestA(bufferATQA, &bufferSize, use_pin_irq, &result)) {
//        yield();
//    }
    while (yield_PICC_REQA_or_WUPA(PICC_CMD_REQA, bufferATQA, &bufferSize, use_pin_irq, result)) {
        yield();
    }

    return false;
} // End PICC_IsNewCardPresent()

/**
 * Simple wrapper around PICC_Select.
 * Returns true if a UID could be read.
 * Remember to call PICC_IsNewCardPresent(), PICC_RequestA() or PICC_WakeupA() first.
 * The read UID is available in the class variable uid.
 *
 * @return v_bool
 */
v_bool yield_PICC_ReadCardSerial(v_bool use_pin_irq, volatile StatusCode *ret)
{
    yieldable;

    *ret = STATUS_OK;

    while (yield_PICC_Select(&uid, 0, use_pin_irq, ret)) {
        yield();
    }

    if (*ret == STATUS_OK) {
        if (uid.sak!=0x7f) {
            // quando leggo correttamente card rfid, invio evento INFO_RFID_CARD_INSERTED
            // con parametro lo xor di array[4] perche' ho solo un byte a disposizione
            emit_error(INFO_RFID_CARD_INSERTED, uid.uidbyte[0]^uid.uidbyte[1]^uid.uidbyte[2]^uid.uidbyte[3]);
        }
    }

    return false;
} // End
