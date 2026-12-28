// SPDX-License-Identifier: BSD-2-Clause
// How lines of other streams find the items of a tree
import assert from 'node:assert/strict';
import { test } from 'node:test';
import type { Item, Range, Tree } from '../src/index.ts';
import {
  accept, DONE, GUID, IMAGE, item, lines, message, OTHER_GUID, range, read, refused, root, start,
} from './helpers.ts';
import type { Fields } from './helpers.ts';
import { dice, randomTree } from './random.ts';

async function treeOf(items: readonly Fields[]): Promise<Tree> {
  const { tree } = await accept(lines(start('tree'), ...items, DONE));
  assert.ok(tree !== undefined);
  return tree;
}

/** The order of paths: row by row as numbers, and an item before those in it */
function compare(one: Item, other: Item): number {
  const [rows, others] = [one, other].map(({ path }) => path.split('.').map(Number));
  assert.ok(rows && others);
  const at = rows.findIndex((row, index) => row !== others[index]);
  return at < 0 ? rows.length - others.length : (rows[at] ?? 0) - (others[at] ?? -1);
}

/** The fallback as the text has it, with a look at all items */
function fallback(tree: Tree, place: readonly Range[]): string {
  for (let count = place.length; count > 0; count--) {
    const [last, before] = [place[count - 1], JSON.stringify(place.slice(0, count - 1))];
    const fitting = tree.items.filter((one) => {
      const own = one.place;
      const range = own.at(-1);
      return last && range && own.length === count && JSON.stringify(own.slice(0, -1)) === before
        && last.at >= range.at && last.at + last.size <= range.at + range.size;
    });
    const [best] = fitting.sort((one, other) => one.size - other.size || compare(other, one));
    if (best !== undefined) {
      return best.path;
    }
  }
  return 'none';
}

test('the fallback is that of the text, in random trees', async () => {
  let count = 0;
  for (let seed = 1; seed <= 300; seed++) {
    const tree = await treeOf(randomTree(seed, false));
    const roll = dice(seed);
    const places = Array.from({ length: 40 }, () => {
      const of = tree.items[roll(tree.items.length)]?.place ?? [];
      const last = of.pop() ?? range(0, 0);
      const near = [last, range(last.at, 0), range(last.at + last.size, 0), range(last.at + roll(5), roll(6)),
        range(Math.max(0, last.at - 1), last.size + 1), range(roll(60), 0)][roll(6)] ?? last;
      return [...of, near, ...(roll(4) === 0 ? [range(roll(20), roll(3))] : [])]
        .map((one, at) => (at === 0 && one.at + one.size > IMAGE.size ? range(0, 1) : one));
    });
    const { found } = await accept(lines(start('findings'), ...places.map((place) =>
      message({ item: { place, type: 'picture' } })), DONE), { tree, image: IMAGE });
    assert.deepEqual(found?.map(({ items }) => items[0]), places.map((place) => fallback(tree, place)), `seed ${seed}`);
    count += tree.items.length;
  }
  assert.ok(count > 3000, `The trees have only ${count} items`);
});

test('each item is found by its place and type, and the order of the lines makes no difference', async () => {
  for (let seed = 1; seed <= 200; seed++) {
    const trees = [await treeOf(randomTree(seed, false)), await treeOf(randomTree(seed, true))];
    const [one, other] = trees;
    assert.ok(one && other);
    assert.deepEqual(one.items.map(({ path }) => path).sort(), other.items.map(({ path }) => path).sort());
    const messages = one.items.map(({ place, type }) => message({ item: { place, type } }));
    const findings = lines(start('findings'), ...messages, DONE);
    const forMany = [[GUID], [OTHER_GUID], [GUID, 25], [GUID, 24], [OTHER_GUID, 24]].map(([guid, number]) => ({
      kind: 'change', do: number === undefined ? 'keep' : 'patch', item: { guid, number },
      patches: number === undefined ? undefined : [{ offset: 0, write: '00' }],
    }));
    const changes = lines(start('changes'), ...forMany.slice(2), { kind: 'end' });
    const results = [];
    for (const tree of trees) {
      const { found } = await accept(findings, { tree, image: IMAGE });
      assert.deepEqual(found?.map(({ items }) => items[0]), one.items.map(({ path }) => path));
      results.push((await accept(changes, { tree, image: IMAGE })).found);
    }
    assert.deepEqual(results[0], results[1]);
    // Those of a group come in the order of their paths
    const sorted = [...one.items].sort(compare).map(({ path }) => path);
    for (const { items } of results[0] ?? []) {
      assert.deepEqual([...items].sort((a, b) => sorted.indexOf(a) - sorted.indexOf(b)), items);
    }
  }
});

const raw = { subtype: 'raw', number: 25 };
/** Two volumes with files of the same GUID, in one of them a section that is unpacked */
const ITEMS = [
  root(),
  item('0.0', 'region', 0, [0, 2000], { subtype: 'bios' }),
  item('0.0.0', 'volume', 0, [10, 990], { subtype: 'ffs2', guid: GUID }),
  item('0.0.0.0', 'file', 10, [10, 90], { subtype: 'freeform', number: 2, guid: GUID }),
  item('0.0.0.0.0', 'section', 20, [4, 40], { ...raw, packing: 'lzma', inner: range(4096, 100) }),
  item('0.0.0.0.0.0', 'section', 4096, [4, 46], { ...raw, spaces: [range(20, 44)], from: 0 }),
  item('0.0.0.0.0.1', 'file', 4146, [4, 46], {
    subtype: 'raw', number: 1, guid: OTHER_GUID, spaces: [range(20, 44)], from: 50,
  }),
  item('0.0.0.0.0.1.0', 'section', 4150, [4, 10], { ...raw, spaces: [range(20, 44)], from: 54 }),
  item('0.0.0.0.1', 'section', 70, [20, 10], { subtype: 'freeform-guid', number: 24, guid: OTHER_GUID }),
  item('0.0.0.1', 'file', 110, [10, 90], { subtype: 'freeform', number: 2, guid: GUID }),
  item('0.0.0.1.0', 'file', 120, [0, 50], { subtype: 'raw', number: 1, name: 'A file without a GUID' }),
  item('0.0.0.1.0.0', 'section', 120, [0, 20], { ...raw, number: 21 }),
  item('0.0.0.1.1', 'section', 170, [0, 20], { subtype: 'guid-defined', number: 2, guid: OTHER_GUID }),
  item('0.1', 'region', 2000, [0, 96], { subtype: 'me' }),
  item('0.2', 'region', 2096, [0, 100], { subtype: 'later' }),
  item('0.3', 'amd-microcode', 2196, [0, 100], { microcode: '0xa210' }),
  item('0.4', 'intel-microcode', 2296, [0, 100], { microcode: '0xa210' }),
  item('0.5', 'volume', 2396, [0, 100], { subtype: 'ffs2' }),
];

const change = (about: Fields, more: Fields = {}): Fields => ({ kind: 'change', do: 'keep', item: about, ...more });
const patch = (about: Fields): Fields => change(about, { do: 'patch', patches: [{ offset: 0, write: '00' }] });

test('the items that changes mean', async () => {
  const held = { tree: await treeOf(ITEMS), image: IMAGE };
  const good: readonly (readonly [Fields, string])[] = [
    [change({ guid: OTHER_GUID }), '0.0.0.0.0.1'], [change({ guid: GUID, which: 'all' }), '0.0.0.0 0.0.0.1'],
    [change({ guid: GUID, which: '2/2' }), '0.0.0.1'], [change({ guid: OTHER_GUID, which: '1/1' }), '0.0.0.0.0.1'],
    [change({ guid: GUID, number: 25, which: '1/2' }), '0.0.0.0.0'],
    [patch({ guid: GUID, number: 25 }), '0.0.0.0.0 0.0.0.0.0.0'],
    [change({ guid: OTHER_GUID, number: 25 }), '0.0.0.0.0.1.0'], [patch({ guid: GUID, number: 16 }), ''],
    [change({ guid: GUID, number: 24 }), '0.0.0.0.1'], [change({ guid: OTHER_GUID, number: 24 }), '0.0.0.0.1'],
    [change({ guid: GUID, number: 2 }), '0.0.0.1.1'], [change({ volume: GUID }), '0.0.0'],
    [change({ region: 'me' }), '0.1'], [change({ microcode: '0xa20f10' }), '0.3'],
    [change({ microcode: '0xa210', which: 'all' }), '0.3 0.4'],
    [change({ place: [range(20, 44), range(54, 14)], type: 'section' }), '0.0.0.0.0.1.0'],
    [change({ place: [range(10, 100)], type: 'file', guid: GUID, path: '5' }), '0.0.0.0'],
  ];
  const { found } = await accept(lines(start('changes'), ...good.map(([line]) => line), { kind: 'end' }), held);
  assert.deepEqual(found?.map(({ line, items }) => `${line}: ${items.join(' ')}`),
    good.map(([, items], at) => `${at + 2}: ${items}`));

  const bad: readonly (readonly [Fields, RegExp])[] = [
    [change({ guid: GUID }), /2 items fit, and not 1/],
    [change({ guid: GUID, which: '1/3' }), /2 items fit, and not 3/],
    [change({ guid: GUID, which: '1/1' }), /2 items fit/], [change({ volume: OTHER_GUID }), /no item fits/],
    [patch({ guid: GUID, number: 16, which: 'all' }), /no item fits/],
    [patch({ guid: GUID, number: 25, which: '1/1' }), /2 items/],
    // Only the nearest file counts, and a GUID of its own only for a freeform section
    [change({ guid: GUID, number: 21 }), /no item fits/], [change({ guid: OTHER_GUID, number: 2 }), /no item fits/],
    [change({ guid: GUID, number: 16 }), /no item fits/], [change({ region: 'gbe' }), /no item fits/],
    [change({ microcode: '0xa20f11' }), /no item fits/],
    [change({ place: [range(10, 99)], type: 'file' }), /no item fits/],
    [change({ place: [range(10, 100)], type: 'file', guid: OTHER_GUID }), /no item fits/],
    [patch({ place: [range(20, 44), range(0, 51)], type: 'section' }), /no item fits/],
  ];
  for (const [line, reason] of bad) {
    await refused(lines(start('changes'), line, { kind: 'end' }), reason, held);
    // With only the tree or only the image, nobody can tell
    for (const part of [{ tree: held.tree }, { image: IMAGE }, {}]) {
      assert.equal((await accept(lines(start('changes'), line, { kind: 'end' }), part)).found, undefined);
    }
  }
  // A list that names no image is checked too
  const alone = { kind: 'start', format: 'utef', version: 1, content: 'changes' };
  await refused(lines(alone, change({ guid: GUID }), { kind: 'end' }), /2 items fit/, held);
});

test('what is found depends on what the reader holds', async () => {
  const tree = await treeOf(ITEMS);
  const about = { place: [range(10, 100)], type: 'file' };
  const input = lines(start('findings'), message({ item: about }), message(), DONE);
  assert.deepEqual((await accept(input, { tree, image: IMAGE })).found, [{ line: 2, items: ['0.0.0.0'] }]);
  assert.equal((await accept(input, { image: IMAGE })).found, undefined);
  assert.equal((await accept(input)).found, undefined);
  await refused(input, /no image to look for it in/, { tree });
  await accept(lines(start('findings'), message(), DONE), { tree }); // Nothing to look for
  await accept(lines(start('tree'), root(), DONE), { tree }); // A tree looks for nothing in another one
  for (const content of ['findings', 'outcome', 'run', 'changes', 'tree']) {
    for (const image of [{ ...IMAGE, size: 4097 }, { ...IMAGE, sha256: '0'.repeat(64) }]) {
      await refused(lines(start(content), DONE), /another one than that at hand/, { image });
    }
  }
  await assert.rejects(read(input, { tree, image: { ...IMAGE, size: 1 } }), /another image/);
});

test('only "item" and "items" of a line count as found', async () => {
  const held = { tree: await treeOf(ITEMS), image: IMAGE };
  const [file, region] = [{ place: [range(10, 100)], type: 'file' }, { place: [range(2000, 96)], type: 'region' }];
  const open = { kind: 'question', risk: 'recovery', text: 'a', allowed: false };
  const { found } = await accept(lines(
    start('outcome', { list: { form: 'text' } }),
    { kind: 'resolved', line: 1, items: [file, region, file] },
    { kind: 'refusal', reason: 'build', tried: { item: file }, in_the_way: { item: region } },
    { ...open, items: [{ text: 'a' }, { item: region }] },
    { ...open, items: [{ text: 'a' }] },
    { kind: 'log', result: 'packed', text: 'a', causes: [file] },
    { kind: 'log', result: 'packed', text: 'a', item: region, causes: [file] },
    { kind: 'remark', level: 'info', text: 'a' },
    { kind: 'end', exit: 'refused', exit_code: 3 },
  ), held);
  assert.deepEqual(found, [
    { line: 2, items: ['0.0.0.0', '0.1', '0.0.0.0'] }, { line: 4, items: ['0.1'] }, { line: 7, items: ['0.1'] },
  ]);
});
