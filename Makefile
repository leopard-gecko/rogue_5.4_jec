ifeq ($(MSYSTEM),UCRT64)
include Makefile.win
else
# Rogue 5.4 JEC, English color port
-include config.mk
PROGRAM ?= $(if $(PROG),$(PROG),$(DEFAULT_PROGRAM))
DEFAULT_PROGRAM ?= rogue
FILEDIR ?= .
PREFIX ?= /usr/local
OS ?= $(shell uname -s)
CFLAGS ?= -O2
CRLIB ?= $(if $(LIBS),$(LIBS),$(if $(filter Darwin,$(OS)),-lcurses,-lncursesw -lcrypt))
SOURCES := $(wildcard src/*.c src/jec/*.c src/windows/*.c)
HEADERS := $(wildcard src/*.h src/jec/*.h src/windows/*.h)
OBJECTS := $(patsubst %.c,.obj/%.o,$(SOURCES))
INCLUDES = -Isrc -Isrc/jec -Isrc/windows
FLAGS = -std=gnu89 -w -fsigned-char -fwrapv -fno-strict-aliasing -D_FILE_OFFSET_BITS=64 -DLOADAV -DUCOUNT -DALLSCORES -Wno-error=return-type
ifneq ($(shell $(CC) -Werror -Wno-error=incompatible-function-pointer-types -E -x c /dev/null >/dev/null 2>&1 && echo yes),)
FLAGS += -Wno-error=incompatible-function-pointer-types
endif
quote = '$(subst ','"'"',$(1))'
.PHONY: all clean install FORCE dist.src dist.win
all: $(PROGRAM)
.obj/settings.h: FORCE
	@mkdir -p .obj
	@./settings.sh $(call quote,$(PROGRAM)) $(call quote,$(FILEDIR)) > $@.tmp && { cmp -s $@.tmp $@ || mv $@.tmp $@; rm -f $@.tmp; }
.obj/%.o: %.c $(HEADERS) .obj/settings.h Makefile
	@mkdir -p "$(@D)"
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) $(FLAGS) -include .obj/settings.h -c $< -o $@
$(PROGRAM): $(OBJECTS)
	@test ! -L "$@"
	$(CC) $(CFLAGS) $(LDFLAGS) -o .obj/binary $(OBJECTS) $(CRLIB)
	cp .obj/binary "$@"
	@echo "$@" > .obj/binary.path
install: all
	mkdir -p "$(DESTDIR)$(PREFIX)/bin"
	install -m 755 "$(PROGRAM)" "$(DESTDIR)$(PREFIX)/bin/$(PROGRAM)"
clean:
	@if test -f .obj/binary && test -f .obj/binary.path; then name=$$(cat .obj/binary.path); ./settings.sh "$$name" . >/dev/null && cmp -s .obj/binary "./$$name" && rm -f "./$$name" || :; fi
	@rm -rf .obj

# Packaging uses an isolated source tree, not the local build or config.
dist.src:
	@./scripts/dist.sh src
dist.win:
	$(MAKE) -f Makefile.win dist.win

endif
