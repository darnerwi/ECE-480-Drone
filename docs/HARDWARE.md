# Hardware and wiring

## Nucleo bench setup

Use a **NUCLEO-F103RB** with its onboard ST-LINK, a PAW3902 optical-flow breakout, an AFBR-S50LV85D carrier, and an MPU6050 module. Turn off power before changing wiring. Check ground continuity with power off, then verify the required supply voltages at the sensor modules under power. Follow the ToF containment and supply requirements below before powering a connected rangefinder. The tables use Arduino labels such as `D5` and ST morpho header positions such as `CN10 pin 28`. [Nucleo user manual, Tables 12 and 27](https://www.st.com/resource/en/user_manual/dm00105823-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf#page=40)

### MPU6050 on I²C1

| Signal | Connection |
| --- | --- |
| VCC | 3.3 V |
| GND | Common ground |
| SCL | PB8, D15 |
| SDA | PB9, D14 |
| AD0 | Ground for 7-bit address `0x68` |

Use I²C pull-ups to 3.3 V. The driver polls the sensor's data-ready register so the module's interrupt wire can stay open. [MPU6050 wiring and configuration](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/README.md#wiring-and-viewing-readings)

### PAW3902 on SPI1

| Signal | Connection |
| --- | --- |
| SCLK | PA5, D13 |
| MISO | PA6, D12 |
| MOSI | PA7, D11 |
| NCS | PB6, D10 |
| NRESET | PC7, D9 |
| VDD | Regulated 2.0 V core supply |
| VDDIO | 3.3 V logic supply |
| GND | Common ground |

Use the breakout's required bypass components and lens. The prototype polls motion bursts, so the MOTION wire can stay open. PA5 shares the Nucleo's LD2 circuit and the idle-high SPI clock can illuminate it. [PAW3902 bench record](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/OPTICAL_FLOW_BRINGUP.md)

### AFBR-S50LV85D on SPI2

**Contain the beam before applying power.** The firmware can start ranging as soon as the module initializes. Broadcom calls for Class 3B precautions until the hardware and software integration meets its Class 1 conditions. Use the lab's beam containment for direct and reflected light during powered checks. [Broadcom datasheet, pages 5–8](https://docs.broadcom.com/doc/AFBR-S50LV85D-DS#page=5)

| Module pin | Signal | Connection |
| --- | --- | --- |
| 1 | SCK | PB13, CN10 pin 30 |
| 2 | MOSI | PB15, CN10 pin 26 |
| 3 | MISO | PB14, CN10 pin 28 |
| 4 | IRQ | PB4, D5, with a 10 kΩ pull-up to 3.3 V |
| 15 | Chip select | PA8, D7 |
| 8, 13 | VDD | Regulated 5 V with local decoupling |
| 6 | VDDL | Regulated 5 V through the carrier's ferrite bead and local decoupling |
| 5, 7, 9, 14 | GNDL and GND | Join at the carrier and connect to common ground |
| 10, 11, 12 | Optional clocks and factory test | Leave open for this build |

Use the datasheet's module pin orientation and check continuity through the actual carrier header. Its header positions can differ from the module pin numbers. Check the power sequence at the module before running. During power-up, VDDL and signal pins must stay within 0.5 V above VDD. SPI and IRQ use 3.3 V logic. [Broadcom pinout and ratings](https://docs.broadcom.com/doc/AFBR-S50LV85D-DS#page=5) · [Firmware pin definitions](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/App/Inc/board_config.h) · [Carrier CAD notes](https://github.com/darnerwi/ECE-480-Drone/blob/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Tests/TOF_BREAKOUT_PINMAP.md)

## Custom PCB bring-up

The schematic specifies an **STM32F412CEU6** and a **BMI323** over SPI1. Programming and sensor validation on this board require a board-specific build. Start with the design files and the measured power and SWD connections. [Custom PCB schematic](../PCBimplementation/ECE480Schematic%20%281%29.pdf) · [Altium project](../PCBimplementation/ECE480Flow.zip)

| Connector | Schematic assignments |
| --- | --- |
| J1 or J2 CAN | 1 = +5 V input, 2 = CAN H, 3 = CAN L, 4 = GND |
| J4 UART | 1 = +5 V input, 2 = USART1 TX, 3 = USART1 RX, 4 = GND |
| J3 debug | 1 = 3.3 V target reference, 2 = USART2 TX, 3 = USART2 RX, 4 = SWDIO, 5 = SWCLK, 6 = GND |

For a power-only check, use a verified 5 V source on one input connector and leave the debug and data cables disconnected. Follow the [beam containment requirements](#afbr-s50lv85d-on-spi2) if the ToF is installed. Expect about **5 V across C5**, **3.3 V across C10**, and **3.3 V from J3 pin 1 to pin 6**. Earlier measurements on the populated PCB showed 5 V at C5 and 1.7 V at C10 on J4 power, and 5 V at C5 and 1.3 V at C10 on J1 power. Record new readings against the specific assembly and confirm the logic rail before SWD.

The 3.3 V regulator circuit can operate with the optical sensors omitted. Its specified MPM3811GG-Z and R5/R7 feedback values of 82 kΩ and 18.2 kΩ set about 3.30 V nominally. Compare the installed part and feedback components with the schematic if C5 is near 5 V and C10 stays low. Record post-rework voltage on the actual PCB before moving on to the MCU. [Regulator datasheet, feedback equation](https://www.monolithicpower.com/media/document/m/p/mpm3811_r1.0.pdf#page=13) · [Regulator breakout design](../PCBimplementation/U2Breakout.zip)

To use the Nucleo as an external SWD probe, remove both CN2 jumpers with power off. Connect custom PCB J3 pins 1, 4, 5, and 6 to Nucleo CN4 pins 1, 4, 2, and 3, respectively. Power the PCB through its normal power input. CN4 pin 1 senses the PCB's voltage for the debugger. [Nucleo external SWD, section 7.4.5 and Table 5](https://www.st.com/resource/en/user_manual/dm00105823-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf#page=20)

For the firmware port, recheck clock configuration, the BMI323 driver, and SPI routing against the fabricated board. The custom schematic labels PB14 as ToF MOSI and PB15 as ToF MISO. The STM32F412 hardware SPI2 alternate functions assign PB14 to MISO and PB15 to MOSI. Verify those nets before enabling SPI2. [STM32F412 alternate functions, Table 11](https://www.st.com/resource/en/datasheet/stm32f412ce.pdf#page=67)
