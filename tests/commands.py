# SPDX-License-Identifier: BSD-2-Clause
"""What the command of an implementation does with its arguments and with files that are missing, are no files, or don't
fit together. run.py asks each implementation; README.md has the rules. The streams themselves matter little here.

For one command alone: python3 -I tests/commands.py COMMAND [WORD...]. Exits with 1 if something is wrong."""
import hashlib
import json
import os
import subprocess
import sys
import tempfile

EXAMPLES = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'examples')
SECONDS = 20
LIST = b'remove region me\n'


def dump(*lines):
    return ''.join(json.dumps(line, separators=(',', ':')) + '\n' for line in lines).encode()


def changes(**payload):
    return dump({'kind': 'start', 'format': 'utef', 'version': 1, 'content': 'changes'},
                {'kind': 'change', 'do': 'replace', 'item': {'region': 'bios'}, **payload}, {'kind': 'end'})


def short(line):
    """A line of an answer as one word: its content, no, behind, or nothing for an empty line"""
    one = json.loads(line) if line else {}
    return '' if not one else 'behind' if 'behind' in one else one.get('content', 'no')


class Checks:
    def __init__(self, command, folder):
        self.command, self.folder, self.count, self.faults = command, folder, 0, []

    def write(self, name, data):
        with open(os.path.join(self.folder, name), 'wb') as file:
            file.write(data)
        return name

    def expect(self, words, code, answers, stdin=b''):
        """Runs the command and compares the exit code and the lines that come out, without the reasons in them"""
        self.count += 1
        try:
            done = subprocess.run([*self.command, *words], input=stdin, capture_output=True, timeout=SECONDS,
                                  cwd=self.folder)
            what = done.returncode, [short(line) for line in done.stdout.decode('utf-8').split('\n')[:-1]]
            if done.returncode == 2 and not done.stderr:
                what = 'the exit code is 2, and nothing says why'
        except subprocess.TimeoutExpired:
            what = 'it takes more than %d seconds' % SECONDS
        except ValueError:
            what = 'its answer is no JSON: %r' % done.stdout[:100]
        if what != (code, answers):
            self.faults.append('with the arguments %s: %s and not %s' % (
                ' '.join(os.path.basename(word) or repr(word) for word in words) or 'left out', what, (code, answers)))


def check(command, examples):
    """The number of checks, and a line for each one that comes out wrong"""
    tree, findings = (os.path.join(examples, name) for name in ('tree.utef', 'findings.utef'))
    with open(tree, 'rb') as file:
        stream = file.read()
    with open(tree + '.data', 'rb') as file:
        data = file.read()
    image = data[:json.loads(stream.splitlines()[0])['image']['size']]
    with tempfile.TemporaryDirectory() as folder:
        checks = Checks(command, folder)
        write, expect = checks.write, checks.expect
        good = write('good.utef', changes(bytes='00'))
        write('whole.utef', stream)
        write('whole.utef.data', data)
        # Arguments
        for words in ([], ['--data'], ['--other', good], [good, good], ['--tree', tree], [good, '--tree'], [''],
                      ['--tree', tree, '--tree', tree, good], ['--no-image', '--image', tree + '.data', good]):
            expect(words, 2, [])
        for words in ([good], ['--no-image', good]):
            expect(words, 0, ['changes'])
        # Files that can't be read
        refused, empty = (os.path.join(examples, name) for name in ('refused/no_end.utef', 'no_image.utef'))
        for words in (['none.utef'], ['.'], ['--tree', 'none.utef', good], ['--image', 'none', good],
                      ['--list', 'none', good], ['--many', 'none'], ['--image', '.', good], ['--list', '.', good],
                      ['--tree', '.', good], ['--tree', good, good], ['--tree', empty, good], ['--tree', refused, good],
                      ['--tree', write('nothing', b''), good], ['--image', good, '--tree', tree, good]):
            expect(words, 2, [])
        # Files without a stream in them, with many, and with something behind them
        expect(['nothing'], 0, [])
        expect([write('three.utef', changes(bytes='00') * 3)], 0, ['changes'] * 3)
        expect([write('bad.utef', changes(bytes='00') + changes() + changes(bytes='00'))], 1,
               ['changes', 'no', 'changes'])
        expect([write('behind.utef', changes(bytes='00') + b'more')], 0, ['changes', 'behind'])
        # The data file: beside the stream or not, and with other bytes
        write('tree.utef', stream)
        expect(['tree.utef'], 1, ['no'])
        expect(['whole.utef'], 0, ['tree'])
        expect(['--data', 'whole.utef.data', 'tree.utef'], 0, ['tree'])
        for name, content in (('short', data[:-1]), ('long', data + b'\0'), ('other', data[:-1] + b'\1'),
                              ('no-data', b''), ('only-image', image), ('other-image', b'\1' + data[1:])):
            expect(['--data', write(name, content), 'tree.utef'], 1, ['no'])
        for name in ('.', 'none'):
            expect(['--data', name, 'tree.utef'], 1, ['no'])
        first, *lines = [json.loads(line) for line in stream.splitlines()]
        smaller = dict(first, data={'sha256': hashlib.sha256(data[:-1]).hexdigest(), 'size': len(data) - 1})
        expect(['--data', 'short', write('smaller.utef', dump(smaller, *lines))], 1, ['no'])
        smaller['data'] = {'sha256': hashlib.sha256(image[:-1]).hexdigest(), 'size': len(image) - 1}
        expect(['--data', write('part', image[:-1]), write('smaller.utef', dump(smaller, *lines))], 1, ['no'])
        expect(['--data', 'none', good], 0, ['changes'])  # Nothing names it
        # The image that is held: that of the tree, a file, or none
        write('image', image)
        write('no-image', image[1:] + image[:1])
        for words in (['--tree', 'whole.utef'], ['--image', 'image'], ['--image', 'image', '--tree', 'whole.utef'],
                      ['--no-image'], ['--no-image', '--list', good]):
            expect([*words, findings], 0, ['findings'])
        # Without an image nobody can tell if the tree is the right one
        expect(['--no-image', '--tree', 'whole.utef', findings], 1, ['no'])
        # Only with both it can tell if the item of a change is there
        write('lost.utef', dump(
            {'kind': 'start', 'format': 'utef', 'version': 1, 'content': 'changes', 'image': first['image']},
            {'kind': 'change', 'do': 'keep', 'item': {'type': 'file', 'place': [{'at': 1, 'size': 1}]}},
            {'kind': 'end'}))
        for words in ([], ['--image', 'image'], ['--no-image'], ['--no-image', '--tree', 'whole.utef']):
            expect([*words, 'lost.utef'], 0, ['changes'])
        expect(['--tree', 'whole.utef', 'lost.utef'], 1, ['no'])
        expect(['--image', 'no-image', findings], 1, ['no'])
        expect(['--image', 'no-image', '--tree', 'whole.utef', findings], 2, [])
        # The list that an outcome answers: its hash counts only for a reader that holds it, and only if it is there
        for form, sha256, is_right in (
                ('text', None, True), ('text', LIST, True), ('text', hashlib.sha256(LIST).digest(), False),
                ('utef', None, True), ('utef', LIST, False), ('text', b'', False)):
            says = {'form': form, **({'sha256': hashlib.sha256(sha256).hexdigest()} if sha256 is not None else {})}
            start = {'kind': 'start', 'format': 'utef', 'version': 1, 'content': 'outcome', 'program': 'x',
                     'program_version': '1', 'image': first['image'], 'list': says}
            write('outcome.utef', dump(start, {'kind': 'end', 'exit': 'wrong-list', 'exit_code': 1}))
            expect(['outcome.utef'], 0, ['outcome'])
            expect(['--list', write('list', LIST), 'outcome.utef'], int(not is_right),
                   ['outcome' if is_right else 'no'])
        # Many files
        names = '\n'.join([good, 'none.utef', '.', 'bad.utef', '', 'nothing', 'a\0b', 'behind.utef']).encode()
        answers = ['changes', '', '', '', 'changes', 'no', 'changes', '', '', '', '', 'changes', 'behind', '']
        expect(['--many', write('names', names)], 0, answers)
        expect(['--many', write('names', names + b'\n')], 0, answers)
        expect(['--many', 'nothing'], 0, [])
        # Payloads: a pipe has no folder for them, and no data file beside it
        named = changes(file='a')
        expect([write('named.utef', named)], 0, ['changes'])
        if os.name == 'posix':
            expect(['/dev/stdin'], 1, ['no'], named)
            expect(['/dev/stdin'], 0, ['changes'], changes(bytes='00'))
            expect(['/dev/stdin'], 1, ['no'], stream)
            expect(['/dev/stdin'], 1, ['no'], b'{"file":"a.bin"}\n')  # A line that doesn't say what it is
            expect(['--data', 'whole.utef.data', '/dev/stdin'], 0, ['tree'], stream)
            os.mkfifo(os.path.join(folder, 'pipe'))  # Nobody writes into it, so opening it must not wait
            expect(['--data', 'pipe', 'tree.utef'], 1, ['no'])
            os.symlink('whole.utef.data', os.path.join(folder, 'link'))
            expect(['--data', 'link', 'tree.utef'], 0, ['tree'])
        # An answer that is longer than any piece
        start, change, end = changes().splitlines()
        change = dict(json.loads(change), do='remove',
                      item={'guid': '000000A1-1111-4111-8111-0000000000A1', 'which': 'all'})
        write('long.utef', dump(json.loads(start), *[change] * 20000, json.loads(end)))
        expect(['--tree', 'whole.utef', 'long.utef'], 0, ['changes'])
        return checks.count, checks.faults


def main():
    command, *words = sys.argv[1:] or sys.exit(__doc__)
    count, faults = check([os.path.abspath(command) if os.path.exists(command) else command, *words], EXAMPLES)
    print('\n'.join([*faults, '%d checks of the command, %d wrong' % (count, len(faults))]))
    sys.exit(bool(faults))


if __name__ == '__main__':
    main()
