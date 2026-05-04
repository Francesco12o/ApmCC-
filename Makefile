# Makefile â ApmCC+ Build System
# Author: Francesco12o  License: MIT

CC      := gcc
CFLAGS  := -std=c17 -O2 -Wall -Wextra -Wpedantic \
            -Wformat=2 -Wshadow -Wstrict-prototypes \
            -Wmissing-prototypes -D_GNU_SOURCE
LDFLAGS := -lcurl -lpthread -lm
TARGET  := apm
SRCDIR  := src
OBJDIR  := obj
PREFIX  := /usr/local
BINDIR  := $(PREFIX)/bin
MANDIR  := $(PREFIX)/share/man/man1

SRCS    := $(wildcard $(SRCDIR)/*.c)
OBJS    := $(patsubst $(SRCDIR)/%.c, $(OBJDIR)/%.o, $(SRCS))

# Default target
.PHONY: all clean install uninstall distclean pkg

all: $(OBJDIR) $(TARGET)

$(OBJDIR):
	@mkdir -p $(OBJDIR)

$(TARGET): $(OBJS)
	@echo "  LD   $@"
	@$(CC) $(OBJS) -o $@ $(LDFLAGS)
	@echo "  Built: $@ -> $(shell pwd)/$@"

$(OBJDIR)/%.o: $(SRCDIR)/%.c $(SRCDIR)/apm.h
	@echo "  CC   $<"
	@$(CC) $(CFLAGS) -I$(SRCDIR) -c $< -o $@

# Debug build
debug: CFLAGS += -g3 -DDEBUG -fsanitize=address,undefined
debug: LDFLAGS += -fsanitize=address,undefined
debug: all

# Strip release binary
release: all
	@strip --strip-unneeded $(TARGET)
	@echo "  Stripped $(TARGET)"

clean:
	@rm -rf $(OBJDIR) $(TARGET)
	@echo "  Cleaned."

distclean: clean
	@rm -rf pkg/ *.tar.gz *.pkg.tar.zst

install: all
	@echo "  Installing $(TARGET) to $(BINDIR)..."
	@install -Dm755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)
	@echo "  Installing Ruby helper scripts..."
	@install -Dm755 scripts/aur_search.rb $(DESTDIR)$(PREFIX)/share/apm/aur_search.rb
	@install -Dm755 scripts/deps.rb       $(DESTDIR)$(PREFIX)/share/apm/deps.rb
	@echo "  Done. Run 'apm' to get started."

uninstall:
	@rm -f  $(DESTDIR)$(BINDIR)/$(TARGET)
	@rm -rf $(DESTDIR)$(PREFIX)/share/apm
	@echo "  Uninstalled APM."

# Create a distributable tarball
dist: distclean
	@tar -czf apmcc-0120.tar.gz \
	    --exclude='.git' \
	    --transform 's|^\.|ApmCC+|' \
	    .
	@echo "  Created apmcc-0120.tar.gz"

# Build via makepkg (uses PKGBUILD)
pkg:
	@makepkg -f

.DEFAULT_GOAL := all
