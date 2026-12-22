# DitOS rust08 for the UV-5R Mini

After [setup](#fresh-apple-silicon-checkout), double-click **tools/Open Simulator.command** in the project folder. It opens the local demo in your browser. If it starts a server, keep that Terminal window open. Press Ctrl+C in that window to stop it.

The demo starts on **Pine Ridge, 146.52000 MHz**. Click a channel to tune to it, or choose **Manual tuning**, enter a frequency in MHz and click **Tune**. The four sample channels are fictional and receive-only. No radio is connected.

Click **Simulate signal** for a three-second call. **RX ONLY** means the channel blocks transmission. On single-channel Home, green bars show signal strength. After the signal ends, click **Activity** to see the channel, call length and time since it ended. **Home** returns to the main screen. **Restart** restores the demo and clears the log.

## Channel controls

In single view, tap **A/B** to browse the active zone. The dot stays next to the tuned memory. Use the rocker to preview names and frequencies, **Menu** to tune and **Exit** to cancel. An unnamed memory shows its frequency. If you started in manual mode, **V/M** returns to your manual frequency.

Hold **A/B** for half a second to inspect the current channel or manual frequency. Details include the saved transmit frequency or RX ONLY, offset, tones, modulation, power, squelch and scan membership or tuning step. Transmit restrictions still apply. To restore Details after assigning another hold action, set **A/B HOLD** to **NONE**. Dual view retains side switching.

In the simulator use **Browse channels** or **Details**, tap or hold the on-screen key, or press **A** or **Shift+A**.

## Quick Menu

Press **Menu** and use the rocker to choose a row. Press Menu again to open it, or tap its number. The menu closes after 60 seconds of inactivity by default.

| Key | Screen | What to try |
| --- | --- | --- |
| 1 | Activity | Select a call to tune to it. Press 0 to clear history. |
| 2 | Smart Scan | Choose a channel under **Send to** and click **Simulate signal**. Press Menu to keep the find, 0 to skip it, 1 to clear skips or Exit to return to the start. |
| 3 | Spectrum | Pan with the rocker, press 1 to change span or 0 to recenter. Press 2 for Spectrum Scan or 3 to set the limits. |
| 4 | Signal Graph | Simulate a call and watch the current and peak dBm readings. The plot holds 60 samples, newest on the right. Press 0 to reset it. |
| 5 | Squelch | Adjust the threshold with the rocker. |
| 6 | All Settings | Open the original numbered settings menu. |

Menu freezes and resumes either plot. Spectrum uses the receiver to sample 41 points across the selected span. Exit restores the original tuning. In the demo, the emulator supplies synthetic background stations and varying noise at the receiver registers. Signal readings are illustrative. The blank simulator has no demo stations.

## Side button

In **Menu → 6 → System → Button Map**, set **= PRESS** to **SMART SCAN** and **= DOUBLE** to **SPECTRUM SCAN**. You can also choose these actions over the cable in DitOS Settings under **Buttons**. These choices are available from `rust02` onward. Updating keeps existing button assignments.

From the unlocked home screen, tap once to start or stop Smart Scan. The radio waits 300 ms for a second tap. Double-tap to start a spectrum sweep immediately. Press **Exit** to return to the original frequency. Leave **= HOLD** on **MONITOR** to listen while holding the button.

## Spectrum Scan

Open **Spectrum**, enter a lower and upper frequency in MHz, pick a step and click **Scan range**. Try **146.400 to 146.600 MHz** in **5 kHz** steps. Set **Send to** to **146.450**, choose **Voice** and click **Simulate signal**. The demo snaps the simulated station to the nearest scanned frequency and shows the result in the field. Choose **Static** and **30 seconds** to test the filter.

The top trace scrolls with the last 41 samples. The waterfall shows peaks across the full range, with one row per pass. The green cursor tracks the sweep. Gold marks and the simulator’s **Detected** list track the eight most recent distinct frequencies heard for at least half a second. The list resets when a new sweep session starts.

A strong peak starts a muted check. The chip’s squelch must open before the receiver plays audio. The sweep resumes after half a second of silence. It shares Smart Scan’s burst and FM static filter. A frequency confirmed as noise loses its marker. The simulator shows the receiver state with synthetic signals and does not play sound.

On the handset, open **Menu → 3**. The default range uses saved VFO scan limits if present, otherwise up to 1 MHz either side of the starting frequency. Keep both limits in the same supported range, 18–660 or 840–1300 MHz.

| Key | In Spectrum |
| --- | --- |
| 1 | Before scanning, cycle through 200 kHz, 500 kHz and 1 MHz spans. These set scan steps of 5, 12.5 and 25 kHz. |
| 2 | Start or stop scanning the selected range. |
| 3 | Set From, then To. Enter MHz with * for the decimal point or adjust with the rocker. Menu confirms each limit and starts scanning after To. Exit cancels entry. |
| Menu | Pause or resume the sweep. A parked receiver still checks for silence and noise. |
| 0 / 1 | During a scan, skip a signal or restore skipped frequencies and channels. |
| Exit | Close Spectrum and restore the original tuning. |

## Smart Scan

Choose **Smart scan** and select a channel under **Send to**. The text below it shows what the scanner learned about that channel. Try these checks in order.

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

The monitor requests `!state` once a second. Press Ctrl+C to stop or add `--count 30` for 30 samples. The `cpu` field gives the percentage of the last completed measurement window spent inside `APP_Tick`, including hardware waits. The `tick` field gives the last loop interval in milliseconds. Allow a second for the first reading. For a baseline, stay on quiet Home with Task Manager closed.

## Battery log

On rust08 or newer, use the same cable with the radio running normally. Choose your port and close other programs using it.

```sh
python3 tools/radiomon.py battery --port /dev/cu.usbserial-20130 --interval 60 --count 30 > battery.csv
```

Omit `--count` for a continuous log and press Ctrl+C to stop. Each row gives elapsed seconds, cached battery millivolts, estimated percentage and charging status (1 while charging). The `!battery` command reads the most recent sample. It leaves settings unchanged. The percentage is an estimate. Use elapsed time to a consistent endpoint for [runtime comparisons](../docs/hardware-checklist.md).

## Quiet listening in rust07

On single-channel Home and Quick Menu, DitOS runs one application loop per 10 ms receiver check once the channel settles. A new signal, raw key or PTT contact, or cable traffic brings back the 2 ms target. The first contact or cable byte can take up to 8 ms longer to notice. The side key stays on the fast schedule through the double-tap window. Scanning, dual watch, VOX, Bluetooth activity, apps and streaming keep their usual timing. The separate sleep schedule is unchanged.

Use the cable on quiet Home to compare builds. Task Manager runs as an active app. Leave at least two seconds between readings so the previous request falls outside the last measurement window. The awake scheduler still waits in a loop, so the CPU reading measures available application time and cannot predict battery life.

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

| Command | Result |
| --- | --- |
| `make -f rust/Makefile preview` | Runs the Rust tests, Smart Scan rotation tests and C screen and keypad checks. Writes `build/rust-ui/home.png`, the other home screen examples and `build/rust-ui/activity.png`. |
| `make -f rust/Makefile scan-check` | Simulates a 30-second variable signal, reply priority, sustained static and manual restore in Carrier mode. |
| `make -f rust/Makefile smoke` | Checks channel browsing, details, battery telemetry, name and frequency on the NRF emulator, switches channels and watch modes, opens the Quick Menu and both plots, checks the scan shortcuts, then tests the HEARD controls on a blank boot. |
| `make -f rust/Makefile -j6 sizes` | Links the NRF and NRFB images in `build/rust-fw/` and reports sizes. |
| `make -f rust/Makefile -j6 ENABLE_DEBUGGING=1 sizes` | Repeats both builds in `build/rust-fw-debug/`. |

On upstream `cd03b36` with the JieLi libraries, the Activity module uses 1,304 of the HEARD slot's 2,048 bytes. The original uses 876. Both reserve 4 bytes of static RAM. The difference includes the layout and formatting changes. Stack use and rust08 hardware behavior remain unmeasured.

The experimental build displays `rust08`. Quiet single-channel Home reuses its display for up to 250 ms. Keys and receive or transmit transitions update immediately. During reception the meter refreshes at up to 20 Hz. The receiver tick remains 10 ms and the backlight fade remains 750 ms. Routine settings saves are silent. Saving a channel or a name still shows a confirmation, and save failures still trigger an alert. Activity uses HEARD slot 2 with module version 1.1. The original C module remains at 1.0.

For an NRFB that shipped with V0.05, use the `ufw-nrfb05` build target with the matching V0.05 stock file and loader patch. The V0.04 loader is incompatible. A CHIRP backup covers channels and settings only. If the radio fails before it can enter update mode, the programming cable cannot restore it. Review [backup options](../docs/DUMP.md) and [hardware recovery](../docs/TESTING.md) before testing.

## Fresh Apple Silicon checkout

Install the Xcode command line tools, Python 3.10 or later and Node.js. Run `sh rust/setup-mac.sh` once from the repository root. It downloads checksum-pinned builds of [pi32v2 Rust](https://github.com/jvitkauskas/pi32v2-rust/releases/tag/pi32v2-1.100.0-1) and [LLVM](https://github.com/jvitkauskas/pi32v2-llvm/releases/tag/pi32v2-23.1.6-2), the CPU simulator and upstream's pinned JieLi SDK libraries under the ignored `build/` directory. The bundled Rust compiler handles the Mac tests and the radio build.
