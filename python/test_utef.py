# SPDX-License-Identifier: BSD-2-Clause
"""What the answers of utef-check don't show: the names that a program gets, and a reader with a later schema.

    python3 -I python/test_utef.py
"""
import io
import json
import os
import sys
import tempfile
import tracemalloc
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import utef  # noqa: E402  It lies beside this file, where python3 -I doesn't look

IMAGE = '0' * 64, 4096
OUTER, INNER = '000000A1-1111-4111-8111-0000000000A1', '000000A2-1111-4111-8111-0000000000A2'
FORMS = {'guid': OUTER}, {'guid': OUTER, 'number': 16}, {'volume': OUTER}, {'region': 'bios'}, {'microcode': '0x1'}


def item(path, kind, at=0, size=4096, **more):
    return {'kind': 'item', 'path': path, 'type': kind, 'at': at, 'header': 0, 'body': size,
            'place': [{'at': at, 'size': size}], **more}


def read(reader, content, lines, exit_name='done'):
    start = {'kind': 'start', 'format': 'utef', 'version': 1, 'content': content, 'program': 'x',
             'program_version': '1', 'image': dict(zip(('sha256', 'size'), IMAGE))}
    end = {'kind': 'end', **({} if content == 'changes' else {'exit': exit_name, 'exit_code': 0})}
    rows = ''.join(json.dumps(line, separators=(',', ':')) + '\n' for line in (start, *lines, end))
    return reader.read(io.BytesIO(rows.encode()))[0][0]


def nested(inner, **fields):
    """A file with an item of this type in it, which has a section, and a volume behind them"""
    return [item('0', 'image', subtype='uefi'), item('0.0', 'file', 0, 100, subtype='raw', number=1, guid=OUTER),
            item('0.0.0', inner, 0, 50, **fields), item('0.0.0.0', 'section', 0, 40, subtype='pe32', number=16),
            item('0.1', 'volume', 200, 100, subtype='ffs2', guid=OUTER)]


class Names(unittest.TestCase):
    def check_kept(self, content, lines, unknown, exit_name='done'):
        reader = utef.Reader()
        stream = read(reader, content, lines, exit_name)
        self.assertEqual(stream.reason, '')
        self.assertEqual(stream.lines[1:-1], lines)
        self.assertEqual(reader.unknown(stream), unknown)

    def test_of_items(self):
        lines = [item('0', 'later-image', subtype='later'), item('0.0', 'region', 0, 9, subtype='later-region'),
                 item('0.1', 'free-space', 9, 9, subtype='first'),
                 item('0.2', 'section', 18, 9, subtype='raw', number=25, packing='later-packing'),
                 item('0.3', 'padding', 27, 9, subtype='unknown')]
        self.check_kept('tree', lines, [(2, 'type', 'later-image'), (3, 'subtype', 'later-region'),
                                        (4, 'subtype', 'first'), (5, 'packing', 'later-packing')])

    def test_of_reports(self):
        self.check_kept('outcome', [
            {'kind': 'refusal', 'reason': 'later-reason'},
            {'kind': 'refusal', 'reason': 'build', 'error': 'later-error'},
            {'kind': 'question', 'risk': 'later-risk', 'text': 'x', 'allowed': False},
            {'kind': 'log', 'result': 'later-result', 'text': 'x'}, {'kind': 'log', 'result': 'kept', 'text': 'x'}],
            [(2, 'reason', 'later-reason'), (3, 'error', 'later-error'), (4, 'risk', 'later-risk'),
             (5, 'result', 'later-result')], 'refused')
        self.check_kept('run', [
            {'kind': 'module', 'id': 1, 'role': 'main'},
            {'kind': 'handler', 'module': 1, 'how': 'later-how', 'function': '0x1'},
            {'kind': 'call', 'module': 1, 'what': 'entry', 'ending': 'later-ending', 'reason': 'x'}],
            [(3, 'how', 'later-how'), (4, 'ending', 'later-ending')])

    def test_of_the_pointing(self):
        pointer = {'place': [{'at': 0, 'size': 50}], 'type': 'later'}
        lines = [{'kind': 'message', 'level': 'info', 'code': 'X-1', 'text': 'x', 'item': pointer}]
        tree = read(utef.Reader(), 'tree', nested('later')).tree
        reader = utef.Reader(IMAGE, tree)
        stream = read(reader, 'findings', lines)
        self.assertEqual((stream.lines[1:-1], reader.found(stream)), (lines, [(2, ['0.0.0'])]))
        self.assertEqual(reader.unknown(stream), [(2, 'type', 'later')])
        known = {'place': pointer['place'], 'type': 'padding'}
        self.check_kept('outcome', [
            {'kind': 'question', 'risk': 'recovery', 'text': 'x', 'allowed': True, 'items': [{'item': pointer}]},
            {'kind': 'log', 'result': 'moved', 'text': 'x', 'item': known, 'causes': [known, pointer]},
            {'kind': 'refusal', 'reason': 'container', 'in_the_way': {'item': pointer}}],
            [(2, 'type', 'later'), (3, 'type', 'later'), (4, 'type', 'later')], 'refused')

    def test_that_are_many_and_long(self):
        lines = [item('0', 'image', subtype='uefi')] + [
            item('0.%d' % n, 'a' * 5000 + str(n), n, 1, subtype='b' * 5000 + str(n), packing='c' * 5000 + str(n))
            for n in range(1000)]
        tracemalloc.start()
        try:
            stream = read(utef.Reader(), 'tree', lines)
            most = tracemalloc.get_traced_memory()[1]
        finally:
            tracemalloc.stop()
        self.assertTrue(stream.accepted, stream.reason)
        self.assertLess(most, 5 * sum(len(json.dumps(line)) for line in lines))


class Changes(unittest.TestCase):
    def fits(self, lines, target, reader=utef.Reader):
        """The paths that a change finds in this tree, or None if it is refused"""
        tree = read(reader(), 'tree', lines)
        self.assertEqual(tree.reason, '')
        holder = reader(IMAGE, tree.tree)
        stream = read(holder, 'changes', [{'kind': 'change', 'do': 'keep', 'item': target}])
        return holder.found(stream)[0][1] if stream.accepted else None

    def test_beside_a_harmless_type(self):
        # A file lies between the section and the new type, and nothing says that it is more than some data
        lines = nested('padding', subtype='data')
        lines[0]['type'] = 'later'
        self.assertEqual(self.fits(lines, {'guid': OUTER, 'number': 16}), ['0.0.0.0'])
        self.assertEqual(self.fits(lines + [item('0.2', 'later', 400, 9)], {'volume': OUTER}), ['0.1'])

    def test_beside_a_risky_type(self):
        bios = item('0.2', 'region', 400, 9, subtype='bios')
        update = item('0.3', 'intel-microcode', 500, 9, microcode='0x1')
        right = [*nested('padding', subtype='data'), bios, update]
        self.assertEqual([self.fits(right, form) for form in FORMS], [['0.0'], ['0.0.0.0'], ['0.1'], ['0.2'], ['0.3']])
        fields = {'number': 1}, {'guid': INNER}, {'microcode': '0x2'}
        between = nested('later')
        between[3:4] = [item('0.0.0.0', 'padding', 0, 45, subtype='data'), dict(between[3], path='0.0.0.0.0')]
        self.assertEqual([self.fits(between, form) for form in FORMS], [None] * 5)
        for risky in (*([*right, item('0.4', 'later', 600, 9, **one)] for one in fields),
                      [*nested('later'), bios, update]):
            self.assertEqual([self.fits(risky, form) for form in FORMS], [None] * 5)
            self.assertEqual(self.fits(risky, {'place': risky[3]['place'], 'type': 'section'}), ['0.0.0.0'])
            self.assertIsNone(self.fits(risky, {'place': risky[2]['place'], 'type': 'later'}))


class LaterSchema(unittest.TestCase):
    """With more types, one of each kind, and a first subtype on an old one"""
    @classmethod
    def setUpClass(cls):
        with open(utef.SCHEMA, encoding='utf-8') as file:
            schema = json.load(file)
        defs, new = schema['$defs'], ['later-file', 'later-section', 'later-volume', 'later-microcode', 'later-thing']
        defs['type']['enum'] += new
        for name, kind in zip(new, ('file', 'section', 'volume', 'microcode')):
            defs['kinds-of-items']['properties'][kind]['enum'].append(name)
        for rule in defs['line-item']['allOf']:
            if rule.get('then') == {'required': ['subtype']}:
                rule['if']['properties']['type']['enum'] += ['free-space', *new]
        with tempfile.NamedTemporaryFile('w', suffix='.json', delete=False, encoding='utf-8') as file:
            json.dump(schema, file)
        cls.name = file.name
        cls.addClassCleanup(os.remove, file.name)

    def reader(self, *held):
        return utef.Reader(*held, schema=self.name)

    def test_refuses_no_other_items(self):
        for more in ({}, {'number': 1}, {'guid': OUTER}, {'microcode': '0x1'}, {'subtype': 'x'}):
            for kind in ('later-file', 'later-section', 'later-volume', 'later-microcode', 'later-thing', 'free-space',
                         'region', 'volume', 'file'):
                lines = [item('0', 'image', subtype='uefi'), item('0.0', kind, 0, 9, **more)]
                said = [read(reader, 'tree', lines).accepted for reader in (utef.Reader(), self.reader())]
                self.assertEqual(said[0], said[1], (kind, more))
                self.assertTrue(said[0] or kind in ('region', 'volume', 'file') or kind == 'free-space'
                                and set(more) & {'number', 'guid', 'microcode'}, (kind, more))

    def test_finds_its_new_kinds(self):
        fits = Changes.fits
        for fields in ({'number': 1, 'guid': INNER}, {}):
            lines = nested('later-file', **fields)
            self.assertIsNone(fits(self, lines, {'guid': OUTER, 'number': 16}, self.reader))
        lines = nested('later-file', number=1, guid=INNER)
        self.assertEqual(fits(self, lines, {'guid': INNER, 'number': 16}, self.reader), ['0.0.0.0'])
        self.assertEqual(fits(self, lines, {'guid': INNER}, self.reader), ['0.0.0'])
        lines = nested('later-section', number=16)
        self.assertIsNone(fits(self, lines, {'guid': OUTER, 'number': 16}, self.reader))  # The one in it fits, too
        self.assertEqual(fits(self, lines, {'guid': OUTER, 'number': 16, 'which': '1/2'}, self.reader), ['0.0.0'])
        lines = [*nested('later-volume', guid=INNER), item('0.2', 'later-microcode', 400, 9, microcode='0x1')]
        self.assertEqual(fits(self, lines, {'volume': INNER}, self.reader), ['0.0.0'])
        self.assertEqual(fits(self, lines, {'microcode': '0x1'}, self.reader), ['0.2'])

    def test_patches_its_new_section(self):
        for kind, reader in (('later-section', self.reader()), ('section', self.reader()), ('section', utef.Reader())):
            for name in (kind, 'later-file', 'padding'):
                patch = {'kind': 'change', 'do': 'patch', 'patches': [{'offset': 0, 'write': '00'}],
                         'item': {'place': [{'at': 0, 'size': 9}], 'type': name}}
                self.assertEqual(read(reader, 'changes', [patch]).accepted, name == kind, (kind, name))


class Reasons(unittest.TestCase):
    def test_have_printable_ascii_only(self):
        name = 'a\n\x1b[2J\x7f\x9b\u202e\u2028\U0001f600"\\'
        change = {'kind': 'change', 'do': 'keep', 'item': {'guid': OUTER}}
        for lines in ([{**change, name: 1}], [{**change, 'item': {'guid': OUTER, name: 1}}]):
            reason = read(utef.Reader(), 'changes', lines).reason
            self.assertRegex(reason, r'\A[ -~]+\Z')
            self.assertIn(r'unknown field "a\u{a}\u{1b}[2J\u{7f}\u{9b}\u{202e}\u{2028}\u{1f600}"', reason)

    def test_have_little_of_a_long_name(self):
        change = {'kind': 'change', 'do': 'keep', 'item': {'guid': OUTER}, '\U0001f600' * 60000: 1}
        self.assertLess(len(read(utef.Reader(), 'changes', [change]).reason), 2000)


if __name__ == '__main__':
    unittest.main()
