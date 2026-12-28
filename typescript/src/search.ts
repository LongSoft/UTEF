// SPDX-License-Identifier: BSD-2-Clause
// Finds the items that other streams point to
import { types } from './item.ts';
import type { Item } from './item.ts';
import { Known } from './known.ts';
import { FILES, MICROCODES, REGIONS, SECTIONS, VOLUMES } from './names.ts';
import type { Pointer, Range } from './objects.ts';
import { refuse, show } from './refusal.ts';
import type { Tree } from './tree.ts';

const files = new Known(FILES);
export const sections = new Known(SECTIONS);
const volumes = new Known(VOLUMES);
const microcodes = new Known(MICROCODES);
const regions = new Known(REGIONS);

/** The index of the last item that begins at this offset or before it, or -1 */
function lastBefore(items: readonly Item[], offset: number): number {
  let from = 0;
  let to = items.length;
  while (from < to) {
    const middle = (from + to) >>> 1;
    if ((items[middle]?.offset ?? 0) <= offset) {
      from = middle + 1;
    } else {
      to = middle;
    }
  }
  return from - 1;
}

/**
 * The smallest item among these and those in them that has the range in it, and the last one if several are as small.
 * All lie in the same space. An item that has the range lies in items that have it too, so the way down is enough.
 */
function smallestOf(items: readonly Item[], range: Range, before?: Item): Item | undefined {
  let best = before;
  const last = lastBefore(items, range.at);
  // An empty range where one item ends and the next one begins lies in both. No third one can have it
  for (const item of [items[last - 1], items[last]]) {
    if (item !== undefined && range.at + range.size <= item.offset + item.size) {
      if (best === undefined || item.size <= best.size) {
        best = item;
      }
      if (item.inner === undefined) {
        best = smallestOf(item.children, range, best);
      }
    }
  }
  return best;
}

// The names of the groups of items that a change can mean without a place
export const fileGroup = (guid: string): string => `file ${guid}`;
export const sectionGroup = (guid: string, number: number): string => `section ${guid} ${number}`;
export const volumeGroup = (guid: string): string => `volume ${guid}`;
export const regionGroup = (name: string): string => `region ${name}`;
export const microcodeGroup = (id: string): string => `microcode ${id}`;

const FREEFORM_SECTION = 24;

/** The long form of the short CPU ID that an AMD update has */
export function longId(id: string): string {
  const short = BigInt(id);
  return `0x${(((short >> 8n) << 16n) | 0xf00n | (short & 0xffn)).toString(16)}`;
}

/** The groups that an item is in. "File" is the nearest file above it */
function groupsOf(item: Item, file: Item | undefined): Set<string> {
  const groups = new Set<string>();
  if (files.has(item.type) && item.guid !== undefined) {
    groups.add(fileGroup(item.guid));
  }
  if (sections.has(item.type) && item.number !== undefined) {
    if (file?.guid !== undefined) {
      groups.add(sectionGroup(file.guid, item.number));
    }
    if (item.guid !== undefined && item.number === FREEFORM_SECTION) {
      groups.add(sectionGroup(item.guid, item.number));
    }
  }
  if (volumes.has(item.type) && item.guid !== undefined) {
    groups.add(volumeGroup(item.guid));
  }
  if (item.type === 'region' && item.subtype !== undefined && regions.has(item.subtype)) {
    groups.add(regionGroup(item.subtype));
  }
  if (microcodes.has(item.type) && item.microcode !== undefined) {
    groups.add(microcodeGroup(item.microcode));
    if (item.type === 'amd-microcode') {
      groups.add(microcodeGroup(longId(item.microcode)));
    }
  }
  return groups;
}

/** An item on the way down through the tree */
interface Open {
  readonly item: Item;
  /** The nearest file, which can be the item itself */
  readonly file: Item | undefined;
  /** An item of an unknown type, which can be the item itself, if there is no file between it and what comes below */
  readonly unknown: Item | undefined;
  /** The row of the next item in it */
  next: number;
}

export class Search {
  readonly tree: Tree;
  private readonly root: Item;
  private readonly atPoints = new Map<string, Item | undefined>();
  private readonly pathsOf = new WeakMap<readonly Item[], readonly string[]>();
  private groups: Map<string, Item[]> | undefined;
  /** An item that could be a file, section, volume or microcode update without anybody here knowing it */
  private doubtful: Item | undefined;

  /** The tree has to be complete */
  constructor(tree: Tree, root: Item) {
    this.tree = tree;
    this.root = root;
  }

  /** The item that a report means: the one that fits, or the smallest one that has the place in it */
  nearest(pointer: Pointer): Item {
    const { place } = pointer;
    const { space, count } = this.tree.spaceOf(place);
    const range = place[count] ?? { at: 0, size: 0 };
    // The search begins where the way through the tree ends. If that "inner" has no item there, the range before does.
    // It is that of the item with the "inner", so there never is a third search
    return this.tree.find(pointer) ?? this.smallest(space, range)
      ?? (space && this.smallest(space.space, { at: space.offset, size: space.size })) ?? this.root;
  }

  private smallest(space: Item | undefined, range: Range): Item | undefined {
    const items = space === undefined ? [this.root] : space.children;
    if (range.size > 0) {
      return smallestOf(items, range);
    }
    // An empty range can lie in many items, so a stream that asks for the same one again and again gets no new search
    const key = `${space?.line ?? 0}/${range.at}`;
    if (!this.atPoints.has(key)) {
      this.atPoints.set(key, smallestOf(items, range));
    }
    return this.atPoints.get(key);
  }

  /** The items of a group, in the order of their paths. Refuses if an item could be in it without anybody knowing */
  group(name: string): readonly Item[] {
    this.groups ??= this.sort();
    if (this.doubtful !== undefined) {
      const { path, type } = this.doubtful;
      refuse(`nobody can tell what is meant, as the item ${path} of the tree has the unknown type ${show(type)}`);
    }
    return this.groups.get(name) ?? [];
  }

  /** The paths of these items. Many changes can mean all items of the same group, so there is one list for them */
  paths(items: readonly Item[]): readonly string[] {
    const paths = this.pathsOf.get(items) ?? items.map((item) => item.path);
    this.pathsOf.set(items, paths);
    return paths;
  }

  /**
   * Puts all items into their groups, and looks for one that is doubtful. It goes through them without calling itself,
   * in the order of their paths.
   */
  private sort(): Map<string, Item[]> {
    const groups = new Map<string, Item[]>();
    const open: Open[] = [];
    const enter = (item: Item, { file, unknown }: Partial<Open>): void => {
      const isUnknown = !types.has(item.type);
      if (isUnknown && (item.number ?? item.guid ?? item.microcode) !== undefined) {
        this.doubtful ??= item;
      } else if (sections.has(item.type)) {
        this.doubtful ??= unknown; // The section could belong to it, and not to the file around it
      }
      for (const name of groupsOf(item, file)) {
        const group = groups.get(name);
        if (group === undefined) {
          groups.set(name, [item]);
        } else {
          group.push(item);
        }
      }
      if (files.has(item.type)) {
        open.push({ item, file: item, unknown: undefined, next: 0 });
      } else {
        open.push({ item, file, unknown: isUnknown ? item : unknown, next: 0 });
      }
    };
    enter(this.root, {});
    for (let last = open.at(-1); last !== undefined; last = open.at(-1)) {
      const child = last.item.children[last.next++];
      if (child === undefined) {
        open.pop();
      } else {
        enter(child, last);
      }
    }
    return groups;
  }
}

/** The items of a group that a "which" takes. Without one it has to be a single item */
export function choose(items: readonly Item[], which: string | undefined): readonly Item[] {
  if (items.length === 0) {
    refuse('no item fits');
  }
  if (which === 'all') {
    return items;
  }
  const [one = 1, of = 1] = which?.split('/').map(Number) ?? [];
  const item = items[one - 1];
  return item === undefined || items.length !== of
    ? refuse(`${items.length} items fit, and not ${of}`) : [item];
}
