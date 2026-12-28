// SPDX-License-Identifier: BSD-2-Clause
// The lines of outcomes, runs and changes, read without a tree
import { test } from 'node:test';
import type { Options } from '../src/index.ts';
import { accept, changed, DONE, GUID, IMAGE, lines, message, OTHER_GUID, range, refused, start } from './helpers.ts';
import type { Fields } from './helpers.ts';

type Case = readonly [Fields, RegExp];

const NEW_IMAGE = { sha256: '3'.repeat(64), size: 5000 };
const SAVED = { ...DONE, new_image: NEW_IMAGE };
const LIST = { list: { form: 'text' } };
const pointer = (at = 0, size = 10): Fields => ({ place: [range(at, size)], type: 'section' });

const outcome = (...some: readonly Fields[]): string => lines(start('outcome', LIST), ...some, SAVED);
const run = (...some: readonly Fields[]): string =>
  lines(start('run'), { kind: 'module', id: 1, role: 'main' }, ...some, DONE);
const changes = (...some: readonly Fields[]): string => lines(start('changes'), ...some, { kind: 'end' });

async function check(make: (line: Fields) => string, good: readonly Fields[], bad: readonly Case[]): Promise<void> {
  for (const line of good) {
    await accept(make(line));
  }
  for (const [line, reason] of bad) {
    await refused(make(line), reason);
  }
}

test('what a line points to lies in the image', async () => {
  const about = (item: Fields): Fields => message({ item });
  const twoRanges = { place: [range(0, 4096), range(2 ** 53 - 1, 2 ** 53 - 1)], type: 'file' };
  await check((line) => lines(start('findings'), line, DONE), [
    about(pointer(0, 4096)), about(pointer(4096, 0)), about(twoRanges), about({ ...pointer(), guid: GUID, more: [] }),
    about({ ...pointer(), line: 1, path: '0.1' }),
  ], [
    [about(pointer(0, 4097)), /beyond the image/], [about(pointer(4097, 0)), /beyond the image/],
    [about(pointer(1, 2 ** 53 - 1)), /beyond the image/], [about({ ...pointer(), type: 'ROM' }), /no fixed name/],
    [about({ ...pointer(), guid: 'x' }), /no GUID/], [about({ ...pointer(), path: '0.01' }), /no path/],
    [about({ ...pointer(), path: 1 }), /has to be a string/], [about({ path: '0' }), /is missing/],
    [about({ place: [], type: 'file' }), /can't be empty/], [message({ item: null }), /has to be an object/],
    [about({ place: Array.from({ length: 33 }, () => range(0, 1)), type: 'file' }), /more than 32/],
  ]);
  const withoutImage = changed(start('run'), { image: undefined });
  await refused(lines(withoutImage, message({ item: pointer() }), DONE), /names no image/);
  await accept(lines(withoutImage, message(), DONE));
});

test('lines of an outcome', async () => {
  const remark = { kind: 'remark', level: 'info', text: 'a' };
  const resolved = { kind: 'resolved', line: 1, items: [pointer()] };
  const question = { kind: 'question', risk: 'recovery', text: 'a', allowed: true };
  const log = { kind: 'log', result: 'packed', text: 'a' };
  const note = { kind: 'note', text: 'a' };
  await check(outcome, [
    remark, { ...remark, level: 'error', line: 1, items: [pointer(), pointer(1)] }, resolved, question, note, message(),
    { ...question, items: [{ item: pointer() }, { text: 'a' }, { item: pointer(), text: 'b' }] },
    { ...note, item: pointer() },
    log, { ...log, item: pointer(), causes: [pointer()], packed_size: 1, written: [range(0, 5000), range(5000, 0)] },
  ], [
    [{ ...remark, level: 'warning' }, /"warning" is not known/], [{ ...remark, line: 0 }, /not from 1/],
    [{ ...remark, items: [] }, /can't be empty/], [changed(remark, { text: undefined }), /"text" is missing/],
    [changed(resolved, { line: undefined }), /"line" is missing/],
    [changed(resolved, { items: undefined }), /"items" is/],
    [{ ...resolved, items: [pointer(), pointer(5000)] }, /beyond the image/],
    [{ ...note, line: 1 }, /"line" can't be here/],
    [{ ...question, risk: 'Fire' }, /no fixed name/], [changed(question, { allowed: undefined }), /"allowed" is/],
    [{ ...question, allowed: 'yes' }, /true or false/], [{ ...question, allowed: false }, /a question is open/],
    [{ ...question, items: [{ more: 1 }] }, /neither an "item" nor a "text"/],
    [{ ...note, module: 1 }, /can't be here/],
    [{ ...log, packed_size: 0 }, /not from 1/], [{ ...log, written: [range(0, 5001), range(0, 1)] }, /ends before it/],
    [{ ...log, written: [range(5001, 0)] }, /ends before it/],
    [{ ...log, causes: [pointer(4097)] }, /beyond the image/],
    [{ ...log, written: [range(2 ** 53 - 1, 2 ** 53 - 1)] }, /ends before it/], [message({ line: 1 }), /can't be here/],
    [{ kind: 'refusal', reason: 'container' }, /there is a refusal/],
  ]);
  for (const line of [{ ...remark, line: 1 }, resolved]) {
    await refused(lines(start('outcome'), line, SAVED), /names no list/);
  }
});

test('the end of an outcome', async () => {
  const end = (exit: string): Fields => ({ kind: 'end', exit, exit_code: 1 });
  const refusal = { kind: 'refusal', reason: 'build', error: 'no-room', missing: 0, ways_out: 'a' };
  const open = { kind: 'question', risk: 'recovery', text: 'a', allowed: false };
  const make = (exit: string) => (line: Fields): string => lines(start('outcome'), line, end(exit));
  await check(make('refused'), [
    refusal, { ...refusal, error: 'size-too-large' },
    { ...refusal, tried: { text: 'a' }, in_the_way: { item: pointer() } },
    { kind: 'refusal', reason: 'other-tree' },
  ], [
    [open, /no line "refusal"/], [{ ...refusal, reason: 'container' }, /only the reason "build"/],
    [{ ...refusal, error: 'other-size' }, /"missing"/], [changed(refusal, { error: undefined }), /"missing"/],
    [{ ...refusal, error: 'no_room' }, /no fixed name/],
    [{ kind: 'refusal', reason: 'build', error: 'needs-version3' }, /only a draft had the error/],
    [{ ...refusal, tried: { other: 1 } }, /tried: it has neither/],
    [{ ...refusal, tried: [{ text: 'a' }] }, /has to be an object/],
    [{ ...refusal, tried: { item: pointer(5000) } }, /beyond/],
    [{ ...refusal, in_the_way: {} }, /in_the_way: it has neither/],
  ]);
  await check(make('open-questions'), [open], [
    [refusal, /no question is open/], [{ ...open, allowed: true }, /no question is open/],
  ]);
  await refused(lines(start('outcome'), open, refusal, end('open-questions')), /there is a refusal/);
  await accept(lines(start('outcome'), open, refusal, end('refused')));
  await check(make('nothing-to-change'), [open, refusal], []);

  const plan = start('outcome', { plan: true });
  await accept(lines(plan, DONE));
  await accept(lines(start('outcome'), SAVED));
  await refused(lines(plan, SAVED), /"new_image" can't be here/);
  await refused(lines(start('outcome'), DONE), /"new_image" is missing/);
  await refused(lines(start('outcome'), { ...end('no-memory'), new_image: NEW_IMAGE }), /"new_image" can't be here/);
  await refused(lines(start('outcome', { plan: false }), SAVED), /can only be true/);
  const log = { kind: 'log', result: 'packed', text: 'a', written: [range(0, 0)] };
  await refused(lines(plan, log, DONE), /no new image/);
});

test('the list that an outcome answers', async () => {
  const [first, other] = ['4'.repeat(64), '5'.repeat(64)];
  const make = (form: string, sha256?: string): string =>
    lines(start('outcome', { list: { form, ...(sha256 === undefined ? {} : { sha256 }) } }), SAVED);
  const list = (streams: number): Options =>
    ({ list: { streams, streamSha256: streams === 0 ? undefined : first, sha256: other } });
  await accept(make('utef', first), list(1));
  await accept(make('utef'), list(1));
  await accept(make('text', other), list(2));
  await accept(make('utef', other)); // Without the list nobody can tell
  await refused(make('utef', other), /another list/, list(1));
  await refused(make('text', first), /another list/, list(1));
  await refused(make('utef', first), /a list of one stream/, list(2));
  await refused(make('utef'), /a list of one stream/, list(2));
  // A builder names no hash if the list has no whole stream
  await refused(make('utef', first), /another list/, list(0));
  await accept(make('utef'), list(0));
  await refused(make('paper'), /not known/);
});

test('lines of a run', async () => {
  const [guid, address] = [GUID, '0x1f'];
  const module = { kind: 'module', id: 2, role: 'needed' };
  const call = { kind: 'call', module: 1, what: 'entry', ending: 'returned', status: '0x0' };
  const stopped = { kind: 'call', module: 1, what: 'entry', ending: 'fault', reason: 'a' };
  const face = { kind: 'interface', change: 'found', guid };
  const variable = { kind: 'variable', module: 1, guid, name: 'Setup', change: 'read' };
  const handler = { kind: 'handler', module: 1, how: 'software', function: address };
  const access = { kind: 'access', module: 1, how: 'run', where: 'buffer', address, size: 0, from: address, times: 1 };
  const [code, hob] = [{ kind: 'code', value: address }, { kind: 'hob', number: 65_535, bytes: '' }];
  const [service, madeUp] = [{ kind: 'service', name: 'Stall', times: 0 }, { kind: 'made-up', text: 'a', times: 1 }];
  const state = { kind: 'state', boot_mode: address, ignored_writes: 0 };
  await check(run, [
    module, { ...module, wanted_for: guid, item: pointer(), text: 'a' }, { ...module, role: 'main' }, call, stopped,
    { ...call, status_name: 'not-found', address }, { ...call, what: 'notification', guid, number: 1 },
    { ...call, what: 'handler' }, { ...call, what: 'handler', guid, number: 2 ** 53 - 1 }, face,
    { ...face, module: 1, provider: 1, function: 0, times: 0 }, variable, { ...variable, bytes: '' }, handler,
    { ...handler, number: 1 }, { ...handler, how: 'guid', guid }, access,
    { ...code, port: '0x80' }, { ...code, code_type: '0x0' },
    hob, { ...hob, module: 1 }, service, { ...service, module: 1 }, madeUp, state, { ...state, buffer: '' },
    message({ module: 1 }), message({ item: pointer() }), { ...call, wanted_for: 1, data_2: null },
  ], [
    [{ ...module, id: 1 }, /another line "module"/], [{ ...module, id: 0 }, /not from 1/],
    [{ ...module, module: 1 }, /can't be/],
    [{ ...module, role: 'main', wanted_for: guid }, /only be there with the role/],
    [{ ...module, role: 'x' }, /not known/],
    [{ ...call, module: 2 }, /no line "module" before/], [{ ...call, reason: 'a' }, /"reason" can't be here/],
    [changed(call, { status: undefined }), /"status" is missing/],
    [changed(stopped, { reason: undefined }), /"reason" is/],
    [{ ...stopped, status: '0x0' }, /"status" can't be here/], [{ ...stopped, status_name: 'a' }, /"status_name"/],
    [{ ...call, guid }, /an entry has no/], [{ ...call, number: 1 }, /an entry has no/],
    [{ ...call, status: 0 }, /string/],
    [{ ...call, what: 'notification' }, /needs a "guid"/], [{ ...face, provider: 2 }, /no line "module" before/],
    [{ ...face, module: 2 }, /no line "module" before/], [changed(face, { guid: undefined }), /"guid" is missing/],
    [{ ...variable, name: '' }, /can't be empty/], [{ ...variable, bytes: '0' }, /no bytes/],
    [{ ...variable, module: 2 }, /no line "module"/], [{ ...handler, how: 'guid' }, /"guid" is missing/],
    [{ ...handler, guid }, /"guid" can't be here/], [{ ...handler, how: 'guid', guid, number: 1 }, /has no "number"/],
    [{ ...handler, function: 1 }, /has to be a string/], [{ ...handler, module: 2 }, /no line "module"/],
    ...Object.keys(access).slice(1).map((name): Case => [changed(access, { [name]: undefined }), /is missing/]),
    [{ ...access, module: 2 }, /no line "module"/], [code, /"port" is missing/],
    [{ ...code, port: '0x80', code_type: '0x0' }, /"port" can't be here/],
    [{ ...code, port: '0x80', type: 1 }, /"type" can't/],
    [{ ...hob, type: 1 }, /"type" can't be here/], [{ ...hob, number: 65_536 }, /not from 0 to 65535/],
    [changed(hob, { bytes: undefined }), /"bytes" is missing/], [{ ...hob, module: 2 }, /no line "module"/],
    [{ ...service, module: 2 }, /no line "module"/], [message({ module: 2 }), /no line "module"/],
    ...[{ ...code, port: '0x80' }, madeUp, state]
      .map((line): Case => [{ ...line, module: 1 }, /"module" can't be here/]),
  ]);
  await refused(run(state, state), /only one line "state"/);
});

test('changes', async () => {
  const guid = GUID;
  const bytes = '00';
  const remove = (item: unknown): Fields => ({ kind: 'change', do: 'remove', item });
  const replace = { kind: 'change', do: 'replace', item: { guid } };
  const insert = { ...replace, do: 'insert', position: 'into' };
  const patch = { kind: 'change', do: 'patch', item: { guid, number: 16 }, patches: [{ find: '4.', write: '..' }] };
  await check(changes, [
    remove({ guid }), remove({ guid, number: 0, which: '1/1' }), remove({ volume: guid, which: 'all' }),
    remove({ region: 'bios', which: '2/3' }), remove({ microcode: '0x0' }), remove({ ...pointer(), guid, path: '9' }),
    remove({ guid, 'x-a': null }), { ...remove({ guid }), 'x-b': [] }, { ...remove({ guid }), do: 'keep' },
    remove({ guid, which: `${2 ** 53 - 1}/${2 ** 53 - 1}` }), { ...replace, bytes, part: 'body' }, { ...insert, bytes },
    { ...replace, file: 'a/b', sha256: IMAGE.sha256 }, { ...insert, file: 'a', size: 2 ** 32 }, patch,
    { ...patch, item: pointer(), patches: [{ offset: 2 ** 53 - 1, write: 'ff', 'x-a': 1 }] },
  ], [
    [remove({}), /none of the six forms/], [remove({ path: '0' }), /none of the six forms/], [remove('0'), /an object/],
    [remove({ number: 1 }), /none of the six/], [remove({ which: 'all' }), /none of the six/],
    [remove(undefined), /"item" is/],
    [remove({ guid, region: 'bios' }), /"region" can't/], [remove({ volume: guid, number: 1 }), /"number" can't/],
    [remove({ guid, path: '0' }), /"path" can't/], [remove({ ...pointer(), which: 'all' }), /"which" can't be here/],
    [remove({ ...pointer(), number: 1 }), /"number" can't/], [remove({ ...pointer(), path: '' }), /no path/],
    [remove({ place: [{ ...range(0, 1), more: 1 }], type: 'file' }), /"more" can't be here/],
    [remove({ region: 'unknown' }), /not known/], [remove({ region: 'BIOS' }), /not known/],
    [remove({ guid: 'a' }), /no GUID/],
    [remove({ microcode: '906ea' }), /no address/], [remove({ guid, section: 1 }), /"section" can't be here/],
    ...['', 'All', '0/1', '2/1', '1', '1/', '01/1', '1/1 ', '-1/1', `1/${2 ** 53}`, 1, { number: 1, of: 2 }]
      .map((which): Case => [remove({ guid, which }), /which: /]),
    [{ ...remove({ guid }), more: 1 }, /"more" can't be here/], [{ ...remove({ guid }), do: 'move' }, /not known/],
    [{ ...remove({ guid }), bytes }, /"bytes" can't be here/], [{ ...remove({ guid }), part: 'body' }, /"part" can't/],
    [replace, /"file" is missing/], [{ ...replace, bytes, file: 'a' }, /both/],
    [{ ...replace, bytes, size: 1 }, /only be/],
    [{ ...replace, bytes, position: 'into' }, /"position" can't/], [{ ...replace, bytes, part: 'tail' }, /not known/],
    [{ ...replace, bytes: '' }, /no bytes/], [{ ...replace, file: '../a' }, /file: /],
    [{ ...replace, file: 'a', size: 2 ** 33 }, /size/],
    [{ ...insert, bytes, position: undefined }, /"position" is missing/],
    [{ ...insert, bytes, place: 'into' }, /"place" can't/],
    [{ ...insert, bytes, part: 'body' }, /"part" can't/], [{ ...patch, item: { guid } }, /only a section/],
    [{ ...patch, item: { ...pointer(), type: 'file' } }, /only a section/],
    [{ ...patch, patches: undefined }, /"patches" is/],
    [{ ...patch, patches: [] }, /can't be empty/], [{ ...patch, patches: [{ find: '00' }] }, /"write" is missing/],
    [{ ...patch, patches: [{ write: '00' }] }, /either "find" or "offset"/], [{ ...patch, bytes }, /"bytes" can't/],
    [{ ...patch, patches: [{ find: '00', offset: 0, write: '00' }] }, /either "find" or "offset"/],
    [{ ...patch, patches: [{ at: 0, write: '00' }] }, /"at" can't be here/], [message(), /can't be in a stream/],
  ]);
  await refused(lines(start('changes', { more: 1 }), { kind: 'end' }), /"more" can't be here/);
  const long = 'a'.repeat(20_000);
  await refused(changes({ ...remove({ guid }), [long]: 1 }), /"a{40}\.\.\." can't be here/);
  await refused(changes(remove({ guid, [long]: 1 })), /item: the field "a{40}\.\.\." can't be here/);
  await accept(changes({ ...remove({ guid, [`x-${long}`]: 1 }), [`x-${long}`]: 1 }));
  await refused(lines(start('changes', { image: { ...IMAGE, more: 1 } }), { kind: 'end' }), /image: the field "more"/);
  await refused(lines(start('changes'), { kind: 'end', more: 1 }), /"more" can't be here/);
  await refused(lines(start('changes'), DONE), /can't be "done" in changes/);
  await refused(lines(start('changes'), { kind: 'end', exit: 'no-memory' }), /wasn't finished/);
  await refused(lines(start('changes'), { kind: 'end', exit_code: 0 }), /only be there with "exit"/);
  const alone = changed(start('changes'), { image: undefined, program: undefined, program_version: undefined });
  await accept(lines(alone, remove({ guid }), { kind: 'end', 'x-a': 1 }));
  await accept(lines(alone, { kind: 'end' }));
  await refused(lines({ ...alone, program: 'a' }, { kind: 'end' }), /only be there together/);
  await refused(lines(alone, remove(pointer()), { kind: 'end' }), /names no image/);
  await refused(changes({ ...replace, file: 'a' }), /has no folder/, { hasFolder: false });
});

test('limits of patches', async () => {
  const patch = (count: number, find = '00'): Fields => ({
    kind: 'change', do: 'patch', item: { guid: OTHER_GUID, number: 16 },
    patches: Array.from({ length: count }, () => ({ find, write: '00' })),
  });
  const many = (count: number, one: Fields): Fields[] => Array.from({ length: count }, () => one);
  await accept(changes(...many(64, patch(64))));
  await refused(changes(...many(64, patch(64)), patch(1)), /line 66: the stream has more than 4096 patches/);
  await refused(changes(patch(65)), /more than 64 entries/);
  await accept(changes(...many(4, patch(64, '00'.repeat(4096)))));
  await refused(changes(...many(4, patch(64, '00'.repeat(4096))), patch(1)), /more than 1048576 bytes/);
  await refused(changes(patch(1, '00'.repeat(4097))), /more than 4096 bytes/);
});
