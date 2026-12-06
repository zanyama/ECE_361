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

For the last round of changes (12-04), Claude made an HTML page with one item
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
- the 11-30 hardening in `main.c`, after Claude reviewed the code and I
  asked it to make the fixes: `parse_time` (rejects `--report` arguments
  that aren't numbers), `exit_code` (a failure in the loop stops the run
  but still frees the store and aux), checks on `store_insert`, `aux_add`
  and both register writes, and the `pump_t` initializer with named fields.
  The bug it found: when the store was full (1024 readings), `main` ignored
  `store_insert`'s -1, and later readings were silently lost
- the hot-card fix in `run_events`: a card swiped while already too hot
  stayed AUTHORIZED, because TEMP_HIGH only fires when the temperature
  crosses 45.0 C. Now `run_events` sends TEMP_HIGH after the card, so the
  sale goes to PAUSED. Also `scenarios/hot_card.txt` and its expected trace
- the nan/inf check in `scenario.c`
- the `make asan` target in the `Makefile`
- removing the leftover skeleton comments in `main.c`, `aux.c`, `report.c`
  and `fsm.c`
- `store.c` version 2 (12-01, on request): one tree node per key, each
  with a linked list of its records, so steady humidity no longer makes
  one long branch (height 1 instead of 1024). My first tree (one node per
  record, equal keys right) is in git history (21cf496). Also the new
  store tests (1024 same key, full store, 3 keys x 30 incl. order checks),
  insert ordering through `record_compare` (after `/code-review` flagged it),
  and the `store.h` comments
- the design of the first report: walk every record with `store_walk`, keep
  the ones in the window, sort them by time. It cost O(n + m^2), and Claude
  did not flag that in its reviews
- the 12-04 changes, where Claude drafted the starter code and I chose the
  values for the blanks (for example `a->count` as the next free slot, the
  arguments to `qsort`, where the `aux_sort` call goes, `lo = mid + 1`,
  `hi = mid`, and the `<= t1` test); Claude then put the checked code into
  the files:
  - `aux_add` now only appends and `aux_sort` sorts once, after the loop
    (`aux.h`, `aux.c`, `main.c`)
  - `store_between`, a binary search over the records in time order
    (`store.h`, `store.c`), and `report_collect` rewritten to use it
    (`report.c`; `sort_by_time` and `keep_if_in_window` are gone)
- `aux_find` and `aux_count_above` sort first if an add came after the last
  sort (12-04, on request): a `sorted` flag in `struct aux` that `aux_add`
  clears and `aux_sort` sets, and `test_lazy_sort`. I asked whether they
  should check; Claude suggested the flag instead of scanning the array, and
  I chose to have them sort by themselves. `aux_get` still never sorts,
  because two tests read the append order through it
- two tests from the code review (12-04): the count after 2 inserts in
  `tests/test_store.c`, and a loop in `tests/test_fsm.c` that checks every
  `fsm_table` cell is filled in. Claude wrote them because I couldn't run
  them from where I was
- `store_insert` refuses a record older than the last one (12-04, a code
  review finding), with its tests, the `store.h` comment and a SPEC sentence
- three small fixes from the code review (12-04): `scenario_load` rejects
  trailing junk and a second `start` line (`scenario.c`, with the scenarios
  `bad_junk.txt`, `bad_two_start.txt`); `round_tenth` no longer gives -0.0
  (`sensor.c`, `neg_zero.txt`); `parse_time` rejects a number that is too big
  (`main.c`). Also new Known limits bullets in `SPEC.md`
- the held trigger through a heat pause (12-04, the rule is mine): a
  squeeze that was pumping and is still held when it cools carries on, with
  no new squeeze (`held` in `pump_t` and the TEMP_OK branch of `run_events`
  in `main.c`). Claude's first version also counted a squeeze made while it
  was hot; that contradicted my own SPEC decision, so the flag is now set
  only by a squeeze that started pumping. New scenario `held_heat.txt`;
  `sale.txt` and `thresholds.txt` traces changed, and their comments and
  the SPEC decision were updated
- the growing store (12-04, on request): `store.c` now keeps `entries[]`
  and `nodes[]` on the heap, doubling from 64, with index links (-1 for
  none) instead of pointers, plus `test_growth` (5000 records, 100 keys) and
  the 3000-line report test. `report_print` prints as it reads, so the
  `REPORT_MAX` buffer no longer limits it. And `scenario_at` takes a
  starting index (`main.c` keeps `line_idx`), so a run is O(ticks + lines).
  My draft of the store change on the workbook page said what to change;
  Claude wrote it
- the fixes from the last `/code-review` (12-04, I asked for all of them):
  `store_insert` refuses a destroyed store and `store_destroy` doesn't free
  twice; `nodes[]` grows on its own; `scenario_load` rejects a line too long,
  a tick out of range, and junk or an out-of-range value on the `start` line;
  `scenario_at` ignores a `from` after the tick; `clock_format` leaves
  `XXXX-XX-XX XX:XX:XX` when it fails; `report_collect` returns the whole
  count; `regress.sh` checks `pump`'s exit code and `run_all.sh` checks each
  program's; five new `bad_*.txt` scenarios and the new tests
- the fixes from the review after that (12-04, all 11): `clock_format` puts
  the placeholder back when `strftime` fails; `scenario_load` checks
  `start + tick`, the switches field, and read errors; the 60-tick timer
  starts over when it cools (`main.c`, `vapor_timer.txt`); `held` is cleared
  last in `run_events`; `store_insert` refuses nan or huge humidity and
  copies the record first; `make asan` no longer calls a broken run clean;
  two comments. Plus the new tests and `bad_*.txt` scenarios
- the fixes from the third review (12-04, all 7): `scenario_load` now reads
  each field with `strtoll` / `strtof` / `strtoull` (the helpers `read_ll`,
  `read_float`, `read_hex`, `rest_is_empty`) instead of the `sscanf` from my
  HW6, and rejects values the sensor can't hold; `store_insert` takes only
  0..100 %RH; `aux_add` refuses nan; `main` exits 1 if the output can't be
  written; `make clean` removes `asan.log`. Five more `bad_*.txt` scenarios
- the fixes from the fourth review (12-04, 11 of 12; the 12th was a SPEC
  sentence about a trigger held into a new sale): a `#` comment stuck to the
  last field is a comment again (Claude's third-round parser had broken
  that), `skip_space` skips all whitespace, a tiny float like `1e-40` is
  accepted, a long comment line is skipped instead of rejected,
  `store_find` and `store_between` stop at the records there were when they
  started, and comments in `store.h`, `report.h`, `main.c`, `test_fsm.c`.
  The scenarios `long_comment`, `comment_glued`, `tiny_number`, a new
  `bad_long_line`, and `test_visit_inserts` in `tests/test_store.c`
- the fixes from the fifth review (12-04, all 8): `read_line` replaces
  `fgets` in `scenario_load` (reads each line whole, so a long line of
  spaces or a `'\0'` byte can't split or hide a line; two of these were
  holes Claude's round-4 changes opened), `store_walk` skips what its
  visits add, hex temp/rh refused, a `_Static_assert` for 64-bit `time_t`,
  comments in `store.h` and `scenario.h`. Nine more scenarios, the
  directory check in `tests/regress.sh`, `test_walk_inserts`
- the fixes from the sixth review (12-04): a read error in the middle of a
  line gives "cannot open" again (`read_line` had made it "bad line N"),
  a check in `tests/regress.sh` that `long_blank.txt` still has its
  spaces, a merged comment in `store.c`, a SPEC note on byte-order marks
- from the seventh review (12-05, nothing important): "cannot open or
  read", `bad_long_line` and `bad_switch_sign` now test the check they are
  named for, the reentrancy tests grow the store mid-visit, comments in
  `store.h`, `report.h`, SPEC, `tests/regress.sh`
- from a final review of the whole project (12-05, which I asked for): it
  said a card swiped on the tick COMPLETE times out was "lost", and Claude
  moved COMPLETE's timer before the switches so that card started a sale.
  I undid that (my rule: a switch counts in the state the tick started in,
  so that card is ignored, like one on the AUTH_TIMEOUT tick); Claude put
  the timer back and rewrote `scenarios/card_on_idle.txt` to test my rule.
  Also from that review: the "destroy empty" tests in
  `tests/test_store.c`; the missing credits in the `main.c` and `aux.c`
  headers; two comments; SPEC: two switches in one tick, CRLF and `+` signs
  in Known limits, and the duplicate-keys reason
- removing unused code (12-06, which I asked for): `panel_led` and
  `panel_toggle` (from my HW6, never called here), and `report_collect`
  with `REPORT_MAX` (only the tests still used it). Claude moved its window
  tests in `tests/test_report.c` over to `report_print`'s output
- two switches in one tick (12-06, the rule is mine): once one switch
  changes the state, the others that tick are ignored, so CARD and TRIGGER
  together from IDLE only authorize (`sw` in `run_events`, `main.c`).
  Claude wrote the code, `scenarios/two_switches.txt` and the SPEC bullet
- the tests for the `aux_sort` and `store_between` changes above: the `aux_sort` calls and new tests in
  `tests/test_aux.c`, and the 12 `store_between` tests in
  `tests/test_store.c`. I wrote the list of cases; Claude wrote the code
- in `SPEC.md`: the state machine drawing, the State and Event columns of
  the transition table, and the section headings with TODO questions
  that I answered. Also the starter text for the sections I answered on
  12-04 (action list, timers, unexpected input, card while too hot, trigger
  held, event code, tree, duplicate keys, aux, sort once, report, 2038,
  states, sorted array vs. an alternative). I picked the options and edited
  the text, and Claude put it in. Claude changed three things in my
  answers: the report example line, the first bullet of "Known limits" (the
  report is no longer O(n + m^2)), and it turned my list in "Sorted array
  vs. an alternative" into one paragraph

## What I wrote

- `fsm.h`, `fsm.c` and `tests/test_fsm.c` (apart from the `fsm_state_name`
  part above)
- `status.h`, `status.c` and `tests/test_status.c`, and the status word
  layout in `SPEC.md`
- `clock.c`
- the bodies of `aux.c` and `report.c` as they were before 12-04
- `store.c` version 1: find, walk, height, and the first tree (a node pool
  inside `struct store`; one node per record, equal keys go right). Claude
  walked me through it step by step. Version 2 (one node per key) is
  Claude's, above.
- the loop and function bodies in `main.c`
- `sensor.h`, `sensor.c` and `tests/test_sensor.c`
- `scenario.c/.h` and `panel.c/.h`, copied from my HW6; `bits.c/.h`, copied
  from my HW1
- `scenarios/normal_sale.txt`
- `SPEC.md`: the Next state and Action columns of the transition table,
  the status word section, and the first Decisions (card during pumping,
  trigger while paused, hang-up and timeout while authorized or paused,
  TEMP_HIGH while authorized). For the sections Claude drafted on 12-04 (see
  above), I chose the options and edited the text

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
