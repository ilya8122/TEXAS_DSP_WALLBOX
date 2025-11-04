#include "drv/spiadrv/mifare_mfrc522.h"

/**
 * maximum number of RFID cards saved in dsp flash
 */
#define NUMOF_RFID 20

bool conf_rfid_is_enabled(Uid *uid);
bool conf_rfid_add(const Uid *uid);
bool conf_rfid_add_string(const char *id, int size);
bool conf_rfid_remove_string(const char *id_str, int size);
bool conf_rfid_remove(Uid *uid);
bool conf_rfid_is_empty();
bool conf_rfid_remove_all();
Uid *conf_rfid_update_list();
int conf_rfid_size();

///**
// * area storage definition for any single RFID card
// */
//typedef struct {
//    Uid uid;
//    char name[20];
//    bool enabled;
//} rfid_item_t;
//
typedef Uid rfid_conf_t[NUMOF_RFID];


