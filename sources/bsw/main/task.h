#ifndef TASK_H
#define TASK_H

#include "stdint.h"
#include "drv/spiadrv/mifare_mfrc522.h"
//extern void task_init(void);

extern void task_1ms(void);
extern void check_can_order (void);
void can_send_swiped_rfid_code(void);
void can_reset_dsp();

void init_can_variables(void);



typedef struct {
    uint16_t recv_M1;
    uint16_t recv_M2;
    uint16_t recv_M3;
    uint16_t recv_M4;
    uint16_t recv_M5;
    uint16_t recv_M6;
    uint16_t recv_M7;
    uint16_t recv_M8;
} recv_bits;



struct dsp_respo_data {
    uint16_t            counter;
    uint16_t            responce;
    recv_bits           multiplex;

};
extern struct dsp_respo_data can_respo_data;
struct dsp_send_data {
    uint16_t counter;
    uint16_t message;
};
extern struct dsp_send_data can_send_data;


struct dsp_send_uid {
    uint16_t counter;
    uint16_t message;
    uint16_t state;  // 0 idle; 1,2,3 receiving rfid
    uint16_t timeout;
    Uid send_UID;
};
extern struct dsp_send_uid can_send_uid;


struct s_config_data {
    uint32_t counter;
    uint16_t state;
    uint16_t timeout;
};

extern struct s_config_data can_config_data;

struct dsp_can_uiID {
    uint16_t order;
    uint16_t state;  // 0 idle; 1,2,3 receiving rfid
    uint32_t counter;
    Uid new_UID;
    uint16_t timeout;
};
extern struct dsp_can_uiID can_rx_UID;

extern uint16_t wallbox_state;



struct s_powercandata {
    float power;
    float currentR;
    float currentS;
    float currentT;
    float voltage;
};

extern struct s_powercandata powercandata;

#endif // TASK_H
