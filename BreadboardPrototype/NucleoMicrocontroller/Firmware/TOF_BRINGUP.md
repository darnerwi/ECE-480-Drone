# AFBR-S50LV85D prototype bring-up

> Historical record of the replaced local port. The active source and live
> result changed on November 5; see [the current import report](TOF_UPSTREAM_IMPORT_2026-11-05.md).

## Status and safety boundary

The firmware integration is implemented. **HAL attempt 20 on the identified
NUCLEO-F103RB/COM11 and new breakout fails the short SPI test, `sdk=-1`.**
Both 17-byte transfers complete at the MCU, but their captured 12-byte response
previews are all `FF`; readback byte 1 is 255 rather than 1. Timer plausibility
and wraparound pass, not absolute accuracy. The user confirmed the checked 5 V
arrangement, 3.3 V IRQ pull-up, cover and fresh sensor power after rewiring.
The supplied CAD views now have a [header-to-module map](Tests/TOF_BREAKOUT_PINMAP.md).
The manufactured version and support circuit remain independently unverified.
Power-off continuity from PB14/CN10-28 to upper-header pin 6 is user-confirmed;
upper-header pin 2 to Nucleo GND is the pending check. Earlier carrier tests do
not validate this setup. GPIO/EEPROM/LTC-accuracy tests were not reached.
The new HSE PC8 period measurement remains pending; the earlier HSI 1.95 s
period is unaccepted. The E probe established readiness, not input frequency. The
saved attempt-14 text reports `sdk=0`, but its historical physical-board
association remains unverified. Current identity evidence does not establish
the connection state at the time of that earlier capture.
The 60 native tests are PC software tests and do not require the board.
Independent PC8 timing, supply ripple/sequencing and normal ranging remain
pending. The diagnostic's H gate is consumed, CS is HIGH and SPI is shut down;
the timer continues until reset. No normal ranging image has been flashed.
The 50 us delay is used for production EEPROM GPIO access and the default
diagnostic; SPI stays at 2 MHz. Earlier user meter reports found module CS near
0 V and 3.3 V with D7 LOW/HIGH; the PB12 connection did not follow LOW.
See the [hardware results](Tests/TOF_HARDWARE_RESULTS.md) for preserved raw
logs and the provenance caveat. Ordinary Debug/Release builds have
`TOF_ENABLE_RANGING=OFF`: they report `TOF ... status=DISABLED sdk=-1000` at
10 lines/s without calling the ToF platform or SDK initialization functions.
This firmware setting is not a physical laser power interlock.

The LV85D datasheet, revision DS103 (2022-12-12), pages 6-8, requires treating
the module as Class 3B until correct hardware integration and software
configuration are complete. Supply current limiting alone does not establish
eye safety. Do not look into the transmitter or use an eye/camera view to check
whether this invisible 850 nm source is active. Use the lab's Class 3B bench
procedure, beam containment and wavelength-appropriate protection before
powering an incompletely verified integration.

The normal implementation retains Broadcom's laser defaults, reference-pixel
monitoring and power-limit timing. It does not set laser current, override
integration limits, enter teach-in mode, or use raw sensor register programming.
The separate upstream HAL-test image exercises sensor register transfers and
pseudo measurements; it must also be run in the controlled bench setup.

## Firmware interface and carrier review

The current firmware uses **CS on PA8/D7 and IRQ on PB4/D5**. The D7/D6 proposal
was not tested physically; the user confirmed PB12/PB4 wiring. A subsequent
GPIO check drove PB12 LOW while module pin 15 remained near 3.2 V, so the
current connection moves only CS to D7 with a fresh jumper. IRQ stays on D5.
The user confirmed module pin 15 follows D7 LOW/HIGH. Earlier physical tests
used PB12/PB4; attempts 12-14 use the current D7/D5 map. The SPI2 pins
remain PB13/PB15/PB14 so the existing optical-flow SPI1 bus stays separate.
See the hardware results before repeating a powered test. Earlier support-
component confirmations applied to the custom carrier. The new breakout's
model, support circuit and power arrangement have not been independently
verified; those earlier reports do not validate it.
The new breakout's header pin numbers differ from module pin numbers; use
the [CAD correspondence tables](Tests/TOF_BREAKOUT_PINMAP.md) when interpreting
the module-pin table below. No CAD-derived miswire has been established.

| Module pin | Signal | F103RB pin | Nucleo header connection |
| --- | --- | --- | --- |
| 1 | SCK | PB13, SPI2 | CN10 pin 30 |
| 2 | MOSI | PB15, SPI2 | CN10 pin 26 |
| 3 | MISO | PB14, SPI2 | CN10 pin 28 |
| 4 | IRQ_n | PB4, EXTI4 falling edge | D5 / CN9 pin 6 |
| 15 | CS_n | PA8, software chip select | D7 / CN9 pin 8 |

Board header labels such as D5 are not STM32 port names: on this F103RB,
D4=PB5, D5=PB4, D6=PB10 and D7=PA8. These locations come from
[ST UM1724, Tables 12 and 27](https://www.st.com/resource/en/user_manual/um1724-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf#page=40).
MOSI and IRQ require separate connections. Remove power from both the MCU and
sensor before moving or checking jumpers; preserve the reviewed power circuit.

- VDDL pin 6: filtered 5 V through a ferrite bead, with local 10 uF and 100 nF
  to GNDL pin 5. VDD pins 8 and 13 each have local 10 uF and 100 nF to GND.
- GNDL and sensor grounds 7, 9 and 14 connect to the common ground plane.
  IRQ has the confirmed external 10 kohm pull-up to 3.3 V. Logic is 3.3 V.
- Leave unused CLK+/CLK- and factory Test pins unconnected. Check module
  orientation using the datasheet's **bottom view**, not a mirrored top view.
- Before software tests on the actual module, measure both supply branches.
  Use nominal 5 V; the datasheet recommends 4.75-5.25 V over the full temperature
  range and specifies at most 100 mVpp ripple using at least 200 MHz bandwidth.
- Verify the power-up constraint: VDDL and signal pins must not exceed VDD by
  more than 0.5 V. Avoid back-powering an unpowered carrier from MCU outputs or
  an externally powered IRQ pull-up. Establish compatible supply sequencing
  before attaching powered logic. Do not hot-unplug individual powered wires.

Record actual voltage, ripple, sequencing traces and carrier revision in the
hardware-results section below. No arbitrary bench current-limit value is
prescribed from the datasheet's typical current-consumption figures.

## Build and activation

Run these commands from this Firmware folder in an STM32 managed toolchain
terminal (`cube-cmake` is the existing project convention; use `cmake` when
CMake, Ninja and arm-none-eabi tools are on PATH).

```powershell
# Default images: ToF SDK/platform initialization and ranging disabled.
cube-cmake --preset Debug
cube-cmake --build --preset Debug
cube-cmake --preset Release
cube-cmake --build --preset Release

# Explicit diagnostic image, excluded from ordinary builds.
cube-cmake --preset TofVerify
cube-cmake --build --preset TofVerify
# Image: build/TofHal/tof_hal_verify.elf

# Separate 1 MHz diagnostic for comparison; normal firmware stays at 2 MHz.
cube-cmake --preset TofVerifySlow
cube-cmake --build --preset TofVerifySlow
# Image: build/TofHS/tof_hal_verify.elf

# Explicit 50 us EEPROM diagnostic; same delay as the current default.
cube-cmake --preset TofVerifyEepromSlow
cube-cmake --build --preset TofVerifyEepromSlow
# Image: build/TofHE/tof_hal_verify.elf

# Only after the controlled bench checks below:
cube-cmake --preset TofDebug
cube-cmake --build --preset TofDebug
cube-cmake --preset TofRelease
cube-cmake --build --preset TofRelease
```

The `TofDebug` and `TofRelease` presets explicitly enable SDK initialization and
ranging on startup. Keep their images distinct from the disabled defaults.
Their output folders are `build/TofDebug` and `build/TofRel`. The shorter
release/verification folder names avoid Windows object-path length warnings.
There is no automatic flashing step. Deliberately choose the correct ELF in
the programmer/debug configuration; selecting a source file does not select a
different firmware image. Avoid debugger halts or single-stepping during
powered ranging. A fault latch requires investigation and a deliberate full
power cycle of MCU and sensor; the application never retries initialization.

The HAL-verification image waits for one uppercase `H` on USART2 at 115200
8N1. Only then does it initialize the ToF hardware and run Broadcom's tests.
The separate `E` command supports a bounded HSE-bypass readiness check in the
archived HSI diagnostic without ToF access or switching the system clock. It
restores its HSE changes and consumes the boot's command gate. It refuses an
active HSE/CSS path, so it is not a presence test for the current HSE image.
`-Mode CLOCK` selects E in the capture script. A successful E is not a HAL or
frequency pass.
It inhibits the SPI port after the test, prints the result and then idles;
additional commands cannot repeat the test within that boot. A failed test
also prints a bounded trace of the last 12 SPI frames after port shutdown.
Diagnostic GPIO tracing records up to 192 operations and the corresponding
MCU input levels; these levels do not independently measure the module pins.
The printed GPIO delay identifies the diagnostic setting. Production and
default diagnostic builds now use 50 us; `TofVerifyEepromSlow` explicitly
selects the same delay in a separate diagnostic image.
The normal ranging application has no such UART command.

For waveform debugging only, uppercase `S` sends the setup and two 400-byte
channel-mask frames from the upstream maximum-length test. It does not call
SDK initialization, start a measurement, or write factory EEPROM. It prints
transport status and captured buffers, not a HAL PASS. This signal capture
may be used with the existing powered sensor state; it does not replace the
fresh-start HAL test. Both `S` and `H` consume the one-attempt-per-boot gate.

For a static meter check, `L` captures the port as GPIO, holds SCK HIGH and
CS LOW, and sends no SPI frame or measurement. Module pin 15 must follow
the commanded LOW. `U` restores CS HIGH, releases GPIO mode and shuts down
the port. This session consumes the boot's test gate; H/S cannot run during
or after it. GPIO continuity is not calibration or optical-safety validation.

The diagnostic also accepts `P` for a static HIGH check: SCK, MOSI and CS are
held HIGH while MISO and IRQ remain inputs. It sends no SPI frame, SDK
initialization or measurement. `U` releases the hold and shuts down the port.
Alternatively, S directly from P releases GPIO control, sends one existing
SPI-only burst and shuts down without reinitializing the platform or resetting
TIM2. A release failure sends no SPI. S from L and S after U remain blocked.
MISO need not read HIGH in this idle check. Startup waits for a command before
driving ToF GPIO; a reset/power cycle clears the hold, requiring P again after
the checked supplies are ready. This preserves the unpowered-sensor signal
constraint. After power-off CS reconnection and checked power restoration,
P was acknowledged and the user measured actual module pin 15 at 3.3 V.
One direct P-to-S burst has now completed with MCU `transport=0` and all-FF
captured responses/previews. The HIGH hold ended and the port shut down;
physical SCK verification remains pending. This is not a HAL or sensor-
communication pass.

```powershell
./Tests/capture_tof_hal.ps1 -Port COM11 -Mode SPI -StartDiagnostic
```

For the 1 MHz scope build, connect probe grounds to common GND, CH1 to module
pin 1 (SCK), CH2 to pin 15 (CS). Use matching 10x probe settings, DC coupling,
about 1 V/div and 1 us/div. Single-trigger on CH2 falling near 1.5 V before
sending `S`. Check clock frequency, high/low voltage, idle-high polarity and
CS low during the clocks at the module pins. For full-frame duration, use a
longer timebase: the 400-byte frame takes about 3.2 ms at 1 MHz. SPI waveform
checks do not establish calibration validity or optical safety.

Broadcom's `GpioInterruptTest` requires a fresh sensor power-on state. **Before
each diagnostic run, power down both MCU and sensor, including USB and any
separate sensor supply, then restore power using the checked sequencing.**
Resetting or reflashing only the MCU leaves the sensor's register state behind
and is not a substitute. Keep the controlled beam containment in place. Once
both boards have freshly started and the diagnostic is waiting:

```powershell
./Tests/capture_tof_hal.ps1 -Port COM11 -StartDiagnostic
```

This opens the reader before sending `H`, preserves the full HAL output and
returns a failing exit code for a failed diagnostic. It does not reset or
power-cycle either board. The capture script now discards queued input before
the requested command and writes a companion `.metadata.json` with UTC times,
raw-log hash and Windows port associations. These associations are candidates,
not independent proof of physical identity. The enhanced script has captured
completed `CLOCK`/`E` and `HAL`/`H` runs with metadata, including attempt 20's
failure. Do not use the mixed IMU/FLOW/TOF capture for this
separate image: HAL text is not normal sensor telemetry. The optional periodic
interrupt timer test is expected to report SKIPPED because this prototype uses
foreground single-shot scheduling. A PASS is evidence about the port, not
laser-class certification. Restore the default-disabled image after testing
unless intentionally starting the controlled ranging stage.

For the independent timer check, the verification image alone drives **PC8**
as a diagnostic output. Ensure PC8 is unconnected to another device, connect
an oscilloscope/reference counter to PC8 and common ground, and measure its
one-second edge spacing (two-second full square-wave period). This output
starts when a diagnostic command initializes the platform (`H`, `S` or `L`)
and continues after shutdown because the lifetime counter remains
running. Record the actual error and clock conditions; an incorrect interval
blocks enabling the ranging image. Normal images do not configure PC8.

## Hardware port and scheduling

`App/Src/TofPlatform.c` owns SPI2, DMA1 channel 4 RX/channel 5 TX, EXTI4, and TIM2.
It uses MCU registers for SPI/DMA/timer control and the existing STM32 HAL for
GPIO/NVIC; it does not require adding a different HAL driver version. These
peripherals must not be initialized or reset elsewhere. Their configuration
is deliberately kept out of generated unconditional initialization in the
`.ioc`, so CubeMX cannot silently enable ToF pins in the disabled image.
Retain the custom IRQ forwarding in the USER CODE section when regenerating.

- SPI2: mode 3, 8 bits, MSB first, APB1 32 MHz / 16 = 2 MHz. PA8/D7 is a
  separate GPIO chip select. SPI pins switch to GPIO temporarily for factory EEPROM access, with
  a bounded 50 us delay after each EEPROM GPIO operation.
- DMA: asynchronous, full duplex, including draining RX for transmit-only
  transfers. Both channels and CS are released before invoking the SDK callback.
  In-place TX/RX and callback-driven reentry are supported. DMA errors, a lost
  completion after 5 ms, and a stuck final BSY flag report failure.
- TIM2: timer input 64 MHz, PSC=1279, ARR=49999. Its 50 kHz counter represents
  20 us per tick and interrupts once per second. A separate software seconds
  counter extends its lifetime. Reads include pending overflow before the ISR
  runs and retry if overflow occurs during the snapshot. SDK nested interrupt
  locks preserve the caller's PRIMASK.
- Priorities: TIM2=0, existing USART2=1, SPI2/DMA=2, EXTI4=3. The existing
  `__HAL_AFIO_REMAP_SWJ_NOJTAG()` calls release PB4 from NJTRST before IRQ
  configuration and retain SWD. EXTI15_10 stays available for PC13. The
  existing SPI1/I2C1 mappings remain enabled.
- Startup rejects an unexpected clock tree or non-running DWT/TIM2. Runtime
  checks detect timer reconfiguration or lack of progress relative to DWT.
  DWT is only a diagnostic/deadline clock here; SDK exposure timing comes from
  TIM2. Actual clock accuracy still requires the independent bench measurement.
- The clock source is the powered ST-LINK's nominal 8 MHz MCO through HSE
  bypass and PLL x8. Keep ST-LINK powered. Startup clock errors are fatal;
  strict source/readiness/CSS checks run before ToF initialization resets and
  transfers. Clock-security NMI stores a sticky ToF timer fault, clears the
  pending CSS flag and halts permanently without SDK calls or callbacks.
  Execution does not resume on hardware HSI fallback. Clock-loss fault injection
  has not been performed; host guards do not verify physical failure behavior.
- The main loop requests at most one measurement every 100 ms and evaluates
  completed data outside interrupts. POWERLIMIT/BUSY/buffer-busy responses are
  deferred; they never cause a busy retry loop or SDK reinitialization.
- The SDK handle uses one 8-byte-aligned 4608-byte static pool. The pinned SDK
  requests 4148 bytes. Oversized or concurrent allocations fail. At least
  4096 bytes of stack are reserved independently of that pool.

The vendor directory records the commit, original license and hashes. The
F401 programming guide is a reference, not pin/timer configuration to copy
verbatim onto this F103. Source references: AFBR-S50-PG102 page 23, LV85D-DS103
pages 5-8 and 17, and the
[Broadcom MCU porting guide](https://broadcom.github.io/AFBR-S50-API/porting_guide.html).
The low-power procedure in AFBR-S50-LP-AN101 is deferred; supplies remain on.

## Output and failure semantics

IMU and FLOW retain their 20 lines/s output schedule and existing fields.
TOF adds 10 lines/s in the same owned interrupt-driven UART buffer. The buffer
has 768 bytes and each formatting result is checked; busy UART periods are
skipped without overwriting in-flight bytes. Host tests verify nominal cadence
and fault isolation; verify actual reception under the combined bench load.

Illustrative lines, not hardware evidence:

```text
TOF t_ms=1000 sample_ms=905 seq=9 range_mm=1000 amplitude_lsb=100 quality=100 status=OK sdk=0 errors=0
TOF t_ms=1100 seq=10 status=INVALID sdk=-110 errors=1
TOF t_ms=1200 seq=10 status=INHIBITED sdk=-113 errors=2
TOF t_ms=1300 seq=0 status=DISABLED sdk=-1000 errors=0
```

- `sample_ms` is evaluation/completion time in MCU uptime, not a sensor sampling
  edge or the SDK's trigger timestamp. `seq` counts evaluated frames, including
  invalid frames. `errors` includes invalid frames and latched failures.
- Range is signed Q9.22 meters converted with 64-bit intermediate arithmetic
  to rounded integer millimeters. Amplitude is unsigned Q12.4 truncated to
  whole LSB. Raw 32-pixel data is not streamed in this milestone.
- A valid reading requires SDK status 0, positive range, nonzero raw amplitude,
  quality above the SDK's bad-signal value 1, and age below 300 ms. Otherwise
  all measurement fields are omitted. The SDK can retain the previous distance
  when status is -110; that retained value is never published as a valid range.
- No-target/poor-signal/ambient/crosstalk result failures produce INVALID and
  permit later scheduled measurements. A hung measurement, transport fault,
  invalid EEPROM, unknown module, laser-monitor/laser fault or timer fault
  latches INHIBITED, aborts activity and prevents new triggers.
- Initialization accepts only the LV85D v1 module and exact SDK success.
  Corrected/invalid EEPROM warnings are rejected conservatively.
- Private status codes: -1000 disabled, -1001 timer/clock fault, -1002 wrong
  module, -1003 allocation failure. Other codes retain Broadcom meanings.

Debugger variables: `TofSampleCount`, `TofErrorCount`, `TofStatusCode` (the
`TofStatus` enum), `TofSdkStatus`. The verification image instead exposes
`TofHalVerificationStatus`.

```powershell
./Tests/run_app_tests.ps1
py -3 -m unittest discover -s Tests -p test_tof_log.py -v

# Hardware capture only after deliberately enabling the verified image:
./Tests/capture_sensors.ps1 -Port COM11 -Seconds 30
./Tests/capture_sensors.ps1 -Port COM11 -Seconds 30 -Sensor TOF
py -3 Tests/analyze_tof_log.py build/hardware-tests/<capture>.log
```

The capture saves every received line before filtering terminal display.
The ToF analyzer reports statuses/rates/range statistics and rejects stale
values marked OK or invalid-status records carrying old measurement fields.
The existing IMU analyzer ignores recognized FLOW/TOF records.

## Physical tests still pending

| Check | Required evidence | Result |
| --- | --- | --- |
| Carrier power and orientation | Carrier revision, component inspection, supply/ripple/sequencing traces | Pending |
| Independent LTC accuracy | Oscilloscope or reference-counter measurement of a TIM2-derived interval; identify clock source and conditions | Pending |
| Broadcom HAL verification | Full diagnostic output associated with the identified physical board; timer/SPI/GPIO/EEPROM passes, optional PIT skipped | Attempt 20/new breakout fails SPI, `sdk=-1`, all-FF captured previews; later tests not reached |
| Known distances | Stable diffuse targets at 0.5, 1 and 2 m, measured from the sensor reference plane; report error/quality without claiming tighter accuracy than the datasheet | Pending |
| No target / poor return | Explicit invalid result and no retained numeric distance | Pending |
| Combined 30 s capture | Approximately 600 IMU, 600 FLOW, 300 TOF records; advancing timestamps/sequences; record actual rates, ages and faults | Pending |

Electrical corrections or any SDK safety/timer/EEPROM fault require investigation
before another powered run. Do not replace these entries with host-test passes.
Flow scaling, fusion, cover-glass calibration and low-power switching are outside
this milestone.
