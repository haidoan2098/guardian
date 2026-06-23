# Guardian — build the CLI (GLib) and the break overlay (GTK4) separately,
# so the CLI can be built even before the GTK4 dev headers are installed.

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= $(HOME)/.local
BINDIR  := $(PREFIX)/bin
BUILD   := build

GLIB_CFLAGS := $(shell pkg-config --cflags glib-2.0)
GLIB_LIBS   := $(shell pkg-config --libs glib-2.0)
GTK_CFLAGS  := $(shell pkg-config --cflags gtk4 2>/dev/null)
GTK_LIBS    := $(shell pkg-config --libs gtk4 2>/dev/null)

CLI    := $(BUILD)/guardian
BREAK  := $(BUILD)/guardian-break

.PHONY: all cli break clean install

all: cli break

# Terminal control — needs only GLib.
cli: $(CLI)

CLI_SRCS := src/main.c src/commands.c src/systemd.c src/config.c
CLI_HDRS := src/commands.h src/systemd.h src/config.h

$(CLI): $(CLI_SRCS) $(CLI_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) $(GLIB_CFLAGS) -o $@ $(CLI_SRCS) $(GLIB_LIBS)

# Break overlay — needs GTK4 (install libgtk-4-dev first).
break: $(BREAK)

$(BREAK): src/break.c src/config.c src/config.h | $(BUILD)
	@test -n "$(GTK_LIBS)" || { echo "error: gtk4 dev headers not found (install libgtk-4-dev)"; exit 1; }
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -o $@ src/break.c src/config.c $(GTK_LIBS)

$(BUILD):
	mkdir -p $(BUILD)

install: all
	install -d $(BINDIR)
	install -m 0755 $(CLI) $(BINDIR)/guardian
	install -m 0755 $(BREAK) $(BINDIR)/guardian-break

clean:
	rm -rf $(BUILD)
