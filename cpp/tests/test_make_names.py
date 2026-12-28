# SPDX-License-Identifier: BSD-2-Clause
"""Asks make_names.py about schemas that have grown, and about wrong ones: python3 -I cpp/tests/test_make_names.py"""
import copy
import importlib.util
import json
import os
import sys

sys.dont_write_bytecode = True
SCRIPT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'scripts', 'make_names.py')
FIRST = 'first-type'


def is_refused(ask, schema):
    try:
        ask(schema)
    except SystemExit:
        return True
    return False


def main():
    spec = importlib.util.spec_from_file_location('make_names', SCRIPT)
    script = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(script)
    with open(script.SCHEMA, encoding='utf-8') as file:
        schema = json.load(file)
    grown = copy.deepcopy(schema)
    rules = grown['$defs']
    rules['type']['enum'] += ['much-later-file', 'much-later-thing']
    rules['kinds-of-items']['properties']['file']['enum'].append('much-later-file')
    for rule in rules['line-item']['allOf']:  # What a writer has to do with the new file, and no reader asks for
        types = rule['if'].get('properties', {}).get('type', {}).get('enum', ())
        if 'file' in types:
            types.append('much-later-file')
    rules['line-item']['allOf'].append({'if': {'properties': {'type': {'enum': ['free-space']}}, 'required': ['type']},
                                        'then': {'properties': {'subtype': {'enum': ['much-later-space', 'unknown']}}}})
    facts, before = script.facts_of_types(grown), script.facts_of_types(schema)
    # The growing lists say of which kind a type is, and only the frozen ones which fields it has to have
    nothing = (False,) * 5
    assert facts.pop('much-later-file') == (*nothing, 'file') and facts.pop('much-later-thing') == (*nothing, 'other')
    assert facts == before
    assert {one for one in facts if facts[one][0]} == set(schema['$defs'][FIRST]['enum'])
    assert {one for one in facts if facts[one][1]} == set(schema['$defs'][FIRST + '-with-subtype']['enum'])
    assert before['file'] == (True, True, True, True, False, 'file')
    assert before['volume'] == (True, True, False, True, False, 'volume')
    assert before['amd-microcode'] == (True, False, False, False, True, 'microcode')
    subtypes = script.subtypes_of_types(grown)
    assert subtypes['free-space'] == ['much-later-space', 'unknown']
    assert subtypes.pop('much-later-file') == subtypes['file']
    assert dict(subtypes, **{'free-space': 0}) == dict(script.subtypes_of_types(schema), **{'free-space': 0})
    # No list of types gives a field its name
    assert script.field_names(grown) == script.field_names(schema) and 'section' not in script.field_names(schema)

    for change in (lambda rules: rules['type']['enum'].remove('file'),
                   lambda rules: rules[FIRST]['enum'].remove('amd-microcode'),
                   lambda rules: rules['kinds-of-items']['properties']['file']['enum'].append('volume'),
                   lambda rules: rules['kinds-of-items']['properties']['file']['enum'].append('no-such-type'),
                   lambda rules: rules['kinds-of-items']['properties'].update(other={'enum': ['region']})):
        wrong = copy.deepcopy(schema)
        change(wrong['$defs'])
        assert is_refused(script.facts_of_types, wrong)
    for names in ({'description': 'A form without a list'}, {'enum': ['uefi', 'aptio-signed']}):
        wrong = copy.deepcopy(schema)
        for rule in wrong['$defs']['line-item']['allOf']:
            if rule['if'].get('properties', {}).get('type', {}).get('enum') == ['capsule']:
                rule['then']['properties']['subtype'] = names
        assert is_refused(script.subtypes_of_types, wrong)
    print('Nothing is wrong')


if __name__ == '__main__':
    main()
