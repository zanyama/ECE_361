#!/bin/sh
# regress.sh: the scenario tests (written by Claude, from the hw06 regress.sh).
# Runs ./pump on every scenario in scenarios/ and compares the trace with
# the file of the same name in scenarios/expected/. Then replays
# scenarios/report.txt with --report over each window below and compares
# with scenarios/expected/report_<case>.txt.
# Run it from project/ (make test does). Exits 1 if anything differs, so
# that make test fails.
fail=0
pass=0

check() {   # check <name> <expected file> <command...>
    name=$1; want=$2; shift 2
    if "$@" 2>&1 | diff - "$want" > /dev/null; then
        echo "PASS  scenario $name"
        pass=$((pass + 1))
    else
        echo "FAIL  scenario $name   (see: $* | diff - $want)"
        fail=$((fail + 1))
    fi
}

for input in scenarios/*.txt; do
    name=$(basename "$input")
    check "$name" "scenarios/expected/$name" ./pump "$input"
done

# report.txt starts at 1791273600 (tick 0) and ends at tick 40
R=scenarios/report.txt
E=scenarios/expected
check "report: both ends on a reading"  $E/report_both_ends.txt  ./pump $R --report 1791273610 1791273620
check "report: t0 == t1"                $E/report_one_tick.txt   ./pump $R --report 1791273615 1791273615
check "report: t0 after t1"             $E/report_backwards.txt  ./pump $R --report 1791273620 1791273610
check "report: window before the run"   $E/report_before.txt     ./pump $R --report 1791273500 1791273599
check "report: window after the run"    $E/report_after.txt      ./pump $R --report 1791273641 1791273700
check "report: window starts early"     $E/report_overlap.txt    ./pump $R --report 1791273595 1791273602
check "report: the whole run"           $E/report_whole.txt      ./pump $R --report 1791273600 1791273640

echo "$pass of $((pass + fail)) scenario tests passed"
[ $fail -eq 0 ]
