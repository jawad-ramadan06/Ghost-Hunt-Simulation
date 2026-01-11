CC = gcc
CFLAGS = -Wall -pthread -g
TARGET = ghostHunt
SOURCES = main.c implementations.c helpers.c

all: $(TARGET)

$(TARGET): $(SOURCES) defs.h helpers.h
	$(CC) $(SOURCES) $(CFLAGS) -o $(TARGET)

clean:
	rm -f $(TARGET) log_*.csv

.PHONY: all clean
