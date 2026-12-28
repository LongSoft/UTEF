// SPDX-License-Identifier: BSD-2-Clause
// Says what is in a file of UTEF streams, as ../tests/README.md describes it
import { once } from 'node:events';
import { newHash, openData, openStream } from './files.ts';
import { readFileFacts, readListFacts, readStreams } from './src/index.ts';
import type { FileFacts, Options, Result, Tree } from './src/index.ts';

const USAGE = 'utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] [--many] STREAM';
const LARGEST_OUTPUT = 65_536; // Characters that are kept before they are written

/** Something that ends the program, as nothing can be said about the stream */
class Failure extends Error {}

interface Arguments {
  readonly files: ReadonlyMap<string, string>;
  readonly hasNoImage: boolean;
  readonly isForMany: boolean;
  readonly stream: string;
}

function readArguments(words: readonly string[]): Arguments {
  const files = new Map<string, string>();
  const flags = new Set<string>();
  const streams: string[] = [];
  const fail = (what: string): never => {
    throw new Failure(`${what}\n${USAGE}`);
  };
  for (let at = 0; at < words.length; at++) {
    const word = words[at] ?? '';
    if (files.has(word) || flags.has(word)) {
      fail(`${word} is there twice`);
    } else if (['--data', '--tree', '--image', '--list'].includes(word)) {
      files.set(word, words[++at] ?? fail(`${word} needs a file`));
    } else if (['--no-image', '--many'].includes(word)) {
      flags.add(word);
    } else if (word.startsWith('--')) {
      fail(`There is no option ${word}`);
    } else {
      streams.push(word);
    }
  }
  if (flags.has('--no-image') && files.has('--image')) {
    fail('--image and --no-image contradict each other');
  }
  const [stream] = streams;
  if (stream === undefined || streams.length > 1) {
    return fail('One stream is needed');
  }
  return { files, hasNoImage: flags.has('--no-image'), isForMany: flags.has('--many'), stream };
}

/** Does something with a file, and ends the program if the file can't be read */
async function using<T>(name: string, read: (name: string) => Promise<T>): Promise<T> {
  try {
    return await read(name);
  } catch (error) {
    throw new Failure(`${name} can't be read: ${error instanceof Error ? error.message : String(error)}`);
  }
}

/** Reads the first stream of a file, which has to be a tree with items. "In data" is the image of its data file */
async function readTree(name: string, image: FileFacts | undefined): Promise<{ tree: Tree; inData?: FileFacts }> {
  const { bytes } = await openStream(name);
  for await (const result of readStreams(bytes, { image, openData: () => openData(`${name}.data`), newHash })) {
    if (result.state !== 'accepted') {
      throw new Error(result.reason);
    }
    if (result.tree?.root === undefined) {
      break;
    }
    return result.start.data === undefined ? { tree: result.tree } : { tree: result.tree, inData: result.tree.image };
  }
  throw new Error('it has no items');
}

/** What is the same for all streams: the tree, the image and the list */
async function readOptions({ files, hasNoImage }: Arguments): Promise<Options> {
  const [imageName, treeName, listName] = [files.get('--image'), files.get('--tree'), files.get('--list')];
  const given = imageName === undefined ? undefined
    : await using(imageName, async (name) => readFileFacts(await openData(name), newHash));
  const held = treeName === undefined ? undefined : await using(treeName, (name) => readTree(name, given));
  const list = listName === undefined ? undefined
    : await using(listName, async (name) => readListFacts((await openStream(name)).bytes, newHash));
  return { image: hasNoImage ? undefined : given ?? held?.inData, tree: held?.tree, list, newHash };
}

/** Collects text for the standard output, and writes it no faster than somebody takes it */
class Output {
  private waiting = '';

  add(text: string): void {
    this.waiting += text;
  }

  /** Has to be called now and then, so that what waits doesn't get too large */
  async flush(least = LARGEST_OUTPUT): Promise<void> {
    const { waiting } = this;
    if (waiting.length > least) {
      this.waiting = '';
      if (!process.stdout.write(waiting)) {
        await once(process.stdout, 'drain');
      }
    }
  }

  get isFull(): boolean {
    return this.waiting.length > LARGEST_OUTPUT;
  }
}

/** A text as JSON. An error of the system can have the name of a file in it, so no terminal gets such characters */
function quote(text: string): string {
  return JSON.stringify(text).replace(/[^\x20-\x7e]/g, (unit) =>
    `\\u${unit.charCodeAt(0).toString(16).padStart(4, '0')}`);
}

/** Writes the line about a result. A line can name very many items, so it isn't put together before */
async function writeResult(output: Output, result: Result): Promise<void> {
  if (result.state !== 'accepted') {
    const before = result.state === 'behind' ? '{"behind":' : '{"accepted":false,"reason":';
    output.add(`${before}${quote(result.reason)}}\n`);
    return output.flush();
  }
  const { start: { content }, tree, found } = result;
  output.add(`{"accepted":true,"content":"${content}"`);
  if (content === 'tree') {
    output.add(`,"items":${tree?.items.length ?? 0}`);
  }
  if (found !== undefined) {
    let beforeLine = ',"found":[';
    for (const { line, items } of found) {
      output.add(`${beforeLine}{"line":${line},"items":[`);
      beforeLine = ',';
      let beforeItem = '"';
      for (const path of items) {
        output.add(`${beforeItem}${path}"`);
        beforeItem = ',"';
        if (output.isFull) {
          await output.flush();
        }
      }
      output.add(']}');
    }
    output.add(found.length === 0 ? ',"found":[]' : ']');
  }
  output.add('}\n');
  return output.flush();
}

/** Says what is in a file, and returns whether all of it was accepted */
async function check(name: string, data: string | undefined, options: Options, output: Output): Promise<boolean> {
  const { bytes, isFile } = await openStream(name);
  let isGood = true;
  const all = { ...options, hasFolder: isFile, openData: () => openData(data ?? `${name}.data`) };
  for await (const result of readStreams(bytes, all)) {
    isGood &&= result.state !== 'refused';
    await writeResult(output, result);
  }
  return isGood;
}

async function namesIn(file: string): Promise<string[]> {
  const pieces: Uint8Array[] = [];
  for await (const piece of (await openStream(file)).bytes) {
    pieces.push(piece.slice());
  }
  const names = Buffer.concat(pieces).toString('utf8').split('\n');
  return names.at(-1) === '' ? names.slice(0, -1) : names;
}

async function main(words: readonly string[]): Promise<number> {
  const given = readArguments(words);
  const options = await readOptions(given);
  const data = given.files.get('--data');
  const output = new Output();
  if (!given.isForMany) {
    const isGood = await using(given.stream, (name) => check(name, data, options, output));
    await output.flush(0);
    return isGood ? 0 : 1;
  }
  for (const name of await using(given.stream, namesIn)) {
    try {
      await check(name, data, options, output);
    } catch (error) {
      console.error(`${name} can't be read: ${error instanceof Error ? error.message : String(error)}`);
    }
    output.add('\n');
  }
  await output.flush(0);
  return 0;
}

// Whoever reads the answer can stop early, as "head" does
process.stdout.on('error', () => process.exit(2));
try {
  process.exitCode = await main(process.argv.slice(2));
} catch (error) {
  if (!(error instanceof Failure)) {
    throw error;
  }
  console.error(error.message);
  process.exitCode = 2;
}
