// SPDX-License-Identifier: BSD-2-Clause
//! The value rules: the forms that the fields of the chapter "Values" have, and the small objects made of them.
//!
//! Each function reads one form. The reason of a refusal names no field, as the caller knows it.

use crate::fields::{Fields, Scope};
use crate::json::{short, Value};
use crate::limits;

/// Bytes from `at` on, in the image or in unpacked data
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct Range {
    /// Where they begin
    pub at: u64,
    /// How many they are; none is fine too
    pub size: u64,
}

impl Range {
    /// Where they end. Both parts are at most 2^53 - 1, so that this can't overflow.
    pub fn end(&self) -> u64 {
        self.at.saturating_add(self.size)
    }

    /// Whether they lie in a space of this size. An empty range does so at its end too.
    pub fn is_within(&self, size: u64) -> bool {
        self.end() <= size
    }

    /// Whether another range lies in this one, by the same rule for empty ones
    pub fn contains(&self, other: &Range) -> bool {
        self.at <= other.at && other.end() <= self.end()
    }
}

/// The hash and the size that name an image or a data file
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct FileId {
    /// 64 lower-case hex digits
    pub sha256: String,
    /// At most 4 GiB
    pub size: u64,
}

/// What a line points to an item with
#[derive(Clone, Debug, PartialEq)]
pub struct Pointer {
    /// Never empty
    pub place: Vec<Range>,
    /// The type of the item, as it was written. Two types are the same if their names are.
    pub item_type: String,
    /// Only compared if it is there
    pub guid: Option<u128>,
}

fn string(value: &Value) -> Result<&str, String> {
    match value {
        Value::String(text) => Ok(text),
        _ => Err("it is no string".to_string()),
    }
}

fn number_up_to(value: &Value, least: u64, most: u64) -> Result<u64, String> {
    match value {
        Value::Number(number) if (least..=most).contains(number) => Ok(*number),
        Value::Number(number) => Err(format!("{number} is not from {least} to {most}")),
        _ => Err("it is no number".to_string()),
    }
}

/// The items of a list, which is never empty and may be bounded
pub fn list<'a, T>(
    value: &'a Value,
    most: usize,
    read: impl Fn(&'a Value) -> Result<T, String>,
) -> Result<Vec<T>, String> {
    match value {
        Value::Array(values) if values.is_empty() => Err("the list is empty".to_string()),
        Value::Array(values) if values.len() > most => Err(format!("{} are more than {most}", values.len())),
        Value::Array(values) => values.iter().map(read).collect(),
        _ => Err("it is no list".to_string()),
    }
}

/// A size, an offset or a count
pub fn number(_: Scope, value: &Value) -> Result<u64, String> {
    number_up_to(value, 0, limits::NUMBER)
}

/// A number that begins with 1: the id of a module, a line of a list, and all that is left out instead of 0
pub fn positive(_: Scope, value: &Value) -> Result<u64, String> {
    number_up_to(value, 1, limits::NUMBER)
}

/// The type in the header of a file or section
pub fn header_type(_: Scope, value: &Value) -> Result<u8, String> {
    Ok(number_up_to(value, 0, u64::from(u8::MAX))? as u8)
}

/// The type of a HOB
pub fn hob_type(_: Scope, value: &Value) -> Result<u64, String> {
    number_up_to(value, 0, u64::from(u16::MAX))
}

/// The size of an image, a data file or a payload
pub fn file_size(_: Scope, value: &Value) -> Result<u64, String> {
    number_up_to(value, 0, limits::FILE_BYTES)
}

/// `true` or `false`
pub fn boolean(_: Scope, value: &Value) -> Result<bool, String> {
    match value {
        Value::Boolean(value) => Ok(*value),
        _ => Err("it is neither true nor false".to_string()),
    }
}

/// The only value that `plan` has
pub fn only_true(_: Scope, value: &Value) -> Result<(), String> {
    match value {
        Value::Boolean(true) => Ok(()),
        _ => Err("it has no other value than true".to_string()),
    }
}

/// Text for people, or from the image
pub fn text<'a>(_: Scope, value: &'a Value) -> Result<&'a str, String> {
    let text = string(value)?;
    if text.is_empty() {
        return Err("it is empty".to_string());
    }
    if text.len() > limits::TEXT_CODE_POINTS && text.chars().count() > limits::TEXT_CODE_POINTS {
        return Err(format!("it is longer than {} characters", limits::TEXT_CODE_POINTS));
    }
    Ok(text)
}

/// Words with a hyphen between them, the letters of which `is_letter` tells
fn words<'a>(value: &'a Value, is_letter: fn(u8) -> bool) -> Result<&'a str, String> {
    let text = string(value)?;
    let is_good = text.split('-').all(|word| !word.is_empty() && word.bytes().all(is_letter));
    match is_good {
        true => Ok(text),
        false => Err(format!("{} has another form", short(text))),
    }
}

/// A fixed name by its form. Whether it is a known one is another question.
pub fn fixed<'a>(_: Scope, value: &'a Value) -> Result<&'a str, String> {
    words(value, |c| c.is_ascii_lowercase() || c.is_ascii_digit())
}

/// The code of a message
pub fn message_code<'a>(_: Scope, value: &'a Value) -> Result<&'a str, String> {
    words(value, |c| c.is_ascii_alphanumeric())
}

fn is_lower_hex(c: u8) -> bool {
    c.is_ascii_digit() || (b'a'..=b'f').contains(&c)
}

/// An address, or a value of the processor or chipset
pub fn address(_: Scope, value: &Value) -> Result<u64, String> {
    let text = string(value)?;
    let digits = text.strip_prefix("0x").unwrap_or_default();
    let has_form = digits == "0" || (1..=16).contains(&digits.len()) && !digits.starts_with('0');
    match u64::from_str_radix(digits, 16) {
        Ok(number) if has_form && digits.bytes().all(is_lower_hex) => Ok(number),
        _ => Err(format!("{} is no address", short(text))),
    }
}

/// A GUID, which has only one way to be written and so is as good as its 128 bits
pub fn guid(_: Scope, value: &Value) -> Result<u128, String> {
    let text = string(value)?;
    let mut parts = text.split('-');
    let has_form = [8, 4, 4, 4, 12].iter().all(|length| parts.next().is_some_and(|part| part.len() == *length))
        && parts.next().is_none();
    let mut number = 0;
    for c in text.bytes().filter(|c| *c != b'-') {
        match c {
            b'0'..=b'9' => number = number << 4 | u128::from(c - b'0'),
            b'A'..=b'F' => number = number << 4 | u128::from(c - b'A' + 10),
            _ => return Err(format!("{} is no GUID", short(text))),
        }
    }
    match has_form {
        true => Ok(number),
        false => Err(format!("{} is no GUID", short(text))),
    }
}

/// A SHA-256
pub fn sha256<'a>(_: Scope, value: &'a Value) -> Result<&'a str, String> {
    let text = string(value)?;
    match text.len() == 64 && text.bytes().all(is_lower_hex) {
        true => Ok(text),
        false => Err(format!("{} is no SHA-256", short(text))),
    }
}

/// Bytes that may be none, as those of a HOB, a variable or the buffer
pub fn bytes_or_none<'a>(_: Scope, value: &'a Value) -> Result<&'a str, String> {
    let text = string(value)?;
    match text.len() % 2 == 0 && text.bytes().all(is_lower_hex) {
        true => Ok(text),
        false => Err(format!("{} are no bytes", short(text))),
    }
}

/// Bytes, at least one
pub fn bytes<'a>(scope: Scope, value: &'a Value) -> Result<&'a str, String> {
    match bytes_or_none(scope, value)? {
        "" => Err("it is empty".to_string()),
        text => Ok(text),
    }
}

/// The `find` or `write` of a patch: at least one byte, and a `.` for a digit that can be any or stays as it is
pub fn digits<'a>(_: Scope, value: &'a Value) -> Result<&'a str, String> {
    let text = string(value)?;
    match !text.is_empty() && text.len() % 2 == 0 && text.bytes().all(|c| c == b'.' || is_lower_hex(c)) {
        true => Ok(text),
        false => Err(format!("{} are no digits of a patch", short(text))),
    }
}

/// A decimal number without leading zeros, as in a path or in `which`
fn decimal(text: &str) -> Option<u64> {
    let has_form = text.bytes().all(|c| c.is_ascii_digit()) && (text.len() == 1 || !text.starts_with('0'));
    text.parse().ok().filter(|number| has_form && *number <= limits::NUMBER)
}

/// The rows that lead to an item
pub fn path(_: Scope, value: &Value) -> Result<Vec<u64>, String> {
    let text = string(value)?;
    let mut rows = Vec::new();
    for row in text.split('.') {
        if rows.len() == limits::PATH_ROWS {
            return Err(format!("it has more than {} rows", limits::PATH_ROWS));
        }
        rows.push(decimal(row).ok_or_else(|| format!("{} is no path", short(text)))?);
    }
    Ok(rows)
}

/// Which of several items a change means
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Which {
    /// Each of them, but not none
    All,
    /// The item `number` of exactly `count`
    One {
        /// Counted from 1
        number: u64,
        /// How many have to fit
        count: u64,
    },
}

/// The form of `which`
pub fn which(_: Scope, value: &Value) -> Result<Which, String> {
    let text = string(value)?;
    let numbers = text.split_once('/').and_then(|(number, count)| Some((decimal(number)?, decimal(count)?)));
    match numbers {
        _ if text == "all" => Ok(Which::All),
        Some((number, count)) if 1 <= number && number <= count => Ok(Which::One { number, count }),
        _ => Err(format!("{} is neither all nor such as 2/3", short(text))),
    }
}

/// The type of an item. Only `changes` refuse an unknown one, as nobody can tell there what is to be changed.
pub fn item_type<'a>(scope: Scope, value: &'a Value) -> Result<&'a str, String> {
    let name = fixed(scope, value)?;
    match scope.is_strict && scope.names.item_type(name).is_none() {
        true => Err(format!("nothing is known of the type {}", short(name))),
        false => Ok(name),
    }
}

/// A range
pub fn range<'a>(scope: Scope<'a>, value: &'a Value) -> Result<Range, String> {
    let mut fields = Fields::inside(scope, "range", value)?;
    let range = Range { at: fields.always("at", number)?, size: fields.always("size", number)? };
    fields.finish()?;
    Ok(range)
}

/// Any number of ranges but none
pub fn ranges<'a>(scope: Scope<'a>, value: &'a Value) -> Result<Vec<Range>, String> {
    list(value, usize::MAX, |one| range(scope, one))
}

/// Where an item lies: in the image, then in the data of each item around it
pub fn place<'a>(scope: Scope<'a>, value: &'a Value) -> Result<Vec<Range>, String> {
    list(value, limits::PLACE_RANGES, |one| range(scope, one))
}

/// The hash and the size of a file, both always there
pub fn file_id<'a>(scope: Scope<'a>, value: &'a Value) -> Result<FileId, String> {
    let mut fields = Fields::inside(scope, "file", value)?;
    let sha256 = fields.always("sha256", sha256)?.to_string();
    let file = FileId { sha256, size: fields.always("size", file_size)? };
    fields.finish()?;
    Ok(file)
}

/// What points to an item. Its `path` is only a hint, but it is a known field and so needs its form.
pub fn pointer<'a>(scope: Scope<'a>, value: &'a Value) -> Result<Pointer, String> {
    let mut fields = Fields::inside(scope, "item", value)?;
    let pointer = Pointer {
        place: fields.always("place", place)?,
        item_type: fields.always("type", item_type)?.to_string(),
        guid: fields.maybe("guid", guid)?,
    };
    fields.maybe("path", path)?;
    fields.finish()?;
    Ok(pointer)
}

/// Pointers to any number of items but none
pub fn pointers<'a>(scope: Scope<'a>, value: &'a Value) -> Result<Vec<Pointer>, String> {
    list(value, usize::MAX, |one| pointer(scope, one))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::parse;
    use crate::schema::Names;

    fn with(value: &str, check: impl FnOnce(Scope, &Value) -> bool) -> bool {
        with_scope(true, value, check)
    }

    fn with_scope(is_strict: bool, value: &str, check: impl FnOnce(Scope, &Value) -> bool) -> bool {
        let names = Names::load().unwrap();
        let object = parse(format!("{{\"a\":{value}}}").as_bytes()).unwrap();
        check(Scope { names: &names, is_strict }, object.get("a").unwrap())
    }

    /// Whether a form takes a value
    macro_rules! takes {
        ($value:expr, $form:ident) => {
            with($value, |scope, value| $form(scope, value).is_ok())
        };
    }

    /// The same for strings, which are given without their quotes
    fn check(good: &[&str], bad: &[&str], fits: impl Fn(&str) -> bool) {
        good.iter().for_each(|text| assert!(fits(&format!("\"{text}\"")), "{text}"));
        bad.iter().for_each(|text| assert!(!fits(&format!("\"{text}\"")), "{text}"));
        assert!(!fits("7") && !fits("null") && !fits("[]"));
    }

    #[test]
    fn numbers_have_their_bounds() {
        assert!(takes!("0", number) && takes!("9007199254740991", number) && !takes!("\"1\"", number));
        assert!(takes!("1", positive) && !takes!("0", positive));
        assert!(takes!("255", header_type) && !takes!("256", header_type));
        assert!(takes!("65535", hob_type) && !takes!("65536", hob_type));
        assert!(takes!("4294967296", file_size) && !takes!("4294967297", file_size));
        assert!(takes!("true", only_true) && !takes!("false", only_true) && !takes!("1", boolean));
    }

    #[test]
    fn strings_have_their_forms() {
        check(&["0x0", "0x1f", "0xffffffffffffffff"],
              &["0x", "0", "1f", "0x01", "0x00", "0x1F", "0X1f", "0x10000000000000000", "0x+1", "", " 0x1"],
              |v| takes!(v, address));
        check(&["000000A1-1111-4111-8111-0000000000A1"],
              &["000000a1-1111-4111-8111-0000000000a1", "000000A1-1111-4111-8111-0000000000A", "", "----",
                "000000A111114111811100000000000A1", "000000A1-1111-4111-8111-0000000000A1-",
                "000000A-11111-4111-8111-0000000000A1"],
              |v| takes!(v, guid));
        check(&["0001ff"], &["", "0", "0001FF", "00 1", "0x00"], |v| takes!(v, bytes));
        check(&["", "00"], &["0", "0g"], |v| takes!(v, bytes_or_none));
        check(&["4.", "..", "00"], &["", ".", "4,", "A0"], |v| takes!(v, digits));
        check(&["dxe-driver", "16-bit", "a"],
              &["", "-", "a-", "-a", "a--b", "Dxe", "a_b", "\u{e4}"],
              |v| takes!(v, fixed));
        check(&["VOL-012", "no-version", "A"], &["", "VOL_012", "VOL-", "VOL 1"], |v| takes!(v, message_code));
        check(&["all", "2/3", "1/1", "9007199254740991/9007199254740991"],
              &["", "3/2", "0/1", "1/0", "01/2", "1/02", "1", "/", "1/", "ALL", "1/2/3", "+1/2", "1/9007199254740992"],
              |v| takes!(v, which));
        check(&["0", "0.0.1", "0.9007199254740991"],
              &["", ".", "0.", "0.01", "00", "0.-1", "0.9007199254740992", "0. 1"],
              |v| takes!(v, path));
        check(&["volume"], &["no-such-type", "Volume", ""], |v| takes!(v, item_type));
        check(&["volume", "no-such-type"], &["Volume", "", "no--type"],
              |v| with_scope(false, v, |scope, value| item_type(scope, value).is_ok()));
    }

    #[test]
    fn a_pointer_keeps_the_type_as_it_was_written() {
        let value = r#"{"place":[{"at":0,"size":1}],"type":"no-such-type"}"#;
        assert!(with_scope(false, value, |scope, value| pointer(scope, value).unwrap().item_type == "no-such-type"));
        assert!(!takes!(value, pointer) && takes!(&value.replace("no-such-type", "region"), pointer));
    }

    #[test]
    fn lists_and_texts_are_bounded() {
        let ranges = |count: usize| format!("[{}]", vec!["{\"at\":0,\"size\":0}"; count].join(","));
        assert!(takes!(&ranges(1), place) && takes!(&ranges(32), place));
        assert!(!takes!(&ranges(0), place) && !takes!(&ranges(33), place));
        let rows = |count: usize| format!("\"{}\"", vec!["0"; count].join("."));
        assert!(takes!(&rows(128), path) && !takes!(&rows(129), path));
        // Characters are counted, not their bytes and not their escapes
        for character in ["a", "\u{1f600}", "\\ud83d\\ude00", "\\n"] {
            assert!(takes!(&format!("\"{}\"", character.repeat(65_536)), text));
            assert!(!takes!(&format!("\"{}\"", character.repeat(65_537)), text));
        }
        assert!(!takes!("\"\"", text));
    }

    #[test]
    fn empty_ranges_lie_at_the_end_too() {
        let range = |at, size| Range { at, size };
        assert!(range(4, 0).is_within(4) && !range(5, 0).is_within(4) && !range(4, 1).is_within(4));
        assert!(range(2, 4).contains(&range(6, 0)) && range(2, 4).contains(&range(2, 4)));
        assert!(!range(2, 4).contains(&range(7, 0)) && !range(2, 4).contains(&range(1, 2)));
    }
}
