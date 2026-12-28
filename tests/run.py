# SPDX-License-Identifier: BSD-2-Clause
"""Asks the implementations what they say about the examples: python3 -I tests/run.py [IMPLEMENTATION...]

Each has a line in COMMANDS. One that is not built is left out, unless it is named. Exits with 1 if one is wrong."""
import concurrent.futures
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXAMPLES = os.path.join(ROOT, 'examples')
COMMANDS = {'python': [sys.executable, '-I', 'python/utef-check.py'], 'cpp': ['cpp/build/utef-check'],
            'rust': ['rust/target/release/utef-check'], 'go': ['go/utef-check']}
SECONDS = 20  # The longest that one file may take
KNOWN = {'accepted', 'content', 'items', 'reason', 'unsupported', 'behind'}


def files():
    """The names of all examples, as vectors.json has them"""
    found = (os.path.relpath(os.path.join(folder, name), EXAMPLES).replace(os.sep, '/')
             for folder, _, names in os.walk(EXAMPLES) for name in names)
    return {name for name in found if name.endswith('.utef')}


def wrong(command, name, vector):
    """What is wrong with the answer about this file, or '' if nothing is, or None if its content isn't supported"""
    options = [word for option in ('data', 'tree', 'image', 'list') if option in vector
               for word in ('--' + option, os.path.join(EXAMPLES, vector[option]))]
    options += ['--no-image'] if vector.get('no-image') else []
    try:
        done = subprocess.run([*command, *options, os.path.join(EXAMPLES, name)], capture_output=True, timeout=SECONDS)
        said = [json.loads(line) for line in done.stdout.decode('utf-8').splitlines()]
    except subprocess.TimeoutExpired:
        return 'it takes more than %d seconds' % SECONDS
    except ValueError:
        return 'its answer is no JSON: %r' % done.stdout[:100]
    if done.returncode not in (0, 1):
        return 'the exit code is %d: %s' % (done.returncode, done.stderr.decode('utf-8', 'replace').strip()[-200:])
    if any(type(line) is not dict or set(line) - KNOWN for line in said):
        return 'it has a line or a field that is not in tests/README.md'
    if any(line.get('unsupported') for line in said):
        return None
    short = [{'behind': True} if 'behind' in line else {field: line[field] for field in line if field != 'reason'}
             for line in said]
    if short != vector['says']:
        return 'it says %s and not %s' % (json.dumps(said)[:300], json.dumps(vector['says']))
    is_good = all(line.get('accepted', True) for line in said)
    return '' if done.returncode == (not is_good) else 'the exit code is %d' % done.returncode


def main():
    with open(os.path.join(ROOT, 'tests', 'vectors.json'), encoding='utf-8') as f:
        vectors = json.load(f)
    faults = ['%s is not in both examples/ and vectors.json' % name for name in sorted(files() ^ set(vectors))]
    names = sys.argv[1:] or [name for name, command in COMMANDS.items()
                             if os.path.exists(os.path.join(ROOT, command[-1]))]
    for name in names:
        if name not in COMMANDS:
            sys.exit('There is no implementation %s, only %s' % (name, ', '.join(COMMANDS)))
        command = [os.path.join(ROOT, word) if word == COMMANDS[name][-1] else word for word in COMMANDS[name]]
        if not os.path.exists(command[-1]):
            sys.exit('%s is not built: %s is missing' % (name, os.path.relpath(command[-1], ROOT)))
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            answers = list(pool.map(lambda one: wrong(command, *one), vectors.items()))
        bad = [(file, answer) for file, answer in zip(vectors, answers) if answer]
        print('%-7s %d right, %d wrong, %d of a content that it does not support'
              % (name, answers.count(''), len(bad), answers.count(None)))
        faults += ['%s, %s: %s' % (name, *one) for one in bad]
    print('\n'.join(faults) if faults else 'Nothing is wrong' if names else 'No implementation is built')
    sys.exit(bool(faults))


if __name__ == '__main__':
    main()
