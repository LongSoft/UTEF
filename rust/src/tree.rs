// SPDX-License-Identifier: BSD-2-Clause
//! The items of an image, and how a line finds the one it points to

use crate::schema::{Names, TypeId};
use crate::values::{FileId, Pointer, Range};
use std::collections::HashMap;

/// The space of the image itself
pub const IMAGE: u32 = 0;

/// An item, with what others need of it. Names and texts are for people and aren't kept.
#[derive(Clone, Debug)]
pub struct Item {
    /// The item around it, as a position in the tree. Only the root has none.
    pub parent: Option<u32>,
    /// Its row in that item
    pub row: u64,
    /// Its type
    pub item_type: TypeId,
    /// Its subtype, as [`Names::subtype`] numbers them
    pub subtype: Option<u16>,
    /// The type in the header of a file or section
    pub number: Option<u8>,
    /// Its GUID
    pub guid: Option<u128>,
    /// The CPU ID in the header of a microcode
    pub microcode: Option<u64>,
    /// The space that its last range lies in
    pub space: u32,
    /// The last range of its place
    pub range: Range,
}

/// What ranges are counted in: the image, or the `inner` of an item
#[derive(Clone, Debug)]
pub struct Space {
    /// The item that has the `inner`; the root for the image
    pub item: u32,
    /// Where it lies in the data file
    pub inner: Range,
    /// The place of that item, which is what all places in this space begin with
    pub place: Vec<Range>,
}

/// All items of a tree in the order of their lines, so that each comes behind the one around it
#[derive(Debug, Default)]
pub struct Tree {
    /// The image they are of
    pub image: Option<FileId>,
    /// Whether the stream named a data file, which then was verified and has the image in it
    pub has_data: bool,
    items: Vec<Item>,
    /// For each item those in it, in the order of their rows. As these have no gaps, a row is the position here.
    children: Vec<Vec<u32>>,
    spaces: Vec<Space>,
    /// By space, last range and type. No two items have the same.
    by_place: HashMap<(u32, Range, TypeId), u32>,
    /// The space of the item with an `inner` at this place. At most one item there has one.
    by_inner: HashMap<(u32, Range), u32>,
}

impl Tree {
    /// A tree of this image, without items
    pub fn new(image: Option<FileId>, has_data: bool) -> Self {
        let inner = Range { at: 0, size: image.as_ref().map_or(0, |image| image.size) };
        let spaces = vec![Space { item: 0, inner, place: Vec::new() }];
        Self { image, has_data, spaces, ..Self::default() }
    }

    /// The items in the order of their lines
    pub fn items(&self) -> &[Item] {
        &self.items
    }

    /// An item by its position
    pub fn item(&self, position: u32) -> Option<&Item> {
        self.items.get(position as usize)
    }

    /// The items directly in another one. Both their rows and their offsets grow.
    pub fn children(&self, position: u32) -> &[u32] {
        self.children.get(position as usize).map_or(&[], Vec::as_slice)
    }

    /// The image, and then the `inner` of each item that has one
    pub fn spaces(&self) -> &[Space] {
        &self.spaces
    }

    /// Adds an item with the next row in the one around it, unless one with the same place and type is there
    pub fn add(&mut self, item: Item) -> Result<u32, String> {
        let position = self.items.len() as u32;
        let key = (item.space, item.range, item.item_type);
        if self.by_place.insert(key, position).is_some() {
            return Err("another item has the same place and type".to_string());
        }
        if let Some(siblings) = item.parent.and_then(|parent| self.children.get_mut(parent as usize)) {
            siblings.push(position);
        }
        self.items.push(item);
        self.children.push(Vec::new());
        Ok(position)
    }

    /// Gives the item that was added last an `inner`, unless one at the same place has one
    pub fn add_space(&mut self, item: u32, inner: Range, place: Vec<Range>) -> Result<u32, String> {
        let position = self.spaces.len() as u32;
        let key = self.item(item).map(|item| (item.space, item.range));
        if key.is_none_or(|key| self.by_inner.insert(key, position).is_some()) {
            return Err("another item with an inner has the same place".to_string());
        }
        self.spaces.push(Space { item, inner, place });
        Ok(position)
    }

    /// The space in the item at this place, if it has one
    pub fn space_of(&self, item: &Item) -> Option<u32> {
        self.by_inner.get(&(item.space, item.range)).copied()
    }

    /// The spaces that the ranges of a place lead into, one after the other: first the image, then the `inner` of the
    /// item at the first range, and so on until no item has one. Equal ranges mean the same `inner`, as at most one
    /// item at a place has one.
    pub fn spaces_along<'a>(&'a self, place: &'a [Range]) -> impl Iterator<Item = u32> + 'a {
        let inside = place.iter().scan(IMAGE, |space, range| {
            *space = *self.by_inner.get(&(*space, *range))?;
            Some(*space)
        });
        std::iter::once(IMAGE).chain(inside)
    }

    /// The item with exactly this place and type, and this GUID if the pointer has one
    pub fn find(&self, pointer: &Pointer) -> Option<u32> {
        let (last, before) = pointer.place.split_last()?;
        let space = self.spaces_along(before).nth(before.len())?;
        let position = *self.by_place.get(&(space, *last, pointer.item_type))?;
        (pointer.guid.is_none() || pointer.guid == self.item(position)?.guid).then_some(position)
    }

    /// The rows that lead to an item, as `path` has them
    pub fn path(&self, position: u32) -> String {
        let mut rows = Vec::new();
        let mut next = self.item(position);
        while let Some(item) = next {
            rows.push(item.row.to_string());
            // Each parent comes before its children, so that this ends
            next = item.parent.and_then(|parent| self.item(parent));
        }
        rows.reverse();
        rows.join(".")
    }

    /// The fixed name of the subtype of an item
    pub fn subtype<'a>(&self, names: &'a Names, item: &Item) -> Option<&'a str> {
        item.subtype.map(|subtype| names.subtype_name(item.item_type, subtype))
    }
}
