// SPDX-License-Identifier: BSD-2-Clause
// What stands before, between, in and behind streams, and the limits
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { accept, bytesOf, cut, DONE, item, lines, message, read, refused, root, start, statesOf } from './helpers.ts';
import { readStreams } from '../src/index.ts';

const GOOD = lines(start('findings'), message(), DONE);
/** Refused for its content only */
const BAD = lines(start('findings'), message({ level: 'loud' }), DONE);

test('an empty input has no streams', async () => {
  assert.deepEqual(await read(''), []);
});

test('streams are read one by one, and a refused one spares the others', async () => {
  assert.equal(await statesOf(GOOD + GOOD), 'accepted accepted');
  assert.equal(await statesOf(GOOD + BAD + GOOD), 'accepted refused accepted');
  assert.equal(await statesOf(lines({ kind: 'start' }, '{"a":NaN}', DONE) + GOOD), 'refused accepted');
});

test('whatever is in front of the first start refuses all', async () => {
  for (const first of ['{}', '{"kind":"end"}', '{"kind":"message"}', '', ' ', 'text', '{"kind":"start","kind":"start"}',
    '{"kind":"Start"}', '{"kind":["start"]}', '{"x":1e2}', '\ufeff', '\r']) {
    assert.equal(await statesOf(`${first}\n${GOOD}`), 'refused', first);
  }
  for (const first of ['\ufeff', ' ', '\n', '\r\n', '\0']) {
    assert.equal(await statesOf(first + GOOD), 'refused', JSON.stringify(first));
  }
  assert.equal(await statesOf('{"kind":"start"}'), 'refused'); // No line feed, so it is no line of a stream
  assert.equal(await statesOf(' '), 'refused');
});

test('what is no start behind an end is only a warning, and no stream begins behind it', async () => {
  for (const garbage of [
    '{}\n', '\n', ' \n', 'text\n', 'text', '{', '{}', '\r\n', '\r', '{"kind":"end"}\n', '{"x":1e2}\n',
    '{"kind":"start","x":1.5}\n', '{"kind":"start"}', '\ufeff', `{"x":"${'a'.repeat(1_048_576)}"}\n`,
  ]) {
    assert.equal(await statesOf(GOOD + garbage), 'accepted behind', JSON.stringify(garbage.slice(0, 50)));
    assert.equal(await statesOf(BAD + garbage + GOOD), 'refused behind', JSON.stringify(garbage.slice(0, 50)));
  }
});

test('a broken frame or a start in a stream refuses all behind it', async () => {
  const [first = '', second = '', last = ''] = GOOD.split('\n');
  for (const fault of [
    '', ' ', `${second} `, ` ${second}`, `${second}\r`, second.replace(',', ',\r'), '\ufeff{}', first, '[]',
    `{"x":"${'a'.repeat(1_048_576)}\r"}`, '{"kind":"start"}',
  ]) {
    assert.equal(await statesOf(lines(first, fault, last) + GOOD), 'refused', fault.slice(0, 50));
    // Also in a stream that is refused already
    assert.equal(await statesOf(GOOD + lines(first, '{}', fault, last) + GOOD), 'accepted refused', fault.slice(0, 50));
  }
  // An end that can't be trusted is none, so the next start stands in the stream
  assert.equal(await statesOf(lines(first, '{"kind":"end","exit":"done","exit_code":0,"x":-1}') + GOOD), 'refused');
  // One with a wrong value is an end
  assert.equal(await statesOf(lines(first, '{"kind":"end","exit":"later"}') + GOOD), 'refused accepted');
});

test('a carriage return only counts as itself, not as its escape', async () => {
  await accept(lines(start('findings'), message({ text: 'a\r\nb\u2028\u0085c' }), DONE));
});

test('a stream that is cut off anywhere is refused', async () => {
  const all = bytesOf(GOOD);
  for (let size = 1; size < all.length; size++) {
    assert.equal(await statesOf(all.subarray(0, size)), 'refused', `${size} bytes`);
    assert.equal(await statesOf(new Uint8Array([...all, ...all.subarray(0, size)])),
      size <= GOOD.indexOf('\n') ? 'accepted behind' : 'accepted refused', `${size} bytes behind another stream`);
  }
});

test('pieces of any size make no difference', async () => {
  const tree = lines(start('tree'), root(), message({ text: '\u00e9\u4e00\u{1f600}' }), DONE);
  const input = bytesOf(`${GOOD}${tree}${BAD}${GOOD}x`);
  const expected = await read(input);
  assert.equal(expected.map(({ state }) => state).join(' '), 'accepted accepted refused accepted behind');
  for (let size = 1; size < 300; size++) {
    assert.deepEqual(await read(input, {}, size), expected, `pieces of ${size} bytes`);
  }
});

test('the memory of a piece can be used again', async () => {
  const input = bytesOf(GOOD.repeat(50));
  const buffer = new Uint8Array(100);
  const pieces = function* (): Generator<Uint8Array> {
    for (const piece of cut(input, 100)) {
      buffer.set(piece);
      yield buffer.subarray(0, piece.length);
      buffer.fill(0x20);
    }
  };
  let count = 0;
  for await (const result of readStreams(pieces())) {
    assert.equal(result.state, 'accepted');
    count++;
  }
  assert.equal(count, 50);
});

test('a line has up to 1,048,576 bytes without its line feed', async () => {
  const line = (size: number, letter: string): string => {
    const empty = JSON.stringify(message({ 'x-a': '' }));
    const count = (size - empty.length) / bytesOf(letter).length;
    return empty.replace('"x-a":""', `"x-a":"${letter.repeat(count)}"`);
  };
  for (const letter of ['a', '\u00e9']) {
    const size = bytesOf(line(1_048_576, letter)).length;
    assert.ok(size > 1_048_574);
  }
  await accept(lines(start('findings'), line(1_048_576, 'a'), DONE));
  await refused(lines(start('findings'), line(1_048_577, 'a'), DONE), /line 2: the line has more than 1048576 bytes/);
  assert.equal(await statesOf(lines(start('findings'), line(1_100_000, '\u00e9'), DONE) + GOOD), 'refused accepted');
  assert.deepEqual(await read(lines(start('findings'), line(1_048_577, 'a'), DONE), {}, 7),
    await read(lines(start('findings'), line(1_048_577, 'a'), DONE)));
});

test('a stream has up to 1,000,000 lines, with start and end', async () => {
  const make = (count: number): string => lines(start('findings')) + lines(message()).repeat(count - 2) + lines(DONE);
  await accept(make(1_000_000));
  assert.equal(await statesOf(make(1_000_001) + GOOD), 'refused accepted');
});

test('a stream has up to 268,435,456 bytes, with line feeds', async () => {
  const filler = bytesOf(lines(message({ 'x-a': 'a'.repeat(1_000_000) })));
  const make = function* (total: number): Generator<Uint8Array> {
    const [first, last] = [bytesOf(lines(start('findings'))), bytesOf(lines(DONE))];
    let left = total - first.length - last.length;
    yield first;
    for (; left > 2 * filler.length; left -= filler.length) {
      yield filler;
    }
    for (const size of [Math.floor(left / 2), Math.ceil(left / 2)]) {
      yield bytesOf(lines(message({ 'x-a': 'a'.repeat(size - lines(message({ 'x-a': '' })).length) })));
    }
    yield last;
    yield bytesOf(GOOD);
  };
  for (const [size, state] of [[268_435_456, 'accepted'], [268_435_457, 'refused']] as const) {
    const states: string[] = [];
    for await (const result of readStreams(make(size))) {
      states.push(result.state);
    }
    assert.deepEqual(states, [state, 'accepted'], `${size} bytes`);
  }
});

test('many long names of fields take no longer than as long values', async () => {
  // Engines can compare such a name with all others in the memory, and that includes those that a test makes itself. So
  // this makes no objects with them
  const [count, name] = [8000, 'a'.repeat(16_400)];
  const secondsFor = async (field: (row: number) => string): Promise<number> => {
    const line = (row: number): string => `{"kind":"message","level":"info","code":"a","text":"a",${field(row)}}\n`;
    const make = function* (): Generator<Uint8Array> {
      yield bytesOf(lines(start('findings')));
      for (let row = 0; row < count; row++) {
        yield bytesOf(line(row));
      }
      yield bytesOf(lines(DONE));
    };
    const begin = performance.now();
    for await (const result of readStreams(make(), { keepsLines: true })) {
      assert.ok(result.state === 'accepted' && result.lines.length === count + 2);
    }
    return (performance.now() - begin) / 1000;
  };
  const asValues = await secondsFor((row) => `"x":"${name}${row}"`);
  const asNames = await secondsFor((row) => `"${name}${row}":"x"`);
  assert.ok(asNames < 10 * asValues + 2, `${asNames} seconds, and ${asValues} for values`);
});

test('a problem stands directly behind the start, and only the end behind it', async () => {
  const problem = { kind: 'problem', text: 'The image can\'t be read' };
  const ended = { kind: 'end', exit: 'wrong-file', exit_code: 5 };
  const withoutImage = { ...start('findings'), image: undefined };
  for (const content of ['tree', 'findings', 'outcome', 'run']) {
    const { problem: said } = await accept(lines({ ...withoutImage, content }, problem, ended));
    assert.equal(said, problem.text);
    await accept(lines(start(content), problem, ended));
    await refused(lines(start(content), problem, DONE), /can't be "done" after a "problem"|"new_image" is missing/);
  }
  await refused(lines(start('findings'), message(), problem, ended), /directly behind/);
  await refused(lines(start('findings'), problem, problem, ended), /only the "end"/);
  await refused(lines(start('findings'), problem, message(), ended), /only the "end"/);
  await refused(lines(start('changes'), problem, { kind: 'end' }), /wasn't finished/);
  await refused(lines(start('changes'), problem, ended), /wasn't finished/);
  await refused(lines(start('findings'), { kind: 'problem' }, ended), /"text" is missing/);
  for (const exit of ['refused', 'open-questions']) {
    await refused(lines(start('outcome'), problem, { ...ended, exit }), /"exit" is/);
  }
});

test('start and end', async () => {
  const body = [message(), DONE] as const;
  const bad: readonly (readonly [Record<string, unknown>, RegExp])[] = [
    [{ format: 'UTEF' }, /format/], [{ format: undefined }, /no format/], [{ version: 0 }, /not from 1/],
    [{ version: 2 }, /newer/], [{ version: '1' }, /has to be a number/],
    [{ version: undefined }, /"version" is missing/],
    [{ content: 'items' }, /not known/], [{ content: undefined }, /"content" is missing/],
    [{ program: undefined }, /only be there together/], [{ program_version: undefined }, /only be there together/],
    [{ program: undefined, program_version: undefined }, /are missing/], [{ program: '' }, /can't be empty/],
    [{ image: undefined }, /names no image/], [{ image: {} }, /is missing/], [{ image: null }, /has to be an object/],
    [{ image: { sha256: '1'.repeat(64), size: 4_294_967_297 } }, /is not from 0 to 4294967296/],
    [{ data: { sha256: '1'.repeat(64), size: 4096 } }, /only a tree/], [{ list: { form: 'utef' } }, /only an outcome/],
    [{ plan: true }, /only an outcome/], [{ line: 1 }, /can't be here/], [{ module: 1 }, /can't be here/],
    [{ new_image: 1 }, /can't be here/], [{ continues: 1 }, /can't be here/], [{ alignment: 1 }, /can't be here/],
  ];
  for (const [changes, reason] of bad) {
    await refused(lines({ ...start('findings'), ...changes }, ...body), reason);
  }
  await accept(lines(start('findings', { made_with: null, 'x-a': [], exit: 1, number: 'a' }), ...body));
  for (const [end, reason] of [
    [{ kind: 'end' }, /have to be there/], [{ kind: 'end', exit: 'done' }, /have to be there/],
    [{ kind: 'end', exit_code: 0 }, /have to be there/], [{ ...DONE, exit: 'finished' }, /not known/],
    [{ ...DONE, new_image: { sha256: '1'.repeat(64), size: 1 } }, /can't be here/],
    [{ ...DONE, image: 1 }, /can't be here/],
  ] as const) {
    await refused(lines(start('findings'), end), reason);
  }
  await accept(lines(start('findings'), message(), { ...DONE, exit: 'no-memory' })); // What was found stands
  await refused(lines(start('tree'), root(), { ...DONE, exit: 'no-memory' }), /wasn't finished/);
});

test('kinds of lines', async () => {
  const others = [
    ['findings', 'item'], ['findings', 'note'], ['tree', 'change'], ['tree', 'constructor'],
    ['outcome', 'module'], ['outcome', '__proto__'], ['run', 'remark'], ['run', 'toString'], ['changes', 'message'],
  ] as const;
  for (const [content, kind] of others) {
    await refused(lines(start(content), { kind }, DONE), /line 2: a line of the kind/);
  }
  await refused(lines(start('run'), { text: 'a' }, DONE), /"kind" is missing/);
  await refused(lines(start('run'), { kind: 1 }, DONE), /kind: it has to be a string/);
  await refused(lines(start('findings'), message({ module: 1 }), DONE), /"module" can't be here/);
  await refused(lines(start('tree'), root(), message({ line: 1 }), DONE), /"line" can't be here/);
  await accept(lines(start('findings'), message({ status: 1, number: null, at: 'x', 'x-line': {} }), DONE));
});

test('at most one stream of an input has a data file', async () => {
  const data = { sha256: '0'.repeat(64), size: 4096 };
  const tree = (more: Record<string, unknown>): string => lines(start('tree', more), root(), DONE);
  const results = await read(tree({ data }) + tree({}) + tree({ data }));
  assert.deepEqual(results.map((result) => ('reason' in result ? result.reason : result.state)),
    ['line 1: there is no data file', 'accepted', 'line 1: a stream before this one has "data" too']);
  // A start counts also if its stream is refused, and whatever its "data" is
  const [, second] = await read(lines(start('findings', { data: 1 }), DONE) + tree({ data }));
  assert.match(second?.state === 'refused' ? second.reason : '', /a stream before/);
});

test('lines are only kept if somebody wants them', async () => {
  const padding = item('0.0', 'padding', 0, [0, 1], { subtype: 'zero' });
  const input = lines(start('tree'), root({ 'x-a': [null] }), padding, DONE);
  assert.equal((await accept(input)).lines.length, 0);
  const { lines: kept, tree } = await accept(input, { keepsLines: true });
  assert.equal(kept.length, 4);
  assert.deepEqual(kept[(tree?.root?.line ?? 0) - 1]?.get('x-a'), [null]);
});
