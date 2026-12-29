# SPDX-License-Identifier: BSD-2-Clause
"""Reads UTEF as spec/utef.md defines it, and refuses what that text refuses.

    reader = Reader()
    with open('tree.utef', 'rb') as file:
        streams, behind = reader.read(file, 'tree.utef.data')

A reader can hold an image, a tree of it and a list of changes, and some streams depend on what it holds. Without a tree
it only reads, and looks for no items.
"""
import bisect
import collections
import hashlib
import io
import json
import os
import re
import stat
import unicodedata

SCHEMA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'schema', 'utef.schema.json')
LARGEST, LARGEST_FILE = 2 ** 53 - 1, 2 ** 32
MOST_LINE, MOST_LINES, MOST_BYTES, MOST_DEPTH = 1 << 20, 10 ** 6, 1 << 28, 64
MOST_RANGES, MOST_ROWS, MOST_TEXT = 32, 128, 65536
MOST_PATCHES, MOST_PATCHES_IN_ALL, MOST_FIND, MOST_FIND_IN_ALL = 64, 4096, 4096, 1 << 20
CONTENTS = {
    'tree': 'item message', 'findings': 'message', 'changes': 'change',
    'outcome': 'remark resolved refusal question note log message',
    'run': 'module call interface variable handler access code hob service made-up state message'}
EXITS = 'done wrong-arguments wrong-list wrong-file refused open-questions nothing-to-change no-memory ended-otherwise'
WORDS = {'item': ['packing'], 'refusal': ['reason', 'error'], 'question': ['risk'], 'log': ['result'],
         'handler': ['how'], 'call': ['ending']}  # The fields of lines that can have a name from a later year
STRUCTURAL = 'data list plan line new_image image module continues alignment'.split()  # Refused where they don't belong
DEVICES = re.compile(r'(nul|con|prn|aux|conin\$|conout\$|clock\$|(com|lpt)[1-9\u00b9\u00b2\u00b3])', re.I | re.A)
FORMAT_CHARACTERS = re.compile(  # As the text lists them, since the tables of Python are of another age in each version
    '[\u00ad\u0600-\u0605\u061c\u06dd\u070f\u0890\u0891\u08e2\u180e\u200b-\u200f\u202a-\u202e\u2060-\u2064\u2066-\u206f'
    '\ufeff\ufff9-\ufffb\U000110bd\U000110cd\U00013430-\U0001343f\U0001bca0-\U0001bca3\U0001d173-\U0001d17a\U000e0001'
    '\U000e0020-\U000e007f]')

# reason says why it was refused, or is ''. lines are the objects of an accepted stream, without the fields that a
# reader skips. tree is the Tree of an accepted stream that has items, or None
Stream = collections.namedtuple('Stream', 'accepted content reason lines tree')


class Refused(Exception):
    """A stream can't be used, and why. The names in it can come from the stream, and end up in a terminal or a log"""

    def __init__(self, why):
        super().__init__(re.sub('[^ -~]', lambda found: r'\u{%x}' % ord(found.group()), why))


def need(condition, why):
    if not condition:
        raise Refused(why)


# Lines and tokens

def _rows(file):
    """(bytes, or None if they are too many; whether the frame is right; the number of bytes) for each line of a file"""
    while True:
        row = file.readline(MOST_LINE + 1)
        if not row:
            return
        first, last, size, has_return = row[:1], row[-2:], len(row), b'\r' in row
        while last[-1:] != b'\n':
            more = file.readline(MOST_LINE)
            if not more:
                break
            last, size, has_return = (last + more)[-2:], size + len(more), has_return or b'\r' in more
        yield row[:-1] if size == len(row) else None, first == b'{' and last == b'}\n' and not has_return, size


def _object(pairs):
    value = dict(pairs)
    need(len(value) == len(pairs), 'a field is there twice')
    return value


def _integer(digits):
    is_right = digits[0] != '-' and len(digits) <= 16 and int(digits) <= LARGEST
    need(is_right, 'the number %s is not allowed' % digits[:30])
    return int(digits)


def _no_number(text):
    raise Refused('the number %s is not allowed' % text[:30])


def _check_tokens(value, depth=1):
    if isinstance(value, str):
        need(value.isascii() or not any('\ud800' <= c <= '\udfff' for c in value), 'it has half a character')
    elif isinstance(value, (dict, list)):
        need(depth <= MOST_DEPTH, 'it is nested too deep')
        for one in value:
            _check_tokens(one, depth + 1)
        for one in value.values() if isinstance(value, dict) else ():
            _check_tokens(one, depth + 1)


def parse(row):
    """The object in the bytes of a line that has the right frame"""
    need(row is not None, 'it is too long')
    try:
        value = json.loads(row.decode('utf-8'), object_pairs_hook=_object, parse_int=_integer, parse_float=_no_number,
                           parse_constant=_no_number)
    except RecursionError:
        raise Refused('it is nested too deep') from None
    except ValueError as error:
        raise Refused('it is no JSON: %s' % error) from None
    _check_tokens(value)
    return value


# Values. Each of these makes or is a function that refuses a value of another form

def number(least=0, most=LARGEST):
    def check(value):
        need(type(value) is int and least <= value <= most, 'is no number from %d to %d' % (least, most))
    return check


def pattern(expression):
    compiled = re.compile(expression, re.A)

    def check(value):
        need(type(value) is str and compiled.fullmatch(value), 'has another form')
    return check


def one_of(names):
    names = names.split() if isinstance(names, str) else names

    def check(value):
        need(type(value) is str and value in names, 'is none of the known names')
    return check


def many(of, most=None):
    def check(value):
        need(type(value) is list and value, 'is no list, or an empty one')
        need(most is None or len(value) <= most, 'has too many entries')
        for one in value:
            of(one)
    return check


def text(value):
    need(type(value) is str and value, 'is no text')
    need(len(value) <= MOST_TEXT, 'is too long')


def boolean(value):
    need(type(value) is bool, 'is no boolean')


def true(value):
    need(value is True, 'is not true')


def path(value):
    PATH(value)
    rows = value.split('.')
    need(len(rows) <= MOST_ROWS and all(len(r) <= 16 and int(r) <= LARGEST for r in rows), 'is too long')


def which(value):
    WHICH(value)
    if value != 'all':
        first, count = value.split('/')
        need(len(count) <= 16 and len(first) <= 16 and int(first) <= int(count) <= LARGEST, 'has another form')


def file_name(value):
    need(type(value) is str and value, 'is no name')
    need(len(value.encode()) <= 4096, 'is too long')
    need(not re.search(r'[\\:\x00-\x1f\x7f-\x9f]', value), 'has a character that is not allowed')
    for part in value.split('/'):
        need(part and len(part.encode()) <= 255 and part[-1] not in ' .', 'has a part that is not allowed')
        need(not DEVICES.fullmatch(part.split('.')[0].rstrip(' .')), 'has the name of a device')
    need(unicodedata.is_normalized('NFC', value) and not FORMAT_CHARACTERS.search(value),
         'is not in NFC, or has a format character')


PATH, WHICH = pattern(r'(0|[1-9][0-9]*)(\.(0|[1-9][0-9]*))*'), pattern(r'all|[1-9][0-9]*/[1-9][0-9]*')
COUNT, FROM_ONE, SIZE, BYTE = number(), number(1), number(0, LARGEST_FILE), number(0, 255)
HEX, DIGITS = pattern(r'0x(0|[1-9a-f][0-9a-f]{0,15})'), pattern(r'([0-9a-f.]{2})+')
BYTES, BYTES_OR_NONE = pattern(r'([0-9a-f]{2})+'), pattern(r'([0-9a-f]{2})*')
SHA256, GUID = pattern(r'[0-9a-f]{64}'), pattern(r'[0-9A-F]{8}(-[0-9A-F]{4}){3}-[0-9A-F]{12}')
NAME, CODE = pattern(r'[a-z0-9]+(-[a-z0-9]+)*'), pattern(r'[A-Za-z0-9]+(-[A-Za-z0-9]+)*')


# Objects

def only_if(value, name, condition):
    need(name not in value or condition, 'can\'t have "%s"' % name)


def exactly_if(value, name, condition):
    need((name in value) == bool(condition), '"%s" is there or missing against its condition' % name)


def _item_rule(names):
    def check(i):
        kind = i['type']
        if kind in names.first:  # An older reader can't know what a later type needs, so no reader asks for it
            exactly_if(i, 'number', kind in ('file', 'section'))
            exactly_if(i, 'microcode', kind in ('intel-microcode', 'amd-microcode'))
            only_if(i, 'guid', kind in ('file', 'volume', 'section'))
            need('subtype' in i or kind not in names.first_with_subtype, 'has no subtype')
        only_if(i, 'name', 'guid' not in i)
    return check


def _thing_rule(value):
    need('item' in value or 'text' in value, 'has neither item nor text')


def _call_rule(c):
    exactly_if(c, 'status', c['ending'] == 'returned')
    exactly_if(c, 'reason', c['ending'] != 'returned')
    only_if(c, 'status_name', 'status' in c)
    only_if(c, 'number', c['what'] != 'entry')
    only_if(c, 'guid', c['what'] != 'entry')
    need(c['what'] != 'notification' or 'guid' in c, 'has no guid')


def _handler_rule(h):
    exactly_if(h, 'guid', h['how'] == 'guid')
    only_if(h, 'number', h['how'] != 'guid')


def _code_rule(c):
    need(('code_type' in c) != ('port' in c), 'needs either code_type or port')
    only_if(c, 'type', False)  # The name that code_type had in drafts, as in a hob that of number


def _refusal_rule(r):
    only_if(r, 'error', r['reason'] == 'build')
    need(r.get('error') != 'needs-version3', 'has the name of an error that only drafts had')
    only_if(r, 'missing', r.get('error') in ('no-room', 'size-too-large'))


def _change_rule(names):
    def check(c):
        do, target = c['do'], c['item']
        only_if(c, 'part', do == 'replace')
        exactly_if(c, 'position', do == 'insert')
        exactly_if(c, 'patches', do == 'patch')
        need(('file' in c) + ('bytes' in c) == (do in ('replace', 'insert')), 'needs either file or bytes')
        only_if(c, 'sha256', 'file' in c)
        only_if(c, 'size', 'file' in c)
        is_section = 'number' in target or names.kind_of.get(target.get('type')) == 'section'
        need(do != 'patch' or is_section, 'patches no section')
    return check


def _patch_rule(p):
    need(('find' in p) != ('offset' in p), 'needs either find or offset')
    need(len(p.get('find', '')) <= 2 * MOST_FIND, 'looks for too much')


class Names:
    """The lists of the schema. Those of the first types never grow, and say which fields an item needs. The others do,
    and say which names this reader knows, and which types a change finds by a GUID, a number or a microcode"""

    def __init__(self, defs):
        self.first = frozenset(defs['first-type']['enum'])
        self.first_with_subtype = frozenset(defs['first-type-with-subtype']['enum'])
        self.types = frozenset(defs['type']['enum'])
        self.kind_of = {name: kind for kind, names in defs['kinds-of-items']['properties'].items()
                        for name in names['enum']}
        self.regions = next(one['properties']['region']['enum'] for one in defs['item-name']['oneOf']
                            if 'region' in one.get('properties', {}))
        self._words = {(kind, field): frozenset(defs['line-' + kind]['properties'][field]['enum'])
                       for kind, fields in WORDS.items() for field in fields}
        self._subtypes = {name: frozenset(rule['then']['properties']['subtype']['enum'])
                          for rule in defs['line-item']['allOf']
                          if 'subtype' in rule.get('then', {}).get('properties', {})
                          for name in rule['if']['properties']['type']['enum']}

    def unknown(self, line):
        """(field, name) for each name in a checked line that this reader doesn't know"""
        kind = line['kind']
        if kind == 'item' and line['type'] not in self.types:
            yield 'type', line['type']  # Nobody can say then whether its subtype is known
        elif kind == 'item' and line.get('subtype', 'unknown') not in self._subtypes.get(line['type'], ('unknown',)):
            yield 'subtype', line['subtype']
        yield from ((field, line[field]) for field in WORDS.get(kind, ())
                    if field in line and line[field] not in self._words[kind, field])
        yield from (('type', one['type']) for one in pointers(line) if one['type'] not in self.types)


class Shapes:
    """The forms of all objects. A strict one is for changes, where nothing is skipped but what begins with x-"""

    def __init__(self, names, is_strict):
        self.is_strict = is_strict
        item_type = one_of(names.types) if is_strict else NAME
        shape, guid, of_module, times = self.shape, {'guid': GUID}, {'module': FROM_ONE}, {'times': COUNT}
        file, range_ = shape({'sha256': SHA256, 'size': SIZE}), shape({'at': COUNT, 'size': COUNT})
        place, a_which = many(range_, MOST_RANGES), {'which': which}
        pointer = shape({'place': place, 'type': item_type}, {**guid, 'path': path})
        target = self.first_of({
            'place': pointer, 'type': pointer, 'region': shape({'region': one_of(names.regions)}, a_which),
            'volume': shape({'volume': GUID}, a_which), 'microcode': shape({'microcode': HEX}, a_which),
            'guid': shape(guid, {'number': BYTE, **a_which})})
        thing = shape({}, {'item': pointer, 'text': text}, _thing_rule)
        coverage = shape({'amount': one_of('partial full'), 'by': one_of('hash signature'),
                          'result': one_of('valid invalid not-verified')})
        patch = shape({'write': DIGITS}, {'find': DIGITS, 'offset': COUNT}, _patch_rule)
        message = {'level': one_of('info warning error'), 'code': CODE, 'text': text}
        self.start = shape({'format': one_of('utef'), 'version': FROM_ONE, 'content': one_of(CONTENTS)},
                           {'program': text, 'program_version': text, 'image': file, 'data': file, 'plan': true,
                            'list': shape({'form': one_of('utef text')}, {'sha256': SHA256})})
        self.end = shape({}, {'exit': one_of(EXITS), 'exit_code': COUNT, 'new_image': file})
        self.run_message = shape(message, {'item': pointer, **of_module})
        self.kinds = {
            'problem': shape({'text': text}),
            'item': shape({'path': path, 'place': place, 'type': item_type, 'at': COUNT, 'header': COUNT,
                           'body': COUNT},
                          {'subtype': NAME, 'number': BYTE, 'tail': FROM_ONE, 'alignment': FROM_ONE, **guid,
                           'name': text, 'text': text, 'packing': NAME, 'inner': range_,
                           'image_ranges': many(range_, 2), 'continues': pointer, 'address': HEX, 'microcode': HEX,
                           'coverage': coverage, 'info': text},
                          _item_rule(names)),
            'message': shape(message, {'item': pointer}),
            'change': shape({'do': one_of('replace insert remove keep patch'), 'item': target},
                            {'part': one_of('body'), 'position': one_of('before after into'), 'file': file_name,
                             'sha256': SHA256, 'size': SIZE, 'bytes': BYTES, 'patches': many(patch, MOST_PATCHES)},
                            _change_rule(names)),
            'remark': shape({'level': one_of('info error'), 'text': text}, {'line': FROM_ONE, 'items': many(pointer)}),
            'resolved': shape({'line': FROM_ONE, 'items': many(pointer)}),
            'refusal': shape({'reason': NAME},
                             {'error': NAME, 'missing': COUNT, 'tried': thing, 'in_the_way': thing, 'ways_out': text},
                             _refusal_rule),
            'question': shape({'risk': NAME, 'text': text, 'allowed': boolean}, {'items': many(thing)}),
            'note': shape({'text': text}, {'item': pointer}),
            'log': shape({'result': NAME, 'text': text},
                         {'item': pointer, 'causes': many(pointer), 'written': many(range_),
                          'packed_size': FROM_ONE}),
            'module': shape({'id': FROM_ONE, 'role': one_of('main needed')},
                            {'item': pointer, 'text': text, 'wanted_for': GUID},
                            lambda m: only_if(m, 'wanted_for', m['role'] == 'needed')),
            'call': shape({**of_module, 'what': one_of('entry notification handler'), 'ending': NAME},
                          {**guid, 'number': COUNT, 'status': HEX, 'status_name': NAME, 'address': HEX,
                           'reason': text}, _call_rule),
            'interface': shape({**guid, 'change': one_of('installed removed found called missing unmet waited-for '
                                                         'stand-in')},
                               {**of_module, 'provider': FROM_ONE, 'function': COUNT, **times}),
            'variable': shape({**of_module, **guid, 'name': text, 'change': one_of('read missing written deleted')},
                              {'bytes': BYTES_OR_NONE}),
            'handler': shape({**of_module, 'how': NAME, 'function': HEX}, {**guid, 'number': COUNT}, _handler_rule),
            'access': shape({**of_module, 'how': one_of('read write run'), 'where': one_of('outside buffer'),
                             'address': HEX, 'size': COUNT, 'from': HEX, **times}),
            'code': shape({'value': HEX}, {'code_type': HEX, 'port': HEX}, _code_rule),
            'hob': shape({'number': number(0, 65535), 'bytes': BYTES_OR_NONE}, of_module,
                         lambda h: only_if(h, 'type', False)),
            'service': shape({'name': text, **times}, of_module),
            'made-up': shape({'text': text, **times}),
            'state': shape({'boot_mode': HEX, 'ignored_writes': COUNT}, {'buffer': BYTES_OR_NONE})}

    def shape(self, always, optional=None, rule=None):
        """An object with these fields. A rule sees it only if each field has the right form"""
        fields = {**always, **(optional or {})}

        def check(value):
            need(type(value) is dict and value, 'is no object, or an empty one')
            for name in always:
                need(name in value, 'has no field "%s"' % name)
            for name, one in value.items():
                if name in fields:
                    try:
                        fields[name](one)
                    except Refused as error:
                        raise Refused('"%s" %s' % (name, error)) from None
                else:
                    need(name.startswith('x-') or not self.is_strict, 'has an unknown field "%s"' % name[:100])
            if rule:
                rule(value)
        check.fields = fields
        return check

    @staticmethod
    def first_of(forms):
        """An object whose form follows from the first of these fields that it has"""
        def check(value):
            need(type(value) is dict, 'is no object')
            form = next((form for name, form in forms.items() if name in value), None)
            need(form, 'names no item')
            form(value)
        return check

    def line(self, check, line):
        """Checks a line, and takes out the fields that a reader skips, so that nothing after this can look at them"""
        fields = {name: value for name, value in line.items() if name != 'kind'}
        if fields or check is not self.end:
            check(fields)
        for name in fields:
            if name not in check.fields:
                need(name not in STRUCTURAL, 'can\'t have "%s" here' % name)
                del line[name]


# Items

def key(place):
    return tuple((one['at'], one['size']) for one in place)


def size_of(item):
    return item['header'] + item['body'] + item.get('tail', 0)


class Tree:
    """The items of an image, by their paths. Each is checked against those before it"""

    def __init__(self, image, names):
        self.items, self.image, self._names = {}, (image['sha256'], image['size']), names
        # An item of an unknown type that can be a file, a section, a volume or microcode. A change that names its item
        # by anything but the place can then mean another one than this reader finds
        self.unclear = None
        self._unknown = {}  # The nearest item of an unknown type around each, or itself, with no file between
        self.data_size = image['size']  # The end of the image and all inner so far
        self._by_place, self._inner_places, self._rests, self._index = {}, {}, [], None
        self._holders = {}  # The nearest item around each that has an inner, or None
        self._below, self._ends = {}, {}  # (offsets, paths) of the items in each one, and where the last of them ends

    def add(self, item):
        where = item['path']
        if self.items:
            self._check_around(item)
        else:
            need(where == '0' and item['at'] == 0 and size_of(item) == self.image[1], 'the first item is not the root')
            need(not {'packing', 'inner', 'alignment', 'continues'} & set(item), 'the root has a field too much')
            self._holders[where] = None
        self._check_place(item)
        name = key(item['place']), item['type']
        need(name not in self._by_place, 'two items have one place and type')
        if 'inner' in item:
            self._check_inner(item)
        if 'continues' in item:
            need(item['header'] == 0 and not {'tail', 'alignment', 'inner', 'packing'} & set(item),
                 'the rest of an item has a field too much')
            need(self._holders[where] is None, 'the rest of an item lies in an inner')
            self._rests.append(item)
        self._by_place[name] = where
        self.items[where] = item
        self._look_for_unclear(item)
        offsets, paths = self._below.setdefault(where.rpartition('.')[0], ([], []))
        offsets.append(item['place'][-1]['at'])
        paths.append(where)

    def _look_for_unclear(self, item):
        where, kind = item['path'], self._names.kind_of.get(item['type'])
        around = self._unknown.get(where.rpartition('.')[0])
        if item['type'] not in self._names.types:
            if {'number', 'guid', 'microcode'} & set(item):
                self.unclear = self.unclear or where
            around = where
        elif kind == 'section':
            self.unclear = self.unclear or around
        if around and kind != 'file':
            self._unknown[where] = around

    def _check_around(self, item):
        where = item['path']
        above, _, row = where.rpartition('.')
        need(above in self.items, 'the item around it is not there yet')
        around = self.items[above]
        last_at, last_end = self._ends.get(above, (-1, 0))
        need(int(row) == len(self._below.get(above, ((), ()))[1]), 'a row is left out, or comes twice')
        need('continues' not in around, 'it lies in the rest of another item')
        room = around.get('inner', {'at': around['at'] + around['header'], 'size': around['body']})
        end = item['at'] + size_of(item) + item.get('alignment', 0)
        need(room['at'] <= item['at'] and end <= room['at'] + room['size'], 'it is outside of the item around it')
        need(item['at'] > last_at and item['at'] >= last_end, 'it lies over the item before it')
        self._ends[above] = item['at'], end
        self._holders[where] = above if 'inner' in around else self._holders[above]

    def _check_place(self, item):
        holder = self.items.get(self._holders[item['path']])
        begins = holder['inner']['at'] if holder else 0
        need(key(item['place']) == (key(holder['place']) if holder else ()) + ((item['at'] - begins, size_of(item)),),
             'its place is not that of its bytes')
        is_in_joined = holder is not None and 'packing' not in holder
        exactly_if(item, 'image_ranges', is_in_joined)
        if is_in_joined:
            ranges = key(item['image_ranges'])
            need(all(at + size <= self.image[1] for at, size in ranges), 'its image_ranges reach behind the image')
            need(len(ranges) < 2 or (ranges[0][0] < ranges[1][0] and sum(ranges[0]) <= ranges[1][0]),
                 'its image_ranges are not in order')

    def _check_inner(self, item):
        need(item['inner']['at'] == self.data_size, 'its inner does not follow the one before')
        self.data_size += item['inner']['size']
        need(self.data_size <= LARGEST_FILE, 'the data file would be too large')
        need(key(item['place']) not in self._inner_places, 'two items with inner have one place')
        self._inner_places[key(item['place'])] = item['path']
        need('packing' in item or self._holders[item['path']] is None, 'a joined item lies in an inner')

    def check_message(self, line):
        need('item' not in line or self.find(line['item']), 'the message fits no item before it')

    def finish(self):
        """What can only be said when all items are there"""
        need(self.items, 'a tree without items')
        rests = {where: 0 for where, item in self.items.items() if 'inner' in item and 'packing' not in item}
        for rest in self._rests:
            where = (self.find(rest['continues']) or [None])[0]
            need(where in rests, 'a rest continues no joined item')
            first = self.items[where]
            need(first['type'] == rest['type'], 'a rest has another type than what it continues')
            need(first['inner']['size'] == size_of(first) + rest['body'],
                 'a joined inner has another size than its parts')
            rests[where] += 1
        need(all(count == 1 for count in rests.values()), 'a joined item has no rest, or several')

    def find(self, target):
        """The paths of all items that an object names, in the order of the tree"""
        if 'place' in target:
            where = self._by_place.get((key(target['place']), target['type']))
            fits = where is not None and target.get('guid') in (None, self.items[where].get('guid'))
            return [where] if fits else []
        if self._index is None:
            self._index = collections.defaultdict(list)
            for where, item in sorted(self.items.items(), key=lambda one: _order(one[0])):
                for name in self._all_names(where, item):
                    self._index[name].append(where)
        if 'number' in target:
            name = 'section', target['guid'], target['number']
        elif 'microcode' in target:
            name = 'microcode', int(target['microcode'], 16)
        else:
            kind = next(kind for kind in ('region', 'volume', 'guid') if kind in target)
            name = kind, target[kind]
        return self._index.get(name, [])

    def _all_names(self, where, item):
        """All that a change can name an item by, but its place"""
        kind, guid = self._names.kind_of.get(item['type']), item.get('guid')
        if item['type'] == 'region':
            yield 'region', item['subtype']
        elif kind == 'volume' and guid:
            yield 'volume', guid
        elif kind == 'file' and guid:
            yield 'guid', guid
        elif kind == 'section' and 'number' in item:
            around = where.rpartition('.')[0]
            while around and self._names.kind_of.get(self.items[around]['type']) != 'file':
                around = around.rpartition('.')[0]
            guids = {self.items[around].get('guid')} if around else set()
            if item['number'] == 24:  # Such a section has a GUID to be found by
                guids.add(guid)
            yield from (('section', one, item['number']) for one in guids if one)
        elif kind == 'microcode' and 'microcode' in item:
            cpu = int(item['microcode'], 16)
            yield from {('microcode', cpu)} | (
                {('microcode', (cpu >> 8) << 16 | 0xF00 | cpu & 0xFF)} if item['type'] == 'amd-microcode' else set())

    def nearest(self, pointer):
        """The path of the item that a line of findings, an outcome or a run is about: the one that fits, or else the
        smallest one around the place, and of several the last one. The place begins in the image"""
        fits, place = self.find(pointer), key(pointer['place'])
        while not fits:
            *before, (at, size) = place
            place = tuple(before)
            above = self._inner_places.get(place) if place else ''
            around = list(self._around(above, at, size)) if above is not None else []
            least = min((size for size, _ in around), default=0)
            fits = sorted((where for size, where in around if size == least), key=_order)[-1:]
        return fits[0]

    def _around(self, above, at, size):
        """(size, path) of each item in this one that has a range of the same space in it. Only the last one that begins
        in front of the range can, and if that is empty, the one before it too, which then ends there"""
        offsets, paths = self._below.get(above, ((), ()))
        behind = bisect.bisect_right(offsets, at)
        for where in paths[max(behind - 2, 0):behind]:
            item = self.items[where]
            own = item['place'][-1]
            if at + size <= own['at'] + own['size']:
                yield own['size'], where
                if 'inner' not in item:
                    yield from self._around(where, at, size)


def _order(where):
    return [int(row) for row in where.split('.')]


def targets(line):
    """The objects in item and items of a checked line that name items"""
    some = [line['item']] if 'item' in line else []
    if line['kind'] == 'question':
        return some + [one['item'] for one in line.get('items', ()) if 'item' in one]
    return some + line.get('items', [])


def pointers(line):
    """Every object of a checked line that points to an item by its place"""
    around = [line[name]['item'] for name in ('tried', 'in_the_way') if 'item' in line.get(name, ())]
    return [one for one in targets(line) + around + line.get('causes', []) if 'place' in one]


# Streams

class Reader:
    """image is the (SHA-256, size) of the image that it holds, tree the Tree of that, and answered the bytes of the
    list of changes that an outcome answers"""

    def __init__(self, image=None, tree=None, answered=None, schema=SCHEMA):
        self.image, self.tree, self.answered = image, tree, answered
        with open(schema, encoding='utf-8') as file:
            self._names = Names(json.load(file)['$defs'])
        self._shapes = {is_strict: Shapes(self._names, is_strict) for is_strict in (False, True)}

    def read(self, file, data_name=None, has_folder=True):
        """([a Stream for each one in a binary file], why something behind the last one was not read, or ''). data_name
        is the path of the data file. A pipe has no folder, so nothing in it can name a file"""
        streams, lines, first, size, count, why, has_data = [], None, 0, 0, 0, None, False
        for place, (row, is_framed, row_size) in enumerate(_rows(file), 1):
            line, wrong = {}, None
            if is_framed:
                try:
                    line = parse(row)
                    need(has_folder or line.get('kind') != 'change' or 'file' not in line,
                         'it names a file, and has no folder')
                except Refused as error:
                    wrong = 'line %d: %s' % (place, error)
            kind = line.get('kind')  # A line that is refused has none, as it can't be trusted to say what it is
            if lines is None:
                if kind != 'start' and streams:
                    return streams, 'line %d is no start, and it and all behind it were not read' % place
                if kind != 'start':
                    return [_refused('line %d is no start' % place)], ''
                lines, first, size, count, why = [], place, 0, 0, None
            elif not is_framed or kind == 'start':
                what = 'is a start inside of a stream' if is_framed else 'is not {...} and a line feed'
                return streams + [_refused('line %d %s' % (place, what))], ''
            size, count = size + row_size, count + 1
            if count > MOST_LINES or size > MOST_BYTES:
                wrong = 'it has more than %d lines or %d bytes' % (MOST_LINES, MOST_BYTES)
            why = why or wrong
            if not why or not lines:
                lines.append(line)
            else:
                del lines[1:]  # Nobody needs them any more
            if kind == 'end':
                streams.append(self._stream(lines, first, why, has_data, data_name))
                has_data, lines = has_data or 'data' in lines[0], None
        return streams + ([_refused('it has no end')] if lines is not None else []), ''

    def found(self, stream):
        """[(number, paths)] for each line of an accepted stream that names items, with those that it ends at. Without
        the image and a tree of it, no line was checked against the items, and there are none"""
        if not self.tree or self.tree.image != self.image:
            return []
        return [(number, self._chosen(line) if line['kind'] == 'change' else [self.tree.nearest(one) for one in some])
                for number, line in enumerate(stream.lines, 1) for some in [targets(line)] if some]

    def unknown(self, stream):
        """[(number, field, name)] for each name in the lines of an accepted stream that the schema doesn't have, and in
        the objects that point to items. A program that sums up a report has to say that it doesn't know them"""
        return [(number, *one) for number, line in enumerate(stream.lines, 1) for one in self._names.unknown(line)]

    def _chosen(self, change):
        fits, which_one = self.tree.find(change['item']), change['item'].get('which', 'all')
        return fits if which_one == 'all' else [fits[int(which_one.split('/')[0]) - 1]]

    def _stream(self, lines, first, why, has_data, data_name):
        try:
            need(not why, why)
            need(not ('data' in lines[0] and has_data), 'it is the second one here with a data file')
            tree = self._check(lines, first, data_name)
            return Stream(True, lines[0]['content'], '', lines, tree)
        except Refused as error:
            return _refused(str(error))

    def _check(self, lines, first, data_name):
        start, *between, end = lines
        content = start.get('content')
        shapes = self._shapes[content == 'changes']
        _at(first, shapes.line, shapes.start, start)
        need(start['version'] == 1, 'it has a later version')
        named = start.get('image')
        need(not self.image or not named or (named['sha256'], named['size']) == self.image, 'it is about another image')
        only_if(start, 'data', content == 'tree' and 'image' in start)
        only_if(start, 'list', content == 'outcome')
        only_if(start, 'plan', content == 'outcome')
        need(('program' in start) == ('program_version' in start), 'it has only one of program and program_version')
        need(content == 'changes' or 'program' in start, 'it does not name its program')
        known = CONTENTS[content].split() + ['problem']
        for place, line in enumerate(between, first + 1):
            kind = line.get('kind')
            need(type(kind) is str and kind in known, 'line %d: its kind is wrong' % place)
            shape = shapes.run_message if (content, kind) == ('run', 'message') else shapes.kinds[kind]
            _at(place, shapes.line, shape, line)
        _at(first + len(lines) - 1, shapes.line, shapes.end, end)
        only_if(end, 'exit_code', 'exit' in end)
        need(content == 'changes' or ('exit' in end and 'exit_code' in end), 'its end has no exit or no exit_code')
        exactly_if(end, 'new_image', content == 'outcome' and end['exit'] == 'done' and 'plan' not in start)
        has_problem = any(line['kind'] == 'problem' for line in between)
        need(not has_problem or len(between) == 1, 'a problem does not stand alone')
        need(not has_problem or end.get('exit', 'done') != 'done', 'it has a problem, and no exit that says so')
        need('image' in start or has_problem or content in ('run', 'changes'), 'it does not name its image')
        if content == 'tree' and has_problem:
            _check_data(start, start.get('image', {}).get('size'), data_name)  # There is no more than the image
            return None
        if content == 'tree':
            return self._check_tree(start, between, end, first, data_name)
        self._check_pointers(start, between, content)
        if content != 'findings':
            {'changes': self._check_changes, 'outcome': self._check_outcome,
             'run': self._check_run}[content](start, between, end, first)
        return None

    def _check_pointers(self, start, lines, content):
        named = [one for line in lines for one in pointers(line)]
        need('image' in start or not named, 'it points to an item, and names no image')
        for one in (one['place'][0] for one in named):
            need(one['at'] + one['size'] <= start['image']['size'], 'it points behind the image')
        need(content == 'changes' or not named or not self.tree or self.tree.image == self.image,
             'it points to items, and the image to look for them is not there')

    def _check_tree(self, start, lines, end, first, data_name):
        need(end['exit'] == 'done', 'it was not finished, and does not say why')
        tree = Tree(start['image'], self._names)
        for place, line in enumerate(lines, first + 1):
            _at(place, tree.add if line['kind'] == 'item' else tree.check_message, line)
        tree.finish()
        _check_data(start, tree.data_size, data_name)
        return tree

    def _check_changes(self, start, lines, end, first):
        need('exit' not in end, 'the list was not finished')
        patches = [patch for line in lines for patch in line.get('patches', ())]
        need(len(patches) <= MOST_PATCHES_IN_ALL, 'it has too many patches')
        need(sum(len(patch.get('find', '')) // 2 for patch in patches) <= MOST_FIND_IN_ALL, 'it looks for too much')
        if not (self.image and self.tree and self.tree.image == self.image):
            return
        for place, line in enumerate(lines, first + 1):
            need('place' in line['item'] or not self.tree.unclear, 'line %d: the item %s has an unknown type, so what '
                 'this change means is not clear' % (place, self.tree.unclear))
            target, count = line['item'], len(self.tree.find(line['item']))
            chosen = target.get('which')
            if line['do'] == 'patch' and 'number' in target and not chosen:
                continue  # It is for all sections that fit, and there can be none
            fits = count >= 1 if chosen == 'all' else count == (int(chosen.split('/')[1]) if chosen else 1)
            need(fits, 'line %d: %d items fit' % (place, count))

    def _check_outcome(self, start, lines, end, _):
        need('list' in start or not any('line' in line for line in lines), 'it has numbers of lines, and names no list')
        if 'list' in start and self.answered is not None:
            _check_list(start['list'], self.answered)
        is_open = any(line['kind'] == 'question' and not line['allowed'] for line in lines)
        has_refusal = any(line['kind'] == 'refusal' for line in lines)
        result = end['exit']
        need(result != 'refused' or has_refusal, 'it says that it was refused, and has no refusal')
        need(result != 'open-questions' or (is_open and not has_refusal), 'its questions do not fit its exit')
        need(result != 'done' or not (is_open or has_refusal), 'it is done, and has an open question or a refusal')
        for one in (one for line in lines for one in line.get('written', ())):
            need('new_image' in end and one['at'] + one['size'] <= end['new_image']['size'],
                 'something was written outside of the new image, or there is none')

    @staticmethod
    def _check_run(start, lines, end, first):
        modules = set()
        for place, line in enumerate(lines, first + 1):
            if line['kind'] == 'module':
                need(line['id'] not in modules, 'line %d: two modules have one id' % place)
                modules.add(line['id'])
            for name in ('module', 'provider'):
                need(name not in line or line[name] in modules, 'line %d: no line before it names its module' % place)
        need(sum(line['kind'] == 'state' for line in lines) <= 1, 'it has a second state')


def _refused(why):
    return Stream(False, None, why, [], None)


def _at(place, check, *what):
    try:
        check(*what)
    except Refused as error:
        raise Refused('line %d: %s' % (place, error)) from None


def _check_list(named, held):
    """Whether these bytes are the list that an outcome names. Of a list in UTEF only its one stream is hashed"""
    if named['form'] == 'utef':
        starts, at, end, is_between = 0, 0, None, True
        for row, is_framed, size in _rows(io.BytesIO(held)):
            at += size
            try:
                kind = parse(row).get('kind') if is_framed else None
            except Refused:
                kind = None
            if not is_framed or (kind == 'start') != is_between:
                break  # No stream begins behind a line that breaks one up, and that one is no whole stream
            starts, is_between = starts + is_between, kind == 'end'
            end = at if is_between and end is None else end
        need(starts <= 1, 'its list has several streams')
        if 'sha256' not in named:
            return  # A list that was cut off has no hash of this form
        need(end, 'its list has no whole stream')
        held = held[:end]
    need(named.get('sha256') in (None, hashlib.sha256(held).hexdigest()), 'it answers another list')


def _check_data(start, size, name):
    """Checks the data file, which has this size with all its parts, if the stream names one"""
    if 'data' not in start:
        return
    need(start['data']['size'] == size, 'its data file has another size than its parts')
    try:
        need(name and stat.S_ISREG(os.stat(name).st_mode), 'its data file is no regular file')
        with open(name, 'rb') as file:
            need(os.fstat(file.fileno()).st_size == start['data']['size'], 'its data file has another size')
            whole, image, left = hashlib.sha256(), hashlib.sha256(), start['image']['size']
            for part in iter(lambda: file.read(1 << 20), b''):
                whole.update(part)
                image.update(part[:left])
                left -= min(left, len(part))
    except OSError as error:
        raise Refused('its data file can\'t be read: %s' % error.strerror) from None
    need(whole.hexdigest() == start['data']['sha256'], 'its data file has another hash')
    need(image.hexdigest() == start['image']['sha256'], 'the image in its data file has another hash')
