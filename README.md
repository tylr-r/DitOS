# DitOS for the Baofeng UV-5R Mini

DitOS is experimental firmware for the Baofeng UV-5R Mini. By default, the radio shows one channel at a time, with the name in large type and the frequency underneath. You can see both while scanning. When the radio picks up a transmission, a green meter shows the signal strength.

<p>
  <img src="docs/ditos/home.png" width="32%" alt="The home screen shows Pine Ridge on 146.52000 MHz">
  <img src="docs/ditos/call.png" width="32%" alt="Smart Scan receiving on Pine Ridge with a green signal meter">
  <img src="docs/ditos/spectrum.png" width="32%" alt="Spectrum centered on 146.52000 MHz with a 500 kHz span and a waterfall">
</p>

*The home screen, Smart Scan during a transmission, and the spectrum display in the rust07 simulator.*

To monitor two channels, open **All Settings → Scan → Watch Mode**.

## Performance vs. Open UV-5R Mini

We compared DitOS with [the version of Open UV-5R Mini it’s based on](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/tree/cd03b36985d2c42b927f810d2462e8544703b27f) in the same emulator. While waiting for a signal, **DitOS used 91.1% fewer CPU instructions**. Both versions still checked for a signal 100 times a second.

<p align="center">
  <img src="docs/ditos/idle.svg" width="272" alt="While waiting for a signal, DitOS used 91.1% fewer CPU instructions than Open UV-5R Mini (186,107 vs. 2,082,365).">
  <img src="docs/ditos/receive.svg" width="272" alt="While receiving a transmission, DitOS used 56.7% fewer CPU instructions than Open UV-5R Mini (938,274 vs. 2,165,383).">
  <img src="docs/ditos/sweep.svg" width="272" alt="While scanning saved channels, DitOS used 1.4% fewer CPU instructions than Open UV-5R Mini (2,150,628 vs. 2,180,192).">
</p>

We scanned four saved channels. The version of Open UV-5R Mini we tested didn’t have Spectrum Scan, so we left it out of the comparison. We haven’t measured scan speed or battery life on the radio yet.

[How we ran the tests](docs/ditos/performance.md) · [How to time a scan on your radio](rust/README.md#sweep-timing)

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

## Browse saved channels

<p>
  <img src="docs/ditos/channels.png" width="32%" alt="The cursor previews North Summit while the dot marks Pine Ridge">
  <img src="docs/ditos/details.png" width="32%" alt="North Summit receive frequency, tones, mode, squelch and scan membership">
  <img src="docs/ditos/quick.png" width="32%" alt="Six numbered Quick Menu rows with squelch set to 3">
</p>

With one channel on the home screen, **tap A/B** to browse your saved channels. A dot marks the channel you’re listening to. Use the up and down buttons to highlight another channel. Press **Menu** to switch or **Exit** to keep listening to the current channel.

**Hold A/B** for half a second to see the current channel’s details. If you’ve assigned another action to a long press, the radio uses that instead. When the screen shows two channels, A/B switches between them. In the simulator, use **Browse channels** and **Details**, or press **A** and **Shift+A**.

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

We’ve tested rust08 on the radio. So far, we’ve only tested the rust09 and rust10 scan changes in the simulator. See the [DitOS roadmap](docs/DITOS-ROADMAP.md) and [hardware checklist](docs/hardware-checklist.md).

The [ditos-rust07 checkpoint](https://github.com/tylr-r/DitOS/tree/ditos-rust07) booted on one **5RMINI NRFB** with hardware **V1.7** and original firmware **V0.05**. The upstream web flasher builds the original firmware. This NRFB needs the V0.05 loader. Do not use NRF or NRFB V0.04 images on it.

Read the [DitOS build notes](rust/README.md#checks), [backup options](docs/DUMP.md) and [recovery guide](docs/TESTING.md) before testing hardware. A CHIRP backup covers channels and settings only.

This build omits the broadcast FM receiver to free memory. Two-way FM and narrow FM remain available. See the [US transmit settings](rust/README.md#us-transmit-default) for fresh and saved configurations.

## Development

DitOS builds on [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini). The home screen, channel browser and activity log use Rust alongside the original C firmware.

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
