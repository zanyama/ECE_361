/* copied from HW06 */
#ifndef PANEL_H
#define PANEL_H

#include <stdint.h>

/* panel: which switches changed between two reads of the switch register
   (panel_led and panel_toggle from HW6 were never used here: removed 12-06) */

/*
panel_pressed: given previous and current states, returns which switches have
               gone from off to on

    Takes:   now: the switches register just read
             before: the previous switches register read
    Returns: one bit per switch. 1 if the switch had been off and is now on, 0 otherwise
*/
uint32_t panel_pressed(uint32_t now, uint32_t before);

/*
panel_released: given previous and current states, returns which switches have
                gone from on to off

    Takes:   now: the switches register just read
             before: the previous switches register read
    Returns: one bit per switch. 1 if the switch had been on and is now off, 0 otherwise
*/
uint32_t panel_released(uint32_t now, uint32_t before);

#endif
