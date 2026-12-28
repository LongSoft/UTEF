// SPDX-License-Identifier: BSD-2-Clause
import { listed, unknownKind } from './body.ts';
import type { Body, Finder } from './body.ts';
import type { JsonObject } from './json.ts';
import { messageLine, outcomeLines } from './lines.ts';
import type { End, Start } from './lines.ts';
import type { ListFacts } from './list.ts';
import type { Pointer } from './objects.ts';
import { refuse } from './refusal.ts';

/** An object that has an item, a text about it, or both */
function pointersOf(field: string, remarks: readonly { item?: Pointer | undefined; text?: string | undefined }[]) {
  if (remarks.some(({ item, text }) => item === undefined && text === undefined)) {
    refuse(`${field}: it has neither an "item" nor a "text"`);
  }
  return remarks.flatMap(({ item }) => listed(item));
}

/** What a draft called "needs-newer-version". It is no name of a later year, so it must not come back */
const OLD_ERROR = 'needs-version3';

export class Outcome implements Body {
  private readonly finder: Finder;
  private readonly hasList: boolean;
  private refusals = 0;
  private openQuestions = 0;
  /** Where the last range that was written ends, and the line that has it */
  private written: { readonly end: number; readonly line: number } | undefined;

  constructor({ list }: Start, finder: Finder, held: ListFacts | undefined) {
    this.finder = finder;
    this.hasList = list !== undefined;
    if (list === undefined || held === undefined) {
      return;
    }
    if (list.form === 'utef' && held.streams > 1) {
      refuse(`it answers a list of one stream, and the one at hand has ${held.streams}`);
    }
    if (list.sha256 !== undefined && list.sha256 !== (list.form === 'utef' ? held.streamSha256 : held.sha256)) {
      refuse('it answers another list than the one at hand');
    }
  }

  line(kind: string, object: JsonObject, number: number): void {
    switch (kind) {
      case 'remark': {
        const { line, items } = outcomeLines.remark.read(object, false);
        this.checkLine(line);
        return this.finder.report(number, items ?? []);
      }
      case 'resolved': {
        const { line, items } = outcomeLines.resolved.read(object, false);
        this.checkLine(line);
        return this.finder.report(number, items);
      }
      case 'refusal':
        return this.refusal(object);
      case 'question': {
        const { allowed, items } = outcomeLines.question.read(object, false);
        this.openQuestions += allowed ? 0 : 1;
        return this.finder.report(number, pointersOf('items', items ?? []));
      }
      case 'note':
        return this.finder.report(number, listed(outcomeLines.note.read(object, false).item));
      case 'log':
        return this.log(object, number);
      case 'message':
        return this.finder.report(number, listed(messageLine.read(object, false).item));
      default:
        return unknownKind(kind, 'outcome');
    }
  }

  end({ exit, new_image: image }: End): void {
    if (exit === 'refused' && this.refusals === 0) {
      refuse('"exit" is "refused", but no line "refusal" says why');
    }
    if (exit === 'open-questions' && this.openQuestions === 0) {
      refuse('"exit" is "open-questions", but no question is open');
    }
    if ((exit === 'open-questions' || exit === 'done') && this.refusals > 0) {
      refuse(`"exit" is "${exit}", but there is a refusal`);
    }
    if (exit === 'done' && this.openQuestions > 0) {
      refuse('"exit" is "done", but a question is open');
    }
    if (this.written !== undefined && (image === undefined || this.written.end > image.size)) {
      refuse(`line ${this.written.line} has "written", but ${image ? 'the new image ends before it' : 'no new image'}`);
    }
  }

  private checkLine(line: number | undefined): void {
    if (line !== undefined && !this.hasList) {
      refuse('it is about a line of a list, but "start" names no list');
    }
  }

  private refusal(object: JsonObject): void {
    const read = outcomeLines.refusal.read(object, false);
    if (read.error === OLD_ERROR) {
      refuse(`only a draft had the error "${OLD_ERROR}"`);
    }
    if (read.error !== undefined && read.reason !== 'build') {
      refuse('only the reason "build" has an "error"');
    }
    if (read.missing !== undefined && read.error !== 'no-room' && read.error !== 'size-too-large') {
      refuse('nothing can be "missing" with this error');
    }
    const pointers = [
      ...pointersOf('tried', read.tried ? [read.tried] : []),
      ...pointersOf('in_the_way', read.in_the_way ? [read.in_the_way] : []),
    ];
    pointers.forEach((pointer) => this.finder.check(pointer));
    this.refusals++;
  }

  private log(object: JsonObject, number: number): void {
    const { item, causes, written } = outcomeLines.log.read(object, false);
    causes?.forEach((cause) => this.finder.check(cause));
    for (const { at, size } of written ?? []) {
      // The size of the new image comes with the "end". A sum too large to be exact is beyond any image too
      if (this.written === undefined || at + size > this.written.end) {
        this.written = { end: at + size, line: number };
      }
    }
    this.finder.report(number, listed(item));
  }
}
