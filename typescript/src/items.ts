// SPDX-License-Identifier: BSD-2-Clause
import { unknownKind } from './body.ts';
import type { Body } from './body.ts';
import type { JsonObject } from './json.ts';
import { itemLine, messageLine } from './lines.ts';
import type { Start } from './lines.ts';
import type { FileFacts } from './objects.ts';
import { refuse } from './refusal.ts';
import { Tree } from './tree.ts';

/** The lines of a stream of the content "tree" */
export class Items implements Body {
  readonly tree: Tree | undefined;
  private readonly data: FileFacts | undefined;

  constructor({ image, data }: Start) {
    this.tree = image && new Tree(image);
    this.data = data;
  }

  line(kind: string, object: JsonObject, number: number): void {
    if (kind === 'item') {
      const tree = this.tree ?? refuse('"start" names no image');
      tree.add(itemLine.read(object, false), number);
    } else if (kind === 'message') {
      const { item } = messageLine.read(object, false);
      if (item !== undefined && this.tree?.find(item) === undefined) {
        refuse('no item before it is the one that it is about');
      }
    } else {
      unknownKind(kind, 'tree');
    }
  }

  end(): void {
    this.tree?.finish(this.data);
  }
}
