# SPDX-License-Identifier: BSD-2-Clause
"""Streams in which one field has a wrong form, is missing, or stands in a line that doesn't have it. run.py makes them.

They come from the schema: each line of LINES has all fields that can be in it together, and each field gets every value
of WRONG that its rule refuses, on every level of its objects and lists. The rest of the stream is right each time."""
import json
import os
import re

GUID, SHA = '000000A6-1111-4111-8111-0000000000A6', '0123456789abcdef' * 4
MOST = 2 ** 53 - 1
IMAGE = {'sha256': SHA, 'size': 4096}
PLACE = [{'at': 0, 'size': 4}]
POINTER = {'place': PLACE, 'type': 'file', 'guid': GUID, 'path': '0.0'}
THING = {'item': POINTER, 'text': 'x'}
ROOT = {'kind': 'item', 'path': '0', 'place': [{'at': 0, 'size': 4096}], 'type': 'image', 'subtype': 'uefi', 'at': 0,
        'header': 0, 'body': 4096}
FILE = {'kind': 'item', 'path': '0.0', 'place': PLACE, 'type': 'file', 'subtype': 'pei-core', 'number': 4, 'guid': GUID,
        'text': 'x', 'at': 0, 'header': 1, 'body': 2, 'tail': 1, 'alignment': 4, 'address': '0xffc00000',
        'packing': 'lzma', 'inner': {'at': 4096, 'size': 8}, 'info': 'x',
        'coverage': {'amount': 'full', 'by': 'hash', 'result': 'valid'}}
# One of a type that no reader knows can have all four fields that only some of the known types have
NEW = {'kind': 'item', 'path': '0.0', 'place': PLACE, 'type': 'no-such-type', 'subtype': 'no-such-subtype', 'number': 4,
       'guid': GUID, 'microcode': '0x906ea', 'at': 0, 'header': 1, 'body': 3}
UPDATE = {'kind': 'item', 'path': '0.0', 'place': PLACE, 'type': 'intel-microcode', 'name': 'x', 'microcode': '0x906ea',
          'at': 0, 'header': 1, 'body': 3}
MAIN = {'kind': 'module', 'id': 1, 'role': 'main'}
REFUSAL = {'kind': 'refusal', 'reason': 'build', 'error': 'no-room', 'missing': 1, 'tried': THING, 'in_the_way': THING,
           'ways_out': 'x'}
PATCHES = [{'find': '00.1', 'write': '0.'}, {'offset': 0, 'write': '00'}]
MESSAGE = {'kind': 'message', 'level': 'info', 'code': 'VOL-012', 'text': 'x', 'item': POINTER}
SECTION = {'guid': GUID, 'number': 16, 'which': '2/3'}

# Data that goes on behind the next item: the item that has all of it, one in it, and the rest
JOINED = {'kind': 'item', 'path': '0.0', 'place': [{'at': 0, 'size': 8}], 'type': 'file', 'subtype': 'raw', 'number': 1,
          'at': 0, 'header': 0, 'body': 8, 'inner': {'at': 4096, 'size': 12}}
INSIDE = {'kind': 'item', 'path': '0.0.0', 'place': [{'at': 0, 'size': 8}, {'at': 4, 'size': 8}], 'type': 'free-space',
          'at': 4100, 'header': 0, 'body': 8, 'image_ranges': [{'at': 4, 'size': 4}, {'at': 16, 'size': 4}]}
REST = {'kind': 'item', 'path': '0.1', 'place': [{'at': 16, 'size': 4}], 'type': 'file', 'subtype': 'raw', 'number': 1,
        'at': 16, 'header': 0, 'body': 4, 'continues': {'place': [{'at': 0, 'size': 8}], 'type': 'file', 'path': '0.0'}}

# For each content the lines in front of the one that is tried, and those that are
LINES = {
    'tree': ([ROOT], [FILE, UPDATE, NEW, dict(MESSAGE, item={'place': ROOT['place'], 'type': 'image'})]),
    'findings': ([], [MESSAGE]),
    'changes': ([], [
        {'kind': 'change', 'do': 'replace', 'part': 'body', 'file': 'a/b.bin', 'sha256': SHA, 'size': 1,
         'item': SECTION},
        {'kind': 'change', 'do': 'insert', 'position': 'before', 'bytes': '00ff', 'item': POINTER},
        {'kind': 'change', 'do': 'patch', 'patches': PATCHES, 'item': SECTION},
        {'kind': 'change', 'do': 'remove', 'item': {'volume': GUID, 'which': 'all'}},
        {'kind': 'change', 'do': 'remove', 'item': {'region': 'bios', 'which': '1/1'}},
        {'kind': 'change', 'do': 'keep', 'item': {'microcode': '0x906ea', 'which': '1/2'}},
        {'kind': 'change', 'do': 'keep', 'item': {'guid': GUID}}]),
    'outcome': ([REFUSAL], [
        REFUSAL, {'kind': 'refusal', 'reason': 'container'},  # Without what goes with one word only
        {'kind': 'refusal', 'reason': 'build', 'error': 'not-packable'}, MESSAGE,
        {'kind': 'remark', 'level': 'error', 'text': 'x', 'line': 1, 'items': [POINTER]},
        {'kind': 'resolved', 'line': 1, 'items': [POINTER, POINTER]},
        {'kind': 'question', 'risk': 'recovery', 'text': 'x', 'allowed': False, 'items': [THING, {'text': 'x'}]},
        {'kind': 'note', 'text': 'x', 'item': POINTER},
        {'kind': 'log', 'result': 'moved', 'text': 'x', 'item': POINTER, 'causes': [POINTER], 'packed_size': 1}]),
    'run': ([MAIN], [
        {'kind': 'module', 'id': 2, 'role': 'needed', 'item': POINTER, 'text': 'x', 'wanted_for': GUID},
        {'kind': 'call', 'module': 1, 'what': 'handler', 'ending': 'returned', 'guid': GUID, 'number': 1,
         'status': '0x0', 'status_name': 'success', 'address': '0x10'},
        {'kind': 'call', 'module': 1, 'what': 'notification', 'ending': 'loop', 'guid': GUID, 'number': 1,
         'reason': 'x'},
        {'kind': 'interface', 'guid': GUID, 'change': 'called', 'module': 1, 'provider': 1, 'function': 1, 'times': 1},
        {'kind': 'variable', 'module': 1, 'guid': GUID, 'name': 'x', 'change': 'read', 'bytes': ''},
        {'kind': 'handler', 'module': 1, 'how': 'guid', 'function': '0x10', 'guid': GUID},
        {'kind': 'handler', 'module': 1, 'how': 'software', 'function': '0x10', 'number': 1},
        {'kind': 'access', 'module': 1, 'how': 'read', 'where': 'outside', 'address': '0x10', 'size': 1, 'from': '0x10',
         'times': 1},
        {'kind': 'code', 'value': '0x10', 'code_type': '0x1'}, {'kind': 'code', 'value': '0x10', 'port': '0x80'},
        {'kind': 'hob', 'number': 65535, 'bytes': '', 'module': 1},
        {'kind': 'service', 'name': 'x', 'times': 1, 'module': 1}, {'kind': 'made-up', 'text': 'x', 'times': 1},
        {'kind': 'state', 'boot_mode': '0x0', 'ignored_writes': 0, 'buffer': ''}, dict(MESSAGE, module=1)])}
EXITS = {'tree': 'done', 'findings': 'done', 'outcome': 'refused', 'run': 'done'}
PROBLEM = {'kind': 'problem', 'text': 'x'}
MOVED = {'kind': 'log', 'result': 'moved', 'text': 'x', 'written': [{'at': 0, 'size': 1}, {'at': 4, 'size': 4}]}
FILE_END = {'kind': 'end', 'exit': 'wrong-file', 'exit_code': 6}
SAVED_END = {'kind': 'end', 'exit': 'done', 'exit_code': 0, 'new_image': IMAGE}

# Fields that refuse a stream if they are in another line than the text says. Readers skip all others that a line
# doesn't have, but for those that the drafts of the format had there. In changes nothing is skipped
RESTRICTED = {'data': IMAGE, 'list': {'form': 'text'}, 'plan': True, 'line': 1, 'new_image': IMAGE, 'image': IMAGE,
              'module': 1, 'continues': POINTER, 'alignment': 1}
OLD_NAMES = {('code', 'type'), ('hob', 'type')}
# Fields that no line has. Every reader skips the first ones, and the others in all contents but changes
OWN = {'x-': None, 'x-a': [{'b': ''}], 'x-kind': 'end'}
UNKNOWN = {'other': None, 'x': 0, 'xa': [1], 'X-a': True, 'a-x': {}, 'x_a': ''}

# The fields in which any name is accepted, with the rule of the schema for the object that they are in
OPEN = {('line-item', 'type'), ('line-item', 'subtype'), ('line-item', 'packing'), ('item', 'type'),
        ('line-refusal', 'reason'), ('line-refusal', 'error'), ('line-question', 'risk'), ('line-log', 'result'),
        ('line-handler', 'how'), ('line-call', 'ending')}
NAME = re.compile(r'^[a-z0-9]+(-[a-z0-9]+)*\Z')

# Values that some rule refuses. Which ones a field refuses is what the schema says
WRONG = [
    None, True, False, 0, 1, 256, 65536, 2 ** 32 + 1, '', ' ', 'x', 'X', '0', '1', '-1', 'a b', 'a_b', 'a-', '-a',
    'a--b', 'é', [], {}, [None], [1], ['x'], [[]], [{}], {'x-a': 1}, {'a': 1},
    # Addresses and bytes
    '0x', '0X1', '0x00', '0x01', '0xA', '0x1g', '0x1' + '0' * 16, '1x0', '10', '0g', 'g0', 'AB', '000', '.', '..',
    '.g', '0:', '0/', '`0', '0 ',
    # Hashes and GUIDs
    SHA[1:], SHA + '0', SHA[1:] + 'g', SHA.upper(), 'g' + SHA[1:], GUID.lower(), GUID[1:], GUID + '0', '{%s}' % GUID,
    GUID.replace('-', ''), GUID.replace('-', ' '), 'G' + GUID[1:], GUID[:-1] + 'G', GUID[1:9] + '0' + GUID[9:],
    GUID.replace('-', '0'), GUID[:8] + '--' + GUID[10:],
    # Paths and picks
    '0.', '.0', '0..1', '0.01', '0.x', '0,1', '0.-1', '0.%d' % (MOST + 1), '0.1' + '0' * 30, '.'.join(['0'] * 129),
    '0/1', '1/0', '1/', '/1', '1/2/3', '01/2', '1/02', '3/2', '1 /2', 'ALL', '1/%d' % (MOST + 1), '%d/1' % (MOST + 1),
    # Names of files
    '/a', 'a/', 'a//b', 'a\\b', 'a:b', 'a\0', 'a\x1f', 'a\x7f', 'a\x80', 'a\x9f', 'a/..', '../a', './a', 'a /b',
    'a./b', 'a/ ', 'a/...', ' . ', 'NUL', 'nul.txt', 'a/con', 'Prn', 'AUX', 'conin$', 'CONOUT$.a', 'clock$', 'COM1',
    'com9.x', 'LPT1', 'lpt9', 'COM¹', 'LPT²', 'com³.x', 'NUL .txt', 'a' * 256, 'a/' + 'é' * 128, 'a/' * 2048 + 'a']
# Those that a pattern of the schema takes and the text refuses. The rule for each is the one of this name in the schema
DEVICE = r'(^|/)(nul|con|prn|aux|conin\$|conout\$|clock\$|(com|lpt)[1-9¹²³]) *(\.|/|$)'
NO_NAME = re.compile(DEVICE + r'|(^|/)[^/]*[. ](/|$)|^a{256}$|é{128}', re.IGNORECASE)
TEXT_ONLY = {'file-name': [value for value in WRONG if type(value) is str and NO_NAME.search(value)],
             'which': ['3/2', '1/%d' % (MOST + 1), '%d/1' % (MOST + 1)],
             'path': ['0.%d' % (MOST + 1), '0.1' + '0' * 30]}
# Values that look odd, and that every reader takes
RIGHT = {'text': ['\0', '\u2028', '\U0001f600' * 65536, 'x' * 65536], 'count': [1, MOST], 'number': [0, MOST],
         'hex': ['0x0', '0x' + 'f' * 16], 'digits': ['..', '.0', '0.', '00' * 4096], 'bytes': ['00', 'ff' * 65536],
         'which': ['all', '1/1', '9/%d' % MOST],
         'file-name': ['a', 'a b', 'a.b', '.a', '..a', ' a', 'COM', 'COM0', 'com10', 'coma', 'NULL', 'xCON', 'com⁴',
                       'COM£', '~', '%00', 'a/' * 2047 + 'ab', 'a' * 255, 'é' * 127, 'a\u2028b', 'a\xa0', '¹',
                       '日本.bin']}


class Rules:
    """The schema, and which values its rules refuse"""
    def __init__(self, examples):
        with open(os.path.join(os.path.dirname(examples), 'schema', 'utef.schema.json'), encoding='utf-8') as f:
            self.all = json.load(f)['$defs']

    def resolved(self, rule):
        """A rule without the reference in it, and the name that it has in the schema, if it has one"""
        name = rule.get('$ref', '').rpartition('/')[2]
        return (dict(self.all[name], **{k: v for k, v in rule.items() if k != '$ref'}), name) if name else (rule, '')

    def form_of(self, rule, right):
        """Of several rules the one for the fields that an object has"""
        rules = [self.resolved(one)[0] for one in rule['oneOf']]
        return next(one for one in rules if set(right) <= set(one['properties']))

    def refuses(self, rule, value):
        """Whether a rule for a value that is no object and no list refuses this one"""
        resolved, name = self.resolved(rule)
        kinds = {'string': str, 'boolean': bool, 'integer': int, 'array': list, 'object': dict}
        rule, kind = resolved, kinds[resolved.get('type', 'string')]
        if type(value) is not kind:
            return True
        if kind is str:
            most = rule.get('maxLength', len(value))
            return (value in TEXT_ONLY.get(name, ()) or not rule.get('minLength', 0) <= len(value) <= most
                    or value not in rule.get('enum', [rule.get('const', value)])
                    or not re.search(rule.get('pattern', '').replace('$', r'\Z'), value))
        if kind is int and not rule.get('minimum', 0) <= value <= rule.get('maximum', MOST):
            return True
        return value != rule.get('const', value)

    def wrong(self, rule, right):
        """Values that are refused in the place of one that is right, and what is wrong with each"""
        given = rule
        rule, name = self.resolved(rule)
        if name == 'item-name':
            rule = self.form_of(rule, right)
        if 'properties' in rule:
            yield from ((value, 'instead of the object') for value in WRONG if type(value) is not dict)
            for field, inside in rule['properties'].items():
                if field in rule.get('required', ()) and field in right:
                    yield {key: value for key, value in right.items() if key != field}, 'without ' + field
                if field in right:
                    yield from (({**right, field: value}, field + ' ' + about)
                                for value, about in self.wrong(inside, right[field])
                                if (name, field) not in OPEN or type(value) is not str or not NAME.search(value))
        elif rule.get('type') == 'array':
            yield from ((value, 'instead of the list') for value in WRONG if type(value) is not list or not value)
            if 'maxItems' in rule:
                yield (right * (rule['maxItems'] + 1))[:rule['maxItems'] + 1], 'with too many entries'
            for at, one in enumerate(right):
                yield from ((right[:at] + [value] + right[at + 1:], 'entry %d %s' % (at + 1, about))
                            for value, about in self.wrong(rule['items'], one))
        else:
            yield from ((value, 'instead of the value') for value in WRONG if self.refuses(given, value))


def stream(content, about, lines, end=None):
    start = {'kind': 'start', 'format': 'utef', 'version': 1, 'content': content, 'program': about[:200],
             'program_version': '1', 'image': IMAGE}
    if content == 'outcome':
        start['list'] = {'form': 'text', 'sha256': SHA}
    if end is None:
        end = {'kind': 'end', **({'exit': EXITS[content], 'exit_code': 0} if content in EXITS else {})}
    return [start, *lines, end]


def shown(value):
    return ascii(value)[:60]


def lines_with_places():
    """Each line that is tried, as its content, the lines of a right stream with it, and its place there"""
    for content, (before, lines) in LINES.items():
        yield from ((content, stream(content, 'x', [*before, line]), len(before) + 1) for line in lines)
        yield from ((content, stream(content, 'x', before), at) for at in (0, len(before) + 1))
    joined = stream('tree', 'x', [ROOT, JOINED, INSIDE, REST])
    yield from (('tree', joined, at) for at in (2, 3, 4))
    yield from (('outcome', stream('outcome', 'x', [MOVED], end=SAVED_END), at) for at in (1, 2))
    yield 'findings', stream('findings', 'x', [PROBLEM], end=FILE_END), 1


def with_wrong_forms(rules):
    """Each line with a wrong form or without a field"""
    for content, lines, at in lines_with_places():
        kind = lines[at]['kind']
        for value, about in rules.wrong({'$ref': '#/$defs/line-' + kind}, lines[at]):
            if type(value) is not dict or kind in ('start', 'end') and value.get('kind') != kind:
                continue  # Its stream would not begin or end there
            changed = [*lines[:at], value, *lines[at + 1:]]
            if changed[0].get('program') == 'x':
                changed[0] = dict(changed[0], program=('%s: %s' % (kind, about))[:200])
            yield changed


def with_other_fields(rules):
    """Each line with each field that only other lines have, and whether that refuses the stream"""
    known = {field for name, rule in rules.all.items() if name.startswith('line-') for field in rule['properties']}
    for content, lines, at in lines_with_places():
        if content == 'changes':
            continue  # Nothing is skipped there
        kind = lines[at]['kind']
        own = set(rules.all['line-' + kind]['properties'])
        own -= {'module'} if kind == 'message' and content != 'run' else set()
        own -= {'data'} if content != 'tree' else set()
        own -= {'list', 'plan'} if content != 'outcome' else set()
        for field in sorted(known - own - {'new_image'} if (content, kind) == ('outcome', 'end') else known - own):
            is_refused = field in RESTRICTED or (kind, field) in OLD_NAMES
            line = {**lines[at], field: RESTRICTED.get(field)}
            changed = [*lines[:at], line, *lines[at + 1:]]
            if at:
                changed[0] = dict(changed[0], program='%s in %s: %s' % (kind, content, field))
            yield changed, is_refused


def with_field(value, name, one):
    """A value with this field in one of its objects, for each of them"""
    if type(value) is dict:
        yield {**value, name: one}
        yield from ({**value, key: changed} for key in value for changed in with_field(value[key], name, one))
    elif type(value) is list:
        yield from ([*value[:at], changed, *value[at + 1:]] for at in range(len(value))
                    for changed in with_field(value[at], name, one))


def with_unknown_fields():
    """Each line with a field that no line has, in each of its objects, and whether that refuses the stream"""
    for content, lines, at in lines_with_places():
        for name, value in (*OWN.items(), *UNKNOWN.items()):
            for line in with_field(lines[at], name, value):
                yield [*lines[:at], line, *lines[at + 1:]], content == 'changes' and name in UNKNOWN


def with_odd_values(rules):
    """Each line with values that look wrong and are right. The long ones come once for each rule"""
    seen = set()

    def alternatives(rule, right):
        rule, name = rules.resolved(rule)
        if name == 'item-name':
            rule = rules.form_of(rule, right)
        for field, inside in rule.get('properties', {}).items():
            if field in right and field not in ('place', 'id', 'module', 'provider'):
                yield from ({**right, field: value} for value in alternatives(inside, right[field]))
        if rule.get('type') == 'array':
            yield from ([value, *right[1:]] for value in alternatives(rule['items'], right[0]))
        for value in RIGHT.get(name, ()):
            if len(str(value)) < 1000 or value not in seen:
                seen.add(value)
                yield value
    for content, (before, lines) in LINES.items():
        for line in lines if content != 'tree' else ():
            for value in alternatives(rules.all['line-' + line['kind']], line):
                yield stream(content, line['kind'], [*before, value])
    for value in RIGHT['text']:
        yield stream('tree', 'info', [ROOT, dict(FILE, info=value)])


def write(folder, examples, _):
    """Writes the streams into a folder, and returns entries for them like those of vectors.json"""
    rules, entries = Rules(examples), {}

    def put(name, streams, is_right):
        path = os.path.join(folder, name + '.utef')
        entries[path] = {'says': []}
        with open(path, 'w', encoding='utf-8', newline='\n') as file:
            for one in streams:
                file.writelines(json.dumps(line, separators=(',', ':'), ensure_ascii=False) + '\n' for line in one)
                says = {'accepted': is_right}
                if is_right:
                    says['content'] = one[0]['content']
                    if says['content'] == 'tree':
                        says['items'] = sum(line['kind'] == 'item' for line in one)
                entries[path]['says'].append(says)

    def put_one_by_one(name, streams, **options):
        """The same with a file for each of the streams, which are all refused"""
        inside = os.path.join(folder, name)
        os.mkdir(inside)
        paths = [os.path.join(inside, '%d.utef' % number) for number in range(len(streams))]
        for path, lines in zip(paths, streams):
            with open(path, 'w', encoding='utf-8', newline='\n') as file:
                file.writelines(json.dumps(line, separators=(',', ':')) + '\n' for line in lines)
        with open(inside + '.txt', 'w', encoding='utf-8', newline='\n') as file:
            file.writelines(path + '\n' for path in paths)
        entries[inside + '.txt'] = dict(options, many=True, says=[{'accepted': False}, None] * len(paths))

    others = [*with_other_fields(rules), *with_unknown_fields()]
    put('forms_right', (lines for _, lines, _ in lines_with_places()), True)
    put('forms_odd', with_odd_values(rules), True)
    put('forms_wrong', with_wrong_forms(rules), False)
    put('fields_skipped', (one for one, is_refused in others if not is_refused), True)
    put('fields_refused', (one for one, is_refused in others if is_refused), False)
    with open(os.path.join(examples, 'tree.utef'), encoding='utf-8') as file:
        start, *lines = [json.loads(line) for line in file]
    wrong = rules.wrong(rules.all['line-start'], start)
    put_one_by_one('forms_of_data', [[value, *lines] for value, about in wrong if about.startswith('data ')],
                   data='tree.utef.data')
    return entries
