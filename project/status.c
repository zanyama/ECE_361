#include "status.h"
#include "bits.h"

status_t status_unpack(uint32_t word) {
    status_t s;
    uint32_t unused =      get_field(word, ST_UNUSED_POS, ST_UNUSED_WIDTH);
    s.pump  =              get_field(word, ST_PUMP_POS,   ST_PUMP_WIDTH);
    s.auth  =              get_field(word, ST_AUTH_POS,   ST_AUTH_WIDTH);
    s.vapor =              get_field(word, ST_VAPOR_POS,  ST_VAPOR_WIDTH);
    s.state = (fsm_state_t)get_field(word, ST_STATE_POS,  ST_STATE_WIDTH);

    s.valid = (unused == 0) && (s.state < STATE_COUNT);

    return s;
}

uint32_t status_pack(status_t s) {
    uint32_t word = 0;
    word = set_field(word, ST_PUMP_POS,  ST_PUMP_WIDTH,  s.pump);
    word = set_field(word, ST_AUTH_POS,  ST_AUTH_WIDTH,  s.auth);
    word = set_field(word, ST_VAPOR_POS, ST_VAPOR_WIDTH, s.vapor);
    word = set_field(word, ST_STATE_POS, ST_STATE_WIDTH, s.state);

    return word;
}

