# Troubleshooting

Start with one [capture method](QUICKSTART.md#5-see-the-output) and a known firmware build. If a sensor has already streamed successfully, keep that capture as a baseline.

## Build and flash

| Symptom | Check |
| --- | --- |
| CMake cannot find the project or presets | Run `Get-Location` and confirm this is the firmware checkout's `BreadboardPrototype\NucleoMicrocontroller\Firmware` directory on `feature/uart-bringup` or the pinned revision. |
| CMake cannot find the compiler or Ninja | Run `Get-Command arm-none-eabi-gcc,arm-none-eabi-g++,cmake,ninja`. Add the tool directories to `PATH`, reopen PowerShell, and configure again. |
| Linker reports flash overflow | Verify the NUCLEO-F103RB linker script and use an existing preset with its size optimization. The tested builds were already close to the 128 KB limit. Inspect the linker map for growth. |
| ST-LINK appears but programming reports no target | For the Nucleo's own MCU, verify both CN2 jumpers are fitted and check target power. For the external PCB, check its supply, the SWD harness, and the [external target setup](HARDWARE.md#custom-pcb-bring-up). The ST-LINK probe name can show `NUCLEO-F103RB` while an external chip is connected. |
| A verified flash boots differently after reset | Fully power-cycle the Nucleo and ToF using the checked lab power sequence and containment. Confirm that the ELF corresponds to the desired text or MAVLink preset. |

## USB and serial

| Symptom | Check |
| --- | --- |
| No ST-LINK Virtual COM Port | Use a USB data cable, check Device Manager and the [Windows driver](https://www.st.com/en/development-tools/stsw-link009.html), and confirm that the board's USART2-to-ST-LINK solder bridges match its default configuration. [Nucleo user manual](https://www.st.com/resource/en/user_manual/dm00105823-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf#page=26) |
| COM port access denied or busy | Close QGroundControl, serial monitors, and other capture processes using that port. Recheck the assigned COM number after reconnecting. |
| ASCII detected by the MAVLink reader, or gibberish in a text monitor | Match the reader to the firmware preset. Use `capture_mavlink.ps1` for `MavlinkRelease`/`MavlinkDebug` and `capture_sensors.ps1` for `Release`/`Debug`. |
| Receiver environment is missing | Check `py -3 --version` and run `.\Tests\setup_mavlink.ps1` from the firmware directory. Keep the generated environment with its source checkout. |
| CRC errors or no decoded messages | Check 115,200 baud and 8N1, the selected port, and source ID 1/200. Use the [saved recording](TESTING.md#replay-a-saved-capture) to check the decoder independently of the bench setup. Compare steady-state errors with startup synchronization in the live summary. |

## Sensor data

| Symptom | Check |
| --- | --- |
| Flow reports wrong ID, or reads all zeroes | Check power at the PAW3902's 2.0 V and 3.3 V rails, common ground, reset, chip select, and continuity of SPI1. The expected identity is `49/01/B6` in hexadecimal. |
| Flow streams with quality 0 | Check scene illumination, texture, height, and lens clearance. In the text build, look for `TRACKING` and valid quality. |
| No `SCALED_IMU` or text output reports an I²C timeout | Check MPU6050 power, AD0 tied low for address `0x68`, and SDA/SCL pull-ups to 3.3 V. Inspect both I²C wires and ground. |
| Heartbeat and IMU arrive but `DISTANCE_SENSOR` is missing | Check ToF hardware and initialization in the text build. Confirm that the scene has a usable target inside the contained setup. MAVLink distance output requires fresh, valid SDK data, usable return quality, and an in-range sample. |
| ToF initialization repeatedly fails | Check regulated VDD and filtered VDDL at the module, the GND/GNDL return, SPI2 signal mapping, chip select on PA8, and IRQ pull-up on PB4. Restore both MCU and sensor power in the verified sequence after checks. Use the [ToF bring-up record](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/TOF_UPSTREAM_IMPORT_2026-11-05.md) for status codes and diagnostic history. |

See [hardware and wiring](HARDWARE.md) for the matching pinout. Include the board, commit, build preset, failing measurements, and a short log when sharing a problem.
