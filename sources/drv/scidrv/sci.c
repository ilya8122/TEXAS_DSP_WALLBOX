#include "driverlib/gpio.h"
#include "portdrv.h"

#pragma diag_suppress 303 // avoid typedef redefined warning
#include "sci.h"
#pragma diag_default 303

#define CALC_SCI_BAUDRATE(rate)         (uint16_t)((22500000ul /* Hz */ / (rate /* bit/s */ * 8ul)) - 1)
// #define BAUD_RATE                       (1171)       // 1171 = (22.5 MHz / (2400 * 8)) - 1; 45 MHz = SYSCLK/4; 2400 = sci baud rate
// #define BAUD_RATE                       (292)       // 292 = (22.5 MHz / (9600 * 8)) - 1; 45 MHz = SYSCLK/4; 9600 = sci baud rate
// #define BAUD_RATE                       CALC_SCI_BAUDRATE(19200)

#define TIMEOUT_8_MS_AT_100_US          (80)        // 4ms@100us
#define TIMEOUT_50_MS_AT_100_US         (500)       // 50ms@100us

bool sending_data_flag = false; //!< true quando sto inviando sci message
int read_data_number=0;
Uint32 read_timer = 0;
Uint16 counter = 0;

Uint16 data_to_send[DATA_TO_SEND_MAX];
Uint16 read_data_buffer[DATA_TO_READ_MAX];
rec_msg_t serial_status=SERIAL_IDLE;

static volatile struct SCI_REGS *sciregs;
STATIC int modbus_peripheral = 0;

void set_modbus_peripheral(int new_modbus_peripheral) {
    modbus_peripheral = new_modbus_peripheral;
}

int get_modbus_peripheral() {
    return modbus_peripheral;
}

STATIC void read_serial_data(void);

static enable_power_meter_domestic(rec_msg_t serial_status) {
    //!< enable domestic power-meter
    GPIO_writePin(GPIO_MODBUS_485_DE_ISOLATED_DOMESTIC, serial_status == SERIAL_SET_DE); // attivo alto
    GPIO_writePin(GPIO_MODBUS_485_RE_ISOLATED_DOMESTIC, serial_status != SERIAL_CLR_DE); // attivo basso
}

static enable_power_meter_car(rec_msg_t serial_status) {
    //!< enable car power-meter
    GPIO_writePin(GPIO_MODBUS_485_DE_INT, serial_status == SERIAL_SET_DE); // attivo alto
    GPIO_writePin(GPIO_MODBUS_485_RE_INT, serial_status != SERIAL_CLR_DE); // attivo basso
}

/**
 * selezione periferica modbus
 */
static void select_modbus_peripheral(int modbus_peripheral, rec_msg_t serial_status) {

    switch (modbus_peripheral) {
    case POWERMETER_DOMESTIC:
        enable_power_meter_car(SERIAL_IDLE);
        enable_power_meter_domestic(serial_status);
        break;

    case POWERMETER_CAR:
        enable_power_meter_domestic(SERIAL_IDLE);
        enable_power_meter_car(serial_status);
        break;
    }
}

void sci_var_init(void){
    int i=0;

    for(i=0; i<DATA_TO_SEND_MAX; i++){
        data_to_send[i] = 65 + i;
    }

    for(i=0;i<DATA_TO_READ_MAX;i++) {
          read_data_buffer[i] = 0;
    }

    read_data_number=0;
    sending_data_flag = false;
    serial_status = SERIAL_IDLE;
    counter = 0;
    read_timer = 0;
}

/**
 * Initialize serial line
 * used by modbus powermeters
 */
void Sci_modbus_init(volatile struct SCI_REGS *_sciregs, uint16_t baudrate)
{
    uint16_t BAUD_RATE = CALC_SCI_BAUDRATE(baudrate);

    sciregs = _sciregs;

    sciregs->SCIFFTX.all=0xE040;    // SCIRST =1 ,SCIFFENA=1,TXFIFO RESET =1,TXFFST4=0 ,TXFFINT FLAG=0;
    sciregs->SCIFFRX.all=0x2044;    // RXFIFO RESET =1,RXFFINT=0,RXFFIL4=0
    sciregs->SCIFFCT.all=0x0000;

    sciregs->SCICCR.all = 0x0007;   // 1 stop bit,  No loopback
                                    // No parity,8 char bits,
                                    // async mode, idle-line protocol
    sciregs->SCICTL1.all = 0x00003; // enable TX, RX, internal SCICLK,
                                    // Disable RX ERR, SLEEP, TXWAKE
    sciregs->SCICTL2.all = 0x0000;

    sciregs->SCIHBAUD = (BAUD_RATE & 0xFF00) >> 8;
    sciregs->SCILBAUD = (BAUD_RATE & 0x00FF);

    sciregs->SCICTL1.all =0x0023;     // Relinquish SCI from Reset
}

/**
 * gestione macchina a stati seriale SCI usata per connessioni MODBUS
 *
 * variabili globali:
 *
 *   sending_data_flag:
 *      true quando sci in stato running
 *
 *   read_data_number, read_data_buffer:
 *      buffer e numero di dati letti da periferica modbus
 *
 *   data_to_send:
 *      dati da inviare alla periferica
 *
 */
void fsm_sci_modbus_serial(void){
    bool entry;
    static rec_msg_t old_serial_status=(rec_msg_t)-1;
    static Uint16 element_index = 0;

    entry = old_serial_status != serial_status;
    old_serial_status = serial_status;

    switch (serial_status) {

        case SERIAL_IDLE:

            select_modbus_peripheral(modbus_peripheral, SERIAL_IDLE);

            if(sending_data_flag){
                read_data_number = 0;
                serial_status = SERIAL_SET_DE;
            }
            break;

        case SERIAL_SET_DE:
            if (entry) {
                select_modbus_peripheral(modbus_peripheral, SERIAL_SET_DE);
            } else {
                element_index = 0;
                serial_status = SERIAL_SEND_DATA;

                sciregs->SCIFFRX.bit.RXFIFORESET = 0;
                sciregs->SCIFFRX.bit.RXFIFORESET = 1;
            }
            break;

        case SERIAL_SEND_DATA:
            if (element_index < DATA_TO_SEND_MAX) {
                if(sciregs->SCIFFTX.bit.TXFFST == 0){
                    sciregs->SCITXBUF = data_to_send[element_index];
                    element_index++;
                }
            } else {
                element_index = 0;
                serial_status = SERIAL_CLR_DE;
                counter = 0;
            }
            break;

        case SERIAL_CLR_DE:
            counter++;
           if(counter > TIMEOUT_8_MS_AT_100_US)
           {
               select_modbus_peripheral(modbus_peripheral, SERIAL_CLR_DE);

               sciregs->SCICTL1.bit.SWRESET = 0;
               sciregs->SCICTL1.bit.SWRESET = 1;
               sciregs->SCIFFRX.bit.RXFIFORESET = 0;
               sciregs->SCIFFRX.bit.RXFIFORESET = 1;
               serial_status = SERIAL_RECEIVE_DATA;
               counter = 0;
           }
           break;

        case SERIAL_RECEIVE_DATA:
            read_serial_data(); // read data and set read_data_number
            read_timer++;
            if(read_timer > TIMEOUT_50_MS_AT_100_US*2){
                serial_status = SERIAL_IDLE;
                read_timer = 0;
                sending_data_flag = false;

                if (read_data_number == 0) {
                    read_data_number = -1; // if buffer empty, sci peripheral not aswering
                                           // and flag -1 as "error"
                }
            }
            break;

        default:
            break;
    }
}

STATIC void read_serial_data(void) {
    while(sciregs->SCIFFRX.bit.RXFFST != 0) {
        read_data_buffer[read_data_number] = sciregs->SCIRXBUF.bit.RXDT & 0xFF;
        if (sciregs->SCIRXBUF.bit.SCIFFFE || sciregs->SCIRXBUF.bit.SCIFFPE) {
            // errore!!
            // DEBUG_SoftwareBreakpoint; // TODO:rispristinare controllo
        }
        if (read_data_number >= DATA_TO_READ_MAX) {
            DEBUG_SoftwareBreakpoint;
            read_data_number = 16;
        } else {
            read_data_number++;
        }
    }
}
