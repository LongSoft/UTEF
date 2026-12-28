// SPDX-License-Identifier: BSD-2-Clause
// Names that this reader doesn't know: they come back as they were written, and can make a list of changes doubtful
import assert from 'node:assert/strict';
import { cpSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { after, test } from 'node:test';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { namesSource } from '../make-names.ts';
import * as names from '../src/names.ts';
import { readStreams } from '../src/index.ts';
import type { Accepted, Bytes, Item, Options, Result, Tree } from '../src/index.ts';
import {
  accept, bytesOf, changed, DONE, GUID, IMAGE, item, lines, message, OTHER_GUID, range, refused, root, start,
} from './helpers.ts';
import type { Fields } from './helpers.ts';
import { randomTree } from './random.ts';

const [NEW, OTHER_NEW] = ['no-such-type', 'no-such-store'];
const zero = { subtype: 'zero' };
const raw = { subtype: 'raw', number: 25 };

const stream = (...items: readonly Fields[]): string => lines(start('tree'), ...items, DONE);

async function treeOf(...items: readonly Fields[]): Promise<Tree> {
  const { tree } = await accept(stream(...items));
  assert.ok(tree !== undefined);
  return tree;
}

/** What a reader says about an input of one stream */
async function resultOf(input: Bytes, options: Options = {}, readAll = readStreams): Promise<Result | undefined> {
  let last: Result | undefined;
  for await (const result of readAll(input, options)) {
    last = result;
  }
  return last;
}

/** An item of one byte in the root */
const small = (type: unknown, more: Fields = {}): Fields => ({ ...item('0.0', '', 0, [0, 1], more), type });

test('names of items come back as they were written', async () => {
  const long = `${'long-'.repeat(10_000)}name`;
  const cases: readonly (readonly [name: Fields, unknown: string])[] = [
    [{ type: 'padding', ...zero }, ''], [{ type: 'free-space' }, ''],
    [{ type: 'section', ...raw, packing: 'lzma' }, ''],
    [{ type: 'padding', subtype: 'unknown', packing: 'unknown' }, ''],
    [{ type: 'padding', subtype: 'later' }, 'subtype'], [{ type: 'padding', subtype: 'ffs2' }, 'subtype'],
    [{ type: 'free-space', subtype: 'first' }, 'subtype'], [{ type: 'padding', ...zero, packing: 'lzma2' }, 'packing'],
    [{ type: NEW }, 'type'], [{ type: 'unknown' }, 'type'], [{ type: NEW, subtype: 'zero' }, 'type subtype'],
    [{ type: NEW, subtype: 'later', packing: 'later' }, 'type subtype packing'], [{ type: 'constructor' }, 'type'],
    [{ type: long, subtype: long, packing: long }, 'type subtype packing'],
  ];
  for (const [{ type, ...more }, unknown] of cases) {
    const { items } = await treeOf(root(), small(type, more));
    const [, one] = items;
    assert.deepEqual([one?.type, one?.subtype, one?.packing], [type, more['subtype'], more['packing']]);
    assert.equal(one?.unknownNames.join(' '), unknown);
  }
  const { root: whole } = await treeOf(root({ type: NEW, subtype: 'later' }));
  assert.deepEqual([whole?.type, whole?.subtype, whole?.unknownNames], [NEW, 'later', ['type', 'subtype']]);
  // They still have the form of a name
  for (const name of ['', 'New', 'new_type', '-new', 'new--type', 'new\n', 1, null]) {
    await refused(stream(root(), small(name, zero)), /type: /);
    await refused(stream(root(), small('free-space', { subtype: name })), /subtype: /);
    await refused(stream(root(), small('padding', { ...zero, packing: name })), /packing: /);
  }
});

test('words of reports come back as they were written', async () => {
  const [word, text] = ['no-such-word', 'a'];
  const outcome = (one: Fields, exit: string): string =>
    lines(start('outcome'), one, exit === 'done' ? { ...DONE, new_image: IMAGE } : { kind: 'end', exit, exit_code: 1 });
  const run = (one: Fields): string => lines(start('run'), { kind: 'module', id: 1, role: 'main' }, one, DONE);
  const refusal = { kind: 'refusal', reason: 'build' };
  const question = { kind: 'question', risk: word, text, allowed: true };
  const handler = { kind: 'handler', module: 1, how: word, function: '0x0' };
  const call = { kind: 'call', module: 1, what: 'entry', ending: word, reason: text };
  const good: readonly (readonly [field: string, input: string])[] = [
    ['reason', outcome({ ...refusal, reason: word }, 'refused')],
    ['error', outcome({ ...refusal, error: word }, 'refused')],
    ['risk', outcome(question, 'done')], ['risk', outcome({ ...question, allowed: false }, 'open-questions')],
    ['result', outcome({ kind: 'log', result: word, text }, 'done')],
    ['how', run(handler)], ['how', run({ ...handler, number: 1 })], ['ending', run(call)],
  ];
  for (const [field, input] of good) {
    const { lines: all } = await accept(input, { keepsLines: true });
    assert.equal(all.at(-2)?.get(field), word);
  }
  // An unknown word is none of those that a rule names
  const access = {
    kind: 'access', module: 1, how: word, where: 'buffer', address: '0x0', size: 0, from: '0x0', times: 1,
  };
  const coverage = { amount: 'full', by: 'hash', result: word };
  const bad: readonly (readonly [input: string, reason: RegExp])[] = [
    [outcome({ ...refusal, reason: word, error: 'no-room' }, 'refused'), /only the reason "build" has an "error"/],
    [outcome({ ...refusal, error: word, missing: 1 }, 'refused'), /nothing can be "missing"/],
    [outcome({ ...question, allowed: false }, 'done'), /a question is open/],
    [outcome(question, 'open-questions'), /no question is open/],
    [run({ ...handler, guid: GUID }), /"guid" can't be here with how "no-such-word"/],
    [run({ ...call, status: '0x0' }), /"status" can't be here with the ending "no-such-word"/],
    [run(changed(call, { reason: undefined })), /"reason" is missing/],
    [run({ ...call, status_name: word }), /"status_name" can only be there/],
    [run({ ...call, ending: 'No' }), /no fixed name/],
    // All other words are only those that this reader knows
    [run(access), /how: "no-such-word" is not known/], [run({ kind: 'module', id: 2, role: word }), /not known/],
    [stream(root(), small('padding', { ...zero, coverage })), /result: "no-such-word" is not known/],
  ];
  for (const [input, reason] of bad) {
    await refused(input, reason);
  }
});

test('only the first types have fields that they need or can\'t have', async () => {
  const [microcode, number, guid] = ['0x1', 1, GUID];
  const good = [
    ...[{}, { number }, { guid }, { microcode }, { ...zero, number, guid, microcode }].map((more) => small(NEW, more)),
    small('free-space', zero), small('volume', { subtype: 'ffs2' }), small('volume', { subtype: 'ffs2', guid }),
  ];
  for (const one of good) {
    const { items } = await treeOf(root(), one);
    const values = ['subtype', 'number', 'guid', 'microcode'].map((name) => one[name]);
    assert.deepEqual([items[1]?.subtype, items[1]?.number, items[1]?.guid, items[1]?.microcode], values);
  }
  for (const [one, reason] of [
    [small('padding'), /"subtype" is missing/], [small('file', { subtype: 'raw' }), /"number" is missing/],
    [small('padding', { ...zero, number }), /has no "number"/], [small('free-space', { guid }), /has no GUID/],
    [small('free-space', { microcode }), /has no "microcode"/], [small('intel-microcode'), /"microcode" is missing/],
    // Only the form counts, and that a GUID and a name exclude each other
    [small(NEW, { number: 256 }), /number: 256 is not/], [small(NEW, { guid: 'x' }), /guid: /],
    [small(NEW, { microcode: 1 }), /microcode: /], [small(NEW, { guid, name: 'a' }), /has no name/],
  ] as const) {
    await refused(stream(root(), one), reason);
  }
});

test('types are the same if their names are', async () => {
  const outer = item('0.0', NEW, 0, [0, 10]);
  const inside = (type: string): Fields => item('0.0.0', type, 0, [0, 10]);
  const tree = await treeOf(root(), outer, inside(OTHER_NEW));
  await refused(stream(root(), outer, inside(NEW)), /another item of the type "no-such-type" has the same place/);
  const about = (type: string, more: Fields = {}): Fields =>
    message({ item: { place: [range(0, 10)], type, ...more } });
  const pointing = lines(start('findings'), about(NEW), about(OTHER_NEW), about('no-such'), about('unknown'),
    about(NEW, { guid: GUID }), DONE);
  assert.deepEqual((await accept(pointing, { tree, image: IMAGE })).found?.map(({ items }) => items[0]),
    ['0.0', '0.0.0', '0.0.0', '0.0.0', '0.0.0']);
  await treeOf(root(), outer, about(NEW));
  await refused(stream(root(), outer, about(OTHER_NEW)), /no item before it/);

  // The two parts of an item
  const part = item('0.0', NEW, 0, [0, 10], { inner: range(4096, 15) });
  const rest = (type: string, own = NEW): Fields =>
    item('0.1', own, 20, [0, 5], { continues: { place: [range(0, 10)], type } });
  assert.equal((await treeOf(root(), part, rest(NEW))).items[1]?.rest?.path, '0.1');
  await refused(stream(root(), part, rest(OTHER_NEW)), /no item fits its "continues"/);
  await refused(stream(root(), part, rest(NEW, OTHER_NEW)),
    /continues an item of the type "no-such-type", but its own is "no-such-store"/);
});

const change = (about: Fields, more: Fields = {}): Fields => ({ kind: 'change', do: 'keep', item: about, ...more });
const patch = (about: Fields): Fields => change(about, { do: 'patch', patches: [{ offset: 0, write: '00' }] });
const listOf = (...changes: readonly Fields[]): string => lines(start('changes'), ...changes, { kind: 'end' });

/** What a list can be about, with room for other items behind it */
const ITEMS = [
  root(),
  item('0.0', 'volume', 0, [10, 990], { subtype: 'ffs2', guid: GUID }),
  item('0.0.0', 'file', 10, [10, 500], { subtype: 'freeform', number: 2, guid: GUID }),
  item('0.0.0.0', 'section', 400, [4, 40], raw),
  item('0.1', 'region', 1000, [0, 100], { subtype: 'me' }),
  item('0.2', 'amd-microcode', 1100, [0, 100], { microcode: '0xa210' }),
];
/** Each way to name an item but that by its place */
const BY_NAME = [
  change({ guid: GUID }), change({ guid: GUID, number: 25 }), patch({ guid: GUID, number: 25 }),
  patch({ guid: OTHER_GUID, number: 16 }), change({ volume: GUID }), change({ region: 'me' }),
  change({ microcode: '0xa20f10' }), change({ guid: GUID, which: 'all' }), change({ region: 'me', which: '1/1' }),
];
const BY_PLACE = [
  change({ place: [range(1000, 100)], type: 'region' }), change({ place: [range(10, 510)], type: 'file', guid: GUID }),
  patch({ place: [range(400, 44)], type: 'section' }),
];

test('a list is refused if the tree has an item that could be meant', async () => {
  const packed = { packing: 'lzma', inner: range(4096, 50) };
  const section = (path: string): Fields => item(path, 'section', 2000, [0, 10], raw);
  const file = (path: string): Fields => item(path, 'file', 2000, [0, 20], { subtype: 'raw', number: 1 });
  const outer = item('0.3', NEW, 2000, [0, 50]);
  const doubtful: readonly (readonly Fields[])[] = [
    [item('0.3', NEW, 2000, [0, 0], { number: 1 })], [{ ...outer, guid: OTHER_GUID }], [{ ...outer, microcode: '0x1' }],
    [outer, section('0.3.0')],
    [outer, item('0.3.0', 'padding', 2000, [0, 40], zero), section('0.3.0.0')],
    [outer, item('0.3.0', OTHER_NEW, 2000, [0, 40]), section('0.3.0.0')],
    [{ ...outer, ...packed }, item('0.3.0', 'section', 4096, [0, 50], { ...raw, spaces: [range(2000, 50)], from: 0 })],
    [file('0.3'), item('0.3.0', NEW, 2000, [0, 15]), section('0.3.0.0')],
    [item('0.3', 'section', 2000, [0, 50], raw), item('0.3.0', NEW, 2000, [0, 40]), section('0.3.0.0')],
    // A section in a file of its own, and one behind that file
    [outer, file('0.3.0'), section('0.3.0.0'), item('0.3.1', 'section', 2020, [0, 10], raw)],
  ];
  const harmless: readonly (readonly Fields[])[] = [
    [], [item('0.3', NEW, 2000, [0, 0])],
    [{ ...outer, subtype: 'later', name: 'a', text: 'b', address: '0x0', packing: 'later' }],
    [outer, file('0.3.0'), section('0.3.0.0')],
    [outer, item('0.3.0', 'volume', 2000, [0, 40], { subtype: 'later', guid: OTHER_GUID }),
      item('0.3.0.0', OTHER_NEW, 2000, [0, 30]), file('0.3.0.0.0')],
    [item('0.3', 'section', 2000, [0, 50], raw), item('0.3.0', NEW, 2000, [0, 40])],
    [item('0.3', 'free-space', 2000, [0, 50], { subtype: 'later' }), section('0.3.0')],
    [item('0.3', 'region', 2000, [0, 50], { subtype: 'later', packing: 'later' }), section('0.3.0')],
  ];
  const good = listOf(...BY_NAME, ...BY_PLACE);
  const { found } = await accept(good, { tree: await treeOf(...ITEMS), image: IMAGE });
  assert.deepEqual(found?.map(({ items }) => items.join(' ')),
    ['0.0.0', '0.0.0.0', '0.0.0.0', '', '0.0', '0.1', '0.2', '0.0.0', '0.1', '0.1', '0.0.0', '0.0.0.0']);
  for (const items of harmless) {
    const tree = await treeOf(...ITEMS, ...items);
    assert.deepEqual((await accept(good, { tree, image: IMAGE })).found, found);
  }
  // An unknown type of the root is as good as one of any other item
  const ofFiles = await treeOf(root({ type: NEW }), ...ITEMS.slice(1));
  assert.deepEqual((await accept(good, { tree: ofFiles, image: IMAGE })).found, found);
  const ofSections = await treeOf(root({ type: NEW }), item('0.0', 'section', 0, [0, 1], raw));
  await refused(listOf(patch({ guid: GUID, number: 25 })), /as the item 0 of the tree/,
    { tree: ofSections, image: IMAGE });

  for (const items of doubtful) {
    const tree = await treeOf(...ITEMS, ...items);
    const held = { tree, image: IMAGE };
    for (const one of BY_NAME) {
      await refused(listOf(one), /line 2: nobody can tell what is meant, as the item 0\.3\S* of the tree/, held);
      await refused(listOf(...BY_PLACE, one), /line 5: nobody can tell/, held);
      await accept(listOf(one), { tree }); // Without the image nothing is looked for
    }
    assert.equal((await accept(listOf(...BY_PLACE), held)).found?.length, 3);
    // Reports don't need to know what a type means
    const about = { place: [range(2000, 5)], type: 'file' };
    assert.equal((await accept(lines(start('findings'), message({ item: about }), DONE), held)).found?.length, 1);
  }
});

test('a list names only what this reader knows', async () => {
  const tree = await treeOf(...ITEMS, item('0.3', NEW, 2000, [0, 50]),
    item('0.4', 'region', 2050, [0, 10], { subtype: 'no-such-region' }));
  const [place, other] = [[range(2000, 50)], [range(2050, 10)]];
  for (const held of [{}, { tree, image: IMAGE }]) {
    await refused(listOf(change({ place, type: NEW })), /type: "no-such-type" is not known/, held);
    await refused(listOf(change({ region: 'no-such-region' })), /region: "no-such-region" is not known/, held);
    await accept(listOf(change({ place: other, type: 'region' })), held);
    await refused(listOf(patch({ place: other, type: 'region' })), /only a section can be patched/, held);
  }
});

test('doubtful trees are those of the text, in random trees', async () => {
  const kinds = [[NEW, {}], [NEW, { subtype: 'later' }], [OTHER_NEW, { number: 1 }]] as const;
  const isNew = ({ type }: Item): boolean => type === NEW || type === OTHER_NEW;
  const isInNew = (section: Item): boolean => {
    let around = section.parent;
    while (around !== undefined && around.type !== 'file' && !isNew(around)) {
      around = around.parent;
    }
    return around !== undefined && isNew(around);
  };
  const counts = { accepted: 0, refused: 0 };
  for (let seed = 1; seed <= 600; seed++) {
    const tree = await treeOf(...randomTree(seed, seed % 2 === 0, kinds.slice(0, seed % 3 === 0 ? 3 : 2)));
    const isDoubtful = tree.items.some((one) =>
      (isNew(one) ? one.number !== undefined : one.type === 'section' && isInNew(one)));
    const expected = isDoubtful ? 'refused' : 'accepted';
    const result = await resultOf([bytesOf(listOf(patch({ guid: GUID, number: 25 })))], { tree, image: IMAGE });
    assert.equal(result?.state, expected, `seed ${seed}`);
    counts[expected]++;
  }
  assert.ok(counts.accepted > 100 && counts.refused > 100, JSON.stringify(counts));
});

test('many long names take no longer than other long texts', async () => {
  // If each was compared with all others, as engines do it in a map from 16,384 characters on, it would be a minute
  const [count, size, seconds] = [10_000, 16_400, 20];
  const begin = performance.now();
  const image = { ...IMAGE, size: count };
  const name = (row: number): string => `${'a'.repeat(size - 5)}${String(row).padStart(5, '0')}`;
  const make = function* (content: string, line: (row: number) => Fields): Generator<Uint8Array> {
    yield bytesOf(lines(start(content, { image }), ...(content === 'tree' ? [item('0', NEW, 0, [0, count])] : [])));
    for (let row = 0; row < count; row++) {
      yield bytesOf(lines(line(row)));
    }
    yield bytesOf(lines(DONE));
  };
  const readTree = async (line: (row: number) => Fields): Promise<Tree> => {
    const result = await resultOf(make('tree', line));
    assert.ok(result?.state === 'accepted' && result.tree !== undefined);
    return result.tree;
  };
  const types = await readTree((row) => item(`0.${row}`, name(row), row, [0, 1]));
  assert.ok(types.items.every(({ type }, at) => type === (at === 0 ? NEW : name(at - 1))));
  const last = { place: [range(count - 1, 1)], guid: undefined };
  assert.equal(types.find({ ...last, type: name(count - 1) })?.path, `0.${count - 1}`);
  assert.equal(types.find({ ...last, type: name(0) })?.path, undefined);
  // Many can ask for the same place, each with another type
  const place = [range(7, 1)];
  const asking = make('findings', (row) => message({ item: { place, type: name(row) } }));
  const asked = await resultOf(asking, { tree: types, image });
  assert.ok(asked?.state === 'accepted' && asked.found?.every(({ items }) => items[0] === '0.7'));
  const subtypes = await readTree((row) => item(`0.${row}`, 'region', row, [0, 1], { subtype: name(row) }));
  await refused(lines(start('changes', { image }), change({ region: 'me' }), { kind: 'end' }), /no item fits/,
    { tree: subtypes, image });
  assert.ok(performance.now() - begin < seconds * 1000);
});

test('what is said about a long name is short', async () => {
  const type = 'a'.repeat(100_000);
  const inside = item('0.0', type, 0, [0, IMAGE.size]);
  const call = { kind: 'call', module: 1, what: 'entry', ending: type };
  const handler = { kind: 'handler', module: 1, how: type, function: '0x0', guid: GUID };
  const main = { kind: 'module', id: 1, role: 'main' };
  const inputs = [
    stream(root({ type }), inside), lines(start('run'), main, call, DONE), lines(start('run'), main, handler, DONE),
    stream(root(), item('0.0', type, 0, [0, 1], { inner: range(4096, 1) }),
      item('0.1', NEW, 1, [0, 0], { continues: { place: [range(0, 1)], type } })),
  ];
  for (const input of inputs) {
    const result = await resultOf([bytesOf(input)]);
    assert.ok(result?.state === 'refused' && result.reason.includes('aaa...') && result.reason.length < 300);
  }
});

/** A definition of the schema that has names */
interface Definition {
  readonly enum: string[];
  readonly properties: Readonly<Record<string, { readonly enum: string[] }>>;
  readonly allOf: unknown[];
}

test('a reader with the names of later years', async () => {
  const { $defs: schema }: { $defs: Record<string, Definition> } =
    JSON.parse(readFileSync(new URL('../../schema/utef.schema.json', import.meta.url), 'utf8'));
  const kinds = [
    ['file', 'next-file'], ['section', 'next-section'], ['volume', 'next-volume'], ['microcode', 'next-microcode'],
  ] as const;
  schema['type']?.enum.push('next-thing', ...kinds.map(([, type]) => type));
  for (const [kind, type] of kinds) {
    schema['kinds-of-items']?.properties[kind]?.enum.push(type);
  }
  // A type that gets its first subtype
  const plain = names.FIRST_TYPES.find((type) => !names.SUBTYPES.some(([one]) => one === type)) ?? '';
  // What the schema asks of those who write. A reader never refuses a stream for it
  const types = (...some: readonly string[]): Fields => ({ properties: { type: { enum: some } }, required: ['type'] });
  schema['line-item']?.allOf.unshift(
    { if: types('file', 'section', 'next-file', 'next-section'), then: { required: ['number'] } },
    { if: types('padding', plain), then: { required: ['subtype'] } },
    { if: types(plain), then: { properties: { subtype: { enum: ['next-space', 'unknown'] } } } },
  );
  const folder = mkdtempSync(join(tmpdir(), 'utef-names-'));
  after(() => rmSync(folder, { recursive: true }));
  cpSync(fileURLToPath(new URL('../src', import.meta.url)), folder, { recursive: true });
  writeFileSync(join(folder, 'package.json'), '{"type":"module"}');
  writeFileSync(join(folder, 'names.ts'), namesSource(JSON.stringify({ $defs: schema })));
  const later: typeof names = await import(pathToFileURL(join(folder, 'names.ts')).href);
  const reader: { readStreams: typeof readStreams } = await import(pathToFileURL(join(folder, 'index.ts')).href);
  const take = async (input: string, options: Options = {}): Promise<Accepted | string> => {
    const result = await resultOf([bytesOf(input)], options, reader.readStreams);
    return result?.state === 'accepted' ? result : result?.reason ?? 'nothing';
  };
  const accepted = async (input: string, options: Options = {}): Promise<Accepted> => {
    const result = await take(input, options);
    assert.ok(typeof result !== 'string', String(result));
    return result;
  };
  const heldBy = async (items: readonly Fields[]): Promise<Options> =>
    ({ tree: (await accepted(stream(...items))).tree, image: IMAGE });

  // The first lists stay as they are, and the others grow
  assert.deepEqual([later.FIRST_TYPES, later.FIRST_TYPES_WITH_SUBTYPE],
    [names.FIRST_TYPES, names.FIRST_TYPES_WITH_SUBTYPE]);
  assert.equal(later.TYPES.length, names.TYPES.length + 5);
  assert.deepEqual([...later.FILES], [...names.FILES, 'next-file']);

  // Both readers take the same trees, whatever they know
  const fields = [{}, { number: 1 }, { guid: GUID }, { microcode: '0xa210' }, { subtype: 'next-space' }];
  for (const type of ['next-thing', ...kinds.map(([, one]) => one), plain]) {
    for (const more of fields) {
      const input = stream(root(), small(type, more));
      const isGood = type !== plain || Object.keys(more).every((name) => name === 'subtype');
      assert.equal(typeof await take(input) !== 'string', isGood);
      assert.equal((await resultOf([bytesOf(input)]))?.state, isGood ? 'accepted' : 'refused');
    }
  }
  const { tree: known } = await accepted(stream(root(), small(plain, { subtype: 'next-space' })));
  assert.deepEqual(known?.items[1]?.unknownNames, []);

  // A change finds the new types as what they are
  const renamed = new Map([...kinds, ['amd-microcode', 'next-microcode'] as const]);
  const held = await heldBy(ITEMS.map((one) =>
    ({ ...one, type: [...renamed].find(([type]) => type === one['type'])?.[1] ?? one['type'] })));
  const byPlace = patch({ place: [range(400, 44)], type: 'next-section' });
  const all = listOf(...BY_NAME.slice(0, 6), change({ microcode: '0xa210' }), byPlace);
  assert.deepEqual((await accepted(all, held)).found?.map(({ items }) => items.join(' ')),
    ['0.0.0', '0.0.0.0', '0.0.0.0', '', '0.0', '0.1', '0.2', '0.0.0.0']);
  // Only one type has the other form of the ID
  assert.match(String(await take(listOf(change({ microcode: '0xa20f10' })), held)), /no item fits/);
  assert.match(String(await take(listOf(patch({ place: [range(10, 510)], type: 'next-file' })))), /only a section/);
  await refused(listOf(byPlace), /"next-section" is not known/);

  // The fields alone don't make it such an item
  const thing = await heldBy([root(), small('next-thing', { number: 24, guid: GUID, microcode: '0xa210' })]);
  for (const about of [{ guid: GUID }, { guid: GUID, number: 24 }, { volume: GUID }, { microcode: '0xa210' }]) {
    assert.match(String(await take(listOf(change(about)), thing)), /no item fits/);
  }

  // The kinds also say what makes a tree doubtful
  const inNew = (type: string): Fields[] => [
    root(), item('0.0', NEW, 0, [0, 50]), item('0.0.0', type, 0, [0, 40], { guid: GUID }),
    item('0.0.0.0', 'next-section', 0, [0, 30], { number: 25 }),
  ];
  const list = listOf(patch({ guid: GUID, number: 25 }));
  const { found } = await accepted(list, await heldBy(inNew('next-file')));
  assert.deepEqual(found, [{ line: 2, items: ['0.0.0.0'] }]);
  assert.match(String(await take(list, await heldBy(inNew('next-volume')))), /nobody can tell/);
});
