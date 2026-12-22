//! Reception history for the UV-5R Mini's 21-column display.
#![no_std]

// Each time field has two digits and a unit. Use days before hours overflow.
fn span(ms: u32) -> [u8; 3] {
    let seconds = ms / 1000;
    let (n, unit) = match seconds {
        0..60 => (seconds, b'S'),
        60..3600 => (seconds / 60, b'M'),
        3600..86400 => (seconds / 3600, b'H'),
        _ => (seconds / 86400, b'D'),
    };
    let tens = if n < 10 { b' ' } else { b'0' + (n / 10) as u8 };
    [tens, b'0' + (n % 10) as u8, unit]
}

fn digits(field: &mut [u8], mut value: u32, pad: bool) {
    for cell in field.iter_mut().rev() {
        *cell = b'0' + (value % 10) as u8;
        value /= 10;
        if !pad && value == 0 {
            break;
        }
    }
}

fn row(side: u8, channel: i16, freq: u32, length: u32, age: u32) -> [u8; 22] {
    let mut line = *b"A                    \0";
    if side != 0 {
        line[0] = b'B';
    }
    if channel >= 0 {
        line[2] = b'C';
        line[3] = b'H';
        digits(&mut line[5..8], channel as u32 + 1, true);
    } else {
        // Frequencies are in 10 Hz units. Keep all five fractional digits.
        digits(&mut line[2..6], freq / 100_000, false);
        line[6] = b'.';
        digits(&mut line[7..12], freq % 100_000, true);
    }
    [line[13], line[14], line[15]] = span(length);
    [line[18], line[19], line[20]] = span(age);
    line
}

#[cfg(not(test))]
mod screen {
    use core::ffi::CStr;

    // The shim translates native radio structures and color roles.
    unsafe extern "C" {
        fn heard_read(index: u8, freq: *mut u32, end: *mut u32, len: *mut u32,
                      channel: *mut i16, side: *mut u8) -> bool;
        fn heard_print(y: u8, text: *const u8, selected: bool);
        fn heard_frame(title: *const u8, columns: *const u8, keys: *const u8);
    }

    fn print(y: u8, text: &CStr, selected: bool) {
        // SAFETY: the LCD consumes this NUL-terminated text during the call.
        unsafe { heard_print(y, text.as_ptr().cast(), selected) }
    }

    #[no_mangle]
    pub extern "C" fn heard_draw(full: bool, selected: u8, now: u32) {
        if full {
            // SAFETY: all three strings are static and NUL-terminated.
            unsafe {
                heard_frame(c"ACTIVITY".as_ptr().cast(), c"  CH / MHZ   LEN  AGO".as_ptr().cast(),
                            c"MENU TUNE     0 CLEAR".as_ptr().cast());
            }
        }
        for index in 0..7 {
            let y = 28 + index * 12;
            let (mut freq, mut end, mut len, mut ch, mut side) = (0, 0, 0, 0, 0);
            // SAFETY: these distinct stack slots live until the shim returns.
            let found = unsafe {
                heard_read(index, &mut freq, &mut end, &mut len, &mut ch, &mut side)
            };
            if found {
                let line = super::row(side, ch, freq, len, now.wrapping_sub(end));
                // SAFETY: row fills only the first 21 bytes with printable ASCII.
                print(y, unsafe { CStr::from_bytes_with_nul_unchecked(&line) }, index == selected);
            } else {
                print(y, if index == 0 { c"NO RECEPTIONS YET    " } else { c"                     " }, false);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn frequency_preserves_ten_hertz_and_fits_four_digit_mhz() {
        assert_eq!(&row(0, -1, 46_256_250, 4000, 5000), b"A  462.56250  4S   5S\0");
        assert_eq!(&row(1, -1, 130_000_000, 60000, 3600000), b"B 1300.00000  1M   1H\0");
        assert_eq!(&row(0, -1, 1_800_001, 500, 0), b"A   18.00001  0S   0S\0");
    }

    #[test]
    fn channels_are_one_based() {
        assert_eq!(&row(0, 0, 0, 12000, 200000), b"A CH 001     12S   3M\0");
        assert_eq!(&row(1, 998, 0, 125000, 380000), b"B CH 999      2M   6M\0");
    }

    #[test]
    fn times_fit_three_cells() {
        for (ms, expected) in [(59_999, b"59S"), (60_000, b" 1M"), (3_599_999, b"59M"),
            (3_600_000, b" 1H"), (86_400_000, b" 1D"), (u32::MAX, b"49D")] {
            assert_eq!(&span(ms), expected);
        }
    }
}
