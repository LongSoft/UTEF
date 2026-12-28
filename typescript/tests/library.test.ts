// SPDX-License-Identifier: BSD-2-Clause
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readdirSync, readFileSync } from 'node:fs';
import { test } from 'node:test';
import { namesSource } from '../make-names.ts';
import { Sha256 } from '../src/index.ts';
import type { Bytes, Hash } from '../src/index.ts';
import { accept, cut, DONE, item, lines, range, refused, root, start } from './helpers.ts';

const text = (name: string): string => readFileSync(new URL(name, import.meta.url), 'utf8');

test('names.ts fits the schema', () => {
  assert.equal(text('../src/names.ts'), namesSource(text('../../schema/utef.schema.json')),
    'Run make-names.ts, as the schema has changed');
});

test('the library needs nothing that only Node has', () => {
  for (const name of readdirSync(new URL('../src', import.meta.url))) {
    const source = text(`../src/${name}`);
    for (const [, from] of source.matchAll(/from '([^']+)'/g)) {
      assert.match(from ?? '', /^\.\/[a-z0-9-]+\.ts$/, `${name} takes something from ${from}`);
    }
    assert.doesNotMatch(source, /\b(?:process|Buffer|require|globalThis)\b[.(]/, name);
  }
});

test('the data file is compared with what the stream says', async () => {
  const hash = (bytes: Uint8Array): string => createHash('sha256').update(bytes).digest('hex');
  const all = Uint8Array.from({ length: 5000 }, (_, at) => at & 0xff);
  const image = { sha256: hash(all.subarray(0, 4096)), size: 4096 };
  const data = { sha256: hash(all), size: all.length };
  const packed = item('0.0', 'section', 0, [0, 9], {
    subtype: 'raw', number: 25, packing: 'lzma', inner: range(4096, 904),
  });
  const make = (more: Record<string, unknown>): string =>
    lines(start('tree', { image, data, ...more }), root(), packed, DONE);
  for (const size of [1, 904, 4096, 4097, 5000]) {
    await accept(make({}), { openData: () => cut(all, size) });
  }
  const cases: readonly (readonly [string, RegExp, () => Bytes | undefined])[] = [
    [make({}), /there is no data file/, () => undefined],
    [make({}), /has more than 5000 bytes/, () => [all, all]],
    [make({}), /has 4999 bytes and not 5000/, () => [all.subarray(1)]],
    [make({}), /has another SHA-256/, () => [all.map((byte) => byte ^ 1)]],
    [make({ image: { ...image, sha256: hash(all) } }), /doesn't begin with the image/, () => [all]],
    [make({}), /can't be read: no such file/, () => {
      throw new Error('no such file');
    }],
  ];
  for (const [input, reason, openData] of cases) {
    await refused(input, reason, { openData });
  }
  // Without anything beside the stream there is no data file either
  await refused(make({}), /there is no data file/);
  let hashes = 0;
  const newHash = (): Hash => {
    hashes++;
    return new Sha256();
  };
  await accept(make({}), { openData: () => [all], newHash });
  assert.equal(hashes, 2);
});

test('SHA-256 is that of Node, in pieces of any size', () => {
  const data = Uint8Array.from({ length: 5000 }, (_, at) => (at * 31 + (at >> 7)) & 0xff);
  const expected = (bytes: Uint8Array): string => createHash('sha256').update(bytes).digest('hex');
  for (let size = 0; size < 200; size++) {
    const hash = new Sha256();
    hash.update(data.subarray(0, size));
    assert.equal(hash.hex(), expected(data.subarray(0, size)), `${size} bytes`);
  }
  for (const size of [1, 3, 55, 63, 64, 65, 127, 128, 1000]) {
    const hash = new Sha256();
    for (const piece of cut(data, size)) {
      hash.update(piece);
      hash.update(new Uint8Array());
    }
    assert.equal(hash.hex(), expected(data), `pieces of ${size} bytes`);
  }
});
