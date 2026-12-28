# SPDX-License-Identifier: BSD-2-Clause
"""Streams with every fixed name of the schema, and with an unknown one in each field. run.py makes them, so that they
always fit the schema beside it. A reader with a wrong list of names, or with one where none counts, gets one wrong."""
import itertools
import json
import os

UNKNOWN = 'no-such-name'  # Has the form of a name
GUID = '000000A6-1111-4111-8111-0000000000A6'
RETURNED, STOPPED = {'status': '0x0'}, {'reason': 'It did not return'}
# The fields of reports in which any name is accepted. Those of items are in accepted_streams
OPEN = {('refusal', 'reason'), ('refusal', 'error'), ('question', 'risk'), ('log', 'result'), ('handler', 'how'),
        ('call', 'ending')}


def load(examples):
    with open(os.path.join(os.path.dirname(examples), 'schema', 'utef.schema.json'), encoding='utf-8') as f:
        return json.load(f)['$defs']


def names_of(schema, line, field):
    return schema['line-' + line]['properties'][field]['enum']


def subtypes_of(schema):
    """The subtypes of each type that has some"""
    found = {}
    for rule in schema['line-item']['allOf']:
        names = rule.get('then', {}).get('properties', {}).get('subtype')
        if isinstance(names, dict):
            found.update((kind, names['enum']) for kind in rule['if']['properties']['type']['enum'])
    return found


def item(row, kind, subtype=None, **more):
    """An item of one byte, the one of this number in the root"""
    line = {'kind': 'item', 'path': '0.%d' % row, 'type': kind, 'at': row, 'header': 0, 'body': 1,
            'place': [{'at': row, 'size': 1}], **more}
    if subtype:
        line['subtype'] = subtype
    if kind in ('file', 'section'):
        line['number'] = 1
    if kind in ('intel-microcode', 'amd-microcode'):
        line['microcode'] = '0x1'
    return line


def items_of(schema):
    """An item for each type with each of its subtypes, for each way of packing, and for each coverage"""
    subtypes, rows = subtypes_of(schema), []
    for kind in schema['type']['enum']:
        rows += [(kind, name, {}) for name in subtypes.get(kind, [None])]
    rows += [('section', 'compressed', {'packing': name}) for name in names_of(schema, 'item', 'packing')]
    fields = schema['line-item']['properties']['coverage']['properties']
    rows += [('padding', 'data', {'coverage': dict(zip(('amount', 'by', 'result'), values))})
             for values in itertools.product(*(fields[name]['enum'] for name in ('amount', 'by', 'result')))]
    return [item(row, kind, name, **more) for row, (kind, name, more) in enumerate(rows)]


def run_lines(schema):
    """Lines of a run, behind that of its only driver"""
    def names(line, field):
        return names_of(schema, line, field)
    for number, role in enumerate(names('module', 'role'), 2):
        yield {'kind': 'module', 'id': number, 'role': role}
    for ending in names('call', 'ending'):
        for what in names('call', 'what'):
            line = {'kind': 'call', 'module': 1, 'what': what, 'ending': ending}
            yield {**line, **({'guid': GUID} if what == 'notification' else {}),
                   **(RETURNED if ending == 'returned' else STOPPED)}
    for change in names('interface', 'change'):
        yield {'kind': 'interface', 'guid': GUID, 'change': change}
    for change in names('variable', 'change'):
        yield {'kind': 'variable', 'module': 1, 'guid': GUID, 'name': 'Setup', 'change': change}
    for how in names('handler', 'how'):
        line = {'kind': 'handler', 'module': 1, 'how': how, 'function': '0x1000'}
        yield {**line, 'guid': GUID} if how == 'guid' else line
    for how in names('access', 'how'):
        for where in names('access', 'where'):
            yield {'kind': 'access', 'module': 1, 'how': how, 'where': where, 'address': '0x0', 'size': 1,
                   'from': '0x0', 'times': 1}


def outcome_lines(schema):
    def names(line, field):
        return names_of(schema, line, field)
    for level in names('remark', 'level'):
        yield {'kind': 'remark', 'level': level, 'text': 'x'}
    for reason in names('refusal', 'reason'):
        yield {'kind': 'refusal', 'reason': reason}
    for error in names('refusal', 'error'):
        yield {'kind': 'refusal', 'reason': 'build', 'error': error}
    for risk in names('question', 'risk'):
        yield {'kind': 'question', 'risk': risk, 'text': 'x', 'allowed': True}
    for result in names('log', 'result'):
        yield {'kind': 'log', 'result': result, 'text': 'x'}


def message_lines(schema):
    levels = names_of(schema, 'message', 'level')
    return [{'kind': 'message', 'level': level, 'code': 'x', 'text': 'x'} for level in levels]


def change_lines(schema, items):
    """A change for each type, by its place, and one for each region that has a name"""
    first = {}
    for line in items:
        first.setdefault(line['type'], line)
    pointers = [({'place': line['place'], 'type': kind}, line['path']) for kind, line in first.items()]
    regions = {line['subtype']: line['path'] for line in items if line['type'] == 'region'}
    named = next(one['properties']['region']['enum'] for one in schema['item-name']['oneOf'] if 'region' in one.get(
        'properties', {}))
    pointers += [({'region': name}, regions[name]) for name in named]
    return [({'kind': 'change', 'do': 'keep', 'item': pointer}, path) for pointer, path in pointers]


def stream(image, content, lines, exit_name='done', **more):
    start = {'kind': 'start', 'format': 'utef', 'version': 1, 'content': content, 'program': 'Names',
             'program_version': '1', 'image': image, **more}
    end = {'kind': 'end'} if content == 'changes' else {'kind': 'end', 'exit': exit_name, 'exit_code': 0}
    return [start, *lines, end]


def reports_with_unknown(schema, image):
    """Whether it is accepted, and a stream with one unknown name in a line that is accepted with the known one"""
    main = {'kind': 'module', 'id': 1, 'role': 'main'}
    refusal = {'kind': 'refusal', 'reason': 'build'}
    for content, before, lines, exit_name, fields in (
            ('run', [main], run_lines(schema), 'done', ('role', 'what', 'ending', 'change', 'how', 'where')),
            ('outcome', [refusal], outcome_lines(schema), 'refused', ('level', 'reason', 'error', 'risk', 'result')),
            ('findings', [], message_lines(schema), 'done', ('level',))):
        seen = set()
        for line in lines:
            for field in fields:
                if field in line and (line['kind'], field) not in seen and line.get('how') != 'guid':
                    seen.add((line['kind'], field))
                    if field == 'ending':
                        line = {name: line[name] for name in line if name != 'status'} | STOPPED
                    changed = stream(image, content, [*before, {**line, field: UNKNOWN}], exit_name)
                    yield (line['kind'], field) in OPEN, changed


def refused_streams(image, root):
    """Streams that are refused for one unknown name outside of the lines of reports"""
    refusal = {'kind': 'refusal', 'reason': 'build'}
    yield stream(image, 'findings', [], UNKNOWN)
    yield stream(image, UNKNOWN, [])
    yield stream(image, 'outcome', [refusal], 'refused', list={'form': UNKNOWN})
    for field in ('amount', 'by', 'result'):
        coverage = {'amount': 'full', 'by': 'hash', 'result': 'valid', field: UNKNOWN}
        yield stream(image, 'tree', [root, item(0, 'padding', 'data', coverage=coverage)])
    place = {'place': [{'at': 0, 'size': 1}], 'type': 'padding'}
    change = {'kind': 'change', 'do': 'keep', 'item': place}
    insert = {**change, 'do': 'insert', 'position': 'before', 'bytes': '00'}
    replace = {**change, 'do': 'replace', 'part': 'body', 'bytes': '00'}
    for line in ({**change, 'do': UNKNOWN}, {**insert, 'position': UNKNOWN}, {**replace, 'part': UNKNOWN},
                 {**change, 'item': {**place, 'type': UNKNOWN}}, {**change, 'item': {'region': UNKNOWN}}):
        yield stream(image, 'changes', [line])


def accepted_streams(schema, image, root):
    """Streams with unknown names of items, and how many items each has"""
    some = [item(0, 'padding', UNKNOWN), item(1, 'section', UNKNOWN, packing=UNKNOWN), item(2, UNKNOWN),
            item(3, UNKNOWN, UNKNOWN), item(4, UNKNOWN, number=1, guid=GUID), item(5, UNKNOWN, microcode='0x1'),
            item(6, 'free-space', UNKNOWN), {**root, 'path': '0.7', 'at': 7, 'body': 1, 'type': UNKNOWN,
                                             'place': [{'at': 7, 'size': 1}]}]
    yield stream(image, 'tree', [root, *some]), len(some) + 1
    yield stream(image, 'tree', [{**root, 'type': UNKNOWN, 'subtype': UNKNOWN}]), 1
    pointer = {'place': [{'at': 0, 'size': 1}], 'type': UNKNOWN}
    yield stream(image, 'findings', [{**message_lines(schema)[0], 'item': pointer}]), None


def write(folder, examples, _):
    """Writes the streams into a folder, and returns entries for them like those of vectors.json"""
    schema, entries = load(examples), {}
    with open(os.path.join(examples, 'tree.utef'), encoding='utf-8') as f:
        image, root = json.loads(f.readline())['image'], json.loads(f.readline())
    with open(os.path.join(examples, 'tree.utef.data'), 'rb') as f:
        data = f.read(image['size'])

    def put(name, streams, says, **options):
        path = os.path.join(folder, name + '.utef')
        with open(path, 'w', encoding='utf-8', newline='\n') as file:
            file.writelines(json.dumps(line, separators=(',', ':')) + '\n' for one in streams for line in one)
        entries[path] = dict(options, says=says)
        return path

    items = items_of(schema)
    tree = put('names_of_items', [stream(image, 'tree', [root, *items], data=image)],
               [{'accepted': True, 'content': 'tree', 'items': len(items) + 1}])
    with open(tree + '.data', 'wb') as f:
        f.write(data)
    changes = change_lines(schema, items)
    found = [{'line': number, 'items': [path]} for number, (_, path) in enumerate(changes, 2)]
    put('names_in_changes', [stream(image, 'changes', [line for line, _ in changes])],
        [{'accepted': True, 'content': 'changes', 'found': found}], tree=tree)
    exits = names_of(schema, 'end', 'exit')
    put('names_in_reports',
        [stream(image, 'run', [{'kind': 'module', 'id': 1, 'role': 'main'}, *run_lines(schema)]),
         stream(image, 'outcome', outcome_lines(schema), 'refused'),
         *(stream(image, 'outcome', [], 'wrong-list', list={'form': form})
           for form in schema['line-start']['properties']['list']['properties']['form']['enum']),
         *(stream(image, 'findings', message_lines(schema), name) for name in exits)],
        [{'accepted': True, 'content': 'run'}] + [{'accepted': True, 'content': 'outcome'}] * 3
        + [{'accepted': True, 'content': 'findings'}] * len(exits))
    reports = list(reports_with_unknown(schema, image))
    refused = [one for is_right, one in reports if not is_right] + list(refused_streams(image, root))
    put('names_unknown', refused, [{'accepted': False}] * len(refused))
    accepted = [(one, None) for is_right, one in reports if is_right] + list(accepted_streams(schema, image, root))
    put('names_unknown_accepted', [one for one, _ in accepted],
        [{'accepted': True, 'content': one[0]['content'], **({'items': count} if count else {})}
         for one, count in accepted])
    return entries
