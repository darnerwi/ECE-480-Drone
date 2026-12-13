# Firmware testing and validation

Run the commands from `BreadboardPrototype\NucleoMicrocontroller\Firmware` on the firmware checkout described in the [quick start](QUICKSTART.md). The steps build the target, exercise the host-side code, and decode bench telemetry.

## Host tests

Build at least the preset you plan to flash. Run the C++ and Python suites with the [required tools installed](QUICKSTART.md#2-install-and-check-the-tools).

```powershell
cmake --preset MavlinkRelease
cmake --build --preset MavlinkRelease
.\Tests\run_app_tests.ps1
.\Tests\run_mavlink_tests.ps1
.\Tests\setup_mavlink.ps1
.\build\mavlink-venv\Scripts\python.exe -m unittest discover -s Tests -p 'test_*mavlink*.py'
```

| Suite | Expected at the tested revision |
| --- | --- |
| `run_app_tests.ps1` | 26 application, MPU6050, and PAW3902 scenarios pass. |
| `run_mavlink_tests.ps1` | 11 encoder and 5 application/UART scenarios pass. |
| Python discovery | 14 packet-decoding and receiver-analysis tests pass. |

The C++ tests exercise the application against simulated sensor transports and HAL calls. Use the bench checks below for electrical behavior and physical measurements.

## Replay a saved capture

After receiver setup, decode the saved 15-second three-sensor recording without connecting hardware.

```powershell
.\build\mavlink-venv\Scripts\python.exe Tests/capture_mavlink.py --input Tests/Evidence/2026-11-08-mavlink-tape-removed-1m.mavlink --output build/hardware-tests/mavlink-replay.jsonl
```

Expect **149** decoded packets of each sensor type and **15** heartbeats for source 1/200. The capture included 99 flow messages with quality 0 and one CRC rejection during startup synchronization. The file replay reads as fast as the host can process it. Use the saved live summary for elapsed time and receive rates. [Original live capture summary](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Tests/Evidence/2026-11-08-mavlink-tape-removed-1m.summary.json)

## Live bench checks

Use the [wired and beam-contained bench setup](HARDWARE.md#nucleo-bench-setup) and [serial capture commands](QUICKSTART.md#5-see-the-output). Save a 30-second capture. Read its `.summary.json` for message counts, missing types, CRC failures, estimated sequence gaps, and quality. The receiver can exit successfully after decoding a partial set of sensors, so check each expected type.

| Check | What to observe |
| --- | --- |
| Serial link | Heartbeats near 1 Hz and sensor messages near 10 Hz when readings are available. Check that timestamps advance during the run. |
| Optical flow | With a well-lit textured surface, move the assembly along each axis and observe the corresponding flow response. Check that nonzero flow quality appears. |
| Range | Use a matte target at a measured distance within the contained setup. Compare distinct valid samples to the measured distance. Verify that a no-target condition suspends distance output. |
| IMU | Check that stationary acceleration magnitude is near 1 g. Rotate the assembly and observe the relevant gyro axes. |
| Flow and gyro timing | With both sensors fixed to the same assembly, compare signed X and Y integrals in separate controlled rotation runs. Record orientation and target conditions. |

For a **measured 1.00 m target**, the range helper can compare readings with a **5 cm bench tolerance**. Substitute the measured distance and the tolerance for your test.

```powershell
.\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 30 -ExpectedDistanceM 1.00 -DistanceToleranceM 0.05
```

For a controlled rotation check, start an X-axis capture and repeat with `-RotationAxis y`. Move the complete assembly with minimal translation. Review the reported sign agreement and errors for usable flow windows. [Rotation procedure and limitations](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/MAVLINK_BRINGUP.md#flowgyro-correctness-and-mounting)

```powershell
.\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 30 -RotationAxis x -MinFlowQuality 40
```

The archived 15-second run reported a stable **3.19 m** against an approximately 3 m scene. The original operator-entered 1 m value was unverified. Use a fresh measured target to establish accuracy. Final calibration, flight-controller fusion, and hover performance require their own test evidence. [Bench observations and open checks](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/MAVLINK_BRINGUP.md#current-result)

## QGroundControl and PX4

Close the capture program before opening the same COM port in QGroundControl. For a direct USB check, add a **Serial** link under **Settings → Comm Links** for the ST-LINK COM port at **115,200 baud**, with flow control off. Connect the link and open **Analyze Tools → MAVLink Inspector** to check received `OPTICAL_FLOW_RAD`, `DISTANCE_SENSOR`, and `SCALED_IMU` fields and their rates. If QGroundControl does not show the standalone peripheral, use the serial capture tool to inspect its stream and repeat the inspector check in the PX4-connected session. [QGroundControl Comm Links](https://docs.qgroundcontrol.com/master/en/qgc-user-guide/settings_view/comm_links.html) · [QGroundControl MAVLink Inspector](https://docs.qgroundcontrol.com/master/en/qgc-user-guide/analyze_view/mavlink_inspector.html)

For PX4 integration, record the controller model, PX4 version, serial port and baud rate, and estimator settings used. Check the PX4 logs for accepted sensor inputs and estimator fusion. [PX4 serial configuration](https://docs.px4.io/main/en/peripherals/serial_configuration.html) · [PX4 estimator setup](https://docs.px4.io/main/en/advanced_config/tuning_the_ecl_ekf#optical-flow)

## Save or share a bench run

Keep the `.mavlink`, `.jsonl`, and `.summary.json` together. Record the hardware revision, firmware commit and preset, sensor mounting, target distance, and what actually passed. The source checkout also includes a script to package the MAVLink demo locally. Run it with the ARM toolchain on `PATH`. The script builds a release image and writes an archive under `build/`. [Demo packaging and contents](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Tests/Package/README.md)

```powershell
.\Tests\package_mavlink_demo.ps1 -PackageName ECE480-MAVLink-bench
```
