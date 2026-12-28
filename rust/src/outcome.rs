// SPDX-License-Identifier: BSD-2-Clause
//! The lines of an `outcome`, and what its `exit` says about them

use crate::envelope::{End, Start};
use crate::fields::{Fields, Scope};
use crate::json::{Object, Value};
use crate::values::{self, Pointer};

/// What a line points to
#[derive(Default)]
pub struct Pointers {
    /// The items in its `item` or `items`, which are those that it is about
    pub named: Vec<Pointer>,
    /// All others: what caused something, was tried or is in the way
    pub others: Vec<Pointer>,
}

/// An outcome while it is read
pub struct Outcome<'a> {
    scope: Scope<'a>,
    has_refusal: bool,
    has_open_question: bool,
    /// The end of the last range of the new image that a log names. Its size is known only at the end.
    written: Option<u64>,
}

impl<'a> Outcome<'a> {
    /// Begins an outcome
    pub fn new(scope: Scope<'a>) -> Self {
        Self { scope, has_refusal: false, has_open_question: false, written: None }
    }

    /// Reads a line of another kind than `message`, and returns what it points to
    pub fn add(&mut self, start: &Start, kind: &str, object: &Object) -> Result<Pointers, String> {
        let mut pointers = Pointers::default();
        let set = match kind {
            "remark" => "line-remark",
            "resolved" => "line-resolved",
            "refusal" => "line-refusal",
            "question" => "line-question",
            "note" => "line-note",
            _ => "line-log",
        };
        let mut line = Fields::of_line(self.scope, set, object);
        match kind {
            "remark" => {
                line.always_fixed("level")?;
                line.always("text", values::text)?;
                line.maybe("line", values::positive)?;
                pointers.named.extend(line.maybe("items", values::pointers)?.unwrap_or_default());
            }
            "resolved" => {
                line.always("line", values::positive)?;
                pointers.named.extend(line.always("items", values::pointers)?);
            }
            "refusal" => {
                let is_build = line.always_fixed("reason")? == "build";
                let error = line.maybe_fixed("error")?;
                if error == Some("needs-version3") {
                    return Err("error is not needs-version3 any more, but needs-newer-version".to_string());
                }
                if error.is_some() && !is_build {
                    return Err("error stands with another reason than build".to_string());
                }
                if line.maybe("missing", values::number)?.is_some()
                    && !matches!(error, Some("no-room" | "size-too-large"))
                {
                    return Err("missing stands with an error that lacks no bytes".to_string());
                }
                pointers.others.extend(line.maybe("tried", read_thing)?.flatten());
                pointers.others.extend(line.maybe("in_the_way", read_thing)?.flatten());
                line.maybe("ways_out", values::text)?;
                self.has_refusal = true;
            }
            "question" => {
                line.always_fixed("risk")?;
                line.always("text", values::text)?;
                self.has_open_question |= !line.always("allowed", values::boolean)?;
                let read = |scope, value| values::list(value, usize::MAX, |one| read_thing(scope, one));
                let things = line.maybe("items", read)?.unwrap_or_default();
                pointers.named.extend(things.into_iter().flatten());
            }
            "note" => {
                line.always("text", values::text)?;
                pointers.named.extend(line.maybe("item", values::pointer)?);
            }
            _ => {
                line.always_fixed("result")?;
                line.always("text", values::text)?;
                pointers.named.extend(line.maybe("item", values::pointer)?);
                pointers.others.extend(line.maybe("causes", values::pointers)?.unwrap_or_default());
                let written = line.maybe("written", values::ranges)?;
                self.written = self.written.max(written.iter().flatten().map(|range| range.end()).max());
                line.maybe("packed_size", values::positive)?;
            }
        }
        if line.has("line") && start.list.is_none() {
            return Err("line counts in a list that the start doesn't name".to_string());
        }
        line.finish()?;
        Ok(pointers)
    }

    /// Checks the lines against the `exit`
    pub fn finish(self, end: &End) -> Result<(), String> {
        match end.exit.as_deref() {
            Some("refused") if !self.has_refusal => return Err("no refusal says what was refused".to_string()),
            Some("open-questions") if !self.has_open_question => return Err("no question is open".to_string()),
            Some("open-questions" | "done") if self.has_refusal => {
                return Err("a refusal doesn't fit the exit".to_string());
            }
            Some("done") if self.has_open_question => return Err("the work is done with a question open".to_string()),
            _ => (),
        }
        match (self.written, &end.new_image) {
            (Some(_), None) => Err("a log tells what was written, but there is no new image".to_string()),
            (Some(written), Some(image)) if written > image.size => {
                Err("a log tells of something written behind the end of the new image".to_string())
            }
            _ => Ok(()),
        }
    }
}

/// An item, a text about it, or both
fn read_thing<'a>(scope: Scope<'a>, value: &'a Value) -> Result<Option<Pointer>, String> {
    let mut fields = Fields::inside(scope, "thing", value)?;
    let item = fields.maybe("item", values::pointer)?;
    let has_text = fields.maybe("text", values::text)?.is_some();
    fields.finish()?;
    match item.is_some() || has_text {
        true => Ok(item),
        false => Err("it has neither an item nor a text".to_string()),
    }
}
