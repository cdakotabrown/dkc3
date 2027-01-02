# Donkey Kong Country 3: matching disassembly and PC port. Targets are added when they work (see CLAUDE.md).
TOOLS   := tools/bin
PY      := $(or $(abspath $(wildcard .venv/bin/python)),python3)
BASEROM := baserom/game.sfc
TARGET  := build/game.sfc
OBJS    := $(patsubst src/%.s,build/obj/%.o,$(sort $(wildcard src/bank*.s)))

.PHONY: all check disasm info
all: check

$(TARGET): $(OBJS) cfg/snes.cfg
	$(TOOLS)/ld65 -C cfg/snes.cfg -o $@ -m build/game.map $(OBJS)

build/obj/%.o: src/%.s $(wildcard src/*.inc) $(BASEROM)
	@mkdir -p build/obj
	$(TOOLS)/ca65 -I src -g -o $@ $<

# src/bank*.s is the original's code, made from the user's ROM; it is not in git
ifeq ($(wildcard src/bank00.s),)
check:
	$(MAKE) disasm
	$(MAKE) check
else
check: $(TARGET)
	@sha1sum -c baserom/game.sha1 --status && echo "OK: $(TARGET) matches" || \
	  { echo "MISMATCH"; cmp -l $(BASEROM) $(TARGET) | head -20; exit 1; }
endif

disasm: $(BASEROM)
	$(PY) tools/code_map.py unpack
	$(PY) tools/disasm.py

info:
	$(PY) tools/rominfo.py $(BASEROM)

# ---- the PC program: the game's code translated to C (tools/recomp.py) + the machine under it (pc/src)
PC_CC      ?= gcc
PCB        ?= build/pc
PC_GENFLAGS ?= -O1 -w -fno-strict-aliasing -fwrapv
PC_CFLAGS  ?= -O2 -g -Wall -Wno-unused -fno-strict-aliasing -fwrapv
PC_DEFS    ?=
GEN        := $(foreach n,00 01 02 03 04 05 06 07 08 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23,game_$(n)) game_table interp
PC_LAKE    := $(notdir $(basename $(wildcard pc/3rd/lakesnes/*.c)))
# The build works on a staged copy ($(PCB)/s): with AREA=name only that area's files (cfg/owners.txt) come from the tree, all others from build/good,
# the state their owners last published. So nobody's half-written file breaks another's build. Without AREA everything comes from the tree.
AREA       ?=
ifneq ($(filter pc window,$(MAKECMDGOALS)),)
C_AREAS    := $(shell $(PY) tools/stage.py $(PCB) $(AREA))
endif
PC_HDRS    := $(wildcard $(PCB)/s/pc/src/*.h $(PCB)/s/c/*.h pc/3rd/lakesnes/*.h)
PC_COMMON  := bus ppu timing early apu_glue profile savestate run native $(notdir $(basename $(wildcard $(PCB)/s/pc/src/video*.c $(PCB)/s/pc/src/assets*.c $(PCB)/s/pc/src/game_*.c)))
PC_INC     := -I$(PCB)/s/pc/src -I$(PCB)/s/c -Ipc/3rd/lakesnes

build/pc/gen/stamp: build/disasm.json tools/recomp.py
	$(PY) tools/recomp.py
$(GEN:%=build/pc/gen/%.c): build/pc/gen/stamp ;

$(PCB)/obj/%.o: build/pc/gen/%.c $(PCB)/s/pc/src/cpu.h $(PCB)/s/pc/src/snes.h
	@mkdir -p $(@D)
	$(PC_CC) $(PC_GENFLAGS) $(PC_DEFS) $(PC_INC) -c -o $@ $<
$(PCB)/obj/%.o: $(PCB)/s/pc/src/%.c $(PC_HDRS)
	@mkdir -p $(@D)
	$(PC_CC) $(PC_CFLAGS) $(PC_DEFS) $(PC_INC) -c -o $@ $<
$(PCB)/obj/c_%.o: $(PCB)/s/c/%.c $(PC_HDRS)
	@mkdir -p $(@D)
	$(PC_CC) $(PC_CFLAGS) $(PC_DEFS) $(PC_INC) -c -o $@ $<
$(PCB)/obj/%.o: pc/3rd/lakesnes/%.c $(wildcard pc/3rd/lakesnes/*.h)
	@mkdir -p $(@D)
	$(PC_CC) $(PC_CFLAGS) -w $(PC_INC) -c -o $@ $<
# start: HEADLESS_LDFLAGS is packaging/make_packages.py's (static, old glibc); packages.mk: packages, leak-check, audit, rom-check (docs/release.md)
PC_MAIN    := $(notdir $(basename $(wildcard $(PCB)/s/pc/src/main*.c)))
$(PCB)/dkc3_headless: $(foreach o,$(GEN) $(PC_COMMON) $(PC_LAKE) $(PC_MAIN) $(C_AREAS:%=c_%),$(PCB)/obj/$(o).o)
	$(PC_CC) -o $@ $^ $(HEADLESS_LDFLAGS) -lm
publish:
	$(PY) tools/stage.py --publish $(AREA)
-include pc/window.mk
-include packaging/packages.mk
.PHONY: pc publish
pc: $(PCB)/dkc3_headless

cover:
	$(MAKE) pc PCB=build/pc-cover PC_DEFS=-DPC_COVER
	$(PY) tools/cover.py
.PHONY: cover

# every check, short and long form (tools/test.py, taken over from ../dkc1): make test JOBS=2 ONLY=<name>
test:
	$(PY) tools/test.py $(if $(JOBS),--jobs $(JOBS)) $(if $(ONLY),--only $(ONLY))
test-long:
	$(PY) tools/test.py --long $(if $(JOBS),--jobs $(JOBS)) $(if $(ONLY),--only $(ONLY))
.PHONY: test test-long
