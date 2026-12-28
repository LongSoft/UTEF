// SPDX-License-Identifier: BSD-2-Clause

const LONGEST_EXCERPT = 40;

/**
 * Why something is refused. It is thrown, but is no Error: a stream of a stranger can have a million faults, and
 * nobody needs a stack trace for each.
 */
export class Refusal {
  readonly reason: string;

  constructor(reason: string) {
    this.reason = reason;
  }

  /** The same fault, seen from the field or line around it */
  inside(name: string): Refusal {
    return new Refusal(`${name}: ${this.reason}`);
  }
}

export function refuse(reason: string): never {
  throw new Refusal(reason);
}

/** What a function refuses for, or undefined if it doesn't. Real errors go through */
export function reasonOf(attempt: () => void): string | undefined {
  try {
    attempt();
    return undefined;
  } catch (fault) {
    if (fault instanceof Refusal) {
      return fault.reason;
    }
    throw fault;
  }
}

/** A piece of a stream for a message: short, and without anything that a terminal could act on */
export function show(text: string): string {
  const short = text.length > LONGEST_EXCERPT ? `${text.slice(0, LONGEST_EXCERPT)}...` : text;
  const escaped = (unit: string): string => `\\u${unit.charCodeAt(0).toString(16).padStart(4, '0')}`;
  return JSON.stringify(short).replace(/[^\x20-\x7e]/g, escaped);
}
