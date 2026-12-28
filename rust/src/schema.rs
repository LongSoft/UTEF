// SPDX-License-Identifier: BSD-2-Clause
//! The fixed names, taken out of the JSON Schema that ships with the text.
//!
//! The schema is only read for its lists. What a reader refuses beyond them is in the text and so in the code.

use crate::json::{self, Object, Value};
use std::collections::{HashMap, HashSet};

const SCHEMA: &str = include_str!("../../schema/utef.schema.json");

/// The name that a reader takes for a `subtype` or `packing` it doesn't know
pub const UNKNOWN: &str = "unknown";

/// A type of items, as its position in the schema's list
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct TypeId(u16);

/// What the schema says about a type of items
#[derive(Debug, Default)]
pub struct ItemType {
    /// Its fixed name
    pub name: String,
    /// The names of its subtypes. A type without any has no `subtype`, all others always have one.
    pub subtypes: Vec<String>,
    /// Whether it always carries `number`, which no other type does
    pub has_number: bool,
    /// Whether it may carry `guid`
    pub may_have_guid: bool,
    /// Whether it always carries `microcode`, which no other type does
    pub has_microcode: bool,
}

/// All fixed names of version 1
pub struct Names {
    /// By the path of the object in the schema, such as `line-item/coverage`, and then by the field
    sets: HashMap<String, HashMap<String, HashSet<String>>>,
    types: Vec<ItemType>,
    ids: HashMap<String, TypeId>,
    /// The type `file`
    pub file: TypeId,
    /// The type `section`
    pub section: TypeId,
    /// The type `volume`
    pub volume: TypeId,
    /// The type `region`
    pub region: TypeId,
    /// The type `intel-microcode`
    pub intel_microcode: TypeId,
    /// The type `amd-microcode`
    pub amd_microcode: TypeId,
}

impl Names {
    /// Reads the schema that was built in. An error means that the schema has another shape than this program expects.
    pub fn load() -> Result<Self, String> {
        // The profile knows no line feed between tokens, and JSON none inside of them
        let schema = json::parse(SCHEMA.trim_end().replace(['\n', '\r'], " ").as_bytes())?;
        let definitions = object(schema.get("$defs"), "$defs")?;
        let mut sets = HashMap::new();
        for (name, definition) in definitions.iter() {
            collect(name, object(Some(definition), name)?, &mut sets);
        }
        let names = strings(object(definitions.get("type"), "type")?.get("enum"));
        let ids: HashMap<String, TypeId> =
            names.iter().enumerate().map(|(i, name)| (name.clone(), TypeId(i as u16))).collect();
        let id = |name: &str| ids.get(name).copied().ok_or(format!("the schema has no type {name}"));
        let mut types: Vec<ItemType> =
            names.iter().map(|name| ItemType { name: name.clone(), ..ItemType::default() }).collect();
        let item = object(definitions.get("line-item"), "line-item")?;
        for rule in list(item.get("allOf")) {
            read_rule(rule, &ids, &mut types)?;
        }
        let has_unknown = |one: &ItemType| one.subtypes.is_empty() || one.subtypes.iter().any(|name| name == UNKNOWN);
        if let Some(one) = types.iter().find(|one| !has_unknown(one)) {
            return Err(format!("the subtypes of {} in the schema have no {UNKNOWN}", one.name));
        }
        Ok(Self {
            file: id("file")?,
            section: id("section")?,
            volume: id("volume")?,
            region: id("region")?,
            intel_microcode: id("intel-microcode")?,
            amd_microcode: id("amd-microcode")?,
            sets,
            types,
            ids,
        })
    }

    /// Whether the schema lists this value for the field of an object
    pub fn has(&self, set: &str, field: &str, value: &str) -> bool {
        self.sets.get(set).and_then(|fields| fields.get(field)).is_some_and(|values| values.contains(value))
    }

    /// The type with this fixed name
    pub fn type_id(&self, name: &str) -> Option<TypeId> {
        self.ids.get(name).copied()
    }

    /// What is known of a type
    pub fn item_type(&self, id: TypeId) -> &ItemType {
        // Ids come from the list itself, so that the first type is never taken for another one
        self.types.get(usize::from(id.0)).unwrap_or(&self.types[0])
    }

    /// The position of a subtype in the list of its type. One that isn't in it is taken as `unknown`.
    pub fn subtype(&self, id: TypeId, name: &str) -> u16 {
        let subtypes = &self.item_type(id).subtypes;
        let find = |wanted: &str| subtypes.iter().position(|one| one == wanted);
        find(name).or_else(|| find(UNKNOWN)).unwrap_or_default() as u16
    }

    /// The name of a subtype
    pub fn subtype_name(&self, id: TypeId, subtype: u16) -> &str {
        self.item_type(id).subtypes.get(usize::from(subtype)).map_or(UNKNOWN, String::as_str)
    }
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

/// The schema says in conditions on `type` which types have a field, and which subtypes they have
fn read_rule(rule: &Value, ids: &HashMap<String, TypeId>, types: &mut [ItemType]) -> Result<(), String> {
    let Value::Object(rule) = rule else { return Ok(()) };
    let names = strings(inside(rule, &["if", "properties", "type", "enum"]));
    let others_have_no = |field: &str| inside(rule, &["else", "properties", field]) == Some(&Value::Boolean(false));
    let subtypes = strings(inside(rule, &["then", "properties", "subtype", "enum"]));
    for name in names {
        let of = ids.get(&name).and_then(|id| types.get_mut(usize::from(id.0)));
        let of = of.ok_or(format!("the schema has a rule for the type {name}, which it doesn't list"))?;
        of.has_number |= others_have_no("number");
        of.may_have_guid |= others_have_no("guid");
        of.has_microcode |= others_have_no("microcode");
        of.subtypes.extend(subtypes.iter().cloned());
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn takes_the_types_out_of_the_schema() {
        let names = Names::load().unwrap();
        let with = |has: fn(&ItemType) -> bool| -> Vec<&str> {
            names.types.iter().filter(|one| has(one)).map(|one| one.name.as_str()).collect()
        };
        assert_eq!(with(|one| one.has_number), ["file", "section"]);
        assert_eq!(with(|one| one.may_have_guid), ["volume", "file", "section"]);
        assert_eq!(with(|one| one.has_microcode), ["intel-microcode", "amd-microcode"]);
        assert!(with(|one| one.subtypes.is_empty()).contains(&"free-space"));
        assert!(names.type_id("no-such-type").is_none());
        assert_eq!(names.subtype_name(names.file, names.subtype(names.file, "dxe-driver")), "dxe-driver");
        assert_eq!(names.subtype_name(names.file, names.subtype(names.file, "of-a-later-program")), UNKNOWN);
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
        assert!(!names.has("item-name", "region", UNKNOWN));
    }
}
