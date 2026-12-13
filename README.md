# ECE 480 Drone Sensor Module

ECE 480 Senior Design Team 5 developed a sensor module for a PX4-based navigation project. The bench prototype reads optical flow, time-of-flight distance, and inertial measurements, then streams them as MAVLink 2 messages over UART.

## Start here

| Guide | What it covers |
| --- | --- |
| [STM32 quick start](docs/QUICKSTART.md) | Get the firmware, install the Windows tools, build, flash, and capture telemetry. |
| [Hardware and wiring](docs/HARDWARE.md) | Nucleo pinout, sensor power, bench setup, and custom PCB bring-up. |
| [Firmware architecture](docs/FIRMWARE.md) | Sensor drivers, sampling, MAVLink messages, source layout, and memory budget. |
| [Testing guide](docs/TESTING.md) | Host tests, replay without hardware, live captures, and QGroundControl checks. |
| [Troubleshooting](docs/TROUBLESHOOTING.md) | Resolve build, SWD, serial, and sensor problems. |
| [Contributing](CONTRIBUTING.md) | Work from the appropriate branch and record reproducible test evidence. |

## Hardware targets

| Target | Parts | Status |
| --- | --- | --- |
| Breadboard prototype | NUCLEO-F103RB, PAW3902 optical flow, AFBR-S50LV85D rangefinder, MPU6050 IMU | All three sensor streams captured on the bench and displayed in QGroundControl. |
| Custom PCB | STM32F412CEU6, PAW3902, AFBR-S50LV85D, BMI323 IMU | Board-specific firmware, rail verification, and integration testing are pending. See [custom PCB bring-up](docs/HARDWARE.md#custom-pcb-bring-up). |

The firmware lives on [`feature/uart-bringup`](https://github.com/darnerwi/ECE-480-Drone/tree/feature/uart-bringup). The guides use [commit `b6cf66c`](https://github.com/darnerwi/ECE-480-Drone/commit/b6cf66c6d819498a71292cfd5483ec738f73f4bb) for reproducible Nucleo builds. The `main` branch contains the project guides and [custom PCB design files](PCBimplementation/).

On the Nucleo, `MavlinkRelease` sends binary telemetry at a nominal 10 Hz reporting cadence over USART2 at 115,200 baud. The `Release` preset sends readable `IMU`, `FLOW`, and `TOF` diagnostics on the same port. [MAVLink bench results](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/MAVLINK_BRINGUP.md)
