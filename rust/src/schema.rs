// SPDX-License-Identifier: BSD-2-Clause
//! The names known so far, taken out of the JSON Schema that ships with the text.
//!
//! The schema is only read for its lists. What a reader refuses beyond them is in the text and so in the code.
//!
//! The lists of the types that version 1 was published with never change, and say which fields an item needs. The
//! lists of all types and of their kinds grow, and only say what this reader has heard of.

use crate::json::{self, Object, Value};
use std::collections::{HashMap, HashSet};

const SCHEMA: &str = include_str!("../../schema/utef.schema.json");

/// What a change finds by a GUID, a number or a microcode
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    /// A file, by its GUID
    File,
    /// A section, by its number and a GUID
    Section,
    /// A volume, by its GUID
    Volume,
    /// An update of microcode, by its CPU ID
    Microcode,
}

/// Whether the items of a type have a field
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Need {
    /// Each has it
    Always,
    /// Some have it
    Maybe,
    /// None has it
    Never,
}

/// Fields of an item, with whether it has them
pub type Needs = [(&'static str, Need); 4];

/// What is known of a type of items
#[derive(Debug, Default)]
pub struct ItemType {
    /// What its items are, if a change can find them by more than their place
    pub kind: Option<Kind>,
    /// The names of its subtypes. An item can have another one.
    pub subtypes: HashSet<String>,
    /// The fields that only some types have. This is there for the types that version 1 was published with, as no rule
    /// ties these fields to any other type.
    pub needs: Option<Needs>,
}

/// All names that the schema lists
pub struct Names {
    /// By the path of the object in the schema, such as `line-item/coverage`, and then by the field
    sets: HashMap<String, HashMap<String, HashSet<String>>>,
    types: HashMap<String, ItemType>,
}

impl Names {
    /// Reads the schema that was built in. An error means that the schema has another shape than this program expects.
    pub fn load() -> Result<Self, String> {
        // The profile knows no line feed between tokens, and JSON none inside of them
        let schema = json::parse(SCHEMA.trim_end().replace(['\n', '\r'], " ").as_bytes())?;
        Self::read(object(schema.get("$defs"), "$defs")?)
    }

    fn read(definitions: &Object) -> Result<Self, String> {
        let mut sets = HashMap::new();
        for (name, definition) in definitions.iter() {
            collect(name, object(Some(definition), name)?, &mut sets);
        }
        let types = names_in(definitions, &["type", "enum"])?;
        let mut types: HashMap<String, ItemType> =
            types.into_iter().map(|name| (name, ItemType::default())).collect();
        let with_subtype = names_in(definitions, &["first-type-with-subtype", "enum"])?;
        for name in names_in(definitions, &["first-type", "enum"])? {
            let needs = needs_of(&name, with_subtype.contains(&name));
            listed(&mut types, &name)?.needs = Some(needs);
        }
        for (field, kind) in [
            ("file", Kind::File), ("section", Kind::Section), ("volume", Kind::Volume), ("microcode", Kind::Microcode),
        ] {
            for name in names_in(definitions, &["kinds-of-items", "properties", field, "enum"])? {
                listed(&mut types, &name)?.kind = Some(kind);
            }
        }
        for rule in list(object(definitions.get("line-item"), "line-item")?.get("allOf")) {
            read_subtypes(rule, &mut types)?;
        }
        Ok(Self { sets, types })
    }

    /// Whether the schema lists this value for the field of an object
    pub fn has(&self, set: &str, field: &str, value: &str) -> bool {
        self.sets.get(set).and_then(|fields| fields.get(field)).is_some_and(|values| values.contains(value))
    }

    /// What is known of the type with this name, or none for one that this reader doesn't know
    pub fn item_type(&self, name: &str) -> Option<&ItemType> {
        self.types.get(name)
    }

    /// Whether the items of a type are of this kind
    pub fn is_kind(&self, name: &str, kind: Kind) -> bool {
        self.item_type(name).is_some_and(|one| one.kind == Some(kind))
    }
}

/// The fields of one of the first types. The text names those with a number, a GUID or a microcode, and they stay what
/// they are when the schema learns of more types that are files, sections, volumes or microcode.
fn needs_of(name: &str, has_subtype: bool) -> Needs {
    use Need::{Always, Maybe, Never};
    let (number, guid, microcode) = match name {
        "file" | "section" => (Always, Maybe, Never),
        "volume" => (Never, Maybe, Never),
        "intel-microcode" | "amd-microcode" => (Never, Never, Always),
        _ => (Never, Never, Never),
    };
    // A type without subtypes can get its first one
    let subtype = if has_subtype { Always } else { Maybe };
    [("subtype", subtype), ("number", number), ("guid", guid), ("microcode", microcode)]
}

/// The type that a rule of the schema is about, which has to be in the list of all types
fn listed<'a>(types: &'a mut HashMap<String, ItemType>, name: &str) -> Result<&'a mut ItemType, String> {
    types.get_mut(name).ok_or_else(|| format!("the schema has a rule for the type {name}, which it doesn't list"))
}

fn object<'a>(value: Option<&'a Value>, name: &str) -> Result<&'a Object, String> {
    match value {
        Some(Value::Object(object)) => Ok(object),
        _ => Err(format!("the schema has no object {name}")),
    }
}

fn list(value: Option<&Value>) -> &[Value] {
    match value {
        Some(Value::Array(values)) => values,
        _ => &[],
    }
}

fn strings(value: Option<&Value>) -> Vec<String> {
    let texts = list(value).iter().filter_map(|one| match one {
        Value::String(text) => Some(text.clone()),
        _ => None,
    });
    texts.collect()
}

/// Follows field names, through objects only
fn inside<'a>(object: &'a Object, path: &[&str]) -> Option<&'a Value> {
    let (last, before) = path.split_last()?;
    let mut object = object;
    for name in before {
        let Some(Value::Object(next)) = object.get(name) else { return None };
        object = next;
    }
    object.get(last)
}

/// A list that has to be there and to have names in it
fn names_in(object: &Object, path: &[&str]) -> Result<Vec<String>, String> {
    let names = strings(inside(object, path));
    match names.is_empty() {
        true => Err(format!("the schema has no names in {}", path.join("/"))),
        false => Ok(names),
    }
}

/// Finds the lists of values of all fields of an object, and of the objects in its fields
fn collect(path: &str, schema: &Object, sets: &mut HashMap<String, HashMap<String, HashSet<String>>>) {
    if let Some(Value::Object(properties)) = schema.get("properties") {
        for (field, rule) in properties.iter() {
            let Value::Object(rule) = rule else { continue };
            let names = strings(rule.get("enum"));
            if !names.is_empty() {
                sets.entry(path.to_string()).or_default().insert(field.to_string(), names.into_iter().collect());
            }
            collect(&format!("{path}/{field}"), rule, sets);
        }
    }
    for choice in list(schema.get("oneOf")) {
        if let Value::Object(choice) = choice {
            collect(path, choice, sets);
        }
    }
}

/// The schema says in conditions on `type` which subtypes a type has
fn read_subtypes(rule: &Value, types: &mut HashMap<String, ItemType>) -> Result<(), String> {
    let Value::Object(rule) = rule else { return Ok(()) };
    let subtypes = strings(inside(rule, &["then", "properties", "subtype", "enum"]));
    for name in strings(inside(rule, &["if", "properties", "type", "enum"])) {
        listed(types, &name)?.subtypes.extend(subtypes.iter().cloned());
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn with(names: &Names, has: impl Fn(&ItemType) -> bool) -> Vec<&str> {
        let mut found: Vec<&str> = names.types.iter().filter(|(_, one)| has(one)).map(|(name, _)| &name[..]).collect();
        found.sort_unstable();
        found
    }

    #[test]
    fn takes_the_types_out_of_the_schema() {
        let names = Names::load().unwrap();
        let needs = |field: &'static str, need: Need| {
            with(&names, |one| one.needs.is_some_and(|needs| needs.contains(&(field, need))))
        };
        assert_eq!(needs("number", Need::Always), ["file", "section"]);
        assert_eq!(needs("guid", Need::Maybe), ["file", "section", "volume"]);
        assert_eq!(needs("microcode", Need::Always), ["amd-microcode", "intel-microcode"]);
        assert!(needs("number", Need::Maybe).is_empty() && needs("guid", Need::Always).is_empty());
        assert!(needs("subtype", Need::Always).contains(&"file") && needs("subtype", Need::Never).is_empty());
        assert!(needs("subtype", Need::Maybe).contains(&"free-space"));
        assert!(names.item_type("no-such-type").is_none());
        let file = names.item_type("file").unwrap();
        assert!(file.subtypes.contains("dxe-driver") && !file.subtypes.contains("of-a-later-program"));
        assert!(names.is_kind("file", Kind::File) && names.is_kind("amd-microcode", Kind::Microcode));
        assert!(!names.is_kind("file", Kind::Section) && !names.is_kind("no-such-type", Kind::File));
    }

    /// A small schema with these types, of which only `file`, `volume` and `free-space` are first ones
    fn read(types: &str, files: &str) -> Result<Names, String> {
        let first = r#""first-type":{"enum":["file","volume","free-space"]}"#;
        let first = format!(r#"{first},"first-type-with-subtype":{{"enum":["file"]}}"#);
        let kinds = r#""section":{"enum":["section"]},"volume":{"enum":["volume"]},"microcode":{"enum":["volume"]}"#;
        let kinds = format!(r#""kinds-of-items":{{"properties":{{"file":{{"enum":[{files}]}},{kinds}}}}}"#);
        let rule = r#""if":{"properties":{"type":{"enum":["free-space"]}}}"#;
        let rule = format!(r#"{{{rule},"then":{{"properties":{{"subtype":{{"enum":["a"]}}}}}}}}"#);
        let text = format!(r#"{{"type":{{"enum":[{types}]}},{first},{kinds},"line-item":{{"allOf":[{rule}]}}}}"#);
        Names::read(&json::parse(text.as_bytes()).unwrap())
    }

    #[test]
    fn lists_that_grow_and_lists_that_do_not_are_apart() {
        let types = r#""file","volume","free-space","section","later-file""#;
        let names = read(types, r#""file","later-file""#).unwrap();
        // One that came later is a file, but no rule says which fields it has
        assert!(names.is_kind("later-file", Kind::File));
        assert_eq!(with(&names, |one| one.needs.is_none()), ["later-file", "section"]);
        // The first subtype of a type doesn't make it one that always has a subtype
        let free_space = names.item_type("free-space").unwrap();
        assert!(free_space.subtypes.contains("a") && free_space.needs == Some(needs_of("free-space", false)));
        // A file that isn't one of the kind any more keeps its fields
        let names = read(types, r#""later-file""#).unwrap();
        assert!(!names.is_kind("file", Kind::File));
        assert_eq!(names.item_type("file").unwrap().needs, Some(needs_of("file", true)));
        assert!(read(types, r#""other-file""#).is_err_and(|why| why.contains("other-file")));
        assert!(read(types, "").is_err() && read(r#""file""#, r#""file""#).is_err());
    }

    #[test]
    fn has_every_set_that_the_reader_asks_for() {
        let names = Names::load().unwrap();
        for (set, field, value) in [
            ("line-start", "content", "tree"), ("line-start/list", "form", "utef"), ("line-end", "exit", "done"),
            ("line-item", "packing", "chunks"), ("line-item/coverage", "amount", "full"),
            ("line-item/coverage", "by", "hash"), ("line-item/coverage", "result", "valid"),
            ("line-message", "level", "warning"), ("line-remark", "level", "error"), ("line-change", "do", "patch"),
            ("line-change", "part", "body"), ("line-change", "position", "into"), ("item-name", "region", "bios"),
            ("line-refusal", "reason", "build"), ("line-refusal", "error", "no-room"),
            ("line-question", "risk", "own-file"), ("line-log", "result", "packed"), ("line-module", "role", "main"),
            ("line-call", "what", "entry"), ("line-call", "ending", "loop"), ("line-interface", "change", "unmet"),
            ("line-variable", "change", "read"), ("line-handler", "how", "usb"), ("line-access", "how", "run"),
            ("line-access", "where", "buffer"),
        ] {
            assert!(names.has(set, field, value), "{set} {field} {value}");
            assert!(!names.has(set, field, "no-such-name"));
        }
        assert!(!names.has("line-remark", "level", "warning"));
        assert!(!names.has("item-name", "region", "unknown"));
    }
}
