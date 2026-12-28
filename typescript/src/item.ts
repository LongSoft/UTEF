// SPDX-License-Identifier: BSD-2-Clause
import type { ItemLine } from './lines.ts';
import { PACKINGS, SUBTYPES, TYPES_WITH_GUID, TYPES_WITH_MICROCODE, TYPES_WITH_NUMBER } from './names.ts';
import type { ItemType, Range } from './objects.ts';
import { refuse } from './refusal.ts';

const subtypes = new Map<ItemType, ReadonlySet<string>>(SUBTYPES.map(([type, names]) => [type, new Set(names)]));
const packings: ReadonlySet<string> = new Set(PACKINGS);
const withNumber: ReadonlySet<ItemType> = new Set(TYPES_WITH_NUMBER);
const withGuid: ReadonlySet<ItemType> = new Set(TYPES_WITH_GUID);
const withMicrocode: ReadonlySet<ItemType> = new Set(TYPES_WITH_MICROCODE);

/** An item of a tree */
export class Item {
  /** The number of its line in the stream. The line "start" is 1 */
  readonly line: number;
  /** The item around it. Only the root has none */
  readonly parent: Item | undefined;
  readonly row: number;
  /** The items in it, in the order of their rows and offsets */
  readonly children: Item[] = [];
  readonly type: ItemType;
  /** "unknown" also stands for a name that this version doesn't know */
  readonly subtype: string | undefined;
  readonly number: number | undefined;
  readonly guid: string | undefined;
  readonly microcode: string | undefined;
  /** Where its bytes begin in the data file */
  readonly at: number;
  readonly header: number;
  readonly body: number;
  /** The size of its header, body and tail */
  readonly size: number;
  readonly alignment: number;
  /** Where the items in it lie in the data file, if that isn't its body */
  readonly inner: Range | undefined;
  /** How its body is packed, or "unknown" */
  readonly packing: string | undefined;
  /** The nearest item above it that has an "inner", in which this one lies then. Without one it lies in the image */
  readonly space: Item | undefined;
  /** Where it begins in that "inner" or in the image */
  readonly offset: number;
  /** For an item whose data goes on elsewhere: the item with the rest */
  rest: Item | undefined;
  private pathText: string | undefined;

  constructor(read: ItemLine, line: number, parent: Item | undefined, size: number) {
    this.line = line;
    this.parent = parent;
    this.row = parent === undefined ? 0 : parent.children.length;
    this.type = read.type;
    this.subtype = subtypeOf(read);
    this.number = read.number;
    this.guid = read.guid;
    this.microcode = read.microcode;
    this.at = read.at;
    this.header = read.header;
    this.body = read.body;
    this.size = size;
    this.alignment = read.alignment ?? 0;
    this.inner = read.inner;
    this.packing = read.packing === undefined || packings.has(read.packing) ? read.packing : 'unknown';
    this.space = parent?.inner === undefined ? parent?.space : parent;
    this.offset = read.at - (this.space?.inner?.at ?? 0);
  }

  /** Whether its data goes on at another place of the image. Its "inner" then holds all of it in one piece */
  get isJoined(): boolean {
    return this.inner !== undefined && this.packing === undefined;
  }

  /** The rows that lead to it */
  get path(): string {
    if (this.pathText === undefined) {
      const rows = [];
      for (let one: Item | undefined = this; one !== undefined; one = one.parent) {
        rows.push(one.row);
      }
      this.pathText = rows.reverse().join('.');
    }
    return this.pathText;
  }

  /** Where it lies: in the image, then in the "inner" of one item after the other */
  get place(): Range[] {
    const ranges = [];
    for (let one: Item | undefined = this; one !== undefined; one = one.space) {
      ranges.push({ at: one.offset, size: one.size });
    }
    return ranges.reverse();
  }

  /** Whether this is its place */
  isAt(place: readonly Range[]): boolean {
    let one: Item | undefined = this;
    for (let at = place.length - 1; at >= 0; at--) {
      const range = place[at];
      if (one === undefined || range?.at !== one.offset || range.size !== one.size) {
        return false;
      }
      one = one.space;
    }
    return one === undefined;
  }
}

function subtypeOf({ type, subtype }: ItemLine): string | undefined {
  const known = subtypes.get(type);
  if ((known === undefined) !== (subtype === undefined)) {
    refuse(known === undefined ? `an item of the type "${type}" has no subtype` : 'the field "subtype" is missing');
  }
  return subtype === undefined || known?.has(subtype) === true ? subtype : 'unknown';
}

/** Checks the fields that an item can only have, or has to have, because of its type or of another field */
export function checkFields(read: ItemLine): void {
  const { type } = read;
  const checkField = (name: 'number' | 'microcode', types: ReadonlySet<ItemType>): void => {
    if (types.has(type) !== (read[name] !== undefined)) {
      refuse(types.has(type) ? `the field "${name}" is missing` : `an item of the type "${type}" has no "${name}"`);
    }
  };
  checkField('number', withNumber);
  checkField('microcode', withMicrocode);
  if (read.guid !== undefined && !withGuid.has(type)) {
    refuse(`an item of the type "${type}" has no GUID`);
  }
  if (read.guid !== undefined && read.name !== undefined) {
    refuse('an item with a GUID has no name');
  }
}
