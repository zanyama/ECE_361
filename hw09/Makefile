CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic -Werror
CPPFLAGS = -I.
LDFLAGS =

# -fno-sanitize-recover=all makes UBSan stop with a nonzero exit, so make memcheck fails
SANITIZE = -g -fsanitize=address,undefined -fno-sanitize-recover=all

all: tests/test_ht
.PHONY: all test memcheck clean

ht.o: ht.c ht.h
tests/test_ht.o: tests/test_ht.c ht.h

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

tests/test_ht: tests/test_ht.o ht.o
	$(CC) $(CFLAGS) $(LDFLAGS) tests/test_ht.o ht.o -o tests/test_ht

# unit tests: failing stops make
test: tests/test_ht
	./tests/test_ht

# rebuild everything with the sanitizers, run the tests, then clean so the
# next plain make is not left with sanitized objects
memcheck:
	$(MAKE) clean
	$(MAKE) test CFLAGS="$(CFLAGS) $(SANITIZE)" LDFLAGS="$(SANITIZE)"
	$(MAKE) clean

clean:
	rm -f *.o tests/*.o tests/test_ht
