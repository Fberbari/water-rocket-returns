# Project context and decisions (handoff from the design chat, 2026-12-23)

Read this with `CLAUDE.md`. It records *why* things are the way they are, so a new
session doesn't re-open settled decisions.

## Goal and requirements
- Flight computer for a water rocket. Two hard requirements:
  1. Command a hobby servo to deploy the parachute **after apogee**.
  2. **Measure altitude** and report it (buzzer beep-out after deployment; serial/USB readout on the bench).
- Everything (except the battery) must fit inside a **100 mm diameter circle** footprint. Stacking is allowed;
  the battery is not size-constrained and can sit under the board.
- Will fly in **sub-zero (Ontario winter) weather**. The pack will always be **fully charged** at launch.
- Building **one** flight computer (spares of cheap parts only).

## Hardware decisions (and why)
| Choice | Reason / rejected alternatives |
|---|---|
| NUCLEO-G031K8 (Nucleo-32) | Small (~50x18 mm), built-in ST-LINK = programmer + USB serial. Nucleo-64 G0B1RE rejected as too big. Trade-off: **8 KB RAM / 64 KB flash** -> log altitude only, not full-rate IMU. |
| MS5611 barometer (MikroE Altitude 6 Click) | ~0.012 mbar RMS at OSR 4096 (~10 cm). Absolute accuracy (+/-2.5 mbar) irrelevant: we zero at the pad. Expensive board; only one bought. |
| MPU6050 (GY-521, user already owns 2) | +/-16 g max. Used mainly for **launch detection**; may clip during boost on high-pressure / open-neck launches. LSM6DSO32 (+/-32 g) was dropped to save cost. User also has a BMX160 (+/-16 g, obsolete) as a spare. |
| LD1085V50 linear regulator | User prefers linear over buck. Servo is normally **unloaded** (latch only moves briefly), so heat is fine. Rated -40 C (cold launches). L7805CV / LM340T-5 rejected for the cold rating (0 C min junction); L7805CV kept as an emergency backup — **different pinout** (7805: IN-GND-OUT, LD1085: GND-OUT-IN). LM2940 rejected: out of stock and ESR-fussy. |
| 2S LiPo 350 mAh + XT60 | User already owns them. XT60 is keyed -> covers the missing reverse-polarity protection. |
| HXT900 servo | Rated 3-6 V -> must run from 5 V, never straight off 2S (8.4 V). |
| AI-185 buzzer + 2N3904 + 1N4148 | Buzzer is self-oscillating 5 V / ~30 mA; BJT chosen over MOSFET because common TO-92 MOSFETs aren't fully on at 3.3 V gate drive. Diode is flyback insurance (keeps spikes off the shared 5 V rail). |
| Battery divider 10k / 5k + 100 nF | 8.4 V -> 2.8 V at ADC. Firmware: V_batt = V_adc x 3; refuse to arm below ~7.4 V. |
| Arming button on PA15 | Internal pull-up (~40 k); debounce 20-50 ms in firmware. External 10 k optional. |
| Perma-Proto half-size (51x81 mm) | Fits the 100 mm circle on the diagonal; regulator/servo/buzzer sit in the edge space. |

BOM (live): https://claude.ai/artifact/VBZDkddhmQmu6g2bPru2My — DigiKey Canada, ~CAD 100.
Schematic: `hardware/flight_computer.kicad_sch` (KiCad 8; not yet opened in KiCad by the user's tools at time of writing).

## Firmware plan
Architecture: bare-metal main loop, no RTOS. `logic/` holds HAL-free code built around
`flight_step(state, inputs) -> outputs` (time is an input, so host tests run the flight code);
`app/` holds drivers. Nothing blocks for long; every I2C call has a timeout.

- State machine (`flight_state_t` enum): `IDLE <-> ARMED -> ASCENT -> DEPLOYED`. Simplified 2026-12-23:
  BOOST/COAST only differed by a time check in the filter, and DESCENT/LANDED needed landing detection
  for no real benefit. `DEPLOYED` lasts until power-off.
- Arming: done **before** pressurising. One press arms (1 beep), one press disarms (2 quick beeps).
  No debouncing; instead ignore the button for 2 s after each arm/disarm.
- Refuse to arm (error beep) if the IMU or barometer fails its check, or battery < 7.4 V.
- Zero altitude: keep updating the ground pressure while ARMED (pressurising can take minutes);
  freeze it at launch, using readings from before launch detect.
- Altitude: use the MS5611's own temperature reading, not the standard-atmosphere 15 C
  (which reads ~5% high at 0 C). Datasheet 2nd-order compensation (matters below 20 C).
- Baro: OSR 4096 (~9 ms), read temperature only every 5-10 samples -> ~50-100 Hz.
- Launch detect: IMU only, |a| > ~3 g sustained 20-50 ms. No second confirmation: false launches
  are unlikely given the arming sequence and expected launch g (decided 2026-12-23).
- Apogee: **barometer only, no IMU fusion**. A backup timer from launch detect covers a missed baro
  detection; set it **later** than the longest expected apogee (late deployment beats early).
  Provisional value 3.5 s; it depends on the rocket mass, so revisit when that changes.
- Servo: drive the "locked" pulse immediately at boot; only move to "release" in DEPLOYED or an explicit bench command.
- No mid-flight reset recovery (rejected as unnecessary complexity, 2026-12-23).
- Logging: erase the flash log area when arming, write every unfiltered altitude reading in small chunks
  during flight, so the log survives a battery disconnect on impact.
  Logging runs from launch for 30 s.
- Once DEPLOYED: beep out apogee digits on the buzzer, repeating until power-off; keep logs for USB readout.
- Serial: `key=value` lines, integers / fixed-point (no printf float), boot banner with git hash.
- Provisional rocket: 9 mm nozzle, 100 psi, 2 L chamber 500 g empty
  (user will update). Simulated: apogee ~2.5 s at ~27 m.

### Apogee rule (code in `logic/apogee.c`)
Deploy once the unfiltered height has been 2 m below its maximum for 0.1 s. No decision (and no
maximum) for the first 0.5 s after launch. Expected about 0.7 s after apogee.

Decided 2026-12-23: keep this as simple as possible for the first flights. A median filter and an
alpha-beta (predict/correct) filter with outlier rejection were tried in simulation and dropped: on
clean data they gained almost nothing, and we have no evidence that large altimeter errors happen.
**Accepted risk:** a reading > 2 m too high while climbing sets a false maximum and can deploy early.
Log every unfiltered reading; if flights show jumps > ~1 m, add protection based on that data
(simplest option tried: alpha-beta filter with each error limited to 1 m).

## Status (2026-12-23)
- BOM finalised; order not yet confirmed placed.
- Toolchain chosen: STM32CubeMX (CMake project) + STM32CubeCLT + Makefile wrapper + `tools/serial_log.py`.
  Repo scaffolding written but **not yet run on the real machine** — `tools/setup.sh`, the Makefile flash
  commands and the serial logger need their first real test.
- Flight logic written and host-tested (`make test`): MS5611 maths, altitude, apogee rule, state
  machine. Not yet compiled for the MCU or run on hardware.
- CubeMX project not yet generated (checklist in `README.md`). Once it is, add
  `Core/Src/logic/*.c` and `Core/Inc/logic` to `firmware/CMakeLists.txt`.

## Next steps
1. Install STM32CubeCLT + STM32CubeMX (user, needs st.com login), run `tools/setup.sh`.
2. Generate the CubeMX project into `firmware/` per the README checklist; `make build`.
3. Bring-up #1: "hello" over USART2 + LED blink; verify with `make boot`.
4. Bring-up #2: I2C scan -> expect 0x68 (MPU6050) and 0x76/0x77 (MS5611); read MPU6050 WHO_AM_I.
5. Bring-up #3: MS5611 PROM + pressure/temperature, altitude relative to boot.
6. Servo sweep on the bench (locked/release positions), buzzer, arm button, battery ADC.
7. Connect the flight state machine (`logic/flight.h`) to the drivers; bench-test with the servo.

## Checks still to do
- UM2591 "External power sources": confirm it's safe to have USB plugged in while the LD1085 feeds the +5V pin.
- Freezer test of the assembled board (~-18 C, 30 min): 5 V rail, servo actuation.
- Confirm LD1085V50 price/stock and MS5611 Click price in the DigiKey cart.
