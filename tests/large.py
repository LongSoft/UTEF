# SPDX-License-Identifier: BSD-2-Clause
"""Streams at a limit, and one step over it. They are too large to keep, so run.py makes them when it needs them."""
import json
import os

LINE_BYTES = 2 ** 20      # Of one line, without its line feed
STREAM_LINES = 10 ** 6    # Of one stream
STREAM_BYTES = 2 ** 28    # Of one stream, with its line feeds
FIND_BYTES = 2 ** 20      # That all patches of a stream look for
PATCH_BYTES = 4096        # That one patch looks for
PATCHES = 64              # Of one change
ALL_PATCHES = 4096        # Of one stream
FIELD = ',"x-%06d":0'     # A field that every reader skips


def lines_of(folder, name):
    with open(os.path.join(folder, name), 'rb') as f:
        return f.read().splitlines()


def long_line(folder, over):
    """A message with so many fields that its line has the most bytes that one can have"""
    lines = lines_of(folder, 'findings.utef')
    room = LINE_BYTES + over - len(lines[3])
    size = len(FIELD % 0)
    count = room // size - 1
    last = ',"x-%s":0' % ('z' * (room - count * size - len(',"x-":0')))
    fields = ''.join(FIELD % i for i in range(count)) + last
    lines[3] = lines[3][:-1] + fields.encode('ascii') + b'}'
    assert len(lines[3]) == LINE_BYTES + over
    return lines


def many_lines(folder, over):
    """An outcome with as many notes as fit into a stream"""
    *before, end = lines_of(folder, 'outcome_no_room.utef')
    return before + [b'{"kind":"note","text":"x"}'] * (STREAM_LINES + over - len(before) - 1) + [end]


def many_bytes(folder, over):
    """Findings with as many bytes as a stream can have, most of them spaces in messages"""
    start, *_, end = lines_of(folder, 'findings.utef')
    message = b'{"kind":"message","level":"info","code":"x","text":"x"%s}'
    room = STREAM_BYTES + over - len(start) - len(end) - 2
    sizes = [LINE_BYTES] * (room // (LINE_BYTES + 1) - 1)
    room -= len(sizes) * (LINE_BYTES + 1)
    sizes += [room // 2 - 1, room - room // 2 - 1]
    lines = [start, *(message % (b' ' * (size - len(message % b''))) for size in sizes), end]
    assert sum(map(len, lines)) + len(lines) == STREAM_BYTES + over
    return lines


def with_patches(folder, *of_changes):
    """A list with several changes instead of its only patch, each with these patches"""
    lines = lines_of(folder, 'changes_done.utef')
    changes = [dict(json.loads(lines[3]), patches=patches) for patches in of_changes]
    texts = [json.dumps(one, ensure_ascii=False, separators=(',', ':')).encode('utf-8') for one in changes]
    return lines[:3] + texts + lines[4:]


def long_patches(folder, over):
    """A list whose patches look for as many bytes as those of a stream can"""
    whole = [{'find': 'ab' * PATCH_BYTES, 'write': '00'}] * PATCHES
    more = [[{'find': 'ab' * over, 'write': '00'}]] if over else []
    return with_patches(folder, *[whole] * (FIND_BYTES // PATCH_BYTES // PATCHES), *more)


def many_patches(folder, over):
    """A list with as many patches as a stream can have"""
    patch = {'offset': 0, 'write': '..'}
    return with_patches(folder, *[[patch] * PATCHES] * (ALL_PATCHES // PATCHES), *[[patch]] * over)


STREAMS = {'long_line': ('findings.utef', long_line), 'many_lines': ('outcome_no_room.utef', many_lines),
           'many_bytes': ('findings.utef', many_bytes), 'long_patches': ('changes_done.utef', long_patches),
           'many_patches': ('changes_done.utef', many_patches)}
CHANGES = {'long_patches': FIND_BYTES // PATCH_BYTES // PATCHES, 'many_patches': ALL_PATCHES // PATCHES}


def said_of(name, says):
    """What has to come out for the stream at the limit: that of the example it is made from, with its new lines"""
    if name == 'many_bytes':
        return [dict(says[0], found=[])]
    if name not in CHANGES:
        return says
    more = CHANGES[name] - 1
    found = []
    for one in says[0]['found']:
        times = range(more + 1) if one['line'] == 4 else [more if one['line'] > 4 else 0]
        found += [dict(one, line=one['line'] + i) for i in times]
    return [dict(says[0], found=found)]


def write(folder, examples, vectors):
    """Writes the streams into a folder, and returns entries for them like those of vectors.json"""
    entries = {}
    for name, (example, make) in STREAMS.items():
        for over in (0, 1):
            path = os.path.join(folder, name + ('_over_limit' if over else '_at_limit') + '.utef')
            with open(path, 'wb') as f:
                f.write(b'\n'.join(make(examples, over)) + b'\n')
            says = [{'accepted': False}] if over else said_of(name, vectors[example]['says'])
            entries[path] = dict(vectors[example], says=says)
    return entries
