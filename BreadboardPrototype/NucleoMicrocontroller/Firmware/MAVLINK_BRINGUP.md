# Native MAVLink sensor demo — November 8, 2026

## Current result

The NUCLEO-F103RB is programmed with native MAVLink 2 output on **COM11,
115200 baud, 8N1**. The user confirmed a full MCU-and-sensor power cycle after
flashing. The first, covered 30-second pymavlink capture decoded **299 OPTICAL_FLOW_RAD,
299 SCALED_IMU, and 30 HEARTBEAT** messages: zero CRC failures, discarded bytes,
or estimated packet losses. Every flow integration interval was 100,000 us.

**This verifies the connection and encoding, not calibrated sensor performance.**
There were **no DISTANCE_SENSOR messages in that first capture** because no acceptable ToF range was
available. A nonhalting RAM snapshot showed SDK status 0, quality 30, amplitude
107, but a distance of 78,238 mm from the covered setup. This is beyond the
configured nominal 30 m limit and is deliberately omitted. The old text
wrapper could label such a value RANGING; that label alone was insufficient.

149 of those 299 flow windows had quality zero; 150 had positive quality. There
was no controlled rotation or tape-measure target in that capture. IMU gravity
was approximately 980 mg on Z. Gyro offsets were not calibrated. A pickup demo
must distinguish a successful connection from those remaining bench checks.

**After the covering tape was removed**, a 15-second capture decoded all four
message types: **149 each of flow, IMU and distance, plus 15 heartbeats**.
Every distance message reported **3.19 m**, quality 100. All flow intervals
were 100,000 us; 99 of 149 flow windows had zero quality. This run recorded
50 discarded startup bytes, including one CRC rejection, within its first
4.4 ms before synchronization; no estimated sequence losses followed.

An intermediate 30-second run with an entered expectation of 1.00 m produced
195 range records between 3.25 and 15.98 m. The user then clarified that
covering tape was on the ToF and removed it. Neither that run nor the stable
3.19 m run establishes accuracy. The user subsequently clarified that the
surface was **roughly 3 m away**, broadly consistent with 3.19 m, rather than
confirming a tape-measured 1.00 m target. The entered 1.00 m expectation was
therefore not established physical ground truth. Both
saved summaries say OUTSIDE_TOLERANCE against the entered 1.00 m value; the
physical ground truth and target conditions must be confirmed before treating
this as a sensor-calibration failure. No numerical correction was applied to
make the result fit the estimate. A precise tape comparison and controlled
X/Y rotation are still pending.

## Live terminal command

From the **repository root** (`Software/ECE-480-Drone`), run:

```powershell
.\BreadboardPrototype\NucleoMicrocontroller\Firmware\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 3600 -DisplayHz 2
```

From the **Firmware** folder, the shorter equivalent is:

```powershell
.\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 3600 -DisplayHz 2
```

Press **Ctrl+C** to stop and release COM11. Close the previous text capture or
VS Code Serial Monitor first. Binary MAVLink is decoded by this receiver;
`capture_sensors.ps1` is for the separate text build. Display throttling does
not drop logged packets. The receiver sends no commands and does not reset
the board. Its exit code indicates capture success, not calibrated readings;
check `sensor_checks`, `missing_message_types`, and bench statistics.

On another computer, install Python 3 and run once from Firmware:

```powershell
.\Tests\setup_mavlink.ps1
```

This installs the tested `pymavlink==2.4.49` and `pyserial==3.5` into the local
ignored `build/mavlink-venv` environment. No global package changes are needed.

## Message mapping

Frames use the standard common dialect, source **system 1 / component 200**,
MAVLink 2 framing, sequence numbers and CRC extras. There is no custom message
definition or signing. Multiple standard messages share one serial stream.

| Message | Rate | Meaning |
|---|---|---|
| HEARTBEAT | 1 Hz | Type ONBOARD_CONTROLLER, autopilot INVALID; peripheral is running |
| OPTICAL_FLOW_RAD | 10 Hz | Accumulated angular flow and corresponding gyro integrals in radians |
| SCALED_IMU | Up to 10 Hz | Fresh accelerometer in mg and gyro in mrad/s; no magnetometer |
| DISTANCE_SENSOR | Up to 10 Hz | Fresh accepted ToF range, rounded from mm to cm; omitted otherwise |

There are no receive commands, parameter microservice, estimator, velocity,
or flight-control functions. HEARTBEAT ACTIVE describes the running peripheral,
not the health of every sensor. Temperature is unavailable in this telemetry:
SCALED_IMU temperature is unset (0), and OPTICAL_FLOW_RAD uses INT16_MAX as an
unknown placeholder; do not interpret it as a real temperature.

`DISTANCE_SENSOR` advertises laser type 0, nominal min/max **1–3000 cm**,
orientation **25 (downward)**, unknown covariance 255, and SDK quality as a
percentage. Set the orientation to the physical mounting before vehicle use.
The 10–30,000 mm limits come from DS103 Table 6 and are conditional on target
and environment; they are not a measured accuracy claim.

A range needs a fresh sample, valid SDK frame status, nonzero amplitude,
quality greater than 1, and an in-range positive distance. No undocumented
0/65535 invalid-distance sentinel is fabricated. `OPTICAL_FLOW_RAD.distance`
stays **-1 (unknown)** because center-of-flow/ToF beam colocation has not been
verified. The independent distance message is still available when valid.

## Flow/gyro correctness and mounting

PAW3902 burst reads consume accumulated counts. Every new burst is observed
exactly once; the first burst establishes a baseline. Subsequent counts are
summed over the actual read-completion timestamp interval. Duplicate sequences
are ignored. Tracking faults, skipped sequences and excessive gaps rebaseline
instead of reusing stale motion. Weakest bright-mode-normalized SQUAL sets the
window quality; zero indicates invalid flow. No range-based flow scaling or
gyro subtraction is applied to the reported raw angular integrals.

The initial scale is **1/(11.914 × 39.3701) rad/count**, matching the current
PX4 PAW3902 driver. It remains provisional until rotation calibration. Flow
and IMU signed axis mappings are configurable in `App/Inc/MavlinkTelemetry.h`.
Defaults are identity sensor axes, based on the user's aligned-axis report.

The IMU and flow modules are on one large breadboard. They must remain fixed
relative to it and move together for a useful comparison. Gyro integration
uses timestamped samples over the same flow boundaries with zero-order hold,
rejecting gaps over 20 ms. Missing gyro is NaN, never invented zero. These are
host read-completion timestamps with 1 ms resolution, not hardware sample
synchronization; IMU polling phase and bias limit this bench comparison.

For pure rotation, corresponding flow/gyro integrals should have the same
sign and scale near +1 after mounting and scale are calibrated. Translation,
wrong axes, low texture, moving targets and loose mounting invalidate that
comparison. Do not treat a zero-motion capture as a passed rotation test.

## Bench demo, one check at a time

Keep direct and reflected laser light inaccessible using the lab's Class 3B
precautions until integration is verified. A successful software/HAL test does
not establish optical safety. Do not remove the cover on an open bench to do
a hand-over-sensor demo. Use an appropriate beam enclosure and target.

1. **Tape measure:** let the sensor see a matte target at a known distance in
   the contained setup. For an actual measured 1.00 m target, from Firmware:

   ```powershell
   .\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 30 -ExpectedDistanceM 1.00 -DistanceToleranceM 0.05
   ```

   Substitute the measured distance. The 5 cm tolerance is a demo acceptance
   choice, not a datasheet specification. At least 10 distinct valid samples
   are required; review mean, min/max, errors and rejected/missing data. Repeat
   at several distances and record no-target behavior separately.

2. **Rotation:** retain the containment and a stationary textured scene. With
   both modules fixed to the breadboard, rotate the complete assembly back
   and forth about X without significant translation, then repeat about Y:

   ```powershell
   .\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 30 -RotationAxis x -MinFlowQuality 40
   ```

   The summary provides sign agreement, flow/gyro slope, correlation and RMSE.
   It requires motion and multiple windows, and reports review-required rather
   than declaring calibration certified. Record assembly axes and conditions.

3. **Pickup demo:** show decoded live messages, the tape-target result and
   separate X/Y rotation captures. Keep the raw logs and state any incomplete
   checks. Protocol success alone is not a completed three-sensor bench demo.

## Builds, memory and tests

The original text output remains the default `Debug` / `Release` build.
For binary telemetry configure/build `MavlinkDebug` or `MavlinkRelease`:

```powershell
cmake --preset MavlinkRelease
cmake --build --preset MavlinkRelease
```

The new output directories are `build/MavDbg` and `build/MavRel`, keeping
Windows object paths short. `TELEMETRY_MAVLINK=ON` selects binary output.
All four presets build successfully. The linker now explicitly depends on
its linker script, so changing stack reservations triggers a relink.

| Build | Flash / 131,072 B | RAM region / 20,480 B |
|---|---|---|
| Text Debug and Release | 130,272 B | 7,600 B |
| MAVLink Debug and Release | 130,020 B | 7,336 B |

The binary build has only **1,052 bytes flash free**. RAM totals include a
**4 KB reserved stack** and 512-byte minimum heap; they exclude additional
dynamic SDK heap use. Peak stack/heap usage has not been measured. UART uses
a static 164-byte buffer, containing complete packets, retained until TX
completion. Maximum configured UART load is below 1,640 bytes/s at 10 Hz,
well within 115200 baud. Busy/error/timeout handling remains asynchronous.

Fresh software verification: **56 checks/scenarios passed**:

- Existing 26 application/IMU/flow scenarios.
- 11 native MAVLink integration, units, faults, rollover, quality and bounds
  scenarios plus 5 actual-application UART integration scenarios.
- 4 independent pymavlink wire/CRC/known-value checks and 10 receiver-analysis
  tests. Synthetic fixtures are not counted as physical measurements.

From Firmware:

```powershell
.\Tests\run_app_tests.ps1
.\Tests\run_mavlink_tests.ps1
.\build\mavlink-venv\Scripts\python.exe -m unittest discover -s Tests -p 'test_*mavlink*.py'
```

The flashed Release ELF SHA-256 is
`42E828166CDFDBE78044F1623CA1698FD00DA7BC053EB2CF5F0AB9CDB5041A67`.
The flash was download-verified on ST-LINK `0671FF495786534867181650` and the
user then confirmed both devices restarted. A backup of the pre-flash MCU
image is local at `build/hardware-tests/pre-mavlink-flash-2026-11-08.bin`.
After any future flash, fully power-cycle both MCU and sensor using the
checked sequence; MCU reset alone may leave the ToF EEPROM state stuck.

Evidence: [live summary](Tests/Evidence/2026-11-08-mavlink-live-30s.summary.json),
[decoded records](Tests/Evidence/2026-11-08-mavlink-live-30s.jsonl),
[raw packets](Tests/Evidence/2026-11-08-mavlink-live-30s.mavlink),
[flash log](Tests/Evidence/2026-11-08-mavlink-flash.log), and
[ToF RAM snapshot](Tests/Evidence/2026-11-08-mavlink-tof-snapshot.json).
RAM was read without halting; fields could update during the snapshot.
Additional records: [entered-1.00 m check](Tests/Evidence/2026-11-08-mavlink-tape-1m.summary.json)
and [capture after removal of the covering tape](Tests/Evidence/2026-11-08-mavlink-tape-removed-1m.summary.json).

## Primary references

- [MAVLink common messages](https://mavlink.io/en/messages/common.html#OPTICAL_FLOW_RAD)
  and [serialization](https://mavlink.io/en/guide/serialization.html).
- [PX4 optical flow validation and axis conventions](https://docs.px4.io/main/en/sensor/optical_flow).
- [PX4 PAW3902 implementation and nominal scale](https://github.com/PX4/PX4-Autopilot/blob/main/src/drivers/optical_flow/paw3902/PAW3902.cpp).
- [Broadcom AFBR-S50LV85D DS103](https://docs.broadcom.com/doc/AFBR-S50LV85D-DS).
- [ARK Flow reference](https://docs.arkelectron.com/products/sensor/ark-flow):
  same flow/ToF parts, different IMU and DroneCAN transport; not identical to
  this MPU6050 UART prototype.
