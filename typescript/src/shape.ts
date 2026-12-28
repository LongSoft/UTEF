// SPDX-License-Identifier: BSD-2-Clause
import type { Form } from './forms.ts';
import type { JsonObject, JsonValue } from './json.ts';
import { Known } from './known.ts';
import { Refusal, refuse, show } from './refusal.ts';

interface Needed<T> {
  readonly form: Form<T>;
  readonly isNeeded: true;
}

interface Optional<T> {
  readonly form: Form<T>;
  readonly isNeeded: false;
}

/** A field that is always there */
export const need = <T>(form: Form<T>): Needed<T> => ({ form, isNeeded: true });
/** A field that can be left out */
export const may = <T>(form: Form<T>): Optional<T> => ({ form, isNeeded: false });

export type Fields = Readonly<Record<string, Needed<unknown> | Optional<unknown>>>;

/** What reading an object with these fields gives */
export type Values<F extends Fields> = {
  readonly [Name in keyof F]:
    F[Name] extends Needed<infer T> ? T : F[Name] extends Optional<infer T> ? T | undefined : never
};

/** The fields that an object can have, and their forms */
export class Shape<F extends Fields> {
  private readonly fields: ReadonlyMap<string, Fields[string]>;
  private readonly needed: readonly string[];
  private readonly refused: Known;
  private readonly longest: number;

  /** "Refused" are names that are never skipped, although the object doesn't have such fields */
  constructor(fields: F, refused: readonly string[] = []) {
    const entries = Object.entries(fields);
    this.fields = new Map(entries);
    this.needed = entries.filter(([, field]) => field.isNeeded).map(([name]) => name);
    this.refused = new Known(refused);
    this.longest = Math.max(...entries.map(([name]) => name.length));
  }

  read(object: JsonObject, strict: boolean): Values<F> {
    const values: Record<string, unknown> = {}; // Only names of this shape get into it
    for (const [name, value] of object) {
      const field = name.length > this.longest ? undefined : this.fields.get(name);
      if (field !== undefined) {
        try {
          values[name] = field.form(value, strict);
        } catch (fault) {
          throw fault instanceof Refusal ? fault.inside(name) : fault;
        }
      } else if (this.refused.has(name) || (strict && !name.startsWith('x-'))) {
        refuse(`the field ${show(name)} can't be here`);
      }
    }
    for (const name of this.needed) {
      if (values[name] === undefined) {
        refuse(`the field "${name}" is missing`);
      }
    }
    return values as Values<F>; // Each field has gone through its form
  }

  /** The form of a value that is such an object */
  readonly form: Form<Values<F>> = (value: JsonValue, strict: boolean) =>
    (value instanceof Map ? this.read(value, strict) : refuse('it has to be an object'));
}
