CC ?= cc
CFLAGS ?= -O2 -g
WARN = -std=c11 -Wall -Wextra -Wpedantic -Werror
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share/ungnu

CPPFLAGS += -Iinclude -DUNGNU_DATADIR=\"$(DATADIR)\"

SRC = src/main.c src/args.c src/util.c src/lexer.c src/database.c \
	src/parser.c src/analyze.c src/diagnose.c src/transform.c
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
