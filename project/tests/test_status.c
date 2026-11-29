#include <stdio.h>
#include "status.h"

/* create ints to track total number of tests and number of failures */
static int total = 0;
static int failures = 0;

/* check_int() borrowed from other test file: compares got and want */
static void check_int(const char *name, int got, int want) {
    total++;
    if (got == want) {
        printf("PASS %s\n", name);
    }
    else {
        printf("FAIL %s: got %d, want %d\n", name, got, want);
        failures++;
    }
}
static void check_field(const char *name, const char *field, int got, int want) {
    char label[64];
    snprintf(label, sizeof label, "%s: check_field %s", name, field);
    check_int(label, got, want);
}

static void check_unpack(const char *name, uint32_t word, int want_pump, int want_auth, int want_vapor, fsm_state_t want_state, int want_valid ) {

    status_t s = status_unpack(word);
    check_field(name, "pump",  s.pump,  want_pump);
    check_field(name, "auth",  s.auth,  want_auth);
    check_field(name, "state", s.state, want_state);
    check_field(name, "vapor", s.vapor, want_vapor);
    check_field(name, "valid", s.valid, want_valid);
}

/*
static void check_pack(const ) {

}*/


int main(void) {

    check_unpack("CHECK_UNPACK(0x06 AUTHORIZED)", 0x00000006, 0, 1, 0, STATE_AUTHORIZED, 1);
    check_unpack("CHECK_UNPACK(0x46)", 0x00000046, 0, 1, 0, STATE_AUTHORIZED, 0);

//                                                 0001 0100
    check_unpack("CHECK_UNPACK(0x14)", 0x00000014, 0, 0, 0, 5, 0);

    status_t p = { .pump = 1, .auth = 1, .vapor = 1, .state = STATE_PUMPING, .valid = 1 };
//                                          0010 1011
    check_int("pack PUMPING all on", status_pack(p), 0x2B);

    check_int("pack: bits 6-31 are 0", status_pack(p) >> 6, 0);

    status_t back = status_unpack(status_pack(p));

    check_field("round trip", "pump",  back.pump,  p.pump);
    check_field("round trip", "auth",  back.auth,  p.auth);
    check_field("round trip", "state", back.state, p.state);
    check_field("round trip", "vapor", back.vapor, p.vapor);
    check_field("round trip", "valid", back.valid, p.valid);



    printf("\n%d of %d tests passed\n", total - failures, total);
    return failures ? 1 : 0;
}
