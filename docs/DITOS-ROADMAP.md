# DitOS roadmap

The test radio is a 5RMINI NRFB with hardware V1.7 and original firmware V0.05. The [upstream roadmap](ROADMAP.md) tracks the C firmware separately.

## Running on the test radio

[ditos-rust07](https://github.com/tylr-r/DitOS/tree/ditos-rust07) boots on this unit. With no signal and the home screen open, the radio spent 26.0% of its time in the application loop, down from 79.3% on rust06. The measurement includes hardware waits. We have no battery runtime comparison yet.

The side button is set to Smart Scan on tap, Spectrum Scan on double-tap and Monitor on hold. The [hardware checklist](hardware-checklist.md) separates cable tests from physical button tests.

## Booted on the test radio in rust08

- Browse a zone without retuning. Hold A/B to inspect the current channel.
- Keep six numbered Quick Menu entries and show squelch in the list. Home stays the same.
- Split the automatic waterfall redraw across ticks so input and receiver checks can run between strips.
- Record battery voltage, estimated charge and charging status over the programming cable.

## In the rust09 simulator

[Spectrum Scan](../rust/README.md#spectrum-scan) now cycles through selected bands. It remembers two custom ranges, each band's step and the scan mode. Adaptive revisits recent signals by default. Full makes one pass at a time without extra checks. The keypad and USB settings page edit the same selection.

## In the rust10 simulator

Six [named scan profiles](../rust/README.md#saved-profiles) can be saved from the keypad or over USB. Spectrum draws whole pixel rows. The [sweep timing tool](../rust/README.md#sweep-timing) reads the last scan over the cable. The [emulator comparison](RE-NOTES.md#ditos-rust10-spectrum-scan) measures CPU work. Sweep speed and sensitivity still need a hardware comparison.

Run the [simulator and checks](../rust/README.md#checks) before testing a build. The noise test uses simulated audio levels. It cannot establish how well the radio distinguishes weak speech from interference.

## Before a stable release

1. Check the display margins and physical controls on the NRFB. Confirm a short Exit works throughout a sweep.
2. Compare Smart Scan with ordinary scanning on the same list. Record missed replies, false stops and skipped speech.
3. Measure Spectrum Scan frequency error, weakest detected signal and sweep time at fixed steps.
4. Compare runtime at idle and during both scans with the same battery and display settings.

Record the build, conditions and results in the [checklist](hardware-checklist.md). A test on one NRFB does not establish compatibility with other variants.
