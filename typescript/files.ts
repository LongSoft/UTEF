// SPDX-License-Identifier: BSD-2-Clause
// All that the command does with files. The library only gets their bytes.
import { createHash } from 'node:crypto';
import { constants } from 'node:fs';
import { open } from 'node:fs/promises';
import type { FileHandle } from 'node:fs/promises';
import type { Bytes, NewHash } from './src/index.ts';

const PIECE = 262_144;

/** The hash of Node is faster than that of the library */
export const newHash: NewHash = () => {
  const hash = createHash('sha256');
  return {
    update: (piece) => {
      hash.update(piece);
    },
    hex: () => hash.digest('hex'),
  };
};

/** The bytes of an open file, which is closed behind them. All pieces have the same memory */
async function* piecesOf(file: FileHandle): AsyncGenerator<Uint8Array, void, void> {
  try {
    const buffer = new Uint8Array(PIECE);
    for (;;) {
      const { bytesRead } = await file.read(buffer, 0, PIECE, null);
      if (bytesRead === 0) {
        return;
      }
      yield buffer.subarray(0, bytesRead);
    }
  } finally {
    await file.close();
  }
}

/** Opens a stream, or a file with names. It can be a pipe too, which has no folder */
export async function openStream(name: string): Promise<{ bytes: Bytes; isFile: boolean }> {
  const file = await open(name, 'r');
  const isFile = (await file.stat()).isFile();
  // A folder can be opened, and says only when it is read that it can't be. So the first piece is read here
  const pieces = piecesOf(file);
  const first = await pieces.next();
  return { bytes: first.done === true ? [] : behind(first.value, pieces), isFile };
}

async function* behind(first: Uint8Array, others: AsyncGenerator<Uint8Array, void, void>): typeof others {
  try {
    yield first;
    yield* others;
  } finally {
    await others.return(); // Whoever stops at the first piece leaves the file open otherwise
  }
}

/** Opens a file with data. It has to be a regular one: a pipe or a device could go on without an end */
export async function openData(name: string): Promise<Bytes> {
  // Without the flag, opening a pipe would wait until somebody writes into it. Windows has neither
  const file = await open(name, constants.O_RDONLY | (constants.O_NONBLOCK ?? 0));
  if (!(await file.stat()).isFile()) {
    await file.close();
    throw new Error(`${name} is no regular file`);
  }
  return piecesOf(file);
}
