# From the repository root: make -f rust/Makefile preview
TOOLS := build/rust-tools
TOOLCHAIN ?= $(TOOLS)/pi32v2-llvm/bin
PI_RUSTC ?= $(TOOLS)/pi32v2-rust/bin/rustc
ISA ?= $(TOOLS)/pi32v2-isa
HOST_RUSTC ?= $(PI_RUSTC)
override BUILD := build/rust-fw$(if $(filter 1,$(ENABLE_DEBUGGING)),-debug)
# Keep the SDK DAC, app heap and Bluetooth without building the broadcast receiver.
ENABLE_APP_FM ?= 0
ifeq ($(ENABLE_APP_FM),0)
ifeq ($(words $(wildcard build/sdk/cpu.a build/sdk/media.a)),2)
DITOS_DAC_ONLY := 1
endif
endif
include Makefile

# The linked regions include alignment and the keep area reserved by firmware.ld.
LDFLAGS += --print-memory-usage
FW_SHOW := rust11
# The system header has 40 bytes including the NUL. Tag names and commit
# counts have variable length, so identify the revision by its hash.
REVISION := $(shell git rev-parse --short=7 HEAD 2>/dev/null || echo dev)
FW_BUILD := $(REVISION)$(findstring -dirty,$(FW_BUILD))$(if $(CFG_HEX),-c$(CFG_HEX))-r11
$(BUILD)/src/main.o $(BUILD)/src/app/app.o $(BUILD)/src/app/program.o: rust/Makefile
$(BUILD)/src/main.o $(BUILD)/src/app/app.o $(BUILD)/src/app/program.o: CFLAGS += -DDITOS_IDLE_MS=10
$(BUILD)/src/app/version.o $(BUILD)/src/radio/txlock.o: rust/Makefile
# This local profile selects an existing mode only on a fresh US configuration.
$(BUILD)/src/radio/txlock.o: CFLAGS += -DDITOS_US_HAM_GMRS

RUST_FLAGS := --edition=2021 --crate-type lib --emit=obj -C panic=abort -C opt-level=z
RUST_OBJ := $(BUILD)/rust/heard.o

# The single-channel view belongs to the system, separate from the HEARD slot.
HOME_OBJ := $(BUILD)/rust/sweep.o $(BUILD)/rust/plan.o $(BUILD)/rust/channels.o $(BUILD)/rust/home.o $(BUILD)/rust/instruments.o $(BUILD)/rust/displays.o
$(BUILD)/rust/displays.o: CFLAGS += -DTHEME_DYNAMIC
-include $(BUILD)/rust/displays.d $(BUILD)/rust/plan.d
$(BUILD)/src/app/monitor.o: CFLAGS += -DDITOS_BATTERY_LOG -DDITOS_BANDS -Irust
$(BUILD)/src/app/remset.o: CFLAGS += -DDITOS_BANDS
$(BUILD)/src/app/remset.o: rust/Makefile
$(BUILD)/src/app/monitor.o: rust/Makefile
$(BUILD)/src/app/app.o $(BUILD)/src/ui/screen_main.o $(BUILD)/src/ui/screen_menu.o: CFLAGS += -DRUST_HOME -Irust
$(BUILD)/rust/%.o: rust/%.rs
	@mkdir -p $(dir $@)
	$(PI_RUSTC) $(RUST_FLAGS) --target pi32v2-unknown-none $< -o $@

OBJ += $(HOME_OBJ)
NRFB_OBJ += $(HOME_OBJ)
$(TARGET).elf $(NRFB_TARGET).elf: $(HOME_OBJ)

# Only this build substitutes the bridge for the stock HEARD app.
$(BUILD)/src/app/heard.o: rust/heard.c $(FLAGS_FILE)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Oz -MMD -MP -c $< -o $@

$(RUST_OBJ): rust/heard.rs
	@mkdir -p $(dir $@)
	$(PI_RUSTC) $(RUST_FLAGS) --target pi32v2-unknown-none $< -o $@

# Activity keeps the HEARD slot, with its own version (1.1).
$(BUILD)/mod/heard.elf: MOD_LINK_ARGS = $(filter-out --defsym=APP_VER=%,$(MOD_ARGS)) --defsym=APP_VER=0x0101
$(BUILD)/mod/heard.elf: $(RUST_OBJ) rust/Makefile
MOD_OBJ_heard += $(RUST_OBJ)

PREVIEW := build/rust-ui
HOST_SRC := rust/preview.c src/ui/screen_main.c src/ui/screen_menu.c src/ui/screen_apps.c \
            src/ui/status.c src/ui/helper.c src/ui/font.c src/ui/userfont.c src/ui/icons.c \
            src/app/weather.c rust/heard.c
.PHONY: preview sim sizes
preview:
	$(PYTHON) -B tests/ditos_host.py
	@mkdir -p $(PREVIEW)
	$(HOST_RUSTC) --edition=2021 --test rust/sweep.rs -o $(PREVIEW)/sweep-tests
	$(PREVIEW)/sweep-tests
	$(HOST_RUSTC) --edition=2021 --test rust/channels.rs -o $(PREVIEW)/channel-tests
	$(PREVIEW)/channel-tests
	$(HOST_RUSTC) --edition=2021 --test rust/instruments.rs -o $(PREVIEW)/instrument-tests
	$(PREVIEW)/instrument-tests
	$(PYTHON) tests/scan_view_host.py
	$(HOST_RUSTC) $(RUST_FLAGS) --cfg scan_test rust/instruments.rs -o $(PREVIEW)/priority.o
	cc -std=c11 -O1 -Wall -Wextra -Werror -DRUST_HOME -Irust -Isrc -Ibuild/scan-view-host tests/scan_view_host.c src/radio/scan.c src/radio/scanskip.c $(PREVIEW)/priority.o -o $(PREVIEW)/priority-tests
	$(PREVIEW)/priority-tests
	$(HOST_RUSTC) --edition=2021 --test rust/home.rs -o $(PREVIEW)/home-tests
	$(PREVIEW)/home-tests
	$(HOST_RUSTC) $(RUST_FLAGS) rust/home.rs -o $(PREVIEW)/home.o
	$(HOST_RUSTC) --edition=2021 --test rust/heard.rs -o $(PREVIEW)/tests
	$(PREVIEW)/tests
	$(HOST_RUSTC) $(RUST_FLAGS) rust/heard.rs -o $(PREVIEW)/heard.o
	cc -std=c11 -O1 -Wall -Wextra -Werror -Wno-attributes -DRUST_HOME -Irust -Itests/stubs -Isrc $(HOST_SRC) $(PREVIEW)/home.o $(PREVIEW)/heard.o -o $(PREVIEW)/preview
	$(PREVIEW)/preview $(PREVIEW)
	PYTHONPATH=tests $(PYTHON) -c 'from ui_preview import ppm_to_png; ppm_to_png("$(PREVIEW)/app_heard.ppm", "$(PREVIEW)/activity.png")'
	PYTHONPATH=tests $(PYTHON) -c 'from pathlib import Path; from ui_preview import ppm_to_png; [ppm_to_png(f, f.with_suffix(".png")) for f in Path("$(PREVIEW)").glob("home*.ppm")]'
	PYTHONPATH=tests $(PYTHON) -c 'from pathlib import Path; from ui_preview import ppm_to_png; ppm_to_png(Path("$(PREVIEW)/quick.ppm"), Path("$(PREVIEW)/quick.png"))'
	@echo $(PREVIEW)/home.png $(PREVIEW)/activity.png $(PREVIEW)/quick.png

sizes: all nrfb
	$(SIZE) $(BUILD)/mod/heard.elf
	wc -c $(BUILD)/mod/heard.bin $(BUILD)/system*.bin

sim: all
	$(PYTHON) emu/ui_sim.py --dir $(BUILD) --isa $(ISA) --tools $(TOOLCHAIN) $(SIM_ARGS)

.PHONY: sweep-check
sweep-check: all $(PREVIEW)/demo.bin
	$(PYTHON) -B rust/sweep_emu.py $(BUILD) $(ISA) $(TOOLCHAIN) $(PREVIEW)/demo.bin
	$(PYTHON) -B rust/sweep_emu.py $(BUILD) $(ISA) $(TOOLCHAIN) $(PREVIEW)/demo.bin --traffic

.PHONY: idle-check
idle-check: all $(PREVIEW)/demo.bin
	$(PYTHON) -B rust/idle_emu.py $(BUILD) $(ISA) $(TOOLCHAIN) $(PREVIEW)/demo.bin

.PHONY: scan-check
scan-check: all $(PREVIEW)/demo.bin
	node rust/smoke.mjs $(BUILD) $(ISA) $(TOOLCHAIN) $(PREVIEW)/demo.bin --scan-check

.PHONY: smoke
smoke: all $(PREVIEW)/demo.bin
	node rust/smoke.mjs $(BUILD) $(ISA) $(TOOLCHAIN) $(PREVIEW)/demo.bin
	node rust/smoke.mjs $(BUILD) $(ISA) $(TOOLCHAIN)

.PHONY: demo
$(PREVIEW)/demo.bin: rust/demo.py
	$(PYTHON) $<

demo: all $(PREVIEW)/demo.bin
	$(PYTHON) emu/ui_sim.py --dir $(BUILD) --isa $(ISA) --tools $(TOOLCHAIN) --ext $(PREVIEW)/demo.bin --demo-band $(SIM_ARGS)
