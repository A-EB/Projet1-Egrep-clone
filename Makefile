CC = gcc
CFLAGS = -O3 -Wall -Wextra -std=c11
LDFLAGS = -lm

# Binaires générés
TARGET_EGREP = my_egrep
TARGET_BENCH = testbeds

SRCS_COMMON = automata.c kmp.c
OBJS_COMMON = $(SRCS_COMMON:.c=.o)

all: $(TARGET_EGREP) $(TARGET_BENCH)

$(TARGET_EGREP): main.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(TARGET_BENCH): testbeds.o $(OBJS_COMMON)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c egrep_clone.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f *.o $(TARGET_EGREP) $(TARGET_BENCH)