# ToF breakout CAD pin correspondence - updated 2026-11-03

The provided CAD screenshots show header numbering different from the sensor
module's pin numbering. The tables below describe those CAD views. The images
are not an assembled-board inspection, and the views contain both v2 and v3
names; correspondence with the manufactured board is unverified.

The sensor pin reference is [AFBR-S50LV85D-DS103, page 5](<C:/Users/prana/School/FS26/ECE 480 (Senior Design)/AFBR-S50LV85D-DS103.pdf>).
Its drawing is a bottom view. The provided CAD top view is vertically reflected
relative to that drawing, which is consistent with opposite-side views and
does not establish a mirrored footprint fault. The local comparison render is
`build/pdfs/ds103-pinout-comparison-21.png`.

## Upper eight-pin header

Order is left to right in the supplied CAD top view:

| Header pin | CAD net | Sensor module pin(s) | Function |
| --- | --- | --- | --- |
| 1 | `N$8` | 8, 13 | VDD |
| 2 | `N$7` | 7, 9, 14 | GND |
| 3 | `N$6` | 6 | VDDL |
| 4 | `N$5` | 5 | GNDL |
| 5 | `N$4` | 4 | IRQ_n |
| 6 | `N$3` | 3 | MISO |
| 7 | `N$2` | 2 | MOSI |
| 8 | `N$1` | 1 | SCK |

## Lower JP1 header

| JP1 pin | CAD net | Sensor module pin | Function |
| --- | --- | --- | --- |
| 2 | `N$9` | 10 | Optional CLK+ |
| 3 | `N$10` | 11 | Optional CLK- |
| 7 | `N$11` | 15 | CS_n |

Other JP1 pins appear unconnected in the supplied views. The module's optional
CLK+/CLK- pins remain unused for this integration, per the datasheet. They are
separate from the Nucleo OSC_IN clock input examined earlier.

## Signal correspondence with the current firmware

These are CAD correspondences, not confirmation that every physical path has
been measured:

| Signal | Nucleo connection | CAD breakout header | Sensor module pin |
| --- | --- | --- | --- |
| SCK | PB13 / CN10-30 | Upper 8 | 1 |
| MOSI | PB15 / CN10-26 | Upper 7 | 2 |
| MISO | PB14 / CN10-28 | Upper 6 | 3 |
| IRQ_n | PB4 / D5 | Upper 5 | 4 |
| CS_n | PA8 / D7 | JP1-7 | 15 |

No specific miswire has been established from the CAD review. Recorded checks
after HAL attempt 20 returned all-FF SPI previews are:

| Physical check | Result |
| --- | --- |
| CN10-28 / PB14 to upper-header pin 6, power off | User reported continuity |
| Upper-header pin 2 / GND to Nucleo GND, power off | User reported continuity |
| Actual module-pin-3 solder joint to breadboard ToF pin 3, power off | User measured 0.08 ohm; continuity passes |
| CN10-28 / PB14 to actual module-pin-3 solder joint, power off | User measured 0.18 ohm; continuity passes |
| Module pin 15 / CS static LOW then HIGH, powered GPIO test 24 | User measured about 4 mV then 3.3 V; L/U acknowledged, status 0 |
| Actual module GNDL pin 5 to module GND pin 7, power off | User measured 0 ohm; required ground join passes |

The numeric readings now include the actual module-pin-3 solder joint. They
correct the earlier no-beep interpretation; no open MISO trace was established
and no repair was performed.

No ferrite bead or decoupling capacitors are visible in the supplied CAD views;
they could be external. The user reports proper capacitors present, all power
connections at 5 V and actual module-pin-8 VDD at 5 V. Component placement,
the bead and the assembly remain independently unverified.
GNDL (`N$5`) and the sensor GND net (`N$7`) have distinct names in the CAD.
The datasheet requires GNDL and GND to connect on the PCB; the user measured
0 ohm between their actual module contacts. Earlier carrier supply reports do not
validate this board's assembly or support circuit.

The diagnostic was restored and GPIO-only L/U commands were run on 2026-11-03.
A subsequent fresh-power H run (25) fails short SPI with all-FF captured
previews, `sdk=-1`; later tests are not reached. No normal ranging occurred.
See [the hardware record](TOF_HARDWARE_RESULTS.md) for the captured failure,
static CS measurements and corrected continuity results. IRQ was accidentally
unplugged during power-off checks; return to D5/PB4 with the 10 kohm 3.3 V
pull-up was advised. Physical reconnection is not independently verified.
The user confirmed checked power restoration with the cover retained before
H25. The MCU was then reset alone; a SPI-only S burst is waiting for scope
arming and has not been sent. Numeric continuity results remain unchanged.
