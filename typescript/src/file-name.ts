// SPDX-License-Identifier: BSD-2-Clause
// The rules for the name of a payload file. They are about the name only: nothing here looks at files.
import { text } from './forms.ts';
import type { JsonValue } from './json.ts';
import { refuse, show } from './refusal.ts';

const LONGEST_NAME = 4096; // Bytes of UTF-8, as for a segment
const LONGEST_SEGMENT = 255;

/** Names that stand for a device on Windows, in whatever folder and with whatever extension */
const DEVICES: ReadonlySet<string> = new Set([
  'NUL', 'CON', 'PRN', 'AUX', 'CONIN$', 'CONOUT$', 'CLOCK$',
  ...[...'123456789\u00b9\u00b2\u00b3'].flatMap((digit) => [`COM${digit}`, `LPT${digit}`]),
]);

const encoder = new TextEncoder();

function isDevice(segment: string): boolean {
  const stem = segment.replace(/\..*$/s, '').replace(/ +$/, '');
  // Only A to Z, as toUpperCase alone would also take a dotless i for an I
  return DEVICES.has(stem.replace(/[a-z]/g, (letter) => letter.toUpperCase()));
}

/** The name of a payload file, relative to the folder of the stream */
export function fileName(value: JsonValue): string {
  const name = text(value);
  if (name.length > LONGEST_NAME || encoder.encode(name).length > LONGEST_NAME) {
    refuse(`the name has more than ${LONGEST_NAME} bytes`);
  }
  if (/[\\:\p{Cc}]/u.test(name)) {
    refuse(`${show(name)} has a backslash, a colon or a control character`);
  }
  // A reader that can't check these two may take such names, so writers don't get by without the rule
  if (/\p{Cf}/u.test(name) || name.normalize('NFC') !== name) {
    refuse(`${show(name)} has a format character or is not in NFC`);
  }
  for (const segment of name.split('/')) {
    if (segment === '' || /[ .]$/.test(segment)) {
      refuse(`${show(name)} has a part that is empty or ends in a space or a period`);
    }
    if (encoder.encode(segment).length > LONGEST_SEGMENT) {
      refuse(`${show(name)} has a part of more than ${LONGEST_SEGMENT} bytes`);
    }
    if (isDevice(segment)) {
      refuse(`${show(name)} has the name of a device`);
    }
  }
  return name;
}
