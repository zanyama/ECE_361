/* copied from HW06 */
#include "panel.h"

// the switches that went from off to on, one bit per switch
uint32_t panel_pressed(uint32_t now, uint32_t before) {
    // before:0 -> ~before:1
    //    now:1
	return now & ~before;
}

// the switches that went from on to off
uint32_t panel_released(uint32_t now, uint32_t before) {
    //            before: 1
    //    now: 0 -> ~now: 1
	return ~now & before;
}
