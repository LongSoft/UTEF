// SPDX-License-Identifier: BSD-2-Clause
// SHA-256 of data that comes in pieces, which crypto.subtle has no way for

const BLOCK = 64;

const CONSTANTS = new Int32Array([
  0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
  0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
  0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
  0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
  0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
  0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
  0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
  0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
]);

/** Something that makes a hash of pieces, and gives it as lower-case hex digits */
export interface Hash {
  update(piece: Uint8Array): void;
  hex(): string;
}

/** A way to begin a hash. A program with a faster one than that of this file can hand it over */
export type NewHash = () => Hash;

export class Sha256 implements Hash {
  private readonly state = new Int32Array([
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
  ]);
  private readonly words = new Int32Array(BLOCK);
  /** Bytes that don't fill a block yet */
  private readonly rest = new Uint8Array(BLOCK);
  private size = 0;

  update(piece: Uint8Array): void {
    const held = this.size % BLOCK;
    this.size += piece.length;
    let from = 0;
    if (held > 0) {
      from = Math.min(BLOCK - held, piece.length);
      this.rest.set(piece.subarray(0, from), held);
      if (held + from < BLOCK) {
        return;
      }
      this.blocks(this.rest);
    }
    const whole = from + Math.floor((piece.length - from) / BLOCK) * BLOCK;
    this.blocks(piece.subarray(from, whole));
    this.rest.set(piece.subarray(whole));
  }

  /** Ends the hash. Nothing can be added to it afterwards */
  hex(): string {
    const { size } = this;
    // A bit, zeros up to 8 bytes before the end of a block, and the size in bits, which needs more than 32 of them
    const end = new Uint8Array(BLOCK - ((size + 8) % BLOCK) + 8);
    end[0] = 0x80;
    const view = new DataView(end.buffer);
    view.setUint32(end.length - 8, Math.floor(size / 2 ** 29));
    view.setUint32(end.length - 4, (size * 8) % 2 ** 32);
    this.update(end);
    return Array.from(this.state, (word) => (word >>> 0).toString(16).padStart(8, '0')).join('');
  }

  private blocks(data: Uint8Array): void {
    const { state, words } = this;
    const view = new DataView(data.buffer, data.byteOffset, data.length);
    let [a = 0, b = 0, c = 0, d = 0, e = 0, f = 0, g = 0, h = 0] = state;
    for (let at = 0; at < data.length; at += BLOCK) {
      const before = [a, b, c, d, e, f, g, h];
      for (let i = 0; i < BLOCK; i++) {
        let word: number;
        if (i < 16) {
          word = view.getInt32(at + 4 * i);
        } else {
          const w2 = words[i - 2] ?? 0;
          const w15 = words[i - 15] ?? 0;
          const s1 = ((w2 >>> 17) | (w2 << 15)) ^ ((w2 >>> 19) | (w2 << 13)) ^ (w2 >>> 10);
          const s0 = ((w15 >>> 7) | (w15 << 25)) ^ ((w15 >>> 18) | (w15 << 14)) ^ (w15 >>> 3);
          word = (s1 + (words[i - 7] ?? 0) + s0 + (words[i - 16] ?? 0)) | 0;
        }
        words[i] = word;
        const s1 = ((e >>> 6) | (e << 26)) ^ ((e >>> 11) | (e << 21)) ^ ((e >>> 25) | (e << 7));
        const s0 = ((a >>> 2) | (a << 30)) ^ ((a >>> 13) | (a << 19)) ^ ((a >>> 22) | (a << 10));
        const t1 = (h + s1 + ((e & f) ^ (~e & g)) + (CONSTANTS[i] ?? 0) + word) | 0;
        const t2 = (s0 + ((a & b) ^ (a & c) ^ (b & c))) | 0;
        h = g;
        g = f;
        f = e;
        e = (d + t1) | 0;
        d = c;
        c = b;
        b = a;
        a = (t1 + t2) | 0;
      }
      a = (a + (before[0] ?? 0)) | 0;
      b = (b + (before[1] ?? 0)) | 0;
      c = (c + (before[2] ?? 0)) | 0;
      d = (d + (before[3] ?? 0)) | 0;
      e = (e + (before[4] ?? 0)) | 0;
      f = (f + (before[5] ?? 0)) | 0;
      g = (g + (before[6] ?? 0)) | 0;
      h = (h + (before[7] ?? 0)) | 0;
    }
    state.set([a, b, c, d, e, f, g, h]);
  }
}
