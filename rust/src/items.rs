// SPDX-License-Identifier: BSD-2-Clause
//! Reads the lines `item` of a tree and checks that they fit together, by the chapters "Items" and "The data file"

use crate::envelope::Start;
use crate::fields::{Fields, Scope};
use crate::json::Object;
use crate::limits;
use crate::tree::{Item, Tree, IMAGE};
use crate::values::{self, Pointer, Range};
use std::collections::HashMap;

/// What is needed of an item while more items may come into it
struct Around {
    /// The space that its children lie in: that of its `inner`, or the one that it lies in itself
    space: u32,
    /// Where they may lie in the data file: in its `inner`, or in its body
    room: Range,
    /// The last child with its alignment
    last_child: Option<Range>,
    /// The rest of a split item has no children
    is_rest: bool,
}

/// An item with an `inner` and without `packing`, whose data goes on in another item
struct Joined {
    item: u32,
    /// How much of its data isn't in itself
    missing: u64,
    /// Whether an item was found that has it
    has_rest: bool,
}

/// The rest of a split item. The item it continues can come behind it, so it is looked for at the end.
struct Rest {
    item: u32,
    body: u64,
    continues: Pointer,
    line: u64,
}

/// The parts of an `item` line that decide where it lies
struct Extent {
    at: u64,
    header: u64,
    body: u64,
    tail: u64,
    alignment: u64,
}

impl Extent {
    /// All numbers are at most 2^53 - 1, so that no sum of a few of them overflows
    fn size(&self) -> u64 {
        self.header + self.body + self.tail
    }

    fn footprint(&self) -> Range {
        Range { at: self.at, size: self.size() + self.alignment }
    }
}

/// A tree that grows line by line
pub struct Builder<'a> {
    scope: Scope<'a>,
    tree: Tree,
    image_size: u64,
    data_size: Option<u64>,
    around: Vec<Around>,
    /// The rows that led to the last item, with the item of each. The next one mostly begins with the same.
    trail: Vec<(u64, u32)>,
    joined: Vec<Joined>,
    /// Which of them has this space
    joined_by_space: HashMap<u32, usize>,
    rests: Vec<Rest>,
    /// The end of the last `inner`, where the next one has to begin
    data_end: u64,
}

impl<'a> Builder<'a> {
    /// Begins a tree
    pub fn new(scope: Scope<'a>, start: &Start) -> Self {
        let image_size = start.image.as_ref().map_or(0, |image| image.size);
        Self {
            scope,
            tree: Tree::new(start.image.clone(), start.data.is_some()),
            image_size,
            data_size: start.data.as_ref().map(|data| data.size),
            around: Vec::new(),
            trail: Vec::new(),
            joined: Vec::new(),
            joined_by_space: HashMap::new(),
            rests: Vec::new(),
            data_end: image_size,
        }
    }

    /// The items so far
    pub fn tree(&self) -> &Tree {
        &self.tree
    }

    /// Reads an `item`. `line` is the number of its line, for a reason that is only found at the end.
    pub fn add(&mut self, object: &Object, line_number: u64) -> Result<(), String> {
        if self.tree.image.is_none() {
            return Err("the start names no image for the items".to_string());
        }
        let mut line = Fields::of_line(self.scope, "line-item", object);
        let rows = line.always("path", values::path)?;
        let place = line.always("place", values::place)?;
        let item_type = line.always("type", values::item_type)?;
        let extent = Extent {
            at: line.always("at", values::number)?,
            header: line.always("header", values::number)?,
            body: line.always("body", values::number)?,
            tail: line.maybe("tail", values::positive)?.unwrap_or_default(),
            alignment: line.maybe("alignment", values::positive)?.unwrap_or_default(),
        };
        let is_packed = line.maybe("packing", values::fixed)?.is_some();
        let inner = line.maybe("inner", values::range)?;
        let image_ranges = line.maybe("image_ranges", values::ranges)?;
        let continues = line.maybe("continues", values::pointer)?;
        let mut item = Item {
            parent: None,
            row: *rows.last().unwrap_or(&0),
            item_type,
            subtype: None,
            number: None,
            guid: line.maybe("guid", values::guid)?,
            microcode: None,
            space: IMAGE,
            range: Range { at: 0, size: extent.size() },
        };
        self.read_what_the_type_has(&mut line, &mut item)?;
        if item.guid.is_some() {
            line.never("name", "beside a guid")?;
        }
        line.maybe("name", values::text)?;
        line.maybe("text", values::text)?;
        line.maybe("info", values::text)?;
        line.maybe("address", values::address)?;
        line.maybe("coverage", read_coverage)?;
        line.finish()?;

        item.parent = self.find_parent(&rows)?;
        match item.parent {
            None => {
                if extent.at != 0 || extent.size() != self.image_size {
                    return Err("the root doesn't cover the image".to_string());
                }
                if is_packed || inner.is_some() || extent.alignment != 0 {
                    return Err("the root has a packing, an inner or an alignment".to_string());
                }
            }
            Some(parent) => self.put_into(parent, &mut item, &extent)?,
        }
        self.check_place(&item, &place)?;
        self.check_image_ranges(&item, image_ranges)?;
        if continues.is_some() {
            let has_more = extent.header + extent.tail + extent.alignment != 0 || is_packed || inner.is_some();
            if has_more || item.space != IMAGE {
                return Err("the rest of a split item has something else than a body in the image".to_string());
            }
        }

        let is_joined = inner.is_some() && !is_packed;
        if is_joined && item.space != IMAGE {
            return Err("an item of joined data lies in unpacked data".to_string());
        }
        let mut around = Around {
            space: item.space,
            room: Range { at: extent.at + extent.header, size: extent.body },
            last_child: None,
            is_rest: continues.is_some(),
        };
        let row = item.row;
        let position = self.tree.add(item)?;
        if let Some(inner) = inner {
            self.take_data(inner)?;
            around.space = self.tree.add_space(position, inner, place)?;
            around.room = inner;
            if is_joined {
                let missing = inner.size.checked_sub(extent.size());
                let missing = missing.ok_or("the inner is smaller than the item whose data it joins")?;
                self.joined_by_space.insert(around.space, self.joined.len());
                self.joined.push(Joined { item: position, missing, has_rest: false });
            }
        }
        if let Some(continues) = continues {
            self.rests.push(Rest { item: position, body: extent.body, continues, line: line_number });
        }
        self.around.push(around);
        self.trail.push((row, position));
        Ok(())
    }

    /// The fields that only some types have, and those have always
    fn read_what_the_type_has(&self, line: &mut Fields<'a>, item: &mut Item) -> Result<(), String> {
        let rules = self.scope.names.item_type(item.item_type);
        let of_type = format!("for the type {}", rules.name);
        if rules.subtypes.is_empty() {
            line.never("subtype", &of_type)?;
        } else {
            let subtype = line.always("subtype", values::fixed)?;
            item.subtype = Some(self.scope.names.subtype(item.item_type, subtype));
        }
        if rules.has_number {
            item.number = Some(line.always("number", values::header_type)?);
        } else {
            line.never("number", &of_type)?;
        }
        if rules.has_microcode {
            item.microcode = Some(line.always("microcode", values::address)?);
        } else {
            line.never("microcode", &of_type)?;
        }
        match rules.may_have_guid {
            true => Ok(()),
            false => line.never("guid", &of_type),
        }
    }

    /// The item that a path leads into, or none for the root. The row has to be the next one there.
    ///
    /// The text asks only that an item comes behind the one around it and behind its sibling with the row before. So
    /// this takes the items of a level one after the other too, and not only each item with all that is in it.
    fn find_parent(&mut self, rows: &[u64]) -> Result<Option<u32>, String> {
        let Some((last, before)) = rows.split_last() else { return Err("the path is empty".to_string()) };
        if self.around.is_empty() {
            return match rows {
                [0] => Ok(None),
                _ => Err("the first item is not the root".to_string()),
            };
        }
        if before.is_empty() {
            return Err("there is a second root".to_string());
        }
        let known = self.trail.iter().zip(before).take_while(|(one, row)| one.0 == **row).count();
        self.trail.truncate(known);
        for row in before.iter().skip(known) {
            let next = match self.trail.last() {
                Some((_, parent)) => usize::try_from(*row).ok().and_then(|row| self.tree.children(*parent).get(row)),
                None => None,
            };
            let next = *next.ok_or("the item comes before the one around it")?;
            self.trail.push((*row, next));
        }
        let parent = self.trail.last().map(|one| one.1).ok_or("the item has none around it")?;
        let next_row = self.tree.children(parent).len() as u64;
        match last.cmp(&next_row) {
            std::cmp::Ordering::Less => Err("the item comes twice, or behind one with a higher row".to_string()),
            std::cmp::Ordering::Greater => Err(format!("the row {next_row} was skipped")),
            std::cmp::Ordering::Equal => Ok(Some(parent)),
        }
    }

    /// Checks that an item lies in the one around it and behind its last sibling, and computes its range
    fn put_into(&mut self, parent: u32, item: &mut Item, extent: &Extent) -> Result<(), String> {
        let around = self.around.get_mut(parent as usize).ok_or("the item has none around it")?;
        if around.is_rest {
            return Err("the rest of a split item has an item in it".to_string());
        }
        let footprint = extent.footprint();
        if !around.room.contains(&footprint) {
            return Err("the item doesn't lie in the body or inner of the one around it".to_string());
        }
        if around.last_child.is_some_and(|last| footprint.at <= last.at || footprint.at < last.end()) {
            return Err("the item doesn't lie behind the one before it".to_string());
        }
        around.last_child = Some(footprint);
        item.space = around.space;
        let space_at = match around.space {
            IMAGE => 0,
            space => self.tree.spaces().get(space as usize).map_or(0, |space| space.inner.at),
        };
        item.range.at = extent.at.saturating_sub(space_at);
        Ok(())
    }

    /// The place says again what `at`, the sizes and the items around say already
    fn check_place(&self, item: &Item, place: &[Range]) -> Result<(), String> {
        let before = self.tree.spaces().get(item.space as usize).map_or(&[][..], |space| &space.place);
        match place.split_last() == Some((&item.range, before)) {
            true => Ok(()),
            false => Err("the place is not that of the bytes of the item".to_string()),
        }
    }

    /// Only what lies in joined data says again where it is in the image
    fn check_image_ranges(&self, item: &Item, ranges: Option<Vec<Range>>) -> Result<(), String> {
        let is_in_joined = self.joined_by_space.contains_key(&item.space);
        let Some(ranges) = ranges else {
            return match is_in_joined {
                true => Err("image_ranges is missing for an item in joined data".to_string()),
                false => Ok(()),
            };
        };
        if !is_in_joined {
            return Err("image_ranges is not allowed outside of joined data".to_string());
        }
        if ranges.iter().any(|range| !range.is_within(self.image_size)) {
            return Err("a range of image_ranges lies behind the end of the image".to_string());
        }
        match ranges.as_slice() {
            [_] => Ok(()),
            [first, second] if second.at > first.at && second.at >= first.end() => Ok(()),
            [_, _] => Err("image_ranges is not in the order of the image".to_string()),
            _ => Err("image_ranges has more than two ranges".to_string()),
        }
    }

    /// The data of each `inner` lies behind that of the one before
    fn take_data(&mut self, inner: Range) -> Result<(), String> {
        if inner.at != self.data_end {
            return Err(format!("the inner doesn't begin at {}, where the data before it ends", self.data_end));
        }
        self.data_end = inner.end();
        if self.data_end > self.data_size.unwrap_or(limits::FILE_BYTES) {
            return Err("the inner goes on behind the end of the data file".to_string());
        }
        Ok(())
    }

    /// Checks what is only known behind the last item
    pub fn finish(mut self) -> Result<Tree, String> {
        if self.data_size.is_some_and(|size| size != self.data_end) {
            return Err(format!("the data file goes on behind {}, where the last data ends", self.data_end));
        }
        for rest in std::mem::take(&mut self.rests) {
            self.join(&rest).map_err(|why| format!("the item in line {}: {why}", rest.line))?;
        }
        if let Some(joined) = self.joined.iter().find(|joined| !joined.has_rest) {
            return Err(format!("no item continues the item {}", self.tree.path(joined.item)));
        }
        Ok(self.tree)
    }

    fn join(&mut self, rest: &Rest) -> Result<(), String> {
        let position = self.tree.find(&rest.continues).ok_or("no item fits what it continues")?;
        let type_of = |position| self.tree.item(position).map(|item| item.item_type);
        if type_of(position) != type_of(rest.item) {
            return Err("it has another type than the item that it continues".to_string());
        }
        // An item at the same place can have an inner, so that the space alone doesn't tell whose it is
        let of = self.tree.item(position).and_then(|item| self.tree.space_of(item));
        let joined = of.and_then(|space| self.joined_by_space.get(&space)).and_then(|i| self.joined.get_mut(*i));
        let joined = joined.filter(|joined| joined.item == position);
        let joined = joined.ok_or("the item that it continues has no joined data")?;
        if joined.has_rest {
            return Err("another item continues the same one".to_string());
        }
        if joined.missing != rest.body {
            return Err("the inner of the item that it continues has another size than both together".to_string());
        }
        joined.has_rest = true;
        Ok(())
    }
}

fn read_coverage<'a>(scope: Scope<'a>, value: &'a crate::json::Value) -> Result<(), String> {
    let mut fields = Fields::inside(scope, "line-item/coverage", value)?;
    fields.always_fixed("amount")?;
    fields.always_fixed("by")?;
    fields.always_fixed("result")?;
    fields.finish()
}
