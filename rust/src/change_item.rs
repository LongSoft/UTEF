// SPDX-License-Identifier: BSD-2-Clause
//! The six forms in which a change names its item

use crate::fields::{Fields, Scope};
use crate::json::Value;
use crate::values::{self, Pointer, Which};

/// What a change is made to. All but [`Target::Place`] can fit several items.
#[derive(Clone, Debug, PartialEq)]
pub enum Target {
    /// A file with this GUID
    File(u128),
    /// Sections of a type in the file with this GUID, or freeform sections with this GUID of their own
    Section(u128, u8),
    /// A volume with this GUID in its extended header
    Volume(u128),
    /// A region, by the fixed name of its subtype
    Region(String),
    /// A microcode update for this CPU ID
    Microcode(u64),
    /// Any item, by its place
    Place(Pointer),
}

/// The `item` of a change
#[derive(Clone, Debug, PartialEq)]
pub struct ChangeItem {
    /// What it selects
    pub target: Target,
    /// Which of several, or none if exactly one has to fit
    pub which: Option<Which>,
}

/// Reads the object. Each form takes only its own fields, so that a mixture has one that nobody asked for, which
/// refuses it like any unknown field in `changes`.
pub fn read<'a>(scope: Scope<'a>, value: &'a Value) -> Result<ChangeItem, String> {
    let mut fields = Fields::inside(scope, "item-name", value)?;
    if ["place", "type", "path"].iter().any(|name| fields.has(name)) {
        let target = Target::Place(values::pointer(scope, value)?);
        return Ok(ChangeItem { target, which: None });
    }
    let target = if let Some(guid) = fields.maybe("guid", values::guid)? {
        match fields.maybe("number", values::header_type)? {
            Some(number) => Target::Section(guid, number),
            None => Target::File(guid),
        }
    } else if let Some(guid) = fields.maybe("volume", values::guid)? {
        Target::Volume(guid)
    } else if let Some(region) = fields.maybe_fixed("region")? {
        Target::Region(region.to_string())
    } else if let Some(id) = fields.maybe("microcode", values::address)? {
        Target::Microcode(id)
    } else {
        return Err("it has none of the six forms that name an item".to_string());
    };
    let which = fields.maybe("which", values::which)?;
    fields.finish()?;
    Ok(ChangeItem { target, which })
}
