// SPDX-License-Identifier: BSD-2-Clause
//! The lines of a `run`

use crate::fields::{Fields, Scope};
use crate::json::Object;
use crate::values::{self, Pointer};
use std::collections::HashSet;

/// A run while it is read
pub struct Run<'a> {
    scope: Scope<'a>,
    modules: HashSet<u64>,
    has_state: bool,
}

impl<'a> Run<'a> {
    /// Begins a run
    pub fn new(scope: Scope<'a>) -> Self {
        Self { scope, modules: HashSet::new(), has_state: false }
    }

    /// Checks that a line before told of the module that a line names
    pub fn check_module(&self, id: Option<u64>) -> Result<(), String> {
        match id {
            Some(id) if !self.modules.contains(&id) => Err(format!("no line before names a module {id}")),
            _ => Ok(()),
        }
    }

    /// Reads a line of another kind than `message`, and returns what it points to
    pub fn add(&mut self, kind: &str, object: &Object) -> Result<Option<Pointer>, String> {
        match kind {
            "module" => return self.add_module(object),
            "call" => self.add_call(object)?,
            "interface" => {
                let mut line = Fields::of_line(self.scope, "line-interface", object);
                line.always("guid", values::guid)?;
                line.always_fixed("change")?;
                self.check_module(line.maybe("module", values::positive)?)?;
                self.check_module(line.maybe("provider", values::positive)?)?;
                line.maybe("function", values::number)?;
                line.maybe("times", values::number)?;
                line.finish()?;
            }
            "variable" => {
                let mut line = Fields::of_line(self.scope, "line-variable", object);
                self.check_module(Some(line.always("module", values::positive)?))?;
                line.always("guid", values::guid)?;
                line.always("name", values::text)?;
                line.always_fixed("change")?;
                line.maybe("bytes", values::bytes_or_none)?;
                line.finish()?;
            }
            "handler" => {
                let mut line = Fields::of_line(self.scope, "line-handler", object);
                self.check_module(Some(line.always("module", values::positive)?))?;
                line.always("function", values::address)?;
                if line.always_fixed("how")? == "guid" {
                    line.always("guid", values::guid)?;
                    line.never("number", "for a handler with a guid")?;
                } else {
                    line.never("guid", "for a handler that isn't found by it")?;
                    line.maybe("number", values::number)?;
                }
                line.finish()?;
            }
            "access" => {
                let mut line = Fields::of_line(self.scope, "line-access", object);
                self.check_module(Some(line.always("module", values::positive)?))?;
                line.always_fixed("how")?;
                line.always_fixed("where")?;
                line.always("address", values::address)?;
                line.always("size", values::number)?;
                line.always("from", values::address)?;
                line.always("times", values::number)?;
                line.finish()?;
            }
            "code" => {
                let mut line = Fields::of_line(self.scope, "line-code", object);
                line.never("type", "any more, as it is code_type now")?;
                line.always("value", values::address)?;
                let has_type = line.maybe("code_type", values::address)?.is_some();
                if line.maybe("port", values::address)?.is_some() == has_type {
                    return Err("it needs either code_type or port".to_string());
                }
                line.finish()?;
            }
            "hob" => {
                let mut line = Fields::of_line(self.scope, "line-hob", object);
                line.never("type", "any more, as it is number now")?;
                line.always("number", values::hob_type)?;
                line.always("bytes", values::bytes_or_none)?;
                self.check_module(line.maybe("module", values::positive)?)?;
                line.finish()?;
            }
            "service" => {
                let mut line = Fields::of_line(self.scope, "line-service", object);
                line.always("name", values::text)?;
                line.always("times", values::number)?;
                self.check_module(line.maybe("module", values::positive)?)?;
                line.finish()?;
            }
            "made-up" => {
                let mut line = Fields::of_line(self.scope, "line-made-up", object);
                line.always("text", values::text)?;
                line.always("times", values::number)?;
                line.finish()?;
            }
            _ => {
                let mut line = Fields::of_line(self.scope, "line-state", object);
                line.always("boot_mode", values::address)?;
                line.always("ignored_writes", values::number)?;
                line.maybe("buffer", values::bytes_or_none)?;
                line.finish()?;
                if std::mem::replace(&mut self.has_state, true) {
                    return Err("a run has only one state".to_string());
                }
            }
        }
        Ok(None)
    }

    fn add_module(&mut self, object: &Object) -> Result<Option<Pointer>, String> {
        let mut line = Fields::of_line(self.scope, "line-module", object);
        let id = line.always("id", values::positive)?;
        if line.always_fixed("role")? != "needed" {
            line.never("wanted_for", "for a module that isn't needed by another")?;
        }
        line.maybe("wanted_for", values::guid)?;
        line.maybe("text", values::text)?;
        let item = line.maybe("item", values::pointer)?;
        line.finish()?;
        match self.modules.insert(id) {
            true => Ok(item),
            false => Err(format!("there are two modules {id}")),
        }
    }

    fn add_call(&self, object: &Object) -> Result<(), String> {
        let mut line = Fields::of_line(self.scope, "line-call", object);
        self.check_module(Some(line.always("module", values::positive)?))?;
        match line.always_fixed("what")? {
            "entry" => {
                line.never("guid", "for the call of an entry")?;
                line.never("number", "for the call of an entry")?;
            }
            "notification" if !line.has("guid") => return Err("a notification has a guid".to_string()),
            _ => (),
        }
        line.maybe("guid", values::guid)?;
        line.maybe("number", values::number)?;
        line.maybe("address", values::address)?;
        if line.always_fixed("ending")? == "returned" {
            line.always("status", values::address)?;
            line.maybe("status_name", values::fixed)?;
            line.never("reason", "for a call that returned")?;
        } else {
            line.always("reason", values::text)?;
            line.never("status", "for a call that didn't return")?;
            line.never("status_name", "without a status")?;
        }
        line.finish()
    }
}
