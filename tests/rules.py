# SPDX-License-Identifier: BSD-2-Clause
"""Streams that keep or break one rule about several lines or fields: about the places in a tree, data that goes on at
another place, the end of an outcome, and the modules of a run. run.py makes them from two of the examples."""
import json
import os

MOST = 2 ** 53 - 1
GONE = object()  # Takes a field away
ITEM = {'place': [{'at': 0, 'size': 4}], 'type': 'padding'}
LAST = {'type': 'padding', 'subtype': 'data', 'at': 3696, 'body': 300}  # An item behind all in the volume

def meeting(first, second):
    """Two items next to each other, with an empty one at the end of the first and one at the start of the second. The
    empty ones have the same place and other types, and get these fields"""
    return (('0.0.5', dict(LAST, body=10)), ('0.0.5.0', dict({'type': 'free-space', 'at': 3706}, **first)),
            ('0.0.6', dict(LAST, at=3706, body=10)),
            ('0.0.6.0', dict({'type': 'padding', 'subtype': 'data', 'at': 3706}, **second)))


def unpacked(at):
    return {'packing': 'unknown', 'inner': {'at': at, 'size': 1}}


# Changes of tree_joined.utef: what it is about, and for the path of an item the fields that become others. The joined
# file is 0.0.3, its rest 0.0.4, and the only item with packed data 0.0.0.0
IS_RIGHT = [
    ('a root with a tail', {'0': {'body': 4095, 'tail': 1}, '0.0': {'body': 3999}}),
    ('alignment up to the next item', {'0.0.1': {'alignment': 7}}),
    ('alignment up to the end of the item around it', {}, ('0.0.5', dict(LAST, alignment=100))),
    ('an empty item behind the last one', {'0.0.4': {}}, ('0.0.5', {'type': 'padding', 'subtype': 'data', 'at': 4096})),
    ('two empty items in one another', {}, ('0.0.5', {'type': 'padding', 'subtype': 'data', 'at': 4096}),
     ('0.0.5.0', {'type': 'free-space', 'at': 4096})),
    ('two empty items at one place', {}, *meeting({}, {})),
    ('two empty items at one place, the first with data', {}, *meeting(unpacked(8316), {})),
    ('two empty items at one place, the second with data', {}, *meeting({}, unpacked(8316))),
    ('an empty rest', {'0.0.3': {'inner': {'at': 8196, 'size': 64}}, '0.0.4': {'body': 0}}),
    ('ranges that touch', {'0.0.3.0': {'image_ranges': [{'at': 0, 'size': 4}, {'at': 4, 'size': 4092}]}}),
    ('an empty range at the end', {'0.0.3.0': {'image_ranges': [{'at': 4096, 'size': 0}]}}),
    ('ranges that are not those of the item', {'0.0.3.0': {'image_ranges': [{'at': 7, 'size': 1}]}}),
    ('the rest with a GUID', {'0.0.4': {'guid': '000000AA-1111-4111-8111-0000000000AA', 'name': GONE}}),
    ('an unknown packing with its data', {'0.0.0.0': {'packing': 'no-such-name'}}),
    ('an item as large as the data it lies in', {'0.0.3.0': {'body': 116, 'image_ranges': [{'at': 0, 'size': 1}]}})]
IS_WRONG = [
    # The root
    ('a root that begins later', {'0': {'at': 1}}), ('a root that is smaller', {'0': {'body': 4095}}),
    ('a root that is larger', {'0': {'body': 4097}}),
    ('a root with another place', {'0': {'place': [{'at': 0, 'size': 9}]}}),
    ('a root with two ranges', {'0': {'place': [{'at': 0, 'size': 4096}] * 2}}),
    ('a packed root', {'0': {'packing': 'lzma'}}),
    ('a root that continues something', {'0': {'continues': ITEM}}), ('a root with alignment', {'0': {'alignment': 1}}),
    ('a root with ranges', {'0': {'image_ranges': [{'at': 0, 'size': 4096}]}}),
    ('a root in the row 1', {'0': {'path': '1'}}),
    ('a root in a row of its own', {'0': {'path': '0.0'}}),
    ('a second root', {}, ('0', {'type': 'padding', 'subtype': 'data', 'at': 0, 'body': 4096})),
    # Rows
    ('a row too many', {'0.0.4': {'path': '0.0.5'}}), ('a row that is there', {'0.0.4': {'path': '0.0.3'}}),
    ('a row far away', {'0.0.4': {'path': '0.0.4294967300'}}),  # In 32 bits it is the right one
    ('an item in a row far away', {'0.0.1.0': {'path': '0.0.4294967297.0'}}),
    ('a row at the limit', {'0.0.4': {'path': '0.0.%d' % MOST}}),
    ('no item around it', {'0.0.1.0': {'path': '0.0.9.0'}}),
    ('a path from another root', {'0.0.1.0': {'path': '1.0.1.0'}}),
    # Places
    ('a place further on', {'0.0.1.0': {'place': [{'at': 569, 'size': 41}]}}),
    ('a place that is larger', {'0.0.1.0': {'place': [{'at': 568, 'size': 42}]}}),
    ('a place with a range too many', {'0.0.1.0': {'place': [{'at': 544, 'size': 65}, {'at': 568, 'size': 41}]}}),
    ('a place with a range too few', {'0.0.0.0.0': {'place': [{'at': 0, 'size': 4100}]}}),
    ('a place in other data', {'0.0.0.0.0': {'place': [{'at': 121, 'size': 421}, {'at': 0, 'size': 4100}]}}),
    ('a place in smaller data', {'0.0.0.0.0': {'place': [{'at': 120, 'size': 420}, {'at': 0, 'size': 4100}]}}),
    ('a place that counts from the image',
     {'0.0.0.0.0': {'place': [{'at': 120, 'size': 421}, {'at': 4096, 'size': 4100}]}}),
    ('sizes that are too large together', {'0.0.1.0': {'at': MOST, 'body': MOST}}),
    ('sizes at the limit', {'0.0.1.0': {'header': MOST, 'body': MOST, 'tail': MOST, 'alignment': MOST}}),
    # Items in an item
    ('an item in a header', {'0.0.1.0': {'at': 567}}), ('an item in a tail', {'0.0.1': {'body': 40, 'tail': 1}}),
    ('an item behind the one around it', {'0.0.1.0': {'at': 609}}),
    ('an item that is larger', {'0.0.1.0': {'body': 38}}),
    ('alignment behind the item around it', {}, ('0.0.5', dict(LAST, alignment=101))),
    ('alignment over the next item', {'0.0.1': {'alignment': 8}}),
    ('an item in front of packed data', {'0.0.0.0.0': {'at': 4095}}),
    ('an empty item where another one begins', {'0.0.2': {'at': 3576, 'body': 0}}),
    ('an item with the place and the type of the one around it', {},
     ('0.0.2.0', {'type': 'free-space', 'at': 616, 'body': 2960})),
    # Data of its own
    ('data in the image', {'0.0.0.0': {'inner': {'at': 4095, 'size': 4101}}}),
    ('a gap in front of the data', {'0.0.0.0': {'inner': {'at': 4097, 'size': 4099}}}),
    ('data over the data behind it', {'0.0.0.0': {'inner': {'at': 4096, 'size': 4101}}}),
    ('data beyond the limit', {'0.0.3': {'inner': {'at': 8196, 'size': 2 ** 32}}}),
    ('two items with data at one place', {}, *meeting(unpacked(8316), unpacked(8317))),
    ('data at the limit of numbers', {'0.0.3': {'inner': {'at': MOST, 'size': MOST}}}),
    # Data that goes on at another place
    ('joined data that is smaller than the item', {'0.0.3': {'inner': {'at': 8196, 'size': 63}}}),
    ('joined data without room for the rest', {'0.0.3': {'inner': {'at': 8196, 'size': 119}}}),
    ('more joined data than the rest has', {'0.0.3': {'inner': {'at': 8196, 'size': 121}}}),
    ('a rest with a header', {'0.0.4': {'header': 1, 'body': 55}}),
    ('a rest with a tail', {'0.0.4': {'body': 55, 'tail': 1}}),
    ('a rest with alignment', {'0.0.4': {'alignment': 1}}), ('a packed rest', {'0.0.4': {'packing': 'lzma'}}),
    ('a rest with data of its own', {'0.0.4': {'inner': {'at': 8316, 'size': 1}}}),
    ('an item in a rest', {}, ('0.0.4.0', {'type': 'padding', 'subtype': 'data', 'at': 3640, 'body': 1})),
    ('a second rest', {}, ('0.0.5', {'type': 'file', 'subtype': 'raw', 'number': 25, 'at': 3696, 'body': 0,
                                     'continues': {'place': [{'at': 3576, 'size': 64}], 'type': 'file'}})),
    ('no rest', {'0.0.4': {'continues': GONE}}),
    ('a rest of an item that is packed', {'0.0.3': {'packing': 'lzma'}, '0.0.3.0': {'image_ranges': GONE}}),
    ('a rest of an item without data of its own',
     {'0.0.3': {'inner': GONE}, '0.0.3.0': {'at': 3600, 'image_ranges': GONE}}),
    ('a rest of itself', {'0.0.4': {'continues': {'place': [{'at': 3640, 'size': 56}], 'type': 'file'}}}),
    ('a rest of an item in packed data', {'0.0.4': {'continues': {
        'place': [{'at': 120, 'size': 421}, {'at': 100, 'size': 686}], 'type': 'file'}}}),
    ('a rest of nothing', {'0.0.4': {'continues': {'place': [{'at': 3576, 'size': 63}], 'type': 'file'}}}),
    ('a rest of another type', {'0.0.4': {'type': 'section'}}),
    ('a rest of a file with another GUID', {'0.0.4': {'continues': {
        'place': [{'at': 3576, 'size': 64}], 'type': 'file', 'guid': '000000AA-1111-4111-8111-0000000000AA'}}}),
    ('joined data in packed data',
     {'0.0.0.0.0.0.1': {'inner': {'at': 8196, 'size': 96}}, '0.0.3': {'inner': {'at': 8292, 'size': 120}}}),
    # Ranges in the image
    ('no ranges', {'0.0.3.0': {'image_ranges': GONE}}),
    ('ranges of an item in the image', {'0.0.1.0': {'image_ranges': [{'at': 0, 'size': 1}]}}),
    ('ranges in packed data', {'0.0.0.0.0': {'image_ranges': [{'at': 0, 'size': 1}]}}),
    ('ranges of the item with the joined data', {'0.0.3': {'image_ranges': [{'at': 3576, 'size': 64}]}}),
    ('a range behind the image', {'0.0.3.0': {'image_ranges': [{'at': 4090, 'size': 7}]}}),
    ('a second range behind the image', {'0.0.3.0': {'image_ranges': [{'at': 0, 'size': 1}, {'at': 4090, 'size': 7}]}}),
    ('a range at the limit of numbers', {'0.0.3.0': {'image_ranges': [{'at': MOST, 'size': MOST}]}}),
    ('ranges in the other order', {'0.0.3.0': {'image_ranges': [{'at': 9, 'size': 1}, {'at': 0, 'size': 1}]}}),
    ('ranges over each other', {'0.0.3.0': {'image_ranges': [{'at': 0, 'size': 9}, {'at': 8, 'size': 9}]}}),
    ('two ranges at one place', {'0.0.3.0': {'image_ranges': [{'at': 9, 'size': 0}, {'at': 9, 'size': 1}]}})]

QUESTION = {'kind': 'question', 'risk': 'recovery', 'text': 'x', 'allowed': False}
ANSWERED = dict(QUESTION, allowed=True)
REFUSAL = {'kind': 'refusal', 'reason': 'not-parsed'}
MESSAGE = {'kind': 'message', 'level': 'info', 'code': 'x', 'text': 'x'}
PROBLEM = {'kind': 'problem', 'text': 'x'}
MAIN = {'kind': 'module', 'id': 1, 'role': 'main'}
CHANGE = {'kind': 'change', 'do': 'remove', 'item': {'region': 'me'}}
STATE = {'kind': 'state', 'boot_mode': '0x0', 'ignored_writes': 0}
GUID = '000000AA-1111-4111-8111-0000000000AA'
OTHER_EXITS = ('wrong-arguments', 'wrong-list', 'wrong-file', 'nothing-to-change', 'no-memory', 'ended-otherwise')


def written(*ranges):
    return {'kind': 'log', 'result': 'moved', 'text': 'x', 'written': [{'at': at, 'size': size} for at, size in ranges]}


def reports(image):
    """Whether it is right, the content, the exit, the lines, and more fields of the start and the end"""
    saved, plan = {'new_image': dict(image, size=100)}, {'plan': True}
    for allowed in ([], [ANSWERED]):
        yield True, 'outcome', 'done', allowed, {}, saved
        yield True, 'outcome', 'done', allowed, plan, {}
        yield False, 'outcome', 'done', allowed, {}, {}
        yield False, 'outcome', 'done', allowed, plan, saved
        yield False, 'outcome', 'refused', allowed, {}, {}
        yield False, 'outcome', 'open-questions', allowed, {}, {}
    for lines in ([QUESTION], [QUESTION, ANSWERED], [ANSWERED, QUESTION]):
        yield True, 'outcome', 'open-questions', lines, {}, {}
        yield False, 'outcome', 'open-questions', [*lines, REFUSAL], {}, {}
        yield True, 'outcome', 'refused', [*lines, REFUSAL], {}, {}
        yield False, 'outcome', 'refused', lines, {}, {}
        yield False, 'outcome', 'done', lines, {}, saved
        yield False, 'outcome', 'done', lines, plan, {}
    yield False, 'outcome', 'done', [REFUSAL], {}, saved
    yield False, 'outcome', 'open-questions', [REFUSAL], {}, {}
    for exit_name in OTHER_EXITS:
        yield True, 'outcome', exit_name, [QUESTION, REFUSAL, MESSAGE], {}, {}
        yield False, 'outcome', exit_name, [], {}, saved
        yield False, 'outcome', exit_name, [written((0, 1))], {}, {}
        yield True, 'findings', exit_name, [MESSAGE], {}, {}
        yield True, 'run', exit_name, [MAIN], {}, {}
        yield False, 'tree', exit_name, [MESSAGE], {}, {}
        for content in ('tree', 'findings', 'outcome', 'run'):
            yield True, content, exit_name, [PROBLEM], {}, {}
            yield True, content, exit_name, [PROBLEM], {'image': GONE}, {}
    for right, lines in ((True, [written((0, 100))]), (True, [written((0, 1), (99, 1), (100, 0))]),
                         (False, [written((100, 1))]),
                         (False, [written((0, 101))]), (False, [written((101, 0))]),
                         (False, [written((99, 2)), written((0, 1))]),
                         (False, [written((0, 1), (MOST, MOST))])):
        yield right, 'outcome', 'done', lines, {}, saved
        yield False, 'outcome', 'done', lines, plan, {}
    remark = {'kind': 'remark', 'level': 'info', 'text': 'x', 'line': 1}
    for line in (remark, {'kind': 'resolved', 'line': 1, 'items': [ITEM]}):
        yield False, 'outcome', 'wrong-list', [line], {}, {}
        yield True, 'outcome', 'wrong-list', [line], {'list': {'form': 'text'}}, {}
        yield True, 'outcome', 'wrong-list', [line], {'list': {'form': 'utef', 'sha256': '0' * 64}}, {}
    # Problems
    for content, line in (('tree', MESSAGE), ('findings', MESSAGE), ('outcome', MESSAGE), ('run', MAIN)):
        yield False, content, 'wrong-file', [line, PROBLEM], {}, {}
        yield False, content, 'wrong-file', [PROBLEM, line], {}, {}
        yield False, content, 'wrong-file', [PROBLEM, PROBLEM], {}, {}
        yield False, content, 'done', [PROBLEM], {}, saved if content == 'outcome' else {}
    # The image
    root = {'kind': 'item', 'path': '0', 'type': 'image', 'subtype': 'uefi', 'at': 0, 'header': 0,
            'body': image['size'],
            'place': [{'at': 0, 'size': image['size']}]}
    for right, start in ((True, {}), (False, {'image': GONE})):
        yield right, 'tree', 'done', [root], start, {}
        yield right, 'tree', 'done', [root, dict(MESSAGE, item={'place': root['place'], 'type': 'image'})], start, {}
        yield False, 'tree', 'done', [dict(MESSAGE, item={'place': root['place'], 'type': 'image'})], start, {}
    for right, content, lines in ((False, 'findings', []), (False, 'findings', [MESSAGE]), (True, 'run', []),
                                  (True, 'run', [MAIN, MESSAGE]), (False, 'run', [dict(MAIN, item=ITEM)]),
                                  (False, 'run', [dict(MESSAGE, item=ITEM)]),
                                  (False, 'findings', [dict(MESSAGE, item=ITEM)]),
                                  (False, 'tree', [MESSAGE])):
        yield right, content, 'done', lines, {'image': GONE}, {}
    yield False, 'outcome', 'done', [], {'image': GONE}, saved
    for size, right in ((4, True), (4096, True), (4097, False)):
        at_end = {'place': [{'at': 4096 - size if right else 0, 'size': size}, {'at': MOST, 'size': MOST}],
                  'type': 'padding'}
        yield right, 'findings', 'done', [dict(MESSAGE, item=at_end)], {}, {}
    # Runs
    for line in ({'kind': 'call', 'what': 'entry', 'ending': 'returned', 'status': '0x0'}, dict(MESSAGE),
                 {'kind': 'interface', 'guid': GUID, 'change': 'found'}, {'kind': 'hob', 'number': 1, 'bytes': ''},
                 {'kind': 'variable', 'guid': GUID, 'name': 'x', 'change': 'read'},
                 {'kind': 'service', 'name': 'x', 'times': 0},
                 {'kind': 'handler', 'how': 'usb', 'function': '0x0'},
                 {'kind': 'access', 'how': 'run', 'where': 'buffer', 'address': '0x0', 'size': 0, 'from': '0x0',
                  'times': 0}):
        yield True, 'run', 'done', [MAIN, dict(line, module=1)], {}, {}
        yield False, 'run', 'done', [MAIN, dict(line, module=2)], {}, {}
        yield False, 'run', 'done', [dict(line, module=1), MAIN], {}, {}
    yield False, 'run', 'done', [MAIN, {'kind': 'interface', 'guid': GUID, 'change': 'found', 'provider': 2}], {}, {}
    yield True, 'run', 'done', [dict(MAIN, id=number) for number in (3, 1, MOST, 2, 2 ** 32 + 1, 2 ** 52)], {}, {}
    yield False, 'run', 'done', [dict(MAIN, id=number) for number in (3, 1, MOST, 2, MOST)], {}, {}
    yield True, 'run', 'done', [STATE, MAIN], {}, {}
    yield False, 'run', 'done', [STATE, MAIN, STATE], {}, {}
    # Lists of changes, whose end has nothing in it
    by_place = dict(CHANGE, item=ITEM)
    for right, lines, start in ((True, [], {}), (True, [CHANGE], {'image': GONE}), (False, [by_place], {'image': GONE}),
                                (True, [by_place], {}), (False, [PROBLEM], {}), (False, [CHANGE, PROBLEM], {}),
                                (True, [CHANGE], {'program': GONE, 'program_version': GONE}),
                                (False, [CHANGE], {'program': GONE}),
                                (False, [CHANGE], {'program_version': GONE})):
        yield right, 'changes', None, lines, start, {}


def with_fields(line, fields):
    changed = {**line, **fields}
    return {field: value for field, value in changed.items() if value is not GONE}


def changed_tree(lines, changes, *more):
    """The items with other fields. Their places follow the change, unless it is about the place"""
    made, by_path = [], {}
    added = (dict({'kind': 'item', 'path': path, 'header': 0, 'body': 0}, **fields) for path, fields in more)
    for line in (*lines, *added):
        path, fields = line['path'], changes.get(line['path'], {})
        line = with_fields(line, fields)
        around = path.rpartition('.')[0]
        while around and 'inner' not in by_path.get(around, {}):
            around = around.rpartition('.')[0]
        base = by_path.get(around)
        if 'place' not in fields:
            size = line['header'] + line['body'] + line.get('tail', 0)
            at = line['at'] - (base['inner']['at'] if base else 0)
            line['place'] = [*(base['place'] if base else []), {'at': max(0, min(at, MOST)), 'size': min(size, MOST)}]
        made.append(line)
        by_path.setdefault(path, line)
    return made


def write(folder, examples, _):
    """Writes the streams into a folder, and returns entries for them like those of vectors.json"""
    with open(os.path.join(examples, 'tree_joined.utef'), encoding='utf-8') as f:
        first, *lines = [json.loads(line) for line in f]
    items = [line for line in lines if line['kind'] == 'item']
    start = {field: first[field] for field in ('kind', 'format', 'version', 'image')}
    start.update(content='', program='', program_version='1')
    entries = {}

    def put(name, streams):
        path = os.path.join(folder, name + '.utef')
        entries[path] = {'says': []}
        with open(path, 'w', encoding='utf-8', newline='\n') as file:
            for is_right, lines in streams:
                file.writelines(json.dumps(line, separators=(',', ':')) + '\n' for line in lines)
                says = {'accepted': is_right}
                if is_right:
                    says['content'] = lines[0]['content']
                    if says['content'] == 'tree':
                        says['items'] = sum(line['kind'] == 'item' for line in lines)
                entries[path]['says'].append(says)

    def trees():
        for is_right, trees in ((True, IS_RIGHT), (False, IS_WRONG)):
            for about, changes, *more in trees:
                yield is_right, [dict(start, content='tree', program=about), *changed_tree(items, changes, *more),
                                 {'kind': 'end', 'exit': 'done', 'exit_code': 0}]

    def others():
        for number, (is_right, content, exit_name, lines, more, end) in enumerate(reports(first['image'])):
            result = {'exit': exit_name, 'exit_code': 0} if exit_name else {}
            about = '%s %d, %s' % (content, number, exit_name)
            yield is_right, [with_fields(dict(start, content=content, program=about), more), *lines,
                             {'kind': 'end', **result, **end}]

    put('rules_of_trees', trees())
    put('rules_of_others', others())
    return entries
