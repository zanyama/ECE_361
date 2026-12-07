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

For the 12-04 round of changes, Claude made an HTML page with one item
per to-do. Each item showed the code as it was, multiple-choice questions, and
a starter text filled in from my picks. I picked the answers and edited the
text, the page checked each one with a quick Claude call, and then Claude
checked it again and put it in the files. In those items the starter code
(with its blanks) came from Claude, and I chose what went in the blanks.

## What Claude wrote

**Headers and skeletons** (Claude wrote the interface and a skeleton with
TODO steps; I wrote the function bodies):
- `aux.h`, and the skeleton of `aux.c`
- `report.h`, and the skeleton of `report.c`
- the skeleton of `main.c` (`pump_t`, the helper stubs, the setup and
  teardown in `main`)
- the `fsm_state_name` prototype and stub in `fsm.h` / `fsm.c`

**Whole files or changes:**
- **Files:** `clock.h` (I wrote `clock.c`), the `Makefile` (every change,
  `make asan` too), the comments in `store.h`, `tests/regress.sh`,
  `tests/run_all.sh`, and a first draft of this file, which I then edited.
- **Tests:** `tests/test_clock.c`, `tests/test_aux.c`, `tests/test_report.c`,
  the `fsm_state_name` tests and the full-`fsm_table` check in
  `tests/test_fsm.c`, and in `tests/test_store.c` the tree, growth,
  `store_between`, time-order, count-after-2-inserts, insert-during-visit
  and destroy tests. For the
  `aux_sort` and 12 `store_between` tests I wrote the list of cases; Claude
  wrote the code.
- **Scenarios:** every scenario except `normal_sale.txt`, and every file in
  `scenarios/expected/`.
- **Pump logic:**
    - the timer fix (commit 6dc0e10): a timer counts a tick only if the state
      hasn't changed since the start of the tick
    - the hot-card fix: a card swiped while already too hot stayed
      AUTHORIZED, because TEMP_HIGH only fires when crossing 45.0 C. Now
      `run_events` sends TEMP_HIGH after the card
    - the held trigger through a heat pause (12-04, my rule): `held` and the
      TEMP_OK branch. Claude's first version also counted a squeeze made while
      hot, against my SPEC; now only a squeeze that started pumping sets it
    - a card on COMPLETE's last tick (12-05): the final review called it
      "lost" and Claude made it start a sale. I undid that (my rule: a switch
      counts in the state the tick started in); Claude put the timer back and
      rewrote `card_on_idle.txt`
    - two switches in one tick (12-06, my rule): once one switch changes the
      state, the others that tick are ignored (`sw` in `run_events`)
- **Data structures:**
    - `store.c` version 2 (12-01, on request): one node per key, each with a
      list of its records, so steady humidity no longer makes one long branch
      (height 1 instead of 1024). My first tree is in git history (21cf496)
    - the first report design: walk every record and sort the window,
      O(n + m^2). Claude did not flag the cost in its reviews
    - 12-04, where Claude drafted starter code and I chose the blanks
      (`a->count`, the `qsort` arguments, where `aux_sort` goes,
      `lo = mid + 1`, `hi = mid`, the `<= t1` test): `aux_add` only appends
      and `aux_sort` sorts once; `store_between`, a binary search over the
      records in time order
    - the `sorted` flag (12-04, on request): `aux_find` and `aux_count_above`
      sort first if needed. Claude suggested the flag; I chose to have them
      sort by themselves
    - `store_insert` refuses a record older than the last one (12-04)
    - the growing store (12-04, on request): `entries[]` and `nodes[]` on the
      heap, doubling, with index links instead of pointers, and `scenario_at`
      with a starting index (O(ticks + lines)). My draft on the workbook page
      said what to change; Claude wrote it
- **Cleanup:** the nan/inf check in `scenario.c`; the leftover skeleton
  comments in `main.c`, `aux.c`, `report.c` and `fsm.c`; removing unused code
  (12-06, on request): `panel_led`, `panel_toggle`, `report_collect` and
  `REPORT_MAX`
- **SPEC.md:** the state machine drawing (an image since 12-06), the State and
  Event columns of the transition table, and the section headings with TODO
  questions that I answered. On 12-04, the starter text for the sections I
  answered; I picked the options and edited the text. Claude changed three
  things in my answers: the report example line, the first Known limits
  bullet, and my list in "Sorted array vs. an alternative" into one
  paragraph. On 12-06 (on request): the end of that paragraph
  (I questioned the old reason), Known limits cut down and split, and
  Decisions as a table

**Code review fixes** (I asked for them each time; each round also added its
tests, `bad_*.txt` scenarios and comments):

| When | Round | What Claude changed |
|---|---|---|
| 11-30 | first review | `main.c` hardening: `parse_time`, `exit_code`, checks on `store_insert`, `aux_add` and both register writes, named fields in `pump_t`. It found that a full store silently lost readings |
| 12-01 | `/code-review` of store v2 | `record_compare` returns -1, 0 or 1 without subtracting, and insert goes through it; insert-order tests in `tests/test_store.c` |
| 12-04 | small fixes | `scenario_load` rejects trailing junk and a second `start`; `round_tenth` no longer gives -0.0; `parse_time` rejects a number too big; two tests I couldn't run from where I was |
| 12-04 | 1st 12-04 review (all 14) | destroyed store refused, no double free; `nodes[]` grows on its own; long line, tick range and bad `start` rejected; `scenario_at` ignores a later `from`; `clock_format` placeholder; exit codes checked in `regress.sh` and `run_all.sh` |
| 12-04 | 2nd (all 11) | `strftime` failure handled; `start + tick`, switches and read errors checked; the 60-tick timer starts over when it cools; `held` cleared last; `store_insert` refuses nan or huge humidity and copies the record first; `make asan` fix |
| 12-04 | 3rd (all 7) | fields read with `strtoll` / `strtof` / `strtoull` instead of my HW6 `sscanf`; values the sensor can't hold rejected; `aux_add` refuses nan; exit 1 if output fails; `make clean` removes `asan.log` |
| 12-04 | 4th (11 of 12) | a `#` comment stuck to a field works again (Claude's 3rd-round parser broke it); all whitespace skipped; `1e-40` accepted; long comment lines skipped; `store_find` and `store_between` stop at the records there were when they started |
| 12-04 | 5th (all 8) | `read_line` replaces `fgets` (closing two holes from Claude's round 4); `store_walk` skips what its visits add; hex temp/rh refused; `_Static_assert` for 64-bit `time_t` |
| 12-04 | 6th | a mid-line read error says "cannot open" again; the `long_blank.txt` check; the byte-order mark note |
| 12-05 | 7th | "cannot open or read"; `bad_long_line` and `bad_switch_sign` test what they're named for; reentrancy tests grow the store |
| 12-05 | final | the card on COMPLETE's last tick (above); "destroy empty" tests; missing credits in `main.c` and `aux.c`; SPEC notes |
| 12-06 | triple-checks 1 to 3 | credits fixed here and in the `main.c` header; 11 new `bad_*.txt` files so every rejection in SPEC has one; `bad_missing_field.txt` fixed to test a missing field; `held_timeout.txt`, `paused_zero.txt` and a heat case in `two_switches.txt` for the Decisions table; SPEC wording. Round 2: `bad_frac_tick`, `bad_tick_down`, `bad_temp_low`, `bad_rh_low`, `bad_start_overflow`, `bad_inf`, `plus_sign.txt` and a `+` sign report check; "by Claude" notes in `sensor.c`, `clock.h`, `aux.h`, `scenario.h`, `state_machine.svg`; comment fixes. Round 3: the `scenario.h` credit, error checks in `tests/regress.sh` (usage, bad `--report` arguments, a missing file, a failed write), SPEC wording |

## What I wrote

- `fsm.h`, `fsm.c` and `tests/test_fsm.c` (apart from the `fsm_state_name`
  tests and the full-table check, which are Claude's)
- `status.h`, `status.c` and `tests/test_status.c`, and the status word
  layout in `SPEC.md`
- `clock.c`
- the bodies of `aux.c` and `report.c` as they were before 12-04
- `store.c` version 1: find, walk, height, and the first tree (a node pool
  inside `struct store`; one node per record, equal keys go right). Claude
  walked me through it step by step. Version 2 (one node per key) is
  Claude's, above.
- the loop and function bodies in `main.c`
- `sensor.h`, `sensor.c` and `tests/test_sensor.c`, except Claude's
  `round_tenth` -0.0 fix
- `scenario.c/.h` and `panel.c/.h`, copied from my HW6; `bits.c/.h`, copied
  from my HW1. Claude has since rewritten much of `scenario.c` (the field
  readers, `read_line` and the input checks listed above) and wrote the
  other limits in `scenario.h` (`SCENARIO_MAX_LINES` is mine)
- `scenarios/normal_sale.txt`
- `SPEC.md`: the Next state and Action columns of the transition table,
  the status word section, and the first Decisions (card during pumping,
  trigger while paused, hang-up and timeout while authorized or paused,
  TEMP_HIGH while authorized). For the sections Claude drafted on 12-04 (see
  above), I chose the options and edited the text

## Study aids Claude made

These are not part of the submission. I used them to understand and
explain the design:
- an explainer page with diagrams of the design (registers, one tick, the
  state machine, the status word, the store):
  https://claude.ai/artifact/MNyLEh9sfq4fyAvktB2aG9
- a simulator that runs the same rules as `./pump` tick by tick and shows
  the events, status word, LEDs and the reading tree (checked against
  `./pump` on all 63 scenarios as of 12-06):
  https://claude.ai/artifact/MoaEzT1CWQ6vAkQ9NszFRi
- a study guide for the oral quiz, with practice questions:
  https://claude.ai/artifact/RwCSM8jqqCBhAPdtmuoz7F
- the 12-04 workbook page described under "How I used it"

## One thing the tool got wrong

The tick counting in the timers. When Claude checked my `main.c` design
against its own reference run, it reported that the design was right. But
in that design COMPLETE lasted 5 ticks after LIMIT_REACHED and only 4
after HANG_UP. The tick where the pump entered COMPLETE counted toward the
5-tick timer in one path and not in the other. Neither of us caught it at
first; it showed up when I ran the scenarios and looked at the output. The fix was to count a timer tick
only when the state at the end of the tick is the same as the state at the
start. Now COMPLETE is always 5 ticks and the AUTHORIZED timeout is exactly
60. What I learned: a reference that agrees with you isn't proof. I had to
check the trace against the rule myself.

A second one: Claude's first review of my code said the event logic was
fine. Only a later pass, testing a card swiped while it was already hot,
found that the sale stayed AUTHORIZED and timed out, against my own SPEC
decisions. The scenarios we had never started a sale while it was hot.

A third one: the first report design walked every record and sorted the
window, which costs O(n + m^2). Two `/code-review` passes said the report
was correct and did not question the cost, because they checked for wrong
answers and not for design. It came up when I was quizzed on the code. The
fix is `store_between`, which reads the records in time order with a binary
search.
