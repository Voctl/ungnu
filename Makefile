CC ?= cc
CFLAGS ?= -O2 -g
WARN = -std=c11 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS += -Iinclude

PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share/ungnu

SRC = src/main.c src/args.c src/util.c src/lexer.c
OBJ = $(SRC:.c=.o)

all: ungnu

ungnu: $(OBJ)
	$(CC) $(CFLAGS) $(WARN) $(LDFLAGS) -o $@ $(OBJ)

.c.o:
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -c -o $@ $<

$(OBJ): include/ungnu.h

clean:
	rm -f ungnu $(OBJ)

.PHONY: all clean
