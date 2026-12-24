# Performance

## Spectrum Scan

DitOS rust11 (`58568d9`) made **2,216 frequency checks in 24.554 seconds** on a Baofeng UV-5R Mini (5RMINI NRFB, hardware V1.7, originally V0.05). That averages **90.25 checks per second**.

The sweep covered 421.500 to 422.250 MHz in 12.5 kHz steps, including both endpoints. At 61 frequencies per pass, the average pass took 0.676 seconds. The radio reported no candidate signals or adaptive rechecks. Listening to a transmission extends the time between passes.

To repeat the test, use [Spectrum Scan](../../rust/README.md#spectrum-scan) with the same range and step size. Let it run for about 25 seconds, press **2** to stop, then [read the counters over USB](../../rust/README.md#sweep-timing). In a separate run with the computer polling the display five times a second, we measured about 84 checks per second.

The [stock scan estimate](https://www.reddit.com/r/Baofeng/comments/1pdvlrd/uv5r_mini_no_band_button/) comes from a discussion of firmware V0.27. The commenter gave no test range, step size or timing method. We have no equivalent V0.05 measurement.

## CPU instructions compared with Open UV-5R Mini

We ran two NRFB firmware builds in the same pi32v2 emulator with the LCD enabled. The baseline is [Open UV-5R Mini at the fork point](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/tree/cd03b36985d2c42b927f810d2462e8544703b27f) (`cd03b36`). DitOS is the rust10 build at `22047f6`. Both used the same SDK and their default feature sets. Broadcast FM was present only in the upstream build.

| Test | Open UV-5R Mini instructions | DitOS instructions | Reduction |
| --- | ---: | ---: | ---: |
| Standby, 1 second | 2,082,365 | 186,107 | 91.1% |
| Receiving, 1 second | 2,165,383 | 938,274 | 56.7% |
| Channel scanning, 400 checks | 2,180,192 | 2,150,628 | 1.4% |

The [charts in the README](../../README.md#performance) use the same scale, from zero to 2.2 million CPU instructions. The percentages show how many fewer instructions DitOS used compared with Open UV-5R Mini.

### What we tested

The [test script](../../rust/compare_emu.py) loaded the same [four saved channels](../../rust/demo.py) into both versions and set each radio to display one channel. The emulator accounts for the time the receiver needs to settle after changing frequency. It doesn’t model how long the processor takes to run the code or the display takes to update. Instruction counts alone cannot establish scan speed, sensitivity or battery life.

* **Standby.** We tuned to 146.520 MHz with no signal present. From 2,002 to 3,002 ms, Open UV-5R Mini ran its main loop 500 times and DitOS ran it 100 times. Both checked the receiver every 10 ms. [Running the loop less often](../../rust/README.md#waiting-for-a-signal) can delay the first response to a keypress by up to 8 ms.
* **Receiving.** The emulator supplied a strong signal from 3,200 to 5,200 ms. We measured one second of continuous reception, from 4,002 to 5,002 ms. Both versions ran the main loop 500 times and checked the receiver 100 times.
* **Channel scanning.** At 7,000 ms the script held **#** for 950 ms to start a regular scan. We skipped the first 160 checks, then counted 100 passes through the same four channels. Both versions checked the channels in the same order and waited 3.2 ms at each frequency. We used regular channel scanning because the version of Open UV-5R Mini we tested didn’t have Smart Scan or Spectrum Scan.

### Run the comparison

Start at the root of a DitOS checkout with the [Mac toolchain](../../rust/README.md#run-the-simulator-on-a-mac) installed and the fork point in your Git history. The following commands build upstream in a temporary directory and compare it with your current checkout. Results can change with the toolchain or firmware revision.

```sh
upstream=$(mktemp -d)
git archive cd03b36 | tar -x -C "$upstream"
mkdir -p "$upstream/build"
ln -s "$PWD/build/sdk" "$upstream/build/sdk"
make -C "$upstream" TOOLCHAIN="$PWD/build/rust-tools/pi32v2-llvm/bin" FW_BUILD=cd03b36 nrfb
make -f rust/Makefile nrfb build/rust-ui/demo.bin
python3 -B rust/compare_emu.py "$upstream/build/fw"
python3 -B rust/compare_emu.py build/rust-fw
```

We used pi32v2-llvm 23.1.6-2, pi32v2-isa `2343083` and the JieLi SDK at `fdc018d`. The emulator tests run locally without a radio.
