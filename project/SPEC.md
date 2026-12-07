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
- TRIGGER_ON: handle squeezed (press, bit 1 going 0 to 1)
- TRIGGER_OFF: handle released (bit 1 going 1 to 0)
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

Actions (lamp = AUTH LED, bit 1; pump = PUMP LED, bit 0):
- START_SALE: lamp on, liters reset to 0
- MOTOR_ON: pump on
- MOTOR_OFF: pump off
- BOTH_OFF: pump off and lamp off
- LAMP_OFF: lamp off
- NONE: nothing changes

## Decisions

| Situation | What happens | Why | Tested by |
|---|---|---|---|
| CARD while PUMPING | Ignored | Finish this sale and return to IDLE before a new card | unexpected.txt |
| TRIGGER while PAUSED for heat | Ignored. Pumping resumes only on a new squeeze at or below 42.0 C; TEMP_OK alone stays PAUSED. Exception: a squeeze that was pumping when the heat came and is still held carries on when it cools. Letting go ends that | Every squeeze must start under the threshold; a held squeeze was already in progress | sale.txt and thresholds.txt (held), vapor.txt (let go), held_heat.txt (squeeze during the heat) |
| HANG_UP while AUTHORIZED | Cancel: IDLE, lamp off, like AUTH_TIMEOUT | Hanging up says the customer left, and closes the window where someone else could pump on their card | unexpected.txt |
| TEMP_HIGH while AUTHORIZED | PAUSED, action NONE (the motor is not on yet). The sale stays open; once cool, a new squeeze pumps | The same place PUMPING goes when too hot | held_heat.txt (hot at tick 3, pumps on a new squeeze once cool) |
| HANG_UP while PAUSED | COMPLETE, lamp off, even at 0 L | Hanging up means done, the same as while PUMPING | unexpected.txt, paused_zero.txt (at 0 L) |
| AUTH_TIMEOUT while PAUSED | COMPLETE, lamp off. The 60 ticks count only while cool and start over at 0 on TEMP_OK | That long means the customer is gone, but a heat pause never ends a sale on its own | vapor_timer.txt |
| Timers | A tick counts only if the state at the end equals the state at the start (`was`), so the tick that enters a state never counts | COMPLETE always lasts 5 ticks and the AUTHORIZED timeout is exactly 60 (before the fix, COMPLETE lasted 4 after HANG_UP) | limit.txt (COMPLETE after LIMIT_REACHED), card_on_idle.txt (COMPLETE after HANG_UP), timeout.txt (60 ticks AUTHORIZED) |
| Card on a timer's last tick | Ignored: on the DONE_TIMEOUT tick it was swiped while COMPLETE, on the AUTH_TIMEOUT tick while AUTHORIZED. The trace shows IDLE | A switch is handled in the state the tick started in, so a sale never starts from a swipe made while the last one was finishing | card_on_idle.txt |
| Two switches in one tick | Order: temperature, CARD, HANG_UP, TRIGGER pressed, TRIGGER released. Once one switch changes the state, the rest are ignored: CARD + TRIGGER or CARD + HANG_UP from IDLE only authorize; HANG_UP + TRIGGER while AUTHORIZED cancels | The same start-state rule. The state is taken after the temperature, so a HANG_UP on the tick the heat pauses the pump still counts | two_switches.txt (heat and HANG_UP together at tick 29) |
| A switch that means nothing in this state | Same state, action NONE | The rule under the Transitions table | unexpected.txt |
| Card while already too hot | Straight to PAUSED: `run_events` sends TEMP_HIGH right after the card | TEMP_HIGH only fires when the temperature crosses 45.0 C, so the sale would sit AUTHORIZED and time out | hot_card.txt |
| Trigger held across a hang-up or into a new sale | Nothing until it is released and squeezed again (only the 0 to 1 edge counts). For AUTH_TIMEOUT, a trigger held since before the card counts as no trigger | `run_events` uses edges, not levels | unexpected.txt (ticks 34-36, 40-45), held_timeout.txt (held through the 60 ticks) |

## Where the event code lives
run_events in main.c turns the sensor reading and the switch changes into
events, in a fixed order. It needs things sensor.c doesn't have: the pump's
state, the too_hot flag, the timers and the previous switch value. sensor.c
only reads the registers and converts units.

## Records and the store
`record_t` (in `store.h`): the `reading_t`, the `fsm_state_t` at that tick,
and the `uint32_t` status word. Key: humidity rounded down to a whole
percent.

### The tree
The tree lives in store.c. The nodes are in an array on the heap, nodes[], and
the records in another, entries[]. entries[] starts with room for 64
(STORE_START) and nodes[] for 16 (NODE_START); each doubles with realloc when
it is full, like aux. record_compare decides left or
right: a smaller key goes left, a larger key goes right, an equal key shares
the node. The key is humidity floored to a whole percent, so there are at most
about 101 nodes. Links between nodes and entries are indexes into the arrays,
-1 for none, not pointers: realloc can move an array, and an index is still
right after the move while a pointer would point at freed memory. If realloc
fails, store_insert returns -1 and the store is unchanged; main prints an
error and exits 1.

### Duplicate keys
A list per node. There is one node per key and each node has a linked list of
its records. A new record is appended at the end (last), so each list stays in
tick order. store_find goes to the node and visits the whole list. A count
wouldn't do, because store_find and store_walk hand back each record (its
timestamp, temperature and state), not just how many there are. Weakness left: a key with many readings has a long list and find
walks all of it. I didn't fix it because humidity is floored to a whole
percent, so there are few distinct keys (about 101), but each list can grow as
long as the run does.

## The aux array
aux stores the humidity values (floats) in a heap array. It starts with room
for 4 (AUX_START) and doubles with realloc when full.

### How it stays sorted, and why
Sorted once, at the end. aux_add appends in O(1) and main calls aux_sort once
after the loop, so n adds cost O(n) plus one O(n log n) sort. Keeping it
sorted for every insert would shift up to n values every add, O(n^2) in total.
aux is only read once, at the end of a run, so there is no reason to keep it
sorted between adds. A flag in the struct tracks it: aux_add clears it,
aux_sort sets it. aux_find and aux_count_above check the flag and sort first
if it is clear, so a search can't read an unsorted array. That check is O(1),
and the sort happens at most once per batch of adds. What I give up: the first
search after an add pays for the sort. aux_get never sorts.

## Report
Both t0 and t1 are included (t0 <= timestamp <= t1). Readings print in time
order, oldest first. One printed line (from `scenarios/report.txt`):

```
2026-10-06 08:00:02  AUTHORIZED   24.5 C   48.5 %RH
```

If nothing falls in the window it prints `report: no readings in the window`.
If t0 is after t1 it prints `report: t0 is after t1, nothing to report`.

`report_print` gets the window from `store_between`, which binary searches
the records in the order they were inserted (time order) and reads forward to
t1. The tree is ordered by humidity, so it plays no part in the report.


## Status word
```
     ________________________________________
bit: 31 ... 6|   5   | 4  3  2 |  1   |   0  
     [unused]| vapor | [state] | AUTH | PUMP 
```

| Field  | Bit # | Width | Values                     |
|--------|-------|-------|----------------------------|
| PUMP   |   0   |   1   | 0 = pump off               |
|        |       |       | 1 = pump on                |
| AUTH   |   1   |   1   | 0 = lamp off,              |
|        |       |       | 1 = lamp on                |
| STATE  |  2-4  |   3   | 000 = STATE_IDLE           |
|        |       |       | 001 = STATE_AUTHORIZED     |
|        |       |       | 010 = STATE_PUMPING        |
|        |       |       | 011 = STATE_PAUSED         |
|        |       |       | 100 = STATE_COMPLETE       |
|        |       |       | 101, 110, 111 = INVALID    |
| VAPOR  |   5   |   1   | 0 = unlocked               |
|        |       |       | 1 = locked                 |
| unused |  6-31 |  26   |            ALL 0's         |

We are only using 5 states, so the extra three (101, 110, 111) are not going to be used. We couldn't use only 2 bits, because we would only have the ability to have 4 states. The third bit increases that to 8, and we only use 5 of those 8.

AUTH and PUMP are at bits 1 and 0, just like the `leds` register.
This way, we can do `status & 0x3` to mask the last two bits and get the leds value.

EXAMPLE:
```
0x6: 00000110
VAPOR: 0
STATE: 001 (AUTHORIZED)
AUTH : 1
PUMP : 0

0x6 & 0x3: (00000110 & 00000011) = 00000010
= 0x2
```

## State machine
![State machine: five states in their LED colors, each arrow labeled EVENT / ACTION](state_machine.svg)

Each label is EVENT / ACTION. An arrow with two labels is two rows of the
Transitions table: 9 arrows, 13 transitions. Every (state, event) pair not
drawn stays in the same state with action NONE.

## 2038
Largest signed 32-bit time_t: 2147483647, which is 2038-01-19 03:14:07 UTC.
One second later it wraps to -2147483648, which is 1901-12-13 20:45:52 UTC.
clock_format would print 1901-12-13 20:45:52 for that tick. A report window
that crosses the wrap breaks, because the later timestamps are now smaller
than t0. It doesn't happen on our machine because sizeof(time_t) is 8 (64
bits), which lasts about 292 billion years.

## The states we were given
I would keep the five states but criticize PAUSED. It does two jobs: the
customer letting go of the trigger, and the fuel being too hot. The SPEC
needed extra rules (a too-hot flag, a trigger held back while it is hot, a
timeout that doesn't count) to tell them apart. A separate VAPOR_HOLD state
would remove those special cases. COMPLETE earns its place: it shows the final
amount for 5 ticks before returning to IDLE.

## Sorted array vs. an alternative
My `aux` is a sorted dynamic array with binary search (append, sort once at
the end, then search). The alternative is an unsorted array. With the unsorted
array, insert is O(1), find is O(n) and `count_above` is O(n). With mine,
insert is O(1), the one sort is O(n log n), and then find and `count_above`
are O(log n). For this device the data is written every tick and queried once
at the end. For a single query, an unsorted scan, O(n), is cheaper than
sorting first, O(n log n). Sorting pays off once there are more than about log2 n questions (about
10 for 1,000 readings), because after the sort each one is O(log n) instead
of O(n). I chose the sorted array because the assignment asks for binary
search. For this program alone it is not the cheaper choice: it asks only
one question, at the end.

## Known limits
- **Memory only.** The store and aux grow by doubling, so memory is the only
  limit on how many records they can hold (`STORE_MAX` allows 2 stores at once; `pump` uses
  one). `report_print` prints as it reads, so a window can hold any number of
  records.
- **Run size.** Ticks 0..1,000,000 (`SCENARIO_MAX_TICK`, about 11.5 days) and
  at most 1000 data lines (`SCENARIO_MAX_LINES`), so a typo can't run for hours.
- **Time order.** `store_between` binary searches by timestamp, so it is only
  right because records arrive in time order. `store_insert` refuses an older
  record (-1).
- **Lazy sort.** `aux_find` and `aux_count_above` sort first if needed.
  `aux_get` does not, so before `aux_sort` index 0 is the first value added.
- **Bad values.** `store_insert` refuses nan or humidity outside 0..100 %RH,
  so the tree has at most 101 keys and the recursion can't overflow the stack.
  `aux_add` refuses nan and inf.
- **After destroy.** Don't use a store after `store_destroy`. Insert refuses
  it, but if the slot is handed out again, the old pointer is the new store.
- **Output errors.** A failed write makes `pump` say so and exit 1. A closed
  pipe (`./pump file | head -1`) usually stops it silently with SIGPIPE.
- **Untested.** No test forces `malloc`/`realloc` to fail or a read error
  mid-line. The other error paths are tested in `tests/regress.sh`: the
  `bad_*.txt` scenarios, a directory as the file, a missing file, no
  arguments, bad `--report` times, and a failed write (`/dev/full`).

## Bad scenario files
`scenario_load` rejects the whole file ("bad line N", exit 1) for:
- a line over 254 characters, even if the extra is a `#` comment after the
  fields; with CRLF endings the `\r` counts. A comment or blank line that
  long is skipped.
- a byte-order mark ("UTF-8 with BOM" fails on line 1) or a `\0` byte
- a data line before `start`, a second `start`, or no data lines at all
- a first tick that isn't 0, a tick that repeats or goes down, or more than
  1000 data lines
- a missing field, a field with something stuck to it (`10.5`, `25.050.0`,
  `0x`), or anything after the fields except a `#` comment
- a value out of range: tick (0..1,000,000), `start` (1970..9999, and
  `start + tick` within 9999), switches (above 0x7, signed, or too big to
  read), temp (-50..150 C), humidity (0..100 %RH), nan or inf, or a hex temp/rh

A `+` sign is accepted where `strtoll` takes one (`+1` or `-0` as a tick,
`start +1791273600`, `--report +1791273600`); only switches refuse a sign.
An unreadable file gives "cannot open or read". Each case has a
`scenarios/bad_*.txt` named for it. Fields are read with `strtoll`/`strtof`/`strtoull`,
which say where a number ends and report overflow (`sscanf` didn't).
