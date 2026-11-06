# ToF hardware verification - updated 2026-11-03

> Historical results for the replaced local port. See [the November 5 import
> and live verification](../TOF_UPSTREAM_IMPORT_2026-11-05.md) for current status.

Current image: the check-29 diagnostic is programmed and download-verified.
CS is connected. After reapplying P and the user's scope-armed report, one
direct P-to-S burst (32) completed with MCU transport status 0. All captured
RX bytes/previews were `FF`; this is not a communication or HAL pass. Physical
scope confirmation of SCK levels and period is pending. S ended the HIGH hold
and shut down the port with CS HIGH, SPI off and the timer continuing; the
boot's diagnostic gates are consumed.
H25 remains the latest failed HAL run, and normal ranging has not started.
Earlier static CS and numeric MISO/GNDL continuity passes remain recorded below. The earlier
IMU/FLOW recheck remains in [HARDWARE_RESULTS.md](HARDWARE_RESULTS.md).

Latest ToF diagnostic result (2026-10-31): **HAL attempt 20 on the identified NUCLEO-F103RB/COM11 and new
breakout fails short SPI readback, `sdk=-1`.** Timer plausibility and wraparound
pass; they do not establish absolute accuracy. Two 17-byte transfers complete
at the MCU with all-FF captured response previews. GPIO/EEPROM/LTC-accuracy
tests were not reached. The user confirmed supply/pull-up/cover/fresh-power
readiness. The supplied CAD has a [header-to-module map](TOF_BREAKOUT_PINMAP.md);
the manufactured version/support circuit remains independently unverified.
Power-off PB14-to-upper-header-6 and upper-header-2-to-Nucleo-GND continuity
are user-confirmed. Subsequent numeric resistance checks also confirm PB14
to module pin 3 and GNDL pin 5 to GND pin 7. No open MISO path or particular
miswire has been established.
Earlier carrier results do not validate this setup. The H gate is consumed, CS is HIGH and
SPI is shut down; the timer continues until reset. No normal ranging started.
The saved attempt-14 text reports `sdk=0`, but its historical physical-board
association remains unverified. Check 15 identified the then-connected board;
it does not establish the connection state when that earlier text was captured.
Independent scope timing, supply ripple/sequencing and distance readings remain
pending. The 60 native tests run on the PC and do not verify connected hardware.
User-reported bench conditions are not independent electrical or optical
measurements.
The entries below retain the sequence of earlier tests; their pending states
describe that point in time. The latest static CS check is at the end.

## Carrier-move pause before check 19

The user had reported disconnecting the sensor to move it onto a breakout
board. Device commands were stopped during that move; COM11 and ST-LINK were
absent at the connection check. The HSE diagnostic's GPIO-only L/U exchange
and incomplete period check preceded that disconnect. Those observations
remain history, not evidence that the new breakout is operational.

## First controlled HAL diagnostic

The user reported correct sensor supply inputs and a safety cover in place.
The agent did not independently measure the sensor supply, ripple, sequencing,
or optical attenuation of that cover. Normal distance ranging was not started.

- Board: NUCLEO-F103RB, ST-LINK `0671FF495786534867181650`.
- Diagnostic image: `build/TofHal/tof_hal_verify.elf`.
- Flashed ELF SHA-256: `83e821cf0fffc291913ebce4720e891eae5f344206fcba305208f4b98b1b69ab`.
- STM32CubeProgrammer 2.23.0 programmed the image over SWD, verified the
  download, and reset the MCU. Its 3.24-3.25 V reading is the MCU target
  voltage, not a measurement of the ToF module's required 5 V supply.
- Serial capture: COM11, 115200 8N1, DTR/RTS false, reader opened before reset.
- Full terminal output: [2026-10-30-tof-hal-01.log](Evidence/2026-10-30-tof-hal-01.log).

| Upstream HAL test | Actual result |
| --- | --- |
| Timer plausibility | PASS |
| Timer wraparound | PASS |
| SPI connection / register readback | FAIL: `read_data[1] = 0`, expected `1` |
| SPI maximum length, GPIO IRQ, EEPROM GPIO mode | Not reached |
| Sensor-referenced LTC accuracy, optional PIT, IRQ callback transfers | Not reached |
| Overall diagnostic | `sdk=-1` |

The SPI test performs two transfers against the upstream test's pattern
register, then checks the returned previous pattern. Its transfer/callback
checks completed, but returned data did not match. This does not establish
that the sensor answered or that the physical SPI signals reached it.

## Read-only MCU inspection after failure

Hot-plug SWD reads, without restarting measurements, found:

| Register/state | Observed value | Meaning |
| --- | --- | --- |
| RCC CFGR | `0x0038040A` | Matches the configured 64 MHz SYSCLK / 32 MHz APB1 clock tree |
| GPIOB CRH | `0xB4B344FF` | PB12 output, PB13/PB15 SPI alternate outputs, PB14 floating input |
| GPIOB CRL | `0x42484444` | PB4 interrupt input with pull-up |
| AFIO MAPR | `0x02000002` | SWD retained, JTAG disabled, I2C remap retained |
| SPI2 CR1 / CR2 / SR | `0x031F / 0 / 0x0002` | Mode-3 /16 configuration retained; SPI disabled after diagnostic shutdown |
| DMA1 channel 4/5 transfer counts | Both `0` | Both configured transfers completed at the MCU; no slave acknowledgment is implied |
| `TofHalVerificationStatus` | `-1` | Confirms serial result |
| `busStatus` / `portFault` / `shutdown` | `0 / 0 / 1` | Bus idle, no latched MCU transport fault, diagnostic port shut down |

The MCU configuration is consistent with the intended port. Physical signal
integrity, carrier continuity, module orientation and sensor-side power are
still possible causes; firmware/transport behavior is not fully excluded by
these register checks. The basic timer passes do not validate absolute LTC
accuracy or optical safety.

## Wiring correction after the first attempt

### Historical, incorrect header wiring

The user subsequently reported the following Arduino-header labels. These
are different from the MCU pins selected by the SPI2 firmware. Pin 2 and pin 4
were initially both reported as D6. The user later corrected the connections
to the firmware pin assignment below, before attempt 02.

| Module pin | Reported header | MCU pin behind that header |
| --- | --- | --- |
| 1 SCK | D4 | PB5 |
| 2 MOSI | PWM/D6 | PB10 |
| 3 MISO | PWM/D5 | PB4 |
| 4 IRQ_n | PWM/D6, initially shared with MOSI | PB10 |
| 15 CS_n | D7 | PA8 |

The firmware uses PB13/PB15/PB14/PB4/PB12 as documented below. The user first
corrected the three SPI wires, then reported fixing IRQ and CS before powering
the boards back on. The passing short SPI readback supports the communication
correction, but does not independently verify every carrier connection.
ST UM1724 revision 17, Tables 12 and 27, confirms the Arduino-to-MCU and
CN10 pin mapping:
https://www.st.com/resource/en/user_manual/um1724-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf

With both MCU and module powered off, verify carrier continuity using the
module's **bottom-view** pin numbering:

| Module pin | MCU pin | Nucleo header connection |
| --- | --- | --- |
| 1 SCK | PB13 | CN10 pin 30 |
| 2 MOSI | PB15 | CN10 pin 26 |
| 3 MISO | PB14 | CN10 pin 28 |
| 4 IRQ_n | PB4 | D5 / CN9 pin 6, also CN10 pin 27 |
| 15 CS_n | PB12 | CN10 pin 16 |

Also verify sensor-side supply/ground connections if signal continuity is
correct: VDD pins 8/13, filtered VDDL pin 6, GND pins 7/9/14 and GNDL pin 5.
Do not infer sensor-side supply from a breadboard rail voltage alone. Preserve
the safety cover and do not proceed to enabled ranging while HAL verification
fails. Record subsequent attempts separately; retain this first-failure log.

## Subsequent attempts

| Attempt and raw UART log | Image / conditions | Observed result |
| --- | --- | --- |
| [02](Evidence/2026-10-30-tof-hal-02.log) | Original 2 MHz image, corrected wiring, MCU-only restart after startup output was missed | Timer tests and short SPI PASS; 400-byte check FAIL (`0xFFFFFF`, expected `0x000100`); `sdk=-1` |
| [03](Evidence/2026-10-30-tof-hal-03.log) | 2 MHz image with bounded SPI trace; sensor not power-cycled | Short/long SPI and GPIO IRQ PASS; EEPROM byte 0 readout FAIL, `sdk=-109` |
| [04](Evidence/2026-10-30-tof-hal-04.log) | Same trace image, trial 50 us EEPROM GPIO delays; sensor not power-cycled | Short/long SPI PASS; GPIO callback status FAIL, `sdk=-1`; EEPROM was not reached |
| [05](Evidence/2026-10-30-tof-hal-05-cold-start.log) | 2 MHz command-gated image; user replied “both restarted” after full-power-cycle instructions; reader opened before sending `H` | Timer tests and short SPI PASS; 400-byte check FAIL at byte 0 (`0xFFFFFF`, expected `0x000100`); `sdk=-1` |

Broadcom's `GpioInterruptTest` explicitly assumes a fresh sensor power-on
state (`ThirdParty/AFBR-S50/Test/argus_hal_test.c`). Restarting only the MCU
does not restore it. Attempts 02-04 are retained as observations, not accepted
full cold-start HAL validation. Attempt 05's power cycle is user-reported,
not independently observed. Its filename records that intended procedure.
The different warm-state results do not establish a fix or a reliable IRQ or
EEPROM interface. The 50 us trial did not reach EEPROM and was reverted to
10 us; it is not a demonstrated solution.

In attempt 05, the trace records the expected transmitted bytes at the DMA
boundary, zero remaining RX/TX counts, successful transfer callbacks and
incorrect received long-frame data. These observations do not prove the
waveforms at the sensor pins; MCU/DMA behavior and electrical causes remain
under investigation. The SDK's factory calibration was not accepted and its
sensor-referenced LTC accuracy test was not reached. Normal distance output
and optical safety remain unverified.

Image SHA-256 for the actual runs:

- 02: `83e821cf0fffc291913ebce4720e891eae5f344206fcba305208f4b98b1b69ab`.
- 03: `28075a5ee014e779fcdc87d46c9b1cf2c349df8550aee54974a72ed7e6195e2b`.
- 04: `7532d1dfc45506eab0d11383f3076403a92f00ce5cadce5ce15c5645ec1129d1`.
- 05: `91d4fa12006f67c081292ee34981144ef234a8377c207a6ec7bab955a843b2c2`.

## Board state after the deferred check (superseded below)

The separate 1 MHz image `build/TofHS/tof_hal_verify.elf` was programmed and
download-verified over SWD, SHA-256
`e884be858a6dffbc89fff9aa0f76fcb830b2681ad0be9382a99ad3ed56c34b57`.
It waits for an uppercase `H` and permits only one HAL run per MCU boot.
No `H` was sent to this image. The user deferred the full power cycle and
comparison; no 1 MHz result is claimed. The image is not the combined
IMU/FLOW application and does not produce normal distance readings.
Read-only hot-plug SWD inspection after deferral found `attempted=0` and
`TofHalVerificationStatus=-7` (`ERROR_NOT_INITIALIZED`), consistent with the
image waiting without having initialized the ToF port or started HAL tests.

Before the next test, fully remove MCU and sensor power, including USB and
any external sensor supply, then restore it using the checked sequencing and
controlled beam containment. An MCU reset is not sufficient. Open the reader
before sending `H`; `Tests/capture_tof_hal.ps1 -StartDiagnostic` does this.
If long transfers still fail, capture CS/SCK/MOSI/MISO at the module pins and
check supply/ground integrity before changing SDK configuration. Do not skip
the failed HAL check to enable ranging. Independent PC8 timing measurement,
carrier supply/sequence evidence, known-distance tests and a combined 30 s
capture are still pending.

## Resumed investigation and restored terminal

The user requested further repair and live terminal output. No further full
sensor power cycle was reported. Two further HAL runs were deliberately used
as warm-state debugging observations, not accepted cold-start validation:

| Attempt and raw UART log | Image | Observed result |
| --- | --- | --- |
| [06](Evidence/2026-10-30-tof-hal-06-warm-1mhz.log) | Previous 1 MHz image, SHA-256 `e884be858a6dffbc89fff9aa0f76fcb830b2681ad0be9382a99ad3ed56c34b57` | Short/long SPI and GPIO IRQ PASS; EEPROM address 0 handshake FAIL with `sdk=-109` |
| [07](Evidence/2026-10-30-tof-hal-07-gpio-trace.log) | 1 MHz image with bounded GPIO-event trace, SHA-256 `4c6498f1d3de4ee2497e87a3e60af11723a2d3d24d1f655c95bc99df554a48e8` | Short SPI PASS; 400-byte data check FAIL (`0x000000`, expected `0x000100`); GPIO/EEPROM tests not reached |

Attempt 07 records zero GPIO captures because it stopped before the EEPROM
test. The GPIO trace is diagnostic instrumentation, not an EEPROM fix. The
warm-state outcomes do not demonstrate that reducing SPI speed resolves the
fault. Raw data integrity and factory calibration remain blocking issues.

The default-disabled Release image was then programmed and download-verified:
`build/Release/ECE_480_Optical_Flow_Prototype.elf`, SHA-256
`0daf658bc779445f97b2dd9faec5ee1ebf1109d260ef73b414fd88fe6b3869e8`.
Disassembly of `TofBackend_Init` confirms it returns `-1000` without calling
the SDK or ToF platform. No normal ranging image was flashed.

A [10.04-second capture](Evidence/2026-10-30-restored-imu-flow-tof-disabled.log)
received 200 IMU `OK`, 200 FLOW `NO_TRACKING`, 100 TOF `DISABLED`, and no
unrecognized lines. IMU and FLOW error counts were zero. FLOW identity read
correctly (`0x49/0x01/0xB6`), but SQUAL/image data were zero: this is not a
successful optical tracking test. The capture verifies serial output and IMU
readings, not working ToF distances or valid optical motion.

A visible PowerShell terminal was opened on COM11 at 115200 8N1 with
`Tests/capture_sensors.ps1 -Seconds 3600 -DisplayHz 2 -Compact`. It logs the
full stream locally in `build/hardware-tests/live-terminal-restored-20261030.log`.
At that point the board ran this combined, ToF-disabled Release application,
not the waiting HAL diagnostic. The user has an oscilloscope and multimeter;
actual sensor-side VDD/VDDL measurements and SPI waveforms are the next check.

The user subsequently reported multimeter readings of 5 V at each module
VDD pin 8, VDD pin 13 and filtered VDDL pin 6, and 3.3 V at IRQ pin 4 with a
10 kohm pull-up. These are reported DC values; ripple and sequencing have not
been measured. After clarifying availability, the user reported access to an
oscilloscope for the next waveform capture.

The task-created live-terminal process was closed to release COM11 and the
1 MHz scope-capable diagnostic was programmed and download-verified, SHA-256
`bb63c279356156b13b32637e8bef438ebfb0f093a141d4b0c8ab8b39fad63ef7`.
After this flash the board waited for `S` (SPI waveform burst) or `H` (full HAL test).
No scope burst had been sent at that point. The burst sends only the upstream test's SPI setup
and channel-mask frames, with no measurement-start or factory EEPROM write.
Its transport status is not a HAL PASS. The current terminal pause is for
this scope capture; normal distance ranging remains unattempted.

## Scope burst 08

After the user reported the scope armed, the host opened COM11 before sending
one `S`. The [raw terminal trace](Evidence/2026-10-30-tof-spi-scope-08.log)
records 1 MHz SPI and four transfers of 2, 3, 400 and 400 bytes. All callbacks
reported transport status 0 and both DMA remaining counts were zero. The
second 400-byte transfer's captured 12-byte RX preview is all zero despite a
nonzero transmitted pattern. The scope command does not validate complete
readback and this transport status is not a HAL pass.

No SDK initialization, measurement-start frame or factory EEPROM write was
issued by this burst. The diagnostic has now consumed its one-attempt gate,
shut down the SPI port and returned to idle; TIM2/PC8 continue running. Normal
IMU/FLOW streaming is paused in this separate image. The user's physical scope
capture is needed to assess clock, chip select and signal levels; no waveform
result or fault cause is inferred from the MCU buffer trace alone.

## Alternate control-line wiring requested by the user

After reporting no visible scope activity, the user requested another wiring
solution. The SPI2 signal pins remain unchanged, and only the control lines
move:

| Module pin | Signal | Latest MCU/header assignment |
| --- | --- | --- |
| 1 | SCK | PB13, CN10 pin 30 |
| 2 | MOSI | PB15, CN10 pin 26 |
| 3 | MISO | PB14, CN10 pin 28 |
| 4 | IRQ_n | PB10, D6 / CN9 pin 7 |
| 15 | CS_n | PA8, D7 / CN9 pin 8 |

All earlier physical test results in this report used PB4 IRQ and PB12 CS.
They are historical evidence, not tests of the new assignment. Existing IMU
I2C1 PB8/PB9, optical-flow SPI1, PB6 optical-flow CS and PC7 reset do not
overlap the selected PA8/PB10 control pins. TIM2 uses its internal timer clock,
not PB10's optional timer-channel pin function.

The platform now routes both normal SPI CS and EEPROM GPIO CS through GPIOA.
IRQ moves to EXTI10 in the shared EXTI15_10 vector. The handler also retains
the PC13 button service; ToF shutdown masks and clears only EXTI10. Native
tests cover CS routing across GPIO banks and preservation of the button's
pending flag and interrupt mask. All 46 native scenarios and all six builds
pass; these are software checks only.

`build/TofHal/tof_hal_verify.elf` (2 MHz) was programmed and download-verified,
SHA-256 `d905c83199b5dc9fd14cabed62b5769a969cb08f61231c2460f0d15339441f35`.
It waits for a command and has not initialized the new ToF pins or started
tests. Remove power from both MCU and sensor before moving the two control
wires, keep the IRQ pull-up connected to module pin 4, and retain the covered
bench setup. A fresh powered run is pending the user's rewiring report.

## Confirmed PB12/PB4 wiring and CS-path isolation

The user confirmed actual module wiring as pin 15 to CN10-16/PB12 and pin 4
to D5/PB4, rather than the D7/D6 proposal above. Firmware was restored to
PB12/PB4, including the dedicated EXTI4 vector. JTAG-disable/SWD-enable was
already present in startup and the port; new native assertions verify its
ordering before PB4 input configuration. EXTI15_10 remains for the PC13 button.

[Attempt 09](Evidence/2026-10-30-tof-hal-09-confirmed-pb12-pb4-warm.log), image
SHA-256 `36e4887878d59191ccec14e1b4c1afaf35de210953e624299f1c275ac6a80358`,
passed the two timer checks and failed short SPI readback (`read_data[1]=0`,
expected `1`; `sdk=-1`). It did not reach the IRQ/EEPROM tests. A fresh sensor
power cycle was not claimed for this debugging run.

The user measured module pin 15 at 3.3 V with PB12 HIGH. A direct programmer
GPIO write was rejected; configuration readback remained unchanged. A GPIO-only
continuity command was therefore added to the separate diagnostic image.
`L` holds SCK HIGH and CS LOW without sending SPI frames or starting the SDK,
and `U` explicitly restores CS HIGH before releasing GPIO mode and shutting
down. The [test-10 UART log](Evidence/2026-10-30-tof-cs-continuity-10.log)
records both steps. Its image SHA-256 was
`02b7bc779b70b53db4bc6f49f25841c271a451c87038edeab0734365e34d52e3`.

| LOW-state evidence | Observed value |
| --- | --- |
| GPIOB CRH | `0x343344FF`: PB12/PB13/PB15 GPIO outputs, PB14 input |
| GPIOB IDR | `0x2FD7`: PB12 sensed LOW, PB13 sensed HIGH |
| GPIOB ODR | `0x2050`: PB12 commanded LOW, PB13 commanded HIGH |
| SPI2 CR1 | `0x031F`: SPI disabled |
| User's module pin-15 meter reading | Approximately 3.2 V, despite the MCU-side LOW |

The readings isolate a CS connection/node-identification problem; they do
not determine whether the jumper, header position, carrier trace or probe
point is responsible. The host sent `U`, received status 0, and MCU readback
returned to CRH `0xB4B344FF`, IDR `0x1FD7`, ODR `0x3050`, CS HIGH, SPI off.
No post-restore module-side reading was claimed.

## Current CS-only replacement map

Only CS is now moved to the printed D7 socket:

| Module pin | Signal | Current Nucleo connection |
| --- | --- | --- |
| 1 | SCK | CN10 pin 30 / PB13 |
| 2 | MOSI | CN10 pin 26 / PB15 |
| 3 | MISO | CN10 pin 28 / PB14 |
| 4 | IRQ_n | D5 / PB4 |
| 15 | CS_n | D7 / PA8 |

The 2 MHz diagnostic was programmed and download-verified, SHA-256
`eee35fcbd2c85d1f0796c2a1a94bf4985d3b883daca113f8dd9618ec5014a5d3`.
It is waiting; no command has been sent on D7/D5. The user was asked to remove
both MCU and sensor power, replace the CS jumper, verify unpowered continuity
from D7 to the actual module pin 15, then restore power with the cover in
place. IRQ and its pull-up stay on module pin 4 / D5. Physical validation of
this replacement is pending.

## D7 CS validation and EEPROM isolation - 2026-10-31 update

The [GPIO-only test 11](Evidence/2026-10-30-tof-cs-d7-continuity-11.log)
commanded PA8/D7 LOW and restored HIGH without a SPI frame or measurement.
The user reported module pin 15 at approximately 0 V and then 3.3 V. MCU GPIOA
readback also changed bit 8 from LOW to HIGH. This verifies the observed CS
path; it does not establish calibration validity or optical safety.

[Attempt 12](Evidence/2026-10-30-tof-hal-12-d7-cs-d5-irq.log), using image
`eee35fcbd2c85d1f0796c2a1a94bf4985d3b883daca113f8dd9618ec5014a5d3`,
passed tests 1-5: timer plausibility, timer wraparound, short SPI, maximum
400-byte SPI and GPIO IRQ. Test 6 failed at EEPROM address `0x00`, `sdk=-109`.
The user had reported powering both boards off for rewiring before the
GPIO-only test; no SPI frames had been sent before this HAL run.

The SPI/GPIO handoff was then changed to preload SCK/MOSI HIGH and take GPIO
control before disabling SPI. On release it enables the idle-high SPI before
returning the pins to alternate-function mode. The updated 2 MHz diagnostic
was flashed and download-verified with SHA-256
`cc176422a57758dfdf56d9b612e7bf949ce5b66c912033d0eb408249a1213c3a`.

Before [attempt 13](Evidence/2026-10-31-tof-hal-13-gpio-handoff-cold.log), the
user explicitly reported fully power-cycling both the Nucleo and sensor using
the checked sequence, with the cover retained. The agent did not independently
observe that sequence. The result was unchanged:

| Upstream HAL test | Attempt 13 result |
| --- | --- |
| 1: timer plausibility | PASS |
| 2: timer wraparound | PASS |
| 3: short SPI connection | PASS |
| 4: maximum 400-byte SPI | PASS |
| 5: GPIO IRQ | PASS |
| 6: EEPROM through GPIO mode | FAIL at address `0x00`, error `-109` |
| 7: sensor-referenced LTC accuracy; 8: optional PIT; 9: callback transfers | Not reached |
| Overall | `sdk=-109` |

The 38-event GPIO trace matches attempt 12, with both recorded MISO samples
LOW. The handoff change has therefore not demonstrated a repair of the
EEPROM handshake. The diagnostic has shut down SPI and consumed its one-test
gate; TIM2/PC8 remain running. Normal IMU/FLOW streaming is paused in this
image. Factory calibration, independent PC8 timing, supply ripple/sequencing
measurements and controlled distance tests remain pending. Host-test passes
do not substitute for those hardware results or certify optical safety.

## Slower EEPROM diagnostic prepared - result pending

After attempt 13, the separate `TofVerifyEepromSlow` diagnostic was built,
programmed and download-verified. It keeps SPI at 2 MHz, uses a 50 us delay
per EEPROM GPIO access, and records up to 192 bytes of MCU input-level data
alongside the GPIO-operation trace. Production retains the 10 us delay.
The diagnostic prints its selected delay. MCU input readback does not replace
module-side signal measurements.

- Image: `build/TofHE/tof_hal_verify.elf`.
- SHA-256: `ce39af2cac8004239c492e027e3e1514c3e2f6b8437844f68a50afaec3bf3dbe`.
- Linker usage: 60816 flash bytes and 7592 RAM bytes, including 4096 bytes reserved for stack.

No `H` command has been sent to this image. It is waiting for the user to
fully power-cycle both MCU and sensor using the checked sequence before
attempt 14. The most recent completed hardware result remains attempt 13,
`sdk=-109`; neither the longer delay nor the added trace is a demonstrated fix.

## Attempt 14: HAL verification passes at 50 us

The user reported both boards restarted before the test, using the checked
power sequence and retaining the cover. The agent did not independently
observe the power sequence. The [complete attempt-14 log](Evidence/2026-10-31-tof-hal-14-eeprom-50us-cold.log)
records SPI at 2 MHz and GPIO delay at 50 us. The flashed image remained
`build/TofHE/tof_hal_verify.elf`, SHA-256
`ce39af2cac8004239c492e027e3e1514c3e2f6b8437844f68a50afaec3bf3dbe`.

| Upstream HAL test | Attempt 14 result |
| --- | --- |
| 1: timer plausibility | PASS |
| 2: timer wraparound | PASS |
| 3: short SPI connection | PASS |
| 4: maximum 400-byte SPI | PASS |
| 5: GPIO IRQ | PASS |
| 6: EEPROM through GPIO mode | PASS; three consistent reads, module 3, device ID 207614 |
| 7: sensor-referenced LTC accuracy | PASS; RCO trim -13, 1000 samples in 105260 us |
| 8: optional PIT | SKIPPED; prototype does not implement PIT |
| 9.1: SPI from SPI callback | PASS |
| 9.2: SPI from GPIO callback | PASS |
| 9.3: SPI from PIT callback | SKIPPED; prototype does not implement PIT |
| Overall | PASS, `sdk=0` |

This is the first complete HAL pass. The longer EEPROM GPIO delay produced
a successful run after attempts 12 and 13 failed at 10 us; a single run does
not establish repeated-start reliability. The passing diagnostic has shut
down SPI and consumed its one-test gate. TIM2 and its PC8 timing output remain
running. No normal ranging image has been flashed, and no distance reading
or optical-safety result is claimed.

The source now promotes the 50 us EEPROM GPIO delay to production and default
diagnostic builds. Rebuilt files have new hashes listed in the software report;
they have not replaced the passing image still loaded on the board. Independent
PC8 timing and sensor-rail ripple/sequencing checks remain pending before ranging.

## Physical-board association caveat - 2026-10-31

After attempt 14 was reported, the user questioned how a physical pass could
be established if the board was not connected to the device, then reported
no square wave at PC8/CN10-2. The latest read of
`HKLM\HARDWARE\DEVICEMAP\SERIALCOMM` lists Bluetooth ports but no COM11.
A present-device inventory request was denied; no elevated inventory was run.
The USB connection check is pending the user's report.

The attempt-14 file remains the original captured text reporting `sdk=0`,
EEPROM module 3/device ID 207614 and the listed HAL results. These contents
are not independently tied to the user's physical board by the present
evidence. They are neither discarded nor treated as proof of the board's
current firmware or operation. No new physical test or flash has occurred
since that capture. Do not assume the diagnostic is currently loaded, the
board is idle, or TIM2/PC8 is running. Establish the connected board's identity
and firmware before repeating hardware verification or enabling ranging.

The 47 native scenarios and seven builds are PC software results; they can
pass without a board attached. They do not resolve the missing waveform or
the capture's physical-board association, and they do not certify optical safety.

## Identity check 15 and GPIO-only timer start - 2026-10-31

Before reconnecting, the user reported the Nucleo was powered separately and
its USB was not attached to this computer. That describes the then-current
connection; it does not establish whether USB was absent during attempt 14.
After the user continued with USB connected here, the following current
identity evidence was recorded in
[board-identity-15.json](Evidence/2026-10-31-tof-board-identity-15.json):

| Evidence | Current observation |
| --- | --- |
| STM32CubeProgrammer ST-LINK enumeration | NUCLEO-F103RB, serial `0671FF495786534867181650` |
| Windows serial port | `\\Device\\USBSER000`, COM11, STLink Virtual COM Port |
| USB interface | VID `0483`, PID `374B`, MI `02`, instance `6&98e155d&0&0002`; parent prefix correlates to the ST-LINK serial |
| MCU UID words | `0669FF32` / `32534130` / `43015533` |
| SWD HOTPLUG flash read | 60816 bytes from `0x08000000` |
| Expected and readback program-binary SHA-256 | `5a094de82ca70a4f58fc67ceb3123e135b7bccdc643eaf45c22db4c1e5a77a0b` |
| Corresponding current ELF | `build/TofHE/tof_hal_verify.elf`, SHA-256 `d41491cca8bc24cd31b60611a97e6fcb13a3576959b5a91d68c6022db360e5e8` |

No flash write or MCU reset was issued. After flushing queued UART input,
fresh `L` then `U` commands received the acknowledgments in
[timer-start-15.log](Evidence/2026-10-31-tof-timer-start-15.log). This GPIO-only
exchange initialized the platform/timer and explicitly restored CS HIGH with
status 0; it did not send SPI frames or start measurements. GPIOC CRH read
`0x44444442`, configuring PC8 as output. A single IDR `0xFAFF` / ODR `0x0080`
snapshot shows PC8 LOW, not waveform timing.

The PC8/CN10-2 scope waveform is awaiting the user's observation. Full HAL
verification has not been rerun on this identified connection, and no ranging
has started. These current observations do not retroactively verify attempt
14's physical-board association or certify optical safety.

## Check 16: PC8 register activity, scope trace still flat

The user reported PC8 still near 0 V and provided a photo of an Agilent
DSO9064A (600 MHz) showing a flat CH1 trace at 500 ms/div and 1 V/div.
The user subsequently confirmed CH1 was set to 50 ohms. After being directed
to select 1 Mohm and reconnect the tip, the user still reported no waveform.
The changed setting and physical probe connection have not been independently
verified.

The [six read-only SWD snapshots](Evidence/2026-10-31-tof-pc8-registers-16.log)
retain GPIOC CRH `0x44444442` and alternate between:

| GPIOC IDR | GPIOC ODR | PC8 input/output state |
| --- | --- | --- |
| `0xFBFF` | `0x0180` | HIGH / HIGH |
| `0xFAFF` | `0x0080` | LOW / LOW |

Thus PC8 changes at the MCU register/input level. These sparse SWD snapshots
do not independently establish edge spacing, the physical header waveform
or absolute timer accuracy. TIM2 readback had CR1 `0x1`, DIER `0x1`, SR
`0x1E`, CNT `0x3F1B`, PSC `0x4FF` and ARR `0xC34F`, consistent with the
configured enabled counter and its 1279/49999 prescaler/reload values.

The next single physical check is to use CH1 at 1 Mohm, DC coupling and
1 V/div to measure the Nucleo's labeled 3V3 rail against common GND. This
checks the probe/channel path using a known steady voltage; its result is
pending. A subsequent read still showed COM11 present and TIM2 enabled,
with CNT `0x406B`, PSC `0x4FF` and ARR `0xC34F`. No reset, flash, full HAL
rerun or ranging was performed. Independent scope timing remains pending,
and attempt 14's historical physical-board association is unchanged.

## PC8 square wave visible - full period pending

The user subsequently reported, "I got a square now from cn10 p2."
The scope waveform is therefore user-reported visible at PC8/CN10-2; no exact
period has been reported. The requested next reading is rising edge to the
next rising edge: expected full period 2.000 s, or four divisions at 500 ms/div.

The scope's final settings were not independently observed, so no particular
setting change is established as the cause of the recovered waveform. No
3.3 V rail-test result was reported. No reset, flash, full HAL rerun or ranging
was performed. Independent timer accuracy and attempt 14's historical
physical-board association remain pending.

## PC8 period report: 1.95 s, timer accuracy not accepted

The user initially reported a 1.96 s period and 1.8 s average. After being
asked to clear measurement history and collect five fresh cycles with Current
and Mean values, the user replied "1.95s" without a fresh mean. That reading
is about 2.5% shorter than the nominal 2.000 s full period. The inconsistent
earlier average and missing fresh mean prevent treating this as a completed
independent accuracy check; timer accuracy has not been accepted.

`main.c` currently selects HSI divided by two with PLL multiplication by 16
for nominal 64 MHz. RC-clock error is a hypothesis, not an established cause.
The PC's 47 native scenarios remain software passes using the nominal clock;
they do not measure physical oscillator accuracy.

Before changing the clock source, the next single scope check is PD0/OSC_IN
at CN7 pin 29 for an 8 MHz input (125 ns period), using a 10x probe, 1 Mohm
input, DC coupling and about 50 ns/div. The pin and clock-routing reference is
[ST UM1724, page 25 and Table 27 on page 57](https://www.st.com/resource/en/user_manual/um1724-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf).
No clock-source edit, MCU reset, flash, full HAL rerun or ranging has occurred.

## External reference not observed; bench awaits reconnection

The user reported no 8 MHz waveform at CN7 pin 29 / PD0 OSC_IN. This does
not establish whether the external reference is absent or the probe/setup
missed it. No HSE clock-source change was made.

The user then asked whether the board could be unplugged. The instruction
was to lift the probe and disconnect both the Nucleo USB and separate sensor
power using the checked sequence, retaining the cover and wiring. Actual
power-off has not been confirmed. Further bench checks await reconnection;
no reset, flash, full HAL rerun or normal ranging has occurred.

## Check 17: external-clock readiness observed without SYSCLK change

The same NUCLEO-F103RB/ST-LINK serial `0671FF495786534867181650` and COM11
were confirmed for this run. The HSI diagnostic was programmed and
download-verified in the [flash log](Evidence/2026-10-31-tof-clock-probe-17-flash.log).
Its ELF SHA-256 is `5b37275a669d062060d857ff0dd7ed46a3c1b6b603d3ea1b455457fb2012c771`.
A copy with that hash is archived at
`build/hardware-tests/2026-10-31-hsi-diagnostic-before-hse-17.elf`.

The [fresh CLOCK capture](Evidence/2026-10-31-tof-clock-probe-17.log) and
[companion metadata](Evidence/2026-10-31-tof-clock-probe-17.log.metadata.json)
record command `E`, queued-input discard, matching current COM11 registry
association, and completed status 0. The captured snapshot is RCC CR
`0x03075C83` (HSE ready with bypass enabled), CFGR `0x0038040A` (HSI-derived
system clock unchanged). Post-cleanup readback is CR `0x03005C83`, CFGR
`0x0038040A`, restoring the original HSE control state.

This confirms the readiness flag during the bounded probe. It does not
measure the external input frequency, establish LTC accuracy, or rerun HAL
verification. The probe did not initialize the ToF platform, lifetime counter,
SPI or SDK and did not start ranging. Its one-command gate is consumed.

An HSE-bypass/PLL8 candidate with clock-security fail-stop handling is now
being prepared. It has not been flashed or physically tested. PC8 timing
must be measured on the candidate before accepting its time base; supply
ripple/sequencing, current full HAL verification and distance tests remain
pending. Attempt 14's historical physical-board association is unchanged.

## Check 18: HSE-bypass diagnostic programmed; PC8 remeasurement pending

The HSE-bypass/PLL8 diagnostic was programmed and download-verified in the
[check-18 flash log](Evidence/2026-10-31-tof-hse-clock-18-flash.log). Its ELF is
`build/TofHE/tof_hal_verify.elf`, SHA-256
`8d409ab2c6b826867a11ebe71b43896e585d64e0168291e7e1628972e16cc649`.
Post-boot SWD readback was RCC CR `0x030F5C83`, CFGR `0x0019040A`, confirming
HSE bypass, PLL x8 and CSS enabled with the configured nominal 64 MHz SYSCLK /
32 MHz APB1 tree. These registers do not independently measure clock frequency.

The [fresh GPIO-only L/U transcript](Evidence/2026-10-31-tof-hse-timer-start-18.log)
acknowledges timer initialization and CS HIGH restoration with status 0.
It sent no SPI frames and started no measurement. The boot's command gate is
consumed and the timer continues after port shutdown. The requested physical
check is to clear the scope measurement history, collect five PC8 cycles and
report Current and Mean full periods. No new period has yet been reported.
Full HAL verification has not been rerun on HSE; no normal ranging image has
been flashed.

The firmware expects the powered ST-LINK's nominal 8 MHz MCO. Keep ST-LINK
powered. Startup HAL clock errors halt; HSI remains enabled as a hardware
backup but is not an accepted ranging time base. Clock-security NMI latches
a sticky ToF timer fault, clears the pending flag and halts permanently without
SDK calls or callbacks. Strict source/readiness/CSS guards also precede ToF
initialization resets and transfers. Host checks exercise these guards at
nominal software clock values; physical clock-loss fault injection has not
been performed.

The earlier E probe remains readiness evidence only. Its in-use guard refuses
active HSE/CSS, so it is not a presence test to repeat on this current image.
Independent PC8 timing, supply checks, a current full HAL run and distance
tests remain pending. Attempt 14's historical physical-board association is
unchanged.

## Check 19: new breakout wiring confirmed; fresh diagnostic boot waiting

The user explicitly requested flashing and testing after the carrier change.
The reconnected NUCLEO-F103RB/COM11 and ST-LINK serial
`0671FF495786534867181650` were identified. The same HSE diagnostic, ELF
SHA-256 `8d409ab2c6b826867a11ebe71b43896e585d64e0168291e7e1628972e16cc649`,
was programmed and download-verified in the
[check-19 flash log](Evidence/2026-10-31-tof-breakout-19-flash.log).
A serial reader opened before flashing captured the complete fresh
[boot banner](Evidence/2026-10-31-tof-breakout-19-boot.log).

The user confirms module 1 to PB13/CN10-30, 2 to PB15/CN10-26, 3 to
PB14/CN10-28, 4 to PB4/D5 and 15 to PA8/D7. The breakout model, support
components and actual power integration have not been independently verified.
The outstanding single readiness confirmation covers the same checked 5 V
supply arrangement, IRQ pull-up to 3.3 V, cover and a fresh sensor power start
after rewiring. Earlier hardware results must not be assumed to validate
this new setup.

No UART command has been sent after this flash; the diagnostic is waiting
with its gate unused. ToF platform/timer/SPI/SDK initialization and ranging
have not run in this boot. No H test has been attempted on the new breakout.

## Attempt 20: new-breakout HSE HAL run fails short SPI

The user confirmed the same checked 5 V supply arrangement, IRQ pull-up to
3.3 V, cover and a fresh sensor power start after rewiring. The identified
NUCLEO-F103RB/ST-LINK serial `0671FF495786534867181650` and COM11 still used
the check-19 HSE diagnostic, ELF SHA-256
`8d409ab2c6b826867a11ebe71b43896e585d64e0168291e7e1628972e16cc649`.
The [complete fresh H capture](Evidence/2026-10-31-tof-hal-20-new-breakout-hse.log)
and [metadata](Evidence/2026-10-31-tof-hal-20-new-breakout-hse.log.metadata.json)
record input-buffer flushing, command H and completed result `-1`.

| Upstream HAL test | Attempt 20 result |
| --- | --- |
| 1: timer plausibility | PASS |
| 2: timer wraparound | PASS |
| 3: short SPI connection | FAIL; byte 1 is 255, expected 1 |
| 4-9: long SPI, GPIO IRQ, EEPROM, sensor-referenced LTC accuracy and callbacks | Not reached |
| Overall | `sdk=-1` |

Both 17-byte SPI frames report DMA completion status 0 and remaining counts
0/0; each bounded 12-byte response preview is `FFFFFFFFFFFFFFFFFFFFFFFF`.
This shows completed MCU transport, not a sensor acknowledgment or a proved
fault cause. There were no GPIO captures. Basic timer passes do not validate
absolute clock accuracy.

The port was shut down, leaving CS HIGH and SPI off. The boot's H gate is
consumed; the timer continues until reset. No normal SDK ranging was started.
The breakout model/product link or labels are now requested to establish its
actual power arrangement and pinout. Its support circuit is independently
unverified; no further hardware command has been issued after this result.

## Check 21: CAD header correspondence and power-off continuity

The supplied CAD screenshots were compared against DS103 page 5 and its
rendered bottom-view pin drawing. The [reviewed pin map](TOF_BREAKOUT_PINMAP.md)
records the upper-header and JP1 nets. Header numbers differ from module
numbers: upper pin 6 is MISO/module pin 3; SCK is upper 8, MOSI upper 7,
IRQ upper 5 and CS JP1-7. The CAD top view's vertical reflection relative to
the datasheet bottom view is valid opposite-side geometry, not evidence of
a mirrored footprint fault. The views contain v2/v3 names and are not photos
of the assembled board; the manufactured version remains unverified.

With power off, the user confirmed continuity from CN10-28/PB14 to upper-header
pin 6. This verifies the jumper/header path, not the sensor's module-pin-3
contact. The single pending check is upper-header pin 2/GND to Nucleo GND.
No specific wiring fault is established yet.

The supplied views show no visible bead or capacitors; they could be external.
GNDL (`N$5`) and GND (`N$7`) are separate CAD net names, while the datasheet
requires their PCB connection. Support-component presence/placement and that
ground connection remain unverified. No further hardware command, clock/source
change or ranging followed attempt 20.

## Checks 23-24: diagnostic restored and static CS verified - 2026-11-03

The same ST-LINK `0671FF495786534867181650` and COM11 were identified. The
known diagnostic, ELF SHA-256
`8d409ab2c6b826867a11ebe71b43896e585d64e0168291e7e1628972e16cc649`,
was [programmed and download-verified](Evidence/2026-11-03-tof-diagnostic-23-flash.log).
The [boot log](Evidence/2026-11-03-tof-diagnostic-23-boot.log) contains queued
IMU/FLOW lines followed by the actual fresh diagnostic banner. Those leading
lines do not establish combined streaming after the flash.

The user confirmed the current 5 V supply, cover and unchanged five signal
connections. The [GPIO-only L/U transcript](Evidence/2026-11-03-tof-cs-24.log)
acknowledges CS LOW and its restoration HIGH, status 0. At the actual module
pin 15, the user measured about 4 mV, slowly drifting, while LOW and 3.3 V
after HIGH restoration. This verifies static CS control on the new breakout;
it does not verify dynamic SPI timing or sensor acknowledgment. No H/S command,
full HAL run or ranging was started.

The user also previously confirmed upper-header pin 2/GND to Nucleo GND
continuity, module pin 8 VDD at 5 V, all power connections at 5 V and proper
capacitors present. Those are user reports, not an independent assembly or
layout inspection. GNDL/module pin 5 to GND is still unverified.

The pending single check is power-off continuity from CN10-28/PB14 to the
actual module-pin-3 solder joint, with both boards left off afterward.
Earlier PB14-to-header-6 continuity does not establish that module contact.
Power-off completion and the new continuity result have not yet been reported.
No firmware source or clock configuration changed.

## Numeric continuity correction and ground join - 2026-11-03

Both boards were user-confirmed powered off for these checks. Initial audible
checks reported no beep from PB14 to actual module pin 3 and from breakout
MISO to that pin, prompting an initial open-path suspicion. Numeric readings
corrected that interpretation:

| User-measured path | Resistance | Result |
| --- | --- | --- |
| Actual sensor-pin-3 solder joint to breadboard ToF pin 3 | 0.08 ohm | Continuity passes |
| Actual sensor-pin-3 solder joint to CN10-28/PB14 | 0.18 ohm | Continuity passes |
| Actual module GNDL pin 5 to module GND pin 7 | 0 ohm | Required ground join passes |

No repair was performed; an open MISO trace is not a finding. IRQ/module pin
4 was accidentally unplugged during the checks. Return to D5/PB4 with the
10 kohm pull-up to 3.3 V was advised; the physical reconnection has not been
independently verified. The user was asked to restore both supplies using the
checked sequence, retain the cover and report readiness for one fresh H run.
Power restoration is pending; no HAL run or ranging has occurred today.

## Attempt 25: fresh-power HAL still fails SPI; S capture waiting

After the power-off resistance checks, the user reported both boards ready
using the checked supply sequence with the cover retained. One H command
produced the [fresh-power HAL log](Evidence/2026-11-03-tof-hal-25-fresh-power.log)
and [metadata](Evidence/2026-11-03-tof-hal-25-fresh-power.log.metadata.json).
Timer plausibility (1) and wraparound (2) pass. Short SPI (3) fails with
`read_data[1]=255`, expected 1; overall `sdk=-1`. Both 17-byte frames complete
with DMA status 0 and remaining counts 0/0, but each captured 12-byte RX
preview is all `FF`. No GPIO capture occurs; IRQ, EEPROM and sensor-referenced
LTC accuracy are not reached. Basic timer passes do not establish absolute
clock accuracy. No normal ranging was started.

The MCU alone was then reset to return to the waiting diagnostic, recorded
in [the S-setup boot log](Evidence/2026-11-03-tof-spi-26-reset-ready.log).
This is not a full sensor power cycle or a new HAL result. No S command has
been sent. The user was asked to arm CH1 at actual module pin 1/SCK with
common ground, 1 Mohm input, DC coupling, matching probe setting, 1 V/div,
1 us/div and a single falling-edge trigger near 1.5 V. The scope-armed reply
is pending before a SPI-only burst. The numeric continuity passes above
remain valid observations; no repair or source/clock change occurred.

## Check 27: GPIO-only pin-HIGH hold active

The user chose a static HIGH meter check instead of the pending S capture;
no S command was sent. Diagnostic-only command P was added, and
`build/TofHE/tof_hal_verify.elf`, SHA-256
`87871b7a314f2896381c35c3e19abb1083358e0033c648a7d44d8d1a97b442c7`,
was [programmed and download-verified](Evidence/2026-11-03-tof-pin-high-27-flash.log)
on the same identified ST-LINK/COM11. This reset the MCU only, not sensor power.
The [fresh banner and P acknowledgment](Evidence/2026-11-03-tof-pin-high-27.log)
record GPIO-only operation without SPI frames or a measurement.

P captures GPIO control and explicitly holds SCK, MOSI and CS HIGH while MISO
and IRQ remain inputs. The hold is active until U releases GPIO mode and shuts
down the port; the one-attempt gate prevents starting another diagnostic.
The user measured actual module pins 1/SCK, 2/MOSI and 4/IRQ at 3.3 V and
reported pin 3/MISO was not at 3.3 V. Its exact voltage is the pending question.
MISO is not driven by the MCU in this check; a non-HIGH idle reading does not
establish a fault or an SPI pass. No full HAL or normal ranging run followed
this firmware change.

## Checks 28-29: waiting GPIO state, isolated CS and commanded HIGH

After check 27, U acknowledged release and an MCU-only reset produced the
[waiting boot banner](Evidence/2026-11-03-tof-spi-28-reset-ready.log). GPIOA
CRH `0x88844444`, IDR `0xDCFC`, ODR `0xA000` showed PA8 as floating input,
sensed LOW, in that waiting state. No S burst was sent. The user reported
MISO at about 5 mV while CS was HIGH, which is not an SPI response test.

The user then measured module CS near 0 V, actual module pin 8 VDD to actual
pin 7 GND at 5 V, and CS still near 0 V after lifting all scope-probe tips.
With both boards off, the user disconnected only the CS jumper at the carrier,
restored power and measured the isolated module CS near 0 V. That node was
outside MCU output control; its voltage remains unexplained. These observations
do not establish a software cause or a failed module.

The new diagnostic was [programmed and download-verified](Evidence/2026-11-03-tof-cs-audit-29-flash.log)
on the same ST-LINK/COM11, ELF SHA-256
`10a1390df8d81afce54d63509ba28332f68b7af978ad322b62a03b6fe2b2d55d`.
The [fresh banner and P acknowledgment](Evidence/2026-11-03-tof-cs-audit-29.log)
show that GPIO waits for a command before the explicit HIGH hold. The
[GPIO readback](Evidence/2026-11-03-tof-cs-audit-29-gpio.log) is GPIOA CRL
`0xB4B44A44`, CRH `0x88844443`, IDR `0xDDFC`, ODR `0xA100`: PA8 is now
a 50 MHz push-pull output, commanded and sensed HIGH. The disconnected
carrier CS cannot be assessed from that MCU-level result.

The current requested action is both supplies OFF, reconnect module CS pin 15
to D7/PA8, restore the checked power sequence with the cover retained, then
report readiness. Power cycling clears the P hold; P must be sent again
afterward. No S/H command, SDK initialization or ranging followed this flash.
Production laser/timer behavior is unchanged.

## Check 30: CS reconnected and module HIGH confirmed

The user confirmed CS reconnected and both boards powered after the requested
power-off rewiring and checked restoration. P was sent once, without another
MCU reset, and [acknowledged](Evidence/2026-11-03-tof-cs-reconnected-30.log).
The user measured actual module pin 15 to common GND at 3.3 V. CS is connected
and P remains in its HIGH hold. No S has been sent. The pending step is the
scope-armed reply for CH1 on actual module pin 1/SCK, 1 Mohm, DC coupling,
1 V/div, 1 us/div, matching probe attenuation and a single falling-edge trigger
near 1.5 V. No new HAL or ranging result is claimed.

## Checks 31-32: hold reapplied and first S burst completed

While connecting the scope, the user reported CS no longer at 3.3 V.
[Read-only state inspection](Evidence/2026-11-03-tof-scope-31-state.log) found
PA8 floating input, GPIOA CRH `0x88844444`, IDR `0xDC7C`, ODR `0xA000`.
The attempted/csContinuity/pinHighHold flags at `0x200008C0` were all zero.
The previous hold had cleared into reset-like state; no agent-issued reset
occurred between checks 30 and 31, and the cause is not established.
P was [reapplied without reset](Evidence/2026-11-03-tof-scope-31-rehold.log).
[GPIO readback](Evidence/2026-11-03-tof-scope-31-gpio.log), CRH `0x88844443`,
IDR `0xDD7C`, ODR `0xA100`, confirmed MCU PA8 commanded and sensed HIGH.

After the user re-armed without a reset, one S command ran directly from P.
The [raw S capture](Evidence/2026-11-03-tof-spi-32-scope.log) and
[metadata](Evidence/2026-11-03-tof-spi-32-scope.log.metadata.json) record four
DMA frames of 2, 3, 400 and 400 bytes, each status 0 with remaining counts
0/0. The 2/3-byte responses are `FFFF`/`FFFFFF`; each 400-byte frame's bounded
12-byte preview is all `FF`. GPIO capture count is 1 with three events,
trace `101211` and levels `1F1F1F`. Overall `transport=0` establishes MCU
completion only, not a HAL or communication pass.

The physical SCK capture is pending: the user was asked whether it swings
approximately 0-3.3 V with 500 ns period (2 MHz). No physical clock verification
is claimed. S released the HIGH hold and shut down the port, CS HIGH/SPI off;
TIM2 continues until reset and the diagnostic gates are consumed. No full HAL,
SDK ranging initialization or measurement followed H25.
