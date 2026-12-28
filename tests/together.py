# SPDX-License-Identifier: BSD-2-Clause
"""Streams with one line that has every choice of the fields that depend on each other, right or not. run.py makes them.

Each function of FIELDS yields whether a line is right, by the tables of the text, its content, and the line."""
import itertools
import json
import os

import names

GUID, SHA = '000000A6-1111-4111-8111-0000000000A6', '0123456789abcdef' * 4
IMAGE = {'sha256': SHA, 'size': 4096}
PLACE = [{'at': 0, 'size': 1}]
ROOT = {'kind': 'item', 'path': '0', 'place': [{'at': 0, 'size': 4096}], 'type': 'image', 'subtype': 'uefi', 'at': 0,
        'header': 0, 'body': 4096}
CONTENTS = ('tree', 'findings', 'changes', 'outcome', 'run')


def choices(line, **fields):
    """The line with every choice of these fields, and the names of those that it has then"""
    for count in range(len(fields) + 1):
        for some in itertools.combinations(fields, count):
            yield {**line, **{name: fields[name] for name in some}}, set(some)


def items(schema):
    subtypes, first = names.subtypes_of(schema), schema['first-type']['enum']
    with_subtype = schema['first-type-with-subtype']['enum']
    for kind in (*schema['type']['enum'], names.UNKNOWN):
        needed = {name for name, is_needed in (('subtype', kind in with_subtype),
                                               ('number', kind in ('file', 'section')),
                                               ('microcode', kind in ('intel-microcode', 'amd-microcode')))
                                               if is_needed}
        # A type can get its first subtype. One that version 1 didn't begin with can have all of them, or none
        can_have = {'guid', 'name', 'subtype'} | ({'number', 'microcode'} if kind not in first else set())
        line = {'kind': 'item', 'path': '0.0', 'place': PLACE, 'type': kind, 'at': 0, 'header': 0, 'body': 1}
        for one, has in choices(line, subtype=subtypes.get(kind, ['unknown'])[0], number=1, microcode='0x1', guid=GUID,
                                name='x'):
            has_right_guid = 'guid' not in has or 'name' not in has and (
                kind in ('file', 'volume', 'section') or kind not in first)
            yield needed <= has <= needed | can_have and has_right_guid, 'tree', one


def changes(_):
    item = {'guid': GUID, 'number': 16}
    for do in ('replace', 'insert', 'remove', 'keep', 'patch'):
        for one, has in choices({'kind': 'change', 'do': do, 'item': item}, part='body', position='into', file='a',
                                bytes='00', sha256=SHA, size=1, patches=[{'offset': 0, 'write': '00'}]):
            data = has & {'file', 'bytes', 'sha256', 'size'}
            more = has - data - ({'part'} if do == 'replace' else set())
            is_right = more == {'insert': {'position'}, 'patch': {'patches'}}.get(do, set()) and (
                data == {'bytes'} or 'file' in data and 'bytes' not in data if do in ('replace', 'insert')
                else not data)
            yield is_right, 'changes', one


def items_of_changes(_):
    rights = [{'guid'}, {'guid', 'number'}, {'volume'}, {'region'}, {'microcode'}]
    for kind in ('section', 'file'):
        for item, has in choices({}, guid=GUID, number=16, volume=GUID, region='bios', microcode='0x1', place=PLACE,
                                 type=kind, path='0.0', which='all'):
            is_place = {'place', 'type'} <= has <= {'place', 'type', 'guid', 'path'}
            yield is_place or has - {'which'} in rights, 'changes', {'kind': 'change', 'do': 'remove', 'item': item}
            is_section = is_place and kind == 'section' or has - {'which'} == {'guid', 'number'}
            yield is_section, 'changes', {'kind': 'change', 'do': 'patch', 'item': item,
                                          'patches': [{'offset': 0, 'write': '00'}]}
    for patch, has in choices({}, find='00', offset=0, write='00'):
        yield has in ({'find', 'write'}, {'offset', 'write'}), 'changes', {
            'kind': 'change', 'do': 'patch', 'item': {'guid': GUID, 'number': 16}, 'patches': [patch]}


def refusals(_):
    for reason, error in itertools.product(('build', 'container', names.UNKNOWN),
                                           ('no-room', 'size-too-large', 'not-packable', names.UNKNOWN)):
        thing = {'text': 'x'}
        for one, has in choices({'kind': 'refusal', 'reason': reason}, error=error, missing=0, tried=thing,
                                in_the_way=thing, ways_out='x'):
            is_right = ('error' not in has or reason == 'build') and (
                'missing' not in has or 'error' in has and error in ('no-room', 'size-too-large'))
            yield is_right, 'outcome', one


def modules(_):
    for role in ('main', 'needed'):
        for one, has in choices({'kind': 'module', 'id': 2, 'role': role}, wanted_for=GUID, text='x'):
            yield 'wanted_for' not in has or role == 'needed', 'run', one


def calls(_):
    for what, ending in itertools.product(('entry', 'notification', 'handler'),
                                          ('returned', 'loop', 'exit', names.UNKNOWN)):
        for one, has in choices({'kind': 'call', 'module': 1, 'what': what, 'ending': ending}, guid=GUID, number=1,
                                status='0x0', status_name='success', address='0x0', reason='x'):
            is_named = 'guid' in has if what == 'notification' else what == 'handler' or not has & {'guid', 'number'}
            is_ended = has & {'status', 'reason'} == ({'status'} if ending == 'returned' else {'reason'})
            yield is_named and is_ended and ('status_name' not in has or 'status' in has), 'run', one


def handlers(schema):
    for how in (*names.names_of(schema, 'handler', 'how'), names.UNKNOWN):
        for one, has in choices({'kind': 'handler', 'module': 1, 'how': how, 'function': '0x0'}, guid=GUID, number=1):
            yield has == {'guid'} if how == 'guid' else 'guid' not in has, 'run', one


def codes(_):
    for one, has in choices({'kind': 'code', 'value': '0x0'}, code_type='0x0', port='0x0'):
        yield len(has) == 1, 'run', one


FIELDS = [items, changes, items_of_changes, refusals, modules, calls, handlers, codes]


def end_of(content, is_plan=False):
    if content == 'changes':
        return {'kind': 'end'}
    end = {'kind': 'end', 'exit': 'done', 'exit_code': 0}
    return dict(end, new_image=IMAGE) if content == 'outcome' and not is_plan else end


def start_of(content):
    return {'kind': 'start', 'format': 'utef', 'version': 1, 'content': content, 'program': 'x', 'program_version': '1',
            'image': IMAGE}


def of_lines(schema):
    for some in FIELDS:
        for number, (is_right, content, line) in enumerate(some(schema)):
            start = dict(start_of(content), program='%s %d' % (some.__name__, number))
            end = {'kind': 'end', 'exit': 'refused', 'exit_code': 0} if content == 'outcome' else end_of(content)
            before = {'tree': [ROOT], 'run': [{'kind': 'module', 'id': 1, 'role': 'main'}]}.get(content, [])
            yield is_right, [start, *before, line, end]


def of_starts_and_ends():
    for content in CONTENTS:
        line = {field: start_of(content)[field] for field in ('kind', 'format', 'version', 'content')}
        lines = [ROOT] if content == 'tree' else []
        for start, has in choices(line, program='x', program_version='1', image=IMAGE, list={'form': 'text'},
                                  plan=True):
            writer = has & {'program', 'program_version'}
            is_right = (len(writer) == 2 or content == 'changes' and not writer) and (
                'image' in has or content in ('run', 'changes')) and (content == 'outcome'
                                                                      or not has & {'list', 'plan'})
            yield is_right, [start, *lines, end_of(content, 'plan' in has)]
        for exit_name in ('done', 'wrong-file'):
            for end, has in choices({'kind': 'end'}, exit=exit_name, exit_code=0, new_image=IMAGE):
                is_saved = content == 'outcome' and exit_name == 'done'
                is_right = has == ({'exit', 'exit_code'} | ({'new_image'} if is_saved else set())) and (
                    content != 'tree' or exit_name == 'done')
                yield not has if content == 'changes' else is_right, [start_of(content), *lines, end]


def write(folder, examples, _):
    """Writes the streams into a folder, and returns entries for them like those of vectors.json"""
    entries = {}
    streams = {True: [], False: []}
    for is_right, lines in (*of_lines(names.load(examples)), *of_starts_and_ends()):
        streams[is_right].append(lines)
    for is_right, name in ((True, 'together_right'), (False, 'together_wrong')):
        path = os.path.join(folder, name + '.utef')
        with open(path, 'w', encoding='utf-8', newline='\n') as file:
            file.writelines(json.dumps(line, separators=(',', ':')) + '\n' for lines in streams[is_right]
                            for line in lines)
        entries[path] = {'says': [
            {'accepted': True, 'content': lines[0]['content'],
             **({'items': len(lines) - 2} if lines[0]['content'] == 'tree' else {})} if is_right
             else {'accepted': False}
            for lines in streams[is_right]]}
    return entries
