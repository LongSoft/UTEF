// SPDX-License-Identifier: BSD-2-Clause
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { fileName } from '../src/file-name.ts';
import * as forms from '../src/forms.ts';
import type { Form } from '../src/forms.ts';
import type { JsonValue } from '../src/json.ts';
import { range } from '../src/objects.ts';
import { reasonOf } from '../src/refusal.ts';

function check(form: Form<unknown>, good: readonly JsonValue[], bad: readonly JsonValue[]): void {
  const take = (value: JsonValue) => (): void => {
    form(value, false);
  };
  for (const value of good) {
    assert.equal(reasonOf(take(value)), undefined, String(value).slice(0, 100));
  }
  for (const value of [...bad, null, [], new Map<string, JsonValue>()]) {
    assert.notEqual(reasonOf(take(value)), undefined, String(value).slice(0, 100));
  }
}

test('numbers', () => {
  check(forms.whole(), [0, 1, 2 ** 53 - 1], ['0', true, '']);
  check(forms.whole(1, 255), [1, 255], [0, 256]);
  check(forms.flag, [true, false], [0, 'true']);
  check(forms.yes, [true], [false, 1]);
});

test('names, GUIDs, hashes and addresses', () => {
  const words = ['a', 'dxe-driver', '16-bit', '0'];
  check(forms.fixedName, words, ['', '-', 'a-', '-a', 'a--b', 'A', 'a_b', 'a b', 'a\n', 1]);
  check(forms.messageCode, ['VOL-012', 'no-version', '1'], ['', 'VOL-', '-1', 'a--b', 'VOL_1', '\u00e4', 'a\n']);
  check(forms.oneOf(['done', 'refused']), ['done'], ['Done', '', 'constructor', '__proto__', 'done ', 1]);
  check(forms.guid, ['000000A1-1111-4111-8111-0000000000A1'], [
    '', '000000a1-1111-4111-8111-0000000000a1', '000000A1-1111-4111-8111-0000000000A',
    '{000000A1-1111-4111-8111-0000000000A1}',
    '000000A1-1111-4111-8111-0000000000A1\n', '000000A11111-4111-8111-0000000000A1-',
  ]);
  check(forms.sha256, ['0a'.repeat(32)], ['0A'.repeat(32), '0a'.repeat(31), '0a'.repeat(33), `${'0a'.repeat(32)}\n`]);
  check(forms.address, ['0x0', '0x1f', '0xffffffffffffffff'], [
    '0x', '0', '0x00', '0x01', '0x1F', '0X1f', '1f', '0x10000000000000000', '0x1f\n', '-0x1', 31,
  ]);
});

test('bytes', () => {
  check(forms.bytes, ['00', '0001ff', '0f'.repeat(500_000)], ['', '0', '000', '0G', 'FF', '4.', '00 ', '0x00', 0]);
  check(forms.bytesOrNone, ['', '00'], ['0', 'FF']);
  check(forms.digits, ['00', '4.', '..', '.f'], ['', '.', '...', 'F.', '4,']);
});

test('a text has up to 65,536 characters, whatever number of code units or bytes these take', () => {
  const pair = '\u{1f600}';
  check(forms.text, ['a', ' ', '\0', 'a'.repeat(65_536), pair.repeat(65_536), '\u00e9'.repeat(65_536)], [
    '', 'a'.repeat(65_537), pair.repeat(65_537), `a${pair.repeat(65_536)}`, 'a'.repeat(1_000_000), 1, true,
  ]);
});

test('paths', () => {
  const longest = '9007199254740991';
  const good = ['0', '0.0.1', '1.0', `0.${longest}`, `${`${longest}.`.repeat(127)}${longest}`, `${'0.'.repeat(127)}0`];
  check(forms.path, good, [
    '', '.', '0.', '.0', '0..1', '00', '0.01', '0.-1', '0.a', '0 ', '0.9007199254740992', '0.99999999999999999',
    '0.'.repeat(128) + '0', '0.'.repeat(500_000), 0,
  ]);
  assert.deepEqual(forms.path('0.12.3'), [0, 12, 3]);
});

test('lists and objects', () => {
  const one = new Map<string, JsonValue>([['at', 0], ['size', 1]]);
  const three = [one, one, one];
  check(forms.listOf(range, 3), [[one], three], [[one, 1], [three], [...three, one], one]);
  const withMore = new Map(one).set('more', null);
  const withOwn = new Map(one).set('x-more', null);
  const take = (value: JsonValue, strict: boolean) => reasonOf(() => {
    range(value, strict);
  });
  assert.equal(take(withMore, false), undefined);
  assert.match(take(withMore, true) ?? '', /"more" can't be here/);
  assert.equal(take(withOwn, true), undefined);
  assert.match(take(new Map([['at', 0]]), false) ?? '', /"size" is missing/);
  const withNull = new Map<string, JsonValue>([['at', 0], ['size', null]]);
  assert.match(take(withNull, false) ?? '', /size: it has to be a number/);
});

test('names of payload files', () => {
  check(fileName, [
    'a', 'A file.bin', 'a/b.bin', 'new files/Another.ffs', '.hidden', '..a', 'a..b', 'x.NUL', 'COM0', 'COM10',
    'COM1a', 'NULL',
    'conin', ' nul', 'nul_', 'a/..b', '\u00e9', '\u4e00', '\u{1f600}', 'n\u0131l', 'co\u0144', '\u00a0', 'a\u2028b',
    'a'.repeat(255), '\u00e9'.repeat(127), `${'a/'.repeat(2047)}ab`,
  ], [
    '', '/', '/a', 'a/', 'a//b', '.', '..', '../a', 'a/..', 'a/./b', 'a.', 'a ', 'a /b', '...', ' ', '. .', 'a\\b',
    'a:b', 'C:',
    'a\0', 'a\nb', '\u007f', 'a\u0085b', '\u009f', 'NUL', 'nul', 'Con', 'prn.txt', 'aux.a.b', 'nul .txt',
    'nul. .txt', 'COM1',
    'lpt9.x', 'COM\u00b9', 'com\u00b2.txt', 'LPT\u00b3', 'CONIN$', 'conout$.a', 'clock$', 'a/NUL/b', 'a/nul.b',
    'a'.repeat(256), '\u00e9'.repeat(128), `${'a/'.repeat(2047)}abc`, 'e\u0301', 'a\u200bb', '\ufeffa', 'a\u{e0020}',
  ]);
});

test('the format characters of Unicode are those that the text of the format lists', () => {
  // From spec/utef.md, Changes. If the tables of the engine get new ones, both have to be looked at
  const listed: readonly (readonly [number, number])[] = [
    [0xad, 0xad], [0x600, 0x605], [0x61c, 0x61c], [0x6dd, 0x6dd], [0x70f, 0x70f], [0x890, 0x891], [0x8e2, 0x8e2],
    [0x180e, 0x180e], [0x200b, 0x200f], [0x202a, 0x202e], [0x2060, 0x2064], [0x2066, 0x206f], [0xfeff, 0xfeff],
    [0xfff9, 0xfffb], [0x110bd, 0x110bd], [0x110cd, 0x110cd], [0x13430, 0x1343f], [0x1bca0, 0x1bca3],
    [0x1d173, 0x1d17a],
    [0xe0001, 0xe0001], [0xe0020, 0xe007f],
  ];
  const isListed = (code: number): boolean => listed.some(([from, to]) => code >= from && code <= to);
  const other = [];
  for (let code = 0; code <= 0x10ffff; code++) {
    if (/\p{Cf}/u.test(String.fromCodePoint(code)) !== isListed(code)) {
      other.push(code.toString(16));
    }
  }
  assert.deepEqual(other, []);
});
