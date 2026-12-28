// SPDX-License-Identifier: BSD-2-Clause
// How to look for the names of a stream. Some engines make the hash of a very long string only out of its length. When
// one is looked for in a map, even in a small one, they compare it with all in the memory that are as long and were
// looked for before. So no string of a stream gets into a map, or is looked for, without a limit for its length.
import { Sha256 } from './sha256.ts';

const encoder = new TextEncoder();

/** What stands for a text in a map: the text itself, or a real hash of one with more characters than this */
export function hashIfLonger(text: string, most: number): string {
  if (text.length <= most) {
    return text;
  }
  const hash = new Sha256();
  hash.update(encoder.encode(text));
  return `\ud800${hash.hex()}`; // Begins with half a character, as no text of a stream does
}

/** Fixed names, to look for one of a stream in them. One that is longer than all of them is none of them */
export class Known<T extends string = string> {
  private readonly names: ReadonlyMap<string, T>;
  private readonly longest: number;

  constructor(names: readonly T[]) {
    this.names = new Map(names.map((name) => [name, name]));
    this.longest = Math.max(...names.map(({ length }) => length));
  }

  has(name: string): boolean {
    return this.find(name) !== undefined;
  }

  /** The name as the list has it, or undefined. One of a stream can keep the engine from giving up its whole line */
  find(name: string): T | undefined {
    return name.length > this.longest ? undefined : this.names.get(name);
  }
}
