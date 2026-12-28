# SPDX-License-Identifier: BSD-2-Clause
"""Files with every short order of good and bad lines, which show where a reader sees a stream begin and end, and what
is refused with it. run.py makes them, and gives their names to a command all at once."""
import itertools
import os

MOST = 2 ** 20  # Bytes in a line
DEEP = b',"x-a":' + b'[' * 64 + b']' * 64
LONG = b',"x-a":""' + b' ' * MOST


def start(more=b'', version=b'1', kind=b'"start"'):
    return (b'{"kind":%s,"format":"utef","version":%s,"content":"run","program":"x","program_version":"1"%s}'
            % (kind, version, more))


def end(more=b'', result=b'"done"', kind=b'"end"'):
    return b'{"kind":%s,"exit":%s,"exit_code":0%s}' % (kind, result, more)


# Classes of lines, each with some that belong to it. The first one stands for all of them in the longer orders
LINES = {
    'start': [start(), start(kind=b'"\\u0073tart"'), start(b',"x-a":1'), start().replace(b':', b' :\t')],
    # Its value is wrong, but it says what it is, so it begins a stream that is refused
    'bad start': [start(version=b'2'), b'{"kind":"start"}', start(version=b'"1"'), start(b',"plan":true')],
    'end': [end(), end(b',"x-a":1'), end(kind=b'"\\u0065nd"')],
    'bad end': [end(result=b'"no-such-exit"'), b'{"kind":"end"}', end(result=b'null')],
    'line': [b'{"kind":"message","level":"info","code":"x","text":"start"}', b'{"kind":"module","id":1,"role":"main"}'],
    'bad line': [b'{"kind":"item"}', b'{}', b'{"Kind":"start"}', b'{"kind":"Start"}', b'{"kind":"END"}',
                 b'{"kind":"end "}', b'{"kind":["start"]}', b'{"kind":{"kind":"end"}}', b'{"kind":null}',
                 b'{"x-kind":"end"}'],
    # Nobody can trust what it says, so it is neither a start nor an end
    'no JSON': [start(version=b'1e2'), end(b',"x-a":-1'), start(b',"kind":"start"'), end(b',"kind":"end"'),
                start(b',"x-a":"\xff"'), end(b',"x-a":"\t"'), start(DEEP), end(DEEP), start(LONG), end(LONG),
                start(b','), b'{{"kind":"end"}}', b'{"kind":"start"}{"kind":"end"}'],
    # It doesn't begin with {, doesn't end with }, or has a carriage return
    'no line': [b'x', b'', b' ', b'null', b'[]', b'{', b'}', end()[:-1], end()[1:], end() + b']', end() + b',',
                end() + b' ',
                b' ' + end(), b'\t' + end(), b'\xef\xbb\xbf' + start(), start() + b'\r', b'\r' + end(), end(b'\r'),
                b'{"kind":"message","level":"info","code":"x","text":"\r"}', b'\x00', end() + b'\x00', b'\xff']}


def says_of(classes):
    """What has to come out for lines of these classes"""
    said, is_open, is_good = [], False, True
    for one in classes:
        is_start = one in ('start', 'bad start')
        if not is_open and not is_start:
            return said + [{'behind': True}] if said else [{'accepted': False}]
        if is_open and (is_start or one == 'no line'):
            return said + [{'accepted': False}]
        if is_start:
            is_open, is_good = True, one == 'start'
        elif one in ('end', 'bad end'):
            is_good = is_good and one == 'end'
            said.append({'accepted': True, 'content': 'run'} if is_good else {'accepted': False})
            is_open = False
        else:
            is_good = is_good and one == 'line'
    return said + [{'accepted': False}] if is_open else said


def orders():
    """The lines of each file with their classes, and whether the last one ends with a line feed"""
    for count in range(5):
        for classes in itertools.product(LINES, repeat=count):
            yield [(one, LINES[one][0]) for one in classes], True
            if 0 < count < 4:
                yield [(one, LINES[one][0]) for one in classes], False
    first, last, line = ((name, LINES[name][0]) for name in ('start', 'end', 'line'))
    for name, texts in LINES.items():
        for one in ((name, text) for text in texts):
            for order in ([one], [one, first, last], [one, line, last], [first, one], [first, one, line, last],
                          [first, one, first, last], [first, one, last, first, last], [first, last, one],
                          [first, last, one, first, last], [first, last, one, last, first, last]):
                yield order, True
    # Runs with the same module: nothing of a stream lasts longer than it does
    yield [first, ('line', LINES['line'][1]), last] * 3, True


def write(folder, _examples, _):
    """Writes the files and one with their names, and returns an entry for that one like those of vectors.json"""
    inside, says = os.path.join(folder, 'segments'), []
    os.mkdir(inside)
    paths = []
    for number, (lines, is_whole) in enumerate(orders()):
        data = b'\n'.join(text for _, text in lines) + (b'\n' if lines and is_whole else b'')
        classes = [name for name, _ in lines]
        if not is_whole:
            classes[-1] = 'no line'
        paths.append(os.path.join(inside, '%d.utef' % number))
        with open(paths[-1], 'wb') as file:
            file.write(data)
        says += [*says_of(classes), None]
    path = os.path.join(folder, 'segments.txt')
    with open(path, 'w', encoding='utf-8', newline='\n') as file:
        file.writelines(one + '\n' for one in paths)
    return {path: {'many': True, 'says': says}}
