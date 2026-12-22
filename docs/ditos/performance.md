# DitOS vs. Open UV-5R Mini

We ran two NRFB firmware builds in the same pi32v2 emulator with the LCD enabled. The baseline is [Open UV-5R Mini at the fork point](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/tree/cd03b36985d2c42b927f810d2462e8544703b27f) (`cd03b36`). DitOS is the rust10 build at `22047f6`. Both used the same SDK and their default feature sets. Broadcast FM was present only in the upstream build.

| Test | Open UV-5R Mini instructions | DitOS instructions | Reduction |
| --- | ---: | ---: | ---: |
| Quiet Home, 1 second on a quiet channel | 2,082,365 | 186,107 | 91.1% |
| Receiving, 1 second of a simulated call | 2,165,383 | 938,274 | 56.7% |
| Memory scan, 400 channel checks | 2,180,192 | 2,150,628 | 1.4% |

Each bar starts at zero and uses the same scale up to 2.2 million instructions. We calculated each reduction from the unrounded counts using the upstream count as the denominator.

## What the emulator measured

The [benchmark](../../rust/compare_emu.py) boots both builds separately with the same [four demo memories](../../rust/demo.py) and forces single-channel view on both. It advances the clock to each scheduler deadline and accounts for receiver settling. It skips the time a physical CPU or display would take to do the work. Instruction counts alone cannot tell us how fast the radio scans, how weak a signal it can hear or how long the battery lasts.

* **Quiet Home.** From 2,002 to 3,002 ms on 146.520 MHz, the upstream firmware ran 500 application ticks and DitOS ran 100. Both called `RADIO_Tick` every 10 ms. [Quiet listening](../../rust/README.md#quiet-listening-in-rust07) can add up to 8 ms before the radio notices a keypress.
* **Receiving.** The simulator supplied a strong signal from 3,200 to 5,200 ms. From 4,002 to 5,002 ms, both builds ran 500 application ticks and 100 receiver checks. The benchmark verifies that the radio stayed in receive mode throughout the sample.
* **Memory scan.** At 7,000 ms the simulator held **#** for 950 ms to start regular scanning. We skipped the first 160 probes, then counted 100 passes through the same four channels. Both builds visited them in the same order and requested a 3.2 ms wait per probe. Smart Scan and Spectrum Scan are outside this comparison.

## Run the comparison

Start at the root of a DitOS checkout with the [Mac toolchain](../../README.md#try-it-without-a-radio) installed and the fork point in your Git history. The following commands build upstream in a temporary directory and compare it with your current checkout. Results can change with the toolchain or firmware revision.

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

The published run used pi32v2-llvm 23.1.6-2, pi32v2-isa `2343083` and the JieLi SDK at `fdc018d`. All tests run locally without a radio.
