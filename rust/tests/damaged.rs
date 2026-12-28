// SPDX-License-Identifier: BSD-2-Clause
//! Damaged input: whatever comes in, the reader ends with an answer and never panics

mod common;
use common::{names, read};
use std::path::{Path, PathBuf};
use utef::held::{Held, ListFile, Source};
use utef::targets::Targets;

fn examples() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../examples")
}

/// All examples with their bytes, but for one that has none
fn streams() -> Vec<(String, Vec<u8>)> {
    let mut out = Vec::new();
    for folder in [examples(), examples().join("refused")] {
        for entry in std::fs::read_dir(folder).unwrap() {
            let path = entry.unwrap().path();
            if path.extension().is_some_and(|extension| extension == "utef") {
                let bytes = std::fs::read(&path).unwrap();
                if !bytes.is_empty() {
                    out.push((path.display().to_string(), bytes));
                }
            }
        }
    }
    out.sort();
    assert!(!out.is_empty());
    out
}

/// A reader that holds the image of the examples and its tree
fn held() -> Held {
    let input = std::fs::read(examples().join("tree.utef")).unwrap();
    let source = Source { data: Some(examples().join("tree.utef.data")), has_folder: true };
    let nothing = Held::default();
    let verdict = utef::check::Reader::new(&input[..], names(), &nothing, &source).next_verdict().unwrap();
    let Some(utef::check::Verdict::Accepted { tree: Some(tree), .. }) = verdict else { panic!("{verdict:?}") };
    let image = tree.image.clone();
    Held { image, looks_for_items: true, targets: Some(Targets::new(names(), tree)), list: None }
}

struct Random(u64);

impl Random {
    fn below(&mut self, end: usize) -> usize {
        self.0 = self.0.wrapping_mul(6_364_136_223_846_793_005).wrapping_add(1_442_695_040_888_963_407);
        (self.0 >> 33) as usize % end.max(1)
    }
}

#[test]
fn every_beginning_of_a_stream_is_refused() {
    let held = held();
    for (name, bytes) in streams().iter().filter(|one| !one.0.contains("refused") && one.1.len() < 5000) {
        let start = b"{\"kind\":\"start\"";
        if bytes.windows(start.len()).filter(|part| part == start).count() != 1 {
            continue; // Where one of several streams ends, all before that is right
        }
        for length in 1..bytes.len() {
            let answers = read(&bytes[..length], &held);
            assert!(answers.len() == 1 && answers[0].starts_with('-'), "{name} {length} {answers:?}");
        }
    }
}

#[test]
fn changed_streams_get_an_answer() {
    let held = held();
    let mut random = Random(1);
    let pieces: [&[u8]; 14] = [
        b"\"", b"{", b"}", b"[]", b"\\ud800", b"\n", b"\r", b"9007199254740991", b"0", b"-", b"null", b"\xff", b",",
        b"\"x-a\":1,",
    ];
    for (name, bytes) in streams() {
        for _ in 0..60 {
            let mut changed = bytes.clone();
            for _ in 0..=random.below(3) {
                let at = random.below(changed.len());
                let to = (at + random.below(4)).min(changed.len());
                changed.splice(at..to, pieces[random.below(pieces.len())].iter().copied());
            }
            let answers = read(&changed, &held);
            assert!(!answers.is_empty(), "{name}");
        }
        // Whole lines in another order, twice, or left out
        for _ in 0..60 {
            let mut lines: Vec<&[u8]> = bytes.split_inclusive(|c| *c == b'\n').collect();
            let (from, to) = (random.below(lines.len()), random.below(lines.len()));
            match random.below(3) {
                0 => lines.swap(from, to),
                1 => lines.insert(to, lines[from]),
                _ => drop(lines.remove(from)),
            }
            read(&lines.concat(), &held);
        }
    }
}

#[test]
fn numbers_of_a_stream_can_be_any() {
    let held = held();
    let mut random = Random(2);
    let numbers = ["0", "1", "2", "4095", "4096", "4097", "4100", "8196", "4294967296", "9007199254740991"];
    for (_, bytes) in streams().iter().filter(|one| !one.0.contains("refused")) {
        let text = String::from_utf8(bytes.clone()).unwrap();
        let is_number = |at: &usize| text.as_bytes()[*at].is_ascii_digit();
        let starts: Vec<usize> = text.match_indices(':').map(|one| one.0 + 1).filter(is_number).collect();
        for _ in 0..200 {
            let at = starts[random.below(starts.len())];
            let end = at + text[at..].find(|c: char| !c.is_ascii_digit()).unwrap();
            read([&text[..at], numbers[random.below(numbers.len())], &text[end..]].concat().as_bytes(), &held);
        }
    }
}

#[test]
fn random_bytes_are_refused() {
    let mut random = Random(3);
    for length in 1..300 {
        let bytes: Vec<u8> = (0..length).map(|_| random.below(256) as u8).collect();
        let answers = read(&bytes, &Held::default());
        assert!(answers.len() == 1 && answers[0].starts_with('-'));
    }
}

#[test]
fn an_outcome_answers_its_list() {
    let outcome = std::fs::read(examples().join("outcome.utef")).unwrap();
    let text = String::from_utf8(outcome.clone()).unwrap();
    let list = &text[text.find("\"list\"").unwrap()..];
    let hash = &list[list.find("\"sha256\":\"").unwrap() + 10..][..64];
    let folder = Path::new(env!("CARGO_TARGET_TMPDIR")).join("lists");
    std::fs::create_dir_all(&folder).unwrap();
    let list = std::fs::read(examples().join("changes_done.utef")).unwrap();
    let path = folder.join("list.utef");
    let say = |list: &[u8], outcome: &str| {
        std::fs::write(&path, list).unwrap();
        let held = Held { list: Some(ListFile::read(&path).unwrap()), ..Held::default() };
        read(outcome.as_bytes(), &held).remove(0)
    };
    assert_eq!(say(&list, &text), "+outcome");
    // Lines behind the only stream don't belong to it
    assert_eq!(say(&[&list[..], b"# a comment\n", &list[..]].concat(), &text), "+outcome");
    assert!(say(&[&list[..], &list[..]].concat(), &text).contains("2 streams"));
    let without = text.replace(&format!(r#","sha256":"{hash}"}}}}"#), "}}");
    assert_ne!(without, text);
    assert!(say(&[&list[..], &list[..]].concat(), &without).contains("2 streams"));
    assert_eq!(say(b"something else", &without), "+outcome");
    assert!(say(&list[..list.len() - 1], &text).contains("another list"));
    assert!(say(&[&list[1..], b"\n"].concat(), &text).contains("another list"));
    // A list in text is the whole file
    let in_text = text.replace(r#""form":"utef""#, r#""form":"text""#);
    assert_eq!(say(&list, &in_text), "+outcome");
    assert!(say(&[&list[..], b"\n"].concat(), &in_text).contains("another list"));
    std::fs::remove_dir_all(&folder).unwrap();
}
