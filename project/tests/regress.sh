#!/bin/sh
# regress.sh: the scenario tests (written by Claude, from the hw06 regress.sh).
# Runs ./pump on every scenario in scenarios/ and compares the trace with
# the file of the same name in scenarios/expected/, and checks the exit code
# (1 for bad_*.txt, 0 for the rest). Then replays
# scenarios/report.txt with --report over each window below and compares
# with scenarios/expected/report_<case>.txt.
# Run it from project/ (make test does). Exits 1 if anything differs, so
# that make test fails.
fail=0
pass=0

check() {   # check <name> <expected file> <expected exit code> <command...>
    name=$1; want=$2; want_rc=$3; shift 3
    tmp=$(mktemp)
    "$@" > "$tmp" 2>&1
    rc=$?
    if [ $rc -ne "$want_rc" ]; then
        echo "FAIL  scenario $name   (exit code $rc, want $want_rc)"
        fail=$((fail + 1))
    elif diff "$tmp" "$want" > /dev/null; then
        echo "PASS  scenario $name"
        pass=$((pass + 1))
    else
        echo "FAIL  scenario $name   (see: $* | diff - $want)"
        fail=$((fail + 1))
    fi
    rm -f "$tmp"
}

# long_blank.txt is only a test if its line 3 really is 300 spaces (an
# editor that trims trailing spaces on save would empty it without a word)
if [ "$(sed -n 3p scenarios/long_blank.txt | wc -c)" -gt 255 ]; then
    echo "PASS  scenario long_blank.txt still has its 300 spaces"
    pass=$((pass + 1))
else
    echo "FAIL  scenario long_blank.txt: line 3 lost its spaces (an editor trimmed it?)"
    fail=$((fail + 1))
fi

# a scenario named bad_*.txt must be rejected: pump exits 1. Every other
# one must run cleanly: pump exits 0
for input in scenarios/*.txt; do
    name=$(basename "$input")
    case $name in
        bad_*) rc=1 ;;
        *)     rc=0 ;;
    esac
    check "$name" "scenarios/expected/$name" $rc ./pump "$input"
done

# a directory opens but can't be read: "cannot open or read", exit 1, not
# a run on part of it. (It fails on the first byte. A read error in the
# middle of a line, which scenario_load also turns into -1, can't be made
# from a script: no test covers that path)
check "a directory as the file" scenarios/expected/directory.txt 1 ./pump scenarios

# the --report runs all exit 0
check_report() { name=$1; want=$2; shift 2; check "$name" "$want" 0 "$@"; }

# report.txt starts at 1791273600 (tick 0) and ends at tick 40
R=scenarios/report.txt
E=scenarios/expected
check_report "report: both ends on a reading"  $E/report_both_ends.txt  ./pump $R --report 1791273610 1791273620
check_report "report: t0 == t1"                $E/report_one_tick.txt   ./pump $R --report 1791273615 1791273615
check_report "report: t0 after t1"             $E/report_backwards.txt  ./pump $R --report 1791273620 1791273610
check_report "report: window before the run"   $E/report_before.txt     ./pump $R --report 1791273500 1791273599
check_report "report: window after the run"    $E/report_after.txt      ./pump $R --report 1791273641 1791273700
check_report "report: window starts early"     $E/report_overlap.txt    ./pump $R --report 1791273595 1791273602
check_report "report: the whole run"           $E/report_whole.txt      ./pump $R --report 1791273600 1791273640
check_report "report: + signs on t0 and t1"    $E/report_one_tick.txt   ./pump $R --report +1791273615 +1791273615

# the error paths that aren't a scenario file: each exits 1 with its message
# (checks by Claude, 12-06)
check "no arguments: usage"            $E/err_usage.txt      1 ./pump
check "a missing file"                 $E/err_missing.txt    1 ./pump scenarios/no_such_file.txt
check "report: a time that isn't one"  $E/err_report_arg.txt 1 ./pump $R --report 12x 5
check "report: a time too big"         $E/err_report_arg.txt 1 ./pump $R --report 99999999999999999999 5
# a full disk: /dev/full refuses every write (Linux only, so skipped elsewhere)
if [ -w /dev/full ]; then
    msg=$(./pump scenarios/sale.txt 2>&1 >/dev/full)
    rc=$?
    if [ $rc -eq 1 ] && [ -n "$msg" ]; then
        echo "PASS  scenario a failed write ($msg)"
        pass=$((pass + 1))
    else
        echo "FAIL  scenario a failed write   (exit code $rc, message '$msg')"
        fail=$((fail + 1))
    fi
fi

echo "$pass of $((pass + fail)) scenario tests passed"
[ $fail -eq 0 ]
