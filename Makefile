CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wpedantic
PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin

PKG_CFLAGS := $(shell pkg-config --cflags expat 2>/dev/null)
PKG_LIBS   := $(shell pkg-config --libs expat 2>/dev/null)
ifeq ($(strip $(PKG_LIBS)),)
PKG_LIBS   := -lexpat
endif

all: psearch

psearch: psearch.c
	$(CC) $(CFLAGS) $(PKG_CFLAGS) -o $@ $< $(PKG_LIBS)

install: psearch pt
	install -Dm755 psearch $(DESTDIR)$(BINDIR)/psearch
	install -Dm755 pt      $(DESTDIR)$(BINDIR)/pt

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/psearch $(DESTDIR)$(BINDIR)/pt

clean:
	rm -f psearch

.PHONY: all install uninstall clean
