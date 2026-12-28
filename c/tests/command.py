# SPDX-License-Identifier: BSD-2-Clause
"""Checks what the command does with its arguments and with files: python3 -I tests/command.py COMMAND EXAMPLES

The streams themselves are the matter of tests/run.py and of the unit tests. Exits with 1 if something is wrong."""
import json
import os
import subprocess
import sys
import tempfile

SHA = '0' * 64
CHECKS = {'right': 0, 'wrong': 0}


def dump(*lines):
    return ''.join(json.dumps(line, separators=(',', ':')) + '\n' for line in lines).encode()


def changes(**payload):
    return dump({'kind': 'start', 'format': 'utef', 'version': 1, 'content': 'changes'},
                {'kind': 'change', 'do': 'replace', 'item': {'region': 'bios'}, **payload}, {'kind': 'end'})


def expect(command, words, code, answers, stdin=b''):
    """Runs the command and compares the exit code and the lines that come out, without the reasons in them"""
    try:
        done = subprocess.run([command, *words], input=stdin, capture_output=True, timeout=20)
        said = []
        for line in done.stdout.decode().split('\n')[:-1]:
            one = json.loads(line) if line else {}
            said.append('' if not one else 'behind' if 'behind' in one else one.get('content', 'no'))
        what = (done.returncode, said)
        if (done.returncode == 2) != bool(done.stderr):
            what = 'words on the error output: %r' % done.stderr
    except subprocess.TimeoutExpired:
        what = 'it takes too long'
    if what == (code, answers):
        CHECKS['right'] += 1
    else:
        CHECKS['wrong'] += 1
        print('%s: %s and not %s' % (' '.join(words), what, (code, answers)))


def main():
    command, examples = (os.path.abspath(name) for name in sys.argv[1:])
    with tempfile.TemporaryDirectory() as folder:
        os.chdir(folder)

        def write(name, data):
            with open(name, 'wb') as file:
                file.write(data)
            return name

        def example(name):
            return os.path.join(examples, name)

        tree, findings = example('tree.utef'), example('findings.utef')
        good = write('good.utef', changes(bytes='00'))
        # Arguments
        for words in ([], ['--data'], ['--other', good], [good, good], ['--tree', tree], [good, '--tree'], [''],
                      ['--tree', tree, '--tree', tree, good], ['--no-image', '--image', tree + '.data', good]):
            expect(command, words, 2, [])
        for words in ([good], [good, '--no-image'], ['--no-image', '--no-image', good]):
            expect(command, words, 0, ['changes'])
        # Files that can't be read
        for words in (['none.utef'], ['.'], ['--tree', 'none.utef', good], ['--image', 'none', good],
                      ['--list', 'none', good], ['--many', 'none'], ['--image', '.', good], ['--tree', good, good],
                      ['--tree', example('no_image.utef'), good],
                      ['--tree', example('refused/no_end.utef'), good], ['--image', good, '--tree', tree, good]):
            expect(command, words, 2, [])
        # Files without a stream in them, with many, and with something behind them
        expect(command, [write('empty.utef', b'')], 0, [])
        expect(command, [write('three.utef', changes(bytes='00') * 3)], 0, ['changes'] * 3)
        expect(command, [write('bad.utef', changes(bytes='00') + changes() + changes(bytes='00'))], 1,
               ['changes', 'no', 'changes'])
        expect(command, [write('behind.utef', changes(bytes='00') + b'more')], 0, ['changes', 'behind'])
        # Data files
        with open(tree, 'rb') as file:
            write('tree.utef', file.read())
        with open(tree + '.data', 'rb') as file:
            data = file.read()
        expect(command, ['tree.utef'], 1, ['no'])
        expect(command, ['--data', tree + '.data', 'tree.utef'], 0, ['tree'])
        for name, content in (('short', data[:-1]), ('long', data + b'\0'), ('other', data[:-1] + b'\1'),
                              ('empty', b'')):
            expect(command, ['--data', write(name, content), 'tree.utef'], 1, ['no'])
        expect(command, ['--data', '.', 'tree.utef'], 1, ['no'])
        write('tree.utef.data', data)
        expect(command, ['tree.utef'], 0, ['tree'])
        # The image that is held: that of the tree, a file, or none
        expect(command, ['--tree', 'tree.utef', findings], 0, ['findings'])
        with open(tree, encoding='utf-8') as file:
            size = json.loads(file.readline())['image']['size']
        image, other = write('image', data[:size]), write('other-image', data[1:size + 1])
        expect(command, ['--image', image, findings], 0, ['findings'])
        expect(command, ['--image', other, findings], 1, ['no'])
        expect(command, ['--image', other, '--tree', 'tree.utef', findings], 2, [])
        # Many files
        names = '\n'.join([good, 'none.utef', '.', 'bad.utef', '', 'empty.utef', 'behind.utef'])
        answers = ['changes', '', '', '', 'changes', 'no', 'changes', '', '', '', 'changes', 'behind', '']
        expect(command, ['--many', write('names', names.encode())], 0, answers)
        expect(command, ['--many', write('names', names.encode() + b'\n')], 0, answers)
        expect(command, ['--many', 'empty.utef'], 0, [])
        # Payloads: a pipe has no folder for them, and no data file beside it
        named = write('named.utef', changes(file='a'))
        expect(command, [named], 0, ['changes'])
        if os.name == 'posix':
            with open(named, 'rb') as file:
                expect(command, ['/dev/stdin'], 1, ['no'], file.read())
            expect(command, ['/dev/stdin'], 0, ['changes'], changes(bytes='00'))
            os.mkfifo('pipe')  # Nobody writes into it, so opening it must not wait
            expect(command, ['--data', 'pipe', 'tree.utef'], 1, ['no'])
            os.symlink('tree.utef.data', 'link')
            expect(command, ['--data', 'link', 'tree.utef'], 0, ['tree'])
        # An answer that is longer than any piece
        lines = [{'kind': 'start', 'format': 'utef', 'version': 1, 'content': 'changes'}]
        lines += [{'kind': 'change', 'do': 'remove', 'item': {'guid': '000000A1-1111-4111-8111-0000000000A1',
                                                              'which': 'all'}}] * 20000
        write('many.utef', dump(*lines, {'kind': 'end'}))
        expect(command, ['--tree', 'tree.utef', 'many.utef'], 0, ['changes'])
        os.chdir(examples)  # Windows removes no folder that somebody is in
    print('The command: %(right)d checks are right, %(wrong)d wrong' % CHECKS)
    return CHECKS['wrong'] != 0


if __name__ == '__main__':
    sys.exit(main())
