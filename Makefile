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
MASTER ?= 0
CRLIB ?= $(if $(LIBS),$(LIBS),$(if $(filter Darwin,$(OS)),-lcurses,-lncursesw -lcrypt))
SOURCES := $(wildcard src/*.c src/jec/*.c src/windows/*.c)
HEADERS := $(wildcard src/*.h src/jec/*.h src/windows/*.h)
override BUILD_DIR := .obj/$(if $(filter 1,$(MASTER)),wizard,normal)
OBJECTS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SOURCES))
INCLUDES = -Isrc -Isrc/jec -Isrc/windows
FLAGS = -std=gnu89 -w -fsigned-char -fwrapv -fno-strict-aliasing -D_FILE_OFFSET_BITS=64 -DLOADAV -DUCOUNT -DALLSCORES -Wno-error=return-type
ifneq ($(shell $(CC) -Werror -Wno-error=incompatible-function-pointer-types -E -x c /dev/null >/dev/null 2>&1 && echo yes),)
FLAGS += -Wno-error=incompatible-function-pointer-types
endif
ifeq ($(MASTER),1)
FLAGS += -DMASTER
endif
quote = '$(subst ','"'"',$(1))'
# Validate settings before the inner make reads object timestamps.
# Separate editions and invalidate changed settings by content, not mtime.
.PHONY: all clean install master wizard dist.src dist.win $(PROGRAM)
all: $(PROGRAM)
$(PROGRAM):
	@test ! -L "$@"
	@mkdir -p "$(BUILD_DIR)"
	@set -e; \
	  ./settings.sh $(call quote,$(PROGRAM)) $(call quote,$(FILEDIR)) > "$(BUILD_DIR)/settings.h.tmp"; \
	  printf '%s\n' $(call quote,$(CC) $(CPPFLAGS) $(CFLAGS) $(FLAGS) $(LDFLAGS) $(CRLIB)) > "$(BUILD_DIR)/build.flags.tmp"; \
	  if ! cmp -s "$(BUILD_DIR)/settings.h.tmp" "$(BUILD_DIR)/settings.h" || \
	     ! cmp -s "$(BUILD_DIR)/build.flags.tmp" "$(BUILD_DIR)/build.flags"; then \
	    rm -rf "$(BUILD_DIR)/src" "$(BUILD_DIR)/binary"; \
	    mv "$(BUILD_DIR)/settings.h.tmp" "$(BUILD_DIR)/settings.h"; \
	    mv "$(BUILD_DIR)/build.flags.tmp" "$(BUILD_DIR)/build.flags"; \
	  else \
	    rm -f "$(BUILD_DIR)/settings.h.tmp" "$(BUILD_DIR)/build.flags.tmp"; \
	  fi
	$(MAKE) "$(BUILD_DIR)/binary"
	@cmp -s "$(BUILD_DIR)/binary" "$@" || cp "$(BUILD_DIR)/binary" "$@"
	@printf '%s\n' "$@" > "$(BUILD_DIR)/binary.path"
$(BUILD_DIR)/%.o: %.c $(HEADERS) $(BUILD_DIR)/settings.h $(BUILD_DIR)/build.flags Makefile
	@mkdir -p "$(@D)"
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) $(FLAGS) -include $(BUILD_DIR)/settings.h -c $< -o $@
$(BUILD_DIR)/binary: $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJECTS) $(CRLIB)
master:
	$(MAKE) all MASTER=1
wizard: master
install: all
	mkdir -p "$(DESTDIR)$(PREFIX)/bin"
	install -m 755 "$(PROGRAM)" "$(DESTDIR)$(PREFIX)/bin/$(PROGRAM)"
clean:
	@for dir in .obj .obj/normal .obj/wizard; do \
	  if test -f "$$dir/binary" && test -f "$$dir/binary.path"; then \
	    name=$$(cat "$$dir/binary.path"); \
	    ./settings.sh "$$name" . >/dev/null && cmp -s "$$dir/binary" "./$$name" && rm -f "./$$name" || :; \
	  fi; \
	done
	@rm -rf .obj

# Packaging uses an isolated source tree, not the local build or config.
dist.src:
	@./scripts/dist.sh src
dist.win:
	$(MAKE) -f Makefile.win dist.win

endif
