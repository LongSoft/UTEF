// SPDX-License-Identifier: BSD-2-Clause
import { Known } from './known.ts';
import type { ItemLine } from './lines.ts';
import { FIRST_TYPES, FIRST_TYPES_WITH_SUBTYPE, PACKINGS, SUBTYPES, TYPES } from './names.ts';
import type { Range } from './objects.ts';
import { refuse } from './refusal.ts';

/** The types that this reader knows */
export const types = new Known(TYPES);
const subtypes = new Map<string, Known>(SUBTYPES.map(([type, names]) => [type, new Known(names)]));
const packings = new Known(PACKINGS);

const firstTypes = new Known(FIRST_TYPES);
const withSubtype = new Known(FIRST_TYPES_WITH_SUBTYPE);
// These belong to the first types, so they never change either. What a type is stands in other lists, which grow
const withNumber = new Known(['file', 'section']);
const withGuid = new Known(['file', 'section', 'volume']);
const withMicrocode = new Known(['intel-microcode', 'amd-microcode']);

/** An item of a tree */
export class Item {
  /** The number of its line in the stream. The line "start" is 1 */
  readonly line: number;
  /** The item around it. Only the root has none */
  readonly parent: Item | undefined;
  readonly row: number;
  /** The items in it, in the order of their rows and offsets */
  readonly children: Item[] = [];
  /** This and the two names below are as the stream has them, also if this reader doesn't know them */
  readonly type: string;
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
  /** How its body is packed */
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
    this.subtype = read.subtype;
    this.number = read.number;
    this.guid = read.guid;
    this.microcode = read.microcode;
    this.at = read.at;
    this.header = read.header;
    this.body = read.body;
    this.size = size;
    this.alignment = read.alignment ?? 0;
    this.inner = read.inner;
    this.packing = read.packing;
    this.space = parent?.inner === undefined ? parent?.space : parent;
    this.offset = read.at - (this.space?.inner?.at ?? 0);
  }

  /** Whether its data goes on at another place of the image. Its "inner" then holds all of it in one piece */
  get isJoined(): boolean {
    return this.inner !== undefined && this.packing === undefined;
  }

  /** Which of its names this reader doesn't know, so that nobody here can tell what they mean */
  get unknownNames(): ('type' | 'subtype' | 'packing')[] {
    const { type, subtype, packing } = this;
    const known = types.find(type);
    const isKnown = {
      type: known !== undefined,
      subtype: subtype === undefined || (known !== undefined && subtypes.get(known)?.has(subtype) === true),
      packing: packing === undefined || packings.has(packing),
    };
    return (['type', 'subtype', 'packing'] as const).filter((name) => !isKnown[name]);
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

/** Checks the fields that an item can only have, or has to have, because of its type or of another field */
export function checkFields(read: ItemLine): void {
  if (firstTypes.has(read.type)) {
    checkFirstType(read);
  }
  if (read.guid !== undefined && read.name !== undefined) {
    refuse('an item with a GUID has no name');
  }
}

/** Only for the first types, as readers that know more or fewer types have to say the same about a tree */
function checkFirstType(read: ItemLine): void {
  const { type } = read;
  const checkField = (name: 'number' | 'microcode', having: Known): void => {
    if (having.has(type) !== (read[name] !== undefined)) {
      refuse(having.has(type) ? `the field "${name}" is missing` : `an item of the type "${type}" has no "${name}"`);
    }
  };
  checkField('number', withNumber);
  checkField('microcode', withMicrocode);
  if (read.guid !== undefined && !withGuid.has(type)) {
    refuse(`an item of the type "${type}" has no GUID`);
  }
  if (read.subtype === undefined && withSubtype.has(type)) {
    refuse('the field "subtype" is missing');
  }
}
