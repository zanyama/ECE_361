/* status module: packs and unpacks 32-bit status word into all the info it contains*/
#ifndef STATUS_H
#define STATUS_H

#include <stdint.h>
#include <stdbool.h>
#include "fsm.h"

#define ST_PUMP_POS      0
#define ST_PUMP_WIDTH    1
#define ST_AUTH_POS      1
#define ST_AUTH_WIDTH    1
#define ST_STATE_POS     2
#define ST_STATE_WIDTH   3
#define ST_VAPOR_POS     5
#define ST_VAPOR_WIDTH   1
#define ST_UNUSED_POS    6
#define ST_UNUSED_WIDTH 26

typedef struct {
    int         pump;
    int         auth;
    int         vapor;
    fsm_state_t state;
    bool        valid;
} status_t;

uint32_t status_pack(status_t s);
status_t status_unpack(uint32_t word);

#endif
