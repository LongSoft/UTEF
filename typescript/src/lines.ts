// SPDX-License-Identifier: BSD-2-Clause
// The kinds of lines with their fields. What depends on other fields or lines is checked where the lines are read. A
// field with "fixedName" also takes names that nobody here knows, and one with "oneOf" refuses them.
import * as forms from './forms.ts';
import * as names from './names.ts';
import { fileFacts, itemType, place, pointer, range } from './objects.ts';
import { may, need, Shape } from './shape.ts';
import type { Fields } from './shape.ts';

/** Without these a reader could misunderstand a stream, so they are never skipped where they don't belong */
const STRUCTURAL = ['data', 'list', 'plan', 'line', 'new_image', 'image', 'module', 'continues', 'alignment'];

/** The shape of a line. "Old" are names of an earlier draft that must not come back */
function line<F extends Fields>(fields: F, old: readonly string[] = []) {
  return new Shape({ kind: need(forms.string), ...fields }, [...STRUCTURAL, ...old]);
}

const { address, bytesOrNone, fixedName, flag, guid, listOf, oneOf, text, whole } = forms;
const id = whole(1);
const pointers = listOf(pointer);
/** An item, a text about it, or both */
const remarkOnItem = new Shape({ item: may(pointer), text: may(text) }).form;
const list = new Shape({ form: need(oneOf(names.LIST_FORMS)), sha256: may(forms.sha256) }).form;
const coverage = new Shape({
  amount: need(oneOf(names.COVERAGE_AMOUNTS)),
  by: need(oneOf(names.COVERAGE_KINDS)),
  result: need(oneOf(names.COVERAGE_RESULTS)),
}).form;

export const startLine = line({
  format: need(forms.string), version: need(whole(1)), content: need(oneOf(names.CONTENTS)),
  program: may(text), program_version: may(text), image: may(fileFacts), data: may(fileFacts),
  list: may(list), plan: may(forms.yes),
});
export type Start = ReturnType<typeof startLine.read>;

export const endLine = line({ exit: may(oneOf(names.EXITS)), exit_code: may(whole()), new_image: may(fileFacts) });
export type End = ReturnType<typeof endLine.read>;

export const problemLine = line({ text: need(text) });

export const itemLine = line({
  path: need(forms.path), place: need(place), type: need(itemType), subtype: may(fixedName),
  number: may(whole(0, 255)), guid: may(guid), name: may(text), text: may(text),
  at: need(whole()), header: need(whole()), body: need(whole()), tail: may(whole(1)), alignment: may(whole(1)),
  packing: may(fixedName), inner: may(range), image_ranges: may(listOf(range, 2)), continues: may(pointer),
  address: may(address), microcode: may(address), coverage: may(coverage), info: may(text),
});
export type ItemLine = ReturnType<typeof itemLine.read>;

const messageFields = {
  level: need(oneOf(names.MESSAGE_LEVELS)), code: need(forms.messageCode), text: need(text), item: may(pointer),
};
export const messageLine = line(messageFields);

/** The lines that only an outcome has */
export const outcomeLines = {
  remark: line({
    level: need(oneOf(names.REMARK_LEVELS)), text: need(text), line: may(whole(1)), items: may(pointers),
  }),
  resolved: line({ line: need(whole(1)), items: need(pointers) }),
  refusal: line({
    reason: need(fixedName), error: may(fixedName), missing: may(whole()),
    tried: may(remarkOnItem), in_the_way: may(remarkOnItem), ways_out: may(text),
  }),
  question: line({
    risk: need(fixedName), text: need(text), allowed: need(flag), items: may(listOf(remarkOnItem)),
  }),
  note: line({ text: need(text), item: may(pointer) }),
  log: line({
    result: need(fixedName), text: need(text), item: may(pointer), causes: may(pointers),
    written: may(listOf(range)), packed_size: may(whole(1)),
  }),
};

/** The lines that only a run has */
export const runLines = {
  message: line({ ...messageFields, module: may(id) }),
  module: line({
    id: need(id), role: need(oneOf(names.ROLES)), item: may(pointer), text: may(text), wanted_for: may(guid),
  }),
  call: line({
    module: need(id), what: need(oneOf(names.CALLS)), guid: may(guid), number: may(whole()),
    ending: need(fixedName), status: may(address), status_name: may(fixedName), address: may(address),
    reason: may(text),
  }),
  interface: line({
    change: need(oneOf(names.INTERFACE_CHANGES)), guid: need(guid), module: may(id), provider: may(id),
    function: may(whole()), times: may(whole()),
  }),
  variable: line({
    module: need(id), guid: need(guid), name: need(text), change: need(oneOf(names.VARIABLE_CHANGES)),
    bytes: may(bytesOrNone),
  }),
  handler: line({
    module: need(id), how: need(fixedName), guid: may(guid), number: may(whole()),
    function: need(address),
  }),
  access: line({
    module: need(id), how: need(oneOf(names.ACCESS_KINDS)), where: need(oneOf(names.ACCESS_PLACES)),
    address: need(address), size: need(whole()), from: need(address), times: need(whole()),
  }),
  code: line({ code_type: may(address), port: may(address), value: need(address) }, ['type']),
  hob: line({ number: need(whole(0, 65_535)), bytes: need(bytesOrNone), module: may(id) }, ['type']),
  service: line({ name: need(text), module: may(id), times: need(whole()) }),
  'made-up': line({ text: need(text), times: need(whole()) }),
  state: line({ boot_mode: need(address), ignored_writes: need(whole()), buffer: may(bytesOrNone) }),
};
