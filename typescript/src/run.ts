// SPDX-License-Identifier: BSD-2-Clause
import { listed, unknownKind } from './body.ts';
import type { Body, Finder } from './body.ts';
import type { JsonObject } from './json.ts';
import { runLines } from './lines.ts';
import { refuse, show } from './refusal.ts';

/** Checks that a field is there exactly if its condition holds */
function check(name: string, value: unknown, isNeeded: boolean, condition: string): void {
  if ((value !== undefined) !== isNeeded) {
    refuse(`the field "${name}" ${isNeeded ? 'is missing' : 'can\'t be here'} ${condition}`);
  }
}

export class Run implements Body {
  private readonly finder: Finder;
  private readonly modules = new Set<number>();
  private hasState = false;

  constructor(finder: Finder) {
    this.finder = finder;
  }

  line(kind: string, object: JsonObject, number: number): void {
    switch (kind) {
      case 'module':
        return this.module(object, number);
      case 'message': {
        const { module, item } = runLines.message.read(object, false);
        this.named(module);
        return this.finder.report(number, listed(item));
      }
      case 'call':
        return this.call(object);
      case 'interface': {
        const { module, provider } = runLines.interface.read(object, false);
        this.named(module);
        return this.named(provider);
      }
      case 'variable':
        return this.named(runLines.variable.read(object, false).module);
      case 'handler':
        return this.handler(object);
      case 'access':
        return this.named(runLines.access.read(object, false).module);
      case 'code': {
        const { port, code_type: type } = runLines.code.read(object, false);
        return check('port', port, type === undefined, type === undefined ? 'without "code_type"' : 'with "code_type"');
      }
      case 'hob':
        return this.named(runLines.hob.read(object, false).module);
      case 'service':
        return this.named(runLines.service.read(object, false).module);
      case 'made-up':
        runLines['made-up'].read(object, false);
        return undefined;
      case 'state':
        runLines.state.read(object, false);
        this.hasState = this.hasState ? refuse('a run has only one line "state"') : true;
        return undefined;
      default:
        return unknownKind(kind, 'run');
    }
  }

  end(): void {
    // However the program ended, the lines before stand
  }

  /** Checks that a line before has named this driver */
  private named(id: number | undefined): void {
    if (id !== undefined && !this.modules.has(id)) {
      refuse(`no line "module" before has the id ${id}`);
    }
  }

  private module(object: JsonObject, number: number): void {
    const { id, role, item, wanted_for: wantedFor } = runLines.module.read(object, false);
    if (this.modules.has(id)) {
      refuse(`another line "module" has the id ${id}`);
    }
    if (wantedFor !== undefined && role !== 'needed') {
      refuse('"wanted_for" can only be there with the role "needed"');
    }
    this.modules.add(id);
    this.finder.report(number, listed(item));
  }

  private call(object: JsonObject): void {
    const read = runLines.call.read(object, false);
    this.named(read.module);
    const hasReturned = read.ending === 'returned';
    const condition = `with the ending ${show(read.ending)}`;
    check('status', read.status, hasReturned, condition);
    check('reason', read.reason, !hasReturned, condition);
    if (read.status_name !== undefined && !hasReturned) {
      refuse('"status_name" can only be there with "status"');
    }
    if (read.what === 'entry' && (read.guid !== undefined || read.number !== undefined)) {
      refuse('the call of an entry has no "guid" and no "number"');
    }
    if (read.what === 'notification' && read.guid === undefined) {
      refuse('a notification needs a "guid"');
    }
  }

  private handler(object: JsonObject): void {
    const { module, how, guid, number } = runLines.handler.read(object, false);
    this.named(module);
    check('guid', guid, how === 'guid', `with how ${show(how)}`);
    if (how === 'guid' && number !== undefined) {
      refuse('a handler with a GUID has no "number"');
    }
  }
}
