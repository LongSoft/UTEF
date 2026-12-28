// SPDX-License-Identifier: BSD-2-Clause
// What the contents have in common: how their lines are read, and how these point to items
import type { JsonObject } from './json.ts';
import type { End } from './lines.ts';
import { isWithin } from './objects.ts';
import type { FileFacts, Pointer } from './objects.ts';
import { refuse, show } from './refusal.ts';
import type { Search } from './search.ts';
import type { Tree } from './tree.ts';

/** The lines between "start" and "end", as one content has them. Each function throws a Refusal if a rule is broken */
export interface Body {
  /** Reads a line that is no "problem". "Number" is that of the line in the stream */
  line(kind: string, object: JsonObject, number: number): void;
  /** Checks what only shows at the end. The rules about "exit" that all contents share are checked before */
  end(end: End): void;
  /** The items, if the stream is a tree and has some */
  readonly tree?: Tree | undefined;
}

export function unknownKind(kind: string, content: string): never {
  return refuse(`a line of the kind ${show(kind)} can't be in a stream of the content "${content}"`);
}

/** The items that a line names */
export interface Found {
  readonly line: number;
  /** Their paths in the tree that the reader holds */
  readonly items: readonly string[];
}

/** Checks the objects that point to items, and finds these items if the reader holds the tree and the image */
export class Finder {
  readonly found: Found[] = [];
  readonly search: Search | undefined;
  private readonly image: FileFacts | undefined;
  private readonly isImageMissing: boolean;

  /** "Is image missing" is whether the reader is to look for items, and has the tree without the image */
  constructor(image: FileFacts | undefined, search: Search | undefined, isImageMissing: boolean) {
    this.image = image;
    this.search = search;
    this.isImageMissing = isImageMissing;
  }

  /** Checks a place without looking for an item, as for the fields that nobody asks about */
  check({ place }: Pointer): void {
    if (this.image === undefined) {
      return refuse('it points to an item, but "start" names no image');
    }
    if (this.isImageMissing) {
      refuse('it points to an item, and there is no image to look for it in');
    }
    // Only the first range has a known space. What the others are in depends on the reader's own tree
    const [first] = place;
    if (first !== undefined && !isWithin(first, this.image.size)) {
      refuse('it points to a place beyond the image');
    }
  }

  /** The items that a line of a report names. There is one for each, if need be the one around the place */
  report(line: number, pointers: readonly Pointer[]): void {
    for (const pointer of pointers) {
      this.check(pointer);
    }
    const { search } = this;
    if (search !== undefined && pointers.length > 0) {
      this.found.push({ line, items: pointers.map((pointer) => search.nearest(pointer).path) });
    }
  }
}

/** The pointer of a field, as a list that is empty if there is none */
export function listed(pointer: Pointer | undefined): Pointer[] {
  return pointer === undefined ? [] : [pointer];
}
