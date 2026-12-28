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
# Which of the first types have these fields. That never changes, like the lists in the schema whose names begin so
WITH_NUMBER = {'file', 'section'}
WITH_GUID = {'file', 'section', 'volume'}
WITH_MICROCODE = {'intel-microcode', 'amd-microcode'}
KINDS_AT = 'kinds-of-items'
KINDS = ('file', 'section', 'volume', 'microcode')  # What a change finds by something else than a place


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
            left += (inner for name, inner in one.items() if name != KINDS_AT)  # Its properties are no fields
        elif isinstance(one, list):
            left += one
    return found


def facts_of_types(schema):
    """{a type: (whether it is a first one, whether it has a subtype, a number, a guid, a microcode, and its kind)}"""
    rules = schema['$defs']
    types, first = set(rules['type']['enum']), set(rules['first-type']['enum'])
    with_subtype = set(rules['first-type-with-subtype']['enum'])
    kinds = {name: set(rule['enum']) for name, rule in rules[KINDS_AT]['properties'].items()}
    of_a_kind = [one for names in kinds.values() for one in names]
    if set(kinds) != set(KINDS) or len(of_a_kind) != len(set(of_a_kind)):
        sys.exit('The schema has other kinds of items than before, or a type that is of two kinds')
    if not (with_subtype | WITH_NUMBER | WITH_GUID | WITH_MICROCODE <= first <= types and types >= set(of_a_kind)):
        sys.exit('A list of some types in the schema has one that the list of all of them lacks')
    return {one: (*(one in some for some in (first, with_subtype, WITH_NUMBER, WITH_GUID, WITH_MICROCODE)),
                  next((kind for kind in KINDS if one in kinds[kind]), 'other')) for one in types}


def subtypes_of_types(schema):
    """{a type: its subtypes}, for each type that has some so far"""
    found, needed = {}, set(schema['$defs']['first-type-with-subtype']['enum'])
    for rule in schema['$defs']['line-item']['allOf']:
        then, types = rule.get('then', {}), rule['if'].get('properties', {}).get('type', {}).get('enum', ())
        names = then.get('properties', {}).get('subtype')
        if isinstance(names, dict) and 'enum' in names:
            found.update(dict.fromkeys(types, names['enum']))
        if 'subtype' in then.get('required', ()):
            needed.update(types)
    if not needed <= set(found):
        sys.exit('The schema has no list of subtypes for a type that needs one')
    if any('unknown' not in names for names in found.values()):
        sys.exit('A list of subtypes in the schema has no "unknown"')
    return found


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
    facts, subtypes = facts_of_types(schema), subtypes_of_types(schema)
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
            'enum class List {', filled(with_commas(sorted([*all_lists, 'None'])), '    '), '};', '',
            'typedef View<View<char>> NameList;', '',
            '// The names of a list, sorted by their bytes. List::None has none',
            'NameList names_of(List list) noexcept;', '',
            '// What a type is to a change, which finds only the last four by a GUID, a number or a microcode',
            'enum class ItemKind : unsigned char {',
            filled(with_commas([in_camel_case(kind) for kind in ('other', *KINDS)]), '    '), '};', '',
            'struct TypeFacts {',
            '    // Whether version 1 was published with this type. The next four never change, and count only for',
            '    // such types: an item of any other one can have each of these fields or not, also if it is known',
            '    bool is_first;',
            '    bool has_subtype;   // Always. Any other type can have one too, as its first subtype can come later',
            '    bool has_number;', '    bool has_guid;      // Or can have one', '    bool has_microcode;',
            '    // These two grow with the schema',
            '    ItemKind kind;', '    List subtypes;      // Or List::None', '};', '',
            '// The value of any enum below for a name that is not in its list',
            'const std::uint16_t NOT_IN_LIST = 0xffff;', '']
    for name in sorted(lists):
        names = lists[name]
        names = with_commas([in_camel_case(x) for x in names])
        head += ['enum class %s : std::uint16_t {' % name, filled(names, '    '), '};', '']
    head += ['const std::size_t KEY_COUNT = %d;' % len(lists['Key']), '',
             'const Type UNKNOWN_TYPE = static_cast<Type>(NOT_IN_LIST);', '',
             '// UNKNOWN_TYPE is no first type, and of ItemKind::Other', 'TypeFacts facts_of(Type type) noexcept;', '',
             '}  // namespace utef', '', '#endif', '']

    body = [note, '#include "names.h"', '', '#include <array>', '', 'namespace utef {', 'namespace {', '']
    for name in sorted(all_lists):
        names = all_lists[name]
        body += ['constexpr std::array<View<char>, %d> %s = {{' % (len(names), constant(name)),
                 filled(with_commas(['literal("%s")' % x for x in names]), '    '), '}};', '']
    body += ['constexpr std::array<TypeFacts, %d> TYPE_FACTS = {{' % len(lists['Type'])]
    rows = []
    for one in lists['Type']:
        *flags, kind = facts[one]
        rows.append('    {%s, ItemKind::%s, List::%s}' % (
            ', '.join(str(flag).lower() for flag in flags), in_camel_case(kind), of_types.get(one, 'None')))
    body += [',\n'.join(rows), '}};',
             'constexpr TypeFacts NO_FACTS = {false, false, false, false, false, ItemKind::Other, List::None};', '',
             '}  // namespace', '', 'NameList names_of(List list) noexcept {',
             '    switch (list) {']
    body += ['    case List::%s: return view_of(%s);' % (name, constant(name)) for name in sorted(all_lists)]
    body += ['    case List::None: break;', '    }', '    return NameList();', '}', '',
             'TypeFacts facts_of(Type type) noexcept {', '    const std::size_t at = static_cast<std::size_t>(type);',
             '    return at < TYPE_FACTS.size() ? TYPE_FACTS[at] : NO_FACTS;', '}', '', '}  // namespace utef', '']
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
