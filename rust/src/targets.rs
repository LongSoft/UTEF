// SPDX-License-Identifier: BSD-2-Clause
//! Finds the items that lines mean, in a tree that the reader holds.
//!
//! The text describes this as a search through all items. A stream can have a million lines, so what they ask for is
//! prepared here once, and no line costs more than its own length and the depth of the tree.

use crate::change_item::{ChangeItem, Target};
use crate::schema::Names;
use crate::tree::{Tree, IMAGE};
use crate::values::{Pointer, Range, Which};
use std::borrow::Cow;
use std::cmp::Reverse;
use std::collections::HashMap;
use std::hash::Hash;

/// The section type of a freeform section, whose own GUID counts like that of the file around it
const FREEFORM_SECTION: u8 = 24;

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
    regions: Lists<String>,
    microcodes: Lists<u128>,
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
        };
        // Each item with the GUID of the nearest file around it. The next one is at the end.
        let mut open: Vec<(u32, Option<u128>)> = Vec::new();
        if !all.tree.items().is_empty() {
            open.push((0, None));
        }
        let mut count = 0;
        while let Some((position, around)) = open.pop() {
            if let Some(rank) = all.rank.get_mut(position as usize) {
                *rank = count;
            }
            count += 1;
            all.enter(names, position, around);
            let inside = match all.tree.item(position) {
                Some(item) if item.item_type == names.file => item.guid,
                _ => around,
            };
            open.extend(all.tree.children(position).iter().rev().map(|child| (*child, inside)));
        }
        all
    }

    /// Puts an item into the lists that it belongs into
    fn enter(&mut self, names: &Names, position: u32, around: Option<u128>) {
        let Some(item) = self.tree.item(position) else { return };
        if item.item_type == names.section {
            let number = item.number.unwrap_or_default();
            let own = item.guid.filter(|guid| number == FREEFORM_SECTION && Some(*guid) != around);
            for guid in [around, own].into_iter().flatten() {
                push(&mut self.sections, (guid, number), position);
            }
        } else if let (true, Some(guid)) = (item.item_type == names.file, item.guid) {
            push(&mut self.files, guid, position);
        } else if let (true, Some(guid)) = (item.item_type == names.volume, item.guid) {
            push(&mut self.volumes, guid, position);
        } else if let (true, Some(name)) = (item.item_type == names.region, self.tree.subtype(names, item)) {
            push(&mut self.regions, name.to_string(), position);
        } else if let Some(id) = item.microcode {
            let id = u128::from(id);
            let long = long_amd_id(id);
            push(&mut self.microcodes, id, position);
            if item.item_type == names.amd_microcode && long != id {
                push(&mut self.microcodes, long, position);
            }
        }
    }

    /// The tree itself
    pub fn tree(&self) -> &Tree {
        &self.tree
    }

    /// The items that a change means. Refuses one that doesn't fit as many as it has to.
    pub fn select(&self, item: &ChangeItem, is_patch: bool) -> Result<Cow<'_, [u32]>, String> {
        let list = match &item.target {
            Target::File(guid) => self.files.get(guid),
            Target::Section(guid, number) => self.sections.get(&(*guid, *number)),
            Target::Volume(guid) => self.volumes.get(guid),
            Target::Region(name) => self.regions.get(name),
            Target::Microcode(id) => self.microcodes.get(&u128::from(*id)),
            Target::Place(pointer) => {
                let position = self.tree.find(pointer).ok_or("no item of the tree has this place and type")?;
                return Ok(Cow::Owned(vec![position]));
            }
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
