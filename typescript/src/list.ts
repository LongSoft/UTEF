// SPDX-License-Identifier: BSD-2-Clause
import { Segmenter } from './segments.ts';
import type { StreamHandler } from './segments.ts';
import { Sha256 } from './sha256.ts';
import type { NewHash } from './sha256.ts';
import type { RawLine } from './splitter.ts';

/** Bytes in pieces of any size, as from a file or a Blob */
export type Bytes = AsyncIterable<Uint8Array> | Iterable<Uint8Array>;

export const newSha256: NewHash = () => new Sha256();

/** What an outcome says about the list that it answers can be compared with this */
export interface ListFacts {
  /** How many streams begin in it */
  readonly streams: number;
  /** The hash of the first one, up to its "end" and without anything behind it, if it has an "end" */
  readonly streamSha256: string | undefined;
  /** The hash of the whole file */
  readonly sha256: string;
}

/** Looks only for where the streams begin, and where the first one ends */
class Counter implements StreamHandler {
  streams = 0;
  firstEnd: number | undefined;
  private at = 0;

  start(_line: unknown, { size }: RawLine): void {
    this.streams++;
    this.at += size;
  }

  line(_line: unknown, { size }: RawLine): void {
    this.at += size;
  }

  end(_line: unknown, { size }: RawLine): void {
    this.at += size;
    this.firstEnd ??= this.at;
  }

  broken(): void {}

  behind(): void {}
}

/** Reads a list of changes of either form, only to compare it with what outcomes say about it */
export async function readListFacts(input: Bytes, newHash = newSha256): Promise<ListFacts> {
  const counter = new Counter();
  const segmenter = new Segmenter(counter);
  const ofFile = newHash();
  const ofStream = newHash(); // A stream is only one if it begins with the file, so both hashes begin there
  let size = 0;
  for await (const piece of input) {
    ofFile.update(piece);
    const wasOpen = counter.firstEnd === undefined;
    segmenter.push(piece);
    if (wasOpen) {
      ofStream.update(counter.firstEnd === undefined ? piece : piece.subarray(0, counter.firstEnd - size));
    }
    size += piece.length;
  }
  return {
    streams: counter.streams,
    streamSha256: counter.firstEnd === undefined ? undefined : ofStream.hex(),
    sha256: ofFile.hex(),
  };
}
