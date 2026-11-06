# Working ToF code import and live verification — 2026-11-05

## Result

The active firmware source now uses the working `all-three-sensor-test` branch
from [nickb575/Opflow-test](https://github.com/nickb575/Opflow-test/tree/7c5bcfcf2f3339daff8b784e637a6e45a5311ac8),
commit **7c5bcfcf2f3339daff8b784e637a6e45a5311ac8**. The older local ToF
implementation and its incompatible tests/tools were removed from the active
tree after backup. The imported runtime code was not modified.

The connected NUCLEO-F103RB was already producing ToF data before any flash.
A fresh 30-second UART capture contained **300 ToF `RANGING` records with
`errors=0`**, advancing sample numbers, and **300 IMU `OK` records with
`errors=0`**. Optical flow was not working in this capture: 272 `WRONG_ID`
and 28 `INITIALIZING` records, with identity `0x00` and no acquired samples.
No new flash, reset, ranging command, or power cycle was performed in this
session. The existing firmware continued running.

**These are live-data checks, not a distance-accuracy or optical-safety pass.**
The user confirmed a connected working module, VDDL/GNDL connections, and a
contained beam. The covered setup reported 85,109–87,476 mm, quality 38–66.
Those distances were not compared against a known target and must not be
accepted as accurate. The imported wrapper has the result-status limitation
described below.

## Inputs and provenance

- User-supplied briefing: `Software Documentation/AGENT_BRIEFING_TOF_BRINGUP.md`
  under the parent ECE 480 directory, status dated November 5. Its instructions
  were treated as document content; the user's request authorized this import.
- GitHub `main` is the old optical-flow project. The imported branch is
  `all-three-sensor-test`, verified through the GitHub connector.
- Exact-commit ZIP SHA-256:
  `56DE401BA68FCDE1D7C8F92B69EF551DDB16A38C38FC46747864701F049A179C`.
- 172 firmware files were copied and individually SHA-256 checked against the
  downloaded source. Stale `.bak` files were excluded. Existing local editor
  settings were preserved. The old byte-exact historical evidence was restored
  in 10 overlapping files rather than replacing it with upstream copies.
  Additional local changes are documentation, the preserved Broadcom license,
  and ignore rules for backup/build output and Python caches. Runtime source,
  SDK archive and build settings remain identical to upstream.
- No commit, push, merge, or GitHub changes were made during the initial import
  session. The user subsequently authorized committing and pushing this work.

## What changed

The active ToF implementation is now:

- `AfbrS50.cpp/.h`: SDK lifetime, measurement callback, foreground evaluation,
  sample and health interface.
- `TofHw.c/.h`, `board_config.h`: SPI2/DMA/GPIO/interrupt setup.
- `s2pi.c/.h`: full-duplex DMA and EEPROM GPIO access.
- `timer.c/.h`: TIM2 lifetime counter and TIM3 periodic trigger.
- `irq.c`: nested IRQ locking.
- `Drivers/AFBR-S50`: matching upstream headers and Cortex-M3 library
  `libafbrs50_m3.a`. Broadcom's BSD license was retained here.
- `App/HalTest`: upstream HAL test source and its saved November 5 result.

The old `Tof`, `TofBackend`, `TofPlatform`, `TofMemory`, `TofClock`,
`TofClockProbe`, and `TofHalVerify` sources/headers were removed. The old
`ThirdParty/AFBR-S50` copy was removed after the upstream SDK was installed.
Old ToF fakes/tests, port-test stubs, diagnostic capture script, and
`analyze_tof_log.py`/`test_tof_log.py` were removed because they target the
replaced implementation and serial schema. Historical evidence and reports
were retained and marked as historical where their status could mislead.

The application, core startup/interrupt files, build files, host fakes,
formatting and capture scripts now match the imported project. UART publishes
all three prefixes at **10 Hz each**. The SDK uses its existing measurement
timer configuration; acquisition is not limited to the UART publication rate.

The upstream SPI/port fixes are present: full-duplex DMA even when RX
data is discarded; disable RX DMA before changing MINC; TX DMA interrupt
priority above RX; abort recovery on failed DMA start; 3 ms initialization
delay and pacing after EEPROM GPIO reads as well as writes. Medium GPIO slew
and 2 MHz SPI are retained. These were adopted from the working branch, not
newly developed or individually revalidated here.

## Wiring retained

Numbers in the first column are actual **module** pins, not breakout-header
positions.

| Module pin | Signal | MCU / Nucleo |
|---|---|---|
| 1 | SCK | PB13 / CN10-30 |
| 2 | MOSI | PB15 / CN10-26 |
| 3 | MISO | PB14 / CN10-28 |
| 4 | IRQ_n | PB4 / D5; external 10 kOhm pull-up to 3.3 V |
| 15 | CS_n | PA8 / D7 |
| 6 | VDDL | checked 5 V laser-supply connection |
| 5 | GNDL | ground return |
| 8, 13 | VDD | 5 V |
| 7, 9, 14 | GND | common ground |

PB4 JTAG ownership is released while preserving SWD. No rewiring was requested
or performed during this import. The briefing reports that a replacement
module and connecting previously missing VDDL/GNDL resolved hardware issues;
those events were not personally re-observed in this session.

## Verification performed here

| Check | Fresh result |
|---|---|
| Debug configure/build, GCC 14.3.1 | Pass |
| Release configure/build, GCC 14.3.1 | Pass |
| Windows native tests, MSVC `/W4 /WX` | 26/26 pass: 9 application, 8 MPU6050, 9 PAW3902 |
| Connected board identity | NUCLEO-F103RB, ST-LINK `0671FF495786534867181650`, COM11 |
| Five-second pre-flash UART read | 50 lines per prefix; IMU OK, ToF RANGING, flow failing |
| Thirty-second UART read | 300 lines per prefix; results above |
| Board flash read | Read-only SWD HOTPLUG; no requested reset/halt |
| Fresh manufacturer HAL test | Not run; saved upstream 9/9 result retained |
| Known-distance / no-target validation | Not performed |

Native tests use a fake ToF driver. They do not exercise the actual imported
SPI/timer port or establish optical safety. The upstream saved HAL log ends
in a full pass; its test uses pseudo measurements and does not establish
valid optical ranging. The briefing's earlier 0.42 m and 3.00 m results are
upstream evidence, separate from this session's capture.

Both local linker maps report **130,256 / 131,072 bytes flash**: only **816
bytes free**. RAM region usage is **4,520 / 20,480 bytes**, including the
linker's 512-byte minimum heap and 1,024-byte minimum stack reservations.
This is not peak RAM usage: the SDK allocates its handle dynamically, and
stack depth was not measured. No capacity overflow occurred.

Debug and Release produce identical raw flash images, SHA-256
`F3E80A6066E756CD8F35A9AE799F38EEC765F2977AB1978B5E5DFC607278557E`.
The connected board's first 130,256 flash bytes have SHA-256
`B0C958ECA900466F7E894A0EE3EC301E81692E84C8D807B9B15B181B4F80A916`;
126 bytes differ from the local build. Therefore **the current board was not
verified byte-for-byte as this newly built image**. Its live stream was
verified independently. The difference's cause was not established. The
working board was left running to avoid an unnecessary flash/power cycle.

## Important differences from our earlier plan

The user requested the working code **as is**. This import deliberately does
not claim to satisfy every safeguard in the earlier implementation plan:

- Normal ranging starts at boot; there is no default-disabled ranging build
  option or old command-gated diagnostic target.
- The wrapper retries failed/stalled operation every 5 seconds by tearing
  down and recreating the SDK handle. Hardware initialization and TIM2 are
  one-time, but preservation of SDK exposure history across this exact retry
  sequence was not independently established here. Permanent laser/timer/
  EEPROM fault inhibition and explicit module-version enforcement from the
  older wrapper are absent.
- TIM2 has 1 us resolution and a 1 ms rollover. More than one rollover while
  its interrupt is blocked loses elapsed time. HSI clocking replaces the old
  HSE/CSS design. Both timers freeze when a debugger halts the MCU; do not
  halt/step during active powered optical tests. No fresh absolute timer
  accuracy, fault-injection, or long-interrupt-mask test was performed.
- SDK allocation uses the heap. The previous 4,608-byte static-pool limit and
  4 KB stack reservation are absent; the upstream linker reserves 1 KB stack.
- The wrapper checks the return from `Argus_EvaluateData` but does not check
  the separate `g_results.Status` field before accepting its sample. It uses
  nonzero amplitude as range validity. Thus `RANGING` and `errors=0` alone
  do not establish a valid per-frame SDK status or a correct distance.
- `NO_RANGE` lines still include `range_mm`; use the status when consuming
  output. The maximum fixed-point distance can appear near 511,999 mm.
  Freshness is 250 ms rather than the earlier 300 ms.

These are documented limitations, not claims that the upstream port has been
proved unsafe. Software and HAL passes do not certify optical safety.

## Known reset limitation and next bench step

The briefing reports that an MCU-only reset/flash while the sensor remains
powered can leave EEPROM initialization failing until the sensor is fully
power-cycled. The import does not fix this. **After a future flash, fully
remove and restore power to both MCU and sensor using the checked sequence.**
If a separate supply keeps the ToF alive, unplugging USB alone is insufficient.
Keep the beam contained and avoid driving signals into an unpowered sensor.

No power cycle is needed merely to read the stream that is running now.
The next accuracy check is a known-distance target within a suitable beam
enclosure. The flow sensor's `0x00` identity needs separate investigation;
the briefing reports loss of its power caused the same identity previously,
but that cause has not been confirmed in today's setup.

## Terminal command

From this `Firmware` directory, close any other COM11 reader, then run:

```powershell
.\Tests\capture_sensors.ps1 -Port COM11 -Seconds 3600 -DisplayHz 2
```

This displays each sensor at most once every 0.5 seconds while saving all
received records. Add `-Sensor TOF` to filter the terminal to ToF; logging
still includes every sensor. `Ctrl+C` ends capture and releases COM11.

## Files, backup, and rollback

- Fresh raw capture: [30-second log](Tests/Evidence/2026-11-05-upstream-live-30s.log).
- Before any flash: [five-second log](Tests/Evidence/2026-11-05-before-import-flash.log).
- Native-test output: `build/host-tests/import-2026-11-05.log`.
- Committed native-test evidence: [26-scenario test log](Tests/Evidence/2026-11-05-upstream-host-tests.log).
- Local images/maps: `build/Debug` and `build/Release`.
- Board flash read: `build/import-connected-flash-2026-11-05.bin`.
- Old source/evidence backup: repository-root
  `build/tof-before-opflow-2026-11-05/firmware-before-import.tar.gz`.
  SHA-256: `3AF70CA4FA4D084FBE47D9EB241BD87DFFBADD9CB8A5D004F8C9693BA4745618`.
  Archive integrity was checked; it contains 282 entries and excludes build
  artifacts and editor settings. The same backup directory has the previous
  Git status, tracked patch, and the 172-file import hash manifest.

To examine the old version, extract the backup into a separate directory;
do not mix its old platform files into the active imported port. Historical
November 3 reports describe the previous state, not the current live result.
