#!/bin/sh
# run_all.sh: what make test runs (written by Claude). Runs every unit
# test program and then the scenario tests (regress.sh), adds up the
# "N of M ... passed" line each one prints, and ends with ONE line: the
# number of tests that passed and failed (ASSIGNMENT.md section 6).
# Every program runs even if an earlier one fails, so the total counts
# them all. A program that prints no summary, or passes everything but
# exits nonzero, counts as broken. Exits 1 if anything failed, so that make test fails.
passed=0
total=0
broken=0

for prog in tests/test_sensor tests/test_store tests/test_fsm tests/test_status \
            tests/test_clock tests/test_aux tests/test_report "sh tests/regress.sh"; do
    out=$($prog 2>&1)
    rc=$?
    echo "$out"
    # the last "N of M" line is that program's summary
    line=$(echo "$out" | grep -E '^[0-9]+ of [0-9]+ .*passed' | tail -1)
    if [ -z "$line" ]; then
        echo "BROKEN  $prog printed no summary (crashed?)"
        broken=$((broken + 1))
        continue
    fi
    p=$(echo "$line" | cut -d' ' -f1)
    m=$(echo "$line" | cut -d' ' -f3)
    # every check passed but the program still exited nonzero (it crashed
    # after its summary, or its exit code is wrong): count it as broken
    if [ "$p" -eq "$m" ] && [ $rc -ne 0 ]; then
        echo "BROKEN  $prog passed $p of $m but exited $rc"
        broken=$((broken + 1))
    fi
    passed=$((passed + p))
    total=$((total + m))
done

failed=$((total - passed))
echo
if [ $broken -eq 0 ]; then
    echo "make test: $passed passed, $failed failed"
else
    echo "make test: $passed passed, $failed failed, $broken programs broken"
fi
[ $failed -eq 0 ] && [ $broken -eq 0 ]
