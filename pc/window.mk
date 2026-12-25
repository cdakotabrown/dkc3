# The window program (docs/frontend.md): everything of the headless one but main.o, plus the front end on SDL2. Included by the Makefile.
SDL_CONFIG ?= sdl2-config
WIN_SRC    := $(filter-out $(PC_COMMON),$(notdir $(basename $(wildcard $(foreach p,sdl_*.c ui_*.c settings.c rewind.c window.c,$(PCB)/s/pc/src/$(p))))))
WIN_OBJ    := $(WIN_SRC:%=$(PCB)/obj/%.o)
$(WIN_OBJ): PC_INC += $(shell $(SDL_CONFIG) --cflags) -Wextra -Wno-missing-field-initializers
$(PCB)/dkc3: $(foreach o,$(GEN) $(PC_COMMON) $(PC_LAKE) $(C_AREAS:%=c_%),$(PCB)/obj/$(o).o) $(WIN_OBJ)
	$(PC_CC) -o $@ $^ $(PC_LDFLAGS) $(shell $(SDL_CONFIG) --libs) -lm
.PHONY: window
window: $(PCB)/dkc3
# Windows: build/win/dkc3.exe, with MinGW-w64 and SDL2's MinGW release, unpacked in build/ or where MINGW_ROOT and SDL2_WIN point (taken over from ../dkc2)
MINGW_ROOT ?= $(firstword $(wildcard build/mingw-root/usr))
WIN_GOALS  ?= window
windows:
	$(MAKE) $(WIN_GOALS) PCB=build/win PC_CC="$(MINGW_ROOT)/bin/x86_64-w64-mingw32-gcc-posix" SDL_CONFIG=tools/win_sdl_config.sh PC_DEFS="$(PC_DEFS) -D__USE_MINGW_ANSI_STDIO=1" PC_LDFLAGS="-s -static -mwindows"
.PHONY: windows
