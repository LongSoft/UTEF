// SPDX-License-Identifier: BSD-2-Clause
// One stream: the rules that all contents share, about "start", "problem", "end" and the limits
import { Finder } from './body.ts';
import type { Body, Found } from './body.ts';
import { Changes } from './changes.ts';
import { Findings } from './findings.ts';
import { Items } from './items.ts';
import type { JsonObject } from './json.ts';
import { endLine, problemLine, startLine } from './lines.ts';
import type { End, Start } from './lines.ts';
import type { ListFacts } from './list.ts';
import { isSameFile } from './objects.ts';
import type { FileFacts } from './objects.ts';
import { Outcome } from './outcome.ts';
import { reasonOf, refuse, show } from './refusal.ts';
import { Run } from './run.ts';
import type { Search } from './search.ts';
import type { Tree } from './tree.ts';

const VERSION = 1;
const MOST_LINES = 1_000_000;
const LARGEST_STREAM = 268_435_456;

/** What a reader has beside the stream */
export interface Held {
  readonly image: FileFacts | undefined;
  /** The search in the tree. Without the image nobody knows if it is of the same one, so then nothing is looked for */
  readonly search: Search | undefined;
  readonly list: ListFacts | undefined;
  readonly hasFolder: boolean;
  readonly keepsLines: boolean;
}

/** A stream that keeps all rules */
export interface Accepted {
  readonly state: 'accepted';
  readonly start: Start;
  readonly end: End;
  /** The text of the line "problem", if there is one */
  readonly problem: string | undefined;
  /** The items, if this is a tree and has some */
  readonly tree: Tree | undefined;
  /** The items that the lines of another content name, if the reader holds the tree and the image */
  readonly found: readonly Found[] | undefined;
  /** All lines with "start" and "end", if they were to be kept */
  readonly lines: readonly JsonObject[];
}

/** A stream that breaks a rule, with everything behind it if the end of the stream can't be told */
export interface Refused {
  readonly state: 'refused';
  readonly reason: string;
}

/** What is known of a stream whose "start" is good */
interface Begun {
  readonly start: Start;
  readonly body: Body;
  readonly found: readonly Found[] | undefined;
}

export class Stream {
  private readonly held: Held;
  private readonly lines: JsonObject[] = [];
  private begun: Begun | undefined;
  private problem: string | undefined;
  /** The first fault. Nothing behind it counts any more, but where the stream ends */
  private fault: string | undefined;
  private number = 0;
  private size = 0;

  constructor(held: Held) {
    this.held = held;
  }

  /** "Has data" says whether a stream before this one in the same input has named a data file */
  start(line: JsonObject, size: number, hasData: boolean): void {
    this.attempt(line, size, () => {
      if (hasData && line.has('data')) {
        refuse('a stream before this one has "data" too');
      }
      this.begun = begin(line, this.held);
    });
  }

  /** Reads a line between "start" and "end", or takes the reason why there is nothing to read in it */
  line(line: JsonObject | string, size: number): void {
    this.attempt(line, size, (object) => {
      const kind = object.get('kind');
      if (typeof kind !== 'string') {
        refuse(kind === undefined ? 'the field "kind" is missing' : 'kind: it has to be a string');
      } else if (this.problem !== undefined) {
        refuse('only the "end" can stand behind a "problem"');
      } else if (kind !== 'problem') {
        this.begun?.body.line(kind, object, this.number);
      } else if (this.number !== 2) {
        refuse('a "problem" has to stand directly behind the "start"');
      } else {
        this.problem = problemLine.read(object, this.begun?.start.content === 'changes').text;
      }
    });
  }

  end(line: JsonObject, size: number): Accepted | Refused {
    let end: End | undefined;
    this.attempt(line, size, () => {
      if (this.begun !== undefined) {
        end = finish(line, this.begun, this.problem !== undefined);
      }
    });
    if (this.fault !== undefined || this.begun === undefined || end === undefined) {
      return { state: 'refused', reason: this.fault ?? 'the stream has no good "start"' };
    }
    const { start, body, found } = this.begun;
    return { state: 'accepted', start, end, problem: this.problem, tree: body.tree, found, lines: this.lines };
  }

  /** Ends a stream whose end can't be told, at the line behind the last one */
  broken(reason: string): Refused {
    const fault = `line ${this.number + 1}: ${reason}`;
    return { state: 'refused', reason: this.fault === undefined ? fault : `${this.fault}; ${fault}` };
  }

  /** Counts a line, and reads it if nothing was wrong with those before it */
  private attempt(line: JsonObject | string, size: number, read: (object: JsonObject) => void): void {
    this.number++;
    this.size += size;
    if (this.fault !== undefined) {
      return;
    }
    const reason = reasonOf(() => {
      if (this.number > MOST_LINES || this.size > LARGEST_STREAM) {
        refuse(`the stream has more than ${MOST_LINES} lines or ${LARGEST_STREAM} bytes`);
      }
      read(typeof line === 'string' ? refuse(line) : line);
      if (this.held.keepsLines && typeof line !== 'string') {
        this.lines.push(line);
      }
    });
    if (reason !== undefined) {
      this.fault = `line ${this.number}: ${reason}`;
      // A refused stream can still be long, and nobody needs what was read of it
      this.begun = undefined;
      this.lines.length = 0;
    }
  }
}

function begin(line: JsonObject, held: Held): Begun {
  const start = readStart(line);
  const { content, image } = start;
  if (image !== undefined && held.image !== undefined && !isSameFile(image, held.image)) {
    refuse('the image is another one than that at hand');
  }
  // Changes can be read without the image, as the program that makes them looks for the items again
  const isImageMissing = held.image === undefined && held.search !== undefined && content !== 'changes';
  const finder = new Finder(image, held.image && held.search, isImageMissing);
  const found = content === 'tree' || finder.search === undefined ? undefined : finder.found;
  const body = (): Body => {
    switch (content) {
      case 'tree': return new Items(start);
      case 'findings': return new Findings(finder);
      case 'changes': return new Changes(finder, held.hasFolder);
      case 'outcome': return new Outcome(start, finder, held.list);
      case 'run': return new Run(finder);
    }
  };
  return { start, body: body(), found };
}

function readStart(line: JsonObject): Start {
  // These two first, as they say why nothing else can be expected to be right
  const format = line.get('format');
  if (format !== 'utef') {
    refuse(typeof format === 'string' ? `the format is ${show(format)} and not "utef"` : 'it names no format');
  }
  const version = line.get('version');
  if (typeof version === 'number' && version > VERSION) {
    refuse(`the version ${version} is newer than ${VERSION}`);
  }
  const start = startLine.read(line, line.get('content') === 'changes');
  const { content, program, program_version: programVersion } = start;
  if (start.data !== undefined && (content !== 'tree' || start.image === undefined)) {
    refuse(content === 'tree' ? 'there is "data", but no "image"' : 'only a tree can have "data"');
  }
  if ((start.list !== undefined || start.plan !== undefined) && content !== 'outcome') {
    refuse('only an outcome can have "list" or "plan"');
  }
  if ((program === undefined) !== (programVersion === undefined)) {
    refuse('"program" and "program_version" can only be there together');
  }
  if (program === undefined && content !== 'changes') {
    refuse('the fields "program" and "program_version" are missing');
  }
  return start;
}

function finish(line: JsonObject, { start, body }: Begun, hasProblem: boolean): End {
  const { content, image, plan } = start;
  const end = endLine.read(line, content === 'changes');
  const { exit, exit_code: code, new_image: newImage } = end;
  if (content === 'changes') {
    if (hasProblem || exit !== undefined) {
      refuse(exit === 'done' ? '"exit" can\'t be "done" in changes' : 'the list of changes wasn\'t finished');
    }
    if (code !== undefined) {
      refuse('"exit_code" can only be there with "exit"');
    }
  } else if (exit === undefined || code === undefined) {
    refuse('"exit" and "exit_code" have to be there');
  }
  if (hasProblem && exit === 'done') {
    refuse('"exit" can\'t be "done" after a "problem"');
  }
  if (content === 'tree' && !hasProblem && exit !== 'done') {
    refuse('the tree wasn\'t finished, and no "problem" says why');
  }
  const isImageDue = content === 'outcome' && exit === 'done' && plan === undefined;
  if ((newImage !== undefined) !== isImageDue) {
    refuse(isImageDue ? 'the field "new_image" is missing' : '"new_image" can\'t be here');
  }
  if (image === undefined && !hasProblem && content !== 'changes' && content !== 'run') {
    refuse('"start" names no image');
  }
  body.end(end);
  if (content === 'tree' && !hasProblem && body.tree?.root === undefined) {
    refuse('the tree has no items');
  }
  return end;
}
