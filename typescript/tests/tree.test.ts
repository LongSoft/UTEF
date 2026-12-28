// SPDX-License-Identifier: BSD-2-Clause
// Items and their places, with trees that lie only on paper: they name no data file, so no bytes are needed
import assert from 'node:assert/strict';
import { test } from 'node:test';
import type { Tree } from '../src/index.ts';
import {
  accept, changed, DONE, GUID, IMAGE, item, lines, message, OTHER_GUID, range, refused, root, start,
} from './helpers.ts';
import type { Fields } from './helpers.ts';

const stream = (...items: readonly Fields[]): string => lines(start('tree'), ...items, DONE);
const zero = { subtype: 'zero' };
const padding = (path: string, at: number, sizes: readonly number[], more: Fields = {}): Fields =>
  item(path, 'padding', at, sizes, { ...zero, ...more });
const raw = { subtype: 'raw', number: 1 };

async function treeOf(...items: readonly Fields[]): Promise<Tree> {
  const { tree } = await accept(stream(...items));
  assert.ok(tree !== undefined);
  return tree;
}

/** The items without the one of this path, or with it changed */
const alter = (items: readonly Fields[], path: string, changes?: Fields): Fields[] =>
  items.flatMap((one) => (one['path'] !== path ? [one] : changes === undefined ? [] : [changed(one, changes)]));

test('the root is the whole image', async () => {
  await treeOf(root());
  await treeOf(root({ header: 16, body: 4000, tail: 80 }));
  await treeOf(item('0', 'capsule', 0, [16, 4080], { subtype: 'uefi' }));
  const bad: readonly (readonly [Fields, RegExp])[] = [
    [{ body: 4095 }, /the root has 4095 bytes/], [{ body: 4097 }, /the root has 4097/], [{ path: '1' }, /not the root/],
    [{ path: '0.0' }, /not the root/], [{ at: 1, body: 4095 }, /begin at 0/],
    [{ place: [range(0, 4095)] }, /its place/],
    [{ place: [range(0, 4096), range(0, 4096)] }, /its place/], [{ place: [] }, /can't be empty/],
    [{ packing: 'lzma' }, /can't have/], [{ inner: range(4096, 1) }, /can't have/], [{ alignment: 1 }, /can't have/],
    [{ tail: 0 }, /not from 1/], [{ image_ranges: [range(0, 1)] }, /only items in joined data/],
    [{ continues: { place: [range(0, 1)], type: 'image' } }, /can't have/], [{ body: 2 ** 53 - 1, header: 1 }, /2\^53/],
    [{ type: 'rom' }, /not known/], [{ type: undefined }, /"type" is missing/],
    [{ subtype: undefined }, /"subtype" is missing/],
  ];
  for (const [changes, reason] of bad) {
    await refused(stream(changed(root(), changes)), reason);
  }
  await refused(stream(), /has no items/);
  await refused(stream(message()), /has no items/);
  await refused(stream(root(), root()), /the root comes twice/);
  await refused(lines(changed(start('tree'), { image: undefined }), root(), DONE), /names no image/);
});

test('fields that depend on the type', async () => {
  const guid = GUID;
  const good: readonly Fields[] = [
    item('0.0', 'file', 0, [0, 1], { ...raw, guid }),
    item('0.0', 'section', 0, [0, 1], { ...raw, name: 'a', number: 255 }),
    item('0.0', 'volume', 0, [0, 1], { subtype: 'ffs2', guid }), item('0.0', 'free-space', 0, [0, 1]),
    item('0.0', 'amd-microcode', 0, [0, 1], { microcode: '0xa210' }),
    padding('0.0', 0, [0, 1], { address: '0xfff00000' }),
    padding('0.0', 0, [0, 1], { coverage: { amount: 'full', by: 'hash', result: 'valid', more: 1 }, info: 'a\nb' }),
  ];
  for (const one of good) {
    await treeOf(root(), one);
  }
  const bad: readonly (readonly [Fields, RegExp])[] = [
    [item('0.0', 'file', 0, [0, 1], { subtype: 'raw' }), /"number" is missing/],
    [item('0.0', 'section', 0, [0, 1], { ...raw, number: 256 }), /not from 0 to 255/],
    [item('0.0', 'volume', 0, [0, 1], { subtype: 'ffs2', number: 1 }), /has no "number"/],
    [item('0.0', 'free-space', 0, [0, 1], zero), /has no subtype/],
    [item('0.0', 'region', 0, [0, 1], { subtype: 'bios', guid }), /has no GUID/],
    [item('0.0', 'file', 0, [0, 1], { ...raw, guid, name: 'a' }), /has no name/],
    [item('0.0', 'amd-microcode', 0, [0, 1]), /"microcode" is missing/],
    [padding('0.0', 0, [0, 1], { microcode: '0x1' }), /has no "microcode"/],
    [padding('0.0', 0, [0, 1], { subtype: 'Zero' }), /no fixed name/],
    [padding('0.0', 0, [0, 1], { packing: '' }), /no fixed/],
    [padding('0.0', 0, [0, 1], { coverage: { amount: 'full', by: 'hash' } }), /"result" is missing/],
    [padding('0.0', 0, [0, 1], { coverage: { amount: 'all', by: 'hash', result: 'valid' } }), /amount: "all"/],
    [padding('0.0', 0, [0, 1], { alignment: 0 }), /not from 1/],
    [padding('0.0', 0, [0, 1], { module: 1 }), /can't be here/],
    [padding('0.0', 0, [0, 1], { header: undefined }), /"header" is missing/],
    [padding('0.0', 0, [0, 1], { name: null }), /string/],
  ];
  for (const [one, reason] of bad) {
    await refused(stream(root(), one), reason);
  }
  const { items } = await treeOf(root(), padding('0.0', 0, [0, 1], { subtype: 'later', packing: 'later' }));
  assert.deepEqual([items[1]?.subtype, items[1]?.packing], ['unknown', 'unknown']);
});

test('items come in the order of their rows, behind the one around them', async () => {
  const [a, b, c] = [padding('0.0', 0, [0, 10]), padding('0.1', 10, [0, 10]), padding('0.0.0', 0, [0, 5])];
  // The lines can go down first or along the level first
  assert.deepEqual((await treeOf(root(), a, c, b)).items.map(({ path }) => path), ['0', '0.0', '0.0.0', '0.1']);
  assert.deepEqual((await treeOf(root(), a, b, c)).items.map(({ path }) => path), ['0', '0.0', '0.1', '0.0.0']);
  await refused(stream(root(), b, a), /where the row 0 is next/);
  await refused(stream(root(), c, a), /doesn't come before it/);
  await refused(stream(root(), a, a), /comes twice/);
  await refused(stream(root(), a, padding('0.2', 10, [0, 10])), /where the row 1 is next/);
  await refused(stream(root(), padding('1.0', 0, [0, 1])), /doesn't come before it/);
  await refused(stream(root(), padding('1', 0, [0, 1])), /doesn't come before it/);
  await refused(stream(root(), padding(`0.${2 ** 53 - 1}`, 0, [0, 1])), /is next/);
});

test('items lie in the body of the one around them, in the order of their offsets', async () => {
  const parent = padding('0.0', 100, [10, 80, 10]);
  const inside = (at: number, sizes: readonly number[], more: Fields = {}): Fields => padding('0.0.0', at, sizes, more);
  for (const one of [
    inside(110, [0, 80]), inside(110, [0, 0]), inside(190, [0, 0]), inside(150, [1, 2, 3]),
    inside(110, [0, 70], { alignment: 10 }),
  ]) {
    await treeOf(root(), parent, one);
  }
  for (const one of [
    inside(109, [0, 1]), inside(100, [0, 100]), inside(190, [0, 1]), inside(110, [0, 81]), inside(191, [0, 0]),
    inside(110, [0, 71], { alignment: 10 }), inside(0, [0, 10]), inside(150, [0, 2 ** 53 - 1]),
  ]) {
    await refused(stream(root(), parent, one), /it lies from|2\^53/);
  }
  const next = (at: number, size: number): Fields => padding('0.1', at, [0, size]);
  await treeOf(root(), parent, next(200, 1));
  await treeOf(root(), parent, next(300, 1)); // A gap
  await treeOf(root(), padding('0.0', 0, [0, 0]), next(1, 1));
  const reason = /before the end of the item before/;
  for (const one of [next(199, 1), next(100, 1), next(0, 10)]) {
    await refused(stream(root(), parent, one), reason);
  }
  await refused(stream(root(), padding('0.0', 0, [0, 0]), next(0, 1)), reason);
  await refused(stream(root(), padding('0.0', 0, [0, 9], { alignment: 2 }), next(10, 1)), reason);
});

test('no two items have the same place and type', async () => {
  const outer = item('0.0', 'volume', 0, [0, 10], { subtype: 'ffs2' });
  await treeOf(root(), outer, padding('0.0.0', 0, [0, 10]));
  await refused(stream(root(), outer, { ...outer, path: '0.0.0' }), /has the same place/);
  // Two empty items at one offset, where one item ends and the next one begins
  const ending = [padding('0.0', 0, [0, 10]), padding('0.0.0', 10, [0, 0])];
  const next = padding('0.1', 10, [0, 10]);
  await treeOf(root(), ...ending, next, item('0.1.0', 'free-space', 10, [0, 0]));
  await refused(stream(root(), ...ending, next, padding('0.1.0', 10, [0, 0])), /has the same place/);
});

/** A section that is unpacked to 1000 bytes, with one in it that is unpacked again */
const packed = [
  root(),
  item('0.0', 'section', 100, [4, 96], { ...raw, packing: 'lzma', inner: range(4096, 1000) }),
  item('0.0.0', 'section', 4106, [10, 50], {
    ...raw, packing: 'zlib', inner: range(5096, 300), spaces: [range(100, 100)], from: 10,
  }),
  padding('0.0.0.0', 5096, [0, 300], { spaces: [range(100, 100), range(10, 60)], from: 0 }),
  padding('0.0.1', 4200, [0, 896], { spaces: [range(100, 100)], from: 104 }),
];

test('places go from the image through each inner', async () => {
  const { items } = await treeOf(...packed);
  assert.deepEqual(items.map(({ place }) => place.map(({ at, size }) => `${at}+${size}`).join(' ')),
    ['0+4096', '100+100', '100+100 10+60', '100+100 10+60 0+300', '100+100 104+896']);
  const bad: readonly (readonly [path: string, changes: Fields | undefined, reason: RegExp])[] = [
    ['0.0.0.0', { place: [range(100, 100), range(0, 300)] }, /its place/],
    ['0.0.0.0', { place: [range(0, 300)] }, /its place/],
    ['0.0.0.0', { place: [range(100, 100), range(10, 61), range(0, 300)] }, /its place/],
    ['0.0.0.0', { place: [range(100, 100), range(10, 60), range(0, 300), range(0, 300)] }, /its place/],
    ['0.0.0.0', { at: 5095 }, /it lies from/], ['0.0.0.0', { body: 301 }, /it lies from/],
    ['0.0.0', { inner: range(5097, 300) }, /its "inner" begins/],
    ['0.0.0', { inner: range(5095, 300) }, /its "inner" begins/],
    ['0.0.0', { inner: undefined }, /it lies from 5096/], ['0.0', { inner: range(4095, 1000) }, /its "inner" begins/],
    ['0.0', { inner: range(4096, 1001) }, /its "inner" begins/], ['0.0', { inner: range(4096, 2 ** 53 - 1) }, /2\^53/],
    ['0.0', { inner: range(4096, 2 ** 32) }, /ends beyond/], ['0.0', { inner: { at: 4096 } }, /"size" is missing/],
    ['0.0.0', { packing: undefined }, /can't lie in another "inner"/],
    ['0.0.0', { image_ranges: [range(0, 1)] }, /only items in/],
    ['0.0', { packing: undefined }, /"image_ranges" is missing/],
  ];
  for (const [path, changes, reason] of bad) {
    await refused(stream(...alter(packed, path, changes)), reason);
  }
  await refused(stream(...packed.slice(0, 2), ...packed.slice(4), ...packed.slice(2, 4)), /where the row 0 is next/);
  // The last inner may end at 4 GiB
  const largest = range(4096, 2 ** 32 - 4096);
  await treeOf(root(), item('0.0', 'section', 0, [0, 1], { ...raw, packing: 'xz', inner: largest }));
});

test('the data of each inner lies in the order of the lines', async () => {
  const one = (row: number, at: number): Fields =>
    item(`0.${row}`, 'section', row * 100, [4, 96], { ...raw, packing: 'lzma', inner: range(at, 50) });
  const nested = (at: number): Fields => item('0.0.0', 'section', 4096, [0, 50], {
    ...raw, packing: 'lzma', inner: range(at, 10), spaces: [range(0, 100)], from: 0,
  });
  await treeOf(root(), one(0, 4096), one(1, 4146), nested(4196));
  await treeOf(root(), one(0, 4096), nested(4146), one(1, 4156));
  await refused(stream(root(), one(0, 4096), nested(4196), one(1, 4146)), /its "inner" begins at 4196/);
});

test('two items with an inner can\'t have the same place', async () => {
  const inside = item('0.0.0', 'section', 0, [0, 100], { ...raw, packing: 'chunks', inner: range(4096, 10) });
  await treeOf(root(), padding('0.0', 0, [0, 100]), inside); // One of them can
  // What lies in an item with an "inner" has a longer place, so it takes two empty items at one offset to break this
  const empty = (path: string, type: string, at: number): Fields =>
    item(path, type, 10, [0, 0], { ...(type === 'padding' ? zero : raw), packing: 'xz', inner: range(at, 5) });
  const around = [padding('0.0', 0, [0, 10]), padding('0.1', 10, [0, 10])];
  await refused(stream(root(), ...around, empty('0.0.0', 'section', 4096), empty('0.1.0', 'padding', 4101)),
    /another item with an "inner" has the same place/);
});

test('packed data that wasn\'t unpacked can have items in its body', async () => {
  await treeOf(root(), padding('0.0', 0, [4, 96], { packing: 'huffman' }), padding('0.0.0', 4, [0, 96]));
});

test('at most 32 ranges and 128 rows', async () => {
  const chain = (depth: number): Fields[] => {
    const all = [root()];
    const spaces = [];
    for (let level = 0; level < depth; level++) {
      const at = level === 0 ? 0 : 4096 + 10 * (level - 1);
      all.push(item(`0${'.0'.repeat(level + 1)}`, 'section', at, [0, 10], {
        ...raw, packing: 'lzma', inner: range(4096 + 10 * level, 10), spaces: [...spaces], from: 0,
      }));
      spaces.push(range(0, 10));
    }
    return all;
  };
  assert.equal((await treeOf(...chain(32))).items.length, 33);
  await refused(stream(...chain(33)), /more than 32 entries/);
  const deep = (rows: number): Fields[] => [
    root(), ...Array.from({ length: rows - 1 }, (_, at) => padding(`0${'.0'.repeat(at + 1)}`, 0, [0, 1000 - at])),
  ];
  assert.equal((await treeOf(...deep(128))).items.length, 128);
  await refused(stream(...deep(129)), /more than 128 rows/);
});

test('messages of a tree come behind the item that they are about', async () => {
  const file = item('0.0', 'file', 0, [0, 10], { ...raw, guid: GUID });
  const about = (more: Fields): Fields => message({ item: { place: [range(0, 10)], type: 'file', ...more } });
  await treeOf(message(), root(), file, about({}), about({ guid: GUID }), about({ path: '7.7', more: null }));
  await refused(stream(root(), about({}), file), /no item before it/);
  await refused(stream(root(), file, about({ guid: OTHER_GUID })), /no item before it/);
  await refused(stream(root(), file, about({ type: 'section' })), /no item before it/);
  await refused(stream(root(), file, about({ place: [range(0, 9)] })), /no item before it/); // No fallback here
  await refused(stream(root(), file, about({ path: '00' })), /is no path/);
  await refused(stream(root(), file, message({ item: { type: 'file' } })), /"place" is missing/);
});

/**
 * A file at 64 whose data goes on at 3000: 1000 bytes of body here, and 500 there. "Rest first" swaps the two volumes
 * that they lie in, so that the rest comes first in the image and in the stream.
 */
function split(isRestFirst = false): Fields[] {
  const from = isRestFirst ? 2000 : 0;
  const rest = isRestFirst ? 1000 : 3000;
  const [first, second] = isRestFirst ? ['0.1', '0.0'] : ['0.0', '0.1'];
  const own = range(from + 64, 1024);
  const [here, there] = [range(from + 88, 1000), range(rest, 204)];
  const head = [
    item(first, 'volume', from, [64, 1936], { subtype: 'ffs2' }),
    item(`${first}.0`, 'file', from + 64, [24, 1000], { ...raw, guid: GUID, inner: range(4096, 1524) }),
    item(`${first}.0.0`, 'section', 4120, [4, 1200], {
      ...raw, spaces: [own], from: 24, image_ranges: isRestFirst ? [there, here] : [here, there],
    }),
  ];
  const tail = [
    item(second, 'volume', rest - 500, [100, 1000], { subtype: 'ffs2' }),
    item(`${second}.0`, 'file', rest, [0, 500], { ...raw, continues: { place: [own], type: 'file', guid: GUID } }),
  ];
  return [root(), ...(isRestFirst ? [...tail, ...head] : [...head, ...tail])];
}

test('an item in two parts', async () => {
  for (const isRestFirst of [false, true]) {
    const { items } = await treeOf(...split(isRestFirst));
    const [joined] = items.filter(({ isJoined }) => isJoined);
    assert.equal(joined?.path, isRestFirst ? '0.1.0' : '0.0.0');
    assert.equal(joined?.rest?.path, isRestFirst ? '0.0.0' : '0.1.0');
    assert.deepEqual(joined?.children[0]?.place, [range(isRestFirst ? 2064 : 64, 1024), range(24, 1204)]);
  }
  // What lies in packed data inside of it is no longer joined data itself, so it has no ranges in the image
  const packedInside = item('0.0.0.0.0', 'section', 4124, [0, 100], {
    ...raw, packing: 'lzma', inner: range(5620, 40), spaces: [range(64, 1024)], from: 28,
    image_ranges: [range(92, 100)],
  });
  const deepest = padding('0.0.0.0.0.0', 5620, [0, 40], { spaces: [range(64, 1024), range(28, 100)], from: 0 });
  const [one, volume, file, section, ...others] = split();
  assert.ok(one && volume && file && section);
  await treeOf(one, volume, file, section, packedInside, deepest, ...others);
  const withRanges = { ...deepest, image_ranges: [range(0, 1)] };
  await refused(stream(one, volume, file, section, packedInside, withRanges, ...others), /only items in joined data/);
  // An empty continuation is still one
  const nothingMore = alter(split(), '0.1.0', { body: 0, place: [range(3000, 0)] });
  await treeOf(...alter(alter(nothingMore, '0.0.0', { inner: range(4096, 1024) }), '0.0.0.0'));
});

test('faults of an item in two parts', async () => {
  const own = { place: [range(64, 1024)], type: 'file' };
  const bad: readonly (readonly [path: string, changes: Fields | undefined, reason: RegExp])[] = [
    // The item
    ['0.0.0', { inner: range(4096, 1523) }, /hasn't the size of the item and its rest/],
    ['0.0.0', { inner: range(4096, 1525) }, /hasn't the size of the item and its rest/],
    ['0.0.0', { packing: 'lzma' }, /only items in joined data/],
    ['0.0.0', { packing: 'chunks' }, /only items in joined data/],
    // An item in it
    ['0.0.0.0', { image_ranges: undefined }, /"image_ranges" is missing/],
    ['0.0.0.0', { image_ranges: [] }, /can't be empty/],
    ['0.0.0.0', { image_ranges: [range(0, 1), range(1, 1), range(2, 1)] }, /more than 2 entries/],
    ['0.0.0.0', { image_ranges: [range(3000, 204), range(88, 1000)] }, /not in the order/],
    ['0.0.0.0', { image_ranges: [range(88, 1000), range(1087, 1)] }, /overlap/],
    ['0.0.0.0', { image_ranges: [range(88, 0), range(88, 1)] }, /not in the order/],
    ['0.0.0.0', { image_ranges: [range(88, 1000), range(3000, 1097)] }, /beyond the image/],
    ['0.0.0.0', { image_ranges: [range(4097, 0)] }, /beyond the image/],
    // The rest
    ['0.1.0', undefined, /no item continues/],
    ['0.1.0', { continues: undefined }, /no item continues/],
    ['0.1.0', { body: 499, place: [range(3000, 499)] }, /hasn't the size/],
    ['0.1.0', { header: 1, body: 499 }, /can't have a header/],
    ['0.1.0', { body: 499, tail: 1 }, /can't have a header/],
    ['0.1.0', { alignment: 4 }, /can't have a header, tail or alignment/],
    ['0.1.0', { packing: 'lzma' }, /can't have "inner" or "packing"/],
    ['0.1.0', { packing: 'lzma', inner: range(5620, 1) }, /can't have "inner" or "packing"/],
    ['0.1.0', { type: 'section' }, /continues an item of the type "file", but its own is "section"/],
    ['0.1.0', { continues: { ...own, type: 'section' } }, /no item fits/],
    ['0.1.0', { continues: { ...own, guid: OTHER_GUID } }, /no item fits/],
    ['0.1.0', { continues: { ...own, place: [range(64, 1000)] } }, /no item fits/],
    ['0.1.0', { continues: { ...own, place: [range(3000, 500)] } }, /has no "inner"/],
    ['0.1.0', { continues: { place: [range(0, 2000)], type: 'volume' } }, /has no "inner"/],
    ['0.1.0', { continues: { type: 'file' } }, /"place" is missing/],
    ['0.1.0', { image_ranges: [range(3000, 500)] }, /only items in joined data/],
  ];
  for (const [path, changes, reason] of bad) {
    await refused(stream(...alter(split(), path, changes)), reason);
  }
  await treeOf(...alter(split(), '0.1.0', { continues: own })); // The GUID can be left out
  await refused(stream(...split(), padding('0.1.0.0', 3000, [0, 1])), /can't have items in it/);
  const second = item('0.1.1', 'file', 3500, [0, 0], { ...raw, continues: own });
  await refused(stream(...split(), second), /continues the same item/);
});

test('split items only stand where no inner is around them', async () => {
  const around = item('0.0', 'section', 0, [0, 100], { ...raw, packing: 'lzma', inner: range(4096, 1000) });
  const inside = (more: Fields): Fields =>
    item('0.0.0', 'file', 4096, [0, 100], { ...raw, spaces: [range(0, 100)], from: 0, ...more });
  await refused(stream(root(), around, inside({ inner: range(5096, 200) })), /can't lie in another "inner"/);
  const continues = { place: [range(0, 100)], type: 'section' };
  await refused(stream(root(), around, inside({ continues })), /can't lie in an "inner"/);
  // Also not in the joined data of another item
  const [one, volume, file, section, ...others] = split();
  assert.ok(one && volume && file && section);
  const asRest = changed(section, { continues: { place: [range(64, 1024)], type: 'file' }, header: 0, body: 1204 });
  await refused(stream(one, volume, file, { ...asRest }, ...others), /can't lie in an "inner"/);
  await refused(stream(one, volume, file, { ...section, inner: range(5620, 1) }, ...others), /can't lie in another/);
});

test('data without an inner is only the image', async () => {
  const tree = (size: number, ...more: readonly Fields[]): string =>
    lines(start('tree', { data: { sha256: '2'.repeat(64), size } }), root(), ...more, DONE);
  const inner = item('0.0', 'section', 0, [0, 1], { ...raw, packing: 'xz', inner: range(IMAGE.size, 10) });
  await refused(tree(4096), /there is no data file/);
  await refused(tree(4097), /end at 4096, and the data file at 4097/);
  await refused(tree(4095), /end at 4096/);
  await refused(tree(4106, inner), /there is no data file/);
  await refused(tree(4107, inner), /end at 4106/);
  await refused(tree(4096, inner), /end at 4106/);
});
