///**
// *
// * serial protocol
// *
// * driverlib is better than using anonymous mysterious implicit accesses to cryptic registers
// *
// */
//
//
//#include "serial_protocol.h"
//#include "pwm_charge_fsm.h"
//
//#include <assert.h>
//#include <string.h>
//#include <stdio.h>
//
//#include "device.h"
//#include "drv/scidrv/powermeter.h"
//#include "drv/adcdrv/adcdrv.h"
//#include "drv/spiadrv/mfrc522.h"
//#include "drv/timerdrv/timerdrv.h"
//
//#include "serialization.h"
//#include "bsw/Configuration/configuration.h"
//#include "Utilities.h"
//
//#define QUEUE_DATA_TYPE uint16_t
//#include "drv/queue/queue.h"
//
//typedef enum {
//    RESPONSE_MESSAGE_OK=0,
//    RESPONSE_MESSAGE_TODO=1,
//    RESPONSE_MESSAGE_FAILED=2,
//    RESPONSE_MESSAGE_PROTOCOL_ERROR=3,
//    RESPONSE_MESSAGE_NOT_APPLICABLE=4,
//    RESPONSE_WARNING=5,
//} response_message_t;
//
//#define SERIAL_QUEUE_SIZE 0x100
///* Prototypes */
//
//
//__interrupt void scibRxISR(void);
//__interrupt void scibTxISR(void);
//
//#ifdef COMM_UART
//
//STATIC bool flag_needs_restart = false;
//
///**
// * program a dsp reset (postponed by 1 sec)
// */
//void reset_dsp() {
//    flag_needs_restart = true;
//}
//
//
//STATIC uint16_t serial_store[SERIAL_QUEUE_SIZE];
//
//
///* Globals */
//STATIC struct {
//    uint16_t message[200];
//    int length;
//    messages_id_t id; //  = SERIAL_MESSAGE_INCOMPLETE;
//    uint16_t counter;
//} store_last_command = { .length = 0U, .id = SERIAL_MESSAGE_INCOMPLETE };
//STATIC queue_t serial_queue = {0, 0, SERIAL_QUEUE_SIZE, serial_store};
//STATIC void send_acknowledge_response(uint16_t message_counter, uint16_t response);
//STATIC void sci_safety_check();
///**
// * Make SCI_writeByteArray thread (interrupt) safe
// */
//void ThreadSafe_SCI_writeByteArray(uint32_t base, uint16_t * array,
//                   uint16_t length) {
//    queue_write_multi(&serial_queue, array, length>>1); // length in bytes (array of words)
//    SCI_enableInterrupt(SCIB_BASE, SCI_INT_TXFF);
//}
//
//void Scib_init(void) {
//
//    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_SCIB);
//
//    //
//    // Map the ISR to the wake interrupt.
//    //
//    Interrupt_register(INT_SCIB_TX, scibTxISR);
//    Interrupt_register(INT_SCIB_RX, scibRxISR);
//
//    //
//    // Initialize SCIB and its FIFO.
//    //
//    SCI_performSoftwareReset(SCIB_BASE);
//
//    //
//    // Configure SCIB for echoback.
//    //
//    SCI_setConfig(SCIB_BASE, DEVICE_LSPCLK_FREQ, 250000ul, (SCI_CONFIG_WLEN_8 | // 115200, 19200
//                                             SCI_CONFIG_STOP_ONE |
//                                             SCI_CONFIG_PAR_NONE));
//
//    SCI_resetChannels(SCIB_BASE);
//    SCI_clearInterruptStatus(SCIB_BASE, SCI_INT_TXFF | SCI_INT_RXFF);
//    SCI_enableFIFO(SCIB_BASE);
//    SCI_enableModule(SCIB_BASE);
//    SCI_performSoftwareReset(SCIB_BASE);
//
//    //
//    // Set the transmit FIFO level to 0 and the receive FIFO level to 2.
//    // Enable the TXFF and RXFF interrupts.
//    //
//    SCI_setFIFOInterruptLevel(SCIB_BASE, /* SCI_FIFO_TXFULL */ SCI_FIFO_TX0, SCI_FIFO_RX1);
//    SCI_enableInterrupt(SCIB_BASE, SCI_INT_RXFF|SCI_INT_RXERR|SCI_INT_FE|SCI_INT_OE|SCI_INT_PE);
//
////    //
////    // Send starting message.
////    //
////    msg = "\r\n\n\nHello World!\0";
////    SCI_writeCharArray(SCIB_BASE, (uint16_t*)msg, 17);
////    msg = "\r\nYou will enter a character, and the DSP will echo it back!\n\0";
////    SCI_writeCharArray(SCIB_BASE, (uint16_t*)msg, 62);
//
//    //
//    // Clear the SCI interrupts before enabling them.
//    //
//    SCI_clearInterruptStatus(SCIB_BASE, SCI_INT_TXFF | SCI_INT_RXFF);
//
//    //
//    // Enable the interrupts in the PIE: Group 9 interrupts 1 & 2.
//    //
//    Interrupt_enable(INT_SCIB_RX);
//    Interrupt_enable(INT_SCIB_TX);
//    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP9);
//}
//
//// static uint16_t m_serial_message_id=0;
//#define NEXT_SERIAL_ID() (m_serial_message_id = (m_serial_message_id+1)%0x7F)
//
//void serial_send_swiped_rfid_code(const Uid *uid)
//{
//    void *pbundle=NULL;
//    uint16_t length=0;
//    const uint16_t wsize = sizeof(Uid) - 3; // remove last fields "worktime" + "sak" not part of real uid
//
//    serialize(
//            SERIAL_MESSAGE_JUST_SWIPED_RFID_CODE, (void*)uid, wsize, // INPUT
//            &pbundle, &length                                        // OUTPUT
//            );
//
//    ThreadSafe_SCI_writeByteArray(SCIB_BASE, pbundle, length);
//}
//
//void serial_mqtt_emit_event(alarm_id_t error, int alarm_param)
//{
//    event_t event = {
//        .id=error,
//        .param=alarm_param
//    };
//
//    void *pbundle=NULL;
//    uint16_t length=0;
//    const uint16_t wsize = sizeof(event_t);
//
//    serialize(
//            SERIAL_MESSAGE_EVENT, &event, wsize, // INPUT
//            &pbundle, &length                   // OUTPUT
//            );
//
//    // ThreadSafe_SCI_writeByteArray(SCIB_BASE, (uint16_t*)&event, (sizeof(event.header) + sizeof(event.event)) * 2);
//
//    // BLOCKING CALL! return when data is all in the FIFO, waiting when FIFO full
//    // better solution using interrupt, saving data as global data
//    ThreadSafe_SCI_writeByteArray(SCIB_BASE, pbundle, length);
//}
//
///**
// *
// */
//void serial_mqtt_emit_system_info()
//{
//    system_info_t system_info = {
//        .wallbox_rated_power=conf.wallbox_rated_power,  // yes
//        .meter_power_rating=conf.meter_power_rating,
//        .facility_configuration={
//                                 .is_wallbox_ac=true,
//                                 .inverter_presence = conf.inverter_presence,
//                                 .is_triphase = conf.phase_is_triphase,
//                                 .is_ongrid = false,
//                                 .new_pv = false,
//                                 .has_dc_recharge = false,
//        },
//        .wallbox_type={
//                       .has_mid=conf.has_car_powermeter_mid,
//                       .is_triphase=conf.phase_is_triphase,
//                       .is_presa=conf.has_plug_lockengine,
//                       .has_simcard=false,
//        },
//    };
//
//    // override trifase with actual value
//    system_info.wallbox_type.is_triphase = conf.phase_is_triphase; // yes
//
//    void *pbundle=NULL;
//    uint16_t length=0;
//    const uint16_t wsize = sizeof(system_info_t);
//
//    serialize(
//            SERIAL_MESSAGE_SYSTEM_INFO, &system_info, wsize, // INPUT
//            &pbundle, &length                               // OUTPUT
//            );
//
//    ThreadSafe_SCI_writeByteArray(SCIB_BASE, pbundle, length);
//}
//
///**
// * task for manage MQTT periodic operations
// * called every #TELEMETRY_POLLING_PERIOD (sec)
// */
//void serial_mqtt_polling_task()
//{
//    static uint32_t counter = 0;
//
//    // every <conf> seconds
//    if (counter++ >= conf.polling_period_realtime_mqtt_data) {
//        counter = 0;
//
//        float power=0, currentR=0, currentS=0, currentT=0, voltage=0;
//        get_drawing_power_to_vehicle(&power, &currentR, &currentS, &currentT,
//                                     &voltage);
//
//        uint16_t wallbox_state=0;
//        uint32_t worktime=0;
//
//        get_worktime_wallbox_state(&wallbox_state, &worktime);
//
//        // send cyclic telemetry messages
//        telemetry_t telemetry = {
//            .domestic_power=powermeter_data[PM_ACTIVE_POWER].value + powermeter_data[PM_ACTIVE_POWER_PHASE2].value + powermeter_data[PM_ACTIVE_POWER_PHASE3].value, // float power draws by the domestic loads
//            .wallbox_power= ((power>200.0) ? power : (voltage * ((currentR > 0.2F ? currentR : 0.0F) + (currentS > 0.2F ? currentS : 0.0F) + (currentT > 0.2F ? currentT : 0.0F)))) ,                                   // float power draws by the vehicle
//            .wallbox_currentR = (currentR > 0.2F ? currentR : 0.0F), // float current on phase R or line
//            .wallbox_currentS = (currentS > 0.2F ? currentS : 0.0F), // float current on phase S
//            .wallbox_currentT = (currentT > 0.2F ? currentT : 0.0F), // float current on phase T
//            .wallbox_voltage=voltage,                               // float voltage on the vehicle plug
//            .active_user={0},                                       // uint16_t uid of the active user
//            .active_user_size=0,
//            .worktime=worktime,                                     // uint32_t time since the rfid-logon (seconds)
//            .last_charge_cycle_energy=last_charge_cycle_energy_consumed,// float energy used on the last charge cycle last_charge_cycle_E_consumed
//            .temperature=adc_read.byname.temp_an_1,                 // float [degree]
//            .wallbox_state=wallbox_state,                           // uint16_t
//        };
//
//        if (get_recharge_enabled()) {
//            memcpy(telemetry.active_user, (void*)uid.uidbyte, 10);
//            telemetry.active_user_size = uid.size;
//        } else {
//            memset(telemetry.active_user, 0, 10);
//            telemetry.active_user_size = 0;
//        }
//
//        void *pbundle=NULL;
//        uint16_t length=0;
//        const uint16_t wsize = sizeof(telemetry_t);
//
//        serialize(
//                SERIAL_MESSAGE_TELEMETRY, &telemetry, wsize, // INPUT
//                &pbundle, &length                           // OUTPUT
//                );
//
//        ThreadSafe_SCI_writeByteArray(SCIB_BASE, pbundle, length);
//
//        // ThreadSafe_SCI_writeByteArray(SCIB_BASE, (uint16_t*)&telemetry, (sizeof(telemetry.header) + sizeof(telemetry.telemetry)) * 2);
//    }
//}
//
//STATIC Uid *command_to_uid(const uint32_t *param, int length)
//{
//    static Uid uid;
//    uid.sak = 0; // not used by caller
//    uid.size = length;
//    int i;
//    for (i=0; i<length; i++) {
//        uid.uidbyte[i] = __byte((int*)param, i);
//    }
//    return &uid;
//}
//
// void apply_configuration_after_change(configuration_id_t id) {
//     void led_reset_color(void);
//    switch (id) {
//    case CONFIG_LED_INTENSITY_FACTOR:
//        led_reset_color(); // apply saved color when brightness factor changes
//        break;
//    case CONFIG_HAS_DOMESTIC_POWERMETER:
//        powermeter_data[PM_VOLTAGE].value = 0;
//        powermeter_data[PM_VOLTAGE_PHASE2].value = 0;
//        powermeter_data[PM_VOLTAGE_PHASE3].value = 0;
//        powermeter_data[PM_CURRENT].value = 0;
//        powermeter_data[PM_CURRENT_PHASE2].value = 0;
//        powermeter_data[PM_CURRENT_PHASE3].value = 0;
//        powermeter_data[PM_ACTIVE_POWER].value = 0;
//        powermeter_data[PM_ACTIVE_POWER_PHASE2].value = 0;
//        powermeter_data[PM_ACTIVE_POWER_PHASE3].value = 0;
//        break;
//    case CONFIG_HAS_CAR_POWERMETER_MID:
//        powermeter_data[PM2_VOLTAGE].value = 0;
//        powermeter_data[PM2_VOLTAGE_PHASE2].value = 0;
//        powermeter_data[PM2_VOLTAGE_PHASE3].value = 0;
//        powermeter_data[PM2_CURRENT].value = 0;
//        powermeter_data[PM2_CURRENT_PHASE2].value = 0;
//        powermeter_data[PM2_CURRENT_PHASE3].value = 0;
//        powermeter_data[PM2_ACTIVE_POWER].value = 0;
//        powermeter_data[PM2_ACTIVE_POWER_PHASE2].value = 0;
//        powermeter_data[PM2_ACTIVE_POWER_PHASE3].value = 0;
//        break;
//    default:
//        break;
//    }
//}
//
//response_message_t execute_configuration_set(const void *bundle, int length)
//{
//    const uint16_t *linked_data = bundle;
//    int size;
//    while (length>0) {
//        size = configuration_set_byid((configuration_id_t)*linked_data, (uint16_t*)(1 + linked_data));
//        if (size <= 0) return RESPONSE_MESSAGE_PROTOCOL_ERROR;
//        apply_configuration_after_change((configuration_id_t)*linked_data);
//        linked_data += 1 + (size>>1);
//        length = length - (2 + size); //
//    }
//    return RESPONSE_MESSAGE_OK;
//}
//
//response_message_t execute_serial_command(command_t *command, int length)
//{
//    bool pause_start_stop_rfid_user(int param); // don't mess with include
//
//    response_message_t ret = RESPONSE_MESSAGE_TODO;
//    bool ok=false;
//
//    switch (command->id) {
//    case aziona_wallbox:
//        ok = pause_start_stop_rfid_user(command->param[0]);
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//    case prenota_wallbox:
//        ret = RESPONSE_MESSAGE_TODO;
//        break;
//    case annulla_prenotazione:
//        ret = RESPONSE_MESSAGE_TODO;
//        break;
//    case imposta_potenza_massima:
//        conf.meter_power_rating = command->param[0];
//        ret = RESPONSE_MESSAGE_OK;
//        break;
//    case aggiungi_utente_autorizzato:
//        ok = conf_rfid_add(command_to_uid(command->param, length - 4)); // remove id from length calculation
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//    case rimuovi_utente_autorizzato:
//        ok = conf_rfid_remove(command_to_uid(command->param, length - 4)); // remove id from length calculation
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//    case funzionamento_potenza_fissa:
//        conf.enable_fixed_power_inhibit_mid = (bool)command->param[0];
//        ret = RESPONSE_MESSAGE_OK;
//        break;
//    case abilita_disabilita_controllo_rfid:
//        enable_rfid_reader((bool)command->param[0]);
//        ret = RESPONSE_MESSAGE_OK;
//        break;
//    case abilita_disabilita_funzione_load_balancing:
//        ret = RESPONSE_MESSAGE_TODO;
//        break;
//    case abilita_disabilita_ocpp:
//        ret = RESPONSE_MESSAGE_TODO;
//        break;
//    case abilita_disabilita_modbus:
//        ret = RESPONSE_MESSAGE_TODO;
//        break;
//    case aggiorna_firmware:
//        ret = RESPONSE_MESSAGE_TODO;
//        break;
//    case aggiorna_software:
//        ret = RESPONSE_MESSAGE_TODO;
//        break;
//    case richiedi_info:
//        serial_mqtt_emit_system_info();
//        ret = RESPONSE_MESSAGE_OK;
//        break;
//    case reset_allarmi:
//        ok = reset_alarms_restore_to_normal_condition();
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//
//    // WEB PAGE MESSAGES
//    case please_swipe_rfid:
//    case scommand_swipe_rfid:
//        ok = start_swipe_new_card();
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//    case scommand_aggiungi_rfid:
//        ok = conf_rfid_add(command_to_uid(command->param, length - 4)); // remove id from length calculation
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//    case scommand_rimuovi_rfid:
//        ok = conf_rfid_remove(command_to_uid(command->param, length - 4)); // remove id from length calculation
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//    case scommand_rimuovi_tutti_rfid:
//        ok = conf_rfid_remove_all(); // remove all rfid codes
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//    case scommand_aggiorna_tutte_rfid:
//        ret = RESPONSE_MESSAGE_NOT_APPLICABLE;
//        break;
//    case scommand_check_empty_rfid_storage:
//        ok = conf_rfid_is_empty();
//        ret = ok ? RESPONSE_MESSAGE_OK : RESPONSE_MESSAGE_FAILED;
//        break;
//
//    // MC ITSELF
//    case mccommand_start: // MC has started
//        start_pwm_fsm();
//        ret = RESPONSE_MESSAGE_OK;
//        break;
//    case mccommand_restart: // MC has required restart
//        flag_needs_restart = true;
//        ret = RESPONSE_MESSAGE_OK;
//        break;
//    case mccommand_configuration_set:
//        ret = execute_configuration_set(command->param, length - 4);
//        break;
//
//    case scommand_login_rfid:
//        if (pwm_is_waiting_rfid_card() && conf.has_rfid_reader) {
//            Uid *uid = command_to_uid(command->param, length - 4); // remove id from length calculation
//            // if (conf_rfid_is_enabled(uid)) {
//                // ok = conf_rfid_add(uid);
//                ret = RESPONSE_MESSAGE_OK;
//                debug_force_rfid_authenticated((void*)uid);
//            // } else {
//            //     ret = RESPONSE_MESSAGE_FAILED;
//            // }
//        } else {
//            ret = RESPONSE_MESSAGE_NOT_APPLICABLE; // command valid only while waiting rfid card
//        }
//        break;
//
//    // END OF SWITCH
//
//    default:
//        ret = RESPONSE_MESSAGE_PROTOCOL_ERROR;
//        break;
//    }
//
//    return ret;
//}
//
//
////
//// scibTxISR - Disable the TXFF interrupt and print message asking
////             for two characters.
////
//#pragma CODE_SECTION(scibTxISR, "ramfuncs")
//__interrupt void scibTxISR(void)
//{
//    if ((SCI_getTxFIFOStatus(SCIB_BASE) == SCI_FIFO_TX0) && queue_empty(&serial_queue)) {
//        //
//        // Disable the TXRDY interrupt.
//        //
//        SCI_disableInterrupt(SCIB_BASE, SCI_INT_TXFF);
//    } else {
//
//        // while ((SCI_getTxFIFOStatus(SCIB_BASE) < SCI_FIFO_TX14) /* enough space for 2 bytes */ &&
//        if (!queue_empty(&serial_queue)) {
//            uint16_t next = queue_read(&serial_queue);
//            SCI_writeByteArray(SCIB_BASE, &next, 2);
//        }
//    }
//
//    // Clear the SCI TXFF interrupt and acknowledge the PIE interrupt.
//    SCI_clearInterruptStatus(SCIB_BASE, SCI_INT_TXFF);
//
//    //
//    // Acknowledge the PIE interrupt.
//    //
//    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP9);
//}
//
////
//// scibRxISR - Read two characters from the RXBUF and echo them back.
////
//#pragma CODE_SECTION(scibRxISR, "ramfuncs")
//interrupt void scibRxISR(void)
//{
//    messages_id_t message_id;
//    void *pmessage;
//    int length = 0;
//    uint16_t message_counter;
//
//    if (SCI_getRxStatus(SCIB_BASE) & (SCI_RXSTATUS_ERROR | SCI_RXSTATUS_PARITY | SCI_RXSTATUS_OVERRUN | SCI_RXSTATUS_FRAMING | SCI_RXSTATUS_BREAK)) {
//        SCI_resetRxFIFO(SCIB_BASE);
//        deserialize(0, NULL, NULL, NULL);
//        emit_error(ERROR_I2C, SCI_getRxStatus(SCIB_BASE));
//    } else {
//
//        while ((SCI_getRxFIFOStatus(SCIB_BASE) != SCI_FIFO_RX0) && (length == 0 /* end of serialization */)) {
//            length = deserialize(                               // return true when message completed
//                    SCI_readCharNonBlocking(SCIB_BASE),         // INPUT
//                    (uint16_t*)&message_id,                     // OUTPUT
//                    &pmessage,
//                    &message_counter
//                    );
//        }
//    }
//
//    if (SCI_getOverflowStatus(SCIB_BASE) || (
//            ((length>0) &&
//                (
//                        (length <= 6) ||
//                        (((length+1) / 2) >= sizeof(store_last_command.message))
//                )
//            )
//    )) {
//        // ERROR!
//        // assert(false);
//        ASSERT_EMIT(false);
//        debug_printf("overflow or buffer corrupted! length=%d\n", length);
//        length = 0;
//        DELAY_US(100);
//        SCI_resetRxFIFO(SCIB_BASE);
//        deserialize(0, NULL, NULL, NULL);
//    }
//
//    if (length > 6) { // end of serialization => trigger serial_command_message_task
//        length -= 6; // remove header
//        memset(store_last_command.message, 0, sizeof(store_last_command.message));
//        memcpy(store_last_command.message, (const void*)pmessage, (length+1) / 2);
//        store_last_command.length = length;
//        store_last_command.id = message_id;
//        store_last_command.counter = message_counter;
//    }
//
////
////    send_acknowledge_response(message_counter, reponse);
//
//    // Clear the SCI RXFF interrupt and acknowledge the PIE interrupt.
//    SCI_clearInterruptStatus(SCIB_BASE, SCI_INT_RXFF);
//    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP9);
//}
//
//STATIC void send_acknowledge_response(uint16_t message_counter, uint16_t response) {
//    struct {
//        uint16_t counter;
//        uint16_t response;
//    } answer = {.counter=message_counter, .response=response};
//    void *pbundle=NULL;
//    uint16_t length=0;
//
//    serialize(
//            SERIAL_MESSAGE_RESPONSE, &answer, sizeof(answer), // INPUT
//            &pbundle, &length                                 // OUTPUT
//            );
//
//    ThreadSafe_SCI_writeByteArray(SCIB_BASE, pbundle, length);
//}
//
///**
// * manage serial commands
// *
// * called every 1 mseconds
// */
//void serial_command_message_task() {
//    response_message_t response;
//    extern volatile bool flag_wait_ack_reset_factory_default;
//
//    sci_safety_check();
//
//    if (flag_needs_restart) {
//        if (timerdrv_timeout(1000)) { // wait 1 sec for ack message to flush
//            // reset the board!
//            SysCtl_resetDevice(); // device is rebooting...
//        }
//    }
//
//    if (store_last_command.id != SERIAL_MESSAGE_INCOMPLETE) {
//        switch (store_last_command.id) {
//        case SERIAL_MESSAGE_COMMAND:
//            response = execute_serial_command((void*)&store_last_command.message[0], store_last_command.length);
//            send_acknowledge_response(store_last_command.counter, response);
//            break;
//        case SERIAL_MESSAGE_ACK:
//            // here manages the acknowledges
//            // store_last_command.message, store_last_command.length
//
//            // by now: use the acknowledge only for reset factory default command
//            flag_wait_ack_reset_factory_default = true;
//            break; // not passing here...
//        default:
//            ASSERT_EMIT(false); // Error, unknown command!
//            send_acknowledge_response(store_last_command.counter, RESPONSE_MESSAGE_PROTOCOL_ERROR);
//            break;
//        }
//        store_last_command.id = SERIAL_MESSAGE_INCOMPLETE;
//    }
//}
//
///**
// * check for errors on serial peripheral
// * - SCI_RXSTATUS_PARITY     - Parity error
// * - SCI_RXSTATUS_OVERRUN    - Overrun error
// * - SCI_RXSTATUS_FRAMING    - Framing error
// * - SCI_RXSTATUS_BREAK      - Break detect
// * - SCI_RXSTATUS_READY      - Receiver ready
// * - SCI_RXSTATUS_ERROR      - Receiver error
// *
// * NOTE: SCI receiver error flag.
// *  The RX ERROR flag indicates that one of the error flags in the
// *  receiver status register is set. RX ERROR is a logical OR of the
// *  break detect, framing error, overrun, and parity error enable flags
// *  (bits 5-2: BRKDT, FE, OE, and PE).
// *  A 1 on this bit will cause an interrupt if the RX ERR INT ENA bit
// *  (SCICTL1.6) is set. This bit can be used for fast error-condition
// *  checking during the interrupt service routine. This error flag cannot
// *  be cleared directly it is cleared by an active SW RESET or by a system reset.
// *  Reset type: SYSRSn
// *   0h (R/W) = No error flags set
// *   1h (R/W) = Error flag(s) set
// */
//STATIC void sci_safety_check() {
//    static uint32_t persistency = 0;
//
//    if ((SCI_getRxStatus(SCIB_BASE) & SCI_RXSTATUS_ERROR) != 0) {
//        persistency++;
//    } else {
//        persistency=0;
//    }
//
//    if (persistency > 50) { // reset after 50 msec
//        // DEBUG_SoftwareBreakpoint;
//        SCI_performSoftwareReset(SCIB_BASE);
//        SCI_enableInterrupt(SCIB_BASE, SCI_INT_RXFF);
//        deserialize(0, NULL, NULL, NULL);
//        persistency=0;
//    }
//}
//
//
//#endif
