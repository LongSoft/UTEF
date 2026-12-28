// SPDX-License-Identifier: BSD-2-Clause
//! The token rules of the JSON profile: a parser that refuses what they refuse, in skipped fields too.
//!
//! JSON libraries take fractions, keep one of two equal fields, or replace half a surrogate pair. After that nobody can
//! see what was in the line, so the rules have to be enforced here, on the tokens.

use crate::limits::{DEPTH, NUMBER};
use std::collections::HashSet;

/// Above so many fields a hash set finds equal ones; below, comparing each with each is faster
const FEW_FIELDS: usize = 12;

/// A value of JSON. Numbers are whole numbers up to 2^53 - 1, as the profile has no others.
#[derive(Clone, Debug, PartialEq)]
#[allow(missing_docs)]
pub enum Value {
    Null,
    Boolean(bool),
    Number(u64),
    String(String),
    Array(Vec<Value>),
    Object(Object),
}

/// An object with its fields in the order of the line, no two with the same name
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Object(Vec<(String, Value)>);

impl Object {
    /// The value of a field
    pub fn get(&self, name: &str) -> Option<&Value> {
        self.0.iter().find(|field| field.0 == name).map(|field| &field.1)
    }

    /// All fields with their names
    pub fn iter(&self) -> impl Iterator<Item = (&str, &Value)> {
        self.0.iter().map(|field| (field.0.as_str(), &field.1))
    }

    /// The name of a field that is there twice
    fn twice(&self) -> Option<&str> {
        let mut names = self.0.iter().map(|field| field.0.as_str());
        if self.0.len() <= FEW_FIELDS {
            let before = |(i, name)| self.0.iter().take(i).any(|field| field.0 == name);
            return self.iter().map(|field| field.0).enumerate().find(|one| before(*one)).map(|one| one.1);
        }
        let mut seen = HashSet::with_capacity(self.0.len());
        names.find(|name| !seen.insert(*name))
    }
}

/// Reads the one object of a line, given without its line feed
pub fn parse(line: &[u8]) -> Result<Object, String> {
    read(line, true)
}

/// Checks a line whose lists nobody looks at any more, and leaves them empty. A list of a million zeros takes many
/// times the memory of its line, so it is only kept if it is needed.
pub fn check(line: &[u8]) -> Result<Object, String> {
    read(line, false)
}

fn read(line: &[u8], keeps_lists: bool) -> Result<Object, String> {
    let text = std::str::from_utf8(line).map_err(|fault| format!("byte {} is no UTF-8", fault.valid_up_to() + 1))?;
    let mut parser = Parser { text, bytes: line, at: 0, keeps_lists };
    if parser.peek() != Some(b'{') {
        return Err("the line is no object".to_string());
    }
    let object = parser.object(1)?;
    match parser.peek() {
        None => Ok(object),
        Some(_) => Err(format!("something stands behind the object, at {}", parser.position())),
    }
}

/// The beginning of a text of the stream, for a reason: short, and without control characters
pub fn short(text: &str) -> String {
    const MOST: usize = 48;
    let mut out: String = text.chars().take(MOST).map(|c| if c.is_control() { '?' } else { c }).collect();
    if text.chars().nth(MOST).is_some() {
        out.push_str("...");
    }
    out
}

/// A text as a JSON string in ASCII, so that nothing in it can act on a terminal
pub fn quote(text: &str) -> String {
    let mut out = String::with_capacity(text.len() + 2);
    out.push('"');
    for c in text.chars() {
        match c {
            '"' | '\\' => out.extend(['\\', c]),
            ' '..='~' => out.push(c),
            _ => c.encode_utf16(&mut [0; 2]).iter().for_each(|unit| out.push_str(&format!("\\u{unit:04x}"))),
        }
    }
    out.push('"');
    out
}

struct Parser<'a> {
    text: &'a str,
    bytes: &'a [u8],
    at: usize,
    keeps_lists: bool,
}

impl Parser<'_> {
    fn peek(&self) -> Option<u8> {
        self.bytes.get(self.at).copied()
    }

    fn position(&self) -> String {
        format!("byte {}", self.at + 1)
    }

    fn part(&self, from: usize, to: usize) -> &str {
        self.text.get(from..to).unwrap_or_default()
    }

    /// Says what is there instead of what the grammar wants
    fn wrong<T>(&self, wanted: &str) -> Result<T, String> {
        match self.text.get(self.at..).and_then(|rest| rest.chars().next()) {
            Some(c) => Err(format!("{wanted} is missing at {}, there is {:?}", self.position(), c)),
            None => Err(format!("{wanted} is missing at the end of the line")),
        }
    }

    /// Only space and tab may stand between tokens
    fn skip_blanks(&mut self) {
        while matches!(self.peek(), Some(b' ' | b'\t')) {
            self.at += 1;
        }
    }

    /// Takes this byte if it is the next one
    fn take(&mut self, wanted: u8) -> bool {
        let is_there = self.peek() == Some(wanted);
        self.at += usize::from(is_there);
        is_there
    }

    /// `depth` is that of this object. As it is bounded, so is the recursion.
    fn object(&mut self, depth: usize) -> Result<Object, String> {
        self.open(depth)?;
        let mut object = Object::default();
        self.skip_blanks();
        if self.take(b'}') {
            return Ok(object);
        }
        loop {
            self.skip_blanks();
            if self.peek() != Some(b'"') {
                return self.wrong("the name of a field");
            }
            let name = self.string()?;
            self.skip_blanks();
            if !self.take(b':') {
                return self.wrong("a colon");
            }
            // Own additions are never read, but the token rules hold in them too
            let keeps_lists = self.keeps_lists;
            self.keeps_lists &= !name.starts_with("x-");
            object.0.push((name, self.value(depth)?));
            self.keeps_lists = keeps_lists;
            if self.take(b'}') {
                break;
            }
            if !self.take(b',') {
                return self.wrong("a comma or the end of an object");
            }
        }
        match object.twice() {
            Some(name) => Err(format!("the field {} is there twice", short(name))),
            None => Ok(object),
        }
    }

    fn array(&mut self, depth: usize) -> Result<Vec<Value>, String> {
        self.open(depth)?;
        let mut values = Vec::new();
        self.skip_blanks();
        if self.take(b']') {
            return Ok(values);
        }
        loop {
            let value = self.value(depth)?;
            if self.keeps_lists {
                values.push(value);
            }
            if self.take(b']') {
                return Ok(values);
            }
            if !self.take(b',') {
                return self.wrong("a comma or the end of an array");
            }
        }
    }

    /// Takes the bracket that begins an object or an array
    fn open(&mut self, depth: usize) -> Result<(), String> {
        if depth > DEPTH {
            return Err(format!("the line nests more than {DEPTH} objects and arrays"));
        }
        self.at += 1;
        Ok(())
    }

    /// A value with the blanks around it, inside of something at this depth
    fn value(&mut self, depth: usize) -> Result<Value, String> {
        self.skip_blanks();
        let value = match self.peek() {
            Some(b'{') => Value::Object(self.object(depth + 1)?),
            Some(b'[') => Value::Array(self.array(depth + 1)?),
            Some(b'"') => Value::String(self.string()?),
            Some(b'0'..=b'9' | b'-' | b'+' | b'.') => Value::Number(self.number()?),
            Some(c) if c.is_ascii_alphabetic() => self.word()?,
            _ => return self.wrong("a value"),
        };
        self.skip_blanks();
        Ok(value)
    }

    /// Takes the bytes that fit, and returns where they began
    fn run(&mut self, fits: impl Fn(u8) -> bool) -> usize {
        let from = self.at;
        while self.peek().is_some_and(&fits) {
            self.at += 1;
        }
        from
    }

    fn word(&mut self) -> Result<Value, String> {
        let from = self.run(|c| c.is_ascii_alphanumeric());
        match self.part(from, self.at) {
            "true" => Ok(Value::Boolean(true)),
            "false" => Ok(Value::Boolean(false)),
            "null" => Ok(Value::Null),
            other => Err(format!("{} is no JSON", short(other))),
        }
    }

    fn number(&mut self) -> Result<u64, String> {
        // The whole token is taken, also what is wrong in it, so that the reason can name it
        let from = self.run(|c| c.is_ascii_digit() || matches!(c, b'-' | b'+' | b'.' | b'e' | b'E'));
        let token = self.part(from, self.at);
        let is_plain = token.bytes().all(|c| c.is_ascii_digit()) && (token.len() == 1 || !token.starts_with('0'));
        match token.parse::<u64>() {
            Ok(number) if is_plain && number <= NUMBER => Ok(number),
            _ => Err(format!("the number {} is not allowed", short(token))),
        }
    }

    fn string(&mut self) -> Result<String, String> {
        self.at += 1;
        let mut out = String::new();
        loop {
            let from = self.run(|c| c != b'"' && c != b'\\' && c >= 0x20);
            out.push_str(self.part(from, self.at));
            match self.peek() {
                Some(b'"') => {
                    self.at += 1;
                    return Ok(out);
                }
                Some(b'\\') => out.push(self.escape()?),
                Some(c) => return Err(format!("the control character {c:02x} stands in a string without an escape")),
                None => return Err("a string has no end".to_string()),
            }
        }
    }

    fn escape(&mut self) -> Result<char, String> {
        let kind = self.bytes.get(self.at + 1).copied();
        self.at += 2;
        Ok(match kind {
            Some(c @ (b'"' | b'\\' | b'/')) => char::from(c),
            Some(b'b') => '\u{8}',
            Some(b'f') => '\u{c}',
            Some(b'n') => '\n',
            Some(b'r') => '\r',
            Some(b't') => '\t',
            Some(b'u') => return self.unicode(),
            _ => return Err("a string has an escape that JSON doesn't know".to_string()),
        })
    }

    /// The digits of a `\u`, and those of a second one if the first is half a character
    fn unicode(&mut self) -> Result<char, String> {
        let first = self.four_digits()?;
        let mut code = first;
        if (0xd800..0xdc00).contains(&first) && self.part(self.at, self.at + 2) == "\\u" {
            self.at += 2;
            let second = self.four_digits()?;
            if (0xdc00..0xe000).contains(&second) {
                code = 0x10000 + ((first - 0xd800) << 10) + (second - 0xdc00);
            }
        }
        char::from_u32(code).ok_or_else(|| format!("\\u{first:04x} is half a character"))
    }

    fn four_digits(&mut self) -> Result<u32, String> {
        let mut code = 0;
        for _ in 0..4 {
            match self.peek().and_then(|c| char::from(c).to_digit(16)) {
                Some(digit) => code = code * 16 + digit,
                None => return self.wrong("a hex digit of an escape"),
            }
            self.at += 1;
        }
        Ok(code)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn refused(line: &str) -> String {
        parse(line.as_bytes()).expect_err(line)
    }

    fn string(line: &str) -> Result<String, String> {
        match parse(format!("{{\"a\":\"{line}\"}}").as_bytes())?.get("a") {
            Some(Value::String(text)) => Ok(text.clone()),
            other => panic!("{other:?}"),
        }
    }

    #[test]
    fn takes_each_kind_of_value() {
        let object = parse(b"{ \"a\" :\t[1, true,false , null,\"x\",{}], \"b\":{\"c\":[]}}").unwrap();
        let Some(Value::Array(values)) = object.get("a") else { panic!() };
        assert_eq!(values.len(), 6);
        assert_eq!(values[0], Value::Number(1));
        assert_eq!(values[5], Value::Object(Object::default()));
        assert!(object.get("c").is_none());
        assert_eq!(object.iter().count(), 2);
    }

    #[test]
    fn keeps_only_lists_that_are_needed() {
        let line = b"{\"a\":[1],\"x-a\":{\"b\":[1,{\"c\":2}]},\"b\":[2]}";
        let count = |object: &Object, name: &str| match object.get(name) {
            Some(Value::Array(values)) => values.len(),
            other => panic!("{other:?}"),
        };
        let kept = parse(line).unwrap();
        assert_eq!((count(&kept, "a"), count(&kept, "b")), (1, 1));
        let Some(Value::Object(own)) = kept.get("x-a") else { panic!() };
        assert_eq!(count(own, "b"), 0);
        assert_eq!(count(&check(line).unwrap(), "a"), 0);
        for bad in ["{\"x-a\":[1,-2]}", "{\"x-a\":[{\"b\":1,\"b\":2}]}", "{\"x-a\":[[1,]]}"] {
            assert!(check(bad.as_bytes()).is_err() && parse(bad.as_bytes()).is_err());
        }
    }

    #[test]
    fn numbers_are_plain_and_exact() {
        for good in ["0", "7", "10", "9007199254740991"] {
            let object = parse(format!("{{\"a\":{good}}}").as_bytes()).unwrap();
            assert_eq!(object.get("a"), Some(&Value::Number(good.parse().unwrap())));
        }
        for bad in ["-1", "-0", "+1", "1.0", "100.0", "1e2", "1E2", ".5", "1.", "01", "00", "9007199254740992", "0x10",
                    "99999999999999999999999999", "18446744073709551617", "1 2", "1_0", "-", "NaN", "Infinity",
                    "-Infinity"] {
            refused(&format!("{{\"a\":{bad}}}"));
            refused(&format!("{{\"x-a\":[{{\"b\":{bad}}}]}}"));
        }
    }

    #[test]
    fn no_field_is_there_twice() {
        for bad in ["{\"a\":1,\"a\":1}", "{\"a\":1,\"\\u0061\":2}", "{\"x-a\":[{\"b\":{\"c\":1,\"c\":2}}]}"] {
            assert!(refused(bad).contains("twice"));
        }
        assert!(parse(b"{\"a\":{\"a\":1},\"A\":2}").is_ok());
        let mut many: Vec<String> = (0..100).map(|i| format!("\"f{i}\":{i}")).collect();
        assert!(parse(format!("{{{}}}", many.join(",")).as_bytes()).is_ok());
        many.push("\"f\\u0035\":0".to_string());
        assert!(refused(&format!("{{{}}}", many.join(","))).contains("f5"));
    }

    #[test]
    fn strings_are_whole_characters() {
        assert_eq!(string("\\u0041\\n\\/\\\"\\\\\\b\\f\\r\\t").unwrap(), "A\n/\"\\\u{8}\u{c}\r\t");
        assert_eq!(string("\\ud83d\\uDE00\u{1f600}").unwrap(), "\u{1f600}\u{1f600}");
        assert_eq!(string("\u{85}\u{2028}\u{2029}\u{7f}\\u0000").unwrap(), "\u{85}\u{2028}\u{2029}\u{7f}\0");
        for bad in ["\\ud800", "\\udc00", "\\ud800\\ud800", "\\ud800x", "\\ud800\\n", "\\ud800\\u0041", "\\u12",
                    "\\u12g4", "\\u+123", "\\x41", "\\'", "\u{1}", "\t", "\u{1f}", "\\"] {
            assert!(string(bad).is_err(), "{bad:?}");
        }
    }

    #[test]
    fn bytes_that_are_no_utf8_are_refused() {
        for bad in [&b"\xff"[..], b"\xc0\x80", b"\xed\xa0\x80", b"\xc3"] {
            assert!(parse(&[b"{\"a\":\"", bad, b"\"}"].concat()).unwrap_err().contains("UTF-8"));
        }
    }

    #[test]
    fn has_no_extensions() {
        for bad in ["", "[]", "1", "{", "{}{}", "{} ", " {}", "{\"a\":1,}", "{,}", "{\"a\":[1,]}", "{\"a\":[,1]}",
                    "{\"a\"}", "{\"a\":}", "{a:1}", "{'a':1}", "{\"a\":'b'}", "{\"a\":1/**/}", "{\"a\":1}//",
                    "{\"a\":True}", "{\"a\":nul}", "{\"a\":truefalse}", "{\"a\":\u{a0}1}", "{\"a\":\u{b}1}",
                    "{\"a\":1;}",
                    "{\"a\":1 \"b\":2}", "{\"a\":[1 2]}", "{\"a\":[1}", "{\"a\":{]}", "{\"a\":undefined}"] {
            refused(bad);
        }
    }

    #[test]
    fn depth_is_bounded() {
        let nested = |depth: usize| format!("{{\"x-a\":{}{}}}", "[".repeat(depth - 1), "]".repeat(depth - 1));
        assert!(parse(nested(64).as_bytes()).is_ok());
        assert!(refused(&nested(65)).contains("nests"));
        assert!(refused(&nested(500_000)).contains("nests"));
        let objects = |depth: usize| format!("{}{}", "{\"a\":".repeat(depth - 1) + "{", "}".repeat(depth));
        assert!(parse(objects(64).as_bytes()).is_ok());
        assert!(refused(&objects(65)).contains("nests"));
    }

    #[test]
    fn quotes_in_ascii() {
        assert_eq!(quote("a\"\\\u{1b}\u{9b}\u{1f600}"), "\"a\\\"\\\\\\u001b\\u009b\\ud83d\\ude00\"");
        assert_eq!(short(&"x".repeat(60)).len(), 51);
    }
}
