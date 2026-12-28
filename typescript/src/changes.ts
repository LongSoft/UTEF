// SPDX-License-Identifier: BSD-2-Clause
// The changes to an image. In them nothing unknown is skipped, as it could be a condition.
import { unknownKind } from './body.ts';
import type { Body, Finder } from './body.ts';
import { fileName } from './file-name.ts';
import * as forms from './forms.ts';
import { LARGEST_NUMBER } from './json.ts';
import type { JsonObject, JsonValue } from './json.ts';
import { ACTIONS, PARTS, POSITIONS, REGIONS } from './names.ts';
import { fileSize, pointer } from './objects.ts';
import type { Pointer } from './objects.ts';
import { refuse, show } from './refusal.ts';
import { choose, fileGroup, microcodeGroup, regionGroup, sectionGroup, sections, volumeGroup } from './search.ts';
import { may, need, Shape } from './shape.ts';

const MOST_PATCHES = 4096;
const MOST_PATCHES_OF_A_CHANGE = 64;
const LONGEST_FIND = 4096; // Bytes, which have two digits each
const MOST_BYTES_TO_FIND = 1_048_576;

/** What a change is about: an item at a place, or all items of a group with the "which" that chooses among them */
type Target =
  | { readonly pointer: Pointer }
  | { readonly group: string; readonly which: string | undefined; readonly isSection: boolean };

function which(value: JsonValue): string {
  const read = forms.string(value);
  const [one = 0, of = 0] = /^[1-9][0-9]{0,15}\/[1-9][0-9]{0,15}$/.test(read) ? read.split('/').map(Number) : [];
  const isGood = read === 'all' || (one > 0 && one <= of && of <= LARGEST_NUMBER);
  return isGood ? read : refuse(`${show(read)} is neither "all" nor a number of a count, such as "2/3"`);
}

const byGuid = new Shape({ guid: need(forms.guid), number: may(forms.whole(0, 255)), which: may(which) });
const byVolume = new Shape({ volume: need(forms.guid), which: may(which) });
const byRegion = new Shape({ region: need(forms.oneOf(REGIONS)), which: may(which) });
const byMicrocode = new Shape({ microcode: need(forms.address), which: may(which) });

/** The item of a change. The first field that tells the form decides, and the form then refuses those of the others */
function target(value: JsonValue, strict: boolean): Target {
  if (!(value instanceof Map)) {
    return refuse('it has to be an object');
  }
  if (value.has('place') || value.has('type')) {
    return { pointer: pointer(value, strict) };
  }
  if (value.has('guid')) {
    const { guid, number, which } = byGuid.read(value, strict);
    const isSection = number !== undefined;
    return { group: isSection ? sectionGroup(guid, number) : fileGroup(guid), which, isSection };
  }
  if (value.has('volume')) {
    const { volume, which } = byVolume.read(value, strict);
    return { group: volumeGroup(volume), which, isSection: false };
  }
  if (value.has('region')) {
    const { region, which } = byRegion.read(value, strict);
    return { group: regionGroup(region), which, isSection: false };
  }
  if (value.has('microcode')) {
    const { microcode, which } = byMicrocode.read(value, strict);
    return { group: microcodeGroup(microcode), which, isSection: false };
  }
  return refuse('it is none of the six forms of an item in a change');
}

const patch = new Shape({ find: may(forms.digits), offset: may(forms.whole()), write: need(forms.digits) }).form;

const changeLine = new Shape({
  kind: need(forms.string), do: need(forms.oneOf(ACTIONS)), item: need(target),
  part: may(forms.oneOf(PARTS)), position: may(forms.oneOf(POSITIONS)),
  file: may(fileName), sha256: may(forms.sha256), size: may(fileSize), bytes: may(forms.bytes),
  patches: may(forms.listOf(patch, MOST_PATCHES_OF_A_CHANGE)),
});
type Change = ReturnType<typeof changeLine.read>;

export class Changes implements Body {
  private readonly finder: Finder;
  private readonly hasFolder: boolean;
  private patches = 0;
  private bytesToFind = 0;

  /** "Has folder" says whether the stream lies in one, in which its payload files can be */
  constructor(finder: Finder, hasFolder: boolean) {
    this.finder = finder;
    this.hasFolder = hasFolder;
  }

  line(kind: string, object: JsonObject, number: number): void {
    if (kind !== 'change') {
      unknownKind(kind, 'changes');
    }
    const change = changeLine.read(object, true);
    checkFields(change);
    if (change.file !== undefined && !this.hasFolder) {
      refuse('it has a "file", but the stream has no folder');
    }
    this.count(change);
    this.look(change, number);
  }

  end(): void {
    // A list that isn't finished was refused before, and all others are complete
  }

  private count({ patches = [] }: Change): void {
    this.patches += patches.length;
    for (const { find = '' } of patches) {
      if (find.length / 2 > LONGEST_FIND) {
        refuse(`a "find" has more than ${LONGEST_FIND} bytes`);
      }
      this.bytesToFind += find.length / 2;
    }
    if (this.patches > MOST_PATCHES) {
      refuse(`the stream has more than ${MOST_PATCHES} patches`);
    }
    if (this.bytesToFind > MOST_BYTES_TO_FIND) {
      refuse(`all "find" together have more than ${MOST_BYTES_TO_FIND} bytes`);
    }
  }

  /** Checks that the change fits the items, if the reader holds them */
  private look({ do: action, item }: Change, number: number): void {
    const { search } = this.finder;
    if ('pointer' in item) {
      this.finder.check(item.pointer);
      if (search !== undefined) {
        const found = search.tree.find(item.pointer) ?? refuse('no item fits');
        this.finder.found.push({ line: number, items: [found.path] });
      }
    } else if (search !== undefined) {
      // One list can be for several images, so a patch by GUID is for as many sections as there are, or for none
      const isForAny = action === 'patch' && item.which === undefined;
      const items = search.group(item.group);
      this.finder.found.push({ line: number, items: search.paths(isForAny ? items : choose(items, item.which)) });
    }
  }
}

/** Checks that a change has the fields that it needs for what it does, and no others */
function checkFields(change: Change): void {
  const { do: action, item, bytes, file } = change;
  const check = (name: keyof Change, isAllowed: boolean, isNeeded = isAllowed): void => {
    if (change[name] === undefined ? isNeeded : !isAllowed) {
      refuse(`the field "${name}" ${isNeeded ? 'is missing' : 'can\'t be here'} for "${action}"`);
    }
  };
  check('part', action === 'replace', false);
  check('position', action === 'insert');
  check('patches', action === 'patch');
  const hasPayload = action === 'replace' || action === 'insert';
  check('file', hasPayload, hasPayload && bytes === undefined);
  check('bytes', hasPayload, hasPayload && file === undefined);
  if (bytes !== undefined && file !== undefined) {
    refuse('it has both "file" and "bytes"');
  }
  if (file === undefined && (change.sha256 !== undefined || change.size !== undefined)) {
    refuse('"sha256" and "size" can only be there with "file"');
  }
  if (action === 'patch' && !('pointer' in item ? sections.has(item.pointer.type) : item.isSection)) {
    refuse('only a section can be patched');
  }
  for (const { find, offset } of change.patches ?? []) {
    if ((find === undefined) === (offset === undefined)) {
      refuse('a patch needs either "find" or "offset"');
    }
  }
}
