# ECE 480 MAVLink sensor demo

This bundle contains the STM32F103RB firmware, its buildable source snapshot,
the pymavlink receiver, protocol details, and recorded bench evidence.
The board was already programmed and download-verified with this MAVLink
Release image. You do not need to reflash it just to view the data.

## Start the live readout

Extract the ZIP, open PowerShell in the extracted `MAVLinkDemo` folder, and
close any other reader of COM11. On a new PC, install Python 3 (3.13 was used
for verification), then run setup once. Setup needs internet access to install
the pinned receiver dependencies into a local virtual environment:

```powershell
.\Firmware\Tests\setup_mavlink.ps1
.\Firmware\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 3600 -DisplayHz 2
```

The receiver displays each message type up to twice per second and logs every
received packet. Press **Ctrl+C** to stop and release the port. JSONL, original
binary `.mavlink` bytes, and a `.summary.json` file are written under
`Firmware/build/hardware-tests`. The receiver is read-only and sends no
commands or resets. An exit code of zero means capture succeeded, not that
the sensors have passed calibration.

## Standard messages

One native MAVLink 2 common-dialect stream is sent over **COM11, 115200 baud,
8N1**, source **system 1 / component 200**:

| Message | ID | Nominal output | Data |
|---|---|---|---|
| OPTICAL_FLOW_RAD | 106 | 10 Hz | Flow integrals and matching gyro integrals in radians; actual integration interval and flow quality |
| DISTANCE_SENSOR | 132 | Up to 10 Hz | Fresh accepted ToF distance in centimetres and signal quality |
| SCALED_IMU | 26 | Up to 10 Hz | Acceleration in mg and angular rate in mrad/s |
| HEARTBEAT | 0 | 1 Hz | The sensor peripheral is running |

`DISTANCE_SENSOR` is omitted when the range is stale, invalid, or outside the
configured nominal 1–3000 cm limits. Its downward orientation is 25 and its
unknown covariance is 255. Flow quality zero marks an invalid window; missing
gyro is NaN. The `distance` field inside `OPTICAL_FLOW_RAD` stays -1 because
ToF/flow optical colocation has not been confirmed; the independent
`DISTANCE_SENSOR` message carries the range. Temperature and magnetometer
values are not measured by this telemetry; see the contract for placeholders.

`MESSAGE_CONTRACT.json` specifies fields, units, IDs, CRC extras and validity
rules. `Firmware/App/Src/MavlinkTelemetry.cpp` implements the packing. The
firmware accumulates every new flow burst once rather than transmitting only
the latest motion delta. `Firmware/MAVLINK_BRINGUP.md` contains full details.

## What was verified

- 56 software checks/scenarios passed: existing sensor/application tests,
  native MAVLink and UART tests, independent pymavlink byte/CRC checks, and
  receiver analysis tests. Debug and Release text/MAVLink builds pass.
- The latest 15-second physical capture decoded 149 messages from each sensor
  and 15 heartbeats. ToF reported 3.19 m with quality 100. The user estimated
  the viewed surface was roughly 3 m away; it was not measured precisely.
- That capture had one CRC rejection while synchronizing in its first 4.4 ms
  and no estimated sequence losses afterward. Earlier 30-second captures had
  no CRC failures. 99 of the latest 149 flow windows had zero quality.
- Precise tape/ruler accuracy, flow scale/sign calibration, gyro bias and
  controlled X/Y rotation checks remain pending. The user deferred further
  motion testing. These records do not establish flight readiness or optical
  safety.

The preserved summaries for the files named `tape-1m` and `tape-removed-1m`
say OUTSIDE_TOLERANCE against an entered 1.00 m expectation. The user later
clarified that adhesive covering tape had been on the sensor and that the
actual surface was approximately 3 m away. Those file names and entered
expectations are historical inputs, not established tape-measured distances.
No scale or offset was changed to force a match.

## Bench demo

Use the lab's Class 3B precautions while integration remains unverified.
Keep the direct beam and reflections inaccessible to eyes, including during
rotation. The firmware starts ranging automatically after boot. Software
passes do not certify eye safety. Keep all power and signal sequencing within
the supplied datasheet requirements.

With a genuinely tape-measured 1.00 m target in a suitable enclosure:

```powershell
.\Firmware\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 30 -ExpectedDistanceM 1.00 -DistanceToleranceM 0.05
```

Substitute the actual measured distance. The 5 cm tolerance is a demo choice,
not a claimed datasheet specification. At least ten distinct accepted range
samples are required for the tape summary.

For the deferred rotation check, fix the IMU and flow module to the same rigid
assembly, use a stationary textured scene, maintain beam containment, and
rotate about the IMU's marked X axis; repeat for Y:

```powershell
.\Firmware\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 30 -RotationAxis x -MinFlowQuality 40
```

Compare same-window flow/gyro integrals. The receiver reports sign agreement,
slope, correlation and RMSE, and does not declare calibration certified. The
nominal PAW3902 radians/count and identity axis mapping remain provisional.

## Prebuilt image and rebuilding

`Prebuilt/firmware.elf` embeds flash addresses. `Prebuilt/firmware.bin` must be
written at **0x08000000**. Both target the NUCLEO-F103RB and the documented
PA8/D7 CS, PB4/D5 IRQ and PB13/PB14/PB15 SPI2 wiring. They are not generic
images for other MCUs or boards. The map is included for memory review.

The Release image occupies 130,020 of 131,072 flash bytes, leaving only 1,052
bytes. The linker RAM region total is 7,336 of 20,480 bytes, including a 4 KB
stack reservation and 512-byte minimum heap; dynamic SDK heap use is extra.
This is not a measured peak-RAM figure. After any future flash, fully remove
and restore power to both MCU and sensor using the checked sequence. A
separately powered sensor needs its own power removed; an MCU-only reset may
leave ToF EEPROM initialization stuck.

The source is a buildable snapshot, not a promise of byte-identical output
with different compilers or paths. The verified toolchain used GNU Arm GCC
14.3.1, CMake 4.4.0 and Ninja 1.13.2. Put those tools on PATH, open PowerShell
in `Firmware`, and explicitly select the MAVLink preset:

```powershell
cmake --preset MavlinkRelease
cmake --build --preset MavlinkRelease
```

Default `Debug` and `Release` still select text output. Native C++ tests
additionally require Visual Studio C++ Build Tools on Windows. Python-only
receiver analysis can also run on other platforms with an appropriate serial
port and Python environment; the supplied setup wrappers are Windows-specific.

`MANIFEST.json` records file sizes, SHA-256 hashes and source/image provenance.
The manifest's source base commit and uncommitted-changes flag describe the
checkout when the bundle was created; per-file hashes identify its actual
contents. Local build artifacts, virtual environments, editor settings and Git credentials/history
are excluded. Broadcom, ST and PX4 license notices are retained with source.

Protocol reference: https://mavlink.io/en/messages/common.html
