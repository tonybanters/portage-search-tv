CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wpedantic

PKG_CFLAGS := $(shell pkg-config --cflags expat 2>/dev/null)
PKG_LIBS   := $(shell pkg-config --libs expat 2>/dev/null)
ifeq ($(strip $(PKG_LIBS)),)
PKG_LIBS   := -lexpat
endif

psearch: psearch.c
	$(CC) $(CFLAGS) $(PKG_CFLAGS) -o $@ $< $(PKG_LIBS)

clean:
	rm -f psearch

.PHONY: clean
