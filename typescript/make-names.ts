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
  ['ROLES', 'Why a driver ran', 'line-module', 'role'],
  ['CALLS', 'What was called', 'line-call', 'what'],
  ['INTERFACE_CHANGES', 'What happened to a PPI or protocol', 'line-interface', 'change'],
  ['VARIABLE_CHANGES', 'What happened to a variable', 'line-variable', 'change'],
  ['ACCESS_KINDS', 'How memory was accessed', 'line-access', 'how'],
  ['ACCESS_PLACES', 'Which memory was accessed', 'line-access', 'where'],
  ['TYPES', 'The types of items known so far. The four lists behind it say what some of them are', 'type'],
  ['FILES', 'The types that are files', 'kinds-of-items', 'file'],
  ['SECTIONS', 'The types that are sections', 'kinds-of-items', 'section'],
  ['VOLUMES', 'The types that are volumes', 'kinds-of-items', 'volume'],
  ['MICROCODES', 'The types that are microcode updates', 'kinds-of-items', 'microcode'],
  ['FIRST_TYPES', 'The only types whose fields a reader checks. This list never changes', 'first-type'],
  ['FIRST_TYPES_WITH_SUBTYPE', 'Those that always have a subtype. This list never changes', 'first-type-with-subtype'],
];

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

  // The subtypes are in conditions of the line. Each names the types that it is for
  const conditions: unknown = find(definitions, 'line-item', 'allOf');
  const subtypes = new Map<string, readonly string[]>();
  for (const condition of Array.isArray(conditions) ? conditions : fail('line-item.allOf')) {
    const some = find(condition, 'then', 'properties', 'subtype', 'enum');
    if (some !== undefined) {
      for (const type of names(find(condition, 'if', 'properties', 'type', 'enum'), 'the types of a condition')) {
        subtypes.set(type, names(some, `the subtypes of ${type}`));
      }
    }
  }
  parts.push('', '/** The types that have subtypes, each with the names of those known so far */',
    'export const SUBTYPES: readonly (readonly [type: (typeof TYPES)[number], subtypes: readonly string[]])[] = [');
  for (const type of names(find(definitions, 'type', 'enum'), 'type')) {
    const list = subtypes.get(type);
    if (list !== undefined) {
      parts.push(listed(`[${quoted(type)}, `, list, '  ', '],'));
    }
  }
  if (subtypes.size === 0) {
    fail('the subtypes');
  }
  parts.push('];', '');
  return parts.join('\n');
}

if (import.meta.main) {
  writeFileSync(NAMES, namesSource(readFileSync(SCHEMA, 'utf8')));
}
