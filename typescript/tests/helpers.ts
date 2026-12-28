// SPDX-License-Identifier: BSD-2-Clause
import assert from 'node:assert/strict';
import { readStreams } from '../src/index.ts';
import type { Accepted, Options, Result } from '../src/index.ts';

export type Fields = Record<string, unknown>;

export const IMAGE = { sha256: '1'.repeat(64), size: 4096 };
export const GUID = '000000A1-1111-4111-8111-0000000000A1';
export const OTHER_GUID = '000000A2-1111-4111-8111-0000000000A2';
export const DONE = { kind: 'end', exit: 'done', exit_code: 0 };

/** Lines of a stream out of objects. A text is taken as it is */
export function lines(...all: readonly (Fields | string)[]): string {
  return all.map((line) => `${typeof line === 'string' ? line : JSON.stringify(line)}\n`).join('');
}

export function start(content: string, more: Fields = {}): Fields {
  return {
    kind: 'start', format: 'utef', version: 1, content, program: 'Example', program_version: '1.0', image: IMAGE,
    ...more,
  };
}

/** An object without the fields that are undefined in the changes */
export function changed(object: Fields, changes: Fields): Fields {
  return Object.fromEntries(Object.entries({ ...object, ...changes }).filter(([, value]) => value !== undefined));
}

export const range = (at: number, size: number): { at: number; size: number } => ({ at, size });

/** A line "item". "Spaces" are the ranges of its place before the last one, and "from" is where the last one begins */
export function item(path: string, type: string, at: number, sizes: readonly number[], more: Fields = {}): Fields {
  const { spaces = [], from = at, ...others } = more;
  const [header = 0, body = 0, tail = 0] = sizes;
  const place = [...(Array.isArray(spaces) ? spaces : []), { at: from, size: header + body + tail }];
  return { kind: 'item', path, type, at, header, body, ...(tail > 0 ? { tail } : {}), place, ...others };
}

export const root = (more: Fields = {}): Fields =>
  item('0', 'image', 0, [0, IMAGE.size], { subtype: 'uefi', name: 'UEFI image', ...more });

export const message = (more: Fields = {}): Fields =>
  ({ kind: 'message', level: 'info', code: 'example', text: 'A text', ...more });

/** The bytes in pieces of this size */
export function* cut(bytes: Uint8Array, size: number): Generator<Uint8Array, void, void> {
  for (let at = 0; at < bytes.length; at += size) {
    yield bytes.subarray(at, at + size);
  }
}

export const bytesOf = (input: string | Uint8Array): Uint8Array =>
  (typeof input === 'string' ? new TextEncoder().encode(input) : input);

export async function read(input: string | Uint8Array, options: Options = {}, size = 65_536): Promise<Result[]> {
  const results: Result[] = [];
  for await (const result of readStreams(cut(bytesOf(input), size), options)) {
    results.push(result);
  }
  return results;
}

/** The states of the results in short, such as "accepted refused" */
export async function statesOf(input: string | Uint8Array, options: Options = {}): Promise<string> {
  return (await read(input, options)).map(({ state }) => state).join(' ');
}

/** Reads an input that has to be one good stream */
export async function accept(input: string | Uint8Array, options: Options = {}): Promise<Accepted> {
  const [result, ...others] = await read(input, options);
  assert.equal(result?.state === 'accepted' ? undefined : result?.reason ?? 'nothing', undefined);
  assert.equal(others.length, 0);
  assert.ok(result?.state === 'accepted');
  return result;
}

/** Reads an input that has to be one refused stream, for this reason */
export async function refused(input: string | Uint8Array, reason: RegExp, options: Options = {}): Promise<void> {
  const [result, ...others] = await read(input, options);
  assert.equal(result?.state, 'refused', `${String(input).slice(0, 2000)}\n${reason} was to be the reason`);
  assert.match(result?.state === 'refused' ? result.reason : '', reason);
  assert.equal(others.length, 0);
}
