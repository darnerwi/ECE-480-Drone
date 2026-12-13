# Contributing

Start from `main` for the root README, bench guides, and PCB design notes. Start from [`feature/uart-bringup`](https://github.com/darnerwi/ECE-480-Drone/tree/feature/uart-bringup) for the Nucleo firmware and receiver. The [quick start](docs/QUICKSTART.md) identifies the revision used by the published bench instructions.

For firmware changes, describe the board and affected sensor or interface. Run the relevant [host tests](docs/TESTING.md#host-tests), build the affected preset, and record flash and RAM usage when a change affects the image size. When a physical measurement is involved, attach the capture and include the fixture, orientation, and measured target or input.

For wiring, clock, or telemetry changes, update the relevant guide and recorded pins, units, and expected behavior. Keep the third-party license notices with any redistributed SDK or driver sources. [Firmware driver notices](https://github.com/darnerwi/ECE-480-Drone/tree/b6cf66c6d819498a71292cfd5483ec738f73f4bb/BreadboardPrototype/NucleoMicrocontroller/Firmware/Drivers)

When opening an issue or pull request, include the revision, build preset, test command, observed output, expected output, and any bench conditions that affect the result.
