# ungnu - build and test rules.
# See LICENSE file for copyright and license details.
CC ?= cc
CFLAGS ?= -O2 -g
WARN = -std=c11 -Wall -Wextra -Wpedantic -Werror
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share/ungnu
MANDIR ?= $(PREFIX)/share/man/man1

CPPFLAGS += -Iinclude -DUNGNU_DATADIR=\"$(DATADIR)\"

SRC = src/main.c src/args.c src/util.c src/lexer.c src/database.c \
	src/parser.c src/analyze.c src/diagnose.c src/transform.c
OBJ = $(SRC:.c=.o)
TEST_TRANSFORM = tests/test_transform

all: ungnu

ungnu: $(OBJ)
	$(CC) $(CFLAGS) $(WARN) $(LDFLAGS) -o $@ $(OBJ)

.c.o:
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -c -o $@ $<

$(OBJ): include/ungnu.h

test: ungnu test-transform
	sh tests/run.sh

test-transform: $(TEST_TRANSFORM)
	./$(TEST_TRANSFORM)

$(TEST_TRANSFORM): tests/test_transform.c src/transform.c src/parser.c src/util.c include/ungnu.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -o $@ tests/test_transform.c \
		src/transform.c src/parser.c src/util.c

install: ungnu
	install -d $(DESTDIR)$(BINDIR) $(DESTDIR)$(DATADIR) $(DESTDIR)$(MANDIR)
	install -m 755 ungnu $(DESTDIR)$(BINDIR)/ungnu
	install -m 644 data/interfaces $(DESTDIR)$(DATADIR)/interfaces
	install -m 644 ungnu.1 $(DESTDIR)$(MANDIR)/ungnu.1

clean:
	rm -f ungnu $(OBJ) $(TEST_TRANSFORM)

.PHONY: all test test-transform install clean
