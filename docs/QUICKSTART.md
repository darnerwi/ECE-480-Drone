# STM32 quick start

This guide builds and runs the three-sensor firmware on a **NUCLEO-F103RB** using Windows PowerShell. The [testing guide](TESTING.md#replay-a-saved-capture) also has a hardware-free check.

## 1. Get the source

Install Git for Windows. From your projects directory, clone the firmware branch and enter the firmware folder. [Git for Windows](https://git-scm.com/install/windows)

```powershell
git clone --single-branch --branch feature/uart-bringup https://github.com/darnerwi/ECE-480-Drone.git ECE-480-Drone-firmware
Set-Location .\ECE-480-Drone-firmware\BreadboardPrototype\NucleoMicrocontroller\Firmware
```

Check out the tested revision to reproduce the results in this guide. Run the remaining commands from this `Firmware` directory.

```powershell
git switch --detach b6cf66c6d819498a71292cfd5483ec738f73f4bb
```

## 2. Install and check the tools

- **Build.** Install GNU Arm Embedded GCC for C and C++, available through STM32CubeCLT, plus CMake 3.22 or later and Ninja. The verified build used GNU Arm GCC 14.3.1, CMake 4.4.0, and Ninja 1.13.2. Add the directories containing the tools' executables to `PATH` and open a new PowerShell window. [STM32CubeCLT](https://www.st.com/en/development-tools/stm32cubeclt.html) · [CMake](https://cmake.org/download/) · [Ninja](https://ninja-build.org/)
- **Program and read serial data.** Install STM32CubeProgrammer and the Windows ST-LINK USB driver. The Nucleo has an onboard ST-LINK programmer and virtual COM port. [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) · [ST-LINK USB driver](https://www.st.com/en/development-tools/stsw-link009.html)
- **Decode MAVLink.** Install Python 3 with the Windows `py` launcher. The receiver setup was verified with Python 3.13.4 and installs pinned dependencies in a local virtual environment. [Python for Windows](https://docs.python.org/3/using/windows.html) · [Receiver dependencies](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Tests/requirements-mavlink.txt)
- **Run C++ host tests.** Install Visual Studio or Visual Studio Build Tools with the Desktop development with C++ workload. The firmware itself builds with GNU Arm GCC. [Microsoft C++ tools](https://learn.microsoft.com/en-us/cpp/build/vscpp-step-0-installation)

```powershell
arm-none-eabi-gcc --version
arm-none-eabi-g++ --version
cmake --version
ninja --version
py -3 --version
cmake --list-presets
```

## 3. Build the firmware

```powershell
cmake --preset MavlinkRelease
cmake --build --preset MavlinkRelease
```

The file to program is `build\MavRel\ECE_480_Optical_Flow_Prototype.elf`. The linker prints flash and RAM usage and saves a map in the same folder.

| Preset | Serial output | Build directory |
| --- | --- | --- |
| `MavlinkRelease` | MAVLink 2 | `build/MavRel` |
| `MavlinkDebug` | MAVLink 2 with debug symbols | `build/MavDbg` |
| `Release` | Text diagnostics | `build/Release` |
| `Debug` | Text diagnostics with debug symbols | `build/Debug` |

Use the same configure and build commands with the desired preset name. Every preset emits `ECE_480_Optical_Flow_Prototype.elf`. [CMake presets](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/CMakePresets.json)

## 4. Program the onboard STM32

If the Nucleo is already running the desired build, proceed to capture. For a new flash, use the [wired bench setup and beam containment](HARDWARE.md#nucleo-bench-setup) before powering the sensor.

1. With power off, fit both **CN2 jumpers** for the Nucleo's onboard STM32 and keep the external **CN4** header clear. If USB powers the Nucleo, fit **JP5 across pins 1 and 2 (U5V)**. Connect a USB data cable to the ST-LINK connector. [Nucleo user manual, sections 7.4 and 7.5](https://www.st.com/resource/en/user_manual/dm00105823-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf#page=18)
2. Open STM32CubeProgrammer. Select **ST-LINK**, select **SWD**, and connect. The NUCLEO-F103RB target reports device ID `0x410` and 128 KB of flash. [Original programming log](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Tests/Evidence/2026-11-08-mavlink-flash.log)
3. In **Erasing & Programming**, select the ELF from the build directory, enable programming verification, and start programming. Confirm that the download and verification pass before disconnecting the programmer. [STM32CubeProgrammer user manual](https://www.st.com/resource/en/user_manual/um2237-stm32cubeprogrammer-software-description-stmicroelectronics.pdf)
4. Fully remove and restore power to both the Nucleo and the ToF module using the checked bench power sequence. Include the independent sensor supply if one is fitted. A reset of the MCU alone can leave the ToF module stuck during initialization. [Post-flash notes](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/MAVLINK_BRINGUP.md)

## 5. See the output

Open Windows Device Manager under **Ports (COM & LPT)** and note the ST-LINK Virtual COM Port. Replace `COM11` in the commands with that port. Close other readers of the same COM port before running the capture. Both builds use 115,200 baud, eight data bits, no parity, one stop bit, and no flow control.

For a MAVLink build, set up the receiver once per checkout, then capture for 30 seconds.

```powershell
.\Tests\setup_mavlink.ps1
.\Tests\capture_mavlink.ps1 -Port COM11 -Seconds 30 -DisplayHz 2
```

Look for `HEARTBEAT`, optical flow, fresh IMU measurements, and distance when a valid target is present. The terminal display limit of twice per second leaves the captured message rate intact. The script saves raw bytes, decoded records, and a summary in `build/hardware-tests/`.

For the text `Release` or `Debug` build, use the PowerShell text reader.

```powershell
.\Tests\capture_sensors.ps1 -Port COM11 -Seconds 30 -DisplayHz 2
```

The text reader saves an `IMU`, `FLOW`, and `TOF` log in the same directory. Press **Ctrl+C** to stop either reader and release the COM port. Continue with [testing](TESTING.md) or use [troubleshooting](TROUBLESHOOTING.md) if any stream is missing.
