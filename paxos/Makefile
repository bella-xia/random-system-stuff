
cc = gcc
CFLAGS = -g -Wall
SRCDIR = .
LIBDIR = lib

TARGET = a.out

PROTO ?= 00-naive-maj.c

SOURCES = main.c network.c node.c server.c $(PROTO) $(LIBDIR)/pqueue.c

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

clean:
	rm -rf $(TARGET)

.PHONY: all clean
