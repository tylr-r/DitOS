//! A seven-slot window over the radio's existing zone-aware memory iterator.
//! Never tune or retain a second copy of the channel records while browsing.
#![no_std]

const ROWS: usize = 7;

#[repr(C)]
#[derive(Default)]
pub struct Browser {
    slots: [i16; ROWS],
    count: u8,
    selected: u8,
}

impl Browser {
    fn open(&mut self, current: i32, next: impl Fn(i32, i32) -> i32) {
        *self = Self::default();
        // Asking for the successor of current-1 also handles empty slots and zones.
        let start = next(current.max(0) - 1, 1);
        if start < 0 { return; }
        self.slots[0] = start as i16;
        self.count = 1;
        // Keep the preview near the middle. Never mix the last and first pages.
        let mut more_above = true;
        while self.count < ROWS as u8 {
            let n = self.count as usize;
            if more_above && self.selected < 3 {
                more_above = self.prepend(&next);
                continue;
            }
            let Some(&last) = self.slots.get(n-1) else { break };
            let last = last as i32;
            let below = next(last, 1);
            if below <= last { break; }
            let Some(item) = self.slots.get_mut(n) else { break };
            *item = below as i16;
            self.count += 1;
        }
        while more_above && self.count < ROWS as u8 { more_above = self.prepend(&next); }
    }

    fn prepend(&mut self, next: &impl Fn(i32, i32) -> i32) -> bool {
        let first = self.slots[0] as i32;
        if first == 0 { return false; }
        let prev = next(first, -1);
        if prev < 0 || prev >= first { return false; }
        let mut carry = prev as i16;
        for slot in &mut self.slots {
            core::mem::swap(slot, &mut carry);
        }
        self.selected += 1;
        self.count += 1;
        true
    }

    fn step(&mut self, dir: i32, next: impl Fn(i32, i32) -> i32) {
        if self.count == 0 { return; }
        let pos = self.selected as i32 + dir;
        if (0..self.count as i32).contains(&pos) {
            self.selected = pos as u8;
        } else {
            let Some(&here) = self.slots.get(self.selected as usize) else { return };
            let slot = next(here as i32, dir);
            self.open(slot, next);
        }
    }
}

// SAFETY: the caller owns a matching Browser and supplies a synchronous memory iterator.
#[no_mangle]
pub unsafe extern "C" fn channel_window(view: &mut Browser, current: i32, dir: i32,
                                       next: extern "C" fn(i32, i32) -> i32) {
    if dir == 0 { view.open(current, |n,d| next(n,d)); }
    else { view.step(dir, |n,d| next(n,d)); }
}

// 10 Hz units. Keep five places even on four-digit MHz channels.
#[no_mangle]
pub extern "C" fn channel_mhz(buf: &mut [u8; 11], f: u32) {
    let mut v = f;
    let digits = if f >= 100_000_000 { 4 } else if f >= 10_000_000 { 3 }
                 else if f >= 1_000_000 { 2 } else { 1 };
    for (i, byte) in buf.iter_mut().enumerate().rev() {
        *byte = if i >= digits + 6 { 0 } else if i == digits { b'.' }
                else { let d = b'0' + (v % 10) as u8; v /= 10; d };
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn sparse_banks_wrap_and_skip_holes() {
        let slots = [0, 2, 9, 44, 100, 231, 459, 600, 730, 910, 998];
        for len in 0..=slots.len() {
            let bank = &slots[..len];
            let next = |n, d| {
                if bank.is_empty() { return -1; }
                if d > 0 { *bank.iter().find(|&&s| s>n).unwrap_or(&bank[0]) }
                else { *bank.iter().rev().find(|&&s| s<n).unwrap_or(&bank[len-1]) }
            };
            let mut b = Browser::default();
            b.open(-1,next);
            assert_eq!(b.count as usize, len.min(ROWS));
            for direction in [1,-1] {
                let mut expected = 0;
                for _ in 0..len*2 {
                    let window = &b.slots[..b.count as usize];
                    assert!(window.windows(2).all(|p| p[0] < p[1]));
                    assert_eq!(window[b.selected as usize] as i32,expected);
                    expected = next(expected,direction);
                    b.step(direction,next);
                }
            }
        }
    }
    #[test]
    fn mhz_precision() {
        for (freq, value) in [(0, "0.00000"), (60_000, "0.60000"), (1_800_000, "18.00000"),
                              (46_256_250, "462.56250"), (129_650_001, "1296.50001")] {
            let mut buf = [255;11];
            channel_mhz(&mut buf,freq);
            assert_eq!(&buf[..value.len()],value.as_bytes());
            assert_eq!(buf[value.len()],0);
        }
    }
}
