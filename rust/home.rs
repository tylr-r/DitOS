//! DitOS single-channel display. Draw directly to the LCD, without a framebuffer.
#![no_std]

const DIGITS: [[u8; 9]; 10] = [
    [30,51,33,33,33,33,33,51,30], [4,12,28,4,4,4,4,4,31],
    [30,51,33,1,6,12,24,48,63], [30,51,1,3,14,3,1,51,30],
    [2,6,14,26,50,34,63,2,2], [63,32,32,62,3,1,1,51,30],
    [14,24,48,32,62,35,33,51,30], [63,1,3,6,4,12,8,24,16],
    [30,51,33,51,30,51,33,51,30], [30,51,33,49,31,1,3,6,28],
];

fn places(freq: u32) -> u8 {
    if freq >= 100_000_000 { 4 } else if freq >= 10_000_000 { 3 } else { 2 }
}

// One centered line, including five fractional digits and the unit.
fn start(freq: u32) -> u8 { 31 - 4 * places(freq) }

fn name_layout(len: u8) -> (u8, u8, u8) {
    let (stride, width) = if len > 9 { (9, 8) } else { (12, 10) };
    (64 - (len.saturating_sub(1) * stride + width + 1) / 2, stride, width)
}

// Frequency offsets use 10 Hz units. Avoid rounding away a nonzero split.
fn offset(out: &mut [u8; 17], rx: u32, tx: u32) -> usize {
    if tx == rx || tx == 0 { return 0; }
    let delta = rx.abs_diff(tx);
    let mut n = 0;
    let mut push = |ch| {
        if let Some(p) = out.get_mut(n) { *p = ch; n += 1; }
    };
    push(if tx > rx { b'+' } else { b'-' });
    let mut div = 100_000_000;
    while div > 100_000 && delta < div { div /= 10; }
    while div != 0 {
        push(b'0' + (delta / div % 10) as u8);
        if div <= 100_000 && delta % div == 0 { break; }
        if div == 100_000 { push(b'.'); }
        div /= 10;
    }
    n
}

#[cfg(not(test))]
mod lcd {
    use super::*;

    unsafe extern "C" {
        fn ST7735S_SetWindow(x: u8, y: u8, w: u8, h: u8);
        fn ST7735S_PushPixel(color: u16);
        fn ST7735S_End();
        fn UI_PrintString(s: *const u8, x: u8, y: u8, fg: u16, bg: u16, scale: u8) -> u8;
        static gFont5x7: [[u8; 5]; 64];
    }

    fn window(x: u8, y: u8, w: u8, h: u8, pixel: impl Fn(u8, u8) -> u16) {
        // SAFETY: only the foreground screen owns the LCD during this synchronous call.
        unsafe {
            ST7735S_SetWindow(x, y, w, h);
            for r in 0..h {
                for c in 0..w { ST7735S_PushPixel(pixel(c, r)); }
            }
            ST7735S_End();
        }
    }

    fn text(s: &[u8], x: u8, y: u8, fg: u16, bg: u16) {
        if s.last() == Some(&0) {
            // SAFETY: terminated ASCII, copied to the LCD before return.
            unsafe { UI_PrintString(s.as_ptr(), x, y, fg, bg, 1); }
        }
    }

    // SAFETY: the bridge passes a valid channel name of len bytes, up to 12.
    #[no_mangle]
    pub unsafe extern "C" fn home_name(name: *const u8, len: u8, fg: u16, bg: u16) {
        let len = len.min(12);
        let (mut x, stride, width) = name_layout(len);
        for &ch in unsafe { core::slice::from_raw_parts(name, len as usize) }.iter() {
            let upper = ch.to_ascii_uppercase();
            let code = if (32..=95).contains(&upper) { upper } else { b'?' };
            // SAFETY: the built-in ASCII table is immutable, with codes 32..95.
            let glyph = unsafe { &gFont5x7[(code-32) as usize] };
            window(x,35,width,14,|c,r| {
                let col = if width == 8 { (c*4+3)/7 } else { c/2 };
                if glyph.get(col as usize).copied().unwrap_or(0) & (1 << (r/2)) != 0 { fg } else { bg }
            });
            x += stride;
        }
    }

    #[no_mangle]
    pub extern "C" fn home_frequency(freq: u32, prev: u32, fg: u16, dim: u16, bg: u16) {
        let mut x = start(freq);
        let mut div = match places(freq) { 4 => 100_000_000, 3 => 10_000_000, _ => 1_000_000 };
        while div != 0 {
            if div == 10_000 {
                if prev == 0 { window(x,65,2,2,|_,_| fg); }
                x += 5;
            }
            let digit = freq / div % 10;
            if prev == 0 || prev / div % 10 != digit {
                let glyph = &DIGITS[digit as usize];
                window(x,58,6,9,|c,r| {
                    if glyph.get(r as usize).copied().unwrap_or(0) & (32 >> c) != 0 { fg } else { bg }
                });
            }
            div /= 10;
            x += 8;
        }
        if prev == 0 { text(b"MHZ\0",x+4,60,dim,bg); }
    }

    // SAFETY: mode is a NUL-terminated string of at most 8 characters.
    #[no_mangle]
    pub unsafe extern "C" fn home_flags(mode: *const u8, len: u8, narrow: u8, power: u8,
                                      sq: u8, dim: u16, bg: u16) {
        unsafe { UI_PrintString(mode,7,110,dim,bg,1); }
        let x = 31.max(7+6*(len.min(8)+1));
        text(if narrow != 0 { b"N\0" } else { b"W\0" },x,110,dim,bg);
        match power {
            1 => text(b"L\0",x+18,110,0x06ec,bg),
            2 => text(b"H\0",x+18,110,0xfa8a,bg),
            _ => (),
        }
        text(&[b'S',b'Q',b'0'+sq%10,0],104,110,0x5ddf,bg);
    }

    // SAFETY: tone points to len bytes followed by NUL. Direction is 1 RX, 2 TX, 3 both.
    #[no_mangle]
    pub unsafe extern "C" fn home_details(rx: u32, tx: u32, tone: *const u8, len: u8,
                                         dir: u8, dim: u16, bg: u16) {
        let mut buf = [0;17];
        let n = offset(&mut buf,rx,tx);
        let prefix = if dir == 1 || dir == 2 { 3 } else { 0 };
        let count = len.min(13) + prefix;
        let split = n + count as usize > 18;
        if n != 0 {
            if n + 4 + count as usize <= 18 || split {
                for (i, &ch) in b" MHZ".iter().enumerate() {
                    if let Some(p) = buf.get_mut(n+i) { *p = ch; }
                }
            }
            text(&buf,7,96,dim,bg);
        }
        if len != 0 {
            let x = 122 - 6*count;
            let y = if split { 86 } else { 96 };
            if prefix != 0 { text(if dir == 1 { b"RX\0" } else { b"TX\0" },x,y,dim,bg); }
            unsafe { UI_PrintString(tone,x+6*prefix,y,dim,bg,1); }
        }
    }

    // Position in the eligible list. Smart Scan may revisit a channel out of order.
    #[no_mangle]
    pub extern "C" fn home_cursor(pos: u32, total: u32, fg: u16, dim: u16, bg: u16) {
        // The largest span covers the full receive range in kHz.
        if pos == 0 || pos > total || total > 1_300_001 { return; }
        let x = ((pos - 1) * 108 / total.saturating_sub(1).max(1)) as u8;
        window(7,77,114,6,|col,row| {
            if col >= x && col < x+6 { fg } else if row == 2 || row == 3 { dim } else { bg }
        });
    }

    #[no_mangle]
    pub extern "C" fn home_meter(bars: u8, fg: u16, bg: u16) {
        let lit = (bars.min(7)*23+3)/7;
        window(7,77,114,6,|x,_| {
            if x%5 == 4 { bg } else if x/5 < lit { fg } else { 0x31a8 }
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn name_and_frequency_fit() {
        for len in 1..=12 {
            let (x, step, width) = name_layout(len);
            assert!(x >= 7 && x+(len-1)*step+width <= 121);
        }
        for (freq,x) in [(1_800_000,23),(9_999_999,23),(10_000_000,19),
                         (99_999_999,19),(100_000_000,15),(130_000_000,15)] {
            assert_eq!(start(freq),x);
        }
        assert!(DIGITS.iter().flatten().all(|&row|row<64));
    }

    #[test]
    fn exact_split() {
        for (tx,want) in [(0,""),(46_270_000,""),(46_770_000,"+5"),(46_210_000,"-0.6"),
                          (46_270_001,"+0.00001"), (130_000_000,"+837.3")] {
            let mut out = [0;17];
            let len = offset(&mut out,46_270_000,tx);
            assert_eq!(&out[..len],want.as_bytes());
        }
    }
}
