// SPDX-License-Identifier: BSD-2-Clause
// Random trees. The same seed always gives the same one.
import { GUID, IMAGE, item, OTHER_GUID, range } from './helpers.ts';
import type { Fields } from './helpers.ts';
import type { Range } from '../src/index.ts';

/** A number from 0 on, below this limit */
export type Dice = (limit: number) => number;

export function dice(seed: number): Dice {
  let state = seed;
  return (limit) => {
    state = (Math.imul(state, 1_664_525) + 1_013_904_223) >>> 0;
    return Math.floor((state / 2 ** 32) * limit);
  };
}

interface Node {
  readonly path: string;
  readonly type: string;
  readonly offset: number;
  readonly sizes: readonly [header: number, body: number, tail: number];
  readonly more: Fields;
  readonly space: Node | undefined;
  readonly innerSize: number | undefined;
  readonly children: Node[];
}

/** A type with the fields that it needs */
type Kind = readonly [type: string, more: Fields];

const TYPES: readonly Kind[] = [
  ['padding', { subtype: 'zero' }], ['free-space', {}], ['volume', { subtype: 'ffs2' }],
  ['volume', { subtype: 'ffs2', guid: GUID }],
  ['file', { subtype: 'raw', number: 1, guid: GUID }], ['file', { subtype: 'raw', number: 1, guid: OTHER_GUID }],
  ['section', { subtype: 'raw', number: 25 }], ['section', { subtype: 'freeform-guid', number: 24, guid: GUID }],
  ['region', { subtype: 'bios' }], ['amd-microcode', { microcode: '0xa210' }],
];

const sizeOf = ({ sizes }: Node): number => sizes[0] + sizes[1] + sizes[2];

const placeOf = (node: Node | undefined): Range[] =>
  (node === undefined ? [] : [...placeOf(node.space), range(node.offset, sizeOf(node))]);

/**
 * Puts items of these types into the space from "from" to "to", many of them empty or beside each other. "Used" are the
 * places with the types and the "inner" that are there already, as nothing can be there twice.
 */
function fill(
  parent: Node, from: number, to: number, depth: number, types: readonly Kind[], roll: Dice, used: Set<string>,
): void {
  let at = from + (roll(3) === 0 ? roll(4) : 0);
  let last = -1;
  while (at <= to && parent.children.length < 5 && roll(8) > 0) {
    if (at <= last) {
      at = last + 1;
      continue;
    }
    const size = roll(4) === 0 ? 0 : roll(2) === 0 ? to - at : roll(to - at + 1);
    const header = roll(3) === 0 ? roll(Math.min(size, 4) + 1) : 0;
    const tail = roll(4) === 0 ? roll(Math.min(size - header, 3) + 1) : 0;
    const space = parent.innerSize === undefined ? parent.space : parent;
    const place = JSON.stringify([...placeOf(space), range(at, size)]);
    const first = roll(types.length);
    const [type, more] = [...types.slice(first), ...types].find(([name]) => !used.has(place + name)) ?? ['', {}];
    if (type === '') {
      return;
    }
    used.add(place + type);
    const innerSize = depth > 0 && roll(4) === 0 && !used.has(place) ? roll(60) : undefined;
    if (innerSize !== undefined) {
      used.add(place);
    }
    const node: Node = {
      path: `${parent.path}.${parent.children.length}`, type, offset: at, sizes: [header, size - header - tail, tail],
      more: innerSize === undefined ? more : { ...more, packing: 'lzma' }, innerSize, children: [], space,
    };
    parent.children.push(node);
    if (depth > 0 && innerSize !== undefined) {
      fill(node, 0, innerSize, depth - 1, types, roll, used);
    } else if (depth > 0) {
      fill(node, at + header, at + size - tail, depth - 1, types, roll, used);
    }
    last = at;
    at += size + (roll(3) === 0 ? roll(5) : 0);
  }
}

/** The lines of a random tree, either down into each item first or one level after the other */
export function randomTree(seed: number, isByLevels: boolean, moreTypes: readonly Kind[] = []): Fields[] {
  const root: Node = {
    path: '0', type: 'image', offset: 0, sizes: [0, IMAGE.size, 0], more: { subtype: 'uefi' }, space: undefined,
    innerSize: undefined, children: [],
  };
  fill(root, 0, 100, 6, [...TYPES, ...moreTypes], dice(seed), new Set());
  const nodes = [root];
  if (isByLevels) {
    for (const node of nodes) {
      nodes.push(...node.children);
    }
  } else {
    for (let at = 0; at < nodes.length; at++) {
      nodes.splice(at + 1, 0, ...(nodes[at]?.children ?? []));
    }
  }
  const inner = new Map<Node | undefined, number>([[undefined, 0]]);
  let end = IMAGE.size;
  return nodes.map((node) => {
    const more: Fields = { ...node.more, spaces: placeOf(node.space), from: node.offset };
    if (node.innerSize !== undefined) {
      inner.set(node, end);
      more['inner'] = range(end, node.innerSize);
      end += node.innerSize;
    }
    return item(node.path, node.type, (inner.get(node.space) ?? 0) + node.offset, node.sizes, more);
  });
}
