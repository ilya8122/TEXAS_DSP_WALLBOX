/*
 * serial protocol
 *
 * serial message format
 * it composed by a common header and a
 * body specific to the message type 'message_id_t'
 *
 * Every serial message wants an acknowledge message
 * to guarantee an error free data exchange.
 * the acknowledge contains same header (id and command_id) as ack'ed
 * message with the bit 'is_acknowledge' set to 1
 */

#pragma once

#include "bsw/errors/interface.h"
#include "drv/spiadrv/mifare_mfrc522.h"
#include "bsw/Configuration/rfid_configuration.h"
#include "bsw/Configuration/configuration.h"

void Scib_init(void);

void serial_mqtt_emit_event(alarm_id_t error, int alarm_param);
void serial_mqtt_polling_task();
void serial_command_message_task();
void serial_mqtt_emit_system_info();
void serial_send_swiped_rfid_code(const Uid *uid);
void reset_dsp();

typedef enum {
    SERIAL_MESSAGE_INCOMPLETE=0,
    // TX: DSP => MICROCHIP
    SERIAL_MESSAGE_EVENT=10,
    SERIAL_MESSAGE_TELEMETRY=1,
    SERIAL_MESSAGE_SYSTEM_INFO=4,
    SERIAL_MESSAGE_RESPONSE=5,
    SERIAL_MESSAGE_JUST_SWIPED_RFID_CODE=6,
    // RX: MICROCHIP => DSP
    SERIAL_MESSAGE_COMMAND=2,
    SERIAL_MESSAGE_ACK=3,   // same as serial_message_response
                            // but if needed and other side
    // SERIAL_MESSAGE_COMMAND_WEBPAGE=3,
} messages_id_t;

typedef enum {
    // messages from cloud via MqTT
    aziona_wallbox=3000,
    prenota_wallbox=3001,
    annulla_prenotazione=3002,
    imposta_potenza_massima=3003,
    aggiungi_utente_autorizzato=3004,
    rimuovi_utente_autorizzato=3005,
    funzionamento_potenza_fissa=3006,
    abilita_disabilita_controllo_rfid=3007,
    abilita_disabilita_funzione_load_balancing=3008,
    abilita_disabilita_ocpp=3009,
    abilita_disabilita_modbus=3010,
    aggiorna_firmware=3011,
    aggiorna_software=3012,
    richiedi_info=3013,
    reset_allarmi=3014,
    please_swipe_rfid=3016,

    // these come from the WebPage
    scommand_swipe_rfid = 9000,
    scommand_aggiungi_rfid = 9001,
    scommand_rimuovi_rfid = 9002,
    scommand_aggiorna_tutte_rfid = 9003,
    scommand_rimuovi_tutti_rfid = 9004,
    scommand_check_empty_rfid_storage = 9005,
    scommand_login_rfid = 9009,

    // these come from MC itself
    mccommand_start = 7000,
    mccommand_restart = 7001,
    mccommand_configuration_set = 7002,
} command_id_t;

// ################################################################################################
/**
 * facility_configuration of system, list of presence of hardware feature:
 *  0: absent/inactive
 *  1: present/active

 * or, when polarization used:
 *  0: set by hardware polarization
 *  1: present/active
 *  2: absent/inactive
 *
 */
typedef union {
    struct {
        bool inverter_presence:1; // 0: Inverter - No [0]; Si [1];
        bool is_triphase:1;       // 1: Monofase [2]; Trifase [1]; autmatic [0]
        bool is_ongrid:1;         // 2: Offgrid [0]; Ongrid [1];
        bool new_pv:1;            // 3: PV esist. [0]; Nuovo PV [1];
        bool is_wallbox_ac:1;     // 4: Wallbox Ac - No [0]; Si [1];
        bool has_dc_recharge:1;   // 5: Ricarica DC - No [0]; Si [1];
        bool reserved:2;          // 6,7: Reserved;
    };
} facility_configuration_t;

typedef struct {
    struct {
        bool is_triphase:1;       // 1: Monofase [0]; Trifase [1];
        bool is_presa:1;          // 2: Presa[0]; Cavo[1];
        bool has_mid:1;           // 3: NO [0]; SI [1];
        bool has_simcard:1;       // 4: NO [0]; SI [1];
        uint16_t reserved:12;     //
    };
} tipologia_wallbox_t;

/** ****************************************************************************
 * DSP => MICROCHIP
 *
 * serial message SERIAL_MESSAGE_EVENT
 * contains an EVENT data
 */
typedef struct {
    uint16_t id;      //! event identifier (origin was "alarm_id_t error")
    int param;        //! optional info specific to the event [optional]
} event_t;

/** ****************************************************************************
 * DSP => MICROCHIP
 *
 * serial message SERIAL_MESSAGE_SYSTEM_INFO
 * contains a TELEMETRY data:
 *  1000    MAC address                 String, info microchip, R
 *  1001    ID Impianto                 String, info microchip, R
 *  1002    Costruttore                 String, info microchip, R
 *  1003*   Configurazione macchina     1 Byte Struct bitfield, R
 *  1004*   Potenza nominale contatore  Int, Watt, R
 *  1005    Indirizzo device modbus     N/A
 *  1006    Indirizzo IP locale (LAN)   String, info microchip, R
 *  1007    Indirizzo IP (WAN)          String, info microchip, R
 *  1008    Data/Ora                    Int, timestamp, info microchip, R
 *  1009    Lingua                      String, info microchip, R
 *  1010    Frequenza invio dati realtime   String, info microchip, R
 *  1015*   Tipologia Wallbox           1 Bye struct bitfield, R
 *  1016    ID Wallbox                  String, info microchip, R
 *  1017    Numero Seriale              String, info microchip, R
 *  1018    Versione Firmware           String, info microchip, R
 *  1019    versione Software           String, info microchip, R
 *  1020*   Potenza di targa            Float, Watt, R
 *
 *  (*) informazioni che risiedono nel DSP, le altre in scheda Microchip
 */
typedef struct {
    float wallbox_rated_power;                          // Potenza di targa Float
    uint32_t meter_power_rating;                        // Potenza nominale da contatore   Int
    facility_configuration_t facility_configuration;    // Configurazione macchina 1 Byte
    tipologia_wallbox_t wallbox_type;                   // Tipologia wallbox 1 Byte bitfield
} system_info_t;

/** ****************************************************************************
 * DSP => MICROCHIP
 *
 * serial message SERIAL_MESSAGE_TELEMETRY
 * contains a TELEMETRY data:
 *  2000    Potenza carichi domestici   Float   R   W
 *  2001    Potenza wallbox             Float   R   W
 *  2002    Corrente wallbox  R         Float   R   A
 *  2009    Corrente wallbox  S         Float   R   A
 *  2010    Corrente wallbox  T         Float   R   A
 *  2003    Tensione wallbox            Float   R   V
 *  2004    Utente attivo               String  R
 *  2005    Work time                   Int     R   s
 *  2006    Energia ciclo di ricarica   Float   R   kWh
 *  2007    Temperatura                 Float   R   �C
 *  2008    Stato wallbox               int     R: [0] Ready, [1] Connected, [2] Charging, [3] Locked, [4] Error
 *
 */
typedef struct {
    uint32_t worktime;                 // time since the user-rfid logon (seconds
    float domestic_power;            // power draws by the domestic loads
    float wallbox_power;             // power draws by the vehicle
    float wallbox_currentR;           // current on the vehicle plug
    float wallbox_currentS;           // current on the vehicle plug
    float wallbox_currentT;           // current on the vehicle plug
    float wallbox_voltage;           // voltage on the vehicle plug
    float last_charge_cycle_energy;  // energy used on the last charge cycle
    float temperature;               // [degree]
    uint16_t wallbox_state;
    uint16_t active_user[10];        // uid of the active user
    uint16_t active_user_size;       // 4/7/10 number of bytes in uid
} telemetry_t;

/** ****************************************************************************
 * MICROCHIP => DSP
 *
 * serial message SERIAL_MESSAGE_COMMAND
 * contains a COMMAND data:
 *  3000    Aziona wallbox              int     R/W     [0] Start, [1] Stop, [2] Pausa, [3] Riavvia
 *  3001    Prenota wallbox             String  R/W     Da abbinare ad un codice utente, data, ora
 *  3002    Annulla prenotazione        String  W       Da abbinare ad un codice utente
 *  3003    Imposta Potenza massima     Float   R/W [W] Valore utilizzato anche in caso di selezione del funzionamento con Potenza fissa
 *  3004    Aggiungi utente autorizzato Bool    R/W     Occorre avvicinare alla wallbox la relativa RFID card
 *  3005    Rimuovi utente autorizzato  String  W       Da abbinare ad un codice utente
 *  3006    Funzionamento Potenza fissa Bool    R/W     0: Disabilita modalit� P fissa, 1: Abilita modalit� P fissa
 *  3007    Ab/Disabilita control RFID  Bool    R/W
 *  3008    Ab/Dis funz load balancing  Bool    R/W
 *  3009    Ab/Disabilita OCPP 1.6      Bool    R/W
 *  3010    Ab/Disabilita Modbus        Bool    R/W
 *  3011    Aggiorna Firmware           Bool    R/W
 *  3012    Aggiorna Software           Bool    R/W
 *  3013    Richiedi info               Nessuno W       Richiedi invio di INFO
 *  3014    Reset Allarmi               Nessuno W       Reset allarmi (come pressione breve tasto rosso)
 */
typedef struct {
    command_id_t id:16;     //! command identifier
    uint16_t dummy;
    uint32_t param[100];     //! optional info specific to the command [optional]
                            //! real size depends by length (in header)
} command_t;

///** ****************************************************************************
// * MICROCHIP => DSP (messaggio di dimensione variabile (zero terminated string!)
// *
// * serial message SERIAL_MESSAGE_COMMAND_STRING
// * contains a COMMAND data:
// *
// *  SERIAL_MESSAGE_SUBCOMMAND_WEBPAGE_SWIPE_RFID = 9000
// *  SERIAL_MESSAGE_SUBCOMMAND_WEBPAGE_ADD_RFID = 9001
// *  SERIAL_MESSAGE_SUBCOMMAND_WEBPAGE_REMOVE_RFID = 9002
// *  SERIAL_MESSAGE_SUBCOMMAND_WEBPAGE_UPDATE_ALL_RFIDS = 9003
// *
// */
//typedef struct {
//    enhanced_command_id_t id:16;    //! command identifier
//    uint16_t dummy;
//    uint32_t param[10];             //! optional info specific of the command [optional]
//} command_enhanced_t;
