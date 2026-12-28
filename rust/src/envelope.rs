// SPDX-License-Identifier: BSD-2-Clause
//! The lines `start` and `end`, and `problem`, which can stand between them in every content

use crate::fields::{Fields, Scope};
use crate::json::Object;
use crate::schema::Names;
use crate::values::{self, FileId, Pointer};

/// The highest version whose rules this program knows
const VERSION: u64 = 1;

/// What a stream says
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[allow(missing_docs)]
pub enum Content {
    Tree,
    Findings,
    Changes,
    Outcome,
    Run,
}

impl Content {
    const ALL: [Self; 5] = [Self::Tree, Self::Findings, Self::Changes, Self::Outcome, Self::Run];

    /// Its fixed name
    pub fn name(self) -> &'static str {
        match self {
            Self::Tree => "tree",
            Self::Findings => "findings",
            Self::Changes => "changes",
            Self::Outcome => "outcome",
            Self::Run => "run",
        }
    }

    /// Whether a line of this kind may stand in it, besides `start`, `end` and `problem`
    pub fn has_kind(self, kind: &str) -> bool {
        match self {
            Self::Tree => matches!(kind, "item" | "message"),
            Self::Findings => kind == "message",
            Self::Changes => kind == "change",
            Self::Outcome => {
                matches!(kind, "remark" | "resolved" | "refusal" | "question" | "note" | "log" | "message")
            }
            Self::Run => {
                matches!(kind, "module" | "call" | "interface" | "variable" | "handler" | "access" | "code" | "hob")
                    || matches!(kind, "service" | "made-up" | "state" | "message")
            }
        }
    }
}

/// The list of changes that an outcome answers
#[derive(Clone, Debug, PartialEq)]
pub struct List {
    /// Whether it is a stream of this format, and not a text
    pub is_utef: bool,
    /// Missing if the writer couldn't compute it
    pub sha256: Option<String>,
}

/// The first line of a stream
#[derive(Clone, Debug, PartialEq)]
pub struct Start {
    /// What the stream says
    pub content: Content,
    /// The image it is about
    pub image: Option<FileId>,
    /// The data file of a tree
    pub data: Option<FileId>,
    /// Only in an outcome
    pub list: Option<List>,
    /// Whether an outcome comes from a run that writes no image
    pub is_plan: bool,
}

impl Start {
    /// Reads the line
    pub fn read(names: &Names, object: &Object) -> Result<Self, String> {
        let mut line = Fields::of_line(Scope { names, is_strict: false }, "line-start", object);
        if line.always("format", values::fixed)? != "utef" {
            return Err("the format is another one than utef".to_string());
        }
        let version = line.always("version", values::positive)?;
        if version > VERSION {
            return Err(format!("the version {version} is higher than {VERSION}, which this program knows"));
        }
        let name = line.always_fixed("content")?;
        let content = Content::ALL.into_iter().find(|content| content.name() == name);
        let content = content.ok_or("content: this program doesn't read it")?;
        line.set_strict(content == Content::Changes);

        let has_program = line.maybe("program", values::text)?.is_some();
        let has_program_version = line.maybe("program_version", values::text)?.is_some();
        if has_program != has_program_version {
            return Err("program and program_version don't stand together".to_string());
        }
        if !has_program && content != Content::Changes {
            return Err("program is missing".to_string());
        }
        let image = line.maybe("image", values::file_id)?;
        let mut start = Self { content, image, data: None, list: None, is_plan: false };
        // In all other contents these are structural fields that nobody asked for
        if content == Content::Tree {
            start.data = line.maybe("data", values::file_id)?;
        }
        if content == Content::Outcome {
            start.list = line.maybe("list", read_list)?;
            start.is_plan = line.maybe("plan", values::only_true)?.is_some();
        }
        if start.data.is_some() && start.image.is_none() {
            return Err("it names a data file, but no image".to_string());
        }
        line.finish()?;
        Ok(start)
    }

    /// Checks what every pointer needs: an image that is named, and a first range in it
    pub fn check_pointer(&self, pointer: &Pointer) -> Result<(), String> {
        let image = self.image.as_ref().ok_or("it points to an item, but the start names no image")?;
        match pointer.place.first().is_some_and(|range| range.is_within(image.size)) {
            true => Ok(()),
            false => Err("it points to a place behind the end of the image".to_string()),
        }
    }
}

fn read_list<'a>(scope: Scope<'a>, value: &'a crate::json::Value) -> Result<List, String> {
    let mut fields = Fields::inside(scope, "line-start/list", value)?;
    let is_utef = fields.always_fixed("form")? == "utef";
    let list = List { is_utef, sha256: fields.maybe("sha256", values::sha256)?.map(str::to_string) };
    fields.finish()?;
    Ok(list)
}

/// The last line of a stream
#[derive(Clone, Debug, PartialEq)]
pub struct End {
    /// The result in a word, which only `changes` can lack
    pub exit: Option<String>,
    /// The image that was saved
    pub new_image: Option<FileId>,
}

impl End {
    /// Reads the line, and checks it against the `start` and against a `problem`
    pub fn read(scope: Scope, object: &Object, start: &Start, has_problem: bool) -> Result<Self, String> {
        let mut line = Fields::of_line(scope, "line-end", object);
        let exit = line.maybe_fixed("exit")?;
        let has_exit_code = line.maybe("exit_code", values::number)?.is_some();
        let new_image = match start.content {
            Content::Outcome => line.maybe("new_image", values::file_id)?,
            _ => None,
        };
        line.finish()?;
        let is_done = exit == Some("done");
        match start.content {
            Content::Changes if is_done => return Err("a list that is complete has no exit".to_string()),
            Content::Changes if exit.is_some() => return Err("the list was not finished".to_string()),
            Content::Changes if has_exit_code => return Err("exit_code stands without exit".to_string()),
            Content::Changes => (),
            _ if exit.is_none() => return Err("exit is missing".to_string()),
            _ if !has_exit_code => return Err("exit_code is missing".to_string()),
            _ => (),
        }
        if has_problem && (is_done || exit.is_none()) {
            return Err("there was a problem, but the end doesn't tell so".to_string());
        }
        if start.content == Content::Tree && !is_done && !has_problem {
            return Err("the tree was not finished, and no problem says why".to_string());
        }
        if start.content == Content::Outcome && new_image.is_some() != (is_done && !start.is_plan) {
            return Err("new_image has to be there exactly if the work is done and was no plan".to_string());
        }
        Ok(Self { exit: exit.map(str::to_string), new_image })
    }
}

/// Reads a line `problem`. That it stands alone is for the caller to check, who knows the lines around it.
pub fn read_problem(scope: Scope, object: &Object) -> Result<(), String> {
    let mut line = Fields::of_line(scope, "line-problem", object);
    line.always("text", values::text)?;
    line.finish()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::parse;

    const HASH: &str = "5489182cdf7d3d1cdaf5ee0745daa6b05f15c4c657b2a244b99a13d0cb708421";

    fn start(rest: &str) -> Result<Start, String> {
        let line = format!("{{\"kind\":\"start\",\"format\":\"utef\",\"version\":1,{rest}}}").replace("HASH", HASH);
        Start::read(&Names::load().unwrap(), &parse(line.as_bytes()).unwrap())
    }

    #[test]
    fn start_has_its_fields() {
        let by = "\"program\":\"a\",\"program_version\":\"1\"";
        let file = "{\"sha256\":\"HASH\",\"size\":4096}";
        for good in [
            format!("\"content\":\"tree\",{by},\"image\":{file},\"data\":{file}"),
            format!("\"content\":\"findings\",{by},\"later\":null"),
            "\"content\":\"changes\"".to_string(),
            format!("\"content\":\"changes\",{by},\"x-a\":null"),
            format!("\"content\":\"outcome\",{by},\"plan\":true,\"list\":{{\"form\":\"text\"}}"),
        ] {
            start(&good).expect(&good);
        }
        for bad in [
            by.to_string(),
            format!("\"content\":\"trees\",{by}"),
            "\"content\":\"tree\"".to_string(),
            "\"content\":\"changes\",\"program\":\"a\"".to_string(),
            format!("\"content\":\"changes\",{by},\"later\":1"),
            format!("\"content\":\"changes\",\"image\":{{\"sha256\":\"HASH\",\"size\":1,\"later\":1}}"),
            format!("\"content\":\"tree\",{by},\"data\":{file}"),
            format!("\"content\":\"findings\",{by},\"image\":{file},\"data\":{file}"),
            format!("\"content\":\"tree\",{by},\"plan\":true"),
            format!("\"content\":\"outcome\",{by},\"plan\":false"),
            format!("\"content\":\"outcome\",{by},\"list\":{{\"sha256\":\"HASH\"}}"),
            format!("\"content\":\"tree\",{by},\"image\":{{\"sha256\":\"HASH\",\"size\":4294967297}}"),
            format!("\"content\":\"tree\",{by},\"image\":{{\"size\":1}}"),
        ] {
            assert!(start(&bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn only_known_versions_are_read() {
        let names = Names::load().unwrap();
        let read = |head: &str| {
            let line = format!("{{\"kind\":\"start\",{head},\"content\":\"changes\"}}");
            Start::read(&names, &parse(line.as_bytes()).unwrap()).is_ok()
        };
        assert!(read("\"format\":\"utef\",\"version\":1"));
        assert!(!read("\"format\":\"utef\",\"version\":0"));
        assert!(!read("\"format\":\"utef\",\"version\":2"));
        assert!(!read("\"format\":\"utef\",\"version\":\"1\""));
        assert!(!read("\"format\":\"UTEF\",\"version\":1"));
        assert!(!read("\"version\":1"));
        assert!(!read("\"format\":\"utef\""));
    }

    #[test]
    fn end_fits_its_start() {
        let names = Names::load().unwrap();
        let end = |content: &str, rest: &str, has_problem: bool| {
            let by = "\"program\":\"a\",\"program_version\":\"1\"";
            let start = start(&format!("\"content\":{content},{by}")).unwrap();
            let scope = Scope { names: &names, is_strict: start.content == Content::Changes };
            let line = format!("{{\"kind\":\"end\"{rest}}}").replace("HASH", HASH);
            End::read(scope, &parse(line.as_bytes()).unwrap(), &start, has_problem).is_ok()
        };
        let done = ",\"exit\":\"done\",\"exit_code\":0";
        let failed = ",\"exit\":\"wrong-file\",\"exit_code\":5";
        let image = ",\"new_image\":{\"sha256\":\"HASH\",\"size\":1}";
        assert!(end("\"tree\"", done, false) && !end("\"tree\"", failed, false));
        assert!(!end("\"tree\"", done, true) && end("\"tree\"", failed, true));
        assert!(end("\"findings\"", failed, false) && end("\"run\"", failed, false));
        for bad in ["", ",\"exit\":\"done\"", ",\"exit_code\":0", ",\"exit\":\"well\",\"exit_code\":0"] {
            assert!(!end("\"findings\"", bad, false), "{bad}");
        }
        assert!(!end("\"findings\"", &format!("{done}{image}"), false));
        assert!(end("\"changes\"", "", false) && end("\"changes\"", ",\"x-a\":1", false));
        for bad in [done, failed, ",\"exit_code\":0", ",\"exit\":\"done\"", ",\"exit\":\"refused\"", ",\"later\":1"] {
            assert!(!end("\"changes\"", bad, false), "{bad}");
        }
        assert!(!end("\"changes\"", "", true));
        assert!(end("\"outcome\"", &format!("{done}{image}"), false) && !end("\"outcome\"", done, false));
        assert!(end("\"outcome\"", failed, false) && !end("\"outcome\"", &format!("{failed}{image}"), false));
        let plan = "\"outcome\",\"plan\":true";
        assert!(end(plan, done, false) && !end(plan, &format!("{done}{image}"), false) && end(plan, failed, false));
    }
}
