// SPDX-License-Identifier: BSD-2-Clause
//! Takes the fields of an object one by one, and then looks at those nobody asked for.
//!
//! What happens to such a field depends on the content: `changes` refuse it, as it could be a condition, all others
//! skip it. The nine structural fields are never skipped in a line that doesn't list them.

use crate::json::{short, Object, Value};
use crate::schema::Names;
use crate::values;

/// These refuse the stream on a line of a kind that doesn't list them
const STRUCTURAL: [&str; 9] =
    ["data", "list", "plan", "line", "new_image", "image", "module", "continues", "alignment"];

/// The words of reports that later programs add to, by the definition of the line in the schema and the field. Any name
/// is accepted in these. One that this reader doesn't know is none of those that a rule names.
const OPEN: [(&str, &str); 6] = [
    ("line-refusal", "reason"), ("line-refusal", "error"), ("line-question", "risk"), ("line-log", "result"),
    ("line-handler", "how"), ("line-call", "ending"),
];

/// How an object is read
#[derive(Clone, Copy)]
pub struct Scope<'a> {
    /// The fixed names
    pub names: &'a Names,
    /// Whether an unknown field or type refuses the stream, as in `changes`
    pub is_strict: bool,
}

/// An object while its fields are taken
pub struct Fields<'a> {
    object: &'a Object,
    scope: Scope<'a>,
    /// Where the schema has the lists of its fixed names
    set: &'static str,
    is_line: bool,
    asked: Vec<&'static str>,
}

impl<'a> Fields<'a> {
    /// A whole line. `set` is its definition in the schema.
    pub fn of_line(scope: Scope<'a>, set: &'static str, object: &'a Object) -> Self {
        let asked = Vec::with_capacity(24);
        let mut fields = Self { object, scope, set, is_line: true, asked };
        fields.asked.push("kind");
        fields
    }

    /// An object in a line
    pub fn inside(scope: Scope<'a>, set: &'static str, value: &'a Value) -> Result<Self, String> {
        match value {
            Value::Object(object) => Ok(Self { object, scope, set, is_line: false, asked: Vec::with_capacity(8) }),
            _ => Err("it is no object".to_string()),
        }
    }

    /// The start line says of itself whether it belongs to `changes`
    pub fn set_strict(&mut self, is_strict: bool) {
        self.scope.is_strict = is_strict;
    }

    /// Whether the field is there, without taking it
    pub fn has(&self, name: &str) -> bool {
        self.object.get(name).is_some()
    }

    /// A field that can be left out, in the form that `read` knows
    pub fn maybe<T>(
        &mut self,
        name: &'static str,
        read: impl FnOnce(Scope<'a>, &'a Value) -> Result<T, String>,
    ) -> Result<Option<T>, String> {
        self.asked.push(name);
        let value = self.object.get(name).map(|value| read(self.scope, value));
        value.transpose().map_err(|why| format!("{name}: {why}"))
    }

    /// A field that is always there
    pub fn always<T>(
        &mut self,
        name: &'static str,
        read: impl FnOnce(Scope<'a>, &'a Value) -> Result<T, String>,
    ) -> Result<T, String> {
        self.maybe(name, read)?.ok_or_else(|| format!("{name} is missing"))
    }

    /// A field whose value has to be in the schema's list, unless it is one of those that any name is accepted in
    pub fn maybe_fixed(&mut self, name: &'static str) -> Result<Option<&'a str>, String> {
        let set = self.set;
        self.maybe(name, |scope, value| {
            let fixed = values::fixed(scope, value)?;
            match scope.names.has(set, name, fixed) || OPEN.contains(&(set, name)) {
                true => Ok(fixed),
                false => Err(format!("nothing is known of the value {}", short(fixed))),
            }
        })
    }

    /// The same for one that is always there
    pub fn always_fixed(&mut self, name: &'static str) -> Result<&'a str, String> {
        self.maybe_fixed(name)?.ok_or_else(|| format!("{name} is missing"))
    }

    /// Refuses a field whose condition doesn't hold
    pub fn never(&self, name: &str, why: &str) -> Result<(), String> {
        match self.has(name) {
            true => Err(format!("{name} is not allowed {why}")),
            false => Ok(()),
        }
    }

    /// Looks at the fields that nobody took
    pub fn finish(self) -> Result<(), String> {
        for (name, _) in self.object.iter() {
            if self.asked.contains(&name) || name.starts_with("x-") {
                continue;
            }
            if self.scope.is_strict {
                return Err(format!("nothing is known of the field {}", short(name)));
            }
            if self.is_line && STRUCTURAL.contains(&name) {
                return Err(format!("{name} is not allowed in this line"));
            }
        }
        Ok(())
    }
}

/// The words in a line of a report that this reader doesn't know, each with its field. The line was accepted already.
pub fn unknown_words<'a>(names: &Names, object: &'a Object) -> Vec<(&'static str, &'a str)> {
    let Some(Value::String(kind)) = object.get("kind") else { return Vec::new() };
    let of_line = OPEN.iter().filter(|(set, _)| set.strip_prefix("line-") == Some(kind));
    let words = of_line.filter_map(|(set, field)| match object.get(field) {
        Some(Value::String(word)) if !names.has(set, field, word) => Some((*field, word.as_str())),
        _ => None,
    });
    words.collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::parse;

    fn finish(line: &str, is_strict: bool) -> Result<(), String> {
        let names = Names::load().unwrap();
        let object = parse(line.as_bytes()).unwrap();
        let mut fields = Fields::of_line(Scope { names: &names, is_strict }, "line-message", &object);
        fields.maybe("text", values::text)?;
        fields.finish()
    }

    #[test]
    fn unknown_fields_are_skipped_but_not_in_changes() {
        for line in ["{\"kind\":\"message\",\"later\":null}", "{\"later\":{\"a\":[]}}", "{\"X-a\":1}"] {
            assert!(finish(line, false).is_ok());
            assert!(finish(line, true).is_err());
        }
        assert!(finish("{\"x-a\":null,\"x-\":\"\",\"text\":\"a\"}", true).is_ok());
    }

    #[test]
    fn unknown_words_are_told_by_their_field() {
        let names = Names::load().unwrap();
        let words = |line: &str| {
            let object = parse(line.as_bytes()).unwrap();
            let words = unknown_words(&names, &object);
            words.iter().map(|(field, word)| format!("{field}={word}")).collect::<Vec<_>>().join(" ")
        };
        assert_eq!(words(r#"{"kind":"refusal","reason":"build","error":"later"}"#), "error=later");
        assert_eq!(words(r#"{"kind":"refusal","reason":"later"}"#), "reason=later");
        assert_eq!(words(r#"{"kind":"handler","how":"later"}"#), "how=later");
        // Known ones, and those of a field that is skipped here
        assert_eq!(words(r#"{"kind":"log","result":"packed","risk":"later"}"#), "");
        assert_eq!(words(r#"{"kind":"note","text":"a","result":"later"}"#), "");
        // Only these six are open
        for (set, field) in [("line-access", "how"), ("line-item/coverage", "result"), ("line-end", "exit")] {
            assert!(!OPEN.contains(&(set, field)));
        }
    }

    #[test]
    fn structural_fields_are_never_skipped() {
        for name in STRUCTURAL {
            assert!(finish(&format!("{{\"{name}\":1}}"), false).is_err());
            assert!(finish(&format!("{{\"x-{name}\":1}}"), false).is_ok());
        }
    }
}
