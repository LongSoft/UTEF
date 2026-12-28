// SPDX-License-Identifier: BSD-2-Clause
// The command, with files in a folder of its own. ../../tests/run.py asks it about the examples.
import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { after, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { DONE, GUID, item, lines, message, range, root, start } from './helpers.ts';
import type { Fields } from './helpers.ts';

const COMMAND = fileURLToPath(new URL('../utef-check.ts', import.meta.url));
const folder = mkdtempSync(join(tmpdir(), 'utef-check-'));
after(() => rmSync(folder, { recursive: true }));

const sha256 = (...bytes: readonly (string | Uint8Array)[]): string =>
  bytes.reduce((hash, some) => hash.update(some), createHash('sha256')).digest('hex');

function write(name: string, bytes: string | Uint8Array): string {
  writeFileSync(join(folder, name), bytes);
  return name;
}

/** Runs the command in the folder. Gives its exit code, and its answers without the reasons */
function run(...words: readonly string[]): Promise<{ code: number; said: unknown[]; text: string }> {
  return new Promise((resolve) => {
    const child = execFile('node', [COMMAND, ...words], { cwd: folder, timeout: 20_000 }, (_error, output) => {
      const said = output.split('\n').filter((line) => line !== '').map((line): unknown => {
        const read: Fields = JSON.parse(line);
        return 'reason' in read ? { ...read, reason: typeof read['reason'] } : read;
      });
      resolve({ code: child.exitCode ?? -1, said, text: output });
    });
  });
}

const bytes = Uint8Array.from({ length: 4096 }, (_, at) => at % 251);
const inner = Uint8Array.from({ length: 100 }, (_, at) => at);
const image = { sha256: sha256(bytes), size: bytes.length };
const data = { sha256: sha256(bytes, inner), size: bytes.length + inner.length };
const items = [root(), item('0.0', 'section', 0, [4, 96], {
  subtype: 'raw', number: 25, packing: 'lzma', inner: range(4096, 100),
})];
const about = message({ item: { place: [range(0, 5)], type: 'section' } });

write('image.bin', bytes);
write('other.bin', inner);
write('tree.utef', lines(start('tree', { image, data }), ...items, DONE));
write('tree.utef.data', Buffer.concat([bytes, inner]));
write('plain.utef', lines(start('tree', { image }), ...items, DONE));
write('findings.utef', lines(start('findings', { image }), about, DONE));
write('empty.utef', '');
write('bad.utef', '{}\n');

const FOUND = { accepted: true, content: 'findings', found: [{ line: 2, items: ['0.0'] }] };
const READ = { accepted: true, content: 'findings' };
const TREE = { accepted: true, content: 'tree', items: 2 };
const REFUSED = { accepted: false, reason: 'string' };

test('what comes out for good and bad files', async () => {
  const cases: readonly (readonly [words: string, code: number, said: unknown[]])[] = [
    ['tree.utef', 0, [TREE]],
    ['--data tree.utef.data plain.utef', 0, [TREE]],
    ['--data tree.utef.data tree.utef', 0, [TREE]],
    ['--data image.bin tree.utef', 1, [REFUSED]],
    ['--data missing tree.utef', 1, [REFUSED]],
    ['--data . tree.utef', 1, [REFUSED]],
    ['--data missing findings.utef', 0, [READ]],
    ['findings.utef', 0, [READ]],
    ['--tree tree.utef findings.utef', 0, [FOUND]],
    ['--tree plain.utef --image image.bin findings.utef', 0, [FOUND]],
    ['--tree plain.utef findings.utef', 1, [REFUSED]], // A tree, but no image
    ['--tree tree.utef --no-image findings.utef', 1, [REFUSED]],
    ['--no-image findings.utef', 0, [READ]],
    ['--image image.bin findings.utef', 0, [READ]],
    ['--image other.bin findings.utef', 1, [REFUSED]],
    ['--image other.bin tree.utef', 1, [REFUSED]],
    ['empty.utef', 0, []],
    ['bad.utef', 1, [REFUSED]],
  ];
  for (const [words, code, said] of cases) {
    const answer = await run(...words.split(' '));
    assert.deepEqual([answer.code, answer.said], [code, said], words);
  }
});

test('what ends the command with 2 and without an answer', async () => {
  for (const words of [
    '', 'missing', '.', '--what tree.utef', 'tree.utef tree.utef', '--tree', 'tree.utef --data', '--no-image',
    '--image image.bin --no-image findings.utef', '--data a --data b findings.utef', '--many --many findings.utef',
    '--tree missing findings.utef', '--tree bad.utef findings.utef', '--tree empty.utef findings.utef',
    '--tree findings.utef findings.utef', '--tree tree.utef --image other.bin findings.utef', '--image . findings.utef',
    '--image missing findings.utef', '--list missing findings.utef', '--list . findings.utef', '--many missing',
  ]) {
    const { code, text } = await run(...words.split(' ').filter((word) => word !== ''));
    assert.deepEqual([code, text], [2, ''], words);
  }
});

test('many files, with an empty line behind each', async () => {
  write('two.utef', lines(start('findings', { image }), about, DONE).repeat(2) + 'x');
  write('names', 'findings.utef\nmissing\nempty.utef\n.\n\nbad.utef\ntwo.utef\ntree.utef\n');
  const { code, text } = await run('--tree', 'tree.utef', '--many', 'names');
  assert.equal(code, 0);
  assert.equal(text.replace(/[^\n]+/g, 'x'), ['x\n', '', '', '', '', 'x\n', 'x\nx\nx\n', 'x\n'].join('\n') + '\n');
  assert.match(text, /\{"behind":"[^"]+"\}/);
});

test('files that nobody reads to their end are closed', async () => {
  // Node ends the program if it finds an open file that nothing refers to, which takes some garbage to happen
  write('early.utef', `${lines(start('findings', { image }), about, DONE)}x\n${'{"kind":"start"}\n'.repeat(1000)}`);
  write('names', 'early.utef\nbad.utef\ntree.utef\n'.repeat(400));
  const { code, said } = await run('--tree', 'tree.utef', '--many', 'names');
  assert.deepEqual([code, said.length], [0, 1600]);
});

test('the list that an outcome answers', async () => {
  const list = lines({ kind: 'start', format: 'utef', version: 1, content: 'changes' }, { kind: 'end' });
  const outcome = (name: string, more: Fields): string => write(name, lines(start('outcome', { image, list: more }), {
    ...DONE, new_image: image,
  }));
  write('list', list);
  write('list-and-more', `${list}garbage\n{"kind":"start"}\n`);
  write('list-twice', list + list);
  write('list-cut', list.slice(0, -1));
  write('list.txt', 'keep 0.1\n');
  outcome('utef', { form: 'utef', sha256: sha256(list) });
  outcome('utef-without', { form: 'utef' });
  outcome('text', { form: 'text', sha256: sha256('keep 0.1\n') });
  outcome('text-of-utef', { form: 'text', sha256: sha256(list + list) });
  for (const [name, file, code] of [
    ['list', 'utef', 0], ['list-and-more', 'utef', 0], ['list-twice', 'utef', 1], ['list-cut', 'utef', 1],
    ['list.txt', 'utef', 1],
    ['list', 'utef-without', 0], ['list-twice', 'utef-without', 1], ['list-cut', 'utef-without', 0],
    ['list.txt', 'text', 0], ['list', 'text', 1], ['list-twice', 'text-of-utef', 0],
  ] as const) {
    assert.equal((await run('--list', name, file)).code, code, `${file} for ${name}`);
  }
});

test('a stream from a pipe has no folder for payload files', { skip: process.platform === 'win32' }, async () => {
  const change = { kind: 'change', do: 'insert', position: 'into', item: { volume: GUID } };
  const list = (more: Fields): string => lines(start('changes'), { ...change, ...more }, { kind: 'end' });
  write('with-file', list({ file: 'a.bin' }));
  write('with-bytes', list({ bytes: '00' }));
  const piped = (name: string): Promise<number> => new Promise((resolve) => {
    const child = execFile('/bin/sh', ['-c', `cat ${name} | node "$0" /dev/stdin`, COMMAND], { cwd: folder }, () => {
      resolve(child.exitCode ?? -1);
    });
  });
  assert.equal((await run('with-file')).code, 0);
  assert.equal(await piped('with-bytes'), 0);
  assert.equal(await piped('with-file'), 1);
});

test('a data file that is a pipe is refused without waiting for it', async () => {
  await new Promise((resolve) => {
    execFile('mkfifo', [join(folder, 'pipe')], resolve);
  });
  const { code, said } = await run('--data', 'pipe', 'tree.utef');
  assert.deepEqual([code, said], [1, [REFUSED]]);
});
