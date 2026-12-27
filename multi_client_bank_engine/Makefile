CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -g -pthread
LDFLAGS = -pthread -lm

TARGET  = bank_engine
SRCS    = main.c accounts.c cli.c atm_threads.c stress_test.c audit_ipc.c
OBJS    = $(SRCS:.c=.o)
HEADERS = accounts.h cli.h atm_threads.h stress_test.h audit_ipc.h

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
