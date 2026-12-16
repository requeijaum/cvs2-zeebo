# M0 platform probe for the official Zeebo/BREW SDK; not the game port yet.
# Build products default to the user's SSD workspace, outside the source tree.
# Override paths by environment/make vars; a local.mk (gitignored) can hold
# machine-specific paths without touching versioned defaults.
-include $(CURDIR)/local.mk

APP       := cvs2z_m0
CLASS_ID  := 0x0BE07C52
CVS2_DATA ?= $(HOME)/cvs2_data
VENDOR   ?= $(HOME)/projects/zeebo_demoscene/vendor
OUT      ?= $(CVS2_DATA)/cvs2-m0-build
GAME_OBJ ?= $(CVS2_DATA)/cvs2-m1-arm-gen/gen/dc-brew/dc_brew.o
GAME_DEFSYMS ?= $(CVS2_DATA)/cvs2-m1-arm-gen/gen/dc-brew/host_defsyms.rsp
ZEEBX    ?= zeebx
CC        = arm-none-eabi-gcc
LD        = arm-none-eabi-ld
NM        = arm-none-eabi-nm
OBJCOPY   = arm-none-eabi-objcopy
OBJDUMP   = arm-none-eabi-objdump
PYTHON    = python3
WINE      = wine

GEN_DIR   := $(VENDOR)/zeebo/samples/samples/conftest_source/conftest
SDK_SRC   := $(VENDOR)/sdk40/src
ELF2MOD_X := $(VENDOR)/toolset/bin/elf2mod/src/gnu/elf2mod.x
ELF2MOD   := $(VENDOR)/toolset/bin/elf2mod.exe

INCLUDES := -I$(CURDIR) \
            -I$(VENDOR)/shadow40/inc \
            -I$(VENDOR)/inc \
            -I$(VENDOR)/brew40/sdk/inc \
            -I$(VENDOR)/brew40/sdk/inc/gles/gles_1_1 \
            -I$(VENDOR)/brewmp/platform/hardware/inc \
            -I$(shell $(CC) -print-file-name=include)

CFLAGS := -c -std=gnu99 -Os -marm -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft \
          -mno-thumb-interwork -fno-builtin -ffreestanding -nostdinc -fno-common \
          -ffunction-sections -fdata-sections -fno-unwind-tables \
          -fno-asynchronous-unwind-tables -DDYNAMIC_APP -DBREW_STATIC_APP \
          -DAEE_SIMULATOR=0 -D'__declspec(x)=' -Wall -Wno-unused-function $(INCLUDES)
AUDIO_PROBE_BUILD ?= 0
AUDIO_PROBE_FORMAT ?= midi
AUDIO_PROBE_FULLPATH ?= 0
AUDIO_PROBE_BUFFER ?= 0
AUDIO_PROBE_PAK ?= 0
AUDIO_PROBE_OUT ?= $(CVS2_DATA)/cvs2-audio-probe
AUDIO_ADPCM_OUT ?= $(CVS2_DATA)/cvs2-audio-adpcm-probe
AUDIO_ADPCM_BUFFER_OUT ?= $(CVS2_DATA)/cvs2-audio-adpcm-buffer-probe
AUDIO_PCM_OUT ?= $(CVS2_DATA)/cvs2-audio-pcm-probe
AUDIO_PCM_FULLPATH_OUT ?= $(CVS2_DATA)/cvs2-audio-pcm-fullpath-probe
AUDIO_PCM_BUFFER_OUT ?= $(CVS2_DATA)/cvs2-audio-pcm-buffer-probe
AUDIO_MIDI_BUFFER_OUT ?= $(CVS2_DATA)/cvs2-audio-midi-buffer-probe
AUDIO_MIDI_PAK_OUT ?= $(CVS2_DATA)/cvs2-audio-midi-pak-probe
MEM16_GLES_SMOKE ?= 0
CVS2_CLOCK ?=
CVS2_PRESS ?=
ifeq ($(AUDIO_PROBE_BUILD),1)
APP := cvs2z_audio_probe
CLASS_ID := 0x0BE07C53
CFLAGS += -DCVS2Z_AUDIO_PROBE
ifeq ($(AUDIO_PROBE_FULLPATH),1)
CFLAGS += -DCVS2Z_AUDIO_PROBE_FULLPATH
endif
ifeq ($(AUDIO_PROBE_BUFFER),1)
CFLAGS += -DCVS2Z_AUDIO_PROBE_BUFFER
endif
ifeq ($(AUDIO_PROBE_PAK),1)
CFLAGS += -DCVS2Z_AUDIO_PROBE_PAK
endif
ifeq ($(AUDIO_PROBE_FORMAT),adpcm)
CFLAGS += -DCVS2Z_AUDIO_PROBE_ADPCM
endif
ifeq ($(AUDIO_PROBE_FORMAT),pcm)
CFLAGS += -DCVS2Z_AUDIO_PROBE_PCM
endif
endif
MEM16_HOST_INCLUDES := -I$(CURDIR)/../include -I$(CURDIR)/../dc -I$(CURDIR)/../../../include -I/usr/include/newlib

SOURCES := m0.c \
           $(GEN_DIR)/AEEModGen.c \
           $(GEN_DIR)/AEEAppGen.c \
           $(SDK_SRC)/EGL_1x.c \
           $(SDK_SRC)/GLES_1x.c \
           $(SDK_SRC)/GLES_ext.c
ifeq ($(AUDIO_PROBE_PAK),1)
SOURCES += cvs2_pak_brew.c
endif
OBJECTS := $(addprefix $(OUT)/,$(notdir $(SOURCES:.c=.o)))
ELF     := $(OUT)/$(APP).elf
MOD     := $(OUT)/$(APP).mod
MIF     := $(OUT)/$(APP).mif
MEM16_APP := $(APP)_mem16
MEM16_CLOCK_SUFFIX := $(if $(strip $(CVS2_CLOCK)),-clock-$(CVS2_CLOCK),)
MEM16_CLOCK_FLAGS := $(if $(strip $(CVS2_CLOCK)),-DCVS2Z_FIXED_CLOCK_EPOCH=$(CVS2_CLOCK),)
MEM16_PRESS_SUFFIX := $(if $(strip $(CVS2_PRESS)),-press-$(shell printf '%s' '$(CVS2_PRESS)' | sha256sum | cut -c1-8),)
MEM16_PRESS_FLAGS := $(if $(strip $(CVS2_PRESS)),-DCVS2Z_PRESS_SCRIPT=\"$(CVS2_PRESS)\",)
MEM16_DIR := $(OUT)/mem16$(if $(filter 1,$(MEM16_GLES_SMOKE)),-smoke,)$(MEM16_CLOCK_SUFFIX)$(MEM16_PRESS_SUFFIX)
HOST_CC ?= cc
FRAME_INPUT_TEST := $(OUT)/test_frame_input
MEM16_POSIX_HEADER ?= $(HOME)/.hermes/cache/scratch/cvs2-m1-posix-headers.h
MEM16_M0_OBJ := $(MEM16_DIR)/m0_mem16.o
MEM16_PAK_OBJ := $(MEM16_DIR)/cvs2_pak_brew.o
MEM16_IFILE_OBJ := $(MEM16_DIR)/cvs2_ifile_brew.o
MEM16_GDFS_IFILE_OBJ := $(MEM16_DIR)/cvs2_gdfs_ifile.o
MEM16_ADXF_IFILE_OBJ := $(MEM16_DIR)/cvs2_adxf_ifile.o
MEM16_NL_DIR := $(MEM16_DIR)/nl
MEM16_NL_NAMES := nl_cvs2 nl_fog nl_lz nl_math nl_matha nl_obj nl_sprite nl_strip nl_sys nl_tex nl_work nl_xmtr
MEM16_NL_OBJECTS := $(addprefix $(MEM16_NL_DIR)/,$(addsuffix .o,$(MEM16_NL_NAMES))) \
                    $(MEM16_DIR)/nlproj.o $(MEM16_DIR)/rd_core.o $(MEM16_DIR)/cvs2_nl_host.o
MEM16_GLES_SMOKE_OBJ := $(MEM16_DIR)/cvs2_gles_smoke.o
MEM16_RD_GLES_OBJ := $(MEM16_DIR)/cvs2_rd_gles.o
MEM16_DC_IFILE_OBJ := $(MEM16_DIR)/cvs2_dc_ifile.o
MEM16_LIBC_OBJ := $(MEM16_DIR)/cvs2_brew_libc_probe.o
MEM16_GAME_STUBS_OBJ := $(MEM16_DIR)/cvs2_game_stubs.o
MEM16_RTC_OBJ := $(MEM16_DIR)/cvs2_rtc_brew.o
MEM16_PRESS_OBJ := $(MEM16_DIR)/cvs2_frame_input.o
MEM16_GAME_OBJ := $(MEM16_DIR)/dc_brew.o
MEM16_GAME_BOARD_OBJ := $(MEM16_DIR)/cvs2_game_board.o
MEM16_GAME_BOARD_FLAGS ?=
MEM16_RENDER_FLAGS ?=
MEM16_CORO_OBJ := $(MEM16_DIR)/coro_arm.o
MEM16_MAPLE_OBJ := $(MEM16_DIR)/maple.o
MEM16_DC_BOARD_OBJ := $(MEM16_DIR)/dc_board.o
MEM16_DC_PROBE_OBJ := $(MEM16_DIR)/dc_board_brew_probe.o
MEM16_OBJECTS := $(MEM16_M0_OBJ) $(MEM16_PAK_OBJ) $(MEM16_IFILE_OBJ) $(MEM16_GDFS_IFILE_OBJ) $(MEM16_ADXF_IFILE_OBJ) $(MEM16_NL_OBJECTS) $(MEM16_RD_GLES_OBJ) $(MEM16_LIBC_OBJ) $(MEM16_GAME_STUBS_OBJ) $(MEM16_RTC_OBJ) $(MEM16_GAME_OBJ) $(MEM16_GAME_BOARD_OBJ) $(MEM16_CORO_OBJ) $(MEM16_MAPLE_OBJ) \
                 $(MEM16_DC_BOARD_OBJ) $(MEM16_DC_IFILE_OBJ) $(MEM16_DC_PROBE_OBJ) $(filter-out $(OUT)/m0.o,$(OBJECTS))
ifeq ($(MEM16_GLES_SMOKE),1)
MEM16_OBJECTS += $(MEM16_GLES_SMOKE_OBJ)
MEM16_GLES_SMOKE_FLAGS := -DCVS2Z_GLES_SMOKE
endif
ifneq ($(strip $(CVS2_PRESS)),)
MEM16_OBJECTS += $(MEM16_PRESS_OBJ)
endif
MEM16_GAME_LD_DEFSYMS := $(shell sed 's/^-Wl,--defsym,/--defsym=/' "$(GAME_DEFSYMS)")
MEM16_ELF := $(MEM16_DIR)/$(MEM16_APP).elf
MEM16_MOD := $(MEM16_DIR)/$(MEM16_APP).mod
MEM16_MIF := $(MEM16_DIR)/$(MEM16_APP).mif

LIBGCC_DIR := $(dir $(shell $(CC) -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft -print-libgcc-file-name))
MEM16_LIBM := $(shell $(CC) -print-file-name=libm.a)

.PHONY: all clean check run info mem16 mem16-smoke mem16-run mem16-smoke-run gen-host-brew-test test-frame-input audio-probe audio-probe-adpcm audio-probe-adpcm-buffer audio-probe-pcm audio-probe-pcm-fullpath audio-probe-pcm-buffer audio-probe-midi-buffer audio-probe-midi-pak
all: $(MOD) $(MIF) check

$(OUT):
	mkdir -p "$@"

# Give each external SDK source its own rule so same basenames can never collide.
$(OUT)/m0.o: m0.c cvs2z_m0.bid cvs2z_audio.bid | $(OUT)
	$(CC) $(CFLAGS) $< -o $@
$(OUT)/cvs2_pak_brew.o: cvs2_pak_brew.c cvs2_pak_brew.h | $(OUT)
	$(CC) $(CFLAGS) $< -o $@
$(OUT)/AEEModGen.o: $(GEN_DIR)/AEEModGen.c | $(OUT)
	$(CC) $(CFLAGS) $< -o $@
$(OUT)/AEEAppGen.o: $(GEN_DIR)/AEEAppGen.c | $(OUT)
	$(CC) $(CFLAGS) $< -o $@
$(OUT)/EGL_1x.o: $(SDK_SRC)/EGL_1x.c | $(OUT)
	$(CC) $(CFLAGS) $< -o $@
$(OUT)/GLES_1x.o: $(SDK_SRC)/GLES_1x.c | $(OUT)
	$(CC) $(CFLAGS) $< -o $@
$(OUT)/GLES_ext.o: $(SDK_SRC)/GLES_ext.c | $(OUT)
	$(CC) $(CFLAGS) $< -o $@

$(ELF): $(OBJECTS) $(ELF2MOD_X)
	$(LD) --emit-relocs -T $(ELF2MOD_X) -o $@ $(OBJECTS) -L$(LIBGCC_DIR) -lgcc

$(MOD): $(ELF) $(ELF2MOD)
	WINEDEBUG=-all $(WINE) $(ELF2MOD) -output $@ $<

$(MIF): tools/gen_mif.py
	$(PYTHON) $< $@ --class-id $(CLASS_ID)

$(MEM16_DIR):
	mkdir -p "$@"

$(MEM16_M0_OBJ): m0.c cvs2_pak_brew.h cvs2_ram_brew.h cvs2_gles_smoke.h cvs2_frame_input.h cvs2z_m0.bid ../include/naomi_host.h \
                ../include/port_prefix.h ../include/naomi_state.h ../include/naomi_input.h ../../../include/system.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $(MEM16_GLES_SMOKE_FLAGS) $(MEM16_PRESS_FLAGS) $< -o $@

$(MEM16_PAK_OBJ): cvs2_pak_brew.c cvs2_pak_brew.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_IFILE_OBJ): cvs2_ifile_brew.c cvs2_ifile_brew.h cvs2_pak_brew.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_GDFS_IFILE_OBJ): cvs2_gdfs_ifile.c cvs2_dc_ifile.h cvs2_ifile_brew.h \
                         ../dc/dc_sdk.h ../../../include/shinobi.h ../../../include/adx.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_ADXF_IFILE_OBJ): cvs2_adxf_ifile.c ../dc/dc_sdk.h ../../../include/shinobi.h \
                         ../../../include/adx.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) $< -o $@

$(MEM16_NL_DIR): | $(MEM16_DIR)
	mkdir -p "$@"

$(MEM16_NL_DIR)/nl_%.o: ../nl/nl_%.c ../nl/nl_port.h ../render/rd.h ../render/rd_list.h \
                         ../../../src/lib/libnaomi/nlsystem.h ../include/port_prefix.h \
                         cvs2_ram_brew.h cvs2_zeebo_ram_brew_prefix.h | $(MEM16_NL_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../nl -I$(CURDIR)/../render \
	      -I$(CURDIR)/../../../src/lib/libnaomi \
	      -DCVS2_M0_MEM16 -DCVS2_ZEEBO -DCVS2_MISTER -DTARGET_DC \
	      -include $(MEM16_POSIX_HEADER) -include $(CURDIR)/../include/port_prefix.h \
	      -include $(CURDIR)/cvs2_zeebo_ram_brew_prefix.h $< -o $@

$(MEM16_DIR)/rd_core.o: ../render/rd.c ../render/rd.h ../render/rd_list.h \
                        ../include/port_prefix.h cvs2_ram_brew.h cvs2_zeebo_ram_brew_prefix.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../nl -I$(CURDIR)/../render \
	      -DCVS2_M0_MEM16 -DCVS2_ZEEBO -DCVS2_MISTER -DTARGET_DC \
	      -include $(MEM16_POSIX_HEADER) -include $(CURDIR)/../include/port_prefix.h \
	      -include $(CURDIR)/cvs2_zeebo_ram_brew_prefix.h $< -o $@

$(MEM16_DIR)/nlproj.o: ../../../src/lib/libnaomi/nlproj.c ../include/port_prefix.h \
                       cvs2_ram_brew.h cvs2_zeebo_ram_brew_prefix.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../nl -I$(CURDIR)/../render \
	      -DCVS2_M0_MEM16 -DCVS2_ZEEBO -DCVS2_MISTER -DTARGET_DC \
	      -include $(MEM16_POSIX_HEADER) -include $(CURDIR)/../include/port_prefix.h \
	      -include $(CURDIR)/cvs2_zeebo_ram_brew_prefix.h $< -o $@

$(MEM16_DIR)/cvs2_nl_host.o: cvs2_nl_host.c ../include/naomi_host.h ../nl/nl_port.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../nl -I$(CURDIR)/../render $< -o $@

$(MEM16_GLES_SMOKE_OBJ): cvs2_gles_smoke.c cvs2_gles_smoke.h cvs2_rd_gles.h ../render/rd_list.h ../render/rd.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../render -DCVS2Z_M0_MEM16 -DCVS2_ZEEBO $< -o $@

$(MEM16_RD_GLES_OBJ): cvs2_rd_gles.c cvs2_rd_gles.h ../render/rd_list.h ../render/rd.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../render -DCVS2Z_M0_MEM16 -DCVS2_ZEEBO $(MEM16_RENDER_FLAGS) $< -o $@

$(MEM16_LIBC_OBJ): cvs2_brew_libc_probe.c cvs2_brew_clock_compat.h ../include/frame_log.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_GAME_STUBS_OBJ): cvs2_game_stubs.c | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_RTC_OBJ): cvs2_rtc_brew.c ../../../include/shinobi.h ../include/naomi_host.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) $(MEM16_CLOCK_FLAGS) $< -o $@

$(MEM16_PRESS_OBJ): cvs2_frame_input.c cvs2_frame_input.h ../../../include/shinobi.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) $< -o $@

$(MEM16_GAME_OBJ): $(GAME_OBJ) | $(MEM16_DIR)
	$(OBJCOPY) --remove-section=.ARM.exidx --remove-section=.ARM.extab $< $@

$(MEM16_GAME_BOARD_OBJ): cvs2_game_board.c ../sys/coro.h ../../../include/nl.h ../render/rd.h ../render/rd_list.h cvs2_rd_gles.h cvs2_ram_brew.h \
                         ../include/naomi_host.h ../../../include/work.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../sys -I$(CURDIR)/../nl -I$(CURDIR)/../render \
      -DCVS2Z_M0_MEM16 -DCVS2_ZEEBO $(MEM16_GAME_BOARD_FLAGS) $< -o $@

$(MEM16_CORO_OBJ): ../sys/coro_arm.c ../sys/coro.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -I$(CURDIR)/../sys -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_MAPLE_OBJ): cvs2_zeebo_maple.c ../../../include/shinobi.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_DC_BOARD_OBJ): ../dc/dc_board.c cvs2_ram_brew.h ../include/naomi_host.h ../include/naomi_state.h \
                       ../include/naomi_input.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -include $(CURDIR)/cvs2_ram_brew.h -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_DC_IFILE_OBJ): cvs2_dc_ifile.c cvs2_dc_ifile.h cvs2_ifile_brew.h ../include/naomi_host.h \
                       ../include/naomi_state.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_DC_PROBE_OBJ): dc_board_brew_probe.c cvs2_dc_ifile.h cvs2_ifile_brew.h cvs2_pak_brew.h \
                       cvs2_ram_brew.h ../include/naomi_host.h ../include/naomi_state.h ../include/naomi_input.h | $(MEM16_DIR)
	$(CC) $(CFLAGS) $(MEM16_HOST_INCLUDES) -DCVS2Z_M0_MEM16 $< -o $@

$(MEM16_ELF): $(MEM16_OBJECTS) $(ELF2MOD_X)
	$(LD) --emit-relocs --defsym=cvs2z_defsym_probe=cvs2z_game_ram+0x20000 $(MEM16_GAME_LD_DEFSYMS) -T $(ELF2MOD_X) -o $@ $(MEM16_OBJECTS) $(MEM16_LIBM) -L$(LIBGCC_DIR) -lgcc

$(MEM16_MOD): $(MEM16_ELF) $(ELF2MOD)
	WINEDEBUG=-all $(WINE) $(ELF2MOD) -output $@ $<

$(MEM16_MIF): tools/gen_mif.py | $(MEM16_DIR)
	$(PYTHON) $< $@ --class-id $(CLASS_ID)

gen-host-brew-test:
	$(PYTHON) tools/test_gen_host_brew.py -v

$(FRAME_INPUT_TEST): cvs2_frame_input.c cvs2_frame_input.h tools/test_frame_input.c ../../../include/shinobi.h | $(OUT)
	$(HOST_CC) -std=c99 -I$(CURDIR) -I$(CURDIR)/../../../include -o $@ cvs2_frame_input.c tools/test_frame_input.c

test-frame-input: $(FRAME_INPUT_TEST)
	$(FRAME_INPUT_TEST)

mem16: $(MOD) $(MIF) $(MEM16_MOD) $(MEM16_MIF)
	@$(PYTHON) -c 'import pathlib; p=pathlib.Path("$(MEM16_MOD)"); print(f"16MiB BSS module bytes: {p.stat().st_size}")'
	@$(PYTHON) -c 'import subprocess; p=subprocess.run(["$(NM)","-n","$(MEM16_ELF)"],check=True,text=True,capture_output=True); rows=[line.split() for line in p.stdout.splitlines() if line.split() and line.split()[-1]=="AEEMod_Load"]; assert rows and int(rows[0][0],16)==0, "AEEMod_Load is not at offset 0"; print("AEEMod_Load offset 0: OK")'
	@$(PYTHON) tools/check_vfp.py "$(MEM16_ELF)" --objdump "$(OBJDUMP)"

mem16-smoke:
	$(MAKE) MEM16_GLES_SMOKE=1 mem16

mem16-run: mem16
	cd "$(MEM16_DIR)" && ZEEBX_GPU=0 "$(ZEEBX)" run "$(MEM16_APP).mod" --seconds=2 --serial="$(MEM16_APP).serial.log"

mem16-smoke-run:
	$(MAKE) MEM16_GLES_SMOKE=1 mem16-run

check: $(ELF) $(MOD) $(MIF)
	@$(PYTHON) -c 'import re,subprocess; p=subprocess.run(["$(NM)","-n","$(ELF)"],check=True,text=True,capture_output=True); rows=[line.split() for line in p.stdout.splitlines() if line.split() and line.split()[-1]=="AEEMod_Load"]; assert rows and int(rows[0][0],16)==0, "AEEMod_Load is not at offset 0"; print("AEEMod_Load offset 0: OK")'
	@$(PYTHON) tools/check_vfp.py "$(ELF)" --objdump "$(OBJDUMP)"
	@$(PYTHON) -c 'from pathlib import Path; p=Path("$(MOD)"); print(f"module bytes: {p.stat().st_size}")'

info: all
	cd "$(OUT)" && "$(ZEEBX)" info "$(APP).mod"

run: all
	cd "$(OUT)" && ZEEBX_GPU=0 "$(ZEEBX)" run "$(APP).mod" --seconds=5 --serial="$(APP).serial.log"

audio-probe:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=midi OUT="$(AUDIO_PROBE_OUT)" all

audio-probe-adpcm:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=adpcm OUT="$(AUDIO_ADPCM_OUT)" all

audio-probe-adpcm-buffer:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=adpcm AUDIO_PROBE_BUFFER=1 OUT="$(AUDIO_ADPCM_BUFFER_OUT)" all

audio-probe-pcm:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=pcm OUT="$(AUDIO_PCM_OUT)" all

audio-probe-pcm-fullpath:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=pcm AUDIO_PROBE_FULLPATH=1 OUT="$(AUDIO_PCM_FULLPATH_OUT)" all

audio-probe-pcm-buffer:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=pcm AUDIO_PROBE_BUFFER=1 OUT="$(AUDIO_PCM_BUFFER_OUT)" all

audio-probe-midi-buffer:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=midi AUDIO_PROBE_BUFFER=1 OUT="$(AUDIO_MIDI_BUFFER_OUT)" all

audio-probe-midi-pak:
	$(MAKE) AUDIO_PROBE_BUILD=1 AUDIO_PROBE_FORMAT=midi AUDIO_PROBE_BUFFER=1 AUDIO_PROBE_PAK=1 OUT="$(AUDIO_MIDI_PAK_OUT)" all

clean:
	rm -f "$(OUT)/m0.o" "$(OUT)/AEEModGen.o" "$(OUT)/AEEAppGen.o" \
	      "$(OUT)/EGL_1x.o" "$(OUT)/GLES_1x.o" "$(OUT)/GLES_ext.o" \
	      "$(ELF)" "$(MOD)" "$(MIF)" \
	      "$(MEM16_M0_OBJ)" "$(MEM16_PAK_OBJ)" "$(MEM16_IFILE_OBJ)" "$(MEM16_GDFS_IFILE_OBJ)" "$(MEM16_ADXF_IFILE_OBJ)" $(foreach o,$(MEM16_NL_OBJECTS),"$(o)") "$(MEM16_GLES_SMOKE_OBJ)" "$(MEM16_RD_GLES_OBJ)" "$(MEM16_LIBC_OBJ)" "$(MEM16_GAME_STUBS_OBJ)" "$(MEM16_GAME_OBJ)" "$(MEM16_GAME_BOARD_OBJ)" "$(MEM16_CORO_OBJ)" "$(MEM16_MAPLE_OBJ)" \
	      "$(MEM16_DC_BOARD_OBJ)" "$(MEM16_DC_IFILE_OBJ)" "$(MEM16_DC_PROBE_OBJ)" \
	      "$(MEM16_ELF)" "$(MEM16_MOD)" "$(MEM16_MIF)"
