// SPDX-License-Identifier: BSD-2-Clause
// The items of an image. Each line is checked as it comes, and what only the whole tree can show at its end.
import { LARGEST_FILE } from './forms.ts';
import { checkFields, Item } from './item.ts';
import { LARGEST_NUMBER } from './json.ts';
import { hashIfLonger } from './known.ts';
import type { ItemLine } from './lines.ts';
import { isWithin } from './objects.ts';
import type { FileFacts, Pointer, Range } from './objects.ts';
import { reasonOf, refuse, Refusal, show } from './refusal.ts';
import { Search } from './search.ts';

const LONGEST_TYPE = 64; // In a key, so that long names aren't in the memory twice

/** A sum of two sizes. No file or space is as large as a sum that would not be exact */
function sum(one: number, other: number): number {
  const both = one + other;
  return both > LARGEST_NUMBER ? refuse('sizes and offsets add up to more than 2^53 - 1') : both;
}

/** What two items can't have in common, as a text to look for them. The place of the space itself is unique */
function keyOf(space: Item | undefined, { at, size }: Range): string {
  return `${space?.line ?? 0}/${at}/${size}`;
}

export class Tree {
  readonly image: FileFacts;
  /** All items, in the order of their lines. That can be another one than the order of the paths */
  readonly items: Item[] = [];
  private readonly byPlace = new Map<string, Item>();
  /** The items that have an "inner", by their places */
  private readonly spaces = new Map<string, Item>();
  private readonly joined: Item[] = [];
  private readonly rests: { readonly item: Item; readonly continues: Pointer }[] = [];
  /** Where the data of the next "inner" begins in the data file */
  private innerEnd: number;
  private made: Search | undefined;

  constructor(image: FileFacts) {
    this.image = image;
    this.innerEnd = image.size;
  }

  get root(): Item | undefined {
    return this.items[0];
  }

  /** Finds items for other streams. There is one search for all of them, as it remembers what it found out */
  get search(): Search {
    if (this.root === undefined) {
      throw new Error('A tree without items can\'t be searched');
    }
    this.made ??= new Search(this, this.root);
    return this.made;
  }

  /** Adds the item of a line. Throws a Refusal if it doesn't fit those before it */
  add(read: ItemLine, line: number): Item {
    checkFields(read);
    const parent = this.items.length === 0 ? this.checkRoot(read) : this.parentOf(read.path);
    const size = sum(sum(read.header, read.body), read.tail ?? 0);
    const item = new Item(read, line, parent, size);
    if (parent === undefined) {
      if (size !== this.image.size) {
        refuse(`the root has ${size} bytes, and the image ${this.image.size}`);
      }
    } else {
      checkRoom(item, parent);
    }
    if (!item.isAt(read.place)) {
      refuse('its place is not that of its bytes');
    }
    this.checkRanges(item, read.image_ranges);
    if (item.inner !== undefined) {
      this.addInner(item, item.inner);
    }
    if (read.continues !== undefined) {
      this.addRest(item, read.continues);
    }

    const key = `${keyOf(item.space, { at: item.offset, size })}/${hashIfLonger(item.type, LONGEST_TYPE)}`;
    if (this.byPlace.has(key)) {
      refuse(`another item of the type ${show(item.type)} has the same place`);
    }
    this.byPlace.set(key, item);
    parent?.children.push(item);
    this.items.push(item);
    return item;
  }

  /** What only shows when all items are there. "Data" are the facts of the data file, if one is named */
  finish(data: FileFacts | undefined): void {
    if (data !== undefined && this.innerEnd !== data.size) {
      refuse(`the image and the "inner" ranges end at ${this.innerEnd}, and the data file at ${data.size}`);
    }
    for (const { item, continues } of this.rests) {
      const reason = reasonOf(() => this.join(item, continues));
      if (reason !== undefined) {
        throw new Refusal(reason).inside(`the item of line ${item.line}`);
      }
    }
    const alone = this.joined.find((item) => item.rest === undefined);
    if (alone !== undefined) {
      refuse(`no item continues that of line ${alone.line}, whose "inner" needs one`);
    }
  }

  /** The item that has exactly this place, this type, and this GUID if there is one. At most one does */
  find({ place, type, guid }: Pointer): Item | undefined {
    const last = place.at(-1);
    const { space, count } = this.spaceOf(place);
    if (last === undefined || count !== place.length - 1) {
      return undefined;
    }
    const item = this.byPlace.get(`${keyOf(space, last)}/${hashIfLonger(type, LONGEST_TYPE)}`);
    return guid === undefined || item?.guid === guid ? item : undefined;
  }

  /**
   * Follows a place into the tree, for as many ranges as there are items with an "inner", but never the last one.
   * Returns the item that the next range lies in, and how many ranges lead to it.
   */
  spaceOf(place: readonly Range[]): { space: Item | undefined; count: number } {
    let space: Item | undefined;
    let count = 0;
    for (const range of place.slice(0, -1)) {
      const next = this.spaces.get(keyOf(space, range));
      if (next === undefined) {
        break;
      }
      space = next;
      count++;
    }
    return { space, count };
  }

  private checkRoot({ path, at, packing, inner, alignment, continues }: ItemLine): undefined {
    if (path.length !== 1 || path[0] !== 0) {
      refuse(`the first item is ${path.join('.')} and not the root`);
    }
    if (at !== 0) {
      refuse('the root has to begin at 0');
    }
    if (packing !== undefined || inner !== undefined || alignment !== undefined || continues !== undefined) {
      refuse('the root can\'t have "packing", "inner", "alignment" or "continues"');
    }
  }

  /** The item around the one with this path, if this is the next path in it */
  private parentOf(path: readonly number[]): Item {
    let parent: Item | undefined = path[0] === 0 ? this.root : undefined;
    for (const row of path.slice(1, -1)) {
      parent = parent?.children[row];
    }
    const row = path.at(-1) ?? 0;
    if (path.length === 1 || parent === undefined) {
      const isRoot = path.length === 1 && row === 0;
      return refuse(isRoot ? 'the root comes twice' : 'the item around it doesn\'t come before it');
    }
    if (row !== parent.children.length) {
      refuse(row < parent.children.length ? `the item ${path.join('.')} comes twice`
        : `the item ${path.join('.')} comes where the row ${parent.children.length} is next`);
    }
    return parent;
  }

  /** Items in joined data say where their bytes are in the image, and no others do */
  private checkRanges({ space }: Item, ranges: readonly Range[] | undefined): void {
    if ((space?.isJoined === true) !== (ranges !== undefined)) {
      refuse(ranges === undefined ? 'the field "image_ranges" is missing'
        : 'only items in joined data have "image_ranges"');
    }
    const [first, second] = ranges ?? [];
    if (ranges?.some((range) => !isWithin(range, this.image.size)) === true) {
      refuse('"image_ranges" reach beyond the image');
    }
    if (first !== undefined && second !== undefined && (second.at <= first.at || second.at < first.at + first.size)) {
      refuse('"image_ranges" overlap or are not in the order of the image');
    }
  }

  private addInner(item: Item, inner: Range): void {
    if (item.isJoined) {
      if (item.space !== undefined) {
        refuse('an item with "inner" and without "packing" can\'t lie in another "inner"');
      }
      this.joined.push(item);
    }
    if (inner.at !== this.innerEnd) {
      refuse(`its "inner" begins at ${inner.at}, but the data before it ends at ${this.innerEnd}`);
    }
    this.innerEnd = sum(inner.at, inner.size);
    if (this.innerEnd > LARGEST_FILE) {
      refuse(`its "inner" ends beyond ${LARGEST_FILE} bytes`);
    }
    const key = keyOf(item.space, { at: item.offset, size: item.size });
    if (this.spaces.has(key)) {
      refuse('another item with an "inner" has the same place');
    }
    this.spaces.set(key, item);
  }

  private addRest(item: Item, continues: Pointer): void {
    if (item.header !== 0 || item.size !== item.body || item.alignment !== 0) {
      refuse('an item with "continues" can\'t have a header, tail or alignment');
    }
    if (item.inner !== undefined || item.packing !== undefined) {
      refuse('an item with "continues" can\'t have "inner" or "packing"');
    }
    if (item.space !== undefined) {
      refuse('an item with "continues" can\'t lie in an "inner"');
    }
    this.rests.push({ item, continues });
  }

  /** Puts the rest of an item to it. The rest can come first, so this has to wait for the end of the tree */
  private join(rest: Item, continues: Pointer): void {
    const item = this.find(continues) ?? refuse('no item fits its "continues"');
    if (!item.isJoined) {
      refuse('it continues an item that has no "inner", or has "packing"');
    }
    if (item.type !== rest.type) {
      refuse(`it continues an item of the type ${show(item.type)}, but its own is ${show(rest.type)}`);
    }
    if (rest.children.length > 0) {
      refuse('an item with "continues" can\'t have items in it');
    }
    if (item.rest !== undefined) {
      refuse(`it continues the same item as that of line ${item.rest.line}`);
    }
    if (item.inner?.size !== sum(item.size, rest.body)) {
      refuse(`the "inner" of the item of line ${item.line} hasn't the size of the item and its rest`);
    }
    item.rest = rest;
  }
}

/** Checks that an item lies in the one around it, behind the one before it */
function checkRoom(item: Item, parent: Item): void {
  const from = parent.inner?.at ?? parent.at + parent.header; // The parent was checked, so its sums are small
  const to = from + (parent.inner?.size ?? parent.body);
  const end = sum(sum(item.at, item.size), item.alignment);
  if (item.at < from || end > to) {
    refuse(`it lies from ${item.at} to ${end}, and the items in the one around it from ${from} to ${to}`);
  }
  const before = parent.children.at(-1);
  if (before !== undefined && (item.at <= before.at || item.at < before.at + before.size + before.alignment)) {
    refuse('it begins before the end of the item before it');
  }
}
