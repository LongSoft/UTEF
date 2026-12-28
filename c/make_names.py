# SPDX-License-Identifier: BSD-2-Clause
"""Writes the fixed names of UTEF as C, from the schema: python3 -I make_names.py SCHEMA FOLDER

With --check it writes nothing and exits with 1 if names.c or names.h in the folder is not what it would write."""
import json
import os
import re
import sys

# Which of the types that version 1 was published with have these fields. That never changes, whatever kinds-of-items
# and the rules for writers say about later types
FIELDS_OF_FIRST = {'number': ['file', 'section'], 'guid': ['file', 'section', 'volume'],
                   'microcode': ['intel-microcode', 'amd-microcode']}
KINDS = ['file', 'section', 'volume', 'microcode']
MARK = '/* SPDX-License-Identifier: BSD-2-Clause */\n/* Made by make_names.py from the schema. Do not edit */\n'


def enumerator(prefix, name):
    return prefix + '_' + re.sub(r'[^A-Z0-9]', '_', name.upper())


def lists_of(schema):
    """[(name in C, prefix of its enumerators, names)], where the schema has them"""
    defs = schema['$defs']

    def of(line, field, *inside):
        found = defs['line-' + line]['properties'][field]
        for name in inside:
            found = found['properties'][name]
        return found['enum']

    region = next(form for form in defs['item-name']['oneOf'] if 'region' in form.get('properties', {}))
    return [('kinds', 'KIND', schema['properties']['kind']['enum']), ('contents', 'CONTENT', of('start', 'content')),
            ('list_forms', 'LIST', of('start', 'list', 'form')), ('exits', 'EXIT', of('end', 'exit')),
            ('types', 'TYPE', defs['type']['enum']), ('packings', 'PACKING', of('item', 'packing')),
            ('amounts', 'AMOUNT', of('item', 'coverage', 'amount')), ('covers', 'COVER', of('item', 'coverage', 'by')),
            ('verdicts', 'VERDICT', of('item', 'coverage', 'result')), ('levels', 'LEVEL', of('message', 'level')),
            ('remark_levels', 'REMARK_LEVEL', of('remark', 'level')), ('dos', 'DO', of('change', 'do')),
            ('parts', 'PART', of('change', 'part')), ('positions', 'POSITION', of('change', 'position')),
            ('regions', 'REGION', region['properties']['region']['enum']),
            ('reasons', 'REASON', of('refusal', 'reason')),
            ('errors', 'ERROR', of('refusal', 'error')), ('roles', 'ROLE', of('module', 'role')),
            ('whats', 'WHAT', of('call', 'what')), ('endings', 'ENDING', of('call', 'ending')),
            ('interface_changes', 'INTERFACE', of('interface', 'change')),
            ('variable_changes', 'VARIABLE', of('variable', 'change')), ('hows', 'HOW', of('handler', 'how')),
            ('access_hows', 'ACCESS', of('access', 'how')), ('wheres', 'WHERE', of('access', 'where'))]


def flags_of(schema):
    """{type: the flags for its fields}, and {type: the flag for what it is}, both without the types that have none"""
    defs = schema['$defs']
    first, kinds = defs['first-type']['enum'], defs['kinds-of-items']['properties']
    fields = {**FIELDS_OF_FIRST, 'subtype': defs['first-type-with-subtype']['enum']}
    rules = {name: ['HAS_RULES'] + ['HAS_' + field.upper() for field in fields if name in fields[field]]
             for name in first}
    known = {name for names in fields.values() for name in names}
    if set(kinds) != set(KINDS) or not known <= set(first) or not set(first) <= set(defs['type']['enum']):
        sys.exit('The schema says something new about the types of items')
    return rules, {name: 'IS_' + kind.upper() for kind in KINDS for name in kinds[kind]['enum']}


def subtypes_of(schema):
    """{type: its subtypes}"""
    subtypes = {}
    for rule in schema['$defs']['line-item']['allOf']:
        names = rule.get('then', {}).get('properties', {}).get('subtype', {}).get('enum')
        if names:
            subtypes.update(dict.fromkeys(rule['if']['properties']['type']['enum'], sorted(names)))
    return subtypes


def array(name, names):
    """The names as a C array, in lines of at most 120 characters"""
    lines, line = [], '   '
    for word in ('"%s",' % one for one in names):
        if len(line) + 1 + len(word) > 120:
            lines.append(line)
            line = '   '
        line += ' ' + word
    return 'static const char *const %s[] = {\n%s\n};\n' % (name, '\n'.join([*lines, line.rstrip(',')]))


def made(schema):
    """The text of names.h and of names.c"""
    lists, (rules, kinds), subtypes = lists_of(schema), flags_of(schema), subtypes_of(schema)
    head = [MARK, '#ifndef UTEF_NAMES_H\n#define UTEF_NAMES_H\n\n#include "input.h"\n\n'
            '/* A set of fixed names in the order of their bytes. The number of a name is its place in it */\n'
            'typedef struct utef_names {\n    const char *U_NONNULL const *U_COUNTED_BY(count) U_NONNULL names;\n'
            '    size_t count;\n} utef_names;\n\n'
            '/* Which fields the items of a type have. There are rules only for the types that version 1 was\n'
            '   published with, and they never change */\n'
            '#define HAS_RULES 1\n#define HAS_NUMBER 2\n#define HAS_GUID 4\n#define HAS_MICROCODE 8\n'
            '#define HAS_SUBTYPE 16\n\n'
            '/* What a change finds the items of a type as. Later types can be one of these too */\n'
            '#define IS_FILE 1\n#define IS_SECTION 2\n#define IS_VOLUME 4\n#define IS_MICROCODE 8\n\n'
            '/* A type without known subtypes has a count of 0 */\n'
            'typedef struct utef_type {\n    utef_names subtypes;\n    unsigned rules;\n    unsigned is;\n'
            '} utef_type;\n\n'
            '#define UTEF_NO_NAME UINT32_MAX\n\n/* The number of this name, or UTEF_NO_NAME */\n'
            'uint32_t utef_names_find(const utef_names *U_NONNULL names, utef_text name);\n\n'
            '/* The type with this number. One that is not in utef_types has no rules and no subtypes, and is\n'
            '   nothing that a change finds */\n'
            'const utef_type *U_NONNULL utef_type_with(uint32_t number);\n\n']
    body = [MARK, '#include "names.h"\n\n']
    for name, prefix, names in lists:
        names = sorted(names)
        head.append('extern const utef_names utef_%s;\n' % name)
        rows, row = [], '   '
        for one in names:
            word = ' ' + enumerator(prefix, one) + ','
            if len(row) + len(word) > 120:
                rows.append(row)
                row = '   '
            row += word
        head.append('enum {\n%s\n};\n\n' % '\n'.join([*rows, row.rstrip(',')]))
        body.append(array(name, names))
        body.append('const utef_names utef_%s = {%s, sizeof %s / sizeof *%s};\n\n' % (name, name, name, name))
    head.append('#endif\n')
    types, shared = sorted(schema['$defs']['type']['enum']), {}
    for name in types:
        if name in subtypes and tuple(subtypes[name]) not in shared:
            shared[tuple(subtypes[name])] = 'subtypes_' + name.replace('-', '_')
            body.append(array(shared[tuple(subtypes[name])], subtypes[name]))
    body.append('\nstatic const char *const none[] = {""};\n#define OF(list) {list, sizeof list / sizeof *list}\n\n')
    body.append('static const utef_type all_types[] = {\n')
    for name in types:
        sub = 'OF(%s)' % shared[tuple(subtypes[name])] if name in subtypes else '{none, 0}'
        body.append('    {%s, %s, %s}, /* %s */\n'
                    % (sub, ' | '.join(rules.get(name, ['0'])), kinds.get(name, '0'), name))
    body.append('};\n\nstatic const utef_type unknown_type = {{none, 0}, 0, 0};\n\n'
                'const utef_type *U_NONNULL utef_type_with(uint32_t number)\n'
                '{\n    return number < utef_types.count ? &all_types[number] : &unknown_type;\n}\n')
    return ''.join(head), ''.join(body)


def main():
    words = [word for word in sys.argv[1:] if word != '--check']
    if len(words) != 2:
        sys.exit(__doc__)
    with open(words[0], encoding='utf-8') as file:
        texts = made(json.load(file))
    for name, text in zip(('names.h', 'names.c'), texts):
        path = os.path.join(words[1], name)
        if '--check' not in sys.argv:
            with open(path, 'w', encoding='utf-8', newline='\n') as file:
                file.write(text)
            continue
        with open(path, encoding='utf-8', newline='') as file:
            if file.read() != text:
                sys.exit('%s is not what the schema says. Write it again with make names' % path)


if __name__ == '__main__':
    main()
