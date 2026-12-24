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

// The cached heights describe the last completed plot. A column changes
// only between its old and new peak, including both endpoints.
fn trace_bounds(line: &[u8; BINS], old: &[u8; BINS]) -> (u8, u8) {
    let (mut lo, mut hi) = (37, 0);
    for (i, &a) in line.iter().enumerate() {
        let b = old.get(i).copied().unwrap_or(0);
        let (a, b) = (36 - level(a, 35) as u8, 36 - level(b, 35) as u8);
        if a != b {
            lo = lo.min(a.min(b));
            hi = hi.max(a.max(b) + 1);
        }
    }
    (lo, hi)
}

// Two 4-bit palette indices per byte. Index 15 forces a repaint after a clear.
type HeatRow = [u8; (BINS + 1) / 2];
fn heat_span(line: &[u8; BINS], old: &mut HeatRow) -> (usize, usize) {
    let (mut left, mut right) = (BINS, 0);
    for (i, &raw) in line.iter().enumerate() {
        let shift = (i & 1) * 4;
        let color = (level(raw, 11) as u8) << shift;
        let mask = 15 << shift;
        if let Some(pair) = old.get_mut(i / 2) {
            if *pair & mask != color {
                left = left.min(i);
                right = i + 1;
                *pair = (*pair & !mask) | color;
            }
        }
    }
    (left, right)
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

    #[repr(C)]
    pub struct PlotCache {
        trace: [u8; BINS],
        history: [HeatRow; ROWS],
        lo: u8,
        hi: u8,
        valid: u8,
    }

    #[no_mangle]
    pub unsafe extern "C" fn waterfall(rows: *const u8, newest: u8, trace: *const u8,
                                      stripe: u8, cache: *mut PlotCache) {
        // SAFETY: the controller owns the history, 41 trace samples and a
        // separate cache. Manual mode supplies neither trace nor cache.
        let data = unsafe { &*rows.cast::<[[u8; BINS]; ROWS]>() };
        let mut pixels = [[0; 3]; BINS];
        let width = (BINS * 3) as u8;
        let mut cache = unsafe { cache.as_mut() };
        if cache.is_some() && stripe >= 9 { return; }
        let manual = trace.is_null();
        let line = if manual { &data[newest as usize & 15] }
                   else { unsafe { &*trace.cast::<[u8; BINS]>() } };

        // Draw the oldest history first. The next probe group can overwrite
        // that ring slot before the rest of this frame reaches the LCD.
        if manual || stripe < 4 {
            let first = if manual { 0 } else { (3 - stripe) as usize * 4 };
            let end = if manual { ROWS } else { first + 4 };
            if manual { unsafe { ST7735S_SetWindow(2, 67, width, 32) }; }
            for y in first..end {
                let row = &data[(newest as usize + y) & 15];
                let (left, right) = match cache.as_deref_mut() {
                    Some(c) => heat_span(row, &mut c.history[y % ROWS]),
                    None => (0, BINS),
                };
                if left >= right { continue; }
                for i in left..right {
                    if let Some(triple) = pixels.get_mut(i-left) {
                        *triple = [heat(row.get(i).copied().unwrap_or(0)); 3];
                    }
                }
                let w = ((right-left) * 3) as u8;
                // SAFETY: the span is within the row. PushRow copies w colors.
                unsafe {
                    if !manual { ST7735S_SetWindow(2 + 3 * left as u8, 67 + y as u8 * 2, w, 2); }
                    ST7735S_PushRow(pixels.as_ptr().cast(), w);
                    ST7735S_PushRow(pixels.as_ptr().cast(), w);
                    if !manual { ST7735S_End(); }
                }
            }
            if manual { unsafe { ST7735S_End() }; }
        }
        if manual || stripe >= 4 {
            let (mut top, mut end) = (0, 37);
            if let Some(c) = cache {
                if stripe == 4 {
                    (c.lo, c.hi) = if c.valid != 0 { trace_bounds(line, &c.trace) } else { (0, 37) };
                }
                let first = (stripe - 4) * 8;
                top = first.max(c.lo);
                end = (first + 8).min(c.hi);
                if stripe == 8 {
                    for (i, v) in c.trace.iter_mut().enumerate() { *v = line.get(i).copied().unwrap_or(0); }
                    c.valid = 1;
                }
            }
            if top >= end { return; }
            unsafe { ST7735S_SetWindow(2, 27 + top, width, end - top) };
            for y in top..end {
                trace_row(line, if manual { 20 } else { 40 }, y as usize, &mut pixels);
                unsafe { ST7735S_PushRow(pixels.as_ptr().cast(), width) };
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
    fn redraw_matches_full_plot() {
        let mut old = [0; BINS];
        let mut history: HeatRow = [255; (BINS + 1) / 2];
        let mut painted = [0; BINS];
        for n in 0..=256 {
            let mut next = old;
            next[n % BINS] = n as u8;
            let (lo, hi) = trace_bounds(&next, &old);
            for y in 0..37 {
                if (lo..hi).contains(&y) { continue; }
                let mut before = [[0; 3]; BINS];
                let mut after = before;
                trace_row(&old, 40, y as usize, &mut before);
                trace_row(&next, 40, y as usize, &mut after);
                assert_eq!(before, after);
            }
            let (left, right) = heat_span(&next, &mut history);
            for i in left..right { painted[i] = heat(next[i]); }
            assert_eq!(painted, next.map(heat));
            assert_eq!(heat_span(&next, &mut history), (BINS, 0));
            assert_eq!(trace_bounds(&next, &next), (37, 0));
            old = next;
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
