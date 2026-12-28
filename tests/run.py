# SPDX-License-Identifier: BSD-2-Clause
"""Asks the implementations what they say about the examples: python3 -I tests/run.py [IMPLEMENTATION...]

Each has a line in COMMANDS. One that is not built is left out, unless it is named. Exits with 1 if one is wrong.
Beside the examples it asks about the streams of large.py, which it makes in a temporary folder."""
import concurrent.futures
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXAMPLES = os.path.join(ROOT, 'examples')
COMMANDS = {'python': [sys.executable, '-I', 'python/utef-check.py'], 'cpp': ['cpp/build/utef-check'],
            'rust': ['rust/target/release/utef-check'], 'go': ['go/utef-check'],
            'typescript': ['node', 'typescript/utef-check.ts'], 'c': ['c/build/utef-check']}
SECONDS = 20  # The longest that one file may take
KNOWN = {'accepted', 'content', 'items', 'found', 'reason', 'behind'}
sys.path.insert(0, os.path.join(ROOT, 'tests'))  # With -I the folder of the script isn't there
import large  # noqa: E402


def files():
    """The names of all examples, as vectors.json has them"""
    found = (os.path.relpath(os.path.join(folder, name), EXAMPLES).replace(os.sep, '/')
             for folder, _, names in os.walk(EXAMPLES) for name in names)
    return {name for name in found if name.endswith('.utef')}


def command_of(name):
    """The words that start an implementation. Exits if there is none"""
    if name not in COMMANDS:
        sys.exit('There is no implementation %s, only %s' % (name, ', '.join(COMMANDS)))
    *before, file = COMMANDS[name]
    if not os.path.exists(os.path.join(ROOT, file)):
        sys.exit('%s is not built: %s is missing' % (name, file))
    return [*before, os.path.join(ROOT, file)]


def options_of(vector):
    """The options that an entry of vectors.json asks for"""
    options = [word for option in ('data', 'tree', 'image', 'list') if option in vector
               for word in ('--' + option, os.path.join(EXAMPLES, vector[option]))]
    return options + (['--no-image'] if vector.get('no-image') else [])


def short(said):
    """An answer without the texts, in which implementations can differ"""
    return [{'behind': True} if 'behind' in line else {field: line[field] for field in line if field != 'reason'}
            for line in said]


def wrong(command, name, vector):
    """What is wrong with the answer about this file, or '' if nothing is"""
    try:
        done = subprocess.run([*command, *options_of(vector), os.path.join(EXAMPLES, name)], capture_output=True,
                              timeout=SECONDS)
        said = [json.loads(line) for line in done.stdout.decode('utf-8').splitlines()]
    except subprocess.TimeoutExpired:
        return 'it takes more than %d seconds' % SECONDS
    except ValueError:
        return 'its answer is no JSON: %r' % done.stdout[:100]
    if done.returncode not in (0, 1):
        return 'the exit code is %d: %s' % (done.returncode, done.stderr.decode('utf-8', 'replace').strip()[-200:])
    if any(type(line) is not dict or set(line) - KNOWN for line in said):
        return 'it has a line or a field that is not in tests/README.md'
    if short(said) != vector['says']:
        return 'it says %s and not %s' % (json.dumps(said)[:300], json.dumps(vector['says']))
    is_good = all(line.get('accepted', True) for line in said)
    return '' if done.returncode == (not is_good) else 'the exit code is %d' % done.returncode


def faults_of(name, vectors):
    """Prints how many files an implementation gets right, and returns a line for each other one"""
    command = command_of(name)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        answers = list(pool.map(lambda one: wrong(command, *one), vectors.items()))
    bad = [(file, answer) for file, answer in zip(vectors, answers) if answer]
    print('%-10s %d right, %d wrong' % (name, answers.count(''), len(bad)))
    return ['%s, %s: %s' % (name, *one) for one in bad]


def main():
    with open(os.path.join(ROOT, 'tests', 'vectors.json'), encoding='utf-8') as f:
        vectors = json.load(f)
    faults = ['%s is not in both examples/ and vectors.json' % name for name in sorted(files() ^ set(vectors))]
    names = sys.argv[1:] or [name for name, command in COMMANDS.items()
                             if os.path.exists(os.path.join(ROOT, command[-1]))]
    with tempfile.TemporaryDirectory() as folder:
        vectors.update(large.write(folder, EXAMPLES, vectors))
        for name in names:
            faults += faults_of(name, vectors)
    if not names:
        faults.append('No implementation is built')
    print('\n'.join(faults or ['Nothing is wrong']))
    sys.exit(bool(faults))


if __name__ == '__main__':
    main()
