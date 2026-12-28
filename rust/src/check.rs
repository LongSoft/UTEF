// SPDX-License-Identifier: BSD-2-Clause
//! Reads the streams of an input and says of each whether it is accepted

use crate::changes::Changes;
use crate::envelope::{self, Content, End, Start};
use crate::fields::{unknown_words, Fields, Scope};
use crate::held::{self, Held, Source};
use crate::items::Builder;
use crate::json::{short, Object, Value};
use crate::outcome::Outcome;
use crate::run::Run;
use crate::schema::Names;
use crate::segments::{Event, Segments};
use crate::tree::Tree;
use crate::values::{self, Pointer};
use std::borrow::Cow;
use std::io::{self, BufRead};

/// What is said about a stream
#[derive(Debug)]
pub enum Verdict<'a> {
    /// Nothing is wrong with it
    Accepted {
        /// What it says
        content: Content,
        /// Its items, if it is a tree
        tree: Option<Tree>,
        /// The items that its lines mean, if it is none and the reader holds a tree to look in
        found: Option<Vec<Found<'a>>>,
        /// The words of a report that this reader doesn't know. None of them says that something is good.
        unknown: Vec<UnknownWord>,
    },
    /// Why it is refused
    Refused(String),
    /// Something behind the last stream wasn't read. This is a warning.
    Behind(String),
}

/// A word of a report that isn't in the schema of this reader
#[derive(Debug, PartialEq, Eq)]
pub struct UnknownWord {
    /// The line in its stream, whose `start` is the line 1
    pub line: u64,
    /// The field that has it, such as `reason`
    pub field: &'static str,
    /// The word as it was written
    pub word: String,
}

/// The items that a line means
#[derive(Debug, PartialEq)]
pub struct Found<'a> {
    /// The line in its stream, whose `start` is the line 1
    pub line: u64,
    /// Their positions in the tree. A change can mean very many, so that these aren't copied.
    pub items: Cow<'a, [u32]>,
}

/// Takes the streams of an input one by one
pub struct Reader<'a, R> {
    segments: Segments<R>,
    names: &'a Names,
    held: &'a Held,
    source: &'a Source,
    /// Whether a stream before named a data file, as only one may do so
    has_data: bool,
}

impl<'a, R: BufRead> Reader<'a, R> {
    /// Reads from the beginning of an input
    pub fn new(input: R, names: &'a Names, held: &'a Held, source: &'a Source) -> Self {
        Self { segments: Segments::new(input), names, held, source, has_data: false }
    }

    /// Reads up to the end of the next stream. Returns nothing behind the last one.
    ///
    /// An error means that the input itself couldn't be read.
    pub fn next_verdict(&mut self) -> io::Result<Option<Verdict<'a>>> {
        let mut stream: Result<Stream, String> = Err(String::new());
        loop {
            if stream.is_err() {
                self.segments.refuse_stream();
            }
            let event = self.segments.next_event()?;
            let line = self.segments.line();
            let at_line = |why: String| format!("line {line}: {why}");
            if let (Ok(_), Err(why)) = (&stream, self.segments.check_limits()) {
                stream = Err(at_line(why));
            }
            match event {
                Event::Start(object) => stream = self.open(&object).map_err(at_line),
                Event::Line(object) => {
                    if let Ok(open) = &mut stream {
                        let number = self.segments.line_of_stream();
                        // A refused stream is dropped with all it had. Only its lines are still counted.
                        if let Err(why) = object.and_then(|object| open.add(&object, number)) {
                            stream = Err(at_line(why));
                        }
                    }
                }
                Event::End(object) => {
                    let result = stream.and_then(|open| open.finish(&object).map_err(at_line));
                    return Ok(Some(result.unwrap_or_else(Verdict::Refused)));
                }
                Event::Broken(why) => return Ok(Some(Verdict::Refused(stream.err().unwrap_or(at_line(why))))),
                Event::Leading(why) => return Ok(Some(Verdict::Refused(at_line(why)))),
                Event::Behind(why) => return Ok(Some(Verdict::Behind(at_line(why)))),
                Event::Finished => return Ok(None),
            }
        }
    }

    fn open(&mut self, object: &Object) -> Result<Stream<'a>, String> {
        // This counts whatever else is wrong with the line, as the rule is about what the input has
        let had_data = self.has_data;
        self.has_data |= object.get("data").is_some();
        let start = Start::read(self.names, object)?;
        if let (Some(image), Some(held)) = (&start.image, &self.held.image) {
            if image != held {
                return Err("the stream is about another image than the one that is held".to_string());
            }
        }
        if let (Some(data), Some(image)) = (&start.data, &start.image) {
            if had_data {
                return Err("a second stream names a data file".to_string());
            }
            held::verify_data(self.source.data.as_deref(), data, image)?;
        }
        if let (Some(list), Some(held)) = (&start.list, &self.held.list) {
            held.check(list)?;
        }
        let scope = Scope { names: self.names, is_strict: start.content == Content::Changes };
        let targets = self.held.targets.as_ref();
        let body = match start.content {
            Content::Tree => Body::Tree(Box::new(Builder::new(scope, &start))),
            Content::Findings => Body::Findings,
            Content::Changes => Body::Changes(Changes::new(scope, targets, self.source.has_folder)),
            Content::Outcome => Body::Outcome(Outcome::new(scope)),
            Content::Run => Body::Run(Run::new(scope)),
        };
        let (found, unknown) = (Vec::new(), Vec::new());
        Ok(Stream { start, scope, held: self.held, body, found, unknown, has_lines: false, has_problem: false })
    }
}

/// What the lines of the contents have to be checked against
enum Body<'a> {
    Tree(Box<Builder<'a>>),
    Findings,
    Changes(Changes<'a>),
    Outcome(Outcome<'a>),
    Run(Run<'a>),
}

/// A stream between its `start` and its `end`
struct Stream<'a> {
    start: Start,
    scope: Scope<'a>,
    held: &'a Held,
    body: Body<'a>,
    found: Vec<Found<'a>>,
    unknown: Vec<UnknownWord>,
    has_lines: bool,
    has_problem: bool,
}

impl<'a> Stream<'a> {
    fn add(&mut self, object: &Object, number: u64) -> Result<(), String> {
        let Some(Value::String(kind)) = object.get("kind") else {
            return Err("the line has no kind".to_string());
        };
        if self.has_problem {
            return Err("only the end can follow a problem".to_string());
        }
        let has_lines = std::mem::replace(&mut self.has_lines, true);
        if kind == "problem" {
            if has_lines {
                return Err("a problem has to stand directly behind the start".to_string());
            }
            self.has_problem = true;
            return envelope::read_problem(self.scope, object);
        }
        let content = self.start.content;
        if !content.has_kind(kind) {
            return Err(format!("a line {} doesn't belong into {}", short(kind), content.name()));
        }
        if kind == "message" {
            return self.add_message(object, number);
        }
        match &mut self.body {
            Body::Tree(builder) => builder.add(object, number),
            Body::Findings => Ok(()),
            Body::Changes(changes) => {
                let items = changes.add(&self.start, object)?;
                self.found.extend(items.map(|items| Found { line: number, items }));
                Ok(())
            }
            Body::Outcome(outcome) => {
                let pointers = outcome.add(&self.start, kind, object)?;
                pointers.others.iter().try_for_each(|pointer| self.check_pointer(pointer))?;
                self.keep_unknown(object, number);
                self.look_for(&pointers.named, number)
            }
            Body::Run(run) => {
                let pointer = run.add(kind, object)?;
                self.keep_unknown(object, number);
                self.look_for(pointer.as_slice(), number)
            }
        }
    }

    fn keep_unknown(&mut self, object: &Object, line: u64) {
        let words = unknown_words(self.scope.names, object).into_iter();
        self.unknown.extend(words.map(|(field, word)| UnknownWord { line, field, word: word.to_string() }));
    }

    fn add_message(&mut self, object: &Object, number: u64) -> Result<(), String> {
        let mut line = Fields::of_line(self.scope, "line-message", object);
        line.always_fixed("level")?;
        line.always("code", values::message_code)?;
        line.always("text", values::text)?;
        let pointer = line.maybe("item", values::pointer)?;
        if let Body::Run(run) = &self.body {
            run.check_module(line.maybe("module", values::positive)?)?;
        }
        line.finish()?;
        match (&self.body, &pointer) {
            (Body::Tree(builder), Some(pointer)) if builder.tree().find(pointer).is_none() => {
                Err("no item before the message fits what it points to".to_string())
            }
            (Body::Tree(_), _) => Ok(()),
            _ => self.look_for(pointer.as_slice(), number),
        }
    }

    /// Finds the items that a line of a finding, an outcome or a run is about
    fn look_for(&mut self, pointers: &[Pointer], line: u64) -> Result<(), String> {
        pointers.iter().try_for_each(|pointer| self.check_pointer(pointer))?;
        if let (Some(targets), false) = (&self.held.targets, pointers.is_empty()) {
            let items: Option<Vec<u32>> = pointers.iter().map(|pointer| targets.nearest(pointer)).collect();
            let items = items.ok_or("the tree has no item around the place")?;
            self.found.push(Found { line, items: Cow::Owned(items) });
        }
        Ok(())
    }

    /// Some item always lies around what is in the image, so only a missing tree is a reason to refuse a pointer
    fn check_pointer(&self, pointer: &Pointer) -> Result<(), String> {
        self.start.check_pointer(pointer)?;
        match self.held.looks_for_items && self.held.targets.is_none() {
            true => Err("it points to an item, but the image or its tree is not held".to_string()),
            false => Ok(()),
        }
    }

    fn finish(self, object: &Object) -> Result<Verdict<'a>, String> {
        let end = End::read(self.scope, object, &self.start, self.has_problem)?;
        let content = self.start.content;
        let needs_image = matches!(content, Content::Tree | Content::Findings | Content::Outcome);
        if needs_image && self.start.image.is_none() && !self.has_problem {
            return Err("the start names no image, and no problem says why".to_string());
        }
        let tree = match self.body {
            Body::Tree(builder) => Some(builder.finish()?),
            Body::Outcome(outcome) => {
                outcome.finish(&end)?;
                None
            }
            _ => None,
        };
        if !self.has_problem && tree.as_ref().is_some_and(|tree| tree.items().is_empty()) {
            return Err("the tree has no items, and no problem says why".to_string());
        }
        let found = (tree.is_none() && self.held.targets.is_some()).then_some(self.found);
        Ok(Verdict::Accepted { content, tree, found, unknown: self.unknown })
    }
}
