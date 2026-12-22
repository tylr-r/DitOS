//! Ordered union of up to eight 10 Hz grids. A partial step includes the upper limit.
#![no_std]

#[repr(C)]
#[derive(Default, Copy, Clone)]
pub struct Range {
    lo: u32,
    hi: u32,
    step: u32, // zero disables the range
}

impl Range {
    fn owns(&self, f: u32) -> bool {
        self.step != 0 && f >= self.lo && f <= self.hi
            && (f == self.hi || (f - self.lo) % self.step == 0)
    }
}

#[repr(C)]
#[derive(Default)]
pub struct Sweep {
    ranges: [Range; 8],
    next: u32,
    index: u8,
    budget: u8,
    turn: u8,
    adaptive: u8,
}

impl Sweep {
    fn owner(&self, f: u32) -> Option<usize> {
        self.ranges.iter().position(|r| r.owns(f))
    }

    fn advance(&mut self, recent: &[u32; 8]) -> u32 {
        // The ordinary cursor never moves during a revisit. A rotating index
        // prevents a long conversation from crowding out other recent finds.
        if self.adaptive != 0 && self.budget >= 16 {
            self.budget = 0;
            for _ in 0..8 {
                let f = recent[(self.turn & 7) as usize];
                self.turn = self.turn.wrapping_add(1);
                if f != 0 && f != self.next && self.owner(f).is_some() {
                    return f;
                }
            }
        }
        // Bound work even for interleaved, nearly identical grids. Returning
        // zero yields to the keypad, then we continue at the same cursor.
        for _ in 0..24 {
            let i = (self.index & 7) as usize;
            let r = self.ranges[i];
            if r.step == 0 || self.next > r.hi {
                self.next = 0;
                self.index = ((i + 1) & 7) as u8;
                continue;
            }
            let f = self.next.max(r.lo);
            self.next = if f == r.hi { r.hi + 1 } else { (f + r.step).min(r.hi) };
            if let Some(earlier) = self.ranges[..i].iter().find(|p| p.owns(f)) {
                // Jump a nested grid in one operation, retaining its final
                // endpoint if it doesn't lie on the earlier grid.
                if earlier.step != 0 && f < r.hi && f < earlier.hi && r.step % earlier.step == 0 {
                    let n = (earlier.hi - f) / r.step + 1;
                    self.next = (f + n * r.step).min(r.hi);
                }
                continue;
            }
            self.budget = self.budget.wrapping_add(1);
            return f;
        }
        0
    }
}

// Low 28 bits are frequency, high nibble is the owning band. The C side
// supplies validated ranges up to 1300 MHz (130,000,000 units).
#[no_mangle]
pub extern "C" fn sweep_next(s: &mut Sweep, recent: &[u32; 8]) -> u32 {
    let f = s.advance(recent);
    if f == 0 { return 0; }
    f | ((s.owner(f).unwrap_or(0) as u32) << 28)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn mixed_overlaps_and_partial_steps() {
        for a in [500, 625, 1000, 1250, 2500] {
            for b in [500, 625, 1000, 1250, 2500] {
                let mut s = Sweep::default();
                for (i, (lo, hi, step)) in [(10000, 20500, a), (15000, 20000, b),
                    (10000, 26445, b), (12500, 49000, a)].into_iter().enumerate() {
                    s.ranges[i] = Range {lo,hi,step};
                }
                let mut found = [false; 49001];
                for _ in 0..250 {
                    let f = s.advance(&[0;8]);
                    if f == 0 { continue; }
                    if f == 10000 && found[10000] { break; }
                    assert!(!found[f as usize]);
                    found[f as usize] = true;
                }
                for (f, present) in found.iter().enumerate() {
                    assert_eq!(*present, s.owner(f as u32).is_some());
                }
            }
        }
    }

    #[test]
    fn adaptive_preserves_the_full_sweep() {
        let mut s = Sweep { adaptive: 1, ..Sweep::default() };
        s.ranges[6] = Range { lo: 2000, hi: 52000, step: 500 };
        let recent = [3000,3500,0,0,0,0,0,0];
        for n in 0..101 {
            if n > 0 && n % 16 == 0 {
                assert_eq!(s.advance(&recent),recent[(n / 16 - 1) % 2]);
            }
            assert_eq!(s.advance(&recent),2000 + n as u32 * 500);
        }
        assert_eq!(s.advance(&recent),2000);
    }
}
