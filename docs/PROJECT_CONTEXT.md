# Project context and decisions (handoff from the design chat, 2026-12-23)

Read this with `CLAUDE.md`. It records *why* things are the way they are, so a new
session doesn't re-open settled decisions.

## Goal and requirements
- Flight computer for a water rocket. Two hard requirements:
  1. Command a hobby servo to deploy the parachute **after apogee**.
  2. **Measure altitude** and report it (buzzer beep-out after landing; serial/USB readout on the bench).
- Everything (except the battery) must fit inside a **100 mm diameter circle** footprint. Stacking is allowed;
  the battery is not size-constrained and can sit under the board.
- Will fly in **sub-zero (Ontario winter) weather**. The pack will always be **fully charged** at launch.
- Building **one** flight computer (spares of cheap parts only).

## Hardware decisions (and why)
| Choice | Reason / rejected alternatives |
|---|---|
| NUCLEO-G031K8 (Nucleo-32) | Small (~50x18 mm), built-in ST-LINK = programmer + USB serial. Nucleo-64 G0B1RE rejected as too big. Trade-off: **8 KB RAM / 64 KB flash** -> log decimated altitude only, not full-rate IMU. |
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
- State machine: `IDLE -> ARMED -> BOOST -> COAST -> DEPLOY -> DESCENT -> LANDED`.
- Zero altitude at the pad: average pressure for a few seconds after arming.
- Baro: OSR 4096 for pressure (~9 ms), read temperature only every 5-10 samples -> ~50-100 Hz.
  Use the datasheet 2nd-order temperature compensation (matters below 20 C). Filter with a moving
  average / alpha-beta filter.
- Launch detect: |a| > ~3 g sustained 20-50 ms (MPU6050 sampled at 500 Hz-1 kHz during the pad/boost phase).
- Apogee: deploy on whichever comes first —
  (a) filtered altitude 1-2 m below the recorded max, or
  (b) a backup timer from launch detect (typical water-rocket apogee 2-4 s; set from test flights).
  Ignore baro for ~0.5 s after launch (water spray / ram air / thrust pressure kick).
- Servo: drive the "locked" pulse immediately at boot; only move to "release" from DEPLOY or an explicit bench command.
- After landing: beep out apogee digits on the buzzer; keep logs for USB readout.
- Logging: buffer a decimated altitude track in RAM during flight, write to internal flash after landing.
  Budget RAM carefully (8 KB total).
- Serial: `key=value` lines, integers / fixed-point (no printf float), boot banner with git hash.
- Keep filters and apogee logic HAL-free in `Core/Src/logic/` so `tests/` can run them on the host
  against recorded or simulated flight data.

## Status (2026-12-23)
- BOM finalised; order not yet confirmed placed.
- Toolchain chosen: STM32CubeMX (CMake project) + STM32CubeCLT + Makefile wrapper + `tools/serial_log.py`.
  Repo scaffolding written but **not yet run on the real machine** — `tools/setup.sh`, the Makefile flash
  commands and the serial logger need their first real test.
- Firmware project not yet generated (CubeMX checklist is in `README.md`).

## Next steps
1. Install STM32CubeCLT + STM32CubeMX (user, needs st.com login), run `tools/setup.sh`.
2. Generate the CubeMX project into `firmware/` per the README checklist; `make build`.
3. Bring-up #1: "hello" over USART2 + LED blink; verify with `make boot`.
4. Bring-up #2: I2C scan -> expect 0x68 (MPU6050) and 0x76/0x77 (MS5611); read MPU6050 WHO_AM_I.
5. Bring-up #3: MS5611 PROM + pressure/temperature, altitude relative to boot.
6. Servo sweep on the bench (locked/release positions), buzzer, arm button, battery ADC.
7. Then the flight state machine + host tests.

## Checks still to do
- UM2591 "External power sources": confirm it's safe to have USB plugged in while the LD1085 feeds the +5V pin.
- Freezer test of the assembled board (~-18 C, 30 min): 5 V rail, servo actuation.
- Confirm LD1085V50 price/stock and MS5611 Click price in the DigiKey cart.
