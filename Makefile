CC ?= gcc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Wpedantic -pthread
CPPFLAGS ?= -Iinclude
LDLIBS ?= -pthread -lm -lgpiod

SOURCES = src/main.c src/queues.c src/threads.c src/output.c src/gpio.c
OBJECTS = $(SOURCES:.c=.o)
TARGET = event_handler

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $@ $(LDLIBS)

src/%.o: src/%.c include/common.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

src/gpio.o: src/gpio.c include/gpio.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET) results.csv snapshots.csv
