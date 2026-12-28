// SPDX-License-Identifier: BSD-2-Clause
// The objects that lines of several kinds have
import * as forms from './forms.ts';
import { TYPES } from './names.ts';
import { may, need, Shape } from './shape.ts';

const MOST_RANGES = 32;

/** The size of a file that a stream names */
export const fileSize = forms.whole(0, forms.LARGEST_FILE);

export interface Range {
  readonly at: number;
  readonly size: number;
}
export const range: forms.Form<Range> = new Shape({ at: need(forms.whole()), size: need(forms.whole()) }).form;

/** Whether a range lies in a space of this size. An empty range at the very end does */
export function isWithin({ at, size }: Range, space: number): boolean {
  return at <= space && size <= space - at; // Without a sum, which could be too large to be exact
}

/** The hash and size of a file */
export interface FileFacts {
  readonly sha256: string;
  readonly size: number;
}
export const fileFacts: forms.Form<FileFacts> =
  new Shape({ sha256: need(forms.sha256), size: need(fileSize) }).form;

export function isSameFile(one: FileFacts, other: FileFacts): boolean {
  return one.sha256 === other.sha256 && one.size === other.size;
}

export const place = forms.listOf(range, MOST_RANGES);
/** New firmware brings new types, so any type is good. Only a change can't be about one whose meaning nobody knows */
export const itemType = forms.oneOfOrNew(TYPES);

/** An object that points to an item. Its path is only a hint, so nothing looks at it */
export interface Pointer {
  readonly place: readonly Range[];
  readonly type: string;
  readonly guid: string | undefined;
}
export const pointer: forms.Form<Pointer> = new Shape({
  place: need(place), type: need(itemType), guid: may(forms.guid), path: may(forms.path),
}).form;
