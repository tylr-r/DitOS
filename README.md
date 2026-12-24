# DitOS for the Baofeng UV-5R Mini

DitOS is experimental firmware that shows the channel name and frequency together, even while scanning.

**Spectrum Scan checked 90 frequencies per second** on a UV-5R Mini. A pass through 61 frequencies took [0.68 seconds on average](docs/ditos/performance.md#spectrum-scan).

[Try the Mac simulator](rust/README.md#run-the-simulator-on-a-mac) · [Radio controls](rust/README.md#channel-controls) · [Hardware compatibility](#hardware-compatibility)

<p>
  <img src="docs/ditos/home.png" width="32%" alt="Home screen in the rust07 simulator showing Pine Ridge on 146.52000 MHz">
  <img src="docs/ditos/call.png" width="32%" alt="Smart Scan receiving on Pine Ridge in the rust07 simulator">
  <img src="docs/ditos/spectrum.png" width="32%" alt="Spectrum in the rust07 simulator with a 500 kHz span centered on 146.52000 MHz">
</p>

- **[Smart Scan](rust/README.md#smart-scan)** checks busy channels more often and listens for replies after a transmission ends.
- **[Spectrum Scan](rust/README.md#spectrum-scan)** sweeps selected bands and pauses on signals. Save up to [six scan profiles](rust/README.md#saved-profiles).
- **[DitOS Settings](rust/README.md#ditos-settings)** lets you customize buttons, the display and the startup image over USB without reflashing.

## Performance

**Stock scan speed.** [One commenter estimated 2–3 channels per second](https://www.reddit.com/r/Baofeng/comments/1pdvlrd/uv5r_mini_no_band_button/) in a discussion of Baofeng’s stock V0.27 firmware. We didn’t time the factory V0.05 firmware on our test radio.

In the pi32v2 emulator, DitOS used **91.1% fewer CPU instructions in standby** than [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/tree/cd03b36985d2c42b927f810d2462e8544703b27f). Both builds checked for a signal every 10 ms.

<p align="center">
  <img src="docs/ditos/idle.svg" width="272" alt="While waiting for a signal, DitOS used 91.1% fewer CPU instructions than Open UV-5R Mini (186,107 vs. 2,082,365).">
  <img src="docs/ditos/receive.svg" width="272" alt="While receiving a transmission, DitOS used 56.7% fewer CPU instructions than Open UV-5R Mini (938,274 vs. 2,165,383).">
  <img src="docs/ditos/sweep.svg" width="272" alt="While scanning saved channels, DitOS used 1.4% fewer CPU instructions than Open UV-5R Mini (2,150,628 vs. 2,180,192).">
</p>

[Scan speed and CPU benchmarks](docs/ditos/performance.md)

## Hardware compatibility

The **5RMINI NRFB** with hardware **V1.7** and factory firmware **V0.05** requires the **V0.05 loader**. NRF and NRFB V0.04 images are incompatible.

Check the model label under the battery and the versions in **Radio Info** before flashing. See the [hardware checklist](docs/hardware-checklist.md) for test results by build.

[Build and test DitOS](rust/README.md#checks) · [User guide](rust/README.md)

DitOS is based on [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini) by MegaTheLEGEND and contributors. The [license](LICENSE.md) includes the Commons Clause and a credit requirement. [Third-party licenses](docs/THIRD-PARTY.md) apply separately.
