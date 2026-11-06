# AFBR-S50LV85D ToF integration and bring-up handoff

**Snapshot date: November 3, 2026 — America/New_York.**

This report covers the implementation, tests, physical measurements, mistakes/corrections, unresolved risks, and exact stopping point of the ToF work in this conversation. It was prepared by reading the working source, saved evidence, vendor documents already reviewed, and the conversation. **No new board commands, flashes, resets, or ranging were performed to prepare this report.**

## 1. Current outcome and exact stopping point

**We do not yet have working ToF distance readings. The current blocker is basic SPI communication.**

- The latest full HAL attempt, **H25**, failed the SPI connection/readback test: received byte 1 was 255 instead of 1. Overall status was -1.
- Later SPI-only scope bursts **S32 and S34** completed at the MCU, but their captured responses remained FF. Transport completion is not proof that the sensor communicated.
- For each 400-byte frame, only the first 12 RX bytes are saved in the trace. We have not inspected all 400 received bytes.
- The user reported a flat scope trace for both recent bursts. No scope photo of those captures has been supplied. Physical SCK amplitude, frequency, probe placement, and successful triggering therefore remain unverified.
- No normal-ranging application image has been flashed or started during this work. No valid hardware TOF range_mm record has been captured.
- The STM32 host MCU, not the ToF module's internal firmware, is what was programmed.

### Last known board state

| Item | Last established state |
| --- | --- |
| Target | NUCLEO-F103RB / STM32F103RB |
| ST-LINK serial | 0671FF495786534867181650 |
| Serial port | COM11, 115200 baud, 8N1, no handshake; DTR/RTS false in capture scripts |
| Programmed image | Separate ToF HAL/scope diagnostic, not the combined IMU/FLOW application |
| Image path | build/TofHE/tof_hal_verify.elf |
| Last programmed ELF SHA-256 | 10a1390df8d81afce54d63509ba28332f68b7af978ad322b62a03b6fe2b2d55d |
| Last flash | Check 29, programmed and download-verified |
| Latest completed hardware command | S34: one SPI-only scope burst, following MCU reset and P preparation in check 33 |
| Diagnostic gate | Consumed by S34; another S/H/P command will be ignored until a new diagnostic workflow is prepared |
| GPIO HIGH hold | Ended when S34 ran |
| SPI2 | Shut down after S34 |
| CS / PA8 | Software leaves it as a GPIO output HIGH after shutdown; no new physical module-pin-15 meter reading was taken after S34 |
| TIM2 | Code leaves it running after shutdown; this is not a new live read made for this report |
| CS jumper | User confirmed reconnected between module pin 15 and D7/PA8 |
| Normal IMU/FLOW streaming | Paused because the separate diagnostic image is loaded |
| Beam containment | User repeatedly reported the sensor covered; optical attenuation/containment was not independently verified |

This is an evidence snapshot. A later power cycle, reset, unplug, wiring change, or reflash can change that state. Do not treat it as a live device query.

**The last requested user action was to send one photo of the scope screen, including CH1 and trigger settings, while leaving wiring and power as they were. That photo is still outstanding.**

The immediate next step is to inspect that photo/setup before sending another burst. It would be inaccurate to say that we have proven either a missing clock at the sensor or a correctly captured 2 MHz clock.

## 2. Workspace, repository, and scope

Active repository:

    C:/Users/prana/School/FS26/ECE 480 (Senior Design)/Software/ECE-480-Drone

Active firmware folder:

    BreadboardPrototype/NucleoMicrocontroller/Firmware

The older project at:

    C:/Users/prana/School/FS26/ECE 480 (Senior Design)/ECE 480 Optical Flow Prototype/ECE_480_Optical_Flow_Prototype

is a separate copy and was not the active firmware source for this integration.

At report preparation:

- Branch: feature/uart-bringup.
- Tracked HEAD: 8780d76a1b412100cc1b88b5f78dfbd2b57dfd3b.
- The ToF integration and evidence include many uncommitted/untracked files. HEAD alone does not contain this work.
- No commit, push, merge, or PR was created for the ToF work in this conversation.
- Unrelated editor/workspace files were preserved; they should not be discarded or indiscriminately committed with the firmware.

The accepted prototype scope was: add standalone ToF distance acquisition beside the MPU6050 IMU and PAW3902 optical flow; retain the existing outputs; defer flow scaling, fusion, low-power supply switching, and flight integration.

The vendor PDFs were treated as technical references and requirements. Their contents were not treated as new user instructions overriding the actual request.

## 3. References and safety requirements reviewed

User-provided files, under C:/Users/prana/School/FS26/ECE 480 (Senior Design)/:

| Document | Use in this work |
| --- | --- |
| [AFBR-S50LV85D-DS103.pdf](<C:/Users/prana/School/FS26/ECE 480 (Senior Design)/AFBR-S50LV85D-DS103.pdf>) | Module pinout, electrical integration, power/ground/filtering, timing, optical-safety warnings |
| [AFBR-S50-PG102.pdf](<C:/Users/prana/School/FS26/ECE 480 (Senior Design)/AFBR-S50-PG102.pdf>) | SDK porting, SPI/GPIO EEPROM access, interrupts, safety-critical lifetime counter |
| [AFBR-S50LV85D.pdf](<C:/Users/prana/School/FS26/ECE 480 (Senior Design)/AFBR-S50LV85D.pdf>) | Additional product information supplied by the user |
| [AFBR-S50-LP-AN101.pdf](<C:/Users/prana/School/FS26/ECE 480 (Senior Design)/AFBR-S50-LP-AN101.pdf>) | Low-power switching/wake-up implications; implementation deferred |

Other references:

- [Broadcom AFBR-S50-API repository](https://github.com/Broadcom/AFBR-S50-API).
- [Broadcom porting guide](https://broadcom.github.io/AFBR-S50-API/porting_guide.html).
- [Broadcom HAL verification documentation](https://broadcom.github.io/AFBR-S50-API/group__argus__test.html).
- [ST UM1724 Nucleo-64 user manual](https://www.st.com/resource/en/user_manual/um1724-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf), for Nucleo header mapping and ST-LINK MCO clock routing.

### Requirements that remain relevant

- DS103 pages 6–8 require treating an incompletely integrated module as **Class 3B**. A supply-current limit alone does not establish eye safety.
- Eye safety depends on hardware integration and software timing. The programming guide's lifetime-counter warning is safety-critical.
- Sensor VDD/VDDL are nominally 5 V. The datasheet specifies 4.5–5.5 V, with 4.75–5.25 V recommended over the full temperature range.
- Signals and VDDL must satisfy the datasheet's relationship to VDD during power-up; in particular, avoid driving signals above an unpowered sensor's supply allowance.
- The reference circuit calls for supply filtering/decoupling, including the VDDL ferrite/filter arrangement. The user reported proper capacitors; the actual bead, component values, layout and placement were not independently inspected.
- Supply ripple is specified at no more than 100 mV peak-to-peak with the stated measurement bandwidth of at least 200 MHz. A multimeter reading of 5 V is not a ripple or sequencing measurement.
- Module GNDL must be joined to GND on the PCB. The user measured 0 ohm between actual pins 5 and 7.
- The IRQ pull-up is to **3.3 V**, not 5 V.
- Supplies are to remain continuously powered during the eventual prototype-ranging milestone; low-power switching is not implemented.

**Software passes, static voltage checks, and a cover reported by the user do not certify optical safety.**

The manufacturer's full HAL test uses pseudo-measurement cycles designed without laser output, including measurement-start register writes. It is therefore inaccurate to say that every HAL test avoids measurement cycles. The GPIO-only checks and SPI-only S command do not issue the 0x1C measurement-start command. No optical instrument measurement was made to certify emission or non-emission in either case.

## 4. Wiring and pin identities

### Current intended signal wiring

| Actual module pin | Function / direction at module | Nucleo MCU pin | Nucleo access |
| --- | --- | --- | --- |
| 1 | SPI SCK, input | PB13 | CN10 pin 30 |
| 2 | SPI MOSI, input | PB15 | CN10 pin 26 |
| 3 | SPI MISO, output | PB14 | CN10 pin 28 |
| 4 | IRQ_n, open-drain output | PB4 | Arduino D5 |
| 15 | CS_n, active-low input | PA8 | Arduino D7 |

Module pin 4's node uses the reported external 10 kohm pull-up to 3.3 V, as recommended by the datasheet and assumed by this prototype.

PB4 is also NJTRST at reset. JTAG is disabled while SWD remains enabled using the existing NOJTAG remap. This was already present and checked; discovering the PB4/JTAG requirement did not establish a missing-remap root cause.

SPI2 is dedicated to ToF. The PAW3902 retains SPI1 and the MPU6050 retains remapped I2C1. The original Arduino D11/D12 SPI references belonged to a different bus than the selected ToF SPI2 pins.

### Power and unused module pins

| Module pin(s) | Function / intended treatment |
| --- | --- |
| 5 | GNDL, joined to GND |
| 6 | VDDL, nominal 5 V through the required filtering/decoupling arrangement |
| 7, 9, 14 | GND |
| 8, 13 | VDD, nominal 5 V with required decoupling |
| 10, 11 | Optional CLK+ / CLK−; unused in this integration |
| 12 | Factory Test; unused |

The optional module clock pins are not the Nucleo's OSC_IN input used for the host's HSE reference.

### Historical wiring changes and confusion

- The original plan selected CS on PB12/CN10-16 and IRQ on PB4/D5.
- Early user descriptions mixed module pin numbers, Arduino header labels, and breakout-header numbers. One description placed module pins 2 and 4 on the same D6 node; MISO/MOSI were also described on D12/D11 before correction to SPI2.
- D7/PA8 CS and D6/PB10 IRQ were used/proposed during early diagnostics. PB10/D6 is not the current IRQ assignment.
- A later PB12/PB4 trial received zeros. During a static test, PB12 was LOW at the MCU while actual module pin 15 remained approximately 3.2 V.
- CS was moved back to D7/PA8. The user then measured module pin 15 near 0 V when commanded LOW and 3.3 V when commanded HIGH.
- The current mapping is **PA8/D7 CS and PB4/D5 IRQ**. PB12 is not the current CS connection.
- These changes do not establish that PB12 silicon was faulty. The measured finding was a mismatch between the commanded MCU state and the sensor-side connection used at that time.

### Custom breakout CAD map

The photos supplied for the new carrier showed CAD screenshots, not the actual assembled carrier. The screenshots contained both v2 and v3 names, so they do not independently identify the manufactured revision.

Upper eight-pin header, left-to-right as drawn in the CAD:

| Header pin | CAD net | Module pin(s) | Function |
| --- | --- | --- | --- |
| 1 | N$8 | 8, 13 | VDD |
| 2 | N$7 | 7, 9, 14 | GND |
| 3 | N$6 | 6 | VDDL |
| 4 | N$5 | 5 | GNDL |
| 5 | N$4 | 4 | IRQ_n |
| 6 | N$3 | 3 | MISO |
| 7 | N$2 | 2 | MOSI |
| 8 | N$1 | 1 | SCK |

Lower JP1 header:

| Header pin | CAD net | Module pin | Function |
| --- | --- | --- | --- |
| 2 | N$9 | 10 | Optional CLK+ |
| 3 | N$10 | 11 | Optional CLK− |
| 7 | N$11 | 15 | CS_n |

Other lower-header positions appeared unconnected in the supplied views. The datasheet drawing is a bottom view; the CAD top view is reflected consistently with looking from the opposite side. **No mirrored-footprint fault was established.** An assembled-board photograph would still be useful to verify physical pad identities, mounting side, solder joints and revision.

See [the dedicated pinmap](Tests/TOF_BREAKOUT_PINMAP.md), while observing the historical-status caveats later in this report.

## 5. Firmware implementation completed

### 5.1 Vendor SDK

- Pinned Broadcom commit: **95256cfe34e55b20254808c92c42a7ca9d11b8e2**, SDK v1.6.6.1.
- Stored under [ThirdParty/AFBR-S50](ThirdParty/AFBR-S50/UPSTREAM.md).
- BSD-3-Clause [LICENSE](ThirdParty/AFBR-S50/LICENSE) preserved.
- Include, Test and the library archive were kept unmodified. Platform adaptations live outside the vendor directory.
- Linked archive: Lib/libafbrs50_m3_os_nolog.a: size-optimized Cortex-M3, internal debug logging disabled, software floating-point ABI.
- The toolchain uses Cortex-M3 and soft floating-point ABI.
- All **36 vendor manifest hashes were rechecked and matched** during this report's read-only audit.
- Vendor-byte preservation is recorded through the manifest and attributes configuration.

### 5.2 Driver and backend

[Tof.cpp](App/Src/Tof.cpp) / [Tof.h](App/Inc/Tof.h) expose initialization, service, latest sample, freshness and health.

[TofBackend.c](App/Src/TofBackend.c):

1. Initializes the port once.
2. Creates one SDK handle.
3. Calls Argus_Init.
4. Rejects every nonzero initialization result, including EEPROM/calibration warnings.
5. Requires AFBR_S50LV85D_V1, module value 0x03.
6. Sets a 100000 microsecond frame time.
7. Triggers single measurements asynchronously; evaluates pending data in the foreground/main loop.

No custom laser-current configuration, power-limit bypass, calibration fallback, or automatic handle reconstruction was added. SDK default laser configuration and power-limit handling are retained.

The application requests a 100 ms cadence, nominally 10 Hz. Actual delivered rate can be lower after deferrals, invalid results, or faults.

### 5.3 Result conversion and validity

- Uses the SDK's binned one-dimensional result, not a complete pixel-array output.
- Signed Q22 range in metres is converted to rounded integer millimetres using a 64-bit intermediate.
- Amplitude Q4 is divided by 16 into amplitude_lsb; fractional amplitude bits are truncated.
- Quality is passed through.
- A valid range requires result status 0, quality greater than 1, nonzero raw amplitude and a positive raw range.
- The sequence count advances for evaluated recoverable results, including invalid results.
- sample_ms is the main-loop evaluation/completion time, not a measured exposure edge or hardware trigger timestamp.
- Valid samples expire after 300 ms.
- An unfinished active measurement reaching 300 ms inhibits further ranging rather than blindly restarting it.
- Invalid, stale, disabled or inhibited TOF lines omit distance/amplitude/quality measurement fields, so an old distance cannot appear fresh.

Recognized recoverable result statuses in the current application are 0, 108, -107, -110, -111 and -112. Status 0 alone is accepted for a valid reported distance.

Trigger statuses 105, 2 and 104 defer the next attempt to a later scheduling period without recreating the SDK. Their telemetry limitation is listed under unresolved software concerns.

### 5.4 SPI2 and GPIO EEPROM access

[TofPlatform.c](App/Src/TofPlatform.c):

- Mode 3: idle clock HIGH, second-edge sampling.
- Nominal 2 MHz from 32 MHz APB1 divided by 16.
- Software CS on PA8/D7; GPIO HIGH is preloaded before configuring the pin as push-pull output.
- CS is driven LOW at transfer start and HIGH after completion/cleanup.
- Asynchronous DMA: DMA1 channel 4 RX, channel 5 TX.
- Bounded frame size: 400 bytes.
- Handles an SDK-shared TX/RX buffer and drains RX for TX-only calls.
- Uses a DWT-based 5 ms transport deadline; a 400-byte frame at 2 MHz nominally needs 1.6 ms.
- On successful completion, waits for final SPI BSY with a bounded guard before releasing CS. Error/abort cleanup releases CS without that successful-completion wait.
- Releases bus/DMA ownership before callback-driven reentry.
- Keeps MISO as a floating input; the separate IRQ configuration does not accidentally apply its pull-up to MISO.
- IRQ is PB4 falling-edge EXTI4, with the external pull-up reported by the user.

Factory EEPROM access requires taking over SPI pins as GPIO:

- Preload CLK/MOSI HIGH and take GPIO control before clearing SPI SPE.
- On return, keep CS/CLK/MOSI HIGH, enable SPI, then return CLK/MOSI to alternate-function mode.
- This handoff was changed to avoid an unintended clock edge when disabling SPI.
- Current production/default diagnostic GPIO delay is **50 microseconds**, up from 10.
- The delay was promoted after the saved H14 pass text, whose physical-board association was later qualified. It is not a proven EEPROM fix on the new carrier.
- The new carrier's H20/H25 failures occur before GPIO EEPROM access. Altering EEPROM delay cannot explain or fix those particular first-SPI failures by itself.

### 5.5 Lifetime counter and clock changes

[TofClock.c](App/Src/TofClock.c) and the TIM2 port implement the SDK lifetime counter:

- Host nominal SYSCLK: 64 MHz; APB1: 32 MHz; APB1 timer clock: 64 MHz.
- TIM2 PSC = 1279, ARR = 49999.
- Counter: 50 kHz, 20 microseconds per tick, one-second rollover.
- Software seconds epoch increments in the TIM2 interrupt.
- Reads mask interrupts, check pending UIF before/after the count, retry a torn snapshot, and account for a pending overflow.
- Nested interrupt locks restore the caller's original mask.
- Counter service does not depend on the foreground application loop.

The port also compares TIM2 elapsed time with DWT elapsed cycles, using a tolerance of expected/10 + 40 microseconds. Both clocks share the host clock, so this is a relative plausibility guard, not an independent absolute-frequency check.

The initial host clock was HSI/2 with PLL x16. After suspect short periods on the diagnostic PC8 output, the host was changed to:

- ST-LINK nominal 8 MHz MCO through HSE bypass.
- PLL x8, maintaining nominal 64 MHz SYSCLK / 32 MHz APB1.
- HSI left enabled.
- Clock Security System enabled.
- Strict port checks for the expected RCC configuration and running timers/cycle counter.
- CSS NMI latches a sticky ToF clock fault and halts permanently; it does not resume ranging on HSI fallback or call the SDK from NMI.

The ST-LINK must remain powered for this HSE source. The clock change affects ordinary IMU/FLOW builds too, even with ToF disabled.

The diagnostic toggles PC8/CN10-2 once per second: expected full HIGH-to-HIGH period 2.000 seconds. Its previous HSI period reports and the unresolved HSE accuracy check are described below.

Limitations:

- The one-pending-UIF model cannot reconstruct multiple missed one-second rollovers if timer interrupt service is blocked for more than a second.
- No runtime stack high-water or arbitrary-debugger-halt safety proof was performed.
- Clock-loss fault injection was not performed.
- A fail-stop NMI is not proof of instantaneous optical shutdown or a hardware interlock.
- External reference readiness/selected RCC source is not a frequency measurement.
- An accepted independent physical timer-accuracy measurement after the HSE change is still missing.

### 5.6 Memory and faults

[TofMemory.c](App/Src/TofMemory.c) provides one 8-byte-aligned, 4608-byte static SDK allocation pool. The pinned library's Argus_CreateHandle requests 4148 bytes, confirmed from the library binary. Invalid, oversized and second simultaneous allocations are rejected.

The linker reserves 4096 bytes for stack and 512 bytes for heap. A reserve is not a measured worst-case stack-use result.

Foreground-detected unaccepted SDK results, initialization/calibration errors, unknown module, timer/clock faults, and unfinished-measurement timeout latch an inhibited state. Stop calls Argus_Abort when a handle exists and shuts down the port. Shutdown retains the handle and TIM2 lifetime counter. Application retries do not automatically clear exposure history or reinitialize the SDK.

The CSS NMI is a separate path: it latches the port clock fault/shutdown state and halts without calling foreground Inhibit/Stop, SDK abort, or callbacks. Do not interpret the normal foreground stop behavior as an NMI optical-shutdown guarantee.

Optional PIT functions return NOT_IMPLEMENTED because this application uses foreground single-shot scheduling. Broadcom HAL test 8 and its PIT-dependent subtest 9.3 are expected to be skipped.

## 6. Application output and host tooling

[App.cpp](App/Src/App.cpp) retains nominal 20 Hz IMU and FLOW UART records and adds nominal 10 Hz TOF records.

TOF fields: t_ms, sample_ms, seq, range_mm, amplitude_lsb, quality, status, sdk, errors. Measurement fields appear only on a fresh valid result. Status names include DISABLED, WAITING_SAMPLE, OK, INVALID, STALE and INHIBITED.

The following is the real disabled-state form, not a distance result:

    TOF t_ms=7301 seq=0 status=DISABLED sdk=-1000 errors=0

A valid result would include range_mm, amplitude_lsb and quality; **no real valid ToF distance record has yet been captured**.

The persistent UART buffer was expanded to 768 bytes. Historical maximum-field-width checks found representative worst-case valid IMU/FLOW/TOF messages of 187/212/138 bytes, or 537 combined bytes. At 20/20/10 Hz the calculated 9360 bytes/s is below the 115200 baud 8N1 wire capacity of 11520 bytes/s. Ownership checks and a bounded UART timeout prevent overwriting an active transmission; busy updates are skipped.

Host changes:

| File | Purpose |
| --- | --- |
| [Tests/capture_sensors.ps1](Tests/capture_sensors.ps1) | Mixed-stream entry point; forwards to compatible capture_imu script |
| [Tests/capture_imu.ps1](Tests/capture_imu.ps1) | Serial capture, saving every received line, independent display pacing/filtering |
| [Tests/FormatSensorReading.ps1](Tests/FormatSensorReading.ps1) | Human-readable IMU/FLOW/TOF display |
| [Tests/analyze_tof_log.py](Tests/analyze_tof_log.py) | ToF log parsing and validity/freshness checks |
| [Tests/analyze_imu_log.py](Tests/analyze_imu_log.py) | Recognizes other legitimate sensor streams without misclassifying them |
| [Tests/test_tof_log.py](Tests/test_tof_log.py) | Host log-analysis checks |
| [Tests/capture_tof_hal.ps1](Tests/capture_tof_hal.ps1) | One explicit diagnostic command, raw transcript and metadata |

The diagnostic capture script refuses to overwrite an existing raw log or metadata file, flushes queued input before sending its command, records UTC command/receive times, raw SHA-256 and Windows port associations, and closes the COM port afterward. Registry/serial metadata is supporting provenance, not cryptographic proof of physical sensor identity.

The command previously given for terminal output every 0.5 seconds per sensor was:

    ./Tests/capture_sensors.ps1 -Port COM11 -Seconds 3600 -DisplayHz 2

That changes terminal display pacing, not acquisition timing or timeout behavior. It requires the combined application image. The currently loaded diagnostic does not stream normal IMU/FLOW/TOF readings.

## 7. Diagnostic commands and the workflow corrections

The diagnostic target is separate from the application and waits for a command at boot. This avoids automatically driving sensor I/O before the powered bench is established.

| Command | Behavior |
| --- | --- |
| H | One full Broadcom HAL verification after a fresh MCU-and-sensor power-up |
| S | One SPI-only scope burst; no SDK normal initialization or 0x1C measurement-start write |
| L | GPIO-only: CLK HIGH, CS LOW for a static meter check |
| P | GPIO-only: CLK/MOSI/CS held HIGH; MISO and IRQ remain MCU inputs |
| U | End a GPIO hold, restore CS HIGH, release GPIO control and shut down the port |
| E | Legacy bounded external-clock-readiness probe; rejects the current active HSE/CSS setup |

S uses the manufacturer's SPI setup/channel-mask frames: 2 bytes, 3 bytes, then two 400-byte frames. It reports MCU transport status; it does not evaluate a range or constitute a HAL pass.

Current command guarding:

- One diagnostic workflow is allowed per boot.
- A successful P can transition directly to S once, without another platform initialization, lifetime-counter reset, or MCU reset.
- A failed GPIO release prevents all SPI frames and preserves the error.
- L cannot transition to S.
- P followed by U cannot subsequently run S.
- After S or a failed/completed workflow, further diagnostic commands are blocked.
- H cannot be started while holding GPIO or after a consumed workflow.
- A power cycle/reset clears the diagnostic hold. P must be sent again after reconnecting/powering up.
- These diagnostic gates do not create a production ranging-reset command.

Two fixes were made during the November 3 work:

1. Added P for a well-defined static HIGH check without forcing the sensor's output pins.
2. Added P-to-S handoff so scope arming can occur with stable HIGH pins and the burst can follow without a reset that releases them.

The boot banner now explicitly says GPIO waits for a command. This is a diagnostic/workflow correction, **not a demonstrated fix for the all-FF sensor response**.

## 8. Build presets and verified memory results

| Preset | Main purpose | Important setting / path |
| --- | --- | --- |
| Debug | Combined application | Ranging OFF; build/Debug |
| Release | Combined application | Ranging OFF; build/Release |
| TofDebug | Combined application with SDK ranging enabled | Ranging ON; build/TofDebug |
| TofRelease | Enabled Release application | Ranging ON; build/TofRel |
| TofVerify | Explicit diagnostic target | 2 MHz SPI, 50 us GPIO; build/TofHal |
| TofVerifySlow | Explicit diagnostic target | 1 MHz SPI, 50 us GPIO; build/TofHS |
| TofVerifyEepromSlow | Explicit diagnostic target | 2 MHz SPI, 50 us GPIO; build/TofHE |

TofVerifyEepromSlow retains a historical name. Its current 50 us delay is the same as the default verification preset. A default application build in a verification directory is not the diagnostic; the explicit target is tof_hal_verify, excluded from the default target set.

Historical full build snapshot after the HSE change:

| Preset | Flash bytes | RAM bytes including stack/heap reserves |
| --- | ---: | ---: |
| Debug | 32648 | 6448 |
| Release | 19404 | 6448 |
| TofDebug | 97804 | 11992 |
| TofRelease | 82956 | 12000 |
| TofVerify | 61972 | 7592 |
| TofVerifySlow | 61972 | 7592 |
| TofVerifyEepromSlow | 61972 | 7592 |

These are historical build results, not a claim that all seven were rebuilt after the newest diagnostic-only edits.

Newest check-29 diagnostic:

- Flash: **62428 / 131072 bytes**.
- RAM including reservations: **7592 / 20480 bytes**.
- Remaining linked capacity: 68644 bytes flash and 12888 bytes RAM.
- Banner: 503 bytes in a 512-byte diagnostic buffer.
- ELF SHA-256: **10a1390df8d81afce54d63509ba28332f68b7af978ad322b62a03b6fe2b2d55d**.
- Map: build/TofHE/tof_hal_verify.map.
- Programmed/verified evidence: [check-29 flash log](Tests/Evidence/2026-11-03-tof-cs-audit-29-flash.log).

No capacity failure was observed in the recorded builds. Runtime stack usage by the opaque library remains unmeasured.

Useful image identities:

| Image / point in time | ELF SHA-256 |
| --- | --- |
| Pre-HSE HSI diagnostic archive | 5b37275a669d062060d857ff0dd7ed46a3c1b6b603d3ea1b455457fb2012c771 |
| HSE diagnostic used through H25 | 8d409ab2c6b826867a11ebe71b43896e585d64e0168291e7e1628972e16cc649 |
| First P diagnostic, check 27 | 87871b7a314f2896381c35c3e19abb1083358e0033c648a7d44d8d1a97b442c7 |
| Current P-to-S diagnostic, check 29 | 10a1390df8d81afce54d63509ba28332f68b7af978ad322b62a03b6fe2b2d55d |
| Combined Debug flashed November 2 | b30e80f66b4daf039a97f1d62bd3321d6a1c9c249b28b818ddba6bd636121121 |

Build artifacts under build are ignored/local and can be overwritten by later builds. A matching name alone is not proof that an artifact is the historical image; compare hashes.

## 9. Software verification versus hardware verification

Historical full native suite: **60 named scenarios passed** on the PC:

- 8 application/UART.
- 8 MPU6050.
- 9 PAW3902.
- 8 ToF service/counter/allocator.
- 1 combined three-sensor application.
- 13 hardware-port scenarios against fake registers.
- 7 diagnostic command-gate scenarios at that time.
- 6 external-clock-probe scenarios.

Three Python log-analysis scenarios were also recorded as passing.

After the P and P-to-S changes, **11 targeted diagnostic scenarios passed** under MSVC /W4 /WX, including HIGH hold, injected MOSI-write failure cleanup, one-shot P-to-S, release-failure inhibition, and command gating. The current source defines 64 native scenarios in total, but the complete current 64-scenario suite was not freshly run as one suite. Do not report a new full 64-pass result.

Relevant checks exercise:

- Valid/invalid/stale samples and fixed-point conversion.
- Power-limit/busy deferral and fault inhibition without reinitialization.
- Timer rollover and pending overflow.
- UART field bounds and combined output.
- DMA ownership, shared buffers, timeout/abort and callback reentry.
- Clock-source validation, stopped clocks and sticky fault behavior.
- Diagnostic commands not running automatically, and prohibited transitions remaining blocked.

These tests use fakes for hardware, and the HAL command tests stub the vendor verification call. They do not prove physical timing, SPI edges, EEPROM/calibration validity on this carrier, distances, optical power, or safety certification.

The documented test commands are:

    ./Tests/run_app_tests.ps1
    ./Tests/run_tof_tests.ps1
    py -3 -m unittest discover -s Tests -p test_tof_log.py -v

No tests or new hardware actions were run solely to create this Markdown report; the vendor manifest was rechecked read-only.

## 10. Hardware and diagnostic chronology

Numbers below are the session's check/attempt identifiers, not a count of successful tests. H means full HAL attempt; S means SPI-only scope diagnostic. The existing reports contain further historical register values and build hashes.

### October 30

| Check | Action and recorded result | Evidence |
| --- | --- | --- |
| H01 | Initial controlled HAL attempt: timer plausibility/wraparound passed; short SPI received zero instead of 1; status -1 | [H01](Tests/Evidence/2026-10-30-tof-hal-01.log) |
| H02 | Short SPI passed; 400-byte maximum-length readback failed, actual FFFFFF versus expected 000100 | [H02](Tests/Evidence/2026-10-30-tof-hal-02.log) |
| H03 | Short SPI, max length and GPIO IRQ passed; EEPROM address 0 failed, -109 | [H03](Tests/Evidence/2026-10-30-tof-hal-03.log) |
| H04 | Trial 50 us GPIO delay; failed the GPIO IRQ test before EEPROM, so it did not establish whether the slower EEPROM timing helped | [H04](Tests/Evidence/2026-10-30-tof-hal-04.log) |
| H05 | User-reported fresh combined power-up; max-length readback failed with FF data | [H05](Tests/Evidence/2026-10-30-tof-hal-05-cold-start.log) |
| H06 | Warm 1 MHz diagnostic; SPI/max length/IRQ passed, EEPROM still -109 | [H06](Tests/Evidence/2026-10-30-tof-hal-06-warm-1mhz.log) |
| H07 | GPIO tracing / 1 MHz investigation; max-length response failed with zeros | [H07](Tests/Evidence/2026-10-30-tof-hal-07-gpio-trace.log) |
| S08 | SPI-only scope burst completed at the MCU; no HAL pass established | [S08](Tests/Evidence/2026-10-30-tof-spi-scope-08.log) |
| H09 | PB12 CS / PB4 IRQ trial; short SPI read zeros, failed | [H09](Tests/Evidence/2026-10-30-tof-hal-09-confirmed-pb12-pb4-warm.log) |
| CS10 | GPIO-only PB12 LOW command; user saw sensor CS remain about 3.2 V. The MCU-side state did not reach the sensor-side point then used | [CS10](Tests/Evidence/2026-10-30-tof-cs-continuity-10.log) |
| CS11 | CS reconnected to D7/PA8, IRQ kept D5/PB4; user measured near 0 V LOW, 3.3 V HIGH | [CS11](Tests/Evidence/2026-10-30-tof-cs-d7-continuity-11.log) |
| H12 | D7/D5 map: SPI/max length/IRQ passed; EEPROM command echo/address 0 still failed -109 | [H12](Tests/Evidence/2026-10-30-tof-hal-12-d7-cs-d5-irq.log) |

A separate ToF-disabled combined application was restored during this period and produced IMU/FLOW output. That was not a ToF success: [restored IMU/FLOW log](Tests/Evidence/2026-10-30-restored-imu-flow-tof-disabled.log).

### October 31

| Check | Action and recorded result | Evidence |
| --- | --- | --- |
| H13 | User-reported cold start after SPI/GPIO handoff change; SPI/max length/IRQ passed, EEPROM remained -109 | [H13](Tests/Evidence/2026-10-31-tof-hal-13-gpio-handoff-cold.log) |
| H14 | Saved text reports full HAL success with 50 us GPIO timing, module 3, device ID 207614, RCOTrim -13; physical-board association later qualified | [H14](Tests/Evidence/2026-10-31-tof-hal-14-eeprom-50us-cold.log) |
| 15 | Established current ST-LINK/COM association, MCU UID and matching flash-binary readback; fresh GPIO-only L/U responses | [identity JSON](Tests/Evidence/2026-10-31-tof-board-identity-15.json), [L/U log](Tests/Evidence/2026-10-31-tof-timer-start-15.log) |
| 16 | PC8 register snapshots toggled; scope initially flat with CH1 at 50 ohms. Later the user saw a square wave and reported periods near 1.95–1.96 s | [PC8 snapshots](Tests/Evidence/2026-10-31-tof-pc8-registers-16.log) |
| 17 | Bounded HSE readiness probe returned status 0 while preserving the old clock source; readiness was not frequency verification | [probe log](Tests/Evidence/2026-10-31-tof-clock-probe-17.log), [flash](Tests/Evidence/2026-10-31-tof-clock-probe-17-flash.log) |
| 18 | HSE-bypass/PLL x8 diagnostic flashed; GPIO-only L/U started timer. No accepted post-HSE physical period check followed | [flash](Tests/Evidence/2026-10-31-tof-hse-clock-18-flash.log), [timer start](Tests/Evidence/2026-10-31-tof-hse-timer-start-18.log) |
| 19 | User moved to the custom breakout; diagnostic reflashed and fresh waiting banner captured | [flash](Tests/Evidence/2026-10-31-tof-breakout-19-flash.log), [boot](Tests/Evidence/2026-10-31-tof-breakout-19-boot.log) |
| H20 | New carrier, user-reported fresh power: timer tests passed, short SPI failed with byte 1 = 255; two 17-byte DMA frames completed but first-12-byte previews were FF | [H20](Tests/Evidence/2026-10-31-tof-hal-20-new-breakout-hse.log) |
| 21 | Reviewed CAD map and view orientation; no particular miswire/mirrored footprint established | [pinmap](Tests/TOF_BREAKOUT_PINMAP.md) |
| CS22 | Started GPIO-only CS LOW check on the new carrier. That original measurement exchange was not completed before focus moved to IMU/FLOW | [CS22](Tests/Evidence/2026-10-31-tof-breakout-cs-22.log) |

### The H14 provenance and timer caveats

The H14 file really contains PASS text. It is not being discarded. However, the user later questioned how hardware passes could be claimed when the Nucleo was not attached to this computer and explained that it was powered from another PC at that point. The connection state during H14 was not independently reconstructed.

Check 15 established the then-current board identity and matching firmware readback. It does not retroactively prove where H14's text originated or which physical arrangement it validated. H14 also predates the new carrier.

H14 reported 105260 us over 1000 samples and a fitted slope of 104.3 us/sample against the nominal 102.4 us reference. The later PC8 report of about 1.95 s instead of 2.000 s was suggestive of clock error, but the user did not supply a clean fresh Current/Mean pair. The early reported mean of 1.8 s was inconsistent.

The scope photo showed an Agilent DSO9064A with CH1 at 50 ohms. The user later reported a visible PC8 square wave after setup changes; no final setup photo isolated which change restored it. A proposed 8 MHz OSC_IN scope check was reported as showing no waveform. The electronic HSE readiness test and subsequent clock-source switch were stronger evidence of availability, but still did not measure frequency.

Consequently, neither the historical H14 pass nor those PC8 readings are an accepted independent accuracy/safety validation of the current HSE setup.

### November 2: separate IMU/FLOW recheck

The combined Debug application, with ToF ranging OFF, was flashed and verified:

- 30.02-second capture: 600 IMU OK, 600 FLOW TRACKING, 300 TOF DISABLED.
- Zero reported errors during that capture; no unexpected serial lines.
- Advancing sample sequences/timestamps; maximum sample ages 11 ms IMU, 6 ms FLOW.

Evidence: [raw capture](Tests/Evidence/2026-11-02-imu-flow-recheck-30s.log), [summary](Tests/Evidence/2026-11-02-imu-flow-recheck-summary.json), [flash log](Tests/Evidence/2026-11-02-imu-flow-recheck-flash.log).

Longer use later showed intermittent IMU I2C bus errors and READ_TIMEOUT. A saved log first reported I2C error 0x00000001, then read timeouts. The existing driver retries after one second and preserves its error counter. A later short capture had 600 OK lines with the historical error count at 44. No permanent timeout fix was made.

Pre-ToF October 27 evidence already included an IMU errors=2 counter, while clean short runs had zero errors. It is unknown whether those earlier faults were the same timeout. The IMU driver and I2C adapter themselves were unchanged; shared clock configuration and UART load did change. A ToF-caused regression has not been proven or fully ruled out.

These IMU observations are included because they affect the shared prototype; they do not validate the ToF.

### November 3

| Check | Action and recorded result | Evidence |
| --- | --- | --- |
| 23 | Known HSE diagnostic reflashed/verified; fresh boot banner. Leading IMU/FLOW lines in boot capture were queued old output, not diagnostic sensor data | [flash](Tests/Evidence/2026-11-03-tof-diagnostic-23-flash.log), [boot](Tests/Evidence/2026-11-03-tof-diagnostic-23-boot.log) |
| CS24 | GPIO L then U acknowledged; actual sensor CS measured about 4 mV LOW and 3.3 V HIGH | [CS24](Tests/Evidence/2026-11-03-tof-cs-24.log) |
| Continuity | Initial no-beep results were corrected by numeric resistance: module 3 to breadboard ToF 3 = 0.08 ohm; module 3 to PB14/CN10-28 = 0.18 ohm; module 5 to module 7 = 0 ohm | User measurements in conversation; see section 11 |
| H25 | After user confirmed both boards freshly powered/ready, one H run again failed at first SPI readback; EEPROM/IRQ/LTC-accuracy tests not reached | [H25](Tests/Evidence/2026-11-03-tof-hal-25-fresh-power.log) |
| 26 | MCU-only reset returned diagnostic to waiting for a planned scope burst; no S sent then | [26](Tests/Evidence/2026-11-03-tof-spi-26-reset-ready.log) |
| P27 | Added/tested/flashed P HIGH hold; user measured module pins 1, 2, 4 at 3.3 V and MISO about 5 mV | [flash](Tests/Evidence/2026-11-03-tof-pin-high-27-flash.log), [P/U log](Tests/Evidence/2026-11-03-tof-pin-high-27.log) |
| 28 | Released P with U, then MCU-only reset; waiting diagnostic left PA8 floating. User observed CS near 0 V | [28](Tests/Evidence/2026-11-03-tof-spi-28-reset-ready.log) |
| Isolation | User measured actual pin 8 to actual pin 7 = 5 V. Removing scope tips did not restore CS. With CS jumper disconnected at the carrier and power restored, actual module CS still read about 0 V | User measurements in conversation |
| 29 | Audited pin setup, added/tested P-to-S handoff, flashed current diagnostic; P and GPIO register readback proved PA8 output HIGH while the carrier CS jumper was still disconnected | [flash](Tests/Evidence/2026-11-03-tof-cs-audit-29-flash.log), [P](Tests/Evidence/2026-11-03-tof-cs-audit-29.log), [GPIO](Tests/Evidence/2026-11-03-tof-cs-audit-29-gpio.log) |
| P30 | User powered off/reconnected CS to D7/restored power; P acknowledged, actual sensor CS measured 3.3 V | [P30](Tests/Evidence/2026-11-03-tof-cs-reconnected-30.log) |
| 31 | During scope setup user reported CS no longer HIGH; PA8 was floating and all three diagnostic flags were zero. Hold had cleared into a reset-like state; cause unknown. Reapplied P without issuing a reset | [state](Tests/Evidence/2026-11-03-tof-scope-31-state.log), [rehold](Tests/Evidence/2026-11-03-tof-scope-31-rehold.log), [GPIO](Tests/Evidence/2026-11-03-tof-scope-31-gpio.log) |
| S32 | User re-armed; P-to-S burst completed, all captured RX bytes/previews FF; user reported no clock pulses | [S32](Tests/Evidence/2026-11-03-tof-spi-32-scope.log) |
| 33 | User requested retry; explicit MCU-only reset and P preparation, then user re-armed | [33](Tests/Evidence/2026-11-03-tof-spi-33-retry-ready.log) |
| S34 | Retry completed, same FF responses; user again reported flat scope trace. Read GPIO/SPI registers afterward | [S34](Tests/Evidence/2026-11-03-tof-spi-34-scope-retry.log), [registers](Tests/Evidence/2026-11-03-tof-spi-34-gpio-spi-registers.log) |

No agent-issued reset occurred between checks 30 and 31. The readback supports a cleared hold/reset-like configuration; it does not identify whether a physical reset, supply interruption, other reinitialization, or another cause occurred.

## 11. Physical measurements and what they establish

All values in this table are **user-reported bench measurements**, not measurements made directly by the agent.

| Measurement | Reported result | Interpretation / limit |
| --- | --- | --- |
| Original supply checks at module pins 8, 13, 6 | About 5 V each | DC reports on the earlier arrangement; not ripple/sequencing verification |
| IRQ pin 4 with 10 kohm to 3.3 V | 3.3 V | Reported idle level and pull-up |
| New carrier actual module pin 8 to actual pin 7 | 5 V | DC voltage across the module's own VDD/GND contacts |
| Upper header 2 to Nucleo GND, power off | Continuity | Header/common-ground path |
| Actual module pin 3 to breadboard ToF pin 3, power off | 0.08 ohm | Low-resistance path |
| Actual module pin 3 to PB14/CN10-28, power off | 0.18 ohm | End-to-end MISO continuity at the time checked |
| Actual module pin 5 GNDL to pin 7 GND, power off | 0 ohm | Ground join confirmed at measured contacts |
| Actual CS pin 15, commanded LOW/HIGH | About 4 mV / 3.3 V | Static CS control works on the new breakout |
| Actual pins 1 SCK, 2 MOSI, 4 IRQ during P | 3.3 V | Static levels; not dynamic SPI validation |
| Actual MISO pin 3 with CS HIGH | About 5 mV | MISO is disabled while CS is HIGH; an idle reading alone does not establish a fault |
| Actual CS pin 15 while PA8 floating | About 0 V | Unexpected with the specified internal pull-up; unresolved |
| Actual CS with probe tips removed | About 0 V | Probe loading alone did not explain that reading |
| Actual CS with external CS jumper removed and power restored | About 0 V | Outside MCU control; carrier/module/pin identity/internal bias remains unresolved |
| Actual CS after reconnection and P30 | 3.3 V | Driven HIGH successfully reached the module-side point |
| S32 and S34 scope observation at proposed SCK point | Flat | No verified capture, amplitude or period; not proof that SCK is absent |

The user accidentally disconnected IRQ/module pin 4 during unpowered checks. Reconnection to D5/PB4, retaining the 10 kohm pull-up on the IRQ node, was advised. Later readiness was reported, but the physical IRQ connection was not independently inspected.

### CS pin 15: expected versus observed

Pin 15 is active-low chip select:

- HIGH means deselected.
- LOW selects the sensor for an SPI frame.
- It is not required to stay HIGH during actual SPI traffic.
- DS103 page 5 specifies an internal **50 kohm pull-up**.
- With a healthy powered module and no external load, a released CS should bias HIGH.
- The MCU can actively drive the measured node HIGH and LOW correctly.
- The approximately 0 V isolated sensor-side reading remains unexplained and cannot be repaired by changing an MCU pin that is physically disconnected from it.

The code's waiting-state floating input explains why the MCU is not actively holding CS HIGH. It does **not** explain away the missing expected module pull-up.

### Relevant GPIO and SPI snapshots

| Check | Values | Meaning / limit |
| --- | --- | --- |
| Waiting-state CS audit | GPIOA CRH 88844444, IDR DCFC, ODR A000 | PA8 floating input, sensed LOW; ODR=0 does not mean it was driving LOW in input mode |
| P29, jumper disconnected | GPIOA CRH 88844443, IDR DDFC, ODR A100 | PA8 push-pull output HIGH, read back HIGH at MCU; not proof of voltage on isolated module pin |
| 31 before rehold | GPIOA CRH 88844444, IDR DC7C, ODR A000; RAM flags all zero | HIGH hold no longer active; reset-like state, cause unknown |
| 31 after P | GPIOA CRH 88844443, IDR DD7C, ODR A100 | HIGH drive/readback restored |
| After S34 | GPIOB CRL 42484444, CRH B4B444FF, IDR DFDF, ODR A050 | PB13/PB15 alternate-function outputs and PB14 input configuration |
| After S34 | SPI2 CR1 031F, CR2 0, SR 2 | Mode-3 /16 settings retained, SPE disabled after shutdown, no active transfer |

The post-S34 PB13 input bit was LOW. This is a post-shutdown level, not a recording of clock edges during the burst. Some waiting-state GPIOA snapshots were observed in session tool output without a standalone raw log; the check-31 state file itself records the RAM flags, while the preceding GPIOA values are preserved here from that tool output.

## 12. Latest raw SPI result and its limits

[S34 raw log](Tests/Evidence/2026-11-03-tof-spi-34-scope-retry.log) and [capture metadata](Tests/Evidence/2026-11-03-tof-spi-34-scope-retry.log.metadata.json) record:

    TOF diagnostic SPI clock: 2000000 Hz
    TOF GPIO captures=1 events=3
    TOF GPIO trace[0]=101211
    TOF GPIO levels[0]=1F1F1F
    TOF SPI trace[1] n=2 status=0 remaining=0/0 tx=1012 rx=FFFF
    TOF SPI trace[2] n=3 status=0 remaining=0/0 tx=12002B rx=FFFFFF
    TOF SPI trace[3] n=400 status=0 remaining=0/0 tx=1E0001001E0405081E080910 rx=FFFFFFFFFFFFFFFFFFFFFFFF
    TOF SPI trace[4] n=400 status=0 remaining=0/0 tx=1E0001001E0405081E080910 rx=FFFFFFFFFFFFFFFFFFFFFFFF
    TOF SPI scope burst finished: transport=0. This is not a HAL pass.

The omitted explanatory header lines are in the linked raw log. The 400-byte TX/RX strings are bounded 12-byte previews. The GPIO levels 1F simply mean all five sampled MCU input bits were HIGH during those P operations; they do not show MISO toggling or prove a correct sensor response.

S34 was sent at **2026-11-03 20:56:14.499 UTC**, or **15:56:14.499 Eastern Standard Time**, according to the capture metadata.

Raw S34 SHA-256:

    93dea989ac6ee2c183a79b724a38d467d3cc82fa6cac390834706161c1e746c2

SPI is not an acknowledged protocol at the electrical transport level. DMA counts reaching zero show that the MCU moved the programmed bytes. They do not prove the clock reached the sensor, CS toggled correctly at the module, MOSI was interpreted, or MISO was driven.

## 13. Mistakes, corrections and unproven conclusions

1. **Hardware-test provenance was initially overstated.** PC-native passes do not require a connected board. H14's PASS text cannot be accepted as current-board verification without the missing historical association. Later identity/flash/readback checks are stronger, but do not retroactively repair that gap.
2. **The no-beep MISO result was overinterpreted.** The agent suspected a broken carrier path too quickly. Numeric 0.08/0.18 ohm readings overturned that suspicion. No open MISO trace was established, and no solder repair was performed.
3. **Pin-number ambiguity caused confusion.** Breakout header numbers differ from actual module pin numbers. Early Arduino header descriptions were conflicting. Current instructions use actual module pins/functions and an explicit CAD correspondence.
4. **PB4/JTAG was a real requirement, but not a demonstrated missing-code fix.** The remap was already present.
5. **The SPI/GPIO handoff and 50 us changes were not proven fixes for the present carrier.** H13 still failed EEPROM, H14's success has provenance limits, and H20/H25 fail before EEPROM access.
6. **A 3.3 V logic specification does not require every pin 1–4 to be HIGH.** CLK/MOSI are inputs to the module; MISO/IRQ are outputs from it. The MCU must not force MISO or IRQ HIGH as push-pull outputs.
7. **Released CS at 0 V should not be called normal merely because PA8 is floating.** The module's internal pull-up predicts HIGH. The disconnected-module observation remains a separate unresolved physical issue.
8. **Repeated MCU resets complicated the meter/scope workflow.** A reset releases the HIGH hold. The P-to-S change removes the need for an MCU reset between P and the SPI-only S burst. Check 31 still found a cleared hold for an unknown reason.
9. **A flat scope report is not proof of absent clock.** The current capture/probe/trigger setup has not been visually verified. SPI is disabled after each burst, so a live trace viewed afterward can also be flat.
10. **MCU transport status 0 was never a valid substitute for sensor readback or HAL success.** The latest captured FF responses explicitly remain failures to establish communication.
11. **No permanent IMU timeout fix was applied.** Its recovery was the existing retry mechanism; DisplayHz 2 only changes terminal pacing.
12. **No diagnosis of a dead sensor, bad STM32 pin, mirrored footprint, or specific broken trace is established.**

### Known stale documentation and source comments

Existing reports were accumulated chronologically. Earlier paragraphs sometimes say current, pending, not flashed, or no S sent in the context of that older date. Some top summaries also lag the last two bursts. In particular:

- README/bring-up sections that still say module-pin-3 or common-ground continuity is pending are superseded by the numeric checks above.
- A latest result labeled H20 is superseded by H25 for full HAL and S34 for SPI-only work.
- Earlier P-to-S not yet exercised / no S today text is superseded by S32/S34.
- Historical build/test counts must not be read as a newly run complete suite.
- The DelayGpio comment in TofPlatform.c saying verified on this carrier and that 50 us passed the complete HAL overstates what is established for the current carrier and H14's provenance.
- The IRQ external-pull-up comment records user-supplied hardware information, not an independent assembly inspection.
- Existing claims that software is implemented are not claims that hardware ranging or optical safety passed.

This handoff consolidates the latest evidence. Preserve the raw logs rather than rewriting old results to look successful.

## 14. Remaining work and recommended resumption

### First: resolve the scope observation

1. Obtain the requested photo of the scope screen with CH1 and trigger status/settings visible.
2. Confirm whether it is a saved Single capture, a still-armed acquisition, or a live/auto display after the short burst ended.
3. Confirm the CH1 probe tip really contacts actual sensor pin 1 and its ground clip is common GND; verify 1 Mohm/DC and matching probe attenuation.
4. Use the current setup to distinguish probe/acquisition problems from missing clock. A steady commanded HIGH check can verify the probe/channel path if needed.
5. Prepare only one deliberate SPI-only retry after the scope is ready. The previous boot's gate is consumed; a new workflow requires an explicit MCU reset and P preparation. Do not mislabel that MCU-only reset as a fresh sensor power cycle.
6. Arm after P is stable, then S can run directly without another reset.

The scope setup previously requested was CH1 at sensor pin 1, common GND, 1 Mohm/DC, matching attenuation, 1 V/div, 1 us/div, Single falling-edge trigger near 1.5 V. A true 2 MHz clock has a 0.5 us period. This expected setup has not yet produced a verified capture.

### Then: establish actual SPI communication

- If clock is present at PB13 but absent at the actual module contact, localize the physical route/contact using numeric resistance and verified endpoints.
- Verify CS goes LOW through a frame and HIGH between frames at the actual module.
- Verify MOSI data reaches actual pin 2 with the intended mode-3 timing.
- Observe MISO during an active selected transfer, not just while CS is HIGH.
- Review an actual assembled-carrier photo/pin-1 orientation and support circuit if the signals reach the module but it does not respond.
- Investigate the isolated-CS pull-up anomaly without assuming software can change a disconnected node.
- Do not bridge MISO to 3.3 V, force sensor outputs, randomly swap all wires, bypass EEPROM calibration, or change laser settings to obtain activity.

### Before normal application ranging

- Independently document the carrier components/filtering, actual ground contacts, supply ripple and sequencing.
- Independently validate the HSE-based lifetime counter and review its safety constraints.
- Obtain a fresh-power full HAL pass on the identified current carrier, with logs and device identity. A full HAL H needs a fresh MCU-and-sensor power-up, not merely an MCU reset after a failed attempt.
- Confirm valid factory calibration and recognized module through normal SDK initialization.
- Retain SDK default laser/power-limit behavior.
- Conduct controlled known-distance and no-target tests, then a 30-second combined IMU/FLOW/TOF capture.
- Record physical results separately from software passes and do not label them optical certification.

### Unresolved software concerns to review

| Concern | Why it matters |
| --- | --- |
| Trigger deferrals 105 / 2 / 104 are not exposed in sdkStatus or a deferral counter | The wire may still show a previous sdk=0 while a trigger was power-limited/busy. Future telemetry should preserve result status while separately reporting trigger status/deferrals |
| Multiple missed TIM2 overflows | Atomic reads handle a pending rollover, not arbitrary multi-second interrupt outages |
| 4 KB stack reserve | Capacity is reserved, but actual SDK stack high-water has not been measured |
| Opaque SDK / fake-register test boundary | Native tests cannot prove the real DMA, EEPROM, optical or electrical behavior |
| Clock fault path | Sticky halt is implemented; physical fault-injection/optical behavior remains untested |
| Source/documentation provenance comments | The misleading verified-on-this-carrier wording should be corrected in a code cleanup |
| Shared clock/UART changes and IMU faults | A longer controlled pre-/post-change comparison is needed if the intermittent I2C issue is pursued |

These are limitations/review items, not evidence that a particular one caused the FF readback.

## 15. Files changed or added for this work

Core implementation:

- [App/Inc/Tof.h](App/Inc/Tof.h), [TofBackend.h](App/Inc/TofBackend.h), [TofPlatform.h](App/Inc/TofPlatform.h).
- [App/Src/Tof.cpp](App/Src/Tof.cpp), [TofBackend.c](App/Src/TofBackend.c), [TofPlatform.c](App/Src/TofPlatform.c), [TofClock.c](App/Src/TofClock.c), [TofMemory.c](App/Src/TofMemory.c).
- [App/Src/TofHalVerify.c](App/Src/TofHalVerify.c), [TofClockProbe.c](App/Src/TofClockProbe.c).
- [App/Src/App.cpp](App/Src/App.cpp): application integration/output.
- [Core/Src/main.c](Core/Src/main.c): host clock changes.
- [Core/Src/stm32f1xx_it.c](Core/Src/stm32f1xx_it.c) and [Core/Inc/stm32f1xx_it.h](Core/Inc/stm32f1xx_it.h): interrupt dispatch and clock-security halt.
- [STM32F103xx_FLASH.ld](STM32F103xx_FLASH.ld), [CMakeLists.txt](CMakeLists.txt), [CMakePresets.json](CMakePresets.json), [toolchain](cmake/gcc-arm-none-eabi.cmake), and [CubeMX project](ECE_480_Optical_Flow_Prototype.ioc).
- [Vendor provenance](ThirdParty/AFBR-S50/UPSTREAM.md), [manifest](ThirdParty/AFBR-S50/SHA256SUMS.json), [license](ThirdParty/AFBR-S50/LICENSE).

Tests and tools:

- [Tests/TofTests.cpp](Tests/TofTests.cpp), [TofPlatformTests.c](Tests/TofPlatformTests.c), [TofHalVerifyTests.c](Tests/TofHalVerifyTests.c), [TofClockProbeTests.c](Tests/TofClockProbeTests.c).
- FakeTofBackend source/header, fake MCU register/HAL headers, application test/fake updates.
- [Tests/run_tof_tests.ps1](Tests/run_tof_tests.ps1), [run_app_tests.ps1](Tests/run_app_tests.ps1).
- Capture/format/analyzer files listed in section 6.
- Build/Python-cache ignore rules.

Existing documentation/evidence:

- [README.md](README.md).
- [TOF_BRINGUP.md](TOF_BRINGUP.md).
- [Tests/TOF_HARDWARE_RESULTS.md](Tests/TOF_HARDWARE_RESULTS.md).
- [Tests/TOF_SOFTWARE_RESULTS.md](Tests/TOF_SOFTWARE_RESULTS.md).
- [Tests/TOF_BREAKOUT_PINMAP.md](Tests/TOF_BREAKOUT_PINMAP.md).
- [Tests/HARDWARE_RESULTS.md](Tests/HARDWARE_RESULTS.md), including the separate November 2 combined-sensor result.
- Raw evidence and metadata under Tests/Evidence.

The next appendix indexes the saved ToF evidence files with hashes. User-reported meter/scope statements are preserved in this report/conversation; they are not falsely represented as UART-generated measurements.


## 16. Saved evidence index and integrity hashes

The following files existed when this handoff was prepared. Hashes are SHA-256 of their actual saved bytes. Metadata files accompany selected recent captures; older captures did not all record metadata. File existence and a hash preserve evidence identity, not a guarantee that a historical physical-board association is established.

| Evidence file | Bytes | SHA-256 |
| --- | ---: | --- |
| [2026-10-27-combined-powered-30s.log](Tests/Evidence/2026-10-27-combined-powered-30s.log) | 188477 | c90b677839f020a59da098f8c788b28aa56632f09565b61ecfa06196aab13feb |
| [2026-10-27-flow-power-restored.log](Tests/Evidence/2026-10-27-flow-power-restored.log) | 32339 | 3df0b3f0e57f2f95beb6d1bab500dad97d3d2d8f8a65acb1d297a14719915760 |
| [2026-10-30-restored-imu-flow-tof-disabled.log](Tests/Evidence/2026-10-30-restored-imu-flow-tof-disabled.log) | 66864 | 3d7c46cace53c1070cfc5c1e15f4057e12f841850a54cd5ee878c9882d9b6e57 |
| [2026-10-30-tof-cs-continuity-10.log](Tests/Evidence/2026-10-30-tof-cs-continuity-10.log) | 230 | 14e79c686cd1d02d1edd631d7829d71b2524045e0a3077761d67c839aaccff56 |
| [2026-10-30-tof-cs-d7-continuity-11.log](Tests/Evidence/2026-10-30-tof-cs-d7-continuity-11.log) | 537 | 51e8f5b1a5f120c9c4ab68543b79ee3468b0e50f29e85a03e492a4fdf59b5a22 |
| [2026-10-30-tof-hal-01.log](Tests/Evidence/2026-10-30-tof-hal-01.log) | 707 | dfab7ddaef706a1f37e19ff051efcd461096b2e73bd5d9d83c2edba3b84e550f |
| [2026-10-30-tof-hal-02.log](Tests/Evidence/2026-10-30-tof-hal-02.log) | 780 | f0a6d142150d863c695cbd02a5365c80d76a2acd0a6d7cc1c49e7935bcca20cb |
| [2026-10-30-tof-hal-03.log](Tests/Evidence/2026-10-30-tof-hal-03.log) | 1648 | 2b50d7e38c570ab5676a3c61a2c90a3846c5103c046dd2649b182d896aa6f2d5 |
| [2026-10-30-tof-hal-04.log](Tests/Evidence/2026-10-30-tof-hal-04.log) | 1604 | 8139e4e2730abe683826be543dfdb2499fcb8dfe13470fe62de04a41e7b21776 |
| [2026-10-30-tof-hal-05-cold-start.log](Tests/Evidence/2026-10-30-tof-hal-05-cold-start.log) | 1316 | cb1fccc26fc8dc747d60afd195ba8d0684e17c26d1562b2ee3759338dc6a2132 |
| [2026-10-30-tof-hal-06-warm-1mhz.log](Tests/Evidence/2026-10-30-tof-hal-06-warm-1mhz.log) | 1690 | b871b3e8d0ad160e62e1482e5d6f6ef1705b42f38bd823f1ba0f9eabd96dfff4 |
| [2026-10-30-tof-hal-07-gpio-trace.log](Tests/Evidence/2026-10-30-tof-hal-07-gpio-trace.log) | 1432 | efb30ac2f2a5ffec467aa06d1b4e44079a91d1126d96bfecd80f342bda419f50 |
| [2026-10-30-tof-hal-09-confirmed-pb12-pb4-warm.log](Tests/Evidence/2026-10-30-tof-hal-09-confirmed-pb12-pb4-warm.log) | 1027 | 78a0711117b2c72cb879c69deb5262d76d53c17d67ebaa65b7425c67c9aba040 |
| [2026-10-30-tof-hal-12-d7-cs-d5-irq.log](Tests/Evidence/2026-10-30-tof-hal-12-d7-cs-d5-irq.log) | 1882 | df2fa10dbff1283da5aa4f7a22343473f760b71c2a086dd1e546b41f6d9ed96d |
| [2026-10-30-tof-spi-scope-08.log](Tests/Evidence/2026-10-30-tof-spi-scope-08.log) | 583 | 8d4fd1e0f3a264a97435937e404a19732fdcfff1c3a8de2c8290e0c5042b09f1 |
| [2026-10-31-tof-board-identity-15.json](Tests/Evidence/2026-10-31-tof-board-identity-15.json) | 2274 | 07fe60621820d197acc2b05002740c7723e90533b638a2014548befe4282361e |
| [2026-10-31-tof-breakout-19-boot.log](Tests/Evidence/2026-10-31-tof-breakout-19-boot.log) | 410 | 85e2933b440fbcad67962267bc9ca3cb98896f260ba1f90e6fbb0ff7d40406f2 |
| [2026-10-31-tof-breakout-19-flash.log](Tests/Evidence/2026-10-31-tof-breakout-19-flash.log) | 1904 | 596edafa7f425407c0c53637be14a7ba24312a6a82c3eb4a5b4654714b8b8fc7 |
| [2026-10-31-tof-breakout-cs-22.log](Tests/Evidence/2026-10-31-tof-breakout-cs-22.log) | 550 | cafcdcb3e005b68f522563a2362994dc03978aead272af1e9f655023f151c368 |
| [2026-10-31-tof-clock-probe-17.log](Tests/Evidence/2026-10-31-tof-clock-probe-17.log) | 240 | aef17210eec2f70b416e170971db415b2454913fd39fb6b7c788ca067ad11311 |
| [2026-10-31-tof-clock-probe-17.log.metadata.json](Tests/Evidence/2026-10-31-tof-clock-probe-17.log.metadata.json) | 2565 | dbf78d41c1da4f7a25d4ebf24810dfc1dd5399741316ffdd604403d43b3bf94d |
| [2026-10-31-tof-clock-probe-17-flash.log](Tests/Evidence/2026-10-31-tof-clock-probe-17-flash.log) | 1904 | 680f8278007c9d8e59c7de30030598c4753cf035b422fbcbd4e8cf0c593222a6 |
| [2026-10-31-tof-hal-13-gpio-handoff-cold.log](Tests/Evidence/2026-10-31-tof-hal-13-gpio-handoff-cold.log) | 1882 | 449ba3ba810fecf187558bbd204a7d379d357ad807250e4dbd25ef37adc3aa50 |
| [2026-10-31-tof-hal-14-eeprom-50us-cold.log](Tests/Evidence/2026-10-31-tof-hal-14-eeprom-50us-cold.log) | 2032 | 9ab1381a3901ccb7b5319304ea8ac29e737b373a9ea2b0bbd3aa46b90804418d |
| [2026-10-31-tof-hal-20-new-breakout-hse.log](Tests/Evidence/2026-10-31-tof-hal-20-new-breakout-hse.log) | 1125 | 4a9e2caa1a3518749e309e7cdaa4a1fde8cef313996092f0e6ce8d9cc9183def |
| [2026-10-31-tof-hal-20-new-breakout-hse.log.metadata.json](Tests/Evidence/2026-10-31-tof-hal-20-new-breakout-hse.log.metadata.json) | 2553 | b74e05577bda4ab2b412acc9600012d48b9b8acd31ff4cb69f72881fde50b3b9 |
| [2026-10-31-tof-hse-clock-18-flash.log](Tests/Evidence/2026-10-31-tof-hse-clock-18-flash.log) | 1904 | 631ba2006e9a9a00ec50344d36cb33c48060cf91f1cd96bd62f9c074989782b6 |
| [2026-10-31-tof-hse-timer-start-18.log](Tests/Evidence/2026-10-31-tof-hse-timer-start-18.log) | 216 | d5243bb724a7dc387746f631eee8b1367ac87bef2e52e117a82241438a391130 |
| [2026-10-31-tof-pc8-registers-16.log](Tests/Evidence/2026-10-31-tof-pc8-registers-16.log) | 528 | bf4ffac4b9d99f21990ac1e91f12c39502ac448c8b5829975ca26641bf2b00a9 |
| [2026-10-31-tof-timer-start-15.log](Tests/Evidence/2026-10-31-tof-timer-start-15.log) | 216 | d5243bb724a7dc387746f631eee8b1367ac87bef2e52e117a82241438a391130 |
| [2026-11-02-imu-flow-recheck-30s.log](Tests/Evidence/2026-11-02-imu-flow-recheck-30s.log) | 207174 | 87c975c59c51eb6244f5b5851b87a266cff511f38f84cbbf863860adf87da78a |
| [2026-11-02-imu-flow-recheck-flash.log](Tests/Evidence/2026-11-02-imu-flow-recheck-flash.log) | 2814 | 4924c4c56574aeeafb0fee9c46f7783fcefae5b9d593830d2738ea9d04c10273 |
| [2026-11-02-imu-flow-recheck-summary.json](Tests/Evidence/2026-11-02-imu-flow-recheck-summary.json) | 3128 | d4afdd8d2b4cb7240315e860b1fd02f3497a2e8e9876252a2c950216db163dc7 |
| [2026-11-03-tof-cs-24.log](Tests/Evidence/2026-11-03-tof-cs-24.log) | 216 | d5243bb724a7dc387746f631eee8b1367ac87bef2e52e117a82241438a391130 |
| [2026-11-03-tof-cs-audit-29.log](Tests/Evidence/2026-11-03-tof-cs-audit-29.log) | 660 | af450210a4c83167c3028126b789a1a9ee5d2ec1d2048852cd1c9693b249ff75 |
| [2026-11-03-tof-cs-audit-29-flash.log](Tests/Evidence/2026-11-03-tof-cs-audit-29-flash.log) | 2766 | 466318b237f5e174fad1d63e579c1aab2620c6a784f71c010071a7f5e875a85d |
| [2026-11-03-tof-cs-audit-29-gpio.log](Tests/Evidence/2026-11-03-tof-cs-audit-29-gpio.log) | 1474 | f54afa752ce0013576ee37ff0d577e303cf4c9d992ec4f50c71b44fa60ae1e08 |
| [2026-11-03-tof-cs-reconnected-30.log](Tests/Evidence/2026-11-03-tof-cs-reconnected-30.log) | 157 | 3bde12a8fafe195d6892ea062ba49a1750c5061b3bf8123360101fb005c49477 |
| [2026-11-03-tof-diagnostic-23-boot.log](Tests/Evidence/2026-11-03-tof-diagnostic-23-boot.log) | 2139 | 227c619db18e3ae6c26159bd1196fa7678bf123925d2cc9624fa3c241f46c94d |
| [2026-11-03-tof-diagnostic-23-flash.log](Tests/Evidence/2026-11-03-tof-diagnostic-23-flash.log) | 2766 | e1db4be4696e9aefe1ffb108c5991355f013a600b6566e83e65c6f3aeb5188fa |
| [2026-11-03-tof-hal-25-fresh-power.log](Tests/Evidence/2026-11-03-tof-hal-25-fresh-power.log) | 1125 | 4a9e2caa1a3518749e309e7cdaa4a1fde8cef313996092f0e6ce8d9cc9183def |
| [2026-11-03-tof-hal-25-fresh-power.log.metadata.json](Tests/Evidence/2026-11-03-tof-hal-25-fresh-power.log.metadata.json) | 2548 | 210c0cb944ece026e5a51a1634205537a74fc91a079fbdb69d5cfbf47c0a33c9 |
| [2026-11-03-tof-pin-high-27.log](Tests/Evidence/2026-11-03-tof-pin-high-27.log) | 701 | 33b05c2c4b1caa7a14d24fd0730d58284d04063667a98d197e3d9c6c2aecc621 |
| [2026-11-03-tof-pin-high-27-flash.log](Tests/Evidence/2026-11-03-tof-pin-high-27-flash.log) | 2766 | 1eb690f8d4ddd497570ac48b28eeecd997d5b9263ea4f28a56fea32bacd4f7d3 |
| [2026-11-03-tof-scope-31-gpio.log](Tests/Evidence/2026-11-03-tof-scope-31-gpio.log) | 1474 | 3eb1ba06875a156be2eebac161b861088bf575dbf7907dd8431623592de2f159 |
| [2026-11-03-tof-scope-31-rehold.log](Tests/Evidence/2026-11-03-tof-scope-31-rehold.log) | 157 | 3bde12a8fafe195d6892ea062ba49a1750c5061b3bf8123360101fb005c49477 |
| [2026-11-03-tof-scope-31-state.log](Tests/Evidence/2026-11-03-tof-scope-31-state.log) | 1464 | 2602fdc80750287bdb148c7e6b9e9d17d8b6e8887417bb0435a0bdc665e44326 |
| [2026-11-03-tof-spi-26-reset-ready.log](Tests/Evidence/2026-11-03-tof-spi-26-reset-ready.log) | 410 | 85e2933b440fbcad67962267bc9ca3cb98896f260ba1f90e6fbb0ff7d40406f2 |
| [2026-11-03-tof-spi-28-reset-ready.log](Tests/Evidence/2026-11-03-tof-spi-28-reset-ready.log) | 480 | baac3dc94c77d771a6985d17149c95973411bb89f38d179d39da9fd9c1abe7b6 |
| [2026-11-03-tof-spi-32-scope.log](Tests/Evidence/2026-11-03-tof-spi-32-scope.log) | 694 | 93dea989ac6ee2c183a79b724a38d467d3cc82fa6cac390834706161c1e746c2 |
| [2026-11-03-tof-spi-32-scope.log.metadata.json](Tests/Evidence/2026-11-03-tof-spi-32-scope.log.metadata.json) | 2534 | fd3a7962b409b7c9ce26f326be763dff1327aa0fda48a7a95076c3619a9cf63b |
| [2026-11-03-tof-spi-33-retry-ready.log](Tests/Evidence/2026-11-03-tof-spi-33-retry-ready.log) | 660 | af450210a4c83167c3028126b789a1a9ee5d2ec1d2048852cd1c9693b249ff75 |
| [2026-11-03-tof-spi-34-gpio-spi-registers.log](Tests/Evidence/2026-11-03-tof-spi-34-gpio-spi-registers.log) | 2936 | 2d622fb0c3a35c7a9a48ca6674a7c9ddffcbf5673287a3cde984a59602a7a734 |
| [2026-11-03-tof-spi-34-scope-retry.log](Tests/Evidence/2026-11-03-tof-spi-34-scope-retry.log) | 694 | 93dea989ac6ee2c183a79b724a38d467d3cc82fa6cac390834706161c1e746c2 |
| [2026-11-03-tof-spi-34-scope-retry.log.metadata.json](Tests/Evidence/2026-11-03-tof-spi-34-scope-retry.log.metadata.json) | 2540 | fd6bc41b617aed19b8340ac4ad15ce6282eefa8be1cb0325655f03c394a5e63d |
