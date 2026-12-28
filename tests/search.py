# SPDX-License-Identifier: BSD-2-Clause
"""Streams that point to every item of a tree, to places between, inside and across items, and by every pick. run.py
makes them. What has to be found is worked out here by the letter of the text, with a loop over all items."""
import hashlib
import itertools
import json
import os

A, B, C, V, W, NONE = ('0000%s-1111-4111-8111-00000000%s' % (word, word) for word in (
    'AAAA', 'BBBB', 'CCCC', 'DDDD', 'EEEE', 'FFFF'))
IMAGE_SIZE = 2048


def item(kind, at, header, body, *inside, **fields):
    """An item, whose `at` counts from the beginning of the data that it lies in. `inner` is only the size of that"""
    return dict(fields, type=kind, at=at, header=header, body=body), inside


def section(at, size, number, *inside, subtype='raw', **fields):
    return item('section', at, 4 if size else 0, size - 4 if size else 0, *inside, number=number, subtype=subtype,
                **fields)


def file(at, size, *inside, **fields):
    return item('file', at, 8, size - 8, *inside, **{'number': 7, 'subtype': 'dxe-driver', **fields})


# Data in packed data: a volume with the GUID of the one around it, and a file with a GUID that is there already
DEEP = item('volume', 4, 16, 180,
            file(20, 100, section(28, 40, 16, subtype='pe32'), section(68, 40, 16, subtype='pe32'),
                                       section(108, 0, 25), guid=A),
            item('free-space', 120, 0, 60), subtype='ffs2', guid=V)
PACKED = (section(0, 100, 16, subtype='pe32'), section(100, 0, 25),
          section(104, 60, 24, subtype='freeform', guid=C, tail=4),
          section(172, 120, 2, section(0, 200, 23, DEEP, subtype='volume-image'), subtype='guid-defined', guid=W,
                  packing='tiano', inner=220),
          section(400, 100, 24, subtype='freeform', guid=B))
FILES = (
    # With packed data, an empty item at its end, and unpacked data that has the same place as an item without any
    file(96, 304, section(104, 200, 2, *PACKED, subtype='guid-defined', guid=W, packing='lzma', inner=520),
         section(304, 60, 25), section(364, 36, 25, item('padding', 368, 0, 32, subtype='data')), guid=A, alignment=8),
    # Freeform sections with a GUID of their own: that of the file, another one, and in a file without a GUID
    file(408, 200, section(416, 40, 24, subtype='freeform', guid=B), section(456, 40, 24, subtype='freeform', guid=C),
         section(496, 40, 16, subtype='pe32'), section(536, 40, 24, subtype='freeform'), number=2, subtype='freeform',
         guid=B),
    file(616, 80, section(624, 40, 24, subtype='freeform', guid=C), section(664, 32, 16, subtype='pe32'), name='x'),
    # Data that goes on behind the next file
    file(696, 104, section(0, 40, 25, image_ranges=[{'at': 696, 'size': 40}]),
         section(40, 120, 16, subtype='pe32', image_ranges=[{'at': 736, 'size': 64}, {'at': 900, 'size': 56}]),
         section(160, 0, 25, image_ranges=[{'at': 956, 'size': 0}]), guid=C, inner=160),
    file(800, 100, section(808, 92, 24, subtype='freeform', guid=A), guid=A),
    item('file', 900, 0, 56, number=7, subtype='dxe-driver', guid=C, continues=(696, 104)),
    item('free-space', 960, 0, 104))
TREE = item('image', 0, 0, IMAGE_SIZE,
            item('region', 0, 0, 64, subtype='descriptor'),
            item('region', 64, 0, 1000, item('volume', 64, 32, 968, *FILES, subtype='ffs2', guid=V), subtype='bios'),
            item('region', 1064, 0, 136,
                 item('image', 1064, 0, 136, item('padding', 1064, 0, 136, subtype='data'), subtype='intel'),
                 subtype='me'),
            item('region', 1200, 0, 40, item('padding', 1240, 0, 0, subtype='data'), subtype='me'),
            *(item(kind, 1240 + 16 * row, 4, 12, microcode=cpu) for row, (kind, cpu) in enumerate((
                ('intel-microcode', '0x906ea'), ('intel-microcode', '0x906ea'), ('amd-microcode', '0xa210'),
                ('intel-microcode', '0xa210'), ('intel-microcode', '0xa20f10'), ('amd-microcode', '0xffffffffffffff10'),
                ('amd-microcode', '0x10')))),
            # A second file that goes on somewhere else
            item('volume', 1400, 32, 100, file(1432, 20, section(0, 50, 25, image_ranges=[
                {'at': 1432, 'size': 20}, {'at': 1460, 'size': 30}]), guid=W, inner=50),
                 item('file', 1460, 0, 30, number=7, subtype='dxe-driver', continues=(1432, 20)), subtype='ffs2'),
            item('volume', 1532, 32, 100, item('padding', 1664, 0, 0, subtype='data'),
                                                                subtype='ffs2', guid=W),
            item('padding', 2048, 0, 0, subtype='data'), subtype='uefi')


def lines_of_tree():
    """The items in the order of their paths, and the size of the data file"""
    lines, end = [], IMAGE_SIZE

    def add(one, path, base, around):
        nonlocal end
        fields, inside = one
        size = fields['header'] + fields['body'] + fields.get('tail', 0)
        line = dict(fields, kind='item', path=path, at=base + fields['at'],
                    place=[*around, {'at': fields['at'], 'size': size}])
        lines.append(line)
        if 'inner' in fields:
            line['inner'] = {'at': end, 'size': fields['inner']}
            base, around = end, line['place']
            end += fields['inner']
        if 'continues' in fields:
            at, size = fields['continues']
            line['continues'] = {'type': 'file', 'place': [{'at': at, 'size': size}]}
        for row, child in enumerate(inside):
            add(child, '%s.%d' % (path, row), base, around)

    add(TREE, '0', 0, [])
    return lines, end


def last(line):
    return line['place'][-1]


def holds(line, place):
    """Whether an item is one around a place"""
    mine, wanted = last(line), place[-1]
    return (line['place'][:-1] == place[:-1] and mine['at'] <= wanted['at']
            and wanted['at'] + wanted['size'] <= mine['at'] + mine['size'])


def found_by(lines, pointer):
    """The path of the item that a finding is shown at. `lines` are in the order of the paths"""
    for line in lines:
        if line['place'] == pointer['place'] and line['type'] == pointer['type'] and (
                'guid' not in pointer or pointer['guid'] == line.get('guid')):
            return line['path']
    for count in range(len(pointer['place']), 0, -1):
        around = [line for line in lines if holds(line, pointer['place'][:count])]
        if around:
            smallest = min(last(line)['size'] for line in around)
            return [line['path'] for line in around if last(line)['size'] == smallest][-1]
    raise ValueError('The root is around everything')


def pointers_of(lines):
    """Each item with its GUID, without one, with another one and with another type, and ranges at and near each edge"""
    for line in lines:
        exact = {'place': line['place'], 'type': line['type']}
        yield from (exact, dict(exact, type='capsule'), dict(exact, guid=NONE), dict(exact, guid=line.get('guid', A)))
        yield dict(exact, place=[*line['place'], {'at': 0, 'size': 1}])
        yield dict(exact, place=[*line['place'], {'at': 1, 'size': 0}, {'at': 0, 'size': 0}])
        yield dict(exact, place=[*line['place'], {'at': 2 ** 53 - 1, 'size': 2 ** 53 - 1}])
    for around in sorted({tuple((one['at'], one['size']) for one in line['place'][:-1]) for line in lines}):
        before = [{'at': at, 'size': size} for at, size in around]
        ranges = [last(line) for line in lines if line['place'][:-1] == before]
        edges = sorted({one['at'] + more for one in ranges for more in (0, one['size'])})
        near = sorted({edge + step for edge in edges for step in (-1, 0, 1)} - {-1})
        for at, end in (*zip(near, near), *zip(near, near[1:]), *zip(near, near[3:]), *itertools.product(edges, edges)):
            if at <= end <= IMAGE_SIZE:
                yield {'place': [*before, {'at': at, 'size': end - at}], 'type': 'padding'}
    yield {'place': [{'at': 5, 'size': 9}, {'at': 0, 'size': 4}, {'at': 0, 'size': 4}], 'type': 'padding'}
    for line in lines:  # Something in a range that is nearly that of the item, and so in no data of its own
        at, size = last(line)['at'], last(line)['size']
        for near in ((at, size - 1), (at + 1, size - 1)) if size else ():
            yield {'place': [*line['place'][:-1], dict(zip(('at', 'size'), near)), {'at': 0, 'size': 1}],
                   'type': 'padding'}


def fitting(lines, wanted):
    """The items that an `item` of a change can mean, without its `which`"""
    by_path = {line['path']: line for line in lines}

    def file_around(line):
        path = line['path']
        while '.' in path:
            path = path.rpartition('.')[0]
            if by_path[path]['type'] == 'file':
                return by_path[path].get('guid')
        return None

    def fits(line):
        kind = line['type']
        if 'place' in wanted:
            return line['place'] == wanted['place'] and kind == wanted['type'] and (
                'guid' not in wanted or line.get('guid') == wanted['guid'])
        if 'number' in wanted:
            return kind == 'section' and line['number'] == wanted['number'] and (
                file_around(line) == wanted['guid'] or wanted['number'] == 24 and line.get('guid') == wanted['guid'])
        if 'guid' in wanted:
            return kind == 'file' and line.get('guid') == wanted['guid']
        if 'volume' in wanted:
            return kind == 'volume' and line.get('guid') == wanted['volume']
        if 'region' in wanted:
            return kind == 'region' and line['subtype'] == wanted['region']
        cpu = int(line.get('microcode', '0x0'), 16)
        ids = {cpu} | ({cpu >> 8 << 16 | 0xf00 | cpu & 0xff} if kind == 'amd-microcode' else set())
        return 'microcode' in line and int(wanted['microcode'], 16) in ids
    return [line['path'] for line in lines if fits(line)]


def picks():
    """Items of changes, each in every form of `which` that can fit and in some that can't"""
    guids = A, B, C, V, W, NONE
    forms = [{'guid': guid} for guid in guids]
    forms += [{'guid': guid, 'number': number} for guid in guids for number in (2, 16, 23, 24, 25, 99)]
    forms += [{'volume': guid} for guid in guids] + [{'region': name} for name in ('descriptor', 'bios', 'me', 'gbe')]
    forms += [{'microcode': cpu} for cpu in ('0x906ea', '0xa210', '0xa20f10', '0x10', '0xf10', '0xffffffffffffff10',
                                             '0xffffffffffff0f10', '0x906eb')]
    counts = range(1, 7)
    whiches = ['all', *('%d/%d' % (one, of) for of in counts for one in range(1, of + 1))]
    for form in forms:
        yield from (form, *(dict(form, which=which) for which in whiches))


def changes_of(lines):
    """Changes, and the items that each means, or None if it refuses its list"""
    pointers = itertools.islice(pointers_of(lines), 7 * len(lines))  # Those of the items, without all the ranges
    for wanted in (*picks(), *(pointer for pointer in pointers if len(pointer['place']) < 4)):
        paths = fitting(lines, wanted)
        which = wanted.get('which', '')
        if which == 'all':
            means = paths or None
        elif which:
            one, of = map(int, which.split('/'))
            means = paths[one - 1:one] if of == len(paths) else None
        else:
            means = paths if len(paths) == 1 else None
        yield {'kind': 'change', 'do': 'keep', 'item': wanted}, means
        if 'number' in wanted or wanted.get('type') == 'section':
            is_open = 'number' in wanted and not which  # It changes all that fit, also if there are none
            yield {'kind': 'change', 'do': 'patch', 'item': wanted, 'patches': [{'offset': 0, 'write': '00'}]}, (
                paths if is_open else means)


def write(folder, _examples, _):
    """Writes the streams into a folder, and returns entries for them like those of vectors.json"""
    lines, end = lines_of_tree()
    data = bytes(at * 7 % 251 for at in range(end))
    image = {'sha256': hashlib.sha256(data[:IMAGE_SIZE]).hexdigest(), 'size': IMAGE_SIZE}
    entries = {}
    tree = os.path.join(folder, 'searched.utef')

    def put(name, streams, says, **options):
        path = os.path.join(folder, name + '.utef')
        with open(path, 'w', encoding='utf-8', newline='\n') as file:
            for content, inside, *more in streams:
                start = {'kind': 'start', 'format': 'utef', 'version': 1, 'content': content, 'program': name,
                         'program_version': '1', 'image': image, **(more[0] if more else {})}
                start = {name: value for name, value in start.items() if value is not None}
                stop = {} if content == 'changes' else {'exit': 'done', 'exit_code': 0}
                stop.update({'new_image': image} if content == 'outcome' else {})
                file.writelines(json.dumps(line, separators=(',', ':')) + '\n'
                                for line in (start, *inside, dict(stop, kind='end')))
        entries[path] = dict(options, says=says)

    def says(content, found):
        return {'accepted': True, 'content': content,
                'found': [{'line': number, 'items': paths} for number, paths in enumerate(found, 2)]}

    put('searched', [('tree', lines, {'data': {'sha256': hashlib.sha256(data).hexdigest(), 'size': end}})],
        [{'accepted': True, 'content': 'tree', 'items': len(lines)}])
    with open(tree + '.data', 'wb') as file:
        file.write(data)
    pointers = list(pointers_of(lines))
    paths = [found_by(lines, pointer) for pointer in pointers]
    message = {'kind': 'message', 'level': 'info', 'code': 'x', 'text': 'x'}
    several = {'kind': 'resolved', 'line': 1, 'items': pointers[:100]}
    question = {'kind': 'question', 'risk': 'recovery', 'text': 'x', 'allowed': True,
                'items': [{'text': 'x'}, *({'item': pointer} for pointer in pointers[-100:])]}
    # These name no item, or only in a field that has no entry in an answer
    others = [dict(question, items=[{'text': 'x'}]), {name: question[name] for name in question if name != 'items'},
              {'kind': 'remark', 'level': 'info', 'text': 'x'},
              {'kind': 'log', 'result': 'moved', 'text': 'x', 'causes': pointers[:9]}]
    module = {'kind': 'module', 'id': 1, 'role': 'main', 'item': pointers[0]}
    put('places', [('findings', [dict(message, item=pointer) for pointer in pointers]),
                   ('outcome', [several, question, *others], {'list': {'form': 'text'}}), ('run', [module])],
        [says('findings', [[path] for path in paths]), says('outcome', [paths[:100], paths[-100:]]),
         says('run', [paths[:1]])], tree=tree)
    behind = {'place': [{'at': IMAGE_SIZE, 'size': 1}], 'type': 'padding'}
    put('places_nowhere', [('findings', [dict(message, item=behind)], start) for start in ({}, {'image': None})],
        [{'accepted': False}] * 2, tree=tree)
    changes = list(changes_of(lines))
    right = [(change, means) for change, means in changes if means is not None]
    wrong = [change for change, means in changes if means is None]
    put('picks_right', [('changes', [change for change, _ in right])], [says('changes', [means for _, means in right])],
        tree=tree)
    put('picks_wrong', [('changes', [change]) for change in wrong], [{'accepted': False}] * len(wrong), tree=tree)
    return entries
