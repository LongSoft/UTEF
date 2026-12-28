// SPDX-License-Identifier: BSD-2-Clause
// Cuts the input into streams. Only the frame of a line and its kind count here, whatever else the stream says.
import { parseLine } from './json.ts';
import type { JsonObject } from './json.ts';
import { Refusal } from './refusal.ts';
import { LONGEST_LINE, Splitter } from './splitter.ts';
import type { RawLine } from './splitter.ts';

/** What happens to the streams of an input, in this order */
export interface StreamHandler {
  /** A stream begins */
  start(line: JsonObject, raw: RawLine): void;
  /** Another line of it, or why there is nothing to be read in it, which refuses only this stream */
  line(line: JsonObject | string, raw: RawLine): void;
  /** Its line "end" */
  end(line: JsonObject, raw: RawLine): void;
  /** The stream is broken. It is refused, with everything behind it. That can also be before any "start" */
  broken(reason: string): void;
  /** Something that is no "start" stands behind an "end". It is refused with everything behind it, but no stream is */
  behind(reason: string): void;
}

export class Segmenter {
  /** Whether the rest of the input is refused, so that nobody has to read it */
  isDone = false;
  private readonly handler: StreamHandler;
  private readonly splitter = new Splitter((line) => this.take(line));
  private isOpen = false;
  private hasEnd = false;

  constructor(handler: StreamHandler) {
    this.handler = handler;
  }

  push(piece: Uint8Array): void {
    this.splitter.push(piece, () => this.isDone);
  }

  finish(): void {
    if (!this.isDone) {
      this.splitter.finish();
    }
    if (!this.isDone && this.isOpen) {
      this.isDone = true;
      this.handler.broken('the stream has no line "end"');
    }
  }

  private take(raw: RawLine): void {
    if (raw.fault !== undefined) {
      this.stop(raw.fault);
      return;
    }
    const line = read(raw);
    const kind = typeof line === 'string' ? undefined : line.get('kind');
    if (typeof line !== 'string' && kind === 'start' && !this.isOpen) {
      this.isOpen = true;
      this.handler.start(line, raw);
    } else if (typeof line !== 'string' && kind === 'end' && this.isOpen) {
      this.isOpen = false;
      this.hasEnd = true;
      this.handler.end(line, raw);
    } else if (this.isOpen && kind !== 'start') {
      this.handler.line(line, raw);
    } else if (this.isOpen) {
      this.stop('another "start" comes before the "end"');
    } else {
      this.stop(typeof line === 'string' ? line : 'this is no line "start"');
    }
  }

  private stop(reason: string): void {
    this.isDone = true;
    if (this.hasEnd && !this.isOpen) {
      this.handler.behind(reason);
    } else {
      this.handler.broken(reason);
    }
  }
}

/** The object of a line, or why there is none. Such a line can't be trusted to be a "start" or an "end" */
function read(raw: RawLine): JsonObject | string {
  if (raw.isTooLong) {
    return `the line has more than ${LONGEST_LINE} bytes`;
  }
  try {
    return parseLine(raw.bytes);
  } catch (fault) {
    if (fault instanceof Refusal) {
      return fault.reason;
    }
    throw fault;
  }
}
