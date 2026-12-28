// SPDX-License-Identifier: BSD-2-Clause
//! The rules for the name of a payload file in `changes`, which has to stay below the folder of the stream.
//!
//! Only the name is looked at here, as this reader never opens such a file. It has no Unicode tables, so that it takes
//! a name that isn't in NFC or has format characters, as the text allows.

use crate::json::{short, Value};
use crate::limits;

/// The names of devices on Windows, which are such with any extension too
const DEVICES: [&str; 7] = ["NUL", "CON", "PRN", "AUX", "CONIN$", "CONOUT$", "CLOCK$"];
/// These are devices with one digit behind them
const NUMBERED_DEVICES: [&str; 2] = ["COM", "LPT"];

/// Checks the name in a value
pub fn check(value: &Value) -> Result<(), String> {
    let Value::String(name) = value else { return Err("it is no string".to_string()) };
    if name.len() > limits::NAME_BYTES {
        return Err(format!("it is longer than {} bytes", limits::NAME_BYTES));
    }
    if let Some(c) = name.chars().find(|c| matches!(c, '\\' | ':') || c.is_control()) {
        return Err(format!("{:?} is not allowed in the name of a file", c));
    }
    name.split('/').try_for_each(|segment| check_segment(segment).map_err(|why| format!("{}: {why}", short(name))))
}

fn check_segment(segment: &str) -> Result<(), &'static str> {
    if segment.len() > limits::SEGMENT_BYTES {
        return Err("a part of it is longer than 255 bytes");
    }
    if segment.is_empty() {
        return Err("a part of it is empty");
    }
    // This covers "." and ".." too, and all that consists only of dots and spaces
    if segment.ends_with(['.', ' ']) {
        return Err("a part of it ends in a period or a space");
    }
    match is_device(segment) {
        true => Err("a part of it is the name of a device"),
        false => Ok(()),
    }
}

fn is_device(segment: &str) -> bool {
    let stem = segment.split('.').next().unwrap_or_default().trim_end_matches(' ');
    if DEVICES.iter().any(|device| stem.eq_ignore_ascii_case(device)) {
        return true;
    }
    let mut start = stem.chars();
    let digit = start.next_back();
    matches!(digit, Some('1'..='9' | '\u{b9}' | '\u{b2}' | '\u{b3}'))
        && NUMBERED_DEVICES.iter().any(|device| start.as_str().eq_ignore_ascii_case(device))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn is_good(name: &str) -> bool {
        check(&Value::String(name.to_string())).is_ok()
    }

    #[test]
    fn stays_below_the_folder() {
        for good in ["a", "new files/Another.ffs", ".hidden", "a..b", "x.NUL", "COM0", "COM10", "COMx", "NULL",
                     "\u{e4}/b",
                     "CONSOLE.txt", " NUL", "LPT", "a b", "COM\u{b2}x"] {
            assert!(is_good(good), "{good:?}");
        }
        for bad in ["", "/a", "a/", "a//b", ".", "..", "../a", "a/../b", "a/.", "a.", "a ", "a /b", "...", ". .",
                    "a\\b",
                    "C:a", "a:b", "a\nb", "a\u{7f}", "a\u{85}b", "NUL", "nul", "Nul.a.b", "nul .txt", "a/con", "CONIN$",
                    "conout$.x", "clock$", "COM1", "com9.txt", "LPT\u{b9}", "lpt\u{b3}.a", "COM\u{b2}", "AUX.", "prn"] {
            assert!(!is_good(bad), "{bad:?}");
        }
    }

    #[test]
    fn its_length_is_in_bytes() {
        assert!(is_good(&"a".repeat(255)) && !is_good(&"a".repeat(256)));
        assert!(is_good(&"\u{e4}".repeat(127)) && !is_good(&"\u{e4}".repeat(128)));
        let long = vec!["a".repeat(255); 16].join("/");
        assert_eq!(long.len(), 4095);
        assert!(is_good(&long));
        assert!(!is_good(&(long.clone() + "/a")));
        assert!(is_good(&format!("{}/{}", vec!["a".repeat(204); 19].join("/"), "a".repeat(201))));
    }
}
