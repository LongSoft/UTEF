// SPDX-License-Identifier: BSD-2-Clause
import { listed, unknownKind } from './body.ts';
import type { Body, Finder } from './body.ts';
import type { JsonObject } from './json.ts';
import { messageLine } from './lines.ts';

export class Findings implements Body {
  private readonly finder: Finder;

  constructor(finder: Finder) {
    this.finder = finder;
  }

  line(kind: string, object: JsonObject, number: number): void {
    if (kind !== 'message') {
      unknownKind(kind, 'findings');
    }
    this.finder.report(number, listed(messageLine.read(object, false).item));
  }

  end(): void {
    // Whatever kept the program from going on, what it found so far stands
  }
}
