// SPDX-License-Identifier: BSD-2-Clause
//! The lines of `changes`. All rules here hold when a list is read; those for applying it are for a builder.

use crate::change_item::{self, Target};
use crate::envelope::Start;
use crate::fields::{Fields, Scope};
use crate::file_name;
use crate::json::{Object, Value};
use crate::limits;
use crate::schema::Kind;
use crate::targets::Targets;
use crate::values;
use std::borrow::Cow;

/// A list of changes while it is read
pub struct Changes<'a> {
    scope: Scope<'a>,
    /// The items to look in, if the reader holds the image and its tree
    targets: Option<&'a Targets>,
    /// Whether the stream lies in a folder that names of files can be relative to
    has_folder: bool,
    patches: usize,
    find_bytes: usize,
}

impl<'a> Changes<'a> {
    /// Begins a list
    pub fn new(scope: Scope<'a>, targets: Option<&'a Targets>, has_folder: bool) -> Self {
        Self { scope, targets, has_folder, patches: 0, find_bytes: 0 }
    }

    /// Reads a line `change`. Returns the items that it means, if there is a tree to look in.
    pub fn add(&mut self, start: &Start, object: &Object) -> Result<Option<Cow<'a, [u32]>>, String> {
        let mut line = Fields::of_line(self.scope, "line-change", object);
        let what = line.always_fixed("do")?;
        let item = line.always("item", change_item::read)?;
        match what {
            "replace" => {
                line.maybe_fixed("part")?;
                self.read_payload(&mut line)?;
            }
            "insert" => {
                line.always_fixed("position")?;
                self.read_payload(&mut line)?;
            }
            "patch" => {
                match &item.target {
                    Target::Section(..) => (),
                    Target::Place(pointer) if self.scope.names.is_kind(&pointer.item_type, Kind::Section) => (),
                    _ => return Err("a patch is only for sections".to_string()),
                }
                self.read_patches(&mut line)?;
            }
            _ => (),
        }
        line.finish()?;
        if let Target::Place(pointer) = &item.target {
            start.check_pointer(pointer)?;
        }
        self.targets.map(|targets| targets.select(&item, what == "patch")).transpose()
    }

    /// The new data: in a file, which can be pinned, or in the line
    fn read_payload(&self, line: &mut Fields) -> Result<(), String> {
        let has_file = line.maybe("file", |_, value| file_name::check(value))?.is_some();
        let has_bytes = line.maybe("bytes", values::bytes)?.is_some();
        if has_file == has_bytes {
            return Err("it needs either file or bytes".to_string());
        }
        if has_file {
            if !self.has_folder {
                return Err("it names a file, but the stream lies in no folder".to_string());
            }
            line.maybe("sha256", values::sha256)?;
            line.maybe("size", values::file_size)?;
        }
        Ok(())
    }

    fn read_patches(&mut self, line: &mut Fields) -> Result<(), String> {
        let read = |scope, value| values::list(value, limits::CHANGE_PATCHES, |one| read_patch(scope, one));
        let find_bytes = line.always("patches", read)?;
        self.patches += find_bytes.len();
        self.find_bytes += find_bytes.iter().sum::<usize>();
        if self.patches > limits::STREAM_PATCHES {
            return Err(format!("the stream has more than {} patches", limits::STREAM_PATCHES));
        }
        if self.find_bytes > limits::STREAM_FIND_BYTES {
            return Err(format!("all find of the stream have more than {} bytes", limits::STREAM_FIND_BYTES));
        }
        Ok(())
    }
}

/// Returns how many bytes the patch looks for
fn read_patch<'a>(scope: Scope<'a>, value: &'a Value) -> Result<usize, String> {
    let mut fields = Fields::inside(scope, "patch", value)?;
    fields.always("write", values::digits)?;
    let find = fields.maybe("find", values::digits)?;
    let offset = fields.maybe("offset", values::number)?;
    fields.finish()?;
    if find.is_some() == offset.is_some() {
        return Err("it needs either find or offset".to_string());
    }
    let size = find.map_or(0, |find| find.len() / 2);
    match size > limits::FIND_BYTES {
        true => Err(format!("find has more than {} bytes", limits::FIND_BYTES)),
        false => Ok(size),
    }
}
