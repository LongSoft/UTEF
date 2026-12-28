// SPDX-License-Identifier: BSD-2-Clause
// Writes src/names.ts, the fixed names of the format, from the schema: node typescript/make-names.ts
import { readFileSync, writeFileSync } from 'node:fs';

const WIDTH = 120;
const SCHEMA = new URL('../schema/utef.schema.json', import.meta.url);
const NAMES = new URL('src/names.ts', import.meta.url);

/** Each list of names, and where the schema has it below "$defs" */
const LISTS: readonly (readonly [name: string, text: string, ...way: string[]])[] = [
  ['CONTENTS', 'What a stream can be about', 'line-start', 'content'],
  ['LIST_FORMS', 'The forms of a list of changes', 'line-start', 'list', 'form'],
  ['EXITS', 'How a program ended', 'line-end', 'exit'],
  ['PACKINGS', 'How the body of an item can be packed', 'line-item', 'packing'],
  ['COVERAGE_AMOUNTS', 'How much of an item is covered', 'line-item', 'coverage', 'amount'],
  ['COVERAGE_KINDS', 'What covers an item', 'line-item', 'coverage', 'by'],
  ['COVERAGE_RESULTS', 'What came of checking it', 'line-item', 'coverage', 'result'],
  ['MESSAGE_LEVELS', 'The levels of a message', 'line-message', 'level'],
  ['REMARK_LEVELS', 'The levels of a remark', 'line-remark', 'level'],
  ['ACTIONS', 'What a change does', 'line-change', 'do'],
  ['PARTS', 'The parts of an item that can be replaced', 'line-change', 'part'],
  ['POSITIONS', 'Where something is inserted', 'line-change', 'position'],
  ['REFUSAL_REASONS', 'Why an image can\'t be saved', 'line-refusal', 'reason'],
  ['BUILD_ERRORS', 'What went wrong in a build', 'line-refusal', 'error'],
  ['RISKS', 'What only the user can decide', 'line-question', 'risk'],
  ['LOG_RESULTS', 'What a build did', 'line-log', 'result'],
  ['ROLES', 'Why a driver ran', 'line-module', 'role'],
  ['CALLS', 'What was called', 'line-call', 'what'],
  ['ENDINGS', 'How a call ended', 'line-call', 'ending'],
  ['INTERFACE_CHANGES', 'What happened to a PPI or protocol', 'line-interface', 'change'],
  ['VARIABLE_CHANGES', 'What happened to a variable', 'line-variable', 'change'],
  ['HANDLER_KINDS', 'What starts an SMI handler', 'line-handler', 'how'],
  ['ACCESS_KINDS', 'How memory was accessed', 'line-access', 'how'],
  ['ACCESS_PLACES', 'Which memory was accessed', 'line-access', 'where'],
];

/** The fields that only some types of items have, with the name of the list of these types */
const FIELDS_OF_TYPES = [
  ['number', 'TYPES_WITH_NUMBER', 'The types whose header has a number'],
  ['microcode', 'TYPES_WITH_MICROCODE', 'The types with a CPU ID'],
] as const;

const fail = (what: string): never => {
  throw new Error(`The schema has another form than this script knows: ${what}`);
};

/** The value that these fields lead to, or undefined if there is none */
function find(value: unknown, ...way: string[]): unknown {
  let one = value;
  for (const name of way) {
    const fields = typeof one === 'object' && one !== null ? Object.entries(one) : [];
    one = fields.find(([field]) => field === name)?.[1];
  }
  return one;
}

function names(value: unknown, what: string): string[] {
  const list: unknown[] = Array.isArray(value) ? value : fail(what);
  return list.map((name) => (typeof name === 'string' ? name : fail(what)));
}

const quoted = (name: string): string => `'${name}'`;

/** A list as source text behind some other text, in lines that are not too long */
function listed(before: string, list: readonly string[], indent: string, after: string): string {
  const short = `${indent}${before}[${list.map(quoted).join(', ')}]${after}`;
  if (short.length <= WIDTH) {
    return short;
  }
  const inside = `${indent}  `;
  const lines = [''];
  for (const name of list) {
    const longer = `${lines.at(-1) ?? ''} ${quoted(name)},`;
    if (inside.length + longer.length - 1 > WIDTH) {
      lines.push(` ${quoted(name)},`);
    } else {
      lines[lines.length - 1] = longer;
    }
  }
  return `${indent}${before}[\n${lines.map((line) => `${inside}${line.slice(1)}\n`).join('')}${indent}]${after}`;
}

/** The text of src/names.ts for this schema */
export function namesSource(schemaText: string): string {
  const definitions = find(JSON.parse(schemaText), '$defs');
  const parts = [
    '// SPDX-License-Identifier: BSD-2-Clause',
    '// The fixed names of the format. make-names.ts writes this file from ../schema/utef.schema.json: don\'t edit it.',
  ];
  const add = (name: string, text: string, list: readonly string[]): void => {
    parts.push('', `/** ${text} */`, listed(`export const ${name} = `, list, '', ' as const;'));
  };

  for (const [name, text, ...way] of LISTS) {
    const steps = way.flatMap((step, at) => (at === 0 ? [step] : ['properties', step]));
    add(name, text, names(find(definitions, ...steps, 'enum'), way.join('.')));
  }

  const forms: unknown = find(definitions, 'item-name', 'oneOf');
  const region = (Array.isArray(forms) ? forms : fail('item-name'))
    .map((form: unknown) => find(form, 'properties', 'region', 'enum')).find((list) => list !== undefined);
  add('REGIONS', 'The regions that a change can name', names(region, 'the names of regions'));

  const types = names(find(definitions, 'type', 'enum'), 'type');
  add('TYPES', 'The types of items', types);

  // What holds for some types only is in the conditions of the line. Each names the types that it is for
  const conditions: unknown = find(definitions, 'line-item', 'allOf');
  const ofTypes = (Array.isArray(conditions) ? conditions : fail('line-item.allOf')).flatMap((condition: unknown) => {
    const some = find(condition, 'if', 'properties', 'type', 'enum');
    return some === undefined ? [] : [{ condition, types: names(some, 'the types of a condition') }];
  });
  const requiring = (field: string): string[] => {
    const found = ofTypes
      .find(({ condition }) => names(find(condition, 'then', 'required') ?? [], field).includes(field));
    return found?.types ?? fail(field);
  };
  for (const [field, name, text] of FIELDS_OF_TYPES) {
    add(name, text, requiring(field));
  }
  const without = ofTypes.find(({ condition }) => find(condition, 'else', 'properties', 'guid') === false);
  add('TYPES_WITH_GUID', 'The types that can have a GUID', without?.types ?? fail('guid'));

  parts.push('', '/** The types that always have a subtype, each with the names of its subtypes */',
    'export const SUBTYPES: readonly (readonly [type: (typeof TYPES)[number], subtypes: readonly string[]])[] = [');
  for (const type of requiring('subtype')) {
    const list = ofTypes.filter((one) => one.types.includes(type))
      .map(({ condition }) => find(condition, 'then', 'properties', 'subtype', 'enum'))
      .find((some) => some !== undefined);
    parts.push(listed(`[${quoted(type)}, `, names(list, `the subtypes of ${type}`), '  ', '],'));
  }
  parts.push('];', '');
  return parts.join('\n');
}

if (import.meta.main) {
  writeFileSync(NAMES, namesSource(readFileSync(SCHEMA, 'utf8')));
}
