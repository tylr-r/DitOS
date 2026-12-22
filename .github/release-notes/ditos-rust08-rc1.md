This experimental build of [DitOS](https://github.com/tylr-r/DitOS/tree/ditos-rust08-rc1) targets the **5RMINI NRFB, hardware V1.7, original firmware V0.05**. It has run in the emulator only. The last build tested on our radio was rust07.

## Changes

- Tap A/B in single view to browse channels without retuning. Press Menu to tune or Exit to cancel. Hold A/B for details unless you assigned a different action.
- Quick Menu keeps six numbered entries and shows the squelch setting. Home is unchanged.
- Spectrum Scan draws the waterfall in strips to give the receiver and keypad time between updates. Short cable keypresses now get a second sample after a long refresh.
- Log battery readings over the programming cable with [radiomon](https://github.com/tylr-r/DitOS/blob/ditos-rust08-rc1/rust/README.md#battery-log).

## Download

`DitOS-rust08-rc1-NRFB.bin` is an application image. It cannot be flashed directly. The stock firmware and update loader are excluded. Verify the download with `shasum -a 256 -c SHA256SUMS`.

To build a local update package from source, follow the [setup instructions](https://github.com/tylr-r/DitOS/blob/ditos-rust08-rc1/rust/README.md#fresh-apple-silicon-checkout) at this tag. Put your matching stock file at `firmware/stock-nrfb-v0.05-hw1.7.ufw` and run the following from the repository root.

```sh
make -f rust/Makefile ufw-nrfb05 NRFB05_TO_STOCK_PATCH=web/vendor/mm9pdy/uv5rmini-fw-to-stock-nrfb-v0.05-hw1.7-1.1.2.patch.json
```

NRF and NRFB V0.04 loaders are incompatible with this target. A failed boot can disable cable recovery. See the [hardware checklist](https://github.com/tylr-r/DitOS/blob/ditos-rust08-rc1/docs/hardware-checklist.md) and [recovery guide](https://github.com/tylr-r/DitOS/blob/ditos-rust08-rc1/docs/TESTING.md).

DitOS is based on [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini) by MegaTheLEGEND and contributors. See LICENSE.md for project terms and LICENSE.jieli for the included JieLi libraries.
