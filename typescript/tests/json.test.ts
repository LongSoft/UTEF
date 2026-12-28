// SPDX-License-Identifier: BSD-2-Clause
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { parseLine } from '../src/json.ts';
import type { JsonValue } from '../src/json.ts';
import { reasonOf } from '../src/refusal.ts';
import { bytesOf } from './helpers.ts';

/** The value of a field x that is written like this */
function valueOf(text: string): JsonValue | undefined {
  return parseLine(bytesOf(`{"x":${text}}`)).get('x');
}

function reasonFor(line: string | Uint8Array): string {
  return reasonOf(() => {
    parseLine(bytesOf(line));
  }) ?? 'nothing';
}

test('values that are allowed', () => {
  const values: readonly (readonly [string, JsonValue])[] = [
    ['0', 0], ['10', 10], ['9007199254740991', 2 ** 53 - 1], ['true', true], ['false', false], ['null', null],
    ['""', ''], ['[]', []], ['[1,"a",[]]', [1, 'a', []]], ['{}', new Map()], [' \t[ 1\t, 2 ] ', [1, 2]],
    ['"\\u0041\\n\\/\\\\\\"\\b\\f\\r\\t"', 'A\n/\\"\b\f\r\t'],
    ['"\\ud83d\\ude00"', '\u{1f600}'], ['"\u{1f600}"', '\u{1f600}'],
    ['"\u007f\u0085\u2028\u2029"', '\u007f\u0085\u2028\u2029'], ['"\ufeffa"', '\ufeffa'], ['"\\u0000"', '\0'],
    ['"a\\u0062c"', 'abc'],
  ];
  for (const [text, value] of values) {
    assert.deepEqual(valueOf(text), value, text);
  }
});

test('numbers are plain whole numbers up to 2^53 - 1', () => {
  for (const text of ['-1', '-0', '+1', '1.0', '1.5', '1e2', '1E2', '1e-2', '0.0', '0e0', '.5', '1.', '-', '1e']) {
    assert.match(reasonFor(`{"x":${text}}`), /is not allowed|stands where/, text);
  }
  for (const text of ['00', '01', '007']) {
    assert.match(reasonFor(`{"x":${text}}`), /a 0 too many/, text);
  }
  for (const text of ['9007199254740992', '9007199254740993', '18446744073709551616', '9'.repeat(400_000)]) {
    assert.match(reasonFor(`{"x":${text}}`), /larger than 2\^53 - 1/, text.slice(0, 30));
  }
  assert.match(reasonFor('{"x-a":[{"b":-5}]}'), /-5 is not allowed/); // In fields that are skipped too
});

test('no field is there twice, whatever its name and however it is written', () => {
  for (const text of [
    '{"a":1,"a":2}', '{"a":1,"\\u0061":2}', '{"x":{"b":1,"b":1}}', '{"x":[{"":1,"":1}]}',
    '{"__proto__":1,"__proto__":2}',
    '{"\u{1f600}":1,"\\ud83d\\ude00":2}',
  ]) {
    assert.match(reasonFor(text), /is there twice/, text);
  }
  const object = parseLine(bytesOf('{"__proto__":{"a":1},"constructor":2,"hasOwnProperty":3,"e\u0301":4,"\u00e9":5}'));
  assert.equal(object.size, 5);
  assert.deepEqual(object.get('__proto__'), new Map([['a', 1]]));
  assert.equal(object.get('toString'), undefined);
});

test('very long names are like all others', () => {
  const long = 'a'.repeat(20_000);
  const names = ['first', `${long}1`, 'a', `${long}2`, `${long}\u{1f600}`, `${long}`, 'last'];
  const object = parseLine(bytesOf(`{${names.map((name, at) => `"${name}":${at}`).join(',')}}`));
  const entries = names.map((name, at): [string, number] => [name, at]);
  // It is a map in every way, with the names in their order
  assert.ok(object instanceof Map);
  assert.equal(object.size, names.length);
  assert.deepEqual([...object], entries);
  assert.deepEqual([[...object.entries()], [...object.keys()], [...object.values()]],
    [entries, names, names.map((_, at) => at)]);
  const each: unknown[] = [];
  object.forEach((value, name, map) => each.push([name, value, map === object]));
  assert.deepEqual(each, entries.map((entry) => [...entry, true]));
  assert.deepEqual(new Map(object), new Map(entries));
  assert.deepEqual(names.map((name) => object.get(name)), names.map((_, at) => at));
  assert.ok(names.every((name) => object.has(name)));
  assert.deepEqual([object.get(`${long}3`), object.has(`${long}3`), object.has('b')], [undefined, false, false]);
  object.set(`${long}1`, 'new').set(`${long}3`, 'more');
  assert.deepEqual([...object.keys()], [...names, `${long}3`]);
  assert.deepEqual([object.delete(`${long}1`), object.delete(`${long}1`), object.delete('a')], [true, false, true]);
  assert.deepEqual([...object.keys()], ['first', ...names.slice(3), `${long}3`]);
  object.clear();
  assert.deepEqual([object.size, [...object]], [0, []]);

  assert.match(reasonFor(`{"${long}":1,"b":2,"${long}":3}`), /"a{40}\.\.\." is there twice/);
  assert.match(reasonFor(`{"b":1,"${long}":{"${long}":1},"\\u0061${long.slice(1)}":3}`), /is there twice/);
  assert.match(reasonFor(`{"b":1,"${long}":1,"b":3}`), /"b" is there twice/);
  assert.equal(reasonFor(`{"${long}":{"${long}":[{"${long}":1},{"${long}":1}]}}`), 'nothing');
});

test('strings have whole characters and no bare control characters', () => {
  for (const text of [
    '\\ud800', '\\udc00', '\\ud800a', '\\ud800\\u0041', '\\udc00\\ud800', '\\udc00\\udc00', '\\ud83d\\n',
    '\\ud83d\\ud83d',
  ]) {
    assert.match(reasonFor(`{"x":"${text}"}`), /half a character/, text);
  }
  for (let code = 0; code < 0x20; code++) {
    assert.match(reasonFor(`{"x":"${String.fromCharCode(code)}"}`), /control character/, String(code));
  }
  for (const text of ['\\x', '\\', '\\u12', '\\u12g4', '\\U0041', '\\u 123', '\\\'']) {
    assert.match(reasonFor(`{"x":"${text}"}`), /escape|no end/, text);
  }
  assert.match(reasonFor('{"x":"abc}'), /no end/);
});

test('bytes that are no UTF-8 are refused, also in a field that is skipped', () => {
  const faults = [[0xff], [0xc3], [0xc0, 0x80], [0xed, 0xa0, 0x80], [0xf4, 0x90, 0x80, 0x80], [0xe2, 0x82], [0x80]];
  for (const fault of faults) {
    const line = Uint8Array.from([...bytesOf('{"x-a":"'), ...fault, ...bytesOf('"}')]);
    assert.match(reasonFor(line), /no UTF-8/, String(fault));
  }
});

test('the grammar has no extensions', () => {
  for (const text of [
    '{"x":1,}', '{,}', '{"x":[1,]}', '{"x":[,1]}', '{"x" 1}', '{"x":}', '{x:1}', "{'x':1}", '{"x":\'a\'}',
    '{"x":1 "y":2}',
    '{"x":NaN}', '{"x":Infinity}', '{"x":-Infinity}', '{"x":nul}', '{"x":True}', '{"x":truefalse}', '{"x":1}}',
    '{"x":1} ',
    '{"x":1}{"y":2}', '{"x":/**/1}', '{"x":1}//', '{"x":1\u00a0}', '{\u000b"x":1}', '\ufeff{"x":1}', ' {"x":1}', '[1]',
    '1', '',
    '{"x":[1}', '{"x":{"y":1]}', '{', '{"x"', '{"x":', '{"x":1', '{"x":0x10}', '{"x":1_000}', '{"x":undefined}',
    '{1:2}',
  ]) {
    assert.notEqual(reasonFor(text), 'nothing', text);
  }
});

test('64 objects and lists can lie in each other, and no more', () => {
  const nested = (depth: number): string => `{"x":${'['.repeat(depth - 1)}${']'.repeat(depth - 1)}}`;
  const objects = (depth: number): string => `${'{"x":'.repeat(depth - 1)}{}${'}'.repeat(depth - 1)}`;
  for (const make of [nested, objects]) {
    assert.equal(reasonFor(make(64)), 'nothing');
    assert.match(reasonFor(make(65)), /more than 64 deep/);
    assert.match(reasonFor(make(300_000)), /more than 64 deep/);
  }
  // Depth is not a count: many that lie beside each other are fine
  assert.equal(reasonFor(`{"x":[${'[],{},'.repeat(100_000)}0]}`), 'nothing');
});
