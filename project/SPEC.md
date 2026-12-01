# SPEC: fuel pump

## States
IDLE (initial), AUTHORIZED, PUMPING, PAUSED, COMPLETE

## RGB Colors
| State      | Color  | Red |Green| Blue|
|------------|--------|-----|-----|-----|
| IDLE       | blue   |  0  |  0  | 255 |
| AUTHORIZED | yellow | 255 | 255 |  0  |
| PUMPING    | green  |  0  | 255 |  0  |
| PAUSED     | red    | 255 |  0  |  0  |
| COMPLETE   | white  | 255 | 255 | 255 |

## Events
From the switches:
- CARD: card accepted (press, bit 0 going 0 to 1)
- TRIGGER_ON: handle squeezed (bit 1 on)
- TRIGGER_OFF: handle released (bit 1 off)
- HANG_UP: nozzle back in its holder (press, bit 2 going 0 to 1)

From time and the sale:
- AUTH_TIMEOUT: 60 ticks in AUTHORIZED or PAUSED without TRIGGER
- LIMIT_REACHED: 40 liters pumped
- DONE_TIMEOUT: 5 ticks in COMPLETE

From the temperature:
- TEMP_HIGH: above 45.0 C
- TEMP_OK: at or below 42.0 C

## Transitions

| State      | Event         | Next state | Action |
|------------|---------------|------------|--------|
| IDLE       | CARD          | AUTHORIZED | START_SALE |
| AUTHORIZED | TRIGGER_ON    |  PUMPING   |  MOTOR_ON  |
| AUTHORIZED | HANG_UP       |    IDLE    |  LAMP_OFF  |
| AUTHORIZED | AUTH_TIMEOUT  |    IDLE    |  LAMP_OFF  |
| AUTHORIZED | TEMP_HIGH     |   PAUSED   |    NONE    |
| PUMPING    | TRIGGER_OFF   |   PAUSED   |  MOTOR_OFF |
| PUMPING    | HANG_UP       |  COMPLETE  |  BOTH_OFF  |
| PUMPING    | LIMIT_REACHED |  COMPLETE  |  BOTH_OFF  |
| PUMPING    | TEMP_HIGH     |   PAUSED   |  MOTOR_OFF |
| PAUSED     | TRIGGER_ON    |  PUMPING   |  MOTOR_ON  |
| PAUSED     | HANG_UP       |  COMPLETE  |  LAMP_OFF  |
| PAUSED     | AUTH_TIMEOUT  |  COMPLETE  |  LAMP_OFF  |
| COMPLETE   | DONE_TIMEOUT  |    IDLE    |    NONE    |

Any other (state, event) pair: same state, action NONE.

<!-- TODO (you): one sentence on what each action does to the LEDs
     (lamp = AUTH bit 1, pump = PUMP bit 0), e.g. "START_SALE: lamp on". -->

## Decisions
- CARD during PUMPING: ignore- finish the current transaction and return to IDLE
  before a new card can be swiped.

- TRIGGER squeezed while PAUSED for vapor: ignored. Each squeeze is a
  session, and every session needs to be under the given temperature threshold. A session that began above the threshold never actually pumps. Pumping
  resumes only on a new squeeze after the temperature is back at or
  below 42.0 C; TEMP_OK alone stays in PAUSED.

- HANG_UP while AUTHORIZED: cancels the sale (back to IDLE, lamp off),
  the same as AUTH_TIMEOUT. The timeout only guesses the customer left;
  hanging up says so, and it closes the window where someone else could
  pump on their card.

- TEMP_HIGH while AUTHORIZED: goes to PAUSED, the same place PUMPING goes
  when it gets too hot. The motor is not on yet, so the action is NONE;
  only the color changes. The sale stays open: once it is back at or
  below 42.0 C, a new squeeze starts pumping.

- HANG_UP while PAUSED: ends the sale (COMPLETE, lamp off; the motor is
  already off), even if 0 liters were pumped. Hanging up says the
  customer is done, the same as it does while PUMPING, and COMPLETE
  shows whatever was pumped, 0 included.

- AUTH_TIMEOUT while PAUSED: regardless of how much has been pumped, complete
  the sale (COMPLETE, lamp off). If that much time has passed, we can assume
  the customer is done. The 60 ticks count only while it is not too hot, so a
  vapor pause never ends a sale on its own.

- Timers (AUTH_TIMEOUT, DONE_TIMEOUT): <!-- TODO (you): when does a tick
  count toward the 60 / the 5? (hint: `was` in run_events, main.c). Why does
  that make COMPLETE always show 5 ticks? -->

- Unexpected input: <!-- TODO (you): what happens to a switch that changes in
  a state where it means nothing? (scenario unexpected.txt tests this) -->

- Card swiped while already too hot: <!-- TODO (you): answer each:
  - why TEMP_HIGH never fires on its own here (hint: when does it fire?)
  - what run_events does instead, and which state the sale ends up in
  - why that state and not AUTHORIZED (hint: your "TEMP_HIGH while
    AUTHORIZED" decision above, and what the customer sees)
  - does the 60-tick timer run while it is hot? what happens once it cools?
  (scenario hot_card.txt tests this) -->

- Trigger held across a hang-up or into a new sale: <!-- TODO (you): answer each:
  - what makes TRIGGER_ON fire: the trigger being held, or it changing? (panel_pressed)
  - HANG_UP with the trigger still held during PUMPING: which state, which action?
  - letting go of the trigger in COMPLETE: what happens?
  - trigger already held when the next card is swiped: does it pump? what
    does the customer have to do?
  - why no separate "reset" state is needed
  (scenario unexpected.txt, ticks 34-36 and 40-45, tests this) -->

## Where the event code lives
<!-- TODO (you): which function turns a reading + the switch register into
     events, and which file is it in? Why there and not in sensor.c?
     (hint: what does it need to know that sensor.c doesn't have?) -->

## Records and the store
`record_t` (in `store.h`): the `reading_t`, the `fsm_state_t` at that tick,
and the `uint32_t` status word. Key: humidity rounded down to a whole
percent.

### The tree
<!-- TODO (you): one node per KEY, not per record. Where the nodes and
     entries come from (two arrays in struct store, no malloc: why?), what
     makes a key go left or right, and the most records (1024) and what
     happens on the 1025th (store_insert -1, main stops the run). -->

### Duplicate keys
<!-- TODO (you): which of the three options (count / list / tie-break)?
     -> a list in each node. Answer:
     - where a new record with an existing key goes (end of that node's list)
       and what order that keeps (insert = time order)
     - how find returns all of them (one node, walk its list)
     - why not a count (hint: what does the report need from every record?)
     - why this beats the first version (one node per record, equal keys
       right): steady humidity made a branch 1024 deep; now it is height 1.
     - the weakness left: keys that only rise still make a chain, but at
       most 101 deep (only 101 keys); balancing would fix that, and why you
       didn't (rotations, exam, little gain at this size). -->

## The aux array
<!-- TODO (you): what aux stores, its starting capacity and how it grows. -->

### How it stays sorted, and why
<!-- TODO (you): sorted on every insert or sorted once? How does aux_add find
     the spot (upper_bound) and make room? Why this choice for this device
     (hint: when is the data read, and how often)? -->

## Report
<!-- TODO (you): the exact definition. Answer each:
     - which readings count: is t0 included? t1?
     - in what order are they printed?
     - what one printed line looks like (give an example)
     - what prints when nothing falls in the window
     - what happens if t0 is after t1 -->


## Status word
```
_________________________________________________
bit: | 31 ... 6 |   5   | 4  3  2 |   1  |   0  |
     | [unused] | vapor | [state] | AUTH | PUMP |
```

| Field  | Bit # | Width | Values                     |
|--------|-------|-------|----------------------------|
| PUMP   |   0   |   1   | 0 = pump off, 1 = pump on  |
| AUTH   |   1   |   1   | 0 = lamp off, 1 = lamp on  |
| STATE  |  2-4  |   3   | 000 = STATE_IDLE           |
|        |       |       | 001 = STATE_AUTHORIZED     |
|        |       |       | 010 = STATE_PUMPING        |
|        |       |       | 011 = STATE_PAUSED         |
|        |       |       | 100 = STATE_COMPLETE       |
|        |       |       | 101, 110, 111 = INVALID    |
| VAPOR  |   5   |   1   | 0 = unlocked, 1 = locked   |
| unused |  6-31 |  26   |            ALL 0's         |

We are only using 5 states, so the extra three (101, 110, 111) are not going to be used. We couldn't use only 2 bits, because we would only have the ability to have 4 states. The third bit increases that to 8, and we only use 5 of those 8.

AUTH and PUMP are at bits 1 and 0, just like the `leds` register.
This way, we can do `status & 0x3` to mask the last two bits and get the leds value.

EXAMPLE:
0x6: 00000110
VAPOR: 0
STATE: 001 (AUTHORIZED)
AUTH : 1
PUMP : 0

`0x6 & 0x3: (00000110 & 00000011) = 00000010
= 0x2`

## State machine
(drawing by Claude, from the Transitions table)

```
                   CARD / START_SALE
 start  +--------+ -----------------------> +-------------------------------------------------------+
 -----> |  IDLE  |                          |                 AUTHORIZED  (yellow)                  |
        | (blue) | <----------------------- |                                                       |
        +--------+ HANG_UP      / LAMP_OFF  +-------------------------------------------------------+
            ^      AUTH_TIMEOUT / LAMP_OFF         |                       TEMP_HIGH / NONE  |
            |                                      | TRIGGER_ON / MOTOR_ON                   |
            |                                      v                                         v
            |                               +-------------+  TRIGGER_OFF / MOTOR_OFF   +------------+
            |                               |   PUMPING   |  TEMP_HIGH   / MOTOR_OFF   |   PAUSED   |
            |                               |   (green)   | -------------------------> |   (red)    |
            |                               |             | <------------------------- |            |
            |                               +-------------+  TRIGGER_ON  / MOTOR_ON    +------------+
            |                                      |         (not while too hot)             |
            |             HANG_UP       / BOTH_OFF |                 HANG_UP      / LAMP_OFF |
            |             LIMIT_REACHED / BOTH_OFF |                 AUTH_TIMEOUT / LAMP_OFF |
            |                                      v                                         v
            |                               +-------------------------------------------------------+
            +------------------------------ |                   COMPLETE  (white)                   |
               DONE_TIMEOUT / NONE          +-------------------------------------------------------+
```

Each label is EVENT / ACTION. An arrow with two labels is two rows of the
Transitions table: 9 arrows, 13 transitions. Every (state, event) pair not
drawn stays in the same state with action NONE.

## 2038
<!-- TODO (you): answer each:
     - largest signed 32-bit time_t, and the date it means
     - one second later: what number, and what date
     - what your trace timestamps (clock_format) would show
     - what that does to the report's t0..t1 window
     - why it doesn't happen on our machine (sizeof(time_t)) -->

## The states we were given
<!-- TODO (you): one paragraph, defend OR criticize the 5 states.
     Ideas: is PAUSED doing two jobs (let go vs too hot)? Would a
     CANCELLED state help? Does COMPLETE earn its place? -->

## Sorted array vs. an alternative
<!-- TODO (you): one paragraph. Pick one alternative from the reading
     (e.g. unsorted array, linked list, BST). Cost of insert, find, and
     count_above for each, in big-O, and which wins for this device. -->
