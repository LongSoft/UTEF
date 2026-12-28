// SPDX-License-Identifier: BSD-2-Clause
//! Streams in text, and what the reader says about them
#![allow(dead_code)] // Not every test needs all of it

use std::sync::OnceLock;
use utef::check::{Reader, Verdict};
use utef::held::{Held, Source};
use utef::schema::Names;
use utef::targets::Targets;
use utef::tree::Tree;
use utef::values::FileId;

pub const HASH: &str = "5489182cdf7d3d1cdaf5ee0745daa6b05f15c4c657b2a244b99a13d0cb708421";
pub const GUIDS: [&str; 3] = [
    "000000A1-1111-4111-8111-0000000000A1",
    "000000A2-1111-4111-8111-0000000000A2",
    "000000A3-1111-4111-8111-0000000000A3",
];

/// The line `start` for an image of 4096 bytes. `rest` begins with a comma or is empty.
pub fn start(content: &str, rest: &str) -> String {
    let image = format!(r#","image":{{"sha256":"{HASH}","size":4096}}"#);
    start_without_image(content, &(image + rest))
}

pub fn start_without_image(content: &str, rest: &str) -> String {
    let by = r#""program":"Test","program_version":"1""#;
    format!("{{\"kind\":\"start\",\"format\":\"utef\",\"version\":1,\"content\":\"{content}\",{by}{rest}}}\n")
}

/// The line `end` of a report
pub fn end(exit: &str) -> String {
    format!("{{\"kind\":\"end\",\"exit\":\"{exit}\",\"exit_code\":0}}\n")
}

/// A line with these fields
pub fn line(kind: &str, fields: &str) -> String {
    format!("{{\"kind\":\"{kind}\",{fields}}}\n")
}

/// A range or several, such as "0+4096 16+8"
pub fn ranges(text: &str) -> String {
    let one = |range: &str| {
        let (at, size) = range.split_once('+').unwrap();
        format!(r#"{{"at":{at},"size":{size}}}"#)
    };
    format!("[{}]", text.split(' ').map(one).collect::<Vec<_>>().join(","))
}

/// An item without a header. The type is `padding`, unless `rest` begins with another one.
pub fn item(path: &str, at: u64, body: u64, place: &str, rest: &str) -> String {
    let kind = if rest.starts_with(",\"type\"") { "" } else { r#","type":"padding","subtype":"data""# };
    let place = ranges(place);
    line("item", &format!(r#""path":"{path}","at":{at},"header":0,"body":{body},"place":{place}{kind}{rest}"#))
}

pub fn root() -> String {
    item("0", 0, 4096, "0+4096", r#","type":"image","subtype":"uefi""#)
}

/// The fixed names, read only once as that takes longer than most tests
pub fn names() -> &'static Names {
    static NAMES: OnceLock<Names> = OnceLock::new();
    NAMES.get_or_init(|| Names::load().unwrap())
}

/// The answers for all streams of an input: `+` and the content with the items, or `-` and the reason, or `~`
pub fn read(input: &[u8], held: &Held) -> Vec<String> {
    let source = Source { data: None, has_folder: true };
    let mut reader = Reader::new(input, names(), held, &source);
    let mut out = Vec::new();
    while let Some(verdict) = reader.next_verdict().unwrap() {
        out.push(match verdict {
            Verdict::Accepted { tree: Some(tree), .. } => format!("+tree {}", tree.items().len()),
            Verdict::Accepted { content, found: Some(found), .. } => {
                let paths = |one: &[u32]| {
                    let tree = held.targets.as_ref().unwrap().tree();
                    one.iter().map(|one| tree.path(*one)).collect::<Vec<_>>().join(",")
                };
                let found: Vec<_> = found.iter().map(|one| format!(" {}:{}", one.line, paths(&one.items))).collect();
                format!("+{}{}", content.name(), found.concat())
            }
            Verdict::Accepted { content, .. } => format!("+{}", content.name()),
            Verdict::Refused(why) => format!("-{why}"),
            Verdict::Behind(why) => format!("~{why}"),
        });
    }
    out
}

/// The only answer about an input, for a reader that holds nothing
pub fn say(parts: &[&str]) -> String {
    say_with(parts, &Held::default())
}

pub fn say_with(parts: &[&str], held: &Held) -> String {
    let answers = read(parts.concat().as_bytes(), held);
    assert_eq!(answers.len(), 1, "{answers:?}");
    answers.into_iter().next().unwrap()
}

/// What is said about a tree with these lines behind the root
pub fn tree(lines: &[String]) -> String {
    say(&[&start("tree", ""), &root(), &lines.concat(), &end("done")])
}

/// Checks that a tree is refused for a reason with this text in it
pub fn refuses(lines: &[String], why: &str) {
    let answer = tree(lines);
    assert!(answer.starts_with('-') && answer.contains(why), "{answer} instead of {why}");
}

/// A reader that holds the image and this tree of it
pub fn hold(lines: &str) -> Held {
    let input = [&start("tree", ""), lines, &end("done")].concat();
    let targets = Targets::new(names(), take_tree(input.as_bytes()));
    let image = Some(FileId { sha256: HASH.to_string(), size: 4096 });
    Held { image, looks_for_items: true, targets: Some(targets), list: None }
}

/// The tree in this input, which has to be a good one
pub fn take_tree(input: &[u8]) -> Tree {
    match Reader::new(input, names(), &Held::default(), &Source::default()).next_verdict().unwrap() {
        Some(Verdict::Accepted { tree: Some(tree), .. }) => tree,
        other => panic!("{other:?}"),
    }
}
