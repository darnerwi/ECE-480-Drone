# Firmware architecture

The tested prototype builds C11 and C++17 for the STM32F103RB using the STM32Cube F1 HAL and GNU Arm GCC. An STM32CubeMX configuration, the HAL and CMSIS sources, and the Broadcom Cortex-M3 library are in the firmware checkout. [Firmware source at the tested revision](https://github.com/darnerwi/ECE-480-Drone/tree/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware) · [Build configuration](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/CMakeLists.txt)

```mermaid
flowchart LR
    Flow["PAW3902 optical flow"] -->|SPI1| MCU["STM32F103RB application"]
    Range["AFBR-S50LV85D rangefinder"] -->|SPI2 and IRQ| MCU
    IMU["MPU6050 IMU"] -->|I2C1| MCU
    MCU -->|USART2| Probe["Onboard ST-LINK"]
    Probe -->|USB Virtual COM Port| Host["PC telemetry capture"]
```

## Sampling and transport

- The application services the three drivers in its main loop. The MPU6050 driver polls data-ready and uses interrupt-driven I²C transfers. The PAW3902 driver reads motion bursts over SPI1 and tracks whether the scene supports valid flow.
- The Broadcom Argus SDK initializes the rangefinder and reads its factory calibration over the carrier interface. The platform layer supplies SPI2 transfers, the measurement-ready interrupt, and SDK timing through TIM2 and TIM3. Keep the board clock, timer settings, and SDK hardware and software requirements aligned when porting this code. [ToF platform notes](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/TOF_UPSTREAM_IMPORT_2026-11-05.md) · [Broadcom integration requirements](https://docs.broadcom.com/doc/AFBR-S50LV85D-DS#page=6)
- The MAVLink encoder accumulates new flow deltas and integrates time-stamped gyro samples over corresponding windows. Flow scaling and axis alignment still need a controlled rotation check. The application checks the MCU cycle counter for a nominal 100 ms transmit interval, skips missed intervals, and uses interrupt-driven USART2 transmission. [Application scheduler](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/App/Src/App.cpp) · [MAVLink integration details](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/MAVLINK_BRINGUP.md)

## MAVLink 2 messages

The binary build sends the common dialect on USART2 at **115,200 baud, 8N1**, with source **system 1 / component 200**. The nominal reporting cadence refers to the serial publication schedule. Each sensor acquires measurements on its own schedule.

| Message | Prototype rate | Payload |
| --- | --- | --- |
| `HEARTBEAT` | 1 Hz | The sensor peripheral is running. |
| `OPTICAL_FLOW_RAD` | 10 Hz | Integrated X/Y flow, integration time, quality, and matching gyro integrals when available. Quality 0 marks invalid flow. |
| `DISTANCE_SENSOR` | Up to 10 Hz | Fresh, valid range in centimeters. The encoder omits unacceptable samples. |
| `SCALED_IMU` | Up to 10 Hz | Fresh accelerometer values in mg and angular rates in mrad/s. |

The distance in `OPTICAL_FLOW_RAD` uses the unknown value `-1`. Range arrives separately through `DISTANCE_SENSOR`. The firmware sends measurements for inspection and integration. Confirm estimator use on PX4 with estimator logs. [Firmware message contract](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Tests/Package/MESSAGE_CONTRACT.json) · [MAVLink common messages](https://mavlink.io/en/messages/common.html) · [PX4 optical flow integration](https://docs.px4.io/main/en/sensor/optical_flow)

## Source layout

| In the firmware checkout | Responsibility |
| --- | --- |
| [`Core/`](https://github.com/darnerwi/ECE-480-Drone/tree/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Core) and the [`.ioc`](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/ECE_480_Optical_Flow_Prototype.ioc) | STM32 startup, clock, HAL initialization, interrupts, and CubeMX hardware configuration. |
| [`App/Src/`](https://github.com/darnerwi/ECE-480-Drone/tree/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/App/Src) and [`App/Inc/`](https://github.com/darnerwi/ECE-480-Drone/tree/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/App/Inc) | Main loop, drivers and bus adapters, ToF platform code, and MAVLink telemetry. |
| [`Drivers/`](https://github.com/darnerwi/ECE-480-Drone/tree/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Drivers) | ST HAL, CMSIS, and the AFBR-S50 SDK with their license notices. |
| [`Tests/`](https://github.com/darnerwi/ECE-480-Drone/tree/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Tests) | C++ and Python tests, capture scripts, packaging, and saved bench evidence. |
| [`CMakePresets.json`](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/CMakePresets.json) and [`STM32F103xx_FLASH.ld`](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/STM32F103xx_FLASH.ld) | Build variants and target memory layout. |

The confirmed build used **130,020 of 131,072 bytes of flash** for MAVLink and **130,272 bytes** for text. The linker reports **7,336 bytes** of RAM for MAVLink and **7,600 bytes** for text, including the reserved stack and minimum heap. Review the map when changing libraries or compiler settings. Measure runtime stack and heap peaks separately if needed. [Memory and build evidence](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/MAVLINK_BRINGUP.md#builds-memory-and-tests)
