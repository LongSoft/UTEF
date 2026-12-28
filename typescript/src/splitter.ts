// SPDX-License-Identifier: BSD-2-Clause

export const LONGEST_LINE = 1_048_576;

const LINE_FEED = 0x0a;
const CARRIAGE_RETURN = 0x0d;
const OPEN = 0x7b;
const CLOSE = 0x7d;

/** A line as it came, before anything reads it */
export interface RawLine {
  /** Without the line feed, and empty if the line is over the limit. The bytes only hold until the next one comes */
  readonly bytes: Uint8Array;
  /** The size with the line feed */
  readonly size: number;
  readonly isTooLong: boolean;
  /** What is wrong with its frame: the first and the last byte, a carriage return, or no line feed */
  readonly fault: string | undefined;
}

/** Cuts pieces of any size into lines. Only a line feed ends one, and a line over the limit is not kept */
export class Splitter {
  private readonly take: (line: RawLine) => void;
  /** The beginning of a line that the pieces so far don't end */
  private buffer = new Uint8Array(4096);
  /** The size of the line so far, also if the buffer doesn't have it */
  private length = 0;
  private first = -1;
  private last = -1;
  private hasReturn = false;

  constructor(take: (line: RawLine) => void) {
    this.take = take;
  }

  /** The caller can use the memory of the piece again afterwards. Stops early if "isDone" says so */
  push(piece: Uint8Array, isDone: () => boolean): void {
    let from = 0;
    while (from < piece.length && !isDone()) {
      const end = piece.indexOf(LINE_FEED, from);
      const part = piece.subarray(from, end < 0 ? piece.length : end);
      const isWhole = end >= 0 && this.length === 0;
      if (!isWhole) {
        this.keep(part);
      }
      this.look(part);
      if (end < 0) {
        return;
      }
      this.emit(isWhole ? part : this.buffer.subarray(0, this.length), true);
      from = end + 1;
    }
  }

  /** What stands behind the last line feed is a line too, but one with a fault */
  finish(): void {
    if (this.length > 0) {
      this.emit(this.buffer.subarray(0, this.length), false);
    }
  }

  private look(part: Uint8Array): void {
    if (part.length > 0) {
      this.first = this.length === 0 ? part[0] ?? -1 : this.first;
      this.last = part.at(-1) ?? -1;
      this.length += part.length;
      this.hasReturn ||= part.includes(CARRIAGE_RETURN);
    }
  }

  private keep(part: Uint8Array): void {
    const length = this.length + part.length;
    if (length > LONGEST_LINE) {
      return; // Nobody reads this line
    }
    if (length > this.buffer.length) {
      const larger = new Uint8Array(Math.max(length, 2 * this.buffer.length));
      larger.set(this.buffer);
      this.buffer = larger;
    }
    this.buffer.set(part, this.length);
  }

  private emit(bytes: Uint8Array, hasEnd: boolean): void {
    const isTooLong = this.length > LONGEST_LINE;
    const line = {
      bytes: isTooLong ? new Uint8Array() : bytes,
      size: this.length + (hasEnd ? 1 : 0),
      isTooLong,
      fault: this.fault(hasEnd),
    };
    this.length = 0;
    this.first = -1;
    this.last = -1;
    this.hasReturn = false;
    this.take(line);
  }

  private fault(hasEnd: boolean): string | undefined {
    if (!hasEnd) {
      return 'the last line has no line feed';
    }
    if (this.hasReturn) {
      return 'the line has a carriage return';
    }
    if (this.first !== OPEN || this.last !== CLOSE) {
      return this.length === 0 ? 'the line is empty' : 'the line doesn\'t begin with { and end with }';
    }
    return undefined;
  }
}
