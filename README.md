# DitOS for the Baofeng UV-5R Mini

DitOS shows one channel at a time by default. The name is large, with the exact frequency just below it. Both stay in place as you scan. When someone keys up, the scan marker gives way to a green signal meter.

<p>
  <img src="docs/ditos/home.png" width="32%" alt="Home showing Pine Ridge on 146.52000 MHz">
  <img src="docs/ditos/call.png" width="32%" alt="Smart Scan receiving on Pine Ridge with a green signal meter">
  <img src="docs/ditos/spectrum.png" width="32%" alt="Spectrum centered on 146.52000 MHz with a 500 kHz span and a waterfall">
</p>

*Home, Smart Scan during a call, and Spectrum. All three screens come from the rust07 simulator.*

This experimental fork of [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini) uses Rust for the home screen, channel browser and activity log alongside the original C firmware. To watch two channels, go to **All Settings → Scan → Watch Mode**.

## Performance vs. Open UV-5R Mini

DitOS used **91.1% fewer instructions on a quiet channel** and **56.7% fewer during a call** in the emulator. Both builds checked the receiver 100 times per simulated second.

<p align="center">
  <img src="docs/ditos/idle.svg" width="272" alt="Quiet Home in the emulator. DitOS used 91.1% fewer instructions than Open UV-5R Mini (186,107 vs. 2,082,365).">
  <img src="docs/ditos/receive.svg" width="272" alt="Receiving in the emulator. DitOS used 56.7% fewer instructions than Open UV-5R Mini (938,274 vs. 2,165,383).">
  <img src="docs/ditos/sweep.svg" width="272" alt="Memory scan in the emulator. DitOS used 1.4% fewer instructions than Open UV-5R Mini (2,150,628 vs. 2,180,192).">
</p>

On a quiet channel, the [Open UV-5R Mini build we forked](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/tree/cd03b36985d2c42b927f810d2462e8544703b27f) ran its main loop five times per receiver check. DitOS ran it once. During the call, both ran the loop 500 times per second.

**Memory scanning was nearly even.** DitOS used 1.4% fewer instructions over 400 channel checks. We tested regular scan because the upstream build lacks Spectrum Scan. These counts measure software work. Sweep speed and battery life need hardware tests.

[Benchmark data and reproduction steps](docs/ditos/performance.md) · [Measure sweep speed on hardware](rust/README.md#sweep-timing)

## Try it without a radio

On an Apple Silicon Mac, install the Xcode Command Line Tools, Python 3.10 or newer, and Node.js. The setup script downloads the compiler, emulator and SDK libraries into `build/`.

```sh
git clone --branch rust-ui https://github.com/tylr-r/DitOS.git
cd DitOS
sh rust/setup-mac.sh
make -f rust/Makefile demo
```

The simulator opens in your browser with four fictional receive-only channels. Click **Simulate signal** for a three-second call. The simulator shows signal strength without playing audio.

Keep Terminal open while you use it. Press **Ctrl+C** to stop. Next time, double-click **tools/Open Simulator.command**.

## Find a channel in rust08

<p>
  <img src="docs/ditos/channels.png" width="32%" alt="The cursor previews North Summit while the dot marks Pine Ridge">
  <img src="docs/ditos/details.png" width="32%" alt="North Summit receive frequency, tones, mode, squelch and scan membership">
  <img src="docs/ditos/quick.png" width="32%" alt="Six numbered Quick Menu rows with squelch set to 3">
</p>

On single-channel Home, **tap A/B** to browse. The dot marks the tuned channel. Move the highlight with the rocker. **Menu** tunes the highlighted channel and **Exit** cancels.

**Hold A/B** for half a second to see the current channel’s details. A custom hold assignment takes priority. In dual view, A/B still switches sides. In the simulator, use **Browse channels** and **Details**, or press **A** and **Shift+A**.

## Two ways to scan

**Smart Scan (Menu → 2)** revisits busy channels more often. For 12 seconds after a call, it gives that channel extra checks for a reply. In the simulator, choose a channel under **Send to** and click **Simulate signal**. Press **Menu** to stay on the channel or **0** to skip it.

**Spectrum Scan (Menu → 3 → 2)** sweeps 2 Meter, 70 cm and GMRS by default. Press **3** in Spectrum to choose bands. Use **Menu** to toggle a row and **Exit** to save and scan. You can also set up [two custom ranges and a different step for each band](rust/README.md#spectrum-scan).

**Saved profiles** keep up to six combinations of bands, steps, custom ranges and scan mode. In **Choose bands**, press **4**. Use **Menu** to preview a saved profile or name an empty slot. **Exit** from the band list activates the selection. [Profile controls and cable setup](rust/README.md#saved-profiles).

**Adaptive** rechecks a recent signal every 16 steps when one is available. The regular sweep keeps its place. Choose **Full** to check each frequency once per pass. Both modes pause on a signal, mark recent finds in gold and resume after half a second of quiet.

Both scans can skip repeated short bursts and persistent FM static. A long call alone won’t trigger the filter. It looks for 20 consecutive seconds of high noise and little change in audio level. [The thresholds are experimental](rust/README.md#long-fm-transmissions).

## Set up the side button

Open **Menu → 6 → System → Button Map**. These optional assignments put both scans on the button below PTT.

| Side button | Setting | Action |
| --- | --- | --- |
| Tap | `= PRESS` | Smart Scan |
| Double-tap | `= DOUBLE` | Spectrum Scan |
| Hold | `= HOLD` | Monitor |

The demo starts with **Activity** on tap. Updates keep your saved assignments.

You can also change buttons, display settings and the startup picture over the programming cable without reflashing. Turn the radio on normally, double-click **tools/Open DitOS Settings.command** on your Mac and choose **Use cable** in Chrome.

## Hardware and testing

The test radio has booted rust08. The rust09 and rust10 scan changes have only run in the simulator. See the [DitOS roadmap](docs/DITOS-ROADMAP.md) and [hardware checklist](docs/hardware-checklist.md).

The [ditos-rust07 checkpoint](https://github.com/tylr-r/DitOS/tree/ditos-rust07) booted on one **5RMINI NRFB** with hardware **V1.7** and original firmware **V0.05**. The upstream web flasher builds the original firmware. This NRFB needs the V0.05 loader. Do not use NRF or NRFB V0.04 images on it.

Read the [DitOS build notes](rust/README.md#checks), [backup options](docs/DUMP.md) and [recovery guide](docs/TESTING.md) before testing hardware. A CHIRP backup covers channels and settings only.

This build omits the broadcast FM receiver to free memory. Two-way FM and narrow FM remain available. See the [US transmit settings](rust/README.md#us-transmit-default) for fresh and saved configurations.

## Development

Use `rust/Makefile` for DitOS. The top-level Makefile builds the original C interface.

```sh
make -f rust/Makefile preview     # Run UI tests and render screen previews
make -f rust/Makefile smoke       # Exercise the firmware in the emulator
make -f rust/Makefile scan-check  # Check long calls, reply priority and noise rejection
make -f rust/Makefile idle-check  # Check idle timing and wake-up behavior
```

[DitOS controls and build notes](rust/README.md) · [Emulator internals](docs/EMULATOR.md) · [Original project README](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/cd03b36985d2c42b927f810d2462e8544703b27f/README.md)

## Credits and license

Credit goes to MegaTheLEGEND and the Open UV-5R Mini contributors. The [license](LICENSE.md) includes the Commons Clause and a credit requirement. [Third-party components](docs/THIRD-PARTY.md) retain their own licenses.
