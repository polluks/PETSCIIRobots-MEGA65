# Makefile for Attack of the PETSCII Robots - MEGA65 Port

# Build options
COMPILER ?= oscar64
# Options: oscar64 or cc65

# CC65 Toolchain
CC65 = cc65
CL65 = cl65
CA65 = ca65
CC1541 ?= cc1541
C1541 ?= c1541

# Oscar64 Toolchain
OSCAR64 ?= oscar64
OSCAR_INC ?= /usr/local/include/oscar64

# The cc65 "mega65" target is newer than the V2.19 release tag, so probe the
# installed toolchain instead of relying on its version string.  Use it for
# both compilation and linking when available; older cc65 versions fall back
# to the C64 target and need the C64 runtime named explicitly when linking
# (not recommended; see README.md).
CC65_HAS_MEGA65 := $(shell $(CL65) --list-targets 2>/dev/null | tr ' ' '\n' | grep -qx mega65 && echo yes)

ifeq ($(CC65_HAS_MEGA65),yes)
CFLAGS_CC65 = -O -Oi -Or -Os -Cl -t mega65 -DPLATFORM_MODULE_BASED_AUDIO -I include -I include/mega65
CAFLAGS_CC65 = -t mega65 -D MEGA65_TARGET
LDFLAGS_CC65 = -t mega65 -C mega65.cfg
CC65_SRCS = src/mega65_startup.s src/peppito.s
EXTRA_LIBS =
else
CFLAGS_CC65 = -O -Oi -Or -Os -Cl -t c64 -I include -I include/mega65
CAFLAGS_CC65 = -t c64
LDFLAGS_CC65 = -t c64 -C mega65.cfg
CC65_SRCS = src/mega65_startup.s
EXTRA_LIBS = c64.lib
endif

SRCS = src/petrobots.c src/PlatformMega65.c src/tileset_data.c
HEADERS = $(wildcard include/*.h include/mega65/*.h)
OBJS = $(SRCS:.c=.o) $(CC65_SRCS:.s=.o)
LIBS = lib/libmega65.a

PRG = PETRobots.prg
D81 = PETRobots.d81

# The game loads all of these by name from the disk image.  Put the files in
# assets/ before building the D81; see README.md.
ASSET_DIR ?= assets
ASSET_LIST = 'level-a' 'level-b' 'level-c' 'level-d' 'level-e' 'level-f' 'level-g' 'level-h' \
	'level-i' 'level-j' 'level-k' 'level-l' 'level-m' 'level-n' \
	'introscreen.iff' 'gamescreen.iff' 'gameover.iff' \
	'mod.soundfx' 'mod.metal heads' 'mod.win' 'mod.lose' \
	'mod.get psyched' 'mod.metallic bop' 'mod.robot attack' 'mod.rushin in'

all: $(PRG) $(D81)

ifeq ($(COMPILER),oscar64)

$(PRG): $(SRCS) $(HEADERS)
	$(OSCAR64) -Os -tm=mega65 -D__OSCAR64_BUILD__ -i=$(OSCAR_INC) -i=include -i=include/mega65 $(SRCS) -o=$@

else

$(PRG): $(OBJS) $(LIBS)
	$(CL65) $(LDFLAGS_CC65) -o $@ $(OBJS) $(LIBS) $(EXTRA_LIBS)

%.o: %.c $(HEADERS)
	$(CL65) $(CFLAGS_CC65) -c $< -o $@

%.o: %.s $(HEADERS)
	$(CA65) $(CAFLAGS_CC65) $< -o $@

endif

fetch-assets:
	@$(SHELL) scripts/fetch-assets.sh "$(ASSET_DIR)"

check-assets:
	@for asset in $(ASSET_LIST); do \
		if [ ! -f "$(ASSET_DIR)/$$asset" ]; then \
			echo "ERROR: required asset '$(ASSET_DIR)/$$asset' is missing." >&2; \
			echo "Place it in '$(ASSET_DIR)/' (see README.md) before building $(D81)." >&2; \
			exit 1; \
		fi; \
	done

$(D81): $(PRG) check-assets
	@command -v $(CC1541) >/dev/null 2>&1 || { echo "ERROR: $(CC1541) is required to build $(D81)." >&2; exit 1; }
	@command -v $(C1541) >/dev/null 2>&1 || { echo "ERROR: $(C1541) is required to verify $(D81)." >&2; exit 1; }
	@rm -f $@
	@$(CC1541) -n "petrobots" -i 65 $@ >/dev/null
	@# Pass lowercase: cc1541 stores it as PETSCII uppercase ($41-$5A),
	@# which is the AUTOBOOT.C65 name the MEGA65 boot ROM looks for.
	@$(CC1541) -f autoboot.c65 -w $(PRG) $@ >/dev/null
	@for asset in $(ASSET_LIST); do \
		$(CC1541) -f "$$asset" -w "$(ASSET_DIR)/$$asset" $@ >/dev/null || exit 1; \
	done
	@echo "Verifying disk directory with VICE c1541:"
	@$(C1541) -attach $@ -list

clean:
	rm -f $(OBJS) $(PRG) $(D81) $(PRG:.prg=.asm) $(PRG:.prg=.int) $(PRG:.prg=.lbl)
	rm -rf release

release: $(D81)
	@mkdir -p release
	cp $(D81) release/$(D81)
	@echo "Verifying release disk directory with VICE c1541:"
	@$(C1541) -attach release/$(D81) -list
	@echo "Created release/$(D81)"

.PHONY: all check-assets clean fetch-assets release
