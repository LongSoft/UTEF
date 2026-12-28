// SPDX-License-Identifier: BSD-2-Clause
//! Finds the items that lines mean, in a tree that the reader holds.
//!
//! The text describes this as a search through all items. A stream can have a million lines, so what they ask for is
//! prepared here once, and no line costs more than its own length and the depth of the tree.

use crate::change_item::{ChangeItem, Target};
use crate::json::short;
use crate::schema::{Kind, Names};
use crate::tree::{NameId, Tree, IMAGE};
use crate::values::{Pointer, Range, Which};
use std::borrow::Cow;
use std::cmp::Reverse;
use std::collections::HashMap;
use std::hash::Hash;

/// The section type of a freeform section, whose own GUID counts like that of the file around it
const FREEFORM_SECTION: u8 = 24;
/// The only type that a change by `region` finds
const REGION: &str = "region";
/// The only type whose CPU ID a change can have in a longer form
const AMD_MICROCODE: &str = "amd-microcode";

/// Positions of items by what a change can name them by, in the order of the tree
type Lists<K> = HashMap<K, Vec<u32>>;

/// A tree with all that is needed to find items in it
pub struct Targets {
    tree: Tree,
    /// For each item how many come before it, if each comes before those in it and these are in the order of their
    /// rows. The lines of the stream can have another order.
    rank: Vec<u32>,
    files: Lists<u128>,
    sections: Lists<(u128, u8)>,
    volumes: Lists<u128>,
    regions: Lists<NameId>,
    microcodes: Lists<u128>,
    /// The first item of a type that isn't known, but could be a file, a section, a volume or a microcode. With one, a
    /// change can mean something else than what these lists have, or more.
    unclear: Option<u32>,
}

/// What is around an item
#[derive(Clone, Copy, Default)]
struct Around {
    /// The GUID of the nearest file
    file: Option<u128>,
    /// The nearest item of an unknown type, unless a file lies between the two
    unknown: Option<u32>,
}

fn push<K: Eq + Hash>(lists: &mut Lists<K>, key: K, position: u32) {
    lists.entry(key).or_default().push(position);
}

impl Targets {
    /// Looks at each item once
    pub fn new(names: &Names, tree: Tree) -> Self {
        let mut all = Self {
            rank: vec![0; tree.items().len()],
            tree,
            files: HashMap::new(),
            sections: HashMap::new(),
            volumes: HashMap::new(),
            regions: HashMap::new(),
            microcodes: HashMap::new(),
            unclear: None,
        };
        // Each item with what is around it. The next one is at the end.
        let mut open: Vec<(u32, Around)> = Vec::new();
        if !all.tree.items().is_empty() {
            open.push((0, Around::default()));
        }
        let mut count = 0;
        while let Some((position, around)) = open.pop() {
            if let Some(rank) = all.rank.get_mut(position as usize) {
                *rank = count;
            }
            count += 1;
            let inside = all.enter(names, position, around);
            open.extend(all.tree.children(position).iter().rev().map(|child| (*child, inside)));
        }
        all
    }

    /// Puts an item into the lists that it belongs into. Returns what is around the items in it.
    fn enter(&mut self, names: &Names, position: u32, around: Around) -> Around {
        let Some(item) = self.tree.item(position) else { return around };
        let type_name = self.tree.name(item.item_type);
        let Some(item_type) = names.item_type(type_name) else {
            // A writer that knows this type gives it one of these if a change can find it by them
            if item.number.is_some() || item.guid.is_some() || item.microcode.is_some() {
                self.unclear = self.unclear.or(Some(position));
            }
            return Around { unknown: Some(position), ..around };
        };
        match item_type.kind {
            Some(Kind::File) => {
                if let Some(guid) = item.guid {
                    push(&mut self.files, guid, position);
                }
                return Around { file: item.guid, unknown: None };
            }
            Some(Kind::Section) => {
                // The unknown item could be the file that this section belongs to
                self.unclear = self.unclear.or(around.unknown);
                if let Some(number) = item.number {
                    let own = item.guid.filter(|guid| number == FREEFORM_SECTION && Some(*guid) != around.file);
                    for guid in [around.file, own].into_iter().flatten() {
                        push(&mut self.sections, (guid, number), position);
                    }
                }
            }
            Some(Kind::Volume) => {
                if let Some(guid) = item.guid {
                    push(&mut self.volumes, guid, position);
                }
            }
            Some(Kind::Microcode) => {
                if let Some(id) = item.microcode.map(u128::from) {
                    let long = long_amd_id(id);
                    push(&mut self.microcodes, id, position);
                    if type_name == AMD_MICROCODE && long != id {
                        push(&mut self.microcodes, long, position);
                    }
                }
            }
            None => {
                if let (REGION, Some(name)) = (type_name, item.subtype) {
                    push(&mut self.regions, name, position);
                }
            }
        }
        around
    }

    /// The tree itself
    pub fn tree(&self) -> &Tree {
        &self.tree
    }

    /// The items that a change means. Refuses one that doesn't fit as many as it has to, and one that could mean an
    /// item of an unknown type. Only a place and a type always mean the same item.
    pub fn select(&self, item: &ChangeItem, is_patch: bool) -> Result<Cow<'_, [u32]>, String> {
        let list = match &item.target {
            Target::Place(pointer) => {
                let position = self.tree.find(pointer).ok_or("no item of the tree has this place and type")?;
                return Ok(Cow::Owned(vec![position]));
            }
            _ if self.unclear.is_some() => return Err(self.why_unclear()),
            Target::File(guid) => self.files.get(guid),
            Target::Section(guid, number) => self.sections.get(&(*guid, *number)),
            Target::Volume(guid) => self.volumes.get(guid),
            Target::Region(name) => self.tree.name_id(name).and_then(|name| self.regions.get(&name)),
            Target::Microcode(id) => self.microcodes.get(&u128::from(*id)),
        };
        let list = list.map_or(&[][..], Vec::as_slice);
        let selected = match item.which {
            // One list of patches can be for several images, so this may fit any number of sections
            None if is_patch && matches!(item.target, Target::Section(..)) => Some(list),
            None => Some(list).filter(|list| list.len() == 1),
            Some(Which::All) => Some(list).filter(|list| !list.is_empty()),
            Some(Which::One { number, count }) if list.len() as u64 == count => {
                list.get(number as usize - 1).map(std::slice::from_ref)
            }
            Some(Which::One { .. }) => None,
        };
        selected.map(Cow::Borrowed).ok_or_else(|| format!("the change fits {} items of the tree", list.len()))
    }

    /// Says which item could be meant too. This walks up the tree, but the first such change ends its stream.
    fn why_unclear(&self) -> String {
        let position = self.unclear.unwrap_or_default();
        let name = self.tree.item(position).map_or("", |item| self.tree.name(item.item_type));
        let path = self.tree.path(position);
        format!("it could mean the item {path} too, as nothing is known of its type {}", short(name))
    }

    /// The item that a finding, an outcome or a run means: the one that fits, or else the smallest around the place,
    /// with one range less until there is one. For a place in the image that is always one, the root at worst.
    pub fn nearest(&self, pointer: &Pointer) -> Option<u32> {
        if let Some(position) = self.tree.find(pointer) {
            return Some(position);
        }
        let ranges: Vec<(u32, &Range)> = self.tree.spaces_along(&pointer.place).zip(&pointer.place).collect();
        ranges.iter().rev().find_map(|(space, range)| self.smallest_around(*space, range))
    }

    /// The smallest item in a space whose last range has this one in it, and the last one in the tree of equal ones.
    ///
    /// Only items that lie around the range have others in them that do, so this goes down from the outermost ones.
    fn smallest_around(&self, space: u32, range: &Range) -> Option<u32> {
        let outermost = match space {
            IMAGE => &[0][..],
            _ => self.tree.children(self.tree.spaces().get(space as usize)?.item),
        };
        let mut best = None;
        let mut open: Vec<u32> = self.siblings_around(outermost, range).into_iter().flatten().collect();
        while let Some(position) = open.pop() {
            let item = self.tree.item(position)?;
            let key = (item.range.size, Reverse(self.rank.get(position as usize).copied()));
            if best.is_none_or(|(other, _)| key < other) {
                best = Some((key, position));
            }
            let children = self.tree.children(position);
            // The items in an inner lie in another space
            if children.first().and_then(|child| self.tree.item(*child)).is_some_and(|child| child.space == space) {
                open.extend(self.siblings_around(children, range).into_iter().flatten());
            }
        }
        best.map(|(_, position)| position)
    }

    /// Those of some siblings that have the range in them. That is one at most, or two that meet at an empty range.
    fn siblings_around(&self, siblings: &[u32], range: &Range) -> [Option<u32>; 2] {
        let range_of = |position: u32| self.tree.item(position).map(|item| item.range);
        let behind = siblings.partition_point(|one| range_of(*one).is_some_and(|one| one.at <= range.at));
        let nth = |i: Option<usize>| {
            let one = i.and_then(|i| siblings.get(i)).copied();
            one.filter(|one| range_of(*one).is_some_and(|one| one.contains(range)))
        };
        let last = nth(behind.checked_sub(1));
        // Nothing is smaller than an empty item or, if it is empty too, behind it. So what is in the one before it
        // doesn't matter, which keeps this from looking at more and more items on the way down.
        let is_last_empty = last.and_then(range_of).is_some_and(|last| last.size == 0);
        [nth(behind.checked_sub(2)).filter(|_| !is_last_empty), last]
    }
}

/// AMD writes an ID in two forms. An item has the short one, and a change can have either.
fn long_amd_id(short: u128) -> u128 {
    (short >> 8) << 16 | 0xf00 | (short & 0xff)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn makes_the_long_amd_id() {
        assert_eq!(long_amd_id(0xa210), 0xa20f10);
        assert_eq!(long_amd_id(u128::from(u64::MAX)) >> 72, 0);
    }
}
