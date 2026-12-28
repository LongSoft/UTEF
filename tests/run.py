# SPDX-License-Identifier: BSD-2-Clause
"""Asks the implementations what they say about the examples: python3 -I tests/run.py [IMPLEMENTATION...]

Each has a line in COMMANDS. One that is not built is left out, unless it is named. Exits with 1 if one is wrong.
A program can also end in .exe, and lie in a folder Release or Debug, as some build systems do it.
Beside the examples it asks about streams that the scripts in MAKERS make in a temporary folder, and commands.py asks
what the command does with its arguments and files. Where there is /dev/stdin, the streams come through a pipe too."""
import concurrent.futures
import itertools
import json
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXAMPLES = os.path.join(ROOT, 'examples')
COMMANDS = {'python': [sys.executable, '-I', 'python/utef-check.py'], 'cpp': ['cpp/build/utef-check'],
            'rust': ['rust/target/release/utef-check'], 'go': ['go/utef-check'],
            'typescript': ['node', 'typescript/utef-check.ts'], 'c': ['c/build/utef-check']}
SECONDS = 20  # The longest that one file may take
SECONDS_FOR_MANY = 60  # And a list of files. A virus scanner can look at each of them when it is first opened
MOST_PIPED_BYTES = 2 ** 24  # Without those that are there for their size
KNOWN = {'accepted', 'content', 'items', 'found', 'reason', 'behind'}
sys.path.insert(0, os.path.join(ROOT, 'tests'))  # With -I the folder of the script isn't there
import commands  # noqa: E402
import forms  # noqa: E402
import large  # noqa: E402
import names  # noqa: E402
import rules  # noqa: E402
import search  # noqa: E402
import segments  # noqa: E402
import syntax  # noqa: E402
import together  # noqa: E402

MAKERS = [large, segments, syntax, names, forms, together, rules, search]


def files():
    """The names of all examples, as vectors.json has them"""
    found = (os.path.relpath(os.path.join(folder, name), EXAMPLES).replace(os.sep, '/')
             for folder, _, names in os.walk(EXAMPLES) for name in names)
    return {name for name in found if name.endswith('.utef')}


def missing_names():
    """The files that the table of the text names, and that aren't there"""
    with open(os.path.join(ROOT, 'spec', 'utef.md'), encoding='utf-8') as f:
        rows = [row for row in f.read().split('\n## Tests\n')[1].splitlines() if row.startswith('|')]
    there = {os.path.basename(name) for name in files()}
    return sorted(set(re.findall(r'\b([a-z0-9_]+\.utef)\b', ' '.join(rows))) - there)


def made(folder, vectors):
    """Writes the files that are made anew each time into a folder, and returns entries for them"""
    return {path: entry for maker in MAKERS for path, entry in maker.write(folder, EXAMPLES, vectors).items()}


def built(name):
    """The path of what an implementation runs, or None. If it is there in several forms, the newest one counts"""
    folder, file = os.path.split(os.path.join(ROOT, COMMANDS[name][-1]))
    places = (os.path.join(folder, kind, file + end) for kind in ('', 'Release', 'Debug') for end in ('', '.exe'))
    return max(filter(os.path.isfile, places), key=os.path.getmtime, default=None)


def command_of(name):
    """The words that start an implementation. Exits if there is none"""
    if name not in COMMANDS:
        sys.exit('There is no implementation %s, only %s' % (name, ', '.join(COMMANDS)))
    *before, file = COMMANDS[name]
    if not built(name):
        sys.exit('%s is not built: %s is missing' % (name, file))
    return [*before, built(name)]


def options_of(vector):
    """The options that an entry of vectors.json asks for"""
    options = [word for option in ('data', 'tree', 'image', 'list') if option in vector
               for word in ('--' + option, os.path.join(EXAMPLES, vector[option]))]
    return options + ['--' + word for word in ('no-image', 'many') if vector.get(word)]


def names_file(line):
    """Whether a line of a stream is a change whose data are in a file"""
    try:
        line = json.loads(line)
    except (ValueError, RecursionError):
        return False
    return type(line) is dict and line.get('kind') == 'change' and 'file' in line


def through_pipe(name, vector):
    """The entry for the same bytes from a pipe. It has no folder, so the data file has to be named, and a list that
    names a file is refused. None if the file can't be asked about like that"""
    path = os.path.join(EXAMPLES, name)
    if vector.get('many') or os.path.getsize(path) > MOST_PIPED_BYTES:
        return None
    says, stream = list(vector['says']), -1
    with open(path, 'rb') as f:
        for row, line in enumerate(f):
            stream += line.startswith(b'{"kind":"start"') or row == 0
            if b'"file"' in line and stream < len(says) and says[stream].get('accepted') and names_file(line):
                says[stream] = {'accepted': False}
    data = {'data': path + '.data'} if 'data' not in vector and os.path.exists(path + '.data') else {}
    return dict(vector, says=says, piped=True, **data)


def short(said):
    """An answer without the texts, in which implementations can differ. An empty line stays None"""
    return [line
            and ({'behind': True} if 'behind' in line else {field: line[field] for field in line if field != 'reason'})
            for line in said]


def difference(said, wanted, path):
    """Says where an answer begins to be another one, and what the stream there is about, if its program tells it"""
    pairs = itertools.zip_longest(said, short(said), wanted)
    at, (whole, _, right) = next((at, pair) for at, pair in enumerate(pairs) if pair[1] != pair[2])
    if None in wanted:
        with open(path, encoding='utf-8') as f:
            path = f.read().splitlines()[wanted[:at].count(None)]
        with open(path, 'rb') as f:
            return 'about %r it says %s and not %s' % (f.read()[:1000], json.dumps(whole)[:300], json.dumps(right))
    if len(wanted) == 1:
        return 'it says %s and not %s' % (json.dumps(whole)[:300], json.dumps(right)[:300])
    with open(path, 'rb') as f:
        starts = [line for line in f if line.startswith(b'{"kind":"start"')]
    about = re.search(rb'"program":"((?:[^"\\\\]|\\\\.)*)"', starts[at]) if at < len(starts) else None
    return 'about stream %d%s it says %s and not %s' % (
        at + 1, ' (%s)' % about.group(1).decode('utf-8', 'replace') if about else '', json.dumps(whole)[:300],
        json.dumps(right)[:300])


def wrong(command, name, vector):
    """What is wrong with the answer about this file, or '' if nothing is"""
    path, seconds = os.path.join(EXAMPLES, name), SECONDS_FOR_MANY if vector.get('many') else SECONDS
    try:
        with open(path if vector.get('piped') else os.devnull, 'rb') as f:
            done = subprocess.run([*command, *options_of(vector), '/dev/stdin' if vector.get('piped') else path],
                                  input=f.read(), capture_output=True, timeout=seconds)
        said = [json.loads(line) if line else None for line in done.stdout.decode('utf-8').splitlines()]
    except subprocess.TimeoutExpired:
        return 'it takes more than %d seconds' % seconds
    except ValueError:
        return 'its answer is no JSON: %r' % done.stdout[:100]
    if done.returncode not in (0, 1):
        return 'the exit code is %d: %s' % (done.returncode, done.stderr.decode('utf-8', 'replace').strip()[-200:])
    if any(type(line) is not dict or set(line) - KNOWN for line in said if line is not None or not vector.get('many')):
        return 'it has a line or a field that is not in tests/README.md'
    if short(said) != vector['says']:
        return difference(said, vector['says'], path)
    is_good = vector.get('many') or all(line.get('accepted', True) for line in said)
    return '' if done.returncode == (not is_good) else 'the exit code is %d' % done.returncode


def faults_of(name, vectors):
    """Prints how many files an implementation gets right, and returns a line for each other one"""
    command, asked = command_of(name), list(vectors.items())
    if os.path.exists('/dev/stdin'):
        asked += [(file, piped) for file, vector in vectors.items() for piped in [through_pipe(file, vector)] if piped]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        checked = pool.submit(commands.check, command, EXAMPLES)
        answers = list(pool.map(lambda one: wrong(command, *one), asked))
        count, faults = checked.result()
    bad = [(os.path.basename(file) + (' through a pipe' if vector.get('piped') else ''), answer)
           for (file, vector), answer in zip(asked, answers) if answer]
    print('%-10s %d files right, %d wrong; %d checks of the command right, %d wrong' % (
        name, answers.count(''), len(bad), count - len(faults), len(faults)))
    return ['%s, %s: %s' % (name, *one) for one in bad] + ['%s %s' % (name, fault) for fault in faults]


def main():
    with open(os.path.join(ROOT, 'tests', 'vectors.json'), encoding='utf-8') as f:
        vectors = json.load(f)
    faults = ['%s is not in both examples/ and vectors.json' % name for name in sorted(files() ^ set(vectors))]
    faults += ['%s is in the table of the text, and not in examples/' % name for name in missing_names()]
    asked = sys.argv[1:] or [name for name in COMMANDS if built(name)]
    with tempfile.TemporaryDirectory() as folder:
        vectors.update(made(folder, vectors))
        for name in asked:
            faults += faults_of(name, vectors)
    if not asked:
        faults.append('No implementation is built')
    print('\n'.join(faults or ['Nothing is wrong']))
    sys.exit(bool(faults))


if __name__ == '__main__':
    main()
