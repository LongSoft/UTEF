# SPDX-License-Identifier: BSD-2-Clause
"""Writes the JSON Schema of UTEF. The fixed names come from the enums of UEFITool's code:
python3 -I schema/make_schema.py UEFITOOL_COMMON SCHEMA_FILE

What readers of version 1 go by never changes, whatever the code has later. Those lists come from the schema beside this
script, and are written as they are there."""
import json
import os
import re
import sys

COMMON, OUT = sys.argv[1:]
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'utef.schema.json'), encoding='utf-8') as f:
    FROZEN = {name: rule for name, rule in json.load(f)['$defs'].items() if name.startswith('first-type')}


def text(name):
    return re.sub(r'//[^\n]*', '', open('%s/%s' % (COMMON, name), encoding='utf-8').read())


def fixed(name):
    """An enumerator as a fixed name: BootGuardPostIbb is boot-guard-post-ibb"""
    name = name.replace('x86128k', 'X86-128k').replace('SysF', 'Sysf')
    return re.sub(r'(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])', '-', name).lower()


def enums(source, pattern):
    """{name of the enum or its namespace: its enumerators}"""
    one = re.compile(r'^\s*([A-Za-z]\w*)\s*(?:=[^,}]*)?(?:,|$)', re.M)
    return {m[1]: one.findall(m[2]) for m in re.finditer(pattern, source)}


types_h, types_cpp = text('types.h'), text('types.cpp')
types = [t for t in enums(types_h, r'enum (ItemTypes)[^{]*\{([^}]*)\}')['ItemTypes'] if t != 'Root']
groups = enums(types_h, r'enum (\w+Subtypes) \{([^}]*)\}')


def subtype(name):
    """Without what only repeats the type: Ffs2Volume is ffs2"""
    group = next(g for g, names in groups.items() if name in names)
    noun = 'AmiRomArea' if group == 'AmiRomLayoutEntrySubtypes' else group[:-len('Subtypes')]
    words = re.findall(r'[A-Z][a-z0-9]*', noun)
    for i in range(len(words)):
        end = ''.join(words[i:])
        if name.endswith(end) and name != end:
            return fixed(name[:-len(end)])
    if name.startswith(noun):  # ControllerFirmwareLoader
        return fixed(name[len(noun):])
    raise ValueError(name)


subtypes, seen = {}, set()
body = types_cpp[types_cpp.index('UString itemSubtypeToUString'):]
body = body[:body.index('UString compressionTypeToUString')]
cases = []
for line in body.split('\n'):
    case = re.findall(r'case Types::(\w+):', line)
    if case:
        if any(c in subtypes for c in cases):
            cases = []
        cases += case
    for name in re.findall(r'(?:subtype == |case )Subtypes::(\w+)', line):
        seen.add(name)
        for c in cases:
            subtypes.setdefault(c, []).append(subtype(name))
    if 'break;' in line or 'return ' in line and 'case Types' in line:
        cases = []
subtypes['Region'] = [subtype(n) for g in ('RegionSubtypes', 'DirectoryRegionSubtypes') for n in groups[g][:20]]
FILES = {1: 'raw', 2: 'freeform', 3: 'sec-core', 4: 'pei-core', 5: 'dxe-core', 6: 'pei-module', 7: 'dxe-driver',
         8: 'combined-pei-dxe', 9: 'application', 10: 'smm-module', 11: 'volume-image', 12: 'combined-smm-dxe',
         13: 'smm-core', 14: 'mm-standalone-module', 15: 'mm-standalone-core', 0xC3: 'phoenix-flash-code', 0xF0: 'pad'}
SECTIONS = {1: 'compressed', 2: 'guid-defined', 3: 'disposable', 0x10: 'pe32', 0x11: 'pic', 0x12: 'te',
            0x13: 'dxe-depex', 0x14: 'version', 0x15: 'ui', 0x16: '16-bit', 0x17: 'volume-image',
            0x18: 'freeform-guid', 0x19: 'raw', 0x1B: 'pei-depex', 0x1C: 'mm-depex', 0x20: 'insyde-postcode',
            0xF0: 'phoenix-postcode', 0x1A: 'phoenix-pe32', 0xC4: 'phoenix-code-reference'}
subtypes['File'], subtypes['Section'] = list(FILES.values()), list(SECTIONS.values())
cbfs = text('formats/coreboot/coreboot_cbfs.cpp')
cbfs = cbfs[cbfs.index('UString cbfsFileSubtypeToUString'):]
cbfs = cbfs[:cbfs.index('\n}')]
subtypes['CbfsFile'] = [n.lower().replace('_', '-') for n in re.findall(r'case CBFS_(?:FILE|SUBTYPE)_(\w+):', cbfs)]
PACKINGS = ['efi11', 'tiano', 'lzma', 'lzma-intel-legacy', 'lzma-x86', 'gzip', 'zlib', 'brotli', 'lzma-split-code',
            'lz4', 'zstd', 'xz', 'huffman', 'xor', 'chunks', 'unknown']
outcome, builder, effects = text('buildoutcome.h'), text('ffsbuilder.h'), text('records.h')
space = r'namespace (\w+) \{\s*enum : UINT8 \{([^}]*)\}'
risks = [fixed(n) for n in enums(outcome, space)['RiskKinds'] if n != 'Last']
refusals = [fixed(n) for n in enums(outcome, space)['RefusalKinds']]
errors = [fixed(n).replace('needs-version3', 'needs-newer-version')
          for n in enums(builder, space)['ReplaceErrors'] if n != 'None']
results = [fixed(n) for n in enums(builder, space)['BuildResults']]


def REF(name):
    return {'$ref': '#/$defs/' + name}


def ENUM(*names):
    return {'enum': list(names)}


def LIST(of, most=None):
    return dict({'type': 'array', 'items': of, 'minItems': 1}, **({'maxItems': most} if most else {}))


NUMBER, COUNT, TEXT, HEX = REF('number'), REF('count'), REF('text'), REF('hex')
OWN = {'patternProperties': {'^x-': True}, 'additionalProperties': False}
LARGEST_FILE = 2 ** 32


def shape(required, optional=None, **more):
    """An object that has no other fields than these and those that begin with x-"""
    fields = dict(required, **(optional or {}))
    return dict({'type': 'object', 'properties': fields, 'required': list(required)}, **OWN, **more)


def line(kind, required, optional=None, **more):
    return shape(dict({'kind': {'const': kind}}, **required), optional, **more)


def when(field, names, then=None, other=None):
    """What holds if a field has one of these values, and what holds otherwise"""
    rule = {'if': {'properties': {field: ENUM(*names)}, 'required': [field]}}
    return dict(rule, **({'then': then} if then else {}), **({'else': other} if other else {}))


def beside(field, then):
    """What holds if a field is there"""
    return {'if': {'required': [field]}, 'then': then}


def none_of(*fields):
    return {field: False for field in fields}


def without(*fields):
    return {'properties': none_of(*fields)}


def with_(*fields):
    return {'required': list(fields)}


ITEM_OF_OUTCOME = dict({'type': 'object', 'properties': {'item': REF('item'), 'text': TEXT},
                        'anyOf': [with_('item'), with_('text')]}, **OWN)


# Which types are what. A new one is added here
KINDS_OF_ITEMS = {'file': ['file'], 'section': ['section'], 'volume': ['volume'],
                  'microcode': ['intel-microcode', 'amd-microcode']}


def item_rules():
    with_subtypes = [t for t in types if t in subtypes]
    rest = dict({'header': {'const': 0}}, **none_of('tail', 'alignment', 'inner', 'packing'))
    root = dict({'at': {'const': 0}, 'place': {'type': 'array', 'maxItems': 1}},
                **none_of('alignment', 'inner', 'packing', 'continues', 'image_ranges'))
    files, sections, volumes, microcode = KINDS_OF_ITEMS.values()
    rules = [when('type', files + sections, with_('number'), without('number')),
             when('type', files + sections + volumes, None, without('guid')),
             when('type', [fixed(t) for t in with_subtypes], with_('subtype'), without('subtype')),
             when('type', microcode, with_('microcode'), without('microcode')),
             beside('guid', without('name')),
             beside('continues', {'properties': rest}),
             when('path', ['0'], {'properties': root})]
    same = {}
    for t in with_subtypes:
        same.setdefault(tuple(dict.fromkeys(subtypes[t] + ['unknown'])), []).append(fixed(t))
    return rules + [when('type', of, {'properties': {'subtype': ENUM(*names)}}) for names, of in same.items()]


HEADER_TYPE = {'type': 'integer', 'minimum': 0, 'maximum': 255}
HOB_TYPE = {'type': 'integer', 'minimum': 0, 'maximum': 65535}
CODE = {'type': 'string', 'pattern': '^[A-Za-z0-9]+(-[A-Za-z0-9]+)*$'}
SECTION_TO_PATCH = {'anyOf': [with_('guid', 'number'),
                              {'properties': {'type': {'const': 'section'}}, 'required': ['type']}]}
LIST_OF_OUTCOME = shape({'form': ENUM('utef', 'text')}, {'sha256': REF('sha256')})
COVERAGE = shape({'amount': ENUM('partial', 'full'), 'by': ENUM('hash', 'signature'),
                  'result': ENUM('valid', 'invalid', 'not-verified')})

kinds = {
    'start': line(
        'start',
        {'format': {'const': 'utef'}, 'version': {'type': 'integer', 'const': 1},
         'content': ENUM('tree', 'findings', 'changes', 'outcome', 'run')},
        {'program': TEXT, 'program_version': TEXT, 'image': REF('file'), 'data': REF('file'), 'list': LIST_OF_OUTCOME,
         'plan': {'type': 'boolean', 'const': True}},
        allOf=[when('content', ['changes'], None, with_('program', 'program_version')),
               when('content', ['tree'], None, without('data')),
               when('content', ['outcome'], None, without('list', 'plan')),
               beside('data', with_('image')),
               beside('program', with_('program_version')),
               beside('program_version', with_('program'))]),
    'end': line(
        'end', {},
        {'exit': ENUM('done', 'wrong-arguments', 'wrong-list', 'wrong-file', 'refused', 'open-questions',
                      'nothing-to-change', 'no-memory', 'ended-otherwise'),
         'exit_code': NUMBER, 'new_image': REF('file')},
        allOf=[beside('exit_code', with_('exit')), when('exit', ['done'], None, without('new_image'))]),
    'problem': line('problem', {'text': TEXT}),
    'item': line(
        'item',
        {'path': REF('path'), 'place': REF('place'), 'type': REF('type'), 'at': NUMBER, 'header': NUMBER,
         'body': NUMBER},
        {'subtype': REF('name'), 'number': HEADER_TYPE, 'tail': COUNT, 'alignment': COUNT, 'guid': REF('guid'),
         'name': TEXT, 'text': TEXT, 'packing': ENUM(*PACKINGS), 'inner': REF('range'),
         'image_ranges': LIST(REF('range'), 2), 'continues': REF('item'), 'address': HEX, 'microcode': HEX,
         'coverage': COVERAGE, 'info': TEXT},
        allOf=item_rules()),
    'message': line('message', {'level': ENUM('info', 'warning', 'error'), 'code': CODE, 'text': TEXT},
                    {'item': REF('item'), 'module': COUNT}),
    'change': line(
        'change',
        {'do': ENUM('replace', 'insert', 'remove', 'keep', 'patch'), 'item': REF('item-name')},
        {'part': ENUM('body'), 'position': ENUM('before', 'after', 'into'), 'file': REF('file-name'),
         'sha256': REF('sha256'), 'size': REF('file-size'), 'bytes': REF('bytes'), 'patches': LIST(REF('patch'), 64)},
        allOf=[when('do', ['patch'], {'required': ['patches'], 'properties': {'item': SECTION_TO_PATCH}},
                    without('patches')),
               when('do', ['insert'], with_('position'), without('position')),
               when('do', ['replace'], None, without('part')),
               when('do', ['replace', 'insert'], {'oneOf': [with_('file'), with_('bytes')]}, without('file', 'bytes')),
               {'if': with_('file'), 'then': True, 'else': without('sha256', 'size')}]),
    'remark': line('remark', {'level': ENUM('info', 'error'), 'text': TEXT},
                   {'line': COUNT, 'items': LIST(REF('item'))}),
    'resolved': line('resolved', {'line': COUNT, 'items': LIST(REF('item'))}),
    'refusal': line(
        'refusal', {'reason': ENUM(*refusals)},
        {'error': ENUM(*errors), 'missing': NUMBER, 'tried': ITEM_OF_OUTCOME, 'in_the_way': ITEM_OF_OUTCOME,
         'ways_out': TEXT},
        allOf=[when('reason', ['build'], None, without('error')),
               when('error', ['no-room', 'size-too-large'], None, without('missing'))]),
    'question': line('question', {'risk': ENUM(*risks), 'text': TEXT, 'allowed': {'type': 'boolean'}},
                     {'items': LIST(ITEM_OF_OUTCOME)}),
    'note': line('note', {'text': TEXT}, {'item': REF('item')}),
    'log': line('log', {'result': ENUM(*results), 'text': TEXT},
                {'item': REF('item'), 'causes': LIST(REF('item')), 'written': LIST(REF('range')),
                 'packed_size': COUNT}),
    'module': line('module', {'id': COUNT, 'role': ENUM('main', 'needed')},
                   {'item': REF('item'), 'text': TEXT, 'wanted_for': REF('guid')},
                   allOf=[when('role', ['needed'], None, without('wanted_for'))]),
    'call': line(
        'call',
        {'module': COUNT, 'what': ENUM('entry', 'notification', 'handler'),
         'ending': ENUM('returned', 'loop', 'waits', 'fault', 'limit', 'reset', 'exit')},
        {'guid': REF('guid'), 'number': NUMBER, 'status': HEX, 'status_name': REF('name'), 'address': HEX,
         'reason': TEXT},
        allOf=[when('ending', ['returned'], dict(with_('status'), **without('reason')),
                    dict(with_('reason'), **without('status', 'status_name'))),
               when('what', ['entry'], without('guid', 'number')),
               when('what', ['notification'], with_('guid'))]),
    'interface': line(
        'interface',
        {'guid': REF('guid'), 'change': ENUM('installed', 'removed', 'found', 'called', 'missing', 'unmet',
                                             'waited-for', 'stand-in')},
        {'module': COUNT, 'provider': COUNT, 'function': NUMBER, 'times': NUMBER}),
    'variable': line(
        'variable',
        {'module': COUNT, 'guid': REF('guid'), 'name': TEXT, 'change': ENUM('read', 'missing', 'written', 'deleted')},
        {'bytes': REF('bytes-or-none')}),
    'handler': line(
        'handler',
        {'module': COUNT, 'how': ENUM('guid', 'any', 'software', 'sleep', 'io-trap', 'timer', 'gpi', 'power-button',
                                      'standby-button', 'usb'),
         'function': HEX},
        {'guid': REF('guid'), 'number': NUMBER},
        allOf=[when('how', ['guid'], dict(with_('guid'), **without('number')), without('guid'))]),
    'access': line(
        'access',
        {'module': COUNT, 'how': ENUM('read', 'write', 'run'), 'where': ENUM('buffer', 'outside'), 'address': HEX,
         'size': NUMBER, 'from': HEX, 'times': NUMBER}),
    'code': line('code', {'value': HEX}, {'code_type': HEX, 'port': HEX}, oneOf=[with_('code_type'), with_('port')]),
    'hob': line('hob', {'number': HOB_TYPE, 'bytes': REF('bytes-or-none')}, {'module': COUNT}),
    'service': line('service', {'name': TEXT, 'times': NUMBER}, {'module': COUNT}),
    'made-up': line('made-up', {'text': TEXT, 'times': NUMBER}),
    'state': line('state', {'boot_mode': HEX, 'ignored_writes': NUMBER}, {'buffer': REF('bytes-or-none')}),
}
SEGMENT = r'[^/\\:\u0000-\u001f\u007f-\u009f]+'
ROW = '(0|[1-9][0-9]*)'
WHICH = ('One of several items, such as the second of three, or all of them. The first number is never the larger one, '
         'which a schema can\'t check')
BY_CONTENTS = [shape({'region': ENUM(*subtypes['Region'])}, {'which': REF('which')}),
               shape({'guid': REF('guid')}, {'number': HEADER_TYPE, 'which': REF('which')}),
               shape({'volume': REF('guid')}, {'which': REF('which')}),
               shape({'microcode': HEX}, {'which': REF('which')})]


def letters(pattern, description=None, **more):
    """A string of this form"""
    return dict({'description': description} if description else {}, type='string', **more, pattern=pattern)


defs = {
    'number': {'description': 'A size, a place or a count', 'type': 'integer', 'minimum': 0, 'maximum': 2 ** 53 - 1},
    'count': {'description': 'A number that begins with 1', 'type': 'integer', 'minimum': 1, 'maximum': 2 ** 53 - 1},
    'file-size': {'type': 'integer', 'minimum': 0, 'maximum': LARGEST_FILE},
    'text': {'description': 'Text for people, or from the image', 'type': 'string', 'minLength': 1,
             'maxLength': 65536},
    'name': letters('^[a-z0-9]+(-[a-z0-9]+)*$', 'A fixed name'),
    'path': letters(r'^%s(\.%s){0,127}$' % (ROW, ROW), 'The rows that lead to an item, from the root on'),
    'guid': letters('^[0-9A-F]{8}(-[0-9A-F]{4}){3}-[0-9A-F]{12}$'),
    'sha256': letters('^[0-9a-f]{64}$'),
    'hex': letters('^0x(0|[1-9a-f][0-9a-f]{0,15})$', 'An address, or a value of the processor or the chipset'),
    'bytes': letters('^([0-9a-f]{2})+$'),
    'bytes-or-none': letters('^([0-9a-f]{2})*$'),
    'digits': letters('^([0-9a-f.]{2})+$',
                      'Bytes in hex digits, with a . for a digit that can be any or stays as it is'),
    'file-name': letters('^%s(/%s)*$' % (SEGMENT, SEGMENT),
                         'A file below the folder of the list. utef.md has more rules, for writers as well',
                         maxLength=4096),
    'range': shape({'at': NUMBER, 'size': NUMBER}),
    'file': shape({'sha256': REF('sha256'), 'size': REF('file-size')}),
    'which': letters('^(all|[1-9][0-9]*/[1-9][0-9]*)$', WHICH),
    'patch': shape({'write': REF('digits')}, {'find': dict(REF('digits'), maxLength=8192), 'offset': NUMBER},
                   oneOf=[with_('find'), with_('offset')]),
    'type': {'description': 'The type of an item, as programs write it today. A reader accepts any other name too',
             'enum': [fixed(t) for t in types]},
    **FROZEN,
    'kinds-of-items': {'description': 'Which types are files, sections, volumes and updates of microcode. A change '
                                      'finds only these by a GUID, a number or a microcode',
                       'properties': {kind: ENUM(*names) for kind, names in KINDS_OF_ITEMS.items()}},
    'place': dict(LIST(REF('range'), 32),
                  description='Where an item lies: in the image, then in the data that each item before has inside'),
    'item': shape({'place': REF('place'), 'type': REF('type')}, {'guid': REF('guid'), 'path': REF('path')},
                  description='An item of the image'),
    'item-name': {'description': 'What a change names an item by', 'oneOf': [REF('item'), *BY_CONTENTS]},
}
defs.update({'line-' + k: v for k, v in kinds.items()})
schema = {'$schema': 'https://json-schema.org/draft/2020-12/schema', 'title': 'A line of UTEF, version 1',
          'type': 'object', 'properties': {'kind': ENUM(*kinds)}, 'required': ['kind'],
          'allOf': [{'if': {'properties': {'kind': {'const': k}}}, 'then': REF('line-' + k)} for k in kinds],
          '$defs': defs}


def dump(value, indent=0, width=115):
    """JSON whose short parts stay on a line"""
    flat = json.dumps(value)
    if indent + len(flat) <= width - 1 or not isinstance(value, (dict, list)) or not value:
        return flat
    pad = ' ' * (indent + 1)
    if isinstance(value, dict):
        parts = []
        for key, inner in value.items():
            name = json.dumps(key)
            part = name + ': ' + dump(inner, indent + 1, width)
            is_too_long = len(pad) + len(name) + 2 + len(json.dumps(inner)) > width - 1
            if is_too_long and isinstance(inner, (dict, list)) and '\n' not in part:
                part = name + ':\n' + pad + ' ' + dump(inner, indent + 2, width)
            parts.append(part)
        return '{\n' + ',\n'.join(pad + p for p in parts) + '\n' + ' ' * indent + '}'
    rows, row = [], ''
    for part in (dump(v, indent + 1, width) for v in value):
        if row and ('\n' in part or '\n' in row or len(pad) + len(row) + len(part) + 3 > width):
            rows.append(row)
            row = ''
        row += (', ' if row else '') + part
    rows.append(row)
    return '[\n' + ',\n'.join(pad + r for r in rows) + '\n' + ' ' * indent + ']'


gone = set(FROZEN['first-type']['enum']) - set(defs['type']['enum'])
if gone:
    sys.exit('Version 1 has types that the code has no more: ' + ', '.join(sorted(gone)))
with open(OUT, 'w', encoding='utf-8') as f:
    f.write(dump(schema) + '\n')
with open(OUT, encoding='utf-8') as f:
    assert json.load(f) == schema
counts = [(types, 'types'), (kinds, 'kinds'), (risks, 'risks'), (refusals, 'refusals'), (errors, 'errors'),
          (results, 'results')]
print(', '.join('%d %s' % (len(names), what) for names, what in counts))
for t in types:
    if t in subtypes:
        print(fixed(t) + ':', ' '.join(subtypes[t]))
unused = [n for g, names in groups.items() if g != 'RegionSubtypes' for n in names
          if n not in seen and 'DirectoryRegion' not in n]
print('Subtypes that no type has:', ' '.join(unused) or 'none')
