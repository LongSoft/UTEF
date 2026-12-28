// SPDX-License-Identifier: BSD-2-Clause
//! Cuts the input into streams, by the rules of the chapter "Streams".
//!
//! Each line is looked at in a fixed order: its framing by three tests of bytes, its length, then the token rules, and
//! last its `kind`. Wrong framing or a line out of its place ends the reading, while a line that only breaks a token
//! rule refuses its own stream. So this goes on over the lines of a stream that is refused already.

use crate::json::{self, Object, Value};
use crate::limits;
use crate::sha256::Sha256;
use std::io::{self, BufRead, Read};

/// What the next line, or the end of the input, means for the streams
#[derive(Debug, PartialEq)]
pub enum Event {
    /// A stream begins with this line
    Start(Object),
    /// A line of the open stream, or why it refuses that stream
    Line(Result<Object, String>),
    /// The open stream ends with this line
    End(Object),
    /// The open stream and all behind it are refused
    Broken(String),
    /// The input doesn't begin with a stream, so that all of it is refused
    Leading(String),
    /// Something else than a stream follows the last one. It isn't read, and the streams before it stand.
    Behind(String),
    /// Nothing follows
    Finished,
}

/// What a line is, whatever is open
enum Class {
    /// It breaks the framing
    Unframed(String),
    /// It can't be trusted to say what it is
    Untrusted(String),
    Start(Object),
    End(Object),
    Other(Object),
}

#[derive(Clone, Copy, PartialEq)]
enum State {
    /// Nothing was read yet
    First,
    /// A stream is open
    Open,
    /// The last line was an `end`
    Between,
    /// Nothing more is read
    Over,
}

/// A line as bytes. One over the limit isn't kept, but its framing is known.
#[derive(Default)]
struct RawLine {
    first: Option<u8>,
    last: Option<u8>,
    has_carriage_return: bool,
    has_line_feed: bool,
    /// Without the line feed
    length: u64,
}

impl RawLine {
    fn add(&mut self, bytes: &[u8]) {
        let (bytes, has_line_feed) = match bytes.split_last() {
            Some((b'\n', rest)) => (rest, true),
            _ => (bytes, false),
        };
        self.first = self.first.or(bytes.first().copied());
        self.last = bytes.last().copied().or(self.last);
        self.has_carriage_return |= bytes.contains(&b'\r');
        self.has_line_feed = has_line_feed;
        self.length += bytes.len() as u64;
    }

    /// The first of the three framing rules that is broken
    fn fault(&self) -> Option<&'static str> {
        match self {
            Self { has_line_feed: false, .. } => Some("the last line has no line feed"),
            Self { first: None, .. } => Some("the line is empty"),
            Self { has_carriage_return: true, .. } => Some("the line has a carriage return"),
            Self { first, .. } if *first != Some(b'{') => Some("the line doesn't begin with {"),
            Self { last, .. } if *last != Some(b'}') => Some("the line doesn't end with }"),
            _ => None,
        }
    }
}

/// The streams of an input
pub struct Segments<R> {
    input: R,
    buffer: Vec<u8>,
    state: State,
    /// Lines of the whole input so far
    line: u64,
    lines_of_stream: u64,
    bytes_of_stream: u64,
    /// Of the bytes of the stream, if somebody needs it
    hash: Option<Sha256>,
    /// Whether the open stream is refused already, so that only its framing, its tokens and its kinds matter
    is_refused: bool,
}

impl<R: BufRead> Segments<R> {
    /// Reads from the beginning of an input
    pub fn new(input: R) -> Self {
        let state = State::First;
        let (line, lines_of_stream, bytes_of_stream) = (0, 0, 0);
        Self { input, buffer: Vec::new(), state, line, lines_of_stream, bytes_of_stream, hash: None, is_refused: false }
    }

    /// Also hashes the bytes of each stream
    pub fn with_hash(input: R) -> Self {
        Self { hash: Some(Sha256::default()), ..Self::new(input) }
    }

    /// The hash from the `start` of the last stream up to the line that was read last
    pub fn hash(&self) -> Option<String> {
        self.hash.clone().map(Sha256::hex)
    }

    /// Says that nobody looks at the other lines of the open stream
    pub fn refuse_stream(&mut self) {
        self.is_refused = true;
    }

    /// The number of the last line, counted from 1 over the whole input
    pub fn line(&self) -> u64 {
        self.line
    }

    /// The same over its stream, whose `start` is the line 1
    pub fn line_of_stream(&self) -> u64 {
        self.lines_of_stream
    }

    /// Why the open stream is too long, if it is
    pub fn check_limits(&self) -> Result<(), String> {
        if self.lines_of_stream > limits::STREAM_LINES {
            return Err(format!("the stream has more than {} lines", limits::STREAM_LINES));
        }
        if self.bytes_of_stream > limits::STREAM_BYTES {
            return Err(format!("the stream has more than {} bytes", limits::STREAM_BYTES));
        }
        Ok(())
    }

    /// Reads one line
    pub fn next_event(&mut self) -> io::Result<Event> {
        if self.state == State::Over {
            return Ok(Event::Finished);
        }
        if self.state != State::Open {
            (self.lines_of_stream, self.bytes_of_stream) = (0, 0);
            self.is_refused = false;
            self.hash = self.hash.take().map(|_| Sha256::default());
        }
        let Some(raw) = self.read_line()? else {
            let was_open = self.state == State::Open;
            self.state = State::Over;
            return Ok(match was_open {
                true => Event::Broken("the stream is cut off, as it has no end".to_string()),
                false => Event::Finished,
            });
        };
        let (state, event) = match (self.state, self.classify(&raw)) {
            (State::Open, Class::Unframed(why)) => (State::Over, Event::Broken(why)),
            (State::Open, Class::Start(_)) => {
                (State::Over, Event::Broken("a start stands in a stream that has no end yet".to_string()))
            }
            (State::Open, Class::Untrusted(why)) => (State::Open, Event::Line(Err(why))),
            (State::Open, Class::Other(object)) => (State::Open, Event::Line(Ok(object))),
            (State::Open, Class::End(object)) => (State::Between, Event::End(object)),
            (_, Class::Start(object)) => (State::Open, Event::Start(object)),
            (state, Class::Unframed(why) | Class::Untrusted(why)) => (State::Over, outside(state, why)),
            (state, Class::End(_) | Class::Other(_)) => {
                (State::Over, outside(state, "the line is no start, and no stream is open".to_string()))
            }
        };
        self.state = state;
        Ok(event)
    }

    fn classify(&self, raw: &RawLine) -> Class {
        if let Some(why) = raw.fault() {
            return Class::Unframed(why.to_string());
        }
        if raw.length > limits::LINE_BYTES as u64 {
            return Class::Untrusted(format!("the line has more than {} bytes", limits::LINE_BYTES));
        }
        let line = self.buffer.strip_suffix(b"\n").unwrap_or(&self.buffer);
        let object = match if self.is_refused { json::check(line) } else { json::parse(line) } {
            Ok(object) => object,
            Err(why) => return Class::Untrusted(why),
        };
        match object.get("kind") {
            Some(Value::String(kind)) if kind == "start" => Class::Start(object),
            Some(Value::String(kind)) if kind == "end" => Class::End(object),
            _ => Class::Other(object),
        }
    }

    /// Takes the next line, or nothing at the end of the input. Never holds more of it than the limit.
    fn read_line(&mut self) -> io::Result<Option<RawLine>> {
        let mut raw = RawLine::default();
        let most = limits::LINE_BYTES as u64 + 1;
        self.buffer.clear();
        loop {
            // A line that goes on behind the limit is refused, so its first part can be overwritten
            if raw.length > limits::LINE_BYTES as u64 {
                self.buffer.clear();
            }
            let count = self.input.by_ref().take(most).read_until(b'\n', &mut self.buffer)?;
            if count == 0 {
                break;
            }
            let new = self.buffer.get(self.buffer.len() - count..).unwrap_or_default();
            raw.add(new);
            self.bytes_of_stream += count as u64;
            if let Some(hash) = &mut self.hash {
                hash.update(new);
            }
            if raw.has_line_feed {
                break;
            }
        }
        if raw.length == 0 && !raw.has_line_feed {
            return Ok(None);
        }
        self.line += 1;
        self.lines_of_stream += 1;
        Ok(Some(raw))
    }
}

/// What a line that isn't a `start` means where no stream is open
fn outside(state: State, why: String) -> Event {
    match state {
        State::First => Event::Leading(why),
        _ => Event::Behind(why),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const START: &str = "{\"kind\":\"start\"}\n";
    const END: &str = "{\"kind\":\"end\"}\n";

    /// The events of an input, one letter for each: a big one if something is refused
    fn letters(input: &[u8]) -> String {
        let mut segments = Segments::new(input);
        let mut out = String::new();
        loop {
            out.push(match segments.next_event().unwrap() {
                Event::Start(_) => 's',
                Event::Line(Ok(_)) => 'l',
                Event::Line(Err(_)) => 'L',
                Event::End(_) => 'e',
                Event::Broken(_) => 'B',
                Event::Leading(_) => 'F',
                Event::Behind(_) => 'T',
                Event::Finished => return out,
            });
        }
    }

    fn text(parts: &[&str]) -> String {
        letters(parts.concat().as_bytes())
    }

    #[test]
    fn streams_follow_each_other() {
        assert_eq!(text(&[]), "");
        assert_eq!(text(&[START, END]), "se");
        assert_eq!(text(&[START, "{\"kind\":\"item\"}\n", END, START, END]), "slese");
        // The name of the kind counts and not how it is written
        assert_eq!(text(&["{ \"kind\" : \"st\\u0061rt\" }\n", END]), "se");
    }

    #[test]
    fn wrong_framing_refuses_all_that_follows() {
        for line in ["", " ", "{}\r", " {}", "{} ", "\u{feff}{}", "[]", "{\"a\":\"\r\"}", "x", "{"] {
            let line = &format!("{line}\n");
            assert_eq!(text(&[START, line, END, START, END]), "sB", "{line:?}");
            assert_eq!(text(&[START, END, line, START, END]), "seT", "{line:?}");
            assert_eq!(text(&[line, START, END]), "F", "{line:?}");
        }
    }

    #[test]
    fn wrong_tokens_refuse_only_their_stream() {
        for line in ["{\"a\":1e2}", "{\"kind\":\"end\",\"a\":NaN}", "{\"kind\":\"start\",\"kind\":\"start\"}", "{}{}"] {
            let line = &format!("{line}\n");
            assert_eq!(text(&[START, line, END, START, END]), "sLese", "{line:?}");
            assert_eq!(text(&[START, END, line, START, END]), "seT", "{line:?}");
            assert_eq!(text(&[line, START, END]), "F", "{line:?}");
            // In the place of an end it makes the next start one in a stream
            assert_eq!(text(&[START, line, START, END]), "sLB", "{line:?}");
        }
        assert_eq!(letters(b"{\"kind\":\"start\"}\n{\"a\":\"\xff\"}\n{\"kind\":\"end\"}\n"), "sLe");
    }

    #[test]
    fn a_line_out_of_its_place_ends_the_reading() {
        assert_eq!(text(&[START, START, END, START, END]), "sB");
        assert_eq!(text(&[END, START, END]), "F");
        assert_eq!(text(&[START, END, END, START, END]), "seT");
        assert_eq!(text(&["{\"kind\":1}\n", START, END]), "F");
        assert_eq!(text(&[START, END, "{\"kind\":\"Start\"}\n", START, END]), "seT");
    }

    #[test]
    fn the_last_line_needs_its_line_feed() {
        assert_eq!(text(&[START]), "sB");
        assert_eq!(text(&[START, END.trim_end()]), "sB");
        assert_eq!(text(&[START, END, START]), "sesB");
        assert_eq!(text(&[START, END, START.trim_end()]), "seT");
        assert_eq!(text(&[START.trim_end()]), "F");
        assert_eq!(text(&[START, END, "x"]), "seT");
    }

    #[test]
    fn a_line_over_the_limit_keeps_its_framing() {
        let line = |length: usize| format!("{{\"a\":\"{}\"}}\n", "x".repeat(length - 8));
        assert_eq!(text(&[START, &line(1_048_576), END, START, END]), "slese");
        for length in [1_048_577, 1_048_578, 3_000_000, 2 * 1_048_577 + 1] {
            assert_eq!(text(&[START, &line(length), END, START, END]), "sLese");
            // Its first or last byte, or one between them, is wrong
            assert_eq!(text(&[START, " ", &line(length), END]), "sB");
            assert_eq!(text(&[START, line(length).trim_end(), " \n", END]), "sB");
            assert_eq!(text(&[START, &line(length).replacen("xx", "x\r", 1), END]), "sB");
            assert_eq!(text(&[START, line(length).trim_end()]), "sB");
        }
    }

    #[test]
    fn hashes_each_stream_by_itself() {
        let input = [START, "{}\n", END, START, END].concat();
        let mut segments = Segments::with_hash(input.as_bytes());
        let mut hashes = Vec::new();
        loop {
            match segments.next_event().unwrap() {
                Event::End(_) => hashes.push(segments.hash().unwrap()),
                Event::Finished => break,
                _ => (),
            }
        }
        let hash = |parts: &[&str]| {
            let mut hash = Sha256::default();
            hash.update(parts.concat().as_bytes());
            hash.hex()
        };
        assert_eq!(hashes, [hash(&[START, "{}\n", END]), hash(&[START, END])]);
    }
}
