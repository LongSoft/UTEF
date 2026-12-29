# SPDX-License-Identifier: BSD-2-Clause
"""Says what utef.py makes of the streams in a file, in the form that tests/README.md describes"""
import argparse
import hashlib
import json
import os
import stat
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import utef  # noqa: E402  It lies beside this file, where python3 -I doesn't look


class Once(argparse.Action):
    """An option that can't be there twice"""
    def __call__(self, parser, options, value, name=None):
        if getattr(options, self.dest) is not None:
            parser.error('%s is there twice' % name)
        setattr(options, self.dest, value)


def held(options):
    """The Reader with all that the options give it"""
    image = tree = answered = None
    if options.tree:
        with open(options.tree, 'rb') as file:
            streams, _ = utef.Reader().read(file, options.tree + '.data')
        if not streams or not streams[0].tree:
            raise ValueError('%s is no tree: %s' % (options.tree, streams[0].reason if streams else 'it is empty'))
        tree = streams[0].tree
        if 'data' in streams[0].lines[0]:  # Only the data file has the bytes of the image. A tree alone just names it
            image = tree.image
    if options.image:
        with open(options.image, 'rb') as file:
            data = file.read()
        image = hashlib.sha256(data).hexdigest(), len(data)
        if tree and tree.image != image:
            raise ValueError('%s is the tree of another image than %s' % (options.tree, options.image))
    if options.list:
        with open(options.list, 'rb') as file:
            answered = file.read()
    return utef.Reader(None if options.no_image else image, tree, answered)


def answer(reader, name, data_name):
    """Writes the lines about a file. Returns whether all its streams were accepted"""
    with open(name, 'rb') as file:
        is_file = stat.S_ISREG(os.fstat(file.fileno()).st_mode)
        streams, behind = reader.read(file, data_name or name + '.data', is_file)
    for stream in streams:
        said = {'accepted': stream.accepted}
        if stream.accepted:
            said['content'] = stream.content
            if stream.content == 'tree':
                said['items'] = len(stream.tree.items) if stream.tree else 0
            elif reader.tree and reader.tree.image == reader.image:
                said['found'] = [{'line': line, 'items': items} for line, items in reader.found(stream)]
        else:
            said['reason'] = stream.reason
        print(json.dumps(said, separators=(',', ':')))
    if behind:
        print(json.dumps({'behind': behind}, separators=(',', ':')))
    return all(stream.accepted for stream in streams)


def main():
    sys.stdout.reconfigure(newline='\n')  # Lines end with a line feed alone, on Windows too
    parser = argparse.ArgumentParser(prog='utef-check', description=__doc__, allow_abbrev=False)
    parser.add_argument('stream')
    for name in ('--data', '--tree', '--image', '--list'):
        parser.add_argument(name, action=Once)
    parser.add_argument('--no-image', action='store_true')
    parser.add_argument('--many', action='store_true')
    options = parser.parse_args()
    if options.no_image and options.image:
        parser.error('--no-image and --image contradict each other')
    try:
        reader = held(options)
        if not options.many:
            return 0 if answer(reader, options.stream, options.data) else 1
        with open(options.stream, encoding='utf-8') as file:
            names = file.read()
        for name in names.removesuffix('\n').split('\n') if names else ():
            try:
                answer(reader, name, options.data)
            except (OSError, ValueError) as error:  # Of this file only, or of its name
                print(error, file=sys.stderr)
            print()
        return 0
    except (OSError, ValueError) as error:
        print(error, file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
