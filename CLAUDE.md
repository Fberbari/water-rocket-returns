# Water-rocket flight computer — notes for Claude

Hobby flight computer for a water rocket: measures altitude, detects apogee,
moves a servo to release the parachute, and beeps out the peak altitude.

**Read `docs/PROJECT_CONTEXT.md` first** — design decisions, status and next steps.

## Hardware
- MCU board: **NUCLEO-G031K8** (STM32G031K8, Cortex-M0+, 64 KB flash, **8 KB RAM**).
  On-board ST-LINK/V2-1 = programmer + debugger + USB virtual COM port.
- Barometer: **MS5611** (MikroE Altitude 6 Click), I2C, addr 0x76 or 0x77 (set by Click jumpers).
- IMU: **BMX160** (DFRobot SEN0373), I2C addr 0x68 (ADDR = GND, CSB = 3V3), +/-16 g max. Chip ID 0xD8 (reg 0x00).
- Servo: HXT900 on 5 V, 50 Hz PWM, 1-2 ms pulse.
- Buzzer: AI-185 (self-oscillating, 5 V), switched by a 2N3904.
- Power: 2S LiPo via XT60 -> LD1085V50 -> 5 V -> Nucleo +5V pin; Nucleo provides 3V3 to sensors.
  Battery + also goes to Nucleo VIN: without it (and without USB) the on-board ST-LINK is
  unpowered and holds NRST at ~1.3 V, so the MCU never starts.
- Schematic: `hardware/flight_computer.kicad_sch` (if present).

## Pin map
| Signal | Nucleo pin | MCU pin | Peripheral |
|---|---|---|---|
| I2C SDA (both sensors) | D4 | PA10 | I2C1_SDA |
| I2C SCL (both sensors) | D5 | PA9 | I2C1_SCL |
| Servo PWM | A3 | PA5 | TIM2_CH1, 50 Hz |
| Buzzer (high = on) | A1 | PA1 | GPIO out |
| Arm button (low = pressed) | D2 | PA15 | GPIO in, internal pull-up |
| BMX160 INT1 (optional) | D7 | PB2 | EXTI |
| Battery sense | A6 | PA6 | ADC_IN6, V_batt = V_adc x 3 |
| Debug serial | (internal) | PA2 / PA3 | USART2 -> ST-LINK VCP, 115200 8N1 |
| User LED | LD3 | PC6 | GPIO out |

## Commands (run from repo root; all non-interactive except `monitor`)
- `make build` — compile (CMake preset `Release`, optimised for size; output `firmware/build/Release/flight_computer.elf`)
- `make flash` — build + program + reset
- `make boot SECONDS=10` — flash, reset, capture boot output to `logs/latest.log`
- `make log SECONDS=20` — capture serial to `logs/` without flashing
- `make size` — flash/RAM usage (watch the 8 KB RAM!)
- `make test` — host-side unit tests in `tests/` for pure-C logic
- `make monitor` — live terminal for the human (tio; Ctrl-T Q quits). Don't use it as Claude.

After flashing, verify behaviour by reading `logs/latest.log`, not by assumption.

## Code conventions
- `firmware/` is an STM32CubeMX project (`flight_computer.ioc`, Toolchain = CMake).
  CubeMX regenerates its files: **only edit inside `/* USER CODE BEGIN */ ... /* USER CODE END */`**,
  and put our own modules in `firmware/Core/Src/app/` and `firmware/Core/Inc/app/`
  (add them to `firmware/CMakeLists.txt` under the user sources section).
- Pure logic with no HAL calls (filters, apogee detection, altitude maths) goes in
  `firmware/Core/Src/logic/` + `firmware/Core/Inc/logic/` so `tests/` can compile it on the host.
- Serial output: one record per line, `key=value` pairs, e.g.
  `t=1234 p=101325 alt=12.4 ax=0.98 state=ASCENT`. Print a boot banner with build git hash.
- Avoid `printf` float formatting bloat on 64 KB flash; print fixed-point integers (e.g. alt in cm).
- Keep RAM in mind: no large buffers, no heap.

## Safety
- The servo releases the parachute. Default state at boot = locked position. Never move the servo
  to "release" except from the flight state machine or an explicit bench-test command.
- Refuse to arm below 7.4 V battery.
