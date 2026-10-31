CC = gcc
CFLAGS = -O3 -Wall -Wextra -std=c11
LDFLAGS = -lm

TARGET_EGREP = my_egrep
TARGET_BENCH = testbeds
TARGET_TESTS = run_tests

SRCS_COMMON = automata.c kmp.c
OBJS_COMMON = $(SRCS_COMMON:.c=.o)

all: $(TARGET_EGREP) $(TARGET_BENCH) $(TARGET_TESTS)

$(TARGET_EGREP): main.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(TARGET_BENCH): testbeds.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(TARGET_TESTS): tests.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c egrep_clone.h
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TARGET_TESTS)
	./$(TARGET_TESTS)

data:
	sh ./download_data.sh

clean:
	rm -f *.o $(TARGET_EGREP) $(TARGET_BENCH) $(TARGET_TESTS) test_corpus_ci.txt

.PHONY: all test data clean