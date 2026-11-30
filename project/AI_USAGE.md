# AI usage

## Tools

- **Claude** (Anthropic), through Claude Code in the terminal and claude.ai
  in the browser and on Android. It was the only AI tool I used on this project.

## How I used it

Most of the time Claude acted as a tutor. It explained one small step at a
time, gave me a hint or pointed me to a pattern from my homework (the HW5
lock, `get_field`/`set_field` from HW1), and I wrote the code. Then it
checked my code against its own scratch version and ran the tests and
AddressSanitizer before we moved on. If I was especially stuck on a function, it showed me the whole function and I typed it in myself, so I
could go through it line by line.

## What Claude wrote

**Headers and skeletons** (Claude wrote the interface and a skeleton with
TODO steps; I wrote the function bodies):
- `aux.h`, and the skeleton of `aux.c`
- `report.h`, and the skeleton of `report.c`
- the skeleton of `main.c` (`pump_t`, the helper stubs, the setup and
  teardown in `main`)
- the `fsm_state_name` prototype and stub in `fsm.h` / `fsm.c`

**Whole files or changes:**
- `clock.h` (I wrote `clock.c`)
- the timer fix in `run_events` in `main.c` (commit 6dc0e10): timers count
  a tick only if the state hasn't changed since the start of the tick
- the comments in `store.h`
- the `Makefile`: I asked Claude to make every Makefile change
- tests: `tests/test_clock.c`, `tests/test_aux.c`, `tests/test_report.c`,
  the `fsm_state_name` tests in `tests/test_fsm.c`, and the 6 tree tests in
  `tests/test_store.c`
- scenarios: `sale.txt`, `limit.txt`, `timeout.txt`, `growth.txt`,
  `thresholds.txt`, `vapor.txt`, `unexpected.txt`, `report.txt`,
  `midnight.txt`, and every file in `scenarios/expected/`.
- `tests/regress.sh` and `tests/run_all.sh`
- a first draft of this file, which I then edited

## What I wrote

- `fsm.h`, `fsm.c` and `tests/test_fsm.c` (apart from the `fsm_state_name`
  part above)
- `status.h`, `status.c` and `tests/test_status.c`, and the status word
  layout in `SPEC.md`
- `clock.c`
- the bodies of `aux.c` and `report.c`
- `store.c`: find, walk, height, and the tree (a node pool inside
  `struct store`; equal keys go right). Claude walked me through the tree
  step by step.
- the loop and function bodies in `main.c`
- `sensor.h`, `sensor.c` and `tests/test_sensor.c`
- `scenario.c/.h` and `panel.c/.h`, copied from my HW6; `bits.c/.h`, copied
  from my HW1
- `scenarios/normal_sale.txt`
- `SPEC.md`

## One thing the tool got wrong

The tick counting in the timers. When Claude checked my `main.c` design
against its own reference run, it reported that the design was right. But
in that design COMPLETE lasted 5 ticks after LIMIT_REACHED and only 4
after HANG_UP. The tick where the pump entered COMPLETE counted toward the
5-tick timer in one path and not in the other. Neither of us caught it at
first; I found it while reading traces. The fix was to count a timer tick
only when the state at the end of the tick is the same as the state at the
start. Now COMPLETE is always 5 ticks and the AUTHORIZED timeout is exactly
60. What I learned: a reference that agrees with you isn't proof. I had to
check the trace against the rule myself.
