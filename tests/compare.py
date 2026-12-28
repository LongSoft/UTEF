# SPDX-License-Identifier: BSD-2-Clause
"""Alters the examples at random, and shows where two implementations say something else about a stream

    python3 -I tests/compare.py FIRST SECOND [--count N] [--seed N] [--keep FOLDER]

A command can stand in place of a name, such as "python3 -I /path/to/utef-check.py". The same seed gives the same
streams. The differences are grouped by what the two say, with a line or two of the shortest stream of each group.
--keep writes that stream to a folder that is there. Exits with 1 if there is a difference."""
import argparse
import collections
import concurrent.futures
import copy
import json
import os
import random
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run  # noqa: E402  It lies beside this file, where python3 -I doesn't look

AT_ONCE = 250  # Streams in one call of a command
VALUES = [
    0, 1, 2, 16, 24, 255, 256, 4096, 65535, 65536, 2 ** 32, 2 ** 32 + 1, 2 ** 53 - 1, 2 ** 53, -1, 1.5, True, False,
    None, '', '0', '1', '0.0', '1.0', '00', 'all', '1/1', '1/2', '2/1', '0/1', '0x0', '0x00', '0x10', '0xA',
    '0x1' + '0' * 16, 'ab', 'AB', 'a.', 'a', '..', 'done', 'unknown', 'refused', 'file', 'section', 'volume', 'image',
    'padding', 'text', 'utef', 'A file.bin', 'a/b.bin', '../a', '/a', 'a//b', 'a:b', 'a\\b', 'nul.txt', 'COM\u00b9',
    'a ', 'e\u0301', 'a\u200bb', '\u2028', '\ud800', '\U0001f600', '000000A1-1111-4111-8111-0000000000A1',
    '000000a1-1111-4111-8111-0000000000a1', '0' * 64, 'x' * 65536, 'x' * 65537, [], {}, [1], [[]],
    {'at': 0, 'size': 0}, {'at': 0, 'size': 4096}, {'x-a': None}]
PIECES = [b'\n', b'\r', b'\r\n', b' ', b'\t', b'"', b'{', b'}', b'[', b',', b':', b'0', b'-', b'.', b'e', b'\\',
          b'\x00', b'\\u0061', b'\x7f', b'\xff', b'\xef\xbb\xbf', b'\xc2\x85', b'{}\n', b'NaN', b'/**/']


def dump(line):
    return json.dumps(line, ensure_ascii=False, separators=(',', ':'))


def objects(value):
    """All objects in a value, with itself"""
    found, left = [], [value]
    while left:
        one = left.pop()
        if isinstance(one, dict):
            found.append(one)
        left += one.values() if isinstance(one, dict) else one if isinstance(one, list) else ()
    return found


class Alterer:
    """Makes altered streams out of the lines of the examples"""

    def __init__(self, seed, folder):
        self.dice, self.lines, self.bases, self.good = random.Random(seed), [], [], []
        self.other_tree = _by_levels(os.path.join(run.EXAMPLES, 'tree.utef'), os.path.join(folder, 'levels.utef'))
        with open(os.path.join(run.ROOT, 'tests', 'vectors.json'), encoding='utf-8') as file:
            vectors = json.load(file)
        for name in sorted(vectors):
            path = os.path.join(run.EXAMPLES, name)
            options = run.options_of(vectors[name])
            if '--data' not in options and os.path.exists(path + '.data'):
                options += ['--data', path + '.data']
            try:
                with open(path, encoding='utf-8') as file:
                    lines = [json.loads(line) for line in file]
            except ValueError:
                continue  # Its fault is in the bytes, and the pieces below make such ones
            if lines and all(isinstance(line, dict) for line in lines):
                self.bases.append((lines, tuple(options)))
                if all(said.get('accepted', True) for said in vectors[name]['says']):
                    self.good.append(self.bases[-1])
                self.lines += lines
        self.values = collections.defaultdict(list)  # Of each field, wherever it is
        for one in objects(self.lines):
            for name, value in one.items():
                self.values[name].append(value)
        self.names = sorted(self.values) + ['x-own', 'made_with']

    def value(self, name, old=None):
        """A value for a field: one next to the old one, one that it has elsewhere, or any"""
        near = [old - 1, old + 1, old * 2] if type(old) is int and old > 0 else []
        return copy.deepcopy(self.dice.choice(near + self.values.get(name, [])[:8] + [self.dice.choice(VALUES)]))

    def alter(self):
        """(the bytes of a stream, the options to read it with)"""
        dice = self.dice
        lines, options = dice.choice(self.good if dice.randrange(4) else self.bases)  # What is nearly right tells more
        lines = copy.deepcopy(lines)
        if '--tree' in options and dice.randrange(2):
            at = options.index('--tree') + 1
            options = options[:at] + (self.other_tree,) + options[at + 1:]
        for _ in range(dice.choice((1, 1, 1, 2, 3))):
            at, what = dice.randrange(len(lines)), dice.randrange(12)
            one = dice.choice(objects(lines[at]))
            name = dice.choice(sorted(one)) if one else ''
            if what <= 2 and one:
                del one[name]
            elif what <= 5 and one:
                one[name] = self.value(name, one[name])
            elif what <= 7:
                name = dice.choice(self.names)
                one[name] = self.value(name)
            elif what == 8:
                lines.insert(at, copy.deepcopy(dice.choice(self.lines)))
            elif what == 9 and len(lines) > 1:
                del lines[at]
            elif what == 10:
                other = dice.randrange(len(lines))
                lines[at], lines[other] = lines[other], lines[at]
            elif what == 11:
                lines.insert(at, copy.deepcopy(lines[at]))
        data = ''.join(dump(line) + '\n' for line in lines).encode('utf-8', 'surrogatepass')
        if dice.randrange(20) == 0:
            data += ''.join(dump(line) + '\n' for line in dice.choice(self.bases)[0]).encode('utf-8', 'surrogatepass')
        if dice.randrange(10) == 0:
            at = dice.randrange(len(data))
            data = data[:at] + dice.choice(PIECES) + data[at + dice.randrange(3):]
        return data, options


def _by_levels(tree, other):
    """Writes a tree with the items of each level behind those of the level above, and returns its name. Nothing that a
    reader says may depend on the order of the lines"""
    with open(tree, encoding='utf-8') as file:
        start, *between, end = file.read().split('\n')[:-1]
    items = [line for line in between if json.loads(line)['kind'] == 'item']
    items.sort(key=lambda line: json.loads(line)['path'].count('.'))
    with open(other, 'w', encoding='utf-8') as file:
        file.write('\n'.join([start, *items, *(line for line in between if line not in items), end]) + '\n')
    shutil.copyfile(tree + '.data', other + '.data')
    return other


def answers(command, options, names, names_file):
    """What a command says about each of these files: a list of lines, or a text if it fails"""
    with open(names_file, 'w', encoding='utf-8') as file:
        file.write('\n'.join(names) + '\n')
    try:
        done = subprocess.run([*command, *options, '--many', names_file], capture_output=True,
                              timeout=run.SECONDS_FOR_MANY)
        blocks = done.stdout.decode('utf-8').split('\n\n')
        if done.returncode == 0 and len(blocks) == len(names) + 1 and not blocks[-1]:
            return [[json.loads(line) for line in block.split('\n') if line] for block in blocks[:-1]]
    except (subprocess.TimeoutExpired, ValueError):
        pass
    if len(names) == 1:
        return [_answer(command, options, names[0])]
    half = len(names) // 2  # To find the one that it fails on
    return [one for some in (names[:half], names[half:]) for one in answers(command, options, some, names_file)]


def _answer(command, options, name):
    try:
        done = subprocess.run([*command, *options, name], capture_output=True, timeout=run.SECONDS)
        said = [json.loads(line) for line in done.stdout.decode('utf-8').split('\n') if line]
        if done.returncode == (not all(line.get('accepted', True) for line in said)):
            return said
        return 'exit code %d: %s' % (done.returncode, done.stderr.decode('utf-8', 'replace').strip()[-150:])
    except subprocess.TimeoutExpired:
        return 'more than %d seconds' % run.SECONDS
    except ValueError:
        return 'no JSON: %r' % done.stdout[:100]


def in_words(said):
    if isinstance(said, str):
        return 'FAILS, ' + said
    parts = ['refused: ' + line.get('reason', '') if line.get('accepted') is False else
             'something behind it' if 'behind' in line else
             'accepted ' + dump({name: line[name] for name in ('items', 'found') if name in line}) for line in said]
    return ' | '.join(parts) or 'no streams'


def compare(commands, options, streams):
    """[(what the first says, what the second says, the stream)] for each stream on which they differ, and counts"""
    with tempfile.TemporaryDirectory() as folder:
        names = [os.path.join(folder, '%d.utef' % number) for number in range(len(streams))]
        for name, data in zip(names, streams):
            with open(name, 'wb') as file:
                file.write(data)
        both = [answers(command, options, names, os.path.join(folder, 'names')) for command in commands]
    found, counts = [], collections.Counter()
    for data, first, second in zip(streams, *both):
        is_same = isinstance(first, list) and isinstance(second, list) and run.short(first) == run.short(second)
        is_good = is_same and all(line.get('accepted', True) for line in first)
        counts['accepted by both' if is_good else 'refused by both' if is_same else 'different'] += 1
        if not is_same:
            found.append((in_words(first), in_words(second), data))
    return found, counts


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('first')
    parser.add_argument('second')
    parser.add_argument('--count', type=int, default=20000)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--keep')
    parser.add_argument('--jobs', type=int, default=4)
    options = parser.parse_args()
    commands = [run.command_of(name) if name in run.COMMANDS or ' ' not in name and not os.path.exists(name)
                else shlex.split(name) for name in (options.first, options.second)]
    counts, groups, by_options = collections.Counter(), {}, collections.defaultdict(list)
    with tempfile.TemporaryDirectory() as folder, concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
        alterer = Alterer(options.seed, folder)
        for _ in range(options.count):
            data, with_options = alterer.alter()
            by_options[with_options].append(data)
        jobs = [(with_options, streams[at:at + AT_ONCE]) for with_options, streams in by_options.items()
                for at in range(0, len(streams), AT_ONCE)]
        for found, more in pool.map(lambda job: compare(commands, *job), jobs):
            counts += more
            for one in found:
                groups.setdefault(tuple(re.sub(r'\d+', '#', said)[:120] for said in one[:2]), []).append(one)
    known = {dump(line) for line in alterer.lines}
    for number, some in enumerate(sorted(groups.values(), key=len, reverse=True), 1):
        first, second, data = min(some, key=lambda one: len(one[2]))
        print('%d. %d times\n   %s: %s\n   %s: %s' % (
            number, len(some), options.first[-40:], first[:300], options.second[-40:], second[:300]))
        rows = [row for row in data.decode('utf-8', 'backslashreplace').split('\n') if row and row not in known]
        print(''.join('     %s\n' % ascii(row)[1:-1][:300] for row in rows[:2]))
        if options.keep:
            with open(os.path.join(options.keep, 'difference-%d.utef' % number), 'wb') as file:
                file.write(data)
    print(', '.join('%d %s' % (count, what) for what, count in sorted(counts.items())))
    sys.exit(counts['different'] > 0)


if __name__ == '__main__':
    main()
