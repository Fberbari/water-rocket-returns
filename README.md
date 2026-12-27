# water-rocket-returns

Flight computer for a water rocket (NUCLEO-G031K8 + MS5611 + BMX160).

## 1. One-time toolchain setup (Xubuntu)

1. **STM32CubeCLT** (compiler, CMake, Ninja, STM32_Programmer_CLI)
   Download the Linux installer from https://www.st.com/stm32cubeclt (needs a free st.com login),
   then run it (e.g. `sudo sh st-stm32cubeclt_*.sh`). Note the install folder it reports.
2. **STM32CubeMX** (pin/clock configurator + code generator)
   Download from https://www.st.com/stm32cubemx, unzip, run `./SetupSTM32CubeMX-*`.
3. Run the helper — installs `tio`, `python3-serial`, adds you to `dialout`, and checks the ST tools:
   ```
   tools/setup.sh
   ```
   If it reports MISSING tools, add the CubeCLT paths to `~/.bashrc` as it suggests and re-run.
   Log out/in once so the `dialout` group applies.
4. Plug in the Nucleo. `STM32_Programmer_CLI -l st-link` should list it, and `/dev/ttyACM0` should appear.
   If the probe isn't found, install CubeCLT's ST-LINK udev rules (in the CubeCLT folder, `Drivers/rules`
   or similar) into `/etc/udev/rules.d/` and run `sudo udevadm control --reload-rules`.

## 2. Generate the firmware project with STM32CubeMX

New project -> **Board Selector -> NUCLEO-G031K8** -> "Initialize all peripherals with default mode?" **No**.
Then configure:

| Peripheral | Setting |
|---|---|
| SYS | Debug: Serial Wire |
| RCC / Clock | HSI + PLL -> SYSCLK 64 MHz |
| USART2 | Asynchronous, 115200 8N1 (PA2 TX / PA3 RX) |
| I2C1 | I2C, Fast Mode 400 kHz, pins **PA9 (SCL) / PA10 (SDA)** |
| TIM2 | Clock source internal; channel 1 = PWM Generation CH1 on **PA5**; prescaler 63, period 19999 (1 us tick, 20 ms) |
| ADC1 | IN6 on **PA6** |
| GPIO | PA1 output (buzzer), PC6 output (LED), PA15 input pull-up (arm button), PB2 input (IMU INT) |

Project Manager:
- Project name **flight_computer**, location `<repo>/firmware` (so `firmware/flight_computer.ioc`)
- Toolchain / IDE: **CMake**
- Code Generator: "Generate peripheral initialization as a pair of .c/.h files per peripheral" ✔

Generate code, then `make build`. If the project folder ends up as `firmware/flight_computer/`,
move its contents up one level (the Makefile expects `firmware/CMakeLists.txt`).

## 3. Daily use

```
make build      # compile
make flash      # program the board
make boot       # flash + capture boot output to logs/latest.log
make monitor    # live serial terminal
```

See `CLAUDE.md` for the pin map and code conventions.
