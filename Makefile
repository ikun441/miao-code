CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
LDLIBS ?= -lm
.PHONY: all test clean
all: miao
miao: src/miao.c
	$(CC) $(CFLAGS) $< $(LDLIBS) -o $@
test: miao
	sh tests/smoke.sh ./miao
	python3 tests/regression.py ./miao
clean:
	rm -f miao
