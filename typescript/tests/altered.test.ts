// SPDX-License-Identifier: BSD-2-Clause
// Examples with random faults. Nobody knows here what a reader has to say about them, but it always has to say
// something, and the same if the input comes in other pieces.
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { test } from 'node:test';
import { readFileFacts } from '../src/index.ts';
import type { Options, Result } from '../src/index.ts';
import { accept, read } from './helpers.ts';
import { dice } from './random.ts';
import type { Dice } from './random.ts';

const EXAMPLES = new URL('../../examples/', import.meta.url);
const SECONDS = 15;
const ODD = [
  '0', '1', '4096', '4294967296', '4294967297', '9007199254740991', '9007199254740992', '-1', '1e2', '1.5', 'null',
  'true',
  'NaN', '""', '"0"', '"0.0"', '"all"', '"1/2"', '"0x0"', '"unknown"', '"later"', '"section"', '"\\ud800"',
  '"\\u0000"', '[]', '{}',
  '[{}]', '[0]', '{"at":0,"size":0}', '[{"at":0,"size":4096}]', '"__proto__"',
];
const BYTES = [0x0a, 0x0d, 0x20, 0x22, 0x5c, 0x7b, 0x7d, 0x5b, 0x5d, 0x2c, 0x3a, 0x30, 0x00, 0xff, 0xc3, 0xed];

/** Alters the lines or the bytes of a stream in one place */
function alter(text: string, others: readonly string[], roll: Dice): string {
  const rows = text.split('\n');
  const at = roll(rows.length);
  const row = rows[at] ?? '';
  const values = [...row.matchAll(/:("[^"]*"|\d+|true|false)/g)];
  const value = values[roll(Math.max(values.length, 1))];
  const [found, from] = [value?.[0] ?? ':', value?.index ?? row.indexOf(':')];
  switch (roll(7)) {
    case 0:
      rows.splice(at, 1);
      break;
    case 1:
      rows.splice(at, 0, row);
      break;
    case 2:
      rows.splice(at, 0, others[roll(others.length)] ?? '');
      break;
    case 3:
      [rows[at], rows[roll(rows.length)]] = [rows[roll(rows.length)] ?? '', row];
      break;
    case 4: // Without a field
      rows[at] = row.slice(0, row.lastIndexOf('"', from - 2)) + row.slice(from + found.length).replace(/^,/, '');
      break;
    default:
      rows[at] = `${row.slice(0, from)}:${ODD[roll(ODD.length)]}${row.slice(from + found.length)}`;
  }
  return rows.join('\n');
}

test('altered examples', { timeout: 20_000 }, async () => {
  const end = performance.now() + SECONDS * 1000;
  const names = ['', 'refused/'].flatMap((folder) =>
    readdirSync(new URL(folder, EXAMPLES)).filter((name) => name.endsWith('.utef')).map((name) => folder + name));
  const texts = names.map((name) => readFileSync(new URL(name, EXAMPLES), 'utf8'));
  const others = texts.flatMap((text) => text.split('\n'));
  const data = new Uint8Array(readFileSync(new URL('tree.utef.data', EXAMPLES)));
  const openData = (): Uint8Array[] => [data];
  const { tree } = await accept(readFileSync(new URL('tree.utef', EXAMPLES)), { openData });
  assert.ok(tree !== undefined);
  const held: readonly Options[] = [
    { openData }, { openData, image: tree.image, tree }, { image: await readFileFacts([data]) }, {},
  ];
  const states = (results: readonly Result[]): string => JSON.stringify(results.map((result) =>
    (result.state === 'accepted' ? [result.start.content, result.tree?.items.length, result.found] : result)));

  const counts = { accepted: 0, refused: 0, behind: 0 };
  const seed = 1 + Math.floor(Math.random() * 2 ** 31);
  const roll = dice(seed);
  for (let round = 0; performance.now() < end; round++) {
    let text = texts[roll(texts.length)] ?? '';
    for (let faults = 1 + roll(3); faults > 0; faults--) {
      text = alter(text, others, roll);
    }
    const input = new TextEncoder().encode(text + (roll(10) === 0 ? texts[roll(texts.length)] : ''));
    if (roll(4) === 0 && input.length > 0) {
      input[roll(input.length)] = BYTES[roll(BYTES.length)] ?? 0;
    }
    const options = held[roll(held.length)] ?? {};
    const results = await read(input, options);
    for (const { state } of results) {
      counts[state]++;
    }
    const size = 1 + roll(200);
    assert.equal(states(await read(input, options, size)), states(results), `seed ${seed}, round ${round}`);
    assert.ok(input.length === 0 || results.length > 0);
    // Only the last one can be about something behind the streams, and what is refused has a reason
    results.forEach((result, at) => assert.ok(result.state !== 'behind' || at === results.length - 1));
    assert.ok(results.every((result) => result.state === 'accepted' || result.reason !== ''));
  }
  assert.ok(counts.accepted > 100 && counts.refused > 100 && counts.behind > 10, JSON.stringify(counts));
});

test('random bytes', { timeout: 20_000 }, async () => {
  const roll = dice(1);
  for (let round = 0; round < 20_000; round++) {
    const isText = roll(2) === 0;
    const input = Uint8Array.from({ length: roll(200) }, () => (isText ? BYTES[roll(BYTES.length)] ?? 0 : roll(256)));
    const results = await read(input);
    assert.deepEqual(results.map(({ state }) => state), input.length === 0 ? [] : ['refused']);
  }
});
