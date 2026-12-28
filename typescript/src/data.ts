// SPDX-License-Identifier: BSD-2-Clause
import { newSha256 } from './list.ts';
import type { Bytes } from './list.ts';
import type { FileFacts } from './objects.ts';

/** The hash and size of a file, such as those of an image that a reader holds */
export async function readFileFacts(input: Bytes, newHash = newSha256): Promise<FileFacts> {
  const hash = newHash();
  let size = 0;
  for await (const piece of input) {
    hash.update(piece);
    size += piece.length;
  }
  return { sha256: hash.hex(), size };
}

/** What is wrong with a data file, or undefined if it is the one of a stream with this image */
export async function dataFault(input: Bytes, data: FileFacts, image: FileFacts, newHash = newSha256) {
  const ofFile = newHash();
  const ofImage = newHash(); // The data file begins with the image
  let size = 0;
  for await (const piece of input) {
    if (size + piece.length > data.size) {
      return `the data file has more than ${data.size} bytes`;
    }
    ofFile.update(piece);
    if (size < image.size) {
      ofImage.update(piece.subarray(0, image.size - size));
    }
    size += piece.length;
  }
  if (size !== data.size) {
    return `the data file has ${size} bytes and not ${data.size}`;
  }
  if (ofFile.hex() !== data.sha256) {
    return 'the data file has another SHA-256';
  }
  return ofImage.hex() === image.sha256 ? undefined : 'the data file doesn\'t begin with the image';
}
