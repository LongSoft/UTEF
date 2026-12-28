// SPDX-License-Identifier: BSD-2-Clause
// The token rules of the format. JSON.parse can't be used: it keeps the last of two equal fields, takes 1e2 and half a
// surrogate pair, and has no limit for the depth.
import { hashIfLonger } from './known.ts';
import { refuse, show } from './refusal.ts';

/** Objects are maps, so that a field named __proto__ or constructor is like any other */
export type JsonObject = Map<string, JsonValue>;
export type JsonValue = string | number | boolean | null | JsonValue[] | JsonObject;

export const LARGEST_NUMBER = Number.MAX_SAFE_INTEGER; // 2^53 - 1
export const DEEPEST_NESTING = 64;
const LONGEST_KEY = 1024;

const QUOTE = 0x22;
const COMMA = 0x2c;
const POINT = 0x2e;
const DIGIT_0 = 0x30;
const DIGIT_9 = 0x39;
const COLON = 0x3a;
const OPEN_LIST = 0x5b;
const BACKSLASH = 0x5c;
const CLOSE_LIST = 0x5d;
const OPEN_OBJECT = 0x7b;
const CLOSE_OBJECT = 0x7d;

const ESCAPES = new Map([
  ['"', '"'], ['\\', '\\'], ['/', '/'], ['b', '\b'], ['f', '\f'], ['n', '\n'], ['r', '\r'], ['t', '\t'],
]);

/** An object with long names. From outside it is a map like any other, but it has the hashes of these names as keys */
class LongNamed extends Map<string, JsonValue> {
  /** The long names, by their hashes */
  private readonly names = new Map<string, string>();

  constructor(before: JsonObject) {
    super();
    before.forEach((value, name) => this.set(name, value));
  }

  override get(name: string): JsonValue | undefined {
    return super.get(hashIfLonger(name, LONGEST_KEY));
  }

  override has(name: string): boolean {
    return super.has(hashIfLonger(name, LONGEST_KEY));
  }

  override set(name: string, value: JsonValue): this {
    const key = hashIfLonger(name, LONGEST_KEY);
    if (name.length > LONGEST_KEY) {
      this.names.set(key, name);
    }
    return super.set(key, value);
  }

  override delete(name: string): boolean {
    const key = hashIfLonger(name, LONGEST_KEY);
    this.names.delete(key);
    return super.delete(key);
  }

  override clear(): void {
    this.names.clear();
    super.clear();
  }

  override *keys(): MapIterator<string> {
    for (const key of super.keys()) {
      yield this.names.get(key) ?? key;
    }
  }

  override *entries(): MapIterator<[string, JsonValue]> {
    for (const [key, value] of super.entries()) {
      yield [this.names.get(key) ?? key, value];
    }
  }

  override [Symbol.iterator](): MapIterator<[string, JsonValue]> {
    return this.entries();
  }

  override forEach(each: (value: JsonValue, name: string, object: JsonObject) => void, that?: unknown): void {
    for (const [name, value] of this) {
      each.call(that, value, name, this);
    }
  }
}

// Without ignoreBOM the decoder would drop a byte order mark, and with it a fault
const decoder = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true });

/** Reads the bytes of a line, without its line feed. Throws a Refusal if a token rule is broken */
export function parseLine(bytes: Uint8Array): JsonObject {
  let text: string;
  try {
    text = decoder.decode(bytes);
  } catch {
    refuse('the line is no UTF-8');
  }
  return new Parser(text).line();
}

class Parser {
  private readonly text: string;
  private at = 0;

  constructor(text: string) {
    this.text = text;
  }

  line(): JsonObject {
    if (this.code() !== OPEN_OBJECT) {
      refuse('a line has to be an object');
    }
    const object = this.object(1);
    if (this.at !== this.text.length) {
      refuse(`there is something behind the object: ${show(this.text.slice(this.at))}`);
    }
    return object;
  }

  private code(): number {
    return this.at < this.text.length ? this.text.charCodeAt(this.at) : -1;
  }

  /** Goes over spaces and tabs, the only ones allowed between tokens, and returns what comes then */
  private next(): number {
    let code = this.code();
    while (code === 0x20 || code === 0x09) {
      this.at++;
      code = this.code();
    }
    return code;
  }

  // The depth is limited, so these functions can call each other without filling up the stack
  private value(depth: number): JsonValue {
    const code = this.next();
    if (code === QUOTE) {
      return this.string();
    }
    if (code === OPEN_OBJECT) {
      return this.object(depth + 1);
    }
    if (code === OPEN_LIST) {
      return this.list(depth + 1);
    }
    if (code >= DIGIT_0 && code <= DIGIT_9) {
      return this.number();
    }
    if (this.text.startsWith('true', this.at)) {
      this.at += 4;
      return true;
    }
    if (this.text.startsWith('false', this.at)) {
      this.at += 5;
      return false;
    }
    if (this.text.startsWith('null', this.at)) {
      this.at += 4;
      return null;
    }
    return this.unexpected('a value');
  }

  private object(depth: number): JsonObject {
    this.enter(depth);
    let object: JsonObject = new Map();
    if (this.next() === CLOSE_OBJECT) {
      this.at++;
      return object;
    }
    for (;;) {
      if (this.next() !== QUOTE) {
        this.unexpected('the name of a field');
      }
      const name = this.string();
      if (this.next() !== COLON) {
        this.unexpected('a colon');
      }
      this.at++;
      if (name.length > LONGEST_KEY && !(object instanceof LongNamed)) {
        object = new LongNamed(object);
      }
      const { size } = object;
      object.set(name, this.value(depth));
      if (object.size === size) {
        refuse(`the field ${show(name)} is there twice`);
      }
      if (this.closes(CLOSE_OBJECT)) {
        return object;
      }
    }
  }

  private list(depth: number): JsonValue[] {
    this.enter(depth);
    const list: JsonValue[] = [];
    if (this.next() === CLOSE_LIST) {
      this.at++;
      return list;
    }
    for (;;) {
      list.push(this.value(depth));
      if (this.closes(CLOSE_LIST)) {
        return list;
      }
    }
  }

  private enter(depth: number): void {
    if (depth > DEEPEST_NESTING) {
      refuse(`objects and lists are more than ${DEEPEST_NESTING} deep`);
    }
    this.at++;
  }

  /** Takes a comma, or the end of the object or list. Then it returns true */
  private closes(end: number): boolean {
    const code = this.next();
    if (code !== end && code !== COMMA) {
      this.unexpected(`a comma or ${String.fromCharCode(end)}`);
    }
    this.at++;
    return code === end;
  }

  private number(): number {
    const from = this.at;
    let value = 0;
    let code = this.code();
    while (code >= DIGIT_0 && code <= DIGIT_9) {
      // Exact up to the limit, and a larger number never rounds to one that is within it
      value = value * 10 + (code - DIGIT_0);
      if (value > LARGEST_NUMBER) {
        refuse('a number is larger than 2^53 - 1');
      }
      this.at++;
      if (value === 0 && this.code() >= DIGIT_0 && this.code() <= DIGIT_9) {
        refuse('a number begins with a 0 too many');
      }
      code = this.code();
    }
    if (code === POINT || code === 0x65 || code === 0x45) {
      refuse(`the number ${this.text.slice(from, from + 20).replace(/[^0-9.eE+-].*/s, '')} is not allowed`);
    }
    return value;
  }

  private string(): string {
    const { text } = this;
    let from = ++this.at;
    let before = '';
    for (;;) {
      const code = this.code();
      if (code === QUOTE) {
        const last = text.slice(from, this.at++);
        return before === '' ? last : before + last;
      }
      if (code === BACKSLASH) {
        before += text.slice(from, this.at) + this.escape();
        from = this.at;
      } else if (code >= 0x20) {
        this.at++;
      } else {
        refuse(code < 0 ? 'a string has no end' : 'a control character in a string is not escaped');
      }
    }
  }

  private escape(): string {
    const letter = this.text.charAt(this.at + 1);
    if (letter !== 'u') {
      this.at += 2;
      return ESCAPES.get(letter) ?? refuse(`there is no escape \\${show(letter).slice(1, -1)}`);
    }
    const unit = this.unit();
    if (unit < 0xd800 || unit > 0xdfff) {
      return String.fromCharCode(unit);
    }
    const second = unit < 0xdc00 && this.text.startsWith('\\u', this.at) ? this.unit() : 0;
    if (second < 0xdc00 || second > 0xdfff) {
      refuse('an escape is only half a character');
    }
    return String.fromCharCode(unit, second);
  }

  /** Takes an escape \uXXXX */
  private unit(): number {
    const digits = this.text.slice(this.at + 2, this.at + 6);
    if (digits.length < 4 || /[^0-9A-Fa-f]/.test(digits)) {
      refuse('an escape \\u needs four hex digits');
    }
    this.at += 6;
    return Number.parseInt(digits, 16);
  }

  private unexpected(wanted: string): never {
    const code = this.next();
    if (code < 0) {
      refuse(`the line ends where ${wanted} is needed`);
    }
    const word = /^[-+.\w]+/.exec(this.text.slice(this.at, this.at + 24))?.[0];
    if (word !== undefined && /^[-+.]?\d/.test(word)) {
      refuse(`the number ${word} is not allowed`);
    }
    return refuse(`${show(word ?? this.text.charAt(this.at))} stands where ${wanted} is needed`);
  }
}
