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

Actions (lamp = AUTH LED, bit 1; pump = PUMP LED, bit 0):
- START_SALE: lamp on, liters reset to 0
- MOTOR_ON: pump on
- MOTOR_OFF: pump off
- BOTH_OFF: pump off and lamp off
- LAMP_OFF: lamp off
- NONE: nothing changes

## Decisions
- CARD during PUMPING: ignore- finish the current transaction and return to IDLE
  before a new card can be swiped.

- TRIGGER squeezed while PAUSED for vapor: ignored. Each squeeze is a
  session, and every session needs to be under the given temperature threshold. A session that began above the threshold never actually pumps. Pumping
  resumes only on a new squeeze after the temperature is back at or
  below 42.0 C; TEMP_OK alone stays in PAUSED. One exception: if a squeeze
  was pumping when the heat came and the trigger is still held down when it
  is back at or below 42.0 C, pumping carries on with no new squeeze (the
  sale was already in progress). Letting go ends that: then it needs a new
  squeeze. scenarios/sale.txt and thresholds.txt hold it through the heat,
  vapor.txt lets go, and held_heat.txt shows a squeeze made during the heat
  does not count.

- HANG_UP while AUTHORIZED: cancels the sale (back to IDLE, lamp off),
  the same as AUTH_TIMEOUT. The timeout only guesses the customer left;
  hanging up says so, and it closes the window where someone else could
  pump on their card.

- TEMP_HIGH while AUTHORIZED: goes to PAUSED, the same place PUMPING goes
  when it gets too hot. The motor is not on yet, so the action is NONE;
  only the color changes. The sale stays open: once it is back at or
  below 42.0 C, a new squeeze starts pumping (nothing was pumping, so there is
  no squeeze to carry on).

- HANG_UP while PAUSED: ends the sale (COMPLETE, lamp off; the motor is
  already off), even if 0 liters were pumped. Hanging up says the
  customer is done, the same as it does while PUMPING, and COMPLETE
  shows whatever was pumped, 0 included.

- AUTH_TIMEOUT while PAUSED: regardless of how much has been pumped, complete
  the sale (COMPLETE, lamp off). If that much time has passed, we can assume
  the customer is done. The 60 ticks count only while it is not too hot, and
  they start over from 0 when it cools (TEMP_OK), so a vapor pause never ends
  a sale on its own: after the heat the customer gets a full 60 cool ticks
  again. scenarios/vapor_timer.txt tests it (before the fix, 58 cool ticks,
  then heat, ended the sale 1 tick after it cooled).

- Timers (AUTH_TIMEOUT, DONE_TIMEOUT): A timer tick counts only if the state
  at the end of the tick is the same as at the start. run_events keeps `was`,
  a snapshot of the state taken before any event runs. The tick that enters a
  state never counts, however it was entered, so COMPLETE always lasts 5 ticks
  and the AUTHORIZED timeout is exactly 60. Before the fix, COMPLETE after
  LIMIT_REACHED showed 5 ticks but after HANG_UP only 4.
  A switch is handled in the state the tick started in. A card swiped on
  the tick COMPLETE times out was swiped while COMPLETE, where CARD means
  nothing, so it is ignored and the customer swipes again (the trace line
  shows IDLE, the state at the end of that tick). The same for a card on
  the AUTH_TIMEOUT tick: it was swiped while AUTHORIZED. I chose this over
  letting that card start the next sale: one rule for both timers, and a
  sale never starts from a swipe made while the last one was finishing.
  scenarios/card_on_idle.txt tests both.

- Two switches in one tick: run_events handles them in a fixed order:
  temperature, CARD, HANG_UP, TRIGGER pressed, TRIGGER released. Each
  switch is handled in the state the tick started in, so once one switch
  changes the state, the others that tick are ignored. CARD and TRIGGER
  together (0x3) from IDLE only authorize: the squeeze came before the sale,
  so the customer lets go and squeezes again. CARD and HANG_UP together
  (0x5, 0x7) only authorize, since HANG_UP means nothing in IDLE. HANG_UP
  and TRIGGER together while AUTHORIZED: both mean something there, so the
  order decides, and HANG_UP cancels the sale before the squeeze. The state
  is taken after the temperature, so a HANG_UP on the tick the heat pauses
  the pump still counts. scenarios/two_switches.txt tests it.

- Unexpected input: A switch that changes in a state where it means nothing
  does nothing: the state stays the same and the action is NONE. This is the
  rule under the transitions table: any other (state, event) pair stays in the
  same state with action NONE. scenarios/unexpected.txt tests it.

- Card swiped while already too hot: A card swiped while the temperature is
  already above 45.0 C sends the sale straight to PAUSED (red). TEMP_HIGH only
  fires when the temperature crosses 45.0 C, so no event would come by itself;
  run_events sends TEMP_HIGH right after the card if too_hot is set and the
  state is AUTHORIZED (main.c, the block right after the trigger handling in run_events). Without that, the sale would sit
  AUTHORIZED (yellow) and time out after 60 ticks. scenarios/hot_card.txt
  tests it.

- Trigger held across a hang-up or into a new sale: Only a new squeeze (the
  trigger going 0 to 1) starts pumping. run_events uses the pressed and
  released edges, not the switch level, so a trigger still held after a
  hang-up does nothing until it is released and squeezed again.
  scenarios/unexpected.txt, ticks 34-36 and 40-45, tests it. For
  AUTH_TIMEOUT a trigger held since before the card counts as "without
  TRIGGER": if it is never let go, the 60 ticks run out and the sale ends.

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
append is O(1), the one sort is O(n log n), and then find and `count_above`
are O(log n). For this device the data is written every tick and queried once
at the end. For a single query, an unsorted scan, O(n), is cheaper than
sorting first, O(n log n). With several queries the sorted array wins. I chose
the sorted array because the assignment asks for binary search, and because a
real device would answer many questions.

## Known limits
- The store grows by doubling (`entries[]` from 64, `nodes[]` from 16, each on
  its own), so the only limit is memory. A run of 2000 ticks, which used to
  stop at 1024, now works (`long_test.txt`, kept out of git). `report_print`
  prints as it reads, so a window can hold any number of records.
- A scenario file must be plain ASCII text without a byte-order mark. A file
  saved "UTF-8 with BOM" (Notepad can do this) starts with 3 extra bytes, so
  line 1 is "bad line 1" even though it looks right.
- A data or `start` line longer than 254 characters is bad even when the
  extra is only a `#` comment after the fields; the same comment on a line of
  its own is skipped. Put long notes on their own line.
- No test makes a read error happen in the middle of a line (a script can't);
  the directory check covers a read that fails on the first byte.
- A file saved with Windows (CRLF) line endings works, but the '\r' counts
  toward the 254 characters, so such a line may hold only 253.
- A `+` sign is accepted where `strtoll` accepts one: `+1` or `-0` as a
  tick, `start +1791273600`, and `--report +1791273600`; a leading space
  in a `--report` argument too. The switches field takes no sign.
- A run is limited to ticks 0..1,000,000 (`SCENARIO_MAX_TICK`, about 11.5
  days), so a typo in the last tick can't run for hours and fill memory. The
  store and aux grow with the run's length.
- `scenario_at` takes the line it found last tick and starts there, so the
  whole run is O(ticks + lines). A `from` that is after the tick is ignored
  (it starts over), so it is always right, and only fast going forward. A
  scenario file is limited to 1000 data lines (`SCENARIO_MAX_LINES`).
- `store_between` binary searches `entries[]` by timestamp, so it is only
  right because the records are in time order. `store_insert` enforces it: a
  record older than the last one is refused (-1); an equal timestamp is fine.
  Records that could arrive out of order would need a sort first. (The first
  version of the report walked every record and sorted the window:
  O(n + m^2).)
- `aux` is sorted once at the end, not on every insert. `aux_find` and
  `aux_count_above` sort first if an add came after the last sort (a flag
  says so), but `aux_get` does not: before `aux_sort`, index 0 is the first
  value added.
- A key with many readings has a long list. `store_find` visits all of them,
  which it has to do anyway.
- `scenario_load` rejects, as a bad line: a data or `start` line longer than
  254 characters (scenarios/bad_long_line.txt, bad_long_spaces.txt). Each
  line is read whole, to its `'\n'`, so the tail of a long line can never be
  read as a line of its own: a comment or blank line that long is skipped
  (long_comment.txt, long_blank.txt). A `'\0'` byte anywhere in a line
  (bad_nul.txt), since the parsing would stop there and miss the rest. A hex
  temp or rh (`0x19`; `strtof` would read it as 25.0). Also: anything after the fields but a `#` comment (on data
  lines and the `start` line), a second `start` line, a tick below 0 or above
  `SCENARIO_MAX_TICK` (so a number too big for an `int` can't wrap), and a
  `start` outside 1970..9999, a tick whose time (`start + tick`) is past the
  end of 9999 (so every date prints and nothing overflows), and a switches
  field above 0x7 or with a sign, a temperature outside -50..150 C or a
  humidity outside 0..100 %RH (the sensor would clamp them without a word),
  and a field with something stuck to it (`10.5`, `25.050.0`, `0x`,
  `start1791273600`). Each field is read with `strtoll` / `strtof` /
  `strtoull`, which say where the number ends and report overflow; `sscanf`
  let fields run together and its overflow is undefined. A file that can't be read (a
  directory, a disk error) gives "cannot open or read" instead of using part of it.
  Each has a `scenarios/bad_*.txt`, and the unreadable file is the check
  "a directory as the file" in tests/regress.sh.
- If writing the output fails (a full disk, a write error), `pump` says so
  and exits 1. A closed pipe (`./pump file | head -1`) is different: by
  default the system stops `pump` with SIGPIPE before it can say anything
  (if the shell ignores SIGPIPE, the write fails and `pump` reports it; a
  short run may finish writing before `head` closes the pipe and exit 0).
- If a time can't be printed, the trace and the report show
  `XXXX-XX-XX XX:XX:XX` instead of garbage.
- `store_insert` refuses a humidity that is nan or outside 0..100 %RH, the
  sensor's range. That keeps the tree at 101 keys at most, so the recursive
  `store_walk` and `store_height` can't run out of stack. `aux_add` refuses
  nan and inf, which would break the sort. `store_insert` also copies the record first, so a record
  taken from the store itself can be inserted again even when the store grows.
- A store must not be used after `store_destroy`. `store_insert` refuses it
  and a second destroy does nothing, but if `store_create` has handed the
  slot out again, the old pointer is the new store.
- Error paths are tested through scenario files (`scenarios/bad_*.txt`,
  which must make `pump` exit 1; `regress.sh` checks the exit code) and the
  `--report` checks, not with unit tests that force `malloc` or `realloc` to
  fail.
