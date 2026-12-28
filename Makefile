# One-word commands for building, flashing and talking to the flight computer.
# The STM32CubeMX project lives in firmware/ (generated with Toolchain = CMake).

FW_DIR   ?= firmware
PRESET   ?= Release
PROJECT  ?= flight_computer
ELF      := $(FW_DIR)/build/$(PRESET)/$(PROJECT).elf
SECONDS  ?= 20

.PHONY: help build clean flash monitor log boot size test

help:
	@echo "make build          compile firmware ($(PRESET))"
	@echo "make flash          build, then program the Nucleo and reset it"
	@echo "make monitor        live serial view (tio, Ctrl-T Q to quit)"
	@echo "make log            capture SECONDS=$(SECONDS) of serial to logs/ (non-interactive)"
	@echo "make boot           flash, then capture the boot output to logs/"
	@echo "make size           flash/RAM usage"
	@echo "make test           run host-side unit tests (tests/)"

build:
	cd $(FW_DIR) && cmake --preset $(PRESET) >/dev/null && cmake --build --preset $(PRESET)

clean:
	rm -rf $(FW_DIR)/build

flash: build
	STM32_Programmer_CLI -c port=SWD mode=UR -w $(ELF) -v -rst

monitor:
	@p=$$(ls /dev/serial/by-id/*STLINK* 2>/dev/null | head -1); tio --timestamp -b 115200 $${p:-/dev/ttyACM0}

log:
	python3 tools/serial_log.py --seconds $(SECONDS)

boot: build
	STM32_Programmer_CLI -c port=SWD mode=UR -w $(ELF) -v >/dev/null
	python3 tools/serial_log.py --reset --seconds $(SECONDS)

size: build
	arm-none-eabi-size $(ELF)

test:
	$(MAKE) -C tests
