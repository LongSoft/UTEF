// SPDX-License-Identifier: BSD-2-Clause
//! Names that this reader doesn't know come back as they were written

mod common;
use common::{end, hold, item, line, names, ranges, root, start, take_tree};
use utef::check::{Reader, UnknownWord, Verdict};
use utef::held::{Held, Source};
use utef::tree::{Item, Tree};

/// The tree of these lines
fn tree_of(lines: &[String]) -> Tree {
    take_tree([start("tree", ""), lines.concat(), end("done")].concat().as_bytes())
}

/// Type, subtype and packing of an item
fn names_of<'a>(tree: &'a Tree, item: &Item) -> [Option<&'a str>; 3] {
    [Some(item.item_type), item.subtype, item.packing].map(|one| one.map(|id| tree.name(id)))
}

/// The unknown words of a report with these lines
fn words_of(content: &str, lines: &[String], exit: &str) -> Vec<UnknownWord> {
    let input = [start(content, ""), lines.concat(), end(exit)].concat();
    let (held, source) = (Held::default(), Source::default());
    match Reader::new(input.as_bytes(), names(), &held, &source).next_verdict().unwrap() {
        Some(Verdict::Accepted { unknown, .. }) => unknown,
        other => panic!("{other:?}"),
    }
}

#[test]
fn an_item_has_its_names_as_they_were_written() {
    let one = |row: u64, rest: &str| item(&format!("0.{row}"), row, 1, &format!("{row}+1"), rest);
    let tree = tree_of(&[
        root().replace(r#""image","subtype":"uefi""#, r#""kind-of-image","subtype":"kind-of-uefi""#),
        one(0, r#","type":"padding","subtype":"kind-of-data""#),
        one(1, r#","type":"free-space","subtype":"first-kind""#),
        one(2, r#","type":"kind-of-thing""#),
        one(3, r#","type":"kind-of-thing","subtype":"of-thing","packing":"kind-of-packing""#),
        one(4, r#","type":"section","subtype":"pe32","number":16,"packing":"kind-of-packing""#),
        one(5, r#","type":"padding","subtype":"unknown","packing":"unknown""#),
        one(6, r#","type":"padding","subtype":"zero","packing":"lzma""#),
    ]);
    let found: Vec<_> = tree.items().iter().map(|one| names_of(&tree, one)).collect();
    assert_eq!(found, [
        [Some("kind-of-image"), Some("kind-of-uefi"), None],
        [Some("padding"), Some("kind-of-data"), None],
        [Some("free-space"), Some("first-kind"), None],
        [Some("kind-of-thing"), None, None],
        [Some("kind-of-thing"), Some("of-thing"), Some("kind-of-packing")],
        [Some("section"), Some("pe32"), Some("kind-of-packing")],
        [Some("padding"), Some("unknown"), Some("unknown")],
        [Some("padding"), Some("zero"), Some("lzma")],
    ]);
    // Whether a name is known is told beside it
    assert!(names().item_type("kind-of-thing").is_none() && names().item_type("padding").is_some());
    let has_subtype = |name: &str| names().item_type("padding").unwrap().subtypes.contains(name);
    assert!(has_subtype("zero") && !has_subtype("kind-of-data"));
    assert!(names().has("line-item", "packing", "lzma") && !names().has("line-item", "packing", "kind-of-packing"));
}

#[test]
fn a_held_tree_keeps_all_fields_of_an_unknown_type() {
    let fields = r#","type":"later","number":200,"guid":"000000A1-1111-4111-8111-0000000000A1","microcode":"0xa210""#;
    let held = hold(&(root() + &item("0.0", 0, 9, "0+9", fields)));
    let tree = held.targets.as_ref().unwrap().tree();
    let one = tree.item(1).unwrap();
    let guid = 0x000000A1_1111_4111_8111_0000000000A1;
    assert_eq!((one.number, one.guid, one.microcode), (Some(200), Some(guid), Some(0xa210)));
    assert_eq!(tree.name(one.item_type), "later");
}

#[test]
fn reports_say_which_words_are_unknown() {
    let word = |line, field, word: &str| UnknownWord { line, field, word: word.to_string() };
    let outcome = [
        line("refusal", r#""reason":"new-reason""#),
        line("refusal", r#""reason":"build","error":"new-error""#),
        line("refusal", r#""reason":"build","error":"no-room","missing":1"#),
        line("question", r#""risk":"new-risk","text":"a","allowed":true"#),
        line("log", r#""result":"new-result","text":"a""#),
        line("log", r#""result":"packed","text":"a","risk":"skipped""#),
    ];
    assert_eq!(words_of("outcome", &outcome, "refused"), [
        word(2, "reason", "new-reason"), word(3, "error", "new-error"), word(5, "risk", "new-risk"),
        word(6, "result", "new-result"),
    ]);
    let run = [
        line("module", r#""id":1,"role":"main""#),
        line("handler", r#""module":1,"how":"new-how","function":"0x1""#),
        line("call", r#""module":1,"what":"entry","ending":"new-ending","reason":"a""#),
        line("call", r#""module":1,"what":"entry","ending":"loop","reason":"a""#),
    ];
    assert_eq!(words_of("run", &run, "done"), [word(3, "how", "new-how"), word(4, "ending", "new-ending")]);
    assert_eq!(words_of("findings", &[], "done"), []);
}

#[test]
fn many_long_names_are_each_kept_once() {
    // Each differs from the others only at its end
    let name = |number: usize| format!("{}-{number}", "long".repeat(30_000));
    let one = |row: usize, first: usize| {
        let names = [name(first), name(first + 1), name(first + 2)];
        let fields = format!(r#","type":"{}","subtype":"{}","packing":"{}""#, names[0], names[1], names[2]);
        item(&format!("0.{row}"), row as u64, 1, &format!("{row}+1"), &fields)
    };
    let mut lines = vec![root()];
    lines.extend((0..40).map(|row| one(row, 3 * row)));
    lines.extend((40..80).map(|row| one(row, 0)));
    let held = hold(&lines.concat());
    let tree = held.targets.as_ref().unwrap().tree();
    for (row, item) in tree.items().iter().skip(1).enumerate() {
        let first = if row < 40 { 3 * row } else { 0 };
        assert!(names_of(tree, item) == [0, 1, 2].map(|i| Some(name(first + i))).each_ref().map(Option::as_deref));
        if row >= 40 {
            let at = |one: &Item| names_of(tree, one).map(|name| name.unwrap().as_ptr());
            assert_eq!(at(item), at(&tree.items()[1]));
        }
    }
    let pointing = format!(r#"{{"place":{},"type":"{}"}}"#, ranges("7+1"), name(21));
    let finding = line("message", &format!(r#""level":"info","code":"A","text":"a","item":{pointing}"#));
    assert_eq!(common::say_with(&[&start("findings", ""), &finding, &end("done")], &held), "+findings 2:0.7");
    // The reason of a refusal has only its beginning
    let keep = line("change", &format!(r#""do":"keep","item":{pointing}"#));
    let answer = common::say_with(&[&start("changes", ""), &keep, "{\"kind\":\"end\"}\n"], &held);
    assert!(answer.contains("nothing is known of the type") && answer.len() < 500);
}
