# SPDX-License-Identifier: BSD-2-Clause
"""Writes src/utef/names.h and names.cpp from schema/utef.schema.json: python3 -I cpp/scripts/make_names.py [--check]

All fixed names and the names of all fields come from there, so that no list is copied by hand. The lists are sorted,
as the reader looks for a name by halving them. --check writes nothing, and exits with 1 if a file is not up to date."""
import json
import os
import re
import sys

CPP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCHEMA = os.path.join(os.path.dirname(CPP), 'schema', 'utef.schema.json')
WIDTH = 120
# The lists that the code knows by name: where each is in the schema
LISTS = {
    'Kind': ('properties', 'kind'), 'Type': ('$defs', 'type'), 'Content': ('line-start', 'content'),
    'ListForm': ('line-start', 'list', 'form'), 'Exit': ('line-end', 'exit'), 'Packing': ('line-item', 'packing'),
    'Amount': ('line-item', 'coverage', 'amount'), 'By': ('line-item', 'coverage', 'by'),
    'Verdict': ('line-item', 'coverage', 'result'), 'Level': ('line-message', 'level'), 'Do': ('line-change', 'do'),
    'Part': ('line-change', 'part'), 'Position': ('line-change', 'position'), 'RemarkLevel': ('line-remark', 'level'),
    'Reason': ('line-refusal', 'reason'), 'BuildError': ('line-refusal', 'error'), 'Risk': ('line-question', 'risk'),
    'LogResult': ('line-log', 'result'), 'Role': ('line-module', 'role'), 'What': ('line-call', 'what'),
    'Ending': ('line-call', 'ending'), 'InterfaceChange': ('line-interface', 'change'),
    'VariableChange': ('line-variable', 'change'), 'How': ('line-handler', 'how'), 'AccessHow': ('line-access', 'how'),
    'Where': ('line-access', 'where')}


def in_camel_case(name):
    return ''.join(part[:1].upper() + part[1:] for part in re.split('[-_]', name))


def list_at(schema, where):
    """The enum that LISTS says where to find"""
    if where[0] in ('properties', '$defs'):
        return schema[where[0]][where[1]]['enum']
    found = schema['$defs'][where[0]]
    for name in where[1:]:
        found = found['properties'][name]
    return found['enum']


def field_names(value):
    """The names of all fields that any object in the schema has"""
    found, left = set(), [value]
    while left:
        one = left.pop()
        if isinstance(one, dict):
            found.update(one.get('properties', {}))
            left += one.values()
        elif isinstance(one, list):
            left += one
    return found


def facts_of_types(schema):
    """(the types with a subtype, those with a number, a guid, a microcode, and the list of subtypes of each type)"""
    needed, guids, subtypes = {}, None, {}
    for rule in schema['$defs']['line-item']['allOf']:
        types = rule['if'].get('properties', {}).get('type', {}).get('enum')
        if not types:
            continue
        then = rule.get('then', {})
        for name in then.get('required', ()):
            needed[name] = set(types)
        if rule.get('else', {}).get('properties', {}).get('guid') is False and 'guid' not in then.get('required', ()):
            guids = set(types)
        names = then.get('properties', {}).get('subtype', {})
        for one in types if isinstance(names, dict) and 'enum' in names else ():
            subtypes[one] = names['enum']
    if guids is None or set(needed) != {'subtype', 'number', 'microcode'} or needed['subtype'] != set(subtypes):
        sys.exit('The schema says in another way than before which fields belong to which types')
    if any('unknown' not in names for names in subtypes.values()):
        sys.exit('A list of subtypes in the schema has no "unknown"')
    return needed['subtype'], needed['number'], guids, needed['microcode'], subtypes


def filled(words, indent):
    """The words as lines of code, none longer than WIDTH"""
    lines, line = [], ''
    for word in words:
        if line and len(indent) + len(line) + 1 + len(word) > WIDTH:
            lines.append(indent + line)
            line = ''
        line += (' ' if line else '') + word
    return '\n'.join(lines + [indent + line]) if line else ''


def with_commas(words):
    return [word + ',' for word in words[:-1]] + words[-1:]


def make():
    """{the name of a file: its text}"""
    with open(SCHEMA, encoding='utf-8') as file:
        schema = json.load(file)
    lists = {name: sorted(list_at(schema, where)) for name, where in LISTS.items()}
    lists['Key'] = sorted(field_names(schema))
    with_subtype, with_number, with_guid, with_microcode, subtypes = facts_of_types(schema)
    for one in schema['$defs']['item-name']['oneOf']:
        if 'region' in one.get('properties', {}):
            regions = set(one['properties']['region']['enum'])
    if regions != set(subtypes['region']) - {'unknown'}:
        sys.exit('The regions of a change are others than those of an item')
    of_types, seen = {}, {}
    for one in lists['Type']:
        if one in subtypes:
            names = tuple(sorted(subtypes[one]))
            of_types[one] = seen.setdefault(names, 'SubtypeOf' + in_camel_case(one))
    all_lists = dict(lists, **{name: list(names) for names, name in seen.items()})

    note = ('// SPDX-License-Identifier: BSD-2-Clause\n'
            '// scripts/make_names.py makes this file from schema/utef.schema.json. Change that one, and not this.\n')
    head = [note, '#ifndef UTEF_NAMES_H', '#define UTEF_NAMES_H', '', '#include "view.h"', '', '#include <cstddef>',
            '#include <cstdint>', '', 'namespace utef {', '',
            '// All lists. The values of an enum below are the places in the list of the same name',
            'enum class List {', filled(with_commas(sorted(all_lists)), '    '), '};', '',
            'typedef View<View<char>> NameList;', '',
            '// The names of a list, sorted by their bytes', 'NameList names_of(List list) noexcept;', '',
            '// Which fields an item of a type has', 'struct TypeFacts {',
            '    bool has_subtype;', '    bool has_number;', '    bool has_guid;', '    bool has_microcode;',
            '    List subtypes;  // Only with has_subtype', '};', '']
    for name in sorted(lists):
        names = lists[name]
        names = with_commas([in_camel_case(x) for x in names])
        head += ['enum class %s : std::uint16_t {' % name, filled(names, '    '), '};', '']
    head += ['const std::size_t KEY_COUNT = %d;' % len(lists['Key']), '', 'TypeFacts facts_of(Type type) noexcept;', '',
             '}  // namespace utef', '', '#endif', '']

    body = [note, '#include "names.h"', '', '#include <array>', '', 'namespace utef {', 'namespace {', '']
    for name in sorted(all_lists):
        names = all_lists[name]
        body += ['constexpr std::array<View<char>, %d> %s = {{' % (len(names), constant(name)),
                 filled(with_commas(['literal("%s")' % x for x in names]), '    '), '}};', '']
    body += ['constexpr std::array<TypeFacts, %d> TYPE_FACTS = {{' % len(lists['Type'])]
    rows = []
    for one in lists['Type']:
        flags = [str(one in some).lower() for some in (with_subtype, with_number, with_guid, with_microcode)]
        rows.append('    {%s, List::%s}' % (', '.join(flags), of_types.get(one, 'Type')))
    body += [',\n'.join(rows), '}};', '', '}  // namespace', '', 'NameList names_of(List list) noexcept {',
             '    switch (list) {']
    body += ['    case List::%s: return view_of(%s);' % (name, constant(name)) for name in sorted(all_lists)]
    body += ['    }', '    return NameList();', '}', '', 'TypeFacts facts_of(Type type) noexcept {',
             '    return TYPE_FACTS[static_cast<std::size_t>(type)];', '}', '', '}  // namespace utef', '']
    return {'names.h': '\n'.join(head), 'names.cpp': '\n'.join(body)}


def constant(name):
    return re.sub('(?<!^)([A-Z])', r'_\1', name).upper() + '_NAMES'


def main():
    if sys.argv[1:] not in ([], ['--check']):
        sys.exit(__doc__)
    old = []
    for name, text in make().items():
        path = os.path.join(CPP, 'src', 'utef', name)
        if sys.argv[1:]:
            with open(path, encoding='utf-8') as file:
                old += [name] if file.read() != text else []
        else:
            with open(path, 'w', encoding='utf-8', newline='\n') as file:
                file.write(text)
    if old:
        sys.exit('Not up to date with the schema: %s. Run make_names.py' % ', '.join(old))


if __name__ == '__main__':
    main()
