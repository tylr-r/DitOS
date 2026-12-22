//! Signal display and scan priority. RSSI is in half dB above -160 dBm.
#![no_std]
#![cfg_attr(scan_test, allow(dead_code))]

const BINS: usize = 41;
const ROWS: usize = 16;

// From -135 dBm through -55 dBm. Clip only the plot, never the numeric reading.
fn level(raw: u8, top: u16) -> u16 {
    (raw.saturating_sub(50).min(160) as u16 * top) / 160
}

#[no_mangle]
pub extern "C" fn sweep_frequency(center: u32, bin: u8, step: u32) -> u32 {
    let f = center.wrapping_add((bin as u32).wrapping_sub(20).wrapping_mul(step));
    match f {
        1_800_000..=66_000_000 | 84_000_000..=130_000_000 => f,
        _ => 0, // don't probe the gap or wrap around the edges
    }
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct ScanPick { key: u32, age: u32, weight: u32 }

// The caller filters the current and next targets, skips, noise and age.
// Use the freshest eligible reply or rotate through weighted tickets.
// Return a 1-based index so C can verify the original frequency before tuning.
#[no_mangle]
pub unsafe extern "C" fn scan_target(picks: *const ScanPick, turn: u32, reply_only: u32) -> u32 {
    // SAFETY: the caller supplies SCAN_TRACKS initialized records.
    let picks = unsafe { &*picks.cast::<[ScanPick; 12]>() };
    let mut newest = 0;
    let mut age = u32::MAX;
    let mut total = 0;
    for (i, p) in picks.iter().enumerate() {
        if p.key == 0 { continue; }
        total += p.weight;
        if p.age < age {
            newest = i as u32 + 1;
            age = p.age;
        }
    }
    if reply_only != 0 || total == 0 { return newest; }
    let mut ticket = turn % total;
    for (i, p) in picks.iter().enumerate() {
        if p.key == 0 { continue; }
        if ticket < p.weight { return i as u32 + 1; }
        ticket -= p.weight;
    }
    0
}

fn heat(raw: u8) -> u16 {
    const COLORS: [u16; 12] = [
        0x0842, 0x1086, 0x110b, 0x11b2, 0x1258, 0x039c,
        0x053c, 0x16db, 0x57d8, 0xb7f1, 0xff89, 0xffec,
    ];
    COLORS.get(level(raw, 11) as usize).copied().unwrap_or(0)
}

// Each sample spans three columns. Only the middle pixel can carry a vertical guide.
fn trace_row(line: &[u8; BINS], focus: usize, y: usize, row: &mut [[u16; 3]; BINS]) {
    for (col, pixels) in row.iter_mut().enumerate() {
        let raw = line.get(col).copied().unwrap_or(0);
        let top = 36 - level(raw, 35) as usize;
        let base = if y == top { 0xffcd }
            else if y > top { if col == focus { 0x67bb } else { 0x0499 } }
            else if y % 12 == 0 { 0x2126 } else { 0x0842 };
        pixels[0] = base;
        pixels[1] = if y < top && col == focus { 0x67bb }
            else if y < top && col % 10 == 0 { 0x2126 } else { base };
        pixels[2] = base;
    }
}

#[cfg(not(any(test, scan_test)))]
mod lcd {
    use super::*;
    unsafe extern "C" {
        fn ST7735S_SetWindow(x: u8, y: u8, w: u8, h: u8);
        fn ST7735S_PushPixel(color: u16);
        fn ST7735S_PushRow(colors: *const u16, width: u8);
        fn ST7735S_End();
    }

    fn plot(y: u8, w: u8, h: u8, pixel: impl Fn(usize, usize) -> u16) {
        // SAFETY: only the foreground app draws. Each row contains exactly w pixels.
        unsafe {
            ST7735S_SetWindow((128-w)/2, y, w, h);
            for row in 0..h {
                for col in 0..w {
                    ST7735S_PushPixel(pixel(col as usize, row as usize));
                }
            }
            ST7735S_End();
        }
    }

    #[no_mangle]
    pub unsafe extern "C" fn waterfall(rows: *const u8, newest: u8, trace: *const u8, stripe: u8) {
        // SAFETY: the sweep controller owns 16 complete rows of 41 bins each.
        let data = unsafe { &*rows.cast::<[[u8; BINS]; ROWS]>() };
        // SAFETY: a scan supplies 41 rolling samples. Manual mode passes null.
        let line = if trace.is_null() { &data[newest as usize & 15] }
                   else { unsafe { &*trace.cast::<[u8; BINS]>() } };
        let focus = if trace.is_null() { 20 } else { 40 };
        // Manual refresh draws the entire plot. During a sweep, draw at
        // most eight scanlines before returning to the receiver and keypad.
        let mut pixels = [[0; 3]; BINS];
        let width = (BINS * 3) as u8;
        // SAFETY: PushRow copies exactly width colors before returning.
        if trace.is_null() || stripe < 5 {
            let top = stripe * 8;
            let height = if trace.is_null() { 37 } else { (37 - top).min(8) };
            unsafe { ST7735S_SetWindow(2, 27 + top, width, height) };
            for y in top..top + height {
                trace_row(line, focus, y as usize, &mut pixels);
                unsafe { ST7735S_PushRow(pixels.as_ptr().cast(), width) };
            }
            unsafe { ST7735S_End() };
        }
        if trace.is_null() || (5..9).contains(&stripe) {
            let top = stripe.saturating_sub(5) * 8;
            let height = if trace.is_null() { 32 } else { 8 };
            unsafe { ST7735S_SetWindow(2, 67 + top, width, height) };
            for y in 0..height / 2 {
                let row = (newest as usize + (top / 2 + y) as usize) & 15;
                for (col, triple) in pixels.iter_mut().enumerate() {
                    *triple = [heat(data[row].get(col).copied().unwrap_or(0)); 3];
                }
                // Each history row is two pixels tall.
                unsafe {
                    ST7735S_PushRow(pixels.as_ptr().cast(), width);
                    ST7735S_PushRow(pixels.as_ptr().cast(), width);
                }
            }
            unsafe { ST7735S_End() };
        }
    }

    #[no_mangle]
    pub unsafe extern "C" fn strength_graph(samples: *const u8) {
        // SAFETY: exactly 60 samples, oldest first, stable through this draw.
        let history = unsafe { &*samples.cast::<[u8; 60]>() };
        plot(49, 120, 47, |x, y| {
            let i = x / 2;
            let current = 46 - level(history.get(i).copied().unwrap_or(0), 46) as usize;
            let previous = 46 - level(history.get(i.saturating_sub(1)).copied().unwrap_or(0), 46) as usize;
            if y == current || (x%2 == 0 && y >= current.min(previous) && y <= current.max(previous)) { 0x67bb }
            else if y > current { 0x11c9 }
            else if y % 15 == 0 || x % 20 == 0 { 0x2126 }
            else { 0x0842 }
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn trace_pixels_match_original() {
        for raw in 0..=255 {
            for focus in [20, 40] {
                let mut row = [[0; 3]; BINS];
                for y in 0..37 {
                    trace_row(&[raw; BINS], focus, y, &mut row);
                    let top = 36 - level(raw, 35) as usize;
                    for (x,&pixel) in row.iter().flatten().enumerate() {
                        let expected = if y == top { 0xffcd }
                            else if y > top { if x/3 == focus { 0x67bb } else { 0x0499 } }
                            else if x == 3 * focus + 1 { 0x67bb }
                            else if y % 12 == 0 || x % 30 == 1 { 0x2126 } else { 0x0842 };
                        assert_eq!(pixel, expected);
                    }
                }
            }
        }
    }
    #[test]
    fn bounds() {
        assert_eq!(sweep_frequency(1_800_000, 19, 500), 0);
        assert_eq!(sweep_frequency(130_000_000, 21, 500), 0);
        assert_eq!(sweep_frequency(66_000_000, 21, 1250), 0);
        assert_eq!(sweep_frequency(14_652_000, 20, 1250), 14_652_000);
        assert_eq!(sweep_frequency(14_652_000, 0, 1250), 14_627_000);
        assert_eq!((BINS, ROWS), (41,16));
    }
    #[test]
    fn weighted_rotation_and_replies() {
        let mut picks = [ScanPick::default(); 12];
        assert_eq!(unsafe { scan_target(picks.as_ptr(), 0, 1) }, 0);
        picks[2] = ScanPick { key: 1, age: 1700, weight: 3 };
        picks[6] = ScanPick { key: 2, age: 500, weight: 1 };
        picks[11] = ScanPick { key: 3, age: 900, weight: 2 };
        let pick = |n| unsafe { scan_target(picks.as_ptr(), n, 0) };
        assert_eq!([pick(0),pick(1),pick(2),pick(3),pick(4),pick(5),pick(6)], [3,3,3,7,12,12,3]);
        assert_eq!(unsafe { scan_target(picks.as_ptr(), 0, 1) }, 7);
    }
    #[test]
    fn plot_scale() {
        assert_eq!(level(0, 46), 0);
        assert_eq!(level(255, 46), 46);
        assert_ne!(heat(64), heat(180));
    }
}
