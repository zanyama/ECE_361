CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra
LDLIBS  = -lm

OBJS = main.o sensor.o fsm.o store.o aux.o report.o iom361_r4.o bits.o status.o clock.o scenario.o panel.o

pump: $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o pump $(LDLIBS)

main.o: main.c iom361_r4.h scenario.h panel.h sensor.h fsm.h status.h bits.h clock.h store.h aux.h report.h
scenario.o: scenario.c scenario.h
panel.o: panel.c panel.h
sensor.o: sensor.c sensor.h iom361_r4.h
fsm.o: fsm.c fsm.h
store.o: store.c store.h sensor.h fsm.h
aux.o: aux.c aux.h
report.o: report.c report.h store.h sensor.h fsm.h clock.h
iom361_r4.o: iom361_r4.c iom361_r4.h
bits.o: bits.c bits.h
status.o: status.c status.h bits.h fsm.h
clock.o: clock.c clock.h

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

tests/test_sensor.o: tests/test_sensor.c sensor.h iom361_r4.h
	$(CC) $(CFLAGS) -I. -c tests/test_sensor.c -o tests/test_sensor.o

tests/test_sensor: tests/test_sensor.o sensor.o iom361_r4.o
	$(CC) $(CFLAGS) tests/test_sensor.o sensor.o iom361_r4.o -o tests/test_sensor $(LDLIBS)

tests/test_store.o: tests/test_store.c store.h sensor.h fsm.h
	$(CC) $(CFLAGS) -I. -c tests/test_store.c -o tests/test_store.o

tests/test_store: tests/test_store.o store.o
	$(CC) $(CFLAGS) tests/test_store.o store.o -o tests/test_store $(LDLIBS)

tests/test_fsm.o: tests/test_fsm.c fsm.h
	$(CC) $(CFLAGS) -I. -c tests/test_fsm.c -o tests/test_fsm.o

tests/test_fsm: tests/test_fsm.o fsm.o
	$(CC) $(CFLAGS) tests/test_fsm.o fsm.o -o tests/test_fsm $(LDLIBS)

tests/test_status.o: tests/test_status.c status.h bits.h fsm.h
	$(CC) $(CFLAGS) -I. -c tests/test_status.c -o tests/test_status.o

tests/test_status: tests/test_status.o status.o bits.o
	$(CC) $(CFLAGS) tests/test_status.o status.o bits.o -o tests/test_status $(LDLIBS)

tests/test_clock.o: tests/test_clock.c clock.h
	$(CC) $(CFLAGS) -I. -c tests/test_clock.c -o tests/test_clock.o

tests/test_clock: tests/test_clock.o clock.o
	$(CC) $(CFLAGS) tests/test_clock.o clock.o -o tests/test_clock $(LDLIBS)

tests/test_aux.o: tests/test_aux.c aux.h
	$(CC) $(CFLAGS) -I. -c tests/test_aux.c -o tests/test_aux.o

tests/test_aux: tests/test_aux.o aux.o
	$(CC) $(CFLAGS) tests/test_aux.o aux.o -o tests/test_aux $(LDLIBS)

tests/test_report.o: tests/test_report.c report.h store.h sensor.h fsm.h
	$(CC) $(CFLAGS) -I. -c tests/test_report.c -o tests/test_report.o

tests/test_report: tests/test_report.o report.o store.o clock.o fsm.o
	$(CC) $(CFLAGS) tests/test_report.o report.o store.o clock.o fsm.o -o tests/test_report $(LDLIBS)

test: pump tests/test_sensor tests/test_store tests/test_fsm tests/test_status tests/test_clock tests/test_aux tests/test_report
	sh tests/run_all.sh

# make asan: rebuild everything with AddressSanitizer + UndefinedBehaviorSanitizer,
# run make test, and fail if a sanitizer reported anything (added by Claude)
ASAN_FLAGS = -g -fsanitize=address,undefined -fno-sanitize-recover=all

asan:
	$(MAKE) clean
	-$(MAKE) test CFLAGS="$(CFLAGS) $(ASAN_FLAGS)" > asan.log 2>&1
	$(MAKE) clean-build
	@grep 'make test:' asan.log
	@! grep -E 'ERROR: |runtime error' asan.log
	@grep -q ' 0 failed$$' asan.log
	@echo "asan: clean (full output in asan.log)"

# clean-build: what was compiled; clean: that and asan.log (make asan uses
# clean-build after its run, so it can still read its log)
clean-build:
	rm -f *.o tests/*.o pump tests/test_sensor tests/test_store tests/test_fsm tests/test_status tests/test_clock tests/test_aux tests/test_report

clean: clean-build
	rm -f asan.log

.PHONY: test clean clean-build asan
