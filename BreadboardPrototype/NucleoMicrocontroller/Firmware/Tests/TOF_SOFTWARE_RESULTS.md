# ToF software verification - 2026-10-30

The initial report below records software integration before hardware testing.
No image had been flashed at that point. Later diagnostic flashes and actual
results are recorded separately in [TOF_HARDWARE_RESULTS.md](TOF_HARDWARE_RESULTS.md).
Normal distance ranging and optical-safety verification remain unperformed.
The latest software update is recorded at the end of this report. The saved
attempt-14 text reports full HAL success, but its historical physical-board
association is unverified. Attempt 20 runs HAL on the identified HSE setup and
new breakout but fails short SPI readback, `sdk=-1`; later tests are not reached.
The earlier 60-scenario/seven-build results remain historical PC software
passes. The latest P-to-S change has eleven targeted diagnostic passes and
one rebuilt diagnostic image, recorded below; no fresh full-suite pass is
claimed. Independent scope timing remains pending.

## Checks that passed

- 42 native scenarios with MSVC `/W4 /WX`: 8 application/UART, 8 MPU6050,
  9 PAW3902, 8 ToF service/lifetime-counter/allocator, 1 three-sensor application,
  and 8 hardware-port scenarios. The final added scenario rejects a changed
  RCC clock configuration even when SystemCoreClock has not been updated.
- Native port checks compile the actual `TofPlatform.c` and `TofClock.c` against
  fake MCU registers. They exercise cleanup before callback reentry, shared
  TX/RX buffers, TX-only RX draining, duplicate completion, abort, DMA failure,
  lost completion, stuck BSY, invalid/stalled clocks and nested IRQ masks.
  Only 64-bit-host pointer-to-32-bit-register cast diagnostics are suppressed
  for this fake-register build. This is not an actual DMA or electrical test.
- ToF tests reject initialization/EEPROM warnings and retained invalid ranges;
  exercise signed fixed-point limits, 300 ms freshness/timeouts, millisecond
  and lifetime-counter rollover, 10 Hz scheduling and SDK power-limit deferral;
  and verify no reinitialization after a latched safety fault.
- Three-sensor tests retain 20 Hz IMU/FLOW and 10 Hz TOF, check maximum SDK
  numeric field sizes, and retain working IMU/FLOW output after ToF inhibition.
- 3 Python log-analysis tests passed, including stale/invalid numeric rejection,
  mixed-stream compatibility and uptime rollover. PowerShell parsing and the
  formatted TOF display check also passed.
- All 36 vendored upstream files matched their SHA-256 manifest. `.gitattributes`
  preserves their bytes across Windows checkouts.
- Default-disabled Release `TofBackend_Init` was inspected in the ARM executable:
  it returns -1000 without a call to SDK or platform initialization.
- CMake builds passed for default-disabled Debug/Release, enabled Debug/Release,
  and the separate upstream HAL-verification image. HAL verification was built,
  not executed against a sensor. The final preset paths build without the
  earlier Windows long-object-path warnings.

## Memory and image identity

GNU Arm Embedded 14.3.1, CMake 4.4.0, Ninja 1.13.2. Flash capacity is 131072
bytes and RAM capacity is 20480 bytes. RAM below includes linker reservations
of 4096 bytes stack and 512 bytes heap, in addition to static application/SDK
storage. The bounded SDK handle pool is 4608 bytes; it is separate from stack.
Flash accounting excludes NOLOAD BSS/heap/stack sections.

| Preset | Ranging | Flash, bytes | Reserved RAM, bytes |
| --- | --- | ---: | ---: |
| Debug | Disabled | 32520 | 6440 |
| Release | Disabled | 19312 | 6440 |
| TofDebug | Enabled | 97356 | 11984 |
| TofRelease | Enabled | 82640 | 11992 |
| TofVerify | HAL test only | 57384 | 6288 |

The enabled Release image retains 48432 bytes of flash and 8488 bytes of RAM beyond
the linked sections/reservations. Reserved stack space is not a measured
worst-case stack high-water mark for the opaque vendor library.

At the UART field-width bounds, representative maximum valid IMU/FLOW/TOF lines
are 187/212/138 bytes, including CRLF. This gives a 537-byte combined message
within the 768-byte buffer and 9360 bytes/s at the 20/20/10 Hz schedules, below
the 11520 bytes/s wire capacity of 115200 baud 8N1. Busy transmissions are still
skipped rather than overwriting the owned buffer. Physical reception remains
part of the pending combined 30-second test.

ELF SHA-256 checksums (local build artifacts, not flashed images):

- `build/Debug/ECE_480_Optical_Flow_Prototype.elf`: `f55933aec65020ec371497dc761529e879c2704a562f4a8c3b8468c67237bae1`
- `build/Release/ECE_480_Optical_Flow_Prototype.elf`: `0daf658bc779445f97b2dd9faec5ee1ebf1109d260ef73b414fd88fe6b3869e8`
- `build/TofDebug/ECE_480_Optical_Flow_Prototype.elf`: `899586b410125fff1bcad0a9a61dcdb9885664228a022531340ac1e2d4eb3271`
- `build/TofRel/ECE_480_Optical_Flow_Prototype.elf`: `8b21d44541d9a6da91a31f8cd2ea0ecd3f912fded2755ba20f7754ad0fe730c5`
- `build/TofHal/tof_hal_verify.elf`: `83e821cf0fffc291913ebce4720e891eae5f344206fcba305208f4b98b1b69ab`

Commands: `./Tests/run_app_tests.ps1`,
`py -3 -m unittest discover -s Tests -p test_tof_log.py -v`, and the CMake
configure/build presets documented in the bring-up guide. Logs and the
machine-readable memory/checksum report are local ignored build artifacts.

## Updates after diagnostic bring-up

The HAL image now waits for one explicit terminal `H`, then runs once and
shuts down the port. Three additional native scenarios verify no automatic
start, success, SDK/platform failures, shutdown before trace output, and no
retry after a completed or failed run. The full 45-scenario native suite
passed. The new capture script preserves raw HAL text and sends `H` only
when explicitly requested with `-StartDiagnostic`. This is independent of
normal sensor telemetry capture.

The diagnostic-only trace keeps the last 12 SPI transfers with at most 12 TX
and 12 RX bytes each. It adds no trace storage or print calls to normal builds.
`TofVerifySlow` selects 1 MHz only for its separate HAL image; production
remains at 2 MHz. The trial 50 us EEPROM GPIO delay was reverted to 10 us
because the trial never reached EEPROM.

All six final builds pass, with usage taken from their linker output/maps:

| Preset | Flash bytes | RAM bytes, including 4096-byte stack reservation |
| --- | ---: | ---: |
| Debug | 32520 | 6440 |
| Release | 19312 | 6440 |
| TofDebug | 97368 | 11984 |
| TofRelease | 82640 | 11992 |
| TofVerify | 58632 | 6784 |
| TofVerifySlow | 58632 | 6784 |

Final ELF hashes (the hardware report identifies the separately flashed image):

- Debug: `4d12600b05709dc317c9bc126943aca7237262e1a61c14d0630e7392950eac29`.
- Release: `0daf658bc779445f97b2dd9faec5ee1ebf1109d260ef73b414fd88fe6b3869e8`.
- TofDebug: `f48feef4a91391be7d631f3172c7562b738f91e703973b7cced46f52a3094e76`.
- TofRelease: `8b21d44541d9a6da91a31f8cd2ea0ecd3f912fded2755ba20f7754ad0fe730c5`.
- TofVerify: `79a822435c743b70cdd2be93fb328e8395fcf7601d496324aed674061976684a`.
- TofVerifySlow: `e884be858a6dffbc89fff9aa0f76fcb830b2681ad0be9382a99ad3ed56c34b57`.

## Scope-diagnostic update

The full native suite now passes 46 scenarios, including a fourth diagnostic
case for the one-shot `S` waveform burst. It checks that only the SPI setup
and channel-mask frame addresses are submitted, that full HAL verification
is not called, that its status remains uninitialized, and that the port shuts
down before trace printing. No normal measurement-start address is submitted.
The `S` command is only in the separate diagnostic image. Capture-script
PowerShell parsing also passes with the explicit `-Mode SPI` option.

Diagnostic instrumentation now includes at most 192 GPIO events and a static
400-byte scope frame. Both diagnostic builds use 59708 bytes of flash and
7384 bytes of RAM including the 4096-byte stack reservation. The two new
diagnostic ELF hashes supersede the corresponding entries above:

- TofVerify: `d61d68db83decdfbbcad8cd655bfcea9fc440f120fd57f200d1595323d5d7669`.
- TofVerifySlow: `bb63c279356156b13b32637e8bef438ebfb0f093a141d4b0c8ab8b39fad63ef7`.

The normal-build sources/behavior were not changed by these diagnostic additions.
Hardware results and user-reported DC measurements remain separate evidence.

## Alternate wiring update

The user's alternate control-line assignment is PA8/D7 CS and PB10/D6 IRQ;
SPI2 stays on PB13/PB15/PB14. Tests verify PA8 CS during DMA, callback cleanup
and EEPROM GPIO access, and EXTI10 acknowledgment/shutdown preserving the
shared EXTI13 button flag and mask. The full 46 native scenarios pass. The
six rebuilt images retain the 4096-byte stack reservation and fit capacity:

| Preset | Flash bytes | RAM bytes |
| --- | ---: | ---: |
| Debug | 32512 | 6440 |
| Release | 19324 | 6440 |
| TofDebug | 97452 | 11984 |
| TofRelease | 82728 | 11992 |
| TofVerify | 59700 | 7384 |
| TofVerifySlow | 59700 | 7384 |

Latest ELF hashes (supersede corresponding earlier entries):

- Debug: `c96b9a23f5fd5a7457688c326a70ef1c52459f021d2b4b0ee6e8b2d639ca64a8`.
- Release: `63f350f05e411ff7ecd8b16416e6c7900999b8df660cdbdbaabadc26d90a898d`.
- TofDebug: `64c9f2367f1725bde77e7bdbc1e912149dd2663b1fe8208f511c50aa479567d5`.
- TofRelease: `b53667def43b7af0e4b6cc8ae233621662601126ee88be829d42940e2cf91ae1`.
- TofVerify: `d905c83199b5dc9fd14cabed62b5769a969cb08f61231c2460f0d15339441f35`.
- TofVerifySlow: `a2f29df3326e8986bc6c17c59be4e434e074bc1fffef25d05ef5b3f315d69b4e`.

Only the separate 2 MHz HAL diagnostic was flashed after this change. No
powered test of the alternate pin assignment is claimed yet.

## CS-path investigation and current D7/D5 map

After the user confirmed PB12/PB4 wiring, the code was first restored to it.
Native assertions verify JTAG release before PB4 input configuration. A new
GPIO-only L/U diagnostic scenario checks SCK HIGH before CS LOW, no SPI or
HAL-test invocation during continuity measurement, explicit HIGH restoration
before release/shutdown, and no second test in the same boot. All 47 native
scenarios pass. Hardware test 10 then found that the module's CS node did not
follow PB12 LOW; that observation is recorded separately in the hardware report.

The current map moves only CS to PA8/D7 and retains PB4/D5 IRQ. Port tests
cover CS access across GPIO banks, JTAG release, and EXTI4/button isolation.
All six current builds pass and reserve 4096 bytes of stack:

| Preset | Flash bytes | RAM bytes |
| --- | ---: | ---: |
| Debug | 32520 | 6440 |
| Release | 19312 | 6440 |
| TofDebug | 97464 | 11984 |
| TofRelease | 82720 | 11992 |
| TofVerify | 60424 | 7400 |
| TofVerifySlow | 60424 | 7400 |

Current ELF hashes supersede previous entries:

- Debug: `5b5ecca93e77a543110099c7b88228e737d47b31a8ad468a3ef3fb12277076f6`.
- Release: `27cf08d152409015eebe52e2cc4c38295b96cdd9bc4f46a45d472d1303a1fd9f`.
- TofDebug: `7e65a2f22c5fc5cd80dfd730130f12c38e36961671ab888091774fd7ced85995`.
- TofRelease: `570406f1b7f4649b9cb960be0bfcbdb24453b894ce2a7f95017e3b623784f0da`.
- TofVerify: `eee35fcbd2c85d1f0796c2a1a94bf4985d3b883daca113f8dd9618ec5014a5d3`.
- TofVerifySlow: `47b69cd9f2ab4b1f96e561b0919bc85850b8231e98db772372312b2295fbc858`.

Only the separate 2 MHz diagnostic was flashed. No powered result on the
current D7/D5 map is claimed. The SDK's 36 vendored files remain unmodified.

## SPI/GPIO handoff update - 2026-10-31

The port now preloads SCK/MOSI HIGH and changes those pins to GPIO outputs
before disabling SPI. Release restores CS and SCK/MOSI HIGH, enables SPI,
then returns the pins to alternate-function mode. Native assertions check
the takeover order and defined idle levels. The full 47 native scenarios
pass after this change. All six builds pass and retain the 4096-byte stack
reservation:

| Preset | Flash bytes | RAM bytes, including stack reservation |
| --- | ---: | ---: |
| Debug | 32520 | 6440 |
| Release | 19312 | 6440 |
| TofDebug | 97496 | 11984 |
| TofRelease | 82752 | 11992 |
| TofVerify | 60456 | 7400 |
| TofVerifySlow | 60456 | 7400 |

These fit the F103RB's 131072-byte flash and 20480-byte RAM capacities. The
largest image leaves 33576 bytes of flash; the largest RAM reservation leaves
8488 bytes. These are linker capacities, not measured runtime stack usage.

Latest ELF hashes supersede corresponding earlier entries:

- Debug: `95d6353d7b3f0949771321df93443f712d586d6b67cfd97546e13845fc99d9ac`.
- Release: `27cf08d152409015eebe52e2cc4c38295b96cdd9bc4f46a45d472d1303a1fd9f`.
- TofDebug: `42ab22f983938e92ccde91dc291ab1ab5c2677476cbe53d85a807c8d7469f129`.
- TofRelease: `d485be91f8b2bc02b6a0f257735a27b989d4c3464127cffc944348790df1c62e`.
- TofVerify: `cc176422a57758dfdf56d9b612e7bf949ce5b66c912033d0eb408249a1213c3a`.
- TofVerifySlow: `74e698bd8e363823b1a431a65170422fb866f600a147f1047a8f5e2186f8bb4e`.

Only the separate 2 MHz diagnostic was flashed. Actual fresh-start attempt 13
still failed the EEPROM handshake; the source change is not a proven hardware
fix. See [the hardware report](TOF_HARDWARE_RESULTS.md) for the recorded result.
Normal ranging and independent timer-accuracy verification remain pending.

## Slower EEPROM diagnostic candidate - 2026-10-31

The new `TofVerifyEepromSlow` preset builds `build/TofHE/tof_hal_verify.elf`
with SPI at 2 MHz and diagnostic EEPROM GPIO delay at 50 us. Production
retains 10 us. The diagnostic prints its delay and keeps a bounded 192-byte
trace of MCU input levels corresponding to GPIO operations, in addition to
the operation trace. Input-level trace is MCU readback, not an independent
measurement at the module.

After these additions, the 22-scenario `run_tof_tests.ps1` subset passed.
The new diagnostic preset built successfully at 60816 flash bytes and 7592
RAM bytes, including the 4096-byte stack reservation. Its ELF SHA-256 is
`ce39af2cac8004239c492e027e3e1514c3e2f6b8437844f68a50afaec3bf3dbe`.
Programming and download verification passed; its first hardware test is pending.

The earlier full 47-scenario result applies to the source before this
candidate's trace/delay additions; the current source has the 22-scenario
ToF subset pass. All seven presets subsequently built successfully from the
current source, retaining the 4096-byte stack reservation:

| Preset | Flash bytes | RAM bytes, including stack reservation |
| --- | ---: | ---: |
| Debug | 32520 | 6440 |
| Release | 19312 | 6440 |
| TofDebug | 97512 | 11984 |
| TofRelease | 82752 | 11992 |
| TofVerify | 60816 | 7592 |
| TofVerifySlow | 60816 | 7592 |
| TofVerifyEepromSlow | 60816 | 7592 |

All fit the 131072-byte flash and 20480-byte RAM capacities. Current ELF hashes:

- Debug: `37850fcd5ebe2326205681961073cf802cafbc389c2727e97cf6802ccd21519d`.
- Release: `27cf08d152409015eebe52e2cc4c38295b96cdd9bc4f46a45d472d1303a1fd9f`.
- TofDebug: `ecb9627404266eca1e714f0a96e8e464da288f43f8c759401f1a277d6fcc6552`.
- TofRelease: `d485be91f8b2bc02b6a0f257735a27b989d4c3464127cffc944348790df1c62e`.
- TofVerify: `2ee6516a8cc9315c0be49a5eb9e75456af8677bada303633b43d197d01c9b31c`.
- TofVerifySlow: `7741ec5f2f86627846ff4e9b11238f768fc0ce01a309194186e418d2f517972d`.
- TofVerifyEepromSlow: `ce39af2cac8004239c492e027e3e1514c3e2f6b8437844f68a50afaec3bf3dbe`.

The last completed hardware test remains attempt 13 with EEPROM `sdk=-109`;
no ranging or optical-safety pass is inferred.

## Production EEPROM delay promoted to 50 us - 2026-10-31

After hardware attempt 14 passed full HAL verification, the 50 us EEPROM GPIO
delay was promoted to production and the default diagnostic configuration.
`TofVerify` explicitly selects 50 us; `TofVerifyEepromSlow` retains its explicit
50 us setting. A native port assertion now checks the production minimum
settling delay. This change preserves the SDK's EEPROM protocol, calibration
validation, laser defaults and lifetime-counter behavior.
The full 47-scenario native suite passed after the promotion, including the
new settling-delay assertion. All 36 vendored SDK hashes matched, and
`git diff --check` passed.

All seven presets configured and built successfully after this source change:

| Preset | Flash bytes | RAM bytes, including 4096-byte stack reservation |
| --- | ---: | ---: |
| Debug | 32520 | 6440 |
| Release | 19312 | 6440 |
| TofDebug | 97512 | 11984 |
| TofRelease | 82752 | 11992 |
| TofVerify | 60816 | 7592 |
| TofVerifySlow | 60816 | 7592 |
| TofVerifyEepromSlow | 60816 | 7592 |

Current rebuilt ELF hashes:

- Debug: `15fb1b4850c7c5bdefa0b35ae6f8f643cdf62318fdcbcef5580aa1a62da69d72`.
- Release: `27cf08d152409015eebe52e2cc4c38295b96cdd9bc4f46a45d472d1303a1fd9f`.
- TofDebug: `3881d05ca19609925603d07bb398de9679f907e3a47edcb980e53dd7f7a75911`.
- TofRelease: `dc22607fd84f7645d51be20118702377994d20b124678df024e377792e619f5a`.
- TofVerify: `74fdbc55a78040ac1b5a2a81b8a4595bbe37eea08597398548e5ccc5a7a3c797`.
- TofVerifySlow: `6957e3b7b831bc921a5ac1efbd760f3f9b459735ded173cfdcc2cdacdf1e340e`.
- TofVerifyEepromSlow: `d41491cca8bc24cd31b60611a97e6fcb13a3576959b5a91d68c6022db360e5e8`.

These rebuilt files have not replaced the passing `ce39af2c...` diagnostic
still loaded on the board. The hardware pass is recorded separately in
[TOF_HARDWARE_RESULTS.md](TOF_HARDWARE_RESULTS.md). Normal ranging, independent
PC8 scope timing and rail ripple/sequencing checks remain pending; software
passes and a HAL pass do not certify optical safety.

## Hardware provenance caveat - 2026-10-31

The full 47 native scenarios, seven builds, SDK hashes and ELF hashes above
remain software results produced on the PC. These checks do not require a
connected board and do not establish that a particular image is currently
loaded or running on the user's hardware.

The saved attempt-14 COM11 text reports HAL success, but the user subsequently
questioned the board connection and observed no square wave at PC8/CN10-2.
COM11 is absent from the latest port enumeration. The capture's physical-board
association and the board's current state are therefore unverified. No new
physical test or flash has occurred since attempt 14. Earlier assertions that
the passing diagnostic remains loaded and that PC8 is running must not be
used as current-state evidence. See the
[hardware provenance caveat](TOF_HARDWARE_RESULTS.md) before powered testing.

## Capture metadata and current identity evidence - 2026-10-31

`capture_tof_hal.ps1` now writes companion capture metadata without modifying
the raw transcript. It records UTC open/command/receive/completion times,
input-buffer discard before a requested H/S command, command and result,
raw-log SHA-256 and Windows registry port associations. The script refuses
to overwrite existing log or metadata files and retains the raw log if
metadata writing fails. Registry associations alone do not authenticate a
physical board. AST parsing and source review passed; no actual H/S run has
yet exercised this enhanced capture path.

Separately, [identity check 15](TOF_HARDWARE_RESULTS.md) correlates the current
ST-LINK serial, COM11 interface and MCU UID and matches the diagnostic's
60816-byte program binary to SWD flash readback. A fresh GPIO-only L/U exchange
is recorded. No flash write, reset, full HAL rerun or ranging was performed.
PC8 waveform confirmation remains pending. This establishes current device
evidence without resolving attempt 14's historical physical-board association.

## Diagnostic external-clock readiness probe - 2026-10-31

`TofClockProbe.c` and command `E` add a bounded HSE-bypass readiness check to
the separate diagnostic. It refuses active or pending HSE system-clock paths,
uses deadlines plus an iteration bound, preserves SYSCLK/PLL configuration,
and restores the temporary HSE controls. It does not initialize the ToF,
lifetime counter, SPI or SDK. `E` consumes the same one-command-per-boot gate.
The capture script supports `-Mode CLOCK` with input flushing and companion
metadata; its first completed physical capture is check 17, status 0.

Six clock-helper scenarios and two diagnostic command/gate scenarios expand
the native suite from 47 to 55; the full 55 passed. All seven presets built
successfully. Each diagnostic image uses 61684 flash bytes and 7592 RAM bytes,
including the 4096-byte stack reservation; other preset sizes remain as in the
preceding production-delay build table. These are software checks and linker
capacities, not a frequency measurement.

The programmed HSI diagnostic and archived pre-HSE copy have SHA-256
`5b37275a669d062060d857ff0dd7ed46a3c1b6b603d3ea1b455457fb2012c771`.
Programming/download verification and the CLOCK capture/metadata path were
actually exercised; no new H/S capture or ranging occurred. See
[hardware check 17](TOF_HARDWARE_RESULTS.md) for the RCC snapshots and raw evidence.
An HSE-bypass PLL8 candidate with clock-security fail-stop handling is under
preparation and has not yet been flashed or physically tested.

## HSE bypass, clock-security halt and strict clock guards - 2026-10-31

Startup now selects the powered ST-LINK's nominal 8 MHz MCO through HSE
bypass and PLL x8 for nominal 64 MHz SYSCLK / 32 MHz APB1. HSI remains enabled
as hardware backup. Startup clock-configuration errors halt; normal execution
does not resume after a clock-security failure. CSS NMI stores a sticky ToF
timer fault, clears the pending flag and halts permanently without entering
the SDK or invoking transport callbacks. Source/readiness/CSS validation also
runs before ToF initialization resets and transfers.

Five added clock-guard scenarios expand the native suite from 55 to 60;
all 60 passed. These use nominal software clock values. Physical clock-loss
fault injection has not been performed, and the guards do not measure actual
oscillator frequency. All seven presets built successfully:

| Preset | Flash bytes | RAM bytes, including 4096-byte stack reservation |
| --- | ---: | ---: |
| Debug | 32648 | 6448 |
| Release | 19404 | 6448 |
| TofDebug | 97804 | 11992 |
| TofRelease | 82956 | 12000 |
| TofVerify | 61972 | 7592 |
| TofVerifySlow | 61972 | 7592 |
| TofVerifyEepromSlow | 61972 | 7592 |

Current ELF hashes, read independently from the built files:

- Debug: `b30e80f66b4daf039a97f1d62bd3321d6a1c9c249b28b818ddba6bd636121121`.
- Release: `2e65bb23b9c5bccd1073fa964e46019f2d6771766d1a508db4ffd22d2c73e063`.
- TofDebug: `07144c13fff62d3e20bcf5a6e4fef1e68aaf69555b8256566d3aaa4c59aa50b5`.
- TofRelease: `eacc4bad48f5d92127dd3590b53b1e185761a742055c758daf20fc7fb0a12509`.
- TofVerify: `c93377051f577d3ff10dbb6b3c6e3e70003921a6c4145f86f24d6ec0c634f2ce`.
- TofVerifySlow: `8a5c61ebcdba99e1f3dcd1b747ac2b84596f4c7e0c569b142a11c4aab61383e3`.
- TofVerifyEepromSlow: `8d409ab2c6b826867a11ebe71b43896e585d64e0168291e7e1628972e16cc649`.

Only the HSE diagnostic was programmed. Post-boot RCC state and the GPIO-only
L/U transcript are recorded in [hardware check 18](TOF_HARDWARE_RESULTS.md).
The E probe's existing in-use guard rejects active HSE/CSS and is not a
presence test for this image. Keep ST-LINK powered. A new PC8 five-cycle
Current/Mean reading, full HAL verification on HSE, supply checks and normal
ranging remain pending; software checks do not certify optical safety.

## HAL capture path exercised on new breakout - 2026-10-31

The enhanced capture script's HAL/H path was exercised in attempt 20 with
queued-input discard and companion metadata. It preserved the full diagnostic
failure and returned a failing result, `sdk=-1`. Two basic timer tests passed;
short SPI failed with all-FF captured response previews, and later hardware
tests were not reached. See [the raw hardware evidence](TOF_HARDWARE_RESULTS.md).
No code changed for this run; the prior 60 host passes and seven builds remain
software evidence. No normal ranging was started.

## Diagnostic-only P pin-HIGH command - 2026-11-03

P initializes/captures GPIO control and explicitly holds SCK, MOSI and CS HIGH;
MISO and IRQ remain inputs. It uses the existing one-attempt gate and U release/
shutdown path without SPI frames, SDK initialization or measurements. Nine
targeted diagnostic scenarios pass under MSVC `/W4 /WX`, including P, MOSI-write
failure cleanup and command gating. This is not a fresh full-suite result.

Only the ToFHE ARM diagnostic was rebuilt: 62292 flash bytes / 7592 RAM bytes,
including the reserved stack. The help banner is 480 bytes within its 512-byte
buffer. ELF SHA-256 is
`87871b7a314f2896381c35c3e19abb1083358e0033c648a7d44d8d1a97b442c7`.
Programming/download verification and a fresh P acknowledgment are recorded
in [hardware check 27](TOF_HARDWARE_RESULTS.md). Production ranging code and
the system-clock configuration were not changed; no new full HAL or ranging
result is claimed.

## Direct P-to-S diagnostic transition and waiting-state audit - 2026-11-03

P can now transition directly to one existing SPI-only S burst: GPIO control
is released, then the burst runs and shuts down. This path does not initialize
the platform a second time or reset TIM2. S from L and S after U remain
blocked. A GPIO-release failure prevents all SPI transfers. Eleven targeted
diagnostic cases passed with MSVC `/W4 /WX`; a fresh full-suite pass is not
claimed, and the earlier full 60-scenario result remains historical.

Only ToFHE was rebuilt: 62428 flash bytes / 7592 RAM bytes including reserved
stack. The banner is 503 bytes within its 512-byte buffer and explicitly says
GPIO waits for a command. ELF SHA-256 is
`10a1390df8d81afce54d63509ba28332f68b7af978ad322b62a03b6fe2b2d55d`.
Programming/download verification and P acknowledgment were exercised, but
the new P-to-S transition has not been run on hardware. No S/H, SDK ranging
initialization or measurement followed this flash. Production laser/timer
behavior and startup's command-gated pin driving are unchanged.

## P-to-S hardware path exercised - 2026-11-03

Check 32 exercised one direct P-to-S transition on hardware. Four DMA frames
completed with `transport=0`, but all captured RX bytes/previews were `FF`.
This confirms completion of that diagnostic path, not sensor communication
or a HAL pass. The physical SCK waveform remains pending. The previous
eleven targeted host passes remain the latest software check; no new full
suite, source change, SDK ranging initialization or measurement is claimed.
