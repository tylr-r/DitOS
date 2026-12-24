# DitOS user guide

[Simulator](#run-the-simulator-on-a-mac) · [Channel controls](#channel-controls) · [Side button](#side-button) · [Spectrum Scan](#spectrum-scan) · [Smart Scan](#smart-scan) · [Build and test](#checks)

<a id="fresh-apple-silicon-checkout"></a>

## Run the simulator on a Mac

On a Mac with Apple silicon, install the Xcode Command Line Tools, Python 3.10 or later and Node.js. Open Terminal and run the following commands.

```sh
git clone --branch rust-ui https://github.com/tylr-r/DitOS.git
cd DitOS
sh rust/setup-mac.sh
make -f rust/Makefile demo
```

The setup script installs [pi32v2 Rust](https://github.com/jvitkauskas/pi32v2-rust/releases/tag/pi32v2-1.100.0-1) and [LLVM](https://github.com/jvitkauskas/pi32v2-llvm/releases/tag/pi32v2-23.1.6-2), the emulator and the JieLi SDK libraries in `build/`. The bundled Rust compiler handles the Mac tests and the radio build.

The simulator opens in your browser. Leave Terminal open while you use it. Press **Ctrl+C** to stop it. To start it again, double-click **tools/Open Simulator.command** in the project folder.

The demo starts on **Pine Ridge, 146.52000 MHz**. Click a channel to tune to it, or choose **Manual tuning**, enter a frequency in MHz and click **Tune**. The four sample channels are fictional and receive-only. No radio is connected.

Click **Simulate signal** for a three-second call. The simulator shows signal strength without playing audio. **RX ONLY** means the channel blocks transmission. When the home screen shows one channel, green bars show signal strength. After the signal ends, click **Activity** to see the channel, call length and time since it ended. **Home** returns to the main screen. **Restart** restores the demo and clears the log.

## Channel controls

<p>
  <img src="../docs/ditos/channels.png" width="32%" alt="The cursor previews North Summit while the dot marks Pine Ridge">
  <img src="../docs/ditos/details.png" width="32%" alt="North Summit receive frequency, tones, mode, squelch and scan membership">
  <img src="../docs/ditos/quick.png" width="32%" alt="Six numbered Quick Menu rows with squelch set to 3">
</p>

With one channel on the home screen, tap **A/B** to browse the saved channels in the current zone. The dot marks the channel you’re listening to. Use the up and down buttons to highlight another channel. Press **Menu** to switch or **Exit** to cancel. An unnamed memory shows its frequency. If you started in manual mode, **V/M** returns to your manual frequency.

Hold **A/B** for half a second to inspect the current channel or manual frequency. Details include the saved transmit frequency or RX ONLY, offset, tones, modulation, power, squelch and scan membership or tuning step. Transmit restrictions still apply. To restore Details after assigning another hold action, set **A/B HOLD** to **NONE**. When the screen shows two channels, **A/B** switches between them.

In the simulator use **Browse channels** or **Details**, tap or hold the on-screen key, or press **A** or **Shift+A**.

## Quick Menu

Press **Menu** and use the rocker to choose a row. Press Menu again to open it, or tap its number. The menu closes after 60 seconds of inactivity by default.

| Key | Screen | What to try |
| --- | --- | --- |
| 1 | Activity | Select a call to tune to it. Press 0 to clear history. |
| 2 | Smart Scan | Choose a channel under **Send to** and click **Simulate signal**. Press Menu to keep the find, 0 to skip it, 1 to clear skips or Exit to return to the start. |
| 3 | Spectrum | Pan with the rocker, press 1 to change span or 0 to recenter. Press 2 for Spectrum Scan or 3 to choose bands. Press 4 for a one-time range. |
| 4 | Signal Graph | Simulate a call and watch the current and peak dBm readings. The plot holds 60 samples, newest on the right. Press 0 to reset it. |
| 5 | Squelch | Adjust the threshold with the rocker. |
| 6 | All Settings | Open the original numbered settings menu. |

Menu freezes and resumes either plot. Spectrum uses the receiver to sample 41 points across the selected span. Exit restores the original tuning. In the demo, the emulator supplies synthetic background stations and varying noise at the receiver registers. Signal readings are illustrative. The blank simulator has no demo stations.

## Side button

Open **Menu → 6 → System → Button Map** to change what the button below PTT does. The demo opens Activity on a single tap. To start either scan from the home screen, use these assignments.

| Side button | Setting | Action |
| --- | --- | --- |
| Tap | `= PRESS` | Smart Scan |
| Double-tap | `= DOUBLE` | Spectrum Scan |
| Hold | `= HOLD` | Monitor |

With the keypad unlocked, tap once to start or stop Smart Scan. The radio waits 300 ms for a second tap. Double-tap to start Spectrum Scan. Press **Exit** to return to the original frequency. Hold the button to listen with the squelch open.

## DitOS Settings

Connect the programming cable and turn the radio on normally. On a Mac, double-click **tools/Open DitOS Settings.command** and choose **Use cable** in Chrome. You can change button assignments, display settings and the startup image without installing new firmware. Firmware updates keep your button assignments.

## Spectrum Scan

Press **Menu → 3 → 2** to start Spectrum Scan. By default, it covers the 2 m and 70 cm amateur bands and GMRS.

In the simulator, click **Spectrum → Choose bands**. On the radio, open **Menu → 3 → 3**. If a sweep is already running, press **3**. The picker pauses the sweep while you edit.

| Band | MHz | Default step | Starts selected |
| --- | --- | --- | --- |
| Airband | 118 to 137 | 25 kHz | |
| 2 Meter | 144 to 148 | 5 kHz | Yes |
| Marine | 156 to 162 | 25 kHz | |
| VHF | 150 to 174 | 12.5 kHz | |
| 70 cm | 420 to 450 | 12.5 kHz | Yes |
| GMRS | 462 to 468 | 12.5 kHz | Yes |
| Custom 1 | 146.4 to 146.6 | 5 kHz | |
| Custom 2 | 449 to 450 | 12.5 kHz | |

Use **Up/Down** to highlight a band and **Menu** to include or exclude it. **1** changes the highlighted band's step. Choose 5, 6.25, 10, 12.5 or 25 kHz. **2** switches between Adaptive and Full. Select at least one band. **Exit** saves and scans. **\*** discards edits and starts the saved selection.

**Adaptive** is the default. After every 16 ordinary steps it can recheck one of the last eight distinct signals, taking turns. A quiet recheck leaves the display alone. **Full** skips these extra checks. Both modes cover the same frequencies. The radio starts with the selected band containing the current frequency when possible, then cycles through the list. Overlapping bands share identical steps. A shorter final step includes the upper limit.

**Custom bands** let you keep two named ranges. Highlight a custom row and press **3**. Enter each limit in MHz using **\*** for the decimal point, or adjust it with the rocker. Keep both limits within 18 to 660 or 840 to 1300 MHz. Press **Menu** after each limit. Type up to eight characters using the keypad, **\*** to delete and **#** to switch between letters and digits. **Menu** confirms the name and selects the band. Press **Exit** in the list to save.

**Over USB**, stop scanning and return to Home. Open DitOS Settings, connect the cable and choose **Scan bands**. Edit the names, limits, steps, mode and selection. **Save bands** reads the plan back to verify it. The button appears on firmware that supports saved bands. Restarting the browser simulator restores its original demo data.

### Saved profiles

Open **Spectrum → Choose bands → Saved profiles** in the simulator. On the radio, press **3** in Spectrum, then **4**. Each of the six numbered slots holds a name of up to eight characters and an independent copy of the band selection, step sizes, custom ranges and mode.

- **Save a copy.** Set up the bands first. Highlight an empty slot and press **Menu**. Type the name and press **Menu** again.
- **Load.** Highlight a filled slot and press **Menu**. Review the bands, then press **Exit** to save the active plan and start scanning. Press **\*** instead to discard the draft and scan the previous plan.
- **Replace or delete.** On a filled slot, **1** opens the name editor to replace it with the current draft. **0** opens the delete prompt. **Menu** confirms either action and **Exit** cancels.

Slot changes take effect when confirmed. The active plan stays separate. Double-tapping the side button runs the active plan even if you later delete the saved copy.

For USB editing, leave the radio idle on the home screen, open **DitOS Settings → Scan bands** and choose a slot. **Save copy** writes your current edits to an empty slot. **Load** previews a saved copy. **Save bands** activates the displayed settings. The page checks each write by reading it back. Older firmware still uses its original band controls.

### During a sweep

The title follows the active band. The trace shows the last 41 samples. The waterfall adds a row every eight samples and clears when the band changes. The amber cursor tracks progress across the band. Gold marks show recent signals that lasted at least half a second. Starting a new session clears the marks.

A strong peak starts a muted check. Squelch must open before audio starts. The scan resumes after half a second of quiet. It shares Smart Scan's noise filter and removes markers for rejected noise. **Menu** pauses or resumes, **0** skips a signal, **1** clears skips and **2** stops scanning. **Exit** leaves Spectrum and restores the original tuning.

### Try a single range

In manual Spectrum, **2** starts the saved selection. **4** lets you enter a temporary range without changing the saved selection. **1** cycles the manual span and sets the step to 5, 12.5 or 25 kHz.

In the simulator, enter **146.400 to 146.600 MHz** in **5 kHz** steps and click **Scan range**. Set **Send to** to **146.450**, choose **Voice** and click **Simulate signal**. Try **Static** for **30 seconds** to check noise rejection. The simulator shows receiver activity without playing audio.

## Smart Scan

Press **Menu → 2** to start Smart Scan. Press **Menu** to stay on a channel or **0** to skip it.

In the simulator, choose **Smart scan** and select a channel under **Send to**. The text below it shows what the scanner learned about that channel. Try these checks in order.

1. Choose **Quick burst**. Click **Simulate signal** three times, waiting for each burst to end. Three openings under half a second each, at most ten seconds apart, pause that channel for one minute. Click **Clear skips** or press **1** to restore it immediately. This also clears manual skips.
2. Choose **3 seconds** and send a call. For 12 seconds after it ends, the scanner can check for a reply after just one regular hop. Try sending another call during that window.
3. Once the reply window closes, check the activity priority. Each completed reception of at least half a second raises the channel’s weight by one, up to four. With the same candidates, a weight of three gets three times as many extra checks as a weight of one. Weight halves every three quiet minutes, with a minimum of one until it expires after 15 minutes.
4. On **Pine Ridge**, choose **30 seconds** and **Voice**. Simulate a signal, then repeat with **Static**. Both fixtures use the same RF strength profile. Only the simulated audio level and noise readings change. The firmware decides whether to pause. The simulator plays no sound.

### Long FM transmissions

Smart Scan pauses a channel for a minute after 20 consecutive seconds that look like static. In TIME mode the normal five-second hops still happen. If Smart Scan returns within three seconds, it carries forward completed seconds of static. Use CARRIER mode to stay on a conversation until the signal closes.

The [BK4819 v3 register guide, page 10](https://alfaexploit.com/files/BK4819V3Registers_List_20201218.pdf#page=10) lists the AF level (0x6F) and noise indicator (0x65). Smart Scan samples them every 50 ms during open FM reception. Each second counts toward a pause only if the AF range is 1 to 4 dB and at least 18 of 20 noise readings reach three quarters of the configured opening threshold. A fixed, missing or ambiguous level breaks the streak. AM, USB and broadcast reception bypass this check.

The thresholds are experimental. The firmware estimates how the audio varies and cannot identify actual words or speakers. A clean silent carrier may stay open. Actual register response on the Mini still needs testing. The three-burst rule remains independent. Manual listening and sequential scanning under **All Settings > Scan** remain available.

The normal rotation keeps its own place. Smart Scan can add one check after two regular hops, or after one for a possible reply. It avoids repeating the current or next target. Memory scans honor the zone, scan list and skips. Manual scans honor the frequency range and skips. SEARCH mode still ends scanning at the first opening.

The prototype tracks up to 12 channel and frequency pairs in RAM. Clearing Activity or restarting clears that history. No clock or calendar is needed.

## Home screen

Single VFO shows the channel name in amber above a smaller frequency with 10 Hz precision. The lower rows show the split, tones, mode, bandwidth, saved power and squelch. Red H and green L show configured power. The TX lock is checked separately when PTT is pressed. A receive-only memory has no power letter. Alerts temporarily replace the settings row.

[home.rs](home.rs) draws the name, frequency, signal meter and settings. [home.h](home.h) connects those routines to the existing display driver, battery, alerts and custom fonts. During a single-view scan the name and frequency stay in place. The amber marker tracks list position or the tuned frequency within a manual sweep. Priority checks can move the marker backward. A signal replaces it with green strength bars. HOLD appears during the quiet interval before scanning resumes. The scan resume setting controls timing. Run `make -f rust/Makefile preview` and look at `build/rust-ui/smart_*.ppm` to compare searching, receiving, holding and resuming.

A blank setup starts in Single VFO. A saved watch mode takes precedence. To switch views, use **Menu > All Settings > Scan > Watch Mode**. The original two-panel views and their display preferences remain available. Dual-view scanning and number entry retain their original layouts.

From the repository root, `make -f rust/Makefile demo` starts the demo on port 8765. For a blank emulator, run `make -f rust/Makefile sim`. On either image use **Menu > Activity** for the log. The demo also maps the equals key to that app.

The reception log is called **Activity**. The firmware keeps its original HEARD menu entry. [heard.rs](heard.rs) formats each row and lays out the screen without a heap. [heard.c](heard.c) handles firmware callbacks, key codes, reception data and LCD calls. The normal upstream Makefile still builds the original C app.

## US transmit default

On a fresh US configuration the local DitOS build selects HAM+GMRS. A saved region and lock take precedence, including HAM and LOCKED. The upstream C build and non-US defaults stay on HAM. The frequency, power, bandwidth, receive-only and calibration checks still apply.

This setting controls the firmware filter only. The [project notes](../src/radio/txlock.h) identify the Mini as lacking GMRS type approval. US GMRS operation requires [certified equipment](https://www.law.cornell.edu/cfr/text/47/95.335) as well as operator authorization. Use a certified GMRS radio for on-air GMRS transmission.

## CPU over USB

Connect the programming cable with the radio running normally. Close other programs using the port. With Python and pyserial installed, run this from the project folder, substituting your port if it differs.

```sh
python3 tools/radiomon.py cpu --port /dev/cu.usbserial-20130
```

The monitor requests `!state` once a second. Press Ctrl+C to stop or add `--count 30` for 30 samples. The `cpu` field gives the percentage of the last completed measurement window spent inside `APP_Tick`, including hardware waits. The `tick` field gives the last loop interval in milliseconds. Allow a second for the first reading. For a baseline, tune to a channel with no signal, close Task Manager and leave the home screen open.

## Sweep timing

Start Spectrum Scan on rust10 or later, let it run, then stop with **2**. The last session remains readable until the next sweep or restart. With the cable connected, run the following from the project folder, using your own port.

```sh
python3 tools/radiomon.py sweep --port /dev/cu.usbserial-20130
```

The rate counts ordinary frequency checks per second. The elapsed time includes rechecks, listening and manual pauses. Candidate peaks include signals that fail the muted check. For a quiet comparison, use the same profile, step sizes and display settings, avoid holds and look for zero candidate peaks. Reading after stopping keeps cable traffic out of the timed sweep. Add `--count 10` for ten live samples a second apart.

On rust11 or later, add `--timing` to see the average time per loop spent scanning and drawing, plus the longest observed loop. The scan time includes receiver settling and signal checks. Other tasks, including keypad polling, also contribute to the loop duration. With two frequency checks per loop, a sweep needs an average loop time of 20 ms or less to reach 100 checks per second.

## Battery log

On rust08 or newer, use the same cable with the radio running normally. Choose your port and close other programs using it.

```sh
python3 tools/radiomon.py battery --port /dev/cu.usbserial-20130 --interval 60 --count 30 > battery.csv
```

Omit `--count` for a continuous log and press Ctrl+C to stop. Each row gives elapsed seconds, cached battery millivolts, estimated percentage and charging status (1 while charging). The `!battery` command reads the most recent sample. It leaves settings unchanged. The percentage is an estimate. Use elapsed time to a consistent endpoint for [runtime comparisons](../docs/hardware-checklist.md).

## Waiting for a signal

Starting with rust07, DitOS runs the main loop every 10 ms when there’s no signal in single-channel mode and the home screen or Quick Menu is open. A signal, a button press or data from the cable brings the interval back to 2 ms. The radio can take up to 8 ms longer to detect the first button press or byte from the cable. The side key stays on the fast schedule through the double-tap window. Scanning, dual watch, VOX, Bluetooth activity, apps and streaming keep their usual timing. The separate sleep schedule is unchanged.

To compare builds, use the cable with the home screen open and no signal on the selected channel. Opening Task Manager changes the timing. Leave at least two seconds between readings so the previous request falls outside the last measurement window. The awake scheduler still waits in a loop, so the CPU reading measures available application time and cannot predict battery life.

Run `make -f rust/Makefile idle-check` to exercise idle and wake transitions on a simulated clock. The test checks receiver timing, cable activity, a short PTT contact, opening Quick Menu and starting Smart Scan.

## Memory in rust05

DitOS leaves out the FM broadcast app, automatic WFM tuning and the RDS station decoder. Two-way FM and narrow FM still use the BK4819. With the JieLi libraries installed, the build keeps Bluetooth, key beeps, sidetones and the full 24 KiB heap shared by audio and apps.

Run `make -f rust/Makefile -j6 sizes` from the project root. The linker prints the size and usage of each region. These figures are for the NRFB release build with Bluetooth enabled.

| Free space in bytes | rust04 | rust05 |
| --- | ---: | ---: |
| System flash | 72,908 | 93,216 |
| Main RAM | 84 | 4,776 |
| Buffer RAM | 36 | 4,132 |
| RAM for executable code | 1,772 | 5,260 |

Each region has its own limit. The two 4 KiB buffers for programming and channel edits stay separate because a programming session can hold unsaved data between commands. For peak stack use since boot, open **All Settings → System → Task Manager**.

## Checks

Use `rust/Makefile` for DitOS. The top-level Makefile builds the original C interface. DitOS uses Rust for the home screen, channel browser and activity log alongside the original C firmware. See [Emulator internals](../docs/EMULATOR.md) and the [original project README](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/cd03b36985d2c42b927f810d2462e8544703b27f/README.md).

| Command | Result |
| --- | --- |
| `make -f rust/Makefile preview` | Runs the Rust tests, Smart Scan rotation tests and C screen and keypad checks. Writes `build/rust-ui/home.png`, the other home screen examples and `build/rust-ui/activity.png`. |
| `make -f rust/Makefile sweep-check` | Measures LCD writes with constant and varying signal strength. Checks frequency order, the 3.2 ms receiver wait and keypad polling over 256 probes. |
| `make -f rust/Makefile scan-check` | Simulates a 30-second variable signal, reply priority, sustained static and manual restore in Carrier mode. |
| `make -f rust/Makefile smoke` | Checks channel browsing, details, battery telemetry, name and frequency on the NRF emulator, switches channels and watch modes, opens the Quick Menu and both plots, checks the scan shortcuts, then tests the HEARD controls on a blank boot. |
| `make -f rust/Makefile -j6 sizes` | Links the NRF and NRFB images in `build/rust-fw/` and reports sizes. |
| `make -f rust/Makefile -j6 ENABLE_DEBUGGING=1 sizes` | Repeats both builds in `build/rust-fw-debug/`. |

On upstream `cd03b36` with the JieLi libraries, the Activity module uses 1,304 of the HEARD slot's 2,048 bytes. The original uses 876. Both reserve 4 bytes of static RAM. The difference includes the layout and formatting changes. Stack use and rust10 hardware behavior remain unmeasured.

The experimental build displays `rust10`. When the home screen shows one channel and there’s no signal, DitOS can wait up to 250 ms between redraws. The display updates immediately when you press a key or the radio starts or stops receiving or transmitting. During reception the meter refreshes at up to 20 Hz. The receiver tick remains 10 ms and the backlight fade remains 750 ms. Routine settings saves are silent. Saving a channel or a name still shows a confirmation, and save failures still trigger an alert. Activity uses HEARD slot 2 with module version 1.1. The original C module remains at 1.0.

For an NRFB that shipped with V0.05, use the `ufw-nrfb05` build target with the matching V0.05 stock file and loader patch. The V0.04 loader is incompatible. A CHIRP backup covers channels and settings only. If the radio fails before it can enter update mode, the programming cable cannot restore it. Review [backup options](../docs/DUMP.md) and [hardware recovery](../docs/TESTING.md) before testing.
