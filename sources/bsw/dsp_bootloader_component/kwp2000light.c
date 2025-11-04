/*
 * kwp2000light.c
 *
 *  Created on: 25 mar 2020
 *      Author: giulio.marescotti
 */

#include "kwp2000light.h"

#include <string.h>
#include "bootloader_descriptor.h"
#ifdef USE_F28069
#include "F2806x_Device.h"
#elif USE_F28035
#include "DSP2803x_Device.h"
#else
#error define at least one of USE_F28069 or USE_F28035
#endif
#ifdef USE_DRIVERLIB
#include "drv/candrv/cantools_c2000.h"
#include "can.h"
#else
#define pECanaMboxes (&ECanaMboxes)
#define pECanaRegs (&ECanaRegs)
#endif

// #define MYKWPADDRESS 0x83

#define SID_DIAG_SESSION                                (0x10)
#define SID_READ_STATUS_OF_DIAGNOSTIC_TROUBLE_CODES     (0x17)
#define SID_READ_DIAGNOSTIC_TROUBLE_CODES_BY_STATUS     (0x18)
#define SID_STOP_DIAGNOSTIC_SESSION                     (0x20)
#define SID_READ_DATA_BY_LOCAL_IDENTIFIER               (0x21)
#define SID_SECURITY_ACCESS                             (0x27)
#define SID_INPUT_OUTPUT_CONTROL_BY_LOCAL_IDENTIFIER    (0x30)
#define SID_ROUTINE_CONTROL                             (0x31)
#define SID_REQUEST_ROUTINE_RESULT                      (0x33)
#define SID_REQUEST_DOWNLOAD                            (0x34)
#define SID_TRANSFER_DATA                               (0x36)
#define SID_TRANSFER_EXIT                               (0x37)
#define SID_WRITE_DATA_BY_LOCAL_IDENTIFIER              (0x3B)
#define SID_TESTER_PRESENT                              (0x3E)

#include <stdint.h>

//!< before jump to BL callback
p_func kwp2000_before_jump_to_bootloader_callback=NULL;

//!< buffer to send data over canbus
#ifdef USE_DRIVERLIB
static uint16_t txMsgData[4];
#endif

#ifndef USE_DRIVERLIB
typedef struct _noname {
    union {
        struct {
            uint16_t address;
            uint16_t length;
            uint16_t service;
            uint16_t subfunction;
            union {
                uint16_t x2[2];
                uint32_t x4;
                uint16_t* ptr16;
                uint32_t* ptr32;
                struct {
                    uint16_t part1:8;
                    uint16_t part2:8;
                    uint16_t part3:8;
                    uint16_t part4:8;
                };
                float* float32;
            } content;
        };
        struct {
            Uint16 BYTE0;
            Uint16 BYTE1;
            Uint16 BYTE2;
            Uint16 BYTE3;
            Uint16 BYTE4;
            Uint16 BYTE5;
            Uint16 BYTE6;
            Uint16 BYTE7;
        };
    };
} DataType;
#else
typedef struct _noname {
    union {
        struct {
            uint16_t address:8;
            uint16_t length:8;
            uint16_t service:8;
            uint16_t subfunction:8;
            union {
                uint16_t* ptr16;
                uint32_t* ptr32;
                struct {
                    uint16_t part4:8;
                    uint16_t part3:8;
                    uint16_t part2:8;
                    uint16_t part1:8;
                };
                float* float32;
            } content;
        };
        struct {
            Uint16 BYTE0;
            Uint16 BYTE1;
            Uint16 BYTE2;
            Uint16 BYTE3;
            Uint16 BYTE4;
            Uint16 BYTE5;
            Uint16 BYTE6;
            Uint16 BYTE7;
        };
        uint64_t all;
    };
} DataType;
#endif

static void sid3e(DataType *data);
static void sid31(DataType *data);
static void sid21(DataType *data);
void RunBootloader(void);
static uint16_t Sid21_Uint16DataReading(uint16_t rLI, uint16_t part);
static uint32_t Sid21_Uint32DataReading(uint16_t rLI, uint16_t part);
#define BOOTLOADER_BOOT_KEY (0x12345678U)  ///< Bootloader boot key. Used to prevent the bootloader from automatically restart the application.

/**
 * set a callback to be called just before jumping back to bootloader
 */
void set_before_jump_to_bootloader_callback(p_func callback) {
    kwp2000_before_jump_to_bootloader_callback = callback;
}

/*
 * get_part:
 * retrieve info with length > 4 bytes through CAN/kwp2000 light
 */
#define get_part(dest) _get_part(dest, sizeof(dest))
static uint32 _get_part(const uint16 *dest, int maxlen)
{
    static int16_t index = -3;
    static const uint16 *last = NULL;
    uint16  ret[2] = {0};
    int i;

    if (last != dest) {
        index = -3;
        last = dest;
    }

    if (index < 0) {
        index++;
        return 0; // torno 0 come prima transizione per sincronizzare il tester
    }

    for (i=0; (i<2) && (index < maxlen) && dest[index]; i++) {
        ret[i] = dest[index++];
    }

    if ((index >= maxlen) || (dest[index] == 0))  {
        index = -3; // EOF
    }

    return *(uint32*)ret;
}

#ifndef USE_DRIVERLIB
static volatile struct MBOX* tx_mbox = NULL;
static volatile struct MBOX* rx_mbox = NULL;
static int rx_id_mbox;
static int tx_id_mbox;

/**
 * kwp2000_init
 * initialize mboxes for tx/rx for kwp2000 debug/upload
 * interface.
 *
 */
void kwp2000_init(int _rx_id_mbox, int _tx_id_mbox)
{
    struct ECAN_REGS ECanaShadow;
    rx_id_mbox = _rx_id_mbox;
    tx_id_mbox = _tx_id_mbox;
    rx_mbox = &pECanaMboxes->MBOX0 + rx_id_mbox;
    tx_mbox = &pECanaMboxes->MBOX0 + tx_id_mbox;

#ifdef USE_BOOTLOADER_POLARIZATION
    // extern BoardParameterType board_parameters; // = bootloader_board_parameters;
    int ret = bootloader_board_parameters.update_board_parameters(&board_parameters);
    // TODO: ASSERT (ret == 0); // polarization failed!
#endif

    EALLOW;

    //////////////////////// RX /////////////////////////////
    //!< MAILBOX DISABLE
    ECanaShadow.CANME.all = pECanaRegs->CANME.all;
    ECanaShadow.CANME.all &= ~(1ul << rx_id_mbox);
    pECanaRegs->CANME.all = ECanaShadow.CANME.all;

    rx_mbox->MSGID.bit.STDMSGID = board_parameters.canid_tester;
    rx_mbox->MSGID.bit.AAM = 0;
    rx_mbox->MSGID.bit.AME = 0;
    rx_mbox->MSGID.bit.IDE = 0;
    rx_mbox->MSGCTRL.all = 0;
    rx_mbox->MSGCTRL.bit.DLC = 8U;

    //!< MAILBOX SET RX
    ECanaShadow.CANMD.all = pECanaRegs->CANMD.all;
    ECanaShadow.CANMD.all |= (1ul << rx_id_mbox);
    pECanaRegs->CANMD.all = ECanaShadow.CANMD.all;

    //!< MAILBOX ENABLE
    ECanaShadow.CANME.all = pECanaRegs->CANME.all;
    ECanaShadow.CANME.all |= (1ul << rx_id_mbox);
    pECanaRegs->CANME.all = ECanaShadow.CANME.all;

    //////////////////////// TX /////////////////////////////
    //!< MAILBOX DISABLE
    ECanaShadow.CANME.all = pECanaRegs->CANME.all;
    ECanaShadow.CANME.all &= ~(1ul << tx_id_mbox);
    pECanaRegs->CANME.all = ECanaShadow.CANME.all;

    tx_mbox->MSGID.bit.STDMSGID = board_parameters.canid_target;
    tx_mbox->MSGID.bit.AAM = 0;
    tx_mbox->MSGID.bit.AME = 0;
    tx_mbox->MSGID.bit.IDE = 0;
    tx_mbox->MSGCTRL.all = 0;
    tx_mbox->MSGCTRL.bit.DLC = 8U;

    //!< MAILBOX SET TX
    ECanaShadow.CANMD.all = pECanaRegs->CANMD.all;
    ECanaShadow.CANMD.all &= ~(1ul << tx_id_mbox);
    pECanaRegs->CANMD.all = ECanaShadow.CANMD.all;

    // MAILBOX ENABLE
    ECanaShadow.CANME.all = pECanaRegs->CANME.all;
    ECanaShadow.CANME.all |= (1ul << tx_id_mbox);
    pECanaRegs->CANME.all = ECanaShadow.CANME.all;

    EDIS;
}
#else
void kwp2000_init() {
#ifdef USE_BOOTLOADER_POLARIZATION
    bootloader_board_parameters.update_board_parameters(&board_parameters);
#endif
}
#endif

/*
 * kwp2000_light_manager(data)
 * 0x7C2,      // 21 - 1986 - KWP2000 light
 *
 * called upon reception of KWP2000 message
 *
 */
void kwp2000_light_manager(
#ifndef USE_DRIVERLIB
        uint16_t idmbox
#else
        void *dst_p
#endif
        )
{
    DataType data; //  = (void*)&rx_mbox->MDL;

#ifndef USE_DRIVERLIB
    volatile struct MBOX *rx_mbox = &ECanaMboxes.MBOX0 + idmbox;
    data.BYTE7 = 0xFF & rx_mbox->MDH.byte.BYTE7;
    data.BYTE6 = 0xFF & rx_mbox->MDH.byte.BYTE6;
    data.BYTE5 = 0xFF & rx_mbox->MDH.byte.BYTE5;
    data.BYTE4 = 0xFF & rx_mbox->MDH.byte.BYTE4;
    data.BYTE3 = 0xFF & rx_mbox->MDL.byte.BYTE3;
    data.BYTE2 = 0xFF & rx_mbox->MDL.byte.BYTE2;
    data.BYTE1 = 0xFF & rx_mbox->MDL.byte.BYTE1;
    data.BYTE0 = 0xFF & rx_mbox->MDL.byte.BYTE0;
#else
    data.all = *(uint64_t*)dst_p;
#endif

    if (data.address != board_parameters.kwp2000address_target) { //  MYKWPADDRESS) {
        return; // message not for this board
    }

    if (data.service == SID_TESTER_PRESENT) {
        sid3e(&data);
    } else if (data.service == SID_ROUTINE_CONTROL) {
        sid31(&data);
    } else if (data.service == SID_READ_DATA_BY_LOCAL_IDENTIFIER) {
        sid21(&data);
    }
}

// TESTER sid3e: PING:
static void sid3e(DataType *data)
{
    /* RX: 0x7B0, // 11, KWP2000 light messages from TESTER
     * Receiving : <7B0> (4)   b'83023e00'
     * TX: 0x7C2, // 21 - 1986 - KWP2000 light
     * Sending : <7C2> (8)     b'f1017e0000000000'
     */
#ifndef USE_DRIVERLIB
    tx_mbox->MDL.all = (((uint32_t)board_parameters.kwp2000address_tester & 0xff) << 24) | 0x00027e00; // 0xf1027e01;
    tx_mbox->MDH.all = 0; // F1: kwp200testeraddress, 01: lenght, 7e: pingok
    pECanaRegs->CANTRS.all = 0x1L << tx_id_mbox;
#else
    can_datastore.kwp2000rx.kwp2000_rx_address = board_parameters.kwp2000address_tester;
    can_datastore.kwp2000rx.kwp2000_rx_length = 2;
    can_datastore.kwp2000rx.kwp2000_rx_service = 0x7e;
    can_datastore.kwp2000rx.kwp2000_rx_subfunction = 0; // 0: APP, 2: BL
    can_datastore.kwp2000rx.kwp2000_rx_data = 0;
    cantools_kwp2000rx_pack(txMsgData, &can_datastore.kwp2000rx);
    CAN_sendMessage(CANA_BASE, CANTOOLS_KWP2000RX_TX_MAILBOX, CANTOOLS_KWP2000RX_LENGTH, txMsgData);
#endif
}

// SERVICE sid31: TESTER ROUTINE
static void sid31(DataType *data)
{
    // Req: 83 02 31 10
    if (data->subfunction == 0x10) { // routineIdentifier=10 : jump to bootloader
        // la risposta al messaggio (0xf1027110) la dara' il bootloader
        if (kwp2000_before_jump_to_bootloader_callback)
            kwp2000_before_jump_to_bootloader_callback();

        RunBootloader();
    }
}

// SERVICE sid21: Read Data by Local Identify (rLI)
static void sid21(DataType *data)
{
    /*
     *  Read memory word (2 bytes)
     *  Minimum session level: DIAG_SESSION_SUPERUSER.
     *  Req: 21 F2 <4*addr>
     *  Expl. 21 F2 00 08 00 10
     *  Resp (positive): 61 F2 <2*value>
     */
    if ((data->subfunction == 0xF2) && (data->length == 6))
    {
#ifndef USE_DRIVERLIB
        tx_mbox->MDL.all = (((uint32_t)board_parameters.kwp2000address_tester & 0xff) << 24) | 0x000461f2; // 0xf10461f2;
        tx_mbox->MDH.word.LOW_WORD = *data->content.ptr16;; // F1: kwp200testeraddress, 01: lenght, 7e: pingok
        tx_mbox->MDH.word.HI_WORD = 0;
        pECanaRegs->CANTRS.all = 0x1L << tx_id_mbox;
#else
        can_datastore.kwp2000rx.kwp2000_rx_address = board_parameters.kwp2000address_tester;
        can_datastore.kwp2000rx.kwp2000_rx_length = 4;
        can_datastore.kwp2000rx.kwp2000_rx_service = 0x61;
        can_datastore.kwp2000rx.kwp2000_rx_subfunction = 0xf2;
        can_datastore.kwp2000rx.kwp2000_rx_data = (uint32_t)(*data->content.ptr16) << 16;
        cantools_kwp2000rx_pack(txMsgData, &can_datastore.kwp2000rx);
        CAN_sendMessage(CANA_BASE, CANTOOLS_KWP2000RX_TX_MAILBOX, CANTOOLS_KWP2000RX_LENGTH, txMsgData);
#endif
        return;
    }

    /*
     *  Read memory long (4 bytes)
     *  Minimum session level: DIAG_SESSION_SUPERUSER.
     *  Req: 21 F4 <4*addr>
     *  Expl. 21 F4 00 08 00 10
     *  Resp (positive): 61 F4 <4*value>
     */
    if ((data->subfunction == 0xF4) && (data->length == 6))
    {
#ifndef USE_DRIVERLIB
        tx_mbox->MDL.all = (((uint32_t)board_parameters.kwp2000address_tester & 0xff) << 24) | 0x000661f4; // 0xf10661f4;
        tx_mbox->MDH.all = *data->content.ptr32;
        pECanaRegs->CANTRS.all = 0x1L << tx_id_mbox;
#else
        can_datastore.kwp2000rx.kwp2000_rx_address = board_parameters.kwp2000address_tester;
        can_datastore.kwp2000rx.kwp2000_rx_length = 6;
        can_datastore.kwp2000rx.kwp2000_rx_service = 0x61;
        can_datastore.kwp2000rx.kwp2000_rx_subfunction = 0xf4;
        can_datastore.kwp2000rx.kwp2000_rx_data = *data->content.ptr32;
        cantools_kwp2000rx_pack(txMsgData, &can_datastore.kwp2000rx);
        CAN_sendMessage(CANA_BASE, CANTOOLS_KWP2000RX_TX_MAILBOX, CANTOOLS_KWP2000RX_LENGTH, txMsgData);
#endif
        return;
    }

    /*
     *  Read internal variables
     *  Minimum session level: DIAG_SESSION_STANDARD.
     *  Req: 21 yy
     *  Resp (positive): 61 yy xx xx xx xx
     *  Resp (negative): 7F 21 <neg_code>
     *  <neg_code>: NACK_INVALID_FORMAT if the length is not valid or the message is not encoded in a valid format.
     */
    // FLOAT: 1 <= yy <= 20
    if ((data->subfunction >= 0x01) && (data->subfunction <= 0x20) && (data->length == 2))
    {
#ifndef USE_DRIVERLIB
        // tx_mbox->MDL.all = 0xf1066100 | data->subfunction;
        tx_mbox->MDL.all = (((uint32_t)board_parameters.kwp2000address_tester & 0xff) << 24) | 0x00066100 | data->subfunction; // 0xf1066100;
        tx_mbox->MDH.all = *data->content.float32;
        pECanaRegs->CANTRS.all = 0x1L << tx_id_mbox;
#else
        can_datastore.kwp2000rx.kwp2000_rx_address = board_parameters.kwp2000address_tester;
        can_datastore.kwp2000rx.kwp2000_rx_length = 6;
        can_datastore.kwp2000rx.kwp2000_rx_service = 0x61;
        can_datastore.kwp2000rx.kwp2000_rx_subfunction = data->subfunction;
        can_datastore.kwp2000rx.kwp2000_rx_data = *data->content.float32;
        cantools_kwp2000rx_pack(txMsgData, &can_datastore.kwp2000rx);
        CAN_sendMessage(CANA_BASE, CANTOOLS_KWP2000RX_TX_MAILBOX, CANTOOLS_KWP2000RX_LENGTH, txMsgData);
#endif
        return;
    }
    // VARIABLE32: 83 <= yy <= 86
    //            B0 <= yy <= B2
    if (       (((data->subfunction >= 0x83) && (data->subfunction <= 0x86)) ||
                     ((data->subfunction >= 0xB0) && (data->subfunction <= 0xB2))) && (data->length == 3) )
    {
        uint32_t ret = Sid21_Uint32DataReading(data->subfunction, data->content.part1);
#ifndef USE_DRIVERLIB
        // tx_mbox->MDL.all = 0xf1066100 | data->subfunction;
        tx_mbox->MDL.all = (((uint32_t)board_parameters.kwp2000address_tester & 0xff) << 24) | 0x00066100 | data->subfunction; // 0xf1066100;
        tx_mbox->MDH.all = ret;
        pECanaRegs->CANTRS.all = 0x1L << tx_id_mbox;
#else
        can_datastore.kwp2000rx.kwp2000_rx_address = board_parameters.kwp2000address_tester;
        can_datastore.kwp2000rx.kwp2000_rx_length = 6;
        can_datastore.kwp2000rx.kwp2000_rx_service = 0x61;
        can_datastore.kwp2000rx.kwp2000_rx_subfunction = data->subfunction;
        can_datastore.kwp2000rx.kwp2000_rx_data = ret;
        cantools_kwp2000rx_pack(txMsgData, &can_datastore.kwp2000rx);
        CAN_sendMessage(CANA_BASE, CANTOOLS_KWP2000RX_TX_MAILBOX, CANTOOLS_KWP2000RX_LENGTH, txMsgData);
#endif
        return;
    }
    // VARIABLE16: 92 <= yy <= 99
    if ( (data->subfunction >= 0x92) && (data->subfunction <= 0x99) && (data->length == 3) )
    {
        uint16_t ret = Sid21_Uint16DataReading(data->subfunction, data->content.part1);
#ifndef USE_DRIVERLIB
        // tx_mbox->MDL.all = 0xf1046100 | data->subfunction;
        tx_mbox->MDL.all = (((uint32_t)board_parameters.kwp2000address_tester & 0xff) << 24) | 0x00046100 | data->subfunction; // 0xf1046100;
        tx_mbox->MDH.word.LOW_WORD = 0;
        tx_mbox->MDH.word.HI_WORD = ret;
        pECanaRegs->CANTRS.all = 0x1L << tx_id_mbox;
#else
        can_datastore.kwp2000rx.kwp2000_rx_address = board_parameters.kwp2000address_tester;
        can_datastore.kwp2000rx.kwp2000_rx_length = 4;
        can_datastore.kwp2000rx.kwp2000_rx_service = 0x61;
        can_datastore.kwp2000rx.kwp2000_rx_subfunction = data->subfunction;
        can_datastore.kwp2000rx.kwp2000_rx_data = (uint32_t)ret << 16;
        cantools_kwp2000rx_pack(txMsgData, &can_datastore.kwp2000rx);
        CAN_sendMessage(CANA_BASE, CANTOOLS_KWP2000RX_TX_MAILBOX, CANTOOLS_KWP2000RX_LENGTH, txMsgData);
#endif
        return;
    }
}

/// Run the bootloader.
/// Implements the BSW state APPL_STATE_LAUNCH_BOOTLOADER.
/// The appl get into this state in case of:
/// - Failure of the global check of the CRC (i.e. check of of all segments).
/// - Diagnostic command from external tool that requires the start of bootloader. Used to reprogram the application.
void RunBootloader(void)
{
    extern uint32 boot_key_start;     ///<

    uint32 * boot_key = (uint32*)(&boot_key_start);

    DINT;

    EALLOW;
    pECanaRegs->CANME.all = 0U;
    pECanaRegs->CANMD.all = 0U;
    Cla1Regs.MCTL.bit.HARDRESET = 1;
    asm( " RPT #7 || NOP");
    EDIS;

    if (bootloaderDescriptor.entryPoint != 0xFFFFFFFFL)           // Se il bootloader � presente ... (se si programma col JTAG il bootloader non � presente)
    {
        *boot_key = BOOTLOADER_BOOT_KEY;                            // Write the bootkey to prevent the bootloader from restarting the application
        ( (void (*)(void))(bootloaderDescriptor.entryPoint) )();  // launch bootloader
    }

    // Code never reaches here, because the jump can not return. The following infinite loop is only for robustness.
    while(1)
        ;
}

/**
 * @brief   Return the variable value selected with the rLI provided.
 * @param   rLI         Used to identify a specific variable.
 * @param   part        Used to identify a specific part of variable (if available).
 * @return  uint16      Value of the variable selected with rLI.
 * @note    The following rLI are valid:
 *          0x94 - Software Identifier [swId]
 *          0x95 - Software Version [swVer]
 *          0x96 - Number of Scooter Key On []
 *          0x97 - Number of ReCharge Key On []
 *          0x98 - BootLoader Version []
 *          0x99 - Hardware Identifier [hwId]
 */
static uint16_t Sid21_Uint16DataReading(uint16_t rLI, uint16_t part)
{
    uint16_t  ret = 0;
    const FlashSegmentDescriptorType *segment = part < SEGMENT_LAST ? all_descriptors[part] : NULL;

    switch( rLI )
    {
        case 0x92:
            ret = segment ? segment->segmentId : (uint16)-1;
            break;
        case 0x94:
            ret = segment ? segment->swId : (uint16)-1;
            break;
        case 0x95:
            ret = segment ? segment->segmentVersion : (uint16)-1;
            break;
        case 0x96:
            ret = segment ? segment->minLoaderVers: (uint16)-1;
            break;
        case 0x99:
            ret = segment ? segment->hwId : (uint16)-1;
            break;
    }
    return ret;
}

/**
 * @brief   Return the variable value selected with the rLI provided.
 * @param   rLI         Used to identify a specific variable.
 * @param   part        Used to identify a specific part of variable (if available).
 * @return  uint32      Value of the variable selected with rLI.
 * @note    The following rLI are valid:
 *          0xB0 - [HMI mode|VMS status|BMS status|Knob status]
 *          0xB1 - [Knob Calib status|EM phasing status|Key status|Power Grid status|....]
 *          0xB2 - [Torque limitation|Recharge limitation]
 *          0x83 - Serial Number of Inverter
 *          0x84 - Hardware Version
 *          0x85 - Number of Scooter Key On []
 *          0x86 - Number of ReCharge Key On []
 */
static uint32_t Sid21_Uint32DataReading(uint16_t rLI, uint16_t part)
{
    uint32  ret = 0x00000000;
    const FlashSegmentDescriptorType *segment = part < SEGMENT_LAST ? all_descriptors[part] : NULL;

    switch( rLI )
    {
        case 0xB0: // reading the product_code in descriptor (using a progressive read until char \0)
            ret = segment ? get_part(segment->product_code) : 0L;
            break;
        case 0xB1:
            ret = segment ? get_part(segment->swVersion) : 0L;
            break;
        case 0xB2:
            ret = segment ? segment->crc : (uint32)-1;
            break;
        case 0x83:
            ret = segment ? segment->date : (uint32)-1;
            break;
        case 0x84:
            // ret = calib_version_hw;
            break;
        case 0x85:
            // ret = nVVars.vehicle_status.keyOnCounter;
            break;
        case 0x86:
            // ret = nVVars.vehicle_status.chargeOnCounter;
            break;
    }
    return ret;
}

