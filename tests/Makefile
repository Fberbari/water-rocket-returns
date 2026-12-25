# Host-side tests for pure-C logic (filters, apogee detection) - no HAL here.
CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -I../firmware/Core/Inc/logic
SRC := $(wildcard ../firmware/Core/Src/logic/*.c)
HDR := $(wildcard ../firmware/Core/Inc/logic/*.h) $(wildcard *.h)
TESTS := $(wildcard test_*.c)

all: $(TESTS:.c=)
	@[ -n "$^" ] || { echo "ERROR: no tests found (tests/test_*.c)" >&2; exit 1; }
	@for t in $^; do ./$$t || exit 1; done; echo "all tests passed"

test_%: test_%.c $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o $@ $< $(SRC) -lm

clean:
	rm -f $(TESTS:.c=)
.PHONY: all clean
