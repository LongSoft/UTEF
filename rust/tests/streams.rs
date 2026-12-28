// SPDX-License-Identifier: BSD-2-Clause
//! Several streams in one input, and the lines between `start` and `end` that every content has

mod common;
use common::{end, hold, item, line, read, root, say, say_with, start, start_without_image};
use utef::held::Held;

fn signs(parts: &[&str]) -> String {
    read(parts.concat().as_bytes(), &Held::default()).iter().map(|one| one.chars().next().unwrap()).collect()
}

#[test]
fn a_refused_stream_spares_the_next_one() {
    let good = [start("findings", ""), end("done")].concat();
    assert_eq!(signs(&[]), "");
    assert_eq!(signs(&[&good, &good]), "++");
    for bad in ["{\"kind\":\"later\"}\n", "{\"a\":1}\n", "{\"a\":1e2}\n", "{\"kind\":7}\n", "{\"kind\":\"item\"}\n"] {
        let bad = good.replacen('\n', &format!("\n{bad}"), 1);
        assert_eq!(signs(&[&bad, &good]), "-+", "{bad}");
        assert_eq!(signs(&[&good, &bad, &good]), "+-+");
    }
    // A start with a wrong value still begins a stream
    assert_eq!(signs(&[&good.replace("\"utef\"", "\"other\""), &good]), "-+");
    assert_eq!(signs(&[&good.replace("\"version\":1", "\"version\":2"), &good]), "-+");
}

#[test]
fn a_violation_of_the_streams_ends_the_reading() {
    let good = [start("findings", ""), end("done")].concat();
    assert_eq!(signs(&[&good, &start("findings", ""), &good]), "+-");
    assert_eq!(signs(&[&good, "\n", &good]), "+~");
    assert_eq!(signs(&[&good, "{\"kind\":\"end\"}\n", &good]), "+~");
    assert_eq!(signs(&["x\n", &good]), "-");
    // Also in a stream that is refused already
    assert_eq!(signs(&[&start("findings", ""), "{\"a\":1}\n", "\n", &good]), "-");
    let refused = good.replace("done", "well");
    assert_eq!(signs(&[&refused, "rest"]), "-~");
}

#[test]
fn reasons_name_the_line() {
    assert!(say(&["\n"]).starts_with("-line 1: "));
    let good = [start("findings", ""), end("done")].concat();
    let input = [&good, &start("findings", ""), "{\"kind\":\"x\"}\n", &end("done")].concat();
    let answers = read(input.as_bytes(), &Held::default());
    assert!(answers[1].starts_with("-line 4: "), "{answers:?}");
}

#[test]
fn a_problem_stands_alone() {
    let problem = line("problem", r#""text":"a""#);
    for content in ["tree", "findings", "outcome", "run"] {
        let start = start_without_image(content, "");
        assert!(say(&[&start, &problem, &end("wrong-file")]).starts_with('+'), "{content}");
        assert!(say(&[&start, &problem, &end("done")]).contains("problem"));
        assert!(say(&[&start, &problem, &problem, &end("wrong-file")]).contains("follow"));
        assert!(say(&[&start, "{\"kind\":\"problem\"}\n", &end("wrong-file")]).contains("text is missing"));
    }
    let message = line("message", r#""level":"info","code":"A","text":"a""#);
    for content in ["tree", "findings", "outcome", "run"] {
        let start = start(content, "");
        assert!(say(&[&start, &message, &problem, &end("wrong-file")]).contains("directly"));
        assert!(say(&[&start, &problem, &message, &end("wrong-file")]).contains("follow"));
    }
    for last in ["{\"kind\":\"end\"}\n", &end("wrong-file"), &end("done")] {
        assert!(say(&[&start("changes", ""), &problem, last]).starts_with('-'));
    }
}

#[test]
fn an_image_is_named_where_it_has_to_be() {
    let message = line("message", r#""level":"info","code":"A","text":"a""#);
    assert!(say(&[&start_without_image("findings", ""), &message, &end("done")]).contains("image"));
    assert!(say(&[&start_without_image("outcome", ""), &end("wrong-list")]).contains("image"));
    assert!(say(&[&start_without_image("tree", ""), &root(), &end("done")]).contains("image"));
    assert_eq!(say(&[&start_without_image("run", ""), &message, &end("done")]), "+run");
    let pointing = message.replace("\"text\"", r#""item":{"place":[{"at":0,"size":1}],"type":"file"},"text""#);
    assert!(say(&[&start_without_image("run", ""), &pointing, &end("done")]).contains("image"));
    assert_eq!(say(&[&start("run", ""), &pointing, &end("done")]), "+run");
}

#[test]
fn another_image_refuses_every_content() {
    let held = hold(&root());
    for content in ["tree", "findings", "changes", "outcome", "run"] {
        for other in [start(content, "").replace("4096", "4095"), start(content, "").replace("5489", "5480")] {
            assert!(say_with(&[&other, &end("done")], &held).contains("another image"));
        }
    }
}

#[test]
fn only_one_stream_has_a_data_file() {
    let data = format!(r#","data":{{"sha256":"{}","size":4096}}"#, common::HASH);
    let tree = [start("tree", &data), root(), end("done")].concat();
    let answers = read([tree.as_str(), &tree].concat().as_bytes(), &Held::default());
    assert!(answers[0].contains("none is known") && answers[1].contains("second"), "{answers:?}");
}

#[test]
fn kinds_belong_to_their_content() {
    let kinds = ["item", "message", "change", "remark", "resolved", "refusal", "question", "note", "log", "module",
                 "call",
                 "interface", "variable", "handler", "access", "code", "hob", "service", "made-up", "state"];
    let fitting = [("tree", 2), ("findings", 1), ("changes", 1), ("outcome", 7), ("run", 12)];
    for (content, count) in fitting {
        let is_fitting = |kind: &&&str| {
            !say(&[&start(content, ""), &format!("{{\"kind\":\"{kind}\"}}\n"), &end("done")]).contains("doesn't belong")
        };
        assert_eq!(kinds.iter().filter(is_fitting).count(), count, "{content}");
    }
}

#[test]
fn messages_in_a_tree_follow_their_item() {
    let about = |place: &str, rest: &str| {
        let place = common::ranges(place);
        let item = format!(r#"{{"place":{place},"type":"padding"{rest}}}"#);
        line("message", &format!(r#""level":"info","code":"A","text":"a","item":{item}"#))
    };
    let one = item("0.0", 16, 8, "16+8", "");
    assert_eq!(common::tree(&[one.clone(), about("16+8", "")]), "+tree 2");
    assert_eq!(common::tree(&[one.clone(), about("16+8", r#","path":"7""#)]), "+tree 2");
    common::refuses(&[about("16+8", ""), one.clone()], "no item before");
    common::refuses(&[one.clone(), about("16+7", "")], "no item before");
    common::refuses(&[one.clone(), about("16+8", &format!(r#","guid":"{}""#, common::GUIDS[0]))], "no item before");
    let later = |line: String| line.replace("\"padding\"", "\"later\"");
    assert_eq!(common::tree(&[later(one.clone()), later(about("16+8", ""))]), "+tree 2");
    common::refuses(&[one, later(about("16+8", ""))], "no item before");
}
