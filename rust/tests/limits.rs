// SPDX-License-Identifier: BSD-2-Clause
//! The limits of a whole stream, each at its last good value and one above. Those of a line or value are tested beside
//! the code that reads them.

mod common;
use common::{end, item, line, ranges, read, root, say, start, tree, GUIDS};
use utef::held::Held;

fn message(text: &str) -> String {
    line("message", &format!(r#""level":"info","code":"A","text":"{text}""#))
}

#[test]
fn a_stream_has_a_million_lines() {
    let good = [start("findings", ""), end("done")].concat();
    let stream = |lines: usize| start("findings", "") + &message("a").repeat(lines - 2) + &end("done") + &good;
    assert_eq!(read(stream(1_000_000).as_bytes(), &Held::default()), ["+findings", "+findings"]);
    // The next stream is counted by itself
    let answers = read(stream(1_000_001).as_bytes(), &Held::default());
    assert!(answers[0].contains("more than 1000000 lines") && answers[1] == "+findings", "{answers:?}");
}

#[test]
fn a_stream_has_256_mebibytes() {
    // Spaces between tokens fill the lines, up to a last one that decides
    let short = message("a");
    let long = |length: usize| format!("{}{}}}\n", short.trim_end_matches("}\n"), " ".repeat(length - short.len()));
    let stream = |bytes: usize| {
        let mut input = start("findings", "");
        let last = end("done");
        while bytes - input.len() - last.len() > 2_000_000 {
            input += &long(1_000_000);
        }
        let left = bytes - input.len() - last.len();
        input += &(long(left / 2) + &long(left - left / 2) + &last);
        assert_eq!(input.len(), bytes);
        input
    };
    assert_eq!(read(stream(268_435_456).as_bytes(), &Held::default()), ["+findings"]);
    let answers = read(stream(268_435_457).as_bytes(), &Held::default());
    assert!(answers.len() == 1 && answers[0].contains("more than 268435456 bytes"), "{answers:?}");
}

#[test]
fn patches_are_counted_over_the_stream() {
    let changes = |counts: &[usize], patch: &str| {
        let lines: String = counts.iter().map(|count| {
            let patches = vec![patch; *count].join(",");
            let item = format!(r#"{{"guid":"{}","number":16}}"#, GUIDS[0]);
            line("change", &format!(r#""do":"patch","item":{item},"patches":[{patches}]"#))
        }).collect();
        say(&[&start("changes", ""), &lines, "{\"kind\":\"end\"}\n"])
    };
    let small = r#"{"offset":0,"write":"00"}"#;
    assert_eq!(changes(&[64; 64], small), "+changes");
    assert!(changes(&[65], small).contains("65 are more than 64"));
    assert!(changes(&[&[64; 64][..], &[1]].concat(), small).contains("more than 4096 patches"));
    let find = |bytes: usize| format!(r#"{{"find":"{}","write":"00"}}"#, ".0".repeat(bytes));
    assert_eq!(changes(&[1], &find(4096)), "+changes");
    assert!(changes(&[1], &find(4097)).contains("more than 4096 bytes"));
    assert_eq!(changes(&[64; 4], &find(4096)), "+changes");
    assert!(changes(&[64, 64, 64, 64, 1], &find(4096)).contains("more than 1048576 bytes"));
}

#[test]
fn a_tree_is_as_deep_as_a_path_and_a_place() {
    // Each item lies in the body of the one before it and has one byte less
    let deep = |depth: u64| {
        let one = |i: u64| {
            let path = vec!["0"; i as usize + 1].join(".");
            item(&path, i, 4096 - i, &format!("{i}+{}", 4096 - i), "")
        };
        tree(&(1..depth).map(one).collect::<Vec<_>>())
    };
    assert_eq!(deep(128), "+tree 128");
    assert!(deep(129).contains("more than 128 rows"));
    // Each item lies in the data of the one before it, and so its place has one range more
    let packed = |depth: u64| {
        let mut place = String::new();
        let one = |i: u64| {
            let at = if i == 1 { 0 } else { 4094 + i };
            place = format!("{place} 0+1").trim_start().to_string();
            let path = vec!["0"; i as usize + 1].join(".");
            item(&path, at, 1, &place, &format!(r#","packing":"xor","inner":{{"at":{},"size":1}}"#, 4095 + i))
        };
        tree(&(1..=depth).map(one).collect::<Vec<_>>())
    };
    assert_eq!(packed(32), "+tree 33");
    assert!(packed(33).contains("33 are more than 32"));
}

#[test]
fn numbers_at_the_limit_overflow_nothing() {
    let most = 9_007_199_254_740_991u64;
    let huge = item("0.0", most, most, &format!("{most}+{most}"), &format!(r#","tail":{most},"alignment":{most}"#));
    assert!(tree(&[huge.replace("\"header\":0", &format!("\"header\":{most}"))]).contains("doesn't lie in"));
    let inner = format!(r#","packing":"xz","inner":{{"at":4096,"size":{most}}}"#);
    assert!(tree(&[item("0.0", 0, 1, "0+1", &inner)]).contains("behind the end"));
    let written = format!(r#""result":"moved","text":"a","written":{}"#, ranges(&format!("{most}+{most}")));
    assert!(say(&[&start("outcome", ""), &line("log", &written), &end("wrong-list")]).starts_with('-'));
    let pointer = format!(r#"{{"place":{},"type":"file"}}"#, ranges(&format!("{most}+{most}")));
    let finding = message("a").replace("\"text\"", &format!(r#""item":{pointer},"text""#));
    assert!(say(&[&start("findings", ""), &finding, &end("done")]).contains("behind the end"));
    assert_eq!(say(&[&start("tree", ""), &root(), &end("done")]), "+tree 1");
}
