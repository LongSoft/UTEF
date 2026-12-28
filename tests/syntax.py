# SPDX-License-Identifier: BSD-2-Clause
"""Streams that show what JSON a line can have. run.py makes them, as some have bytes that are no text.

Each piece stands in a stream of its own, in a field that every reader skips, so nothing else in it can be wrong."""
import json
import os

START = {'kind': 'start', 'format': 'utef', 'version': 1, 'content': 'run', 'program_version': '1'}
END = b'{"kind":"end","exit":"done","exit_code":0}'
LINE = b'{"kind":"message","level":"info","code":"x","text":"x","x-a":%s}'
DEPTH = 64  # Objects and lists in each other, with the one of the line


def u(*points):
    """Escapes of UTF-16 units"""
    return b''.join(b'\\u%04x' % point for point in points)


def nested(depth):
    """Objects and lists in each other. The line around them is one more"""
    return b'[{"a":' * (depth // 2) + b'[' * (depth % 2) + b']' * (depth % 2) + (b'}]' * (depth // 2))


# Characters at each border of the four lengths in UTF-8, and lines ends of Unicode that end no line here
CHARACTERS = '\x7f\x80\x85\u07ff\u0800\u2028\u2029\ud7ff\ue000\ufeff\uffff\U00010000\U0001f600\U0010ffff'

# An object with so many fields that a reader may look for one that is there twice in another way
MANY = b'{%s%%s}' % b','.join(b'"%d":0' % field for field in range(300))

TAKEN = [
    b'0', b'9007199254740991', b'true', b'false', b'null', b'""', b'[]', b'{}', b'[[],{}]', b'[0,"",null]',
    b' \t1\t ', b' [ 1 ,\t2 ] ', b' { "a" : 1 , "b"\t:\t[ ] } ', b'{"a":{"a":{"a":1}},"b":{"a":1}}', b'{"":1}',
    b'"\\"\\\\\\/\\b\\f\\n\\r\\t"', b'"' + u(0x0, 0x1f, 0x41, 0xe9, 0x20ac, 0xd7ff, 0xe000, 0xffff) + b'"',
    b'"\\u00e9\\u00E9\\uFfFf"', b'"' + u(0xd800, 0xdc00, 0xd83d, 0xde00, 0xdbff, 0xdfff) + b'"',
    b'"\\\\ud800"', b'"/* no comment */ // , ] }"', ('"%s"' % CHARACTERS).encode('utf-8'),
    ('{"%s":1}' % CHARACTERS).encode('utf-8'), nested(DEPTH - 1),
    MANY % b'']

REFUSED = [
    # Numbers
    b'-1', b'-0', b'+1', b'1.0', b'1.', b'.5', b'1e2', b'1E2', b'1e+2', b'1e-2', b'00', b'01', b'9007199254740992',
    b'18446744073709551616', b'1' + b'0' * 400, b'0x1', b'1_000', b'1a', b'1\x00', b'--1', b'-',
    # Words
    b'NaN', b'Infinity', b'-Infinity', b'undefined', b'tru', b'truee', b'True', b'TRUE', b'nul', b'Null', b'fals',
    # Strings
    b'"', b'"a', b'"a\\"', b"'a'", b'"\\', b'"\\x41"', b'"\\a"', b'"\\U0041"', b'"\\\'"', b'"\\0"',
    b'"\\u"', b'"\\u12"', b'"\\u123"', b'"\\u12g4"', b'"\\u 123"', b'"\\u+123"', b'"\\u-123"', b'"\\u12', b'"\\u',
    # Halves of a character
    b'"' + u(0xd800) + b'"', b'"' + u(0xdbff) + b'"', b'"' + u(0xdc00) + b'"', b'"' + u(0xdfff) + b'"',
    b'"' + u(0xd800) + b'a"', b'"' + u(0xd800) + b'\\n"', b'"' + u(0xd800, 0x41) + b'"',
    b'"' + u(0xd800, 0xe000) + b'"',
    b'"' + u(0xd800, 0xd800) + b'"', b'"' + u(0xdc00, 0xd800) + b'"', b'"' + u(0xd800) + b'\\u"',
    b'"' + u(0xd800) + b'\\udc"', b'"' + u(0xd800) + b'\\', b'"' + u(0xd800),
    # Lists and objects
    b'', b',', b':', b'[', b'[1', b'[1,', b'[1,]', b'[,1]', b'[,]', b'[1 2]', b'[1,,2]', b'[1}', b'[1:2]',
    b'{', b'{"a"', b'{"a":', b'{"a":1', b'{"a":1,', b'{"a":1,}', b'{,"a":1}', b'{"a"}', b'{"a",1}', b'{"a" 1}',
    b'{"a":}', b'{"a":1 "b":2}', b'{"a":1;"b":2}', b'{"a"::1}', b'{a:1}', b"{'a':1}", b'{1:1}', b'{null:1}', b'{[]:1}',
    b'{"a":1]', b'1 2', b'"a" "b"', b'"a":1', b'[]]', b'{}}', b'{}{}',
    # A field that is there twice
    b'{"a":1,"a":1}', b'{"a":1,"b":2,"a":3}', b'{"a":1,"\\u0061":2}', b'{"":1,"":1}', b'[{"b":{"a":1,"a":2}}]',
    b'{"\\ud83d\\ude00":1,"\xf0\x9f\x98\x80":2}', b'1,"x-a":1', b'1,"kind":"message"', b'1,"k\\u0069nd":"message"',
    MANY % b',"299":0', MANY % b',"0":0', MANY % b',"\\u0037":0', MANY % b',"300":0,"300":0',
    # White space of other languages, and comments
    b'\x0b1', b'\x0c1', b'\xc2\xa01', b'\xe2\x80\xa81', b'\xef\xbb\xbf1', b'\x001', b'/**/1', b'1//', b'1#',
    # No UTF-8: no first byte, a byte too few, a form that is too long, a half character, and behind the last one
    b'"\x80"', b'"\xbf"', b'"\xc0\x80"', b'"\xc1\xbf"', b'"\xf5\x80\x80\x80"', b'"\xff"', b'"\xfe"', b'"\xc2"',
    b'"\xc2a"',
    b'"\xc2\xc2"', b'"\xe2\x82"', b'"\xe2a\x82"', b'"\xe2\x82a"', b'"\xf0\x9f\x98"', b'"\xf0\x9f\x98a"',
    b'"\xf0\x9fa\x80"',
    b'"\xe0\x9f\xbf"', b'"\xf0\x8f\xbf\xbf"', b'"\xed\xa0\x80"', b'"\xed\xbf\xbf"', b'"\xf4\x90\x80\x80"', b'"\xe2\x82',
    b'\x80', b'{"\xff":1}',
    # Too deep
    nested(DEPTH), nested(3 * DEPTH), b'[' * 500000 + b']' * 500000]
# Every control character, as it is in a string
REFUSED += [b'"%c"' % code for code in range(0x20) if code not in (0x0a, 0x0d)]

# Whole lines, which begin and end as a line has to
LINES = [
    b'{}', b'{ }', b'{,}', b'{"kind"}', b'{"kind":}', b'{"kind":"message"}}', b'{{"kind":"message"}', b'{"a":1}{"b":2}',
    b'{"a":1},{"b":2}', b'{"a":1}]}', b'{[1]}', b'{"kind":"end","exit":"done","exit_code":0,}', b'{kind:"message"}',
    b'{"}',
    b'{"\xc2}', b'{"\xe0}', b'{"\xf0\x9f}',  # The line ends in the middle of a character
    b'{\x00}', b'{\xff}', b'{"kind":null}', b'{"kind":["message"]}', b'{"kind":{"message":1}}', b'{"kind":1}',
    b'{"kind":true}',
    b'{"kind":""}', b'{"Kind":"message"}', b'{"kind":"Message"}', b'{"kind":"message "}']


def stream(about, *lines):
    """A stream with these lines. Its program says what it is about, so that a wrong answer can be traced"""
    start = dict(START, program=str(about)[2:100] or 'nothing')
    texts = (json.dumps(start, separators=(',', ':')).encode('ascii'), *lines, END)
    return b''.join(text + b'\n' for text in texts)


def write(folder, _examples, _):
    """Writes the streams into a folder, and returns entries for them like those of vectors.json"""
    entries = {}
    for name, streams, says in (
            ('syntax_taken', [stream(piece, LINE % piece) for piece in TAKEN], {'accepted': True, 'content': 'run'}),
            ('syntax_refused',
             [stream(piece, LINE % piece) for piece in REFUSED] + [stream(line, line) for line in LINES],
             {'accepted': False})):
        path = os.path.join(folder, name + '.utef')
        with open(path, 'wb') as file:
            file.writelines(streams)
        entries[path] = {'says': [says] * len(streams)}
    return entries
