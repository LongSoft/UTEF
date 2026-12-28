// SPDX-License-Identifier: BSD-2-Clause
//! The command itself: its options, what it writes and its exit codes

use std::path::{Path, PathBuf};
use std::process::Command;

fn example(name: &str) -> String {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../examples").join(name).display().to_string()
}

/// A new empty folder for a test
fn folder(name: &str) -> PathBuf {
    let folder = Path::new(env!("CARGO_TARGET_TMPDIR")).join(name);
    let _ = std::fs::remove_dir_all(&folder);
    std::fs::create_dir_all(&folder).unwrap();
    folder
}

/// The standard output and the exit code
fn run(words: &[&str]) -> (String, i32) {
    let done = Command::new(env!("CARGO_BIN_EXE_utef-check")).args(words).output().unwrap();
    // Only with this option can a fault be told that isn't in the exit code
    assert!(words.contains(&"--many") || done.stderr.is_empty() == (done.status.code() != Some(2)), "{words:?}");
    (String::from_utf8(done.stdout).unwrap(), done.status.code().unwrap())
}

const TREE: &str = "{\"accepted\":true,\"content\":\"tree\",\"items\":17}\n";

#[test]
fn says_what_was_found() {
    let (tree, findings) = (example("tree.utef"), example("findings.utef"));
    assert_eq!(run(&[&tree]), (TREE.to_string(), 0));
    assert_eq!(run(&[&findings]), ("{\"accepted\":true,\"content\":\"findings\"}\n".to_string(), 0));
    let found = r#"[{"line":2,"items":["0.0.0.0.0.0.0"]},{"line":3,"items":["0.0.0.0.0.0.0.1"]}]"#;
    let answer = format!("{{\"accepted\":true,\"content\":\"findings\",\"found\":{found}}}\n");
    assert_eq!(run(&["--tree", &tree, &findings]), (answer, 0));
    let (answer, code) = run(&[&example("refused/no_start.utef")]);
    assert!(answer.starts_with(r#"{"accepted":false,"reason":"line 1: "#) && code == 1);
}

#[test]
fn a_tree_needs_the_image() {
    let (tree, findings, changes) = (example("tree.utef"), example("findings.utef"), example("changes.utef"));
    let (answer, code) = run(&["--no-image", "--tree", &tree, &findings]);
    assert!(answer.contains("not held") && code == 1);
    // Without the image a list is taken as it is
    let plain = ("{\"accepted\":true,\"content\":\"changes\"}\n".to_string(), 0);
    assert_eq!(run(&["--no-image", "--tree", &tree, &changes]), plain);
    let image = folder("a_tree_needs_the_image").join("image");
    std::fs::write(&image, &std::fs::read(example("tree.utef.data")).unwrap()[..4096]).unwrap();
    let image = image.display().to_string();
    assert!(run(&["--image", &image, "--tree", &tree, &findings]).0.contains("\"found\""));
    assert_eq!(run(&["--image", &image, &changes]), plain);
    let (answer, code) = run(&["--image", &example("run.utef"), "--tree", &tree, &findings]);
    assert!(answer.contains("another image") && code == 1);
}

#[test]
fn a_data_file_has_to_fit() {
    let folder = folder("a_data_file_has_to_fit");
    let (tree, data) = (folder.join("t"), folder.join("t.data"));
    std::fs::copy(example("tree.utef"), &tree).unwrap();
    let tree = tree.display().to_string();
    let refused = |why: &str| {
        let (answer, code) = run(&[&tree]);
        assert!(answer.contains(why) && code == 1, "{answer}");
    };
    refused("can't be read");
    let good = std::fs::read(example("tree.utef.data")).unwrap();
    std::fs::write(&data, &good).unwrap();
    assert_eq!(run(&[&tree]).0, TREE);
    std::fs::write(&data, &good[1..]).unwrap();
    refused("another size");
    for at in [0, 4095, 4096, 8195] {
        let mut other = good.clone();
        other[at] ^= 1;
        std::fs::write(&data, other).unwrap();
        refused("another one");
    }
    std::fs::remove_file(&data).unwrap();
    std::fs::create_dir(&data).unwrap();
    refused("no regular file");
    assert_eq!(run(&["--data", &example("tree.utef.data"), &tree]).0, TREE);
    // The first bytes of the data file have to be the image that the tree names
    let text = std::fs::read_to_string(example("tree.utef")).unwrap().replace("5489182c", "5489182d");
    std::fs::write(&tree, text).unwrap();
    let (answer, code) = run(&["--data", &example("tree.utef.data"), &tree]);
    assert!(answer.contains("doesn't begin with the image") && code == 1);
}

#[test]
fn many_files_are_kept_apart() {
    let tree = example("tree.utef");
    let names = folder("many_files_are_kept_apart").join("names");
    let list = |lines: &[&str]| {
        std::fs::write(&names, lines.join("\n")).unwrap();
        run(&["--many", &names.display().to_string()])
    };
    let refused = example("refused/no_start.utef");
    let (answer, code) = list(&[&tree, &refused, "/no/such/file", &tree, ""]);
    let parts: Vec<&str> = answer.split_terminator("\n\n").collect();
    assert!(code == 0 && parts.len() == 3, "{answer}");
    assert_eq!(parts[0].to_string() + "\n", TREE);
    // The file that can't be read has nothing before its empty line
    assert_eq!(parts[2], format!("\n{}", TREE.trim_end()));
    assert_eq!(list(&[&tree]).0, format!("{TREE}\n"));
    assert_eq!(list(&[]), (String::new(), 0));
}

#[test]
fn wrong_arguments_have_their_own_code() {
    let tree = example("tree.utef");
    for words in [
        &[][..], &["--later", &tree], &[&tree, &tree], &["--tree"], &["/no/such/file"], &["--tree", "/no/such/file",
        &tree],
        &["--image", "/no/such/file", &tree], &["--list", "/no/such/file", &tree], &["--image", &tree, "--no-image",
        &tree],
        &["--tree", &example("no_image.utef"), &tree], &["--tree", &example("refused/no_end.utef"), &tree],
        &["--data", &tree, "--data", &tree, &tree], &[&example("")],
    ] {
        assert_eq!(run(words), (String::new(), 2), "{words:?}");
    }
}

#[test]
fn what_follows_the_streams_is_a_warning() {
    let file = folder("what_follows_the_streams").join("stream");
    let start = r#"{"kind":"start","format":"utef","version":1,"content":"changes"}"#;
    let changes = format!("{start}\n{{\"kind\":\"end\"}}\n");
    std::fs::write(&file, format!("{changes}\n{changes}")).unwrap();
    let (answer, code) = run(&[&file.display().to_string()]);
    let lines: Vec<&str> = answer.lines().collect();
    assert_eq!((lines[0], lines.len(), code), (r#"{"accepted":true,"content":"changes"}"#, 2, 0));
    assert!(lines[1].starts_with("{\"behind\":\"line 3: "));
    std::fs::write(&file, "").unwrap();
    assert_eq!(run(&[&file.display().to_string()]), (String::new(), 0));
}
