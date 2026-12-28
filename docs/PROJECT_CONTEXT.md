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
| BMX160 (DFRobot SEN0373, already owned) | Replaced the MPU6050 (GY-521). +/-16 g max. Used only for **launch detection**; may clip during boost on high-pressure / open-neck launches. LSM6DSO32 (+/-32 g) was dropped to save cost. |
| LD1085V50 linear regulator | User prefers linear over buck. Servo is normally **unloaded** (latch only moves briefly), so heat is fine. Rated -40 C (cold launches). L7805CV / LM340T-5 rejected for the cold rating (0 C min junction); L7805CV kept as an emergency backup — **different pinout** (7805: IN-GND-OUT, LD1085: GND-OUT-IN). LM2940 rejected: out of stock and ESR-fussy. |
| Battery + wired to Nucleo VIN as well as LD1085 -> +5V pin | Found 2026-12-26: powered from +5V alone the ST-LINK has no supply and holds NRST at ~1.3 V, so the MCU never starts without USB. VIN powers the ST-LINK. The Nucleo's diode D5 keeps its own 5 V regulator and the LD1085 apart (MB1455 schematic, sheet 5). |
| 2S LiPo 350 mAh + XT60 | User already owns them. XT60 is keyed -> covers the missing reverse-polarity protection. |
| HXT900 servo | Rated 3-6 V -> must run from 5 V, never straight off 2S (8.4 V). |
| AI-185 buzzer + 2N3904 + 1N4148 | Buzzer is self-oscillating 5 V / ~30 mA; BJT chosen over MOSFET because common TO-92 MOSFETs aren't fully on at 3.3 V gate drive. Diode is flyback insurance (keeps spikes off the shared 5 V rail). |
| Battery divider 10k / 5k + 100 nF | 8.4 V -> 2.8 V at ADC. Firmware: V_batt = V_adc x 3; refuse to arm below ~7.4 V. |
| Arming button on PA15 | Internal pull-up (~40 k); debounce 20-50 ms in firmware. External 10 k optional. |
| Perma-Proto half-size (51x81 mm) | Fits the 100 mm circle on the diagonal; regulator/servo/buzzer sit in the edge space. |

BOM (live): https://claude.ai/artifact/VBZDkddhmQmu6g2bPru2My — DigiKey Canada, ~CAD 100.
Schematic: `hardware/flight_computer.kicad_sch` (KiCad 10).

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
- Main loop: 10 ms tick. Each tick collects the barometer conversion started on the previous one and
  starts the next (OSR 4096, max 9.04 ms); one in 10 is temperature -> ~90 pressure readings/s.
- Launch detect: IMU only, |a| > ~3 g sustained 20-50 ms. No second confirmation: false launches
  are unlikely given the arming sequence and expected launch g (decided 2026-12-23).
- Apogee: **barometer only, no IMU fusion**. A backup timer from launch detect covers a missed baro
  detection; set it **later** than the longest expected apogee (late deployment beats early).
  4 s, about 1.2 s after the simulated apogee; it depends on the rocket, so revisit when that changes.
- Servo: drive the "locked" pulse immediately at boot; only move to "release" in DEPLOYED or an explicit bench command.
- No mid-flight reset recovery (rejected as unnecessary complexity, 2026-12-23).
- Logging: erase the flash log area when arming, write every unfiltered altitude reading in small chunks
  during flight, so the log survives a battery disconnect on impact.
  Logging runs from launch for 30 s.
- Once DEPLOYED: beep out apogee digits on the buzzer, repeating until power-off; keep logs for USB readout.
- Serial: `key=value` lines, integers / fixed-point (no printf float), boot banner with git hash.
- Planned rocket: 320 g empty, 9 mm nozzle, 2 L chamber, 39 % water, 80 psi (`sim/rocket-sim.ipynb`).
  Simulated: apogee 35 m at 2.84 s, thrust lasts 0.47 s, accelerometer peaks at 8.7 g.
- Below about 40 psi the launch may not reach 3 g, and then nothing deploys the parachute
  (the backup timer also starts at launch detection). Suggested minimum: 60 psi.

### Apogee rule (code in `logic/apogee.c`)
Deploy once the unfiltered height has been 2 m below its maximum for 0.1 s. No decision (and no
maximum) for the first 0.5 s after launch. Expected about 0.7 s after apogee.

Decided 2026-12-23: keep this as simple as possible for the first flights. A median filter and an
alpha-beta (predict/correct) filter with outlier rejection were tried in simulation and dropped: on
clean data they gained almost nothing, and we have no evidence that large altimeter errors happen.
**Accepted risk:** a reading > 2 m too high while climbing sets a false maximum and can deploy early.
Log every unfiltered reading; if flights show jumps > ~1 m, add protection based on that data
(simplest option tried: alpha-beta filter with each error limited to 1 m).

## Status (2026-12-27)
- Toolchain, CubeMX project, `make build` / `flash` / `test` all work on the real machine.
- Flight logic written and host-tested (`make test`), but not yet connected to the drivers.
- Hardware is soldered to the perfboard, except the arm button. The buzzer (A1), servo (A3) and
  battery sense (A6) were moved from their original pins to suit the layout.

Bring-up results on the soldered board:

| Part | Result |
|---|---|
| BMX160 | OK: 1.03 g total at rest |
| MS5611 | OK: about 100 385 Pa, 19.4 C indoors; I2C address 0x77 |
| Battery sense | OK: 7.40 V from a 7.4 V bench supply |
| Servo, buzzer | OK, by serial command (`s` = one sweep, `b` = one beep) |
| Runs without USB | OK, with battery + wired to VIN |
| Arm button | Worked on the breadboard; not yet soldered |

`app/*_test.c` is bench code, not the flight design.

## Next steps
1. Agree the sensor driver design, then write the flight firmware (`logic/flight.h` + drivers).
2. Bench-test the whole sequence with the servo.
3. Once the mechanism exists: solder and test the arm button, find the servo lock/release pulse widths.

## Checks still to do
- Tap and flex the board while watching the readings, on supply power, to catch weak joints.
- Power-cycle several times without USB: it must start every time.
- Run from the real LiPo (all tests so far used a bench supply).
- Freezer test of the assembled board (~-18 C, 30 min): 5 V rail, servo actuation.

USB and external power together: turn the external supply on first, then plug in USB (UM2591).
