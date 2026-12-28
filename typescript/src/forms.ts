// SPDX-License-Identifier: BSD-2-Clause
// The forms of values. None of the patterns repeats a group, as such a pattern can fill up the stack of the engine if a
// text is long.
import { LARGEST_NUMBER } from './json.ts';
import type { JsonValue } from './json.ts';
import { Known } from './known.ts';
import { Refusal, refuse, show } from './refusal.ts';

/**
 * Reads a value, or refuses it. "Strict" is what holds in a stream of changes: there an unknown field is refused, in
 * the objects inside of a line too.
 */
export type Form<T> = (value: JsonValue, strict: boolean) => T;

export const LONGEST_TEXT = 65_536;
export const LARGEST_FILE = 4_294_967_296;
const LONGEST_PATH = 128;
const LONGEST_ROW = 16; // Digits of 2^53 - 1

export function string(value: JsonValue): string {
  return typeof value === 'string' ? value : refuse('it has to be a string');
}

export function flag(value: JsonValue): boolean {
  return typeof value === 'boolean' ? value : refuse('it has to be true or false');
}

/** Only the value true */
export function yes(value: JsonValue): true {
  return value === true ? value : refuse('it can only be true');
}

/** A number of this range. The parser lets only whole numbers through */
export function whole(least = 0, most = LARGEST_NUMBER): Form<number> {
  return (value) => {
    if (typeof value !== 'number') {
      return refuse('it has to be a number');
    }
    return value >= least && value <= most ? value : refuse(`${value} is not from ${least} to ${most}`);
  };
}

/** Whether a string has more characters than this. Half of a surrogate pair doesn't get here */
function isLonger(text: string, most: number): boolean {
  if (text.length <= most) {
    return false;
  }
  if (text.length > 2 * most) {
    return true;
  }
  let pairs = 0;
  for (let at = 0; at < text.length; at++) {
    const unit = text.charCodeAt(at);
    if (unit >= 0xd800 && unit <= 0xdbff) {
      pairs++;
    }
  }
  return text.length - pairs > most;
}

export function text(value: JsonValue): string {
  const read = string(value);
  if (read === '') {
    refuse('a text can\'t be empty');
  }
  return isLonger(read, LONGEST_TEXT) ? refuse(`a text has more than ${LONGEST_TEXT} characters`) : read;
}

/** Whether these are words with a hyphen between two of them, all out of the characters of the pattern's class */
function areWords(name: string, others: RegExp): boolean {
  return name !== '' && !others.test(name) && !name.startsWith('-') && !name.endsWith('-') && !name.includes('--');
}

/** Any fixed name, also one that this reader doesn't know */
export function fixedName(value: JsonValue): string {
  const read = string(value);
  return areWords(read, /[^a-z0-9-]/) ? read : refuse(`${show(read)} is no fixed name`);
}

/** One of these fixed names. Any other is refused */
export function oneOf<const T extends string>(names: readonly T[]): Form<T> {
  const known = new Known(names);
  return (value) => {
    const read = string(value);
    return known.find(read) ?? refuse(`${show(read)} is not known`);
  };
}

/** One of these fixed names or, outside of changes, any other one. That one comes back as it was written */
export function oneOfOrNew(names: readonly string[]): Form<string> {
  const [known, onlyKnown] = [new Known(names), oneOf(names)];
  return (value, strict) => (strict ? onlyKnown(value, strict) : known.find(string(value)) ?? fixedName(value));
}

export function messageCode(value: JsonValue): string {
  const read = string(value);
  return areWords(read, /[^A-Za-z0-9-]/) ? read : refuse(`${show(read)} is no code of a message`);
}

function matching(pattern: RegExp, what: string): Form<string> {
  return (value) => {
    const read = string(value);
    return pattern.test(read) ? read : refuse(`${show(read)} is no ${what}`);
  };
}

export const guid = matching(
  /^[0-9A-F]{8}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{12}$/, 'GUID in capital letters');
export const sha256 = matching(/^[0-9a-f]{64}$/, 'SHA-256 in lower-case hex digits');
export const address = matching(/^0x(?:0|[1-9a-f][0-9a-f]{0,15})$/, 'address such as "0x1f"');

/** Pairs of hex digits. "Others" is what none of the characters may be */
function pairs(others: RegExp, canBeEmpty: boolean): Form<string> {
  return (value) => {
    const read = string(value);
    if (read === '' && !canBeEmpty) {
      refuse('there are no bytes');
    }
    return read.length % 2 === 0 && !others.test(read) ? read : refuse(`${show(read)} are no bytes`);
  };
}

export const bytes = pairs(/[^0-9a-f]/, false);
export const bytesOrNone = pairs(/[^0-9a-f]/, true);
/** The bytes of a patch, where a . stands for a digit that can be any */
export const digits = pairs(/[^0-9a-f.]/, false);

/** The rows of a path */
export function path(value: JsonValue): number[] {
  const read = string(value);
  if (read.length > LONGEST_PATH * (LONGEST_ROW + 1)) {
    refuse('a path is too long');
  }
  const rows = read.split('.').map((row) =>
    (/^(?:0|[1-9][0-9]{0,15})$/.test(row) ? Number(row) : refuse(`${show(read)} is no path`)));
  if (rows.length > LONGEST_PATH) {
    refuse(`a path has more than ${LONGEST_PATH} rows`);
  }
  return rows.some((row) => row > LARGEST_NUMBER) ? refuse('a row of a path is larger than 2^53 - 1') : rows;
}

/** A list that isn't empty */
export function listOf<T>(form: Form<T>, most = Number.POSITIVE_INFINITY): Form<T[]> {
  return (value, strict) => {
    if (!Array.isArray(value)) {
      return refuse('it has to be a list');
    }
    if (value.length === 0 || value.length > most) {
      refuse(value.length === 0 ? 'a list can\'t be empty' : `a list has more than ${most} entries`);
    }
    const read: T[] = [];
    for (const one of value) {
      try {
        read.push(form(one, strict));
      } catch (fault) {
        throw fault instanceof Refusal ? fault.inside(`entry ${read.length + 1}`) : fault;
      }
    }
    return read;
  };
}
