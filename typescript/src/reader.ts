// SPDX-License-Identifier: BSD-2-Clause
import { dataFault } from './data.ts';
import type { JsonObject } from './json.ts';
import type { Bytes, ListFacts } from './list.ts';
import { isSameFile } from './objects.ts';
import type { FileFacts } from './objects.ts';
import { Segmenter } from './segments.ts';
import type { StreamHandler } from './segments.ts';
import type { NewHash } from './sha256.ts';
import type { RawLine } from './splitter.ts';
import { Stream } from './stream.ts';
import type { Accepted, Held, Refused } from './stream.ts';
import type { Tree } from './tree.ts';

/** What the reader has beside the input. All of it can be left out */
export interface Options {
  /** The facts of the image that the reader holds. A stream that names another one is refused */
  readonly image?: FileFacts | undefined;
  /** A tree of this image. The items that other streams point to are looked for in it */
  readonly tree?: Tree | undefined;
  /** The list of changes that an outcome answers */
  readonly list?: ListFacts | undefined;
  /** Opens the data file. It is called for each stream that names one, and can throw or give nothing */
  readonly openData?: (() => Promise<Bytes | undefined> | Bytes | undefined) | undefined;
  /** False if the input has no folder in which payload files can be, such as a pipe. A "file" is refused then */
  readonly hasFolder?: boolean | undefined;
  /** Whether to keep all lines of a stream until it is accepted. That takes much memory */
  readonly keepsLines?: boolean | undefined;
  /** A faster SHA-256 than that of this library */
  readonly newHash?: NewHash | undefined;
}

/** Something behind the last stream that is no stream. All before it stands, so this is only a warning */
export interface Behind {
  readonly state: 'behind';
  readonly reason: string;
}

export type Result = Accepted | Refused | Behind;

/** Reads the streams of an input, and gives the result for each as soon as its end is there */
export async function* readStreams(input: Bytes, options: Options = {}): AsyncGenerator<Result, void, void> {
  const reader = new Reader(options);
  const segmenter = new Segmenter(reader);
  for await (const piece of input) {
    segmenter.push(piece);
    for (const result of reader.takeResults()) {
      yield await checkData(result, options);
    }
    if (segmenter.isDone) {
      return;
    }
  }
  segmenter.finish();
  for (const result of reader.takeResults()) {
    yield await checkData(result, options);
  }
}

/** Compares the data file, if the stream names one. Only a stream that is good otherwise is worth the time */
async function checkData(result: Result, { openData, newHash }: Options): Promise<Result> {
  const { data, image } = result.state === 'accepted' ? result.start : {};
  if (data === undefined || image === undefined) {
    return result;
  }
  let fault: string | undefined;
  try {
    const file = await openData?.();
    fault = file === undefined ? 'there is no data file' : await dataFault(file, data, image, newHash);
  } catch (error) {
    // Whatever the source of the bytes throws, they can't be read
    fault = `the data file can't be read: ${error instanceof Error ? error.message : 'nobody says why'}`;
  }
  return fault === undefined ? result : { state: 'refused', reason: `line 1: ${fault}` };
}

/** Reads one stream after the other */
class Reader implements StreamHandler {
  private readonly held: Held;
  private stream: Stream;
  private results: Result[] = [];
  private hasData = false;

  constructor({ image, tree, list, hasFolder = true, keepsLines = false }: Options) {
    if (tree !== undefined && image !== undefined && !isSameFile(tree.image, image)) {
      throw new Error('The tree is of another image than the one at hand');
    }
    this.held = { image, search: tree?.search, list, hasFolder, keepsLines };
    this.stream = new Stream(this.held);
  }

  takeResults(): Result[] {
    const { results } = this;
    this.results = [];
    return results;
  }

  start(line: JsonObject, { size }: RawLine): void {
    this.stream = new Stream(this.held);
    this.stream.start(line, size, this.hasData);
    this.hasData ||= line.has('data'); // That of a refused stream counts too
  }

  line(line: JsonObject | string, { size }: RawLine): void {
    this.stream.line(line, size);
  }

  end(line: JsonObject, { size }: RawLine): void {
    this.results.push(this.stream.end(line, size));
  }

  broken(reason: string): void {
    this.results.push(this.stream.broken(reason));
  }

  behind(reason: string): void {
    this.results.push({ state: 'behind', reason });
  }
}
