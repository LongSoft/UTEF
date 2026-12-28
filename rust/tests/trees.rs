// SPDX-License-Identifier: BSD-2-Clause
//! The items of a tree: rows, places, packed data and joined data

mod common;
use common::{end, item, line, refuses, root, say, start, tree, GUIDS};

const CONTINUES: &str = r#","continues":{"place":[{"at":100,"size":50}],"type":"padding"}"#;

/// An item with packed data that is unpacked behind the image, and an item in that
fn packed(size: u64) -> Vec<String> {
    let inner = format!(r#","packing":"lzma","inner":{{"at":4096,"size":{size}}}"#);
    vec![item("0.0", 100, 50, "100+50", &inner), item("0.0.0", 4106, 20, "100+50 10+20", "")]
}

/// An item at 100 whose data goes on at 200, with an item that reaches over both
fn joined() -> Vec<String> {
    vec![
        item("0.0", 100, 50, "100+50", r#","inner":{"at":4096,"size":80}"#),
        item("0.0.0", 4136, 20, "100+50 40+20", &format!(",\"image_ranges\":{}", common::ranges("140+10 200+10"))),
        item("0.1", 200, 30, "200+30", CONTINUES),
    ]
}

/// The same lines with something replaced in one of them
fn with(mut lines: Vec<String>, number: usize, old: &str, new: &str) -> Vec<String> {
    assert!(lines[number].contains(old), "{old}");
    lines[number] = lines[number].replacen(old, new, 1);
    lines
}

#[test]
fn the_root_covers_the_image() {
    let one = |root: &str| say(&[&start("tree", ""), root, &end("done")]);
    assert_eq!(one(&root()), "+tree 1");
    assert_eq!(one(&root().replace(r#""header":0,"body":4096"#, r#""header":96,"body":3999,"tail":1"#)), "+tree 1");
    for (old, new) in [
        ("\"body\":4096", "\"body\":4095"), (r#""at":0,"header""#, r#""at":1,"header""#), ("\"0\"", "\"1\""),
        ("\"0\"", "\"0.0\""), ("\"size\":4096", "\"size\":4095"), (r#""at":0,"header""#,
        r#""alignment":1,"at":0,"header""#),
        (r#""at":0,"header""#, r#""packing":"lzma","at":0,"header""#),
        (r#""at":0,"header""#, r#""inner":{"at":4096,"size":0},"at":0,"header""#),
        (r#""at":0,"header""#, r#""image_ranges":[{"at":0,"size":1}],"at":0,"header""#),
    ] {
        assert!(root().contains(old));
        assert!(one(&root().replacen(old, new, 1)).starts_with('-'), "{new}");
    }
    assert!(one("").contains("no items"));
    assert!(tree(&[root()]).contains("second root"));
}

#[test]
fn rows_have_no_gaps() {
    let a = || item("0.0", 0, 100, "0+100", "");
    let b = || item("0.1", 100, 100, "100+100", "");
    let a_a = || item("0.0.0", 10, 10, "10+10", "");
    let b_a = || item("0.1.0", 110, 10, "110+10", "");
    assert_eq!(tree(&[a(), a_a(), b(), b_a()]), "+tree 5");
    // Items of one level after the other keep all rules of the text too
    assert_eq!(tree(&[a(), b(), a_a(), b_a()]), "+tree 5");
    assert_eq!(tree(&[a(), b(), b_a(), a_a()]), "+tree 5");
    refuses(&[b()], "row 0 was skipped");
    refuses(&[a(), b(), a()], "twice");
    refuses(&[a_a(), a()], "before the one around it");
    refuses(&[a(), b_a(), b()], "before the one around it");
    refuses(&[a(), item("0.0.1", 10, 10, "10+10", "")], "row 0 was skipped");
    refuses(&[item("1.0", 10, 10, "10+10", "")], "before the one around it");
}

#[test]
fn items_lie_in_the_body_one_behind_the_other() {
    let outer = || item("0.0", 100, 50, "100+60", ",\"tail\":4").replace("\"header\":0", "\"header\":6");
    assert_eq!(tree(&[outer(), item("0.0.0", 106, 50, "106+50", "")]), "+tree 3");
    for (at, size) in [(105, 10), (150, 7), (99, 1), (156, 1), (0, 0), (157, 0)] {
        refuses(&[outer(), item("0.0.0", at, size, &format!("{at}+{size}"), "")], "doesn't lie in");
    }
    // Empty items can lie at both ends
    for at in [106, 156] {
        assert_eq!(tree(&[outer(), item("0.0.0", at, 0, &format!("{at}+0"), "")]), "+tree 3");
    }
    let two = |at: u64, alignment: &str| {
        tree(&[item("0.0", 100, 10, "100+10", alignment), item("0.1", at, 10, &format!("{at}+10"), "")])
    };
    assert!(two(110, "").starts_with('+') && two(109, "").starts_with('-') && two(90, "").starts_with('-'));
    assert!(two(114, ",\"alignment\":4").starts_with('+') && two(113, ",\"alignment\":4").starts_with('-'));
    // Two items never begin at the same offset, also if one is empty
    assert!(tree(&[item("0.0", 9, 0, "9+0", ""), item("0.1", 9, 5, "9+5", "")]).starts_with('-'));
    assert!(tree(&[item("0.0", 4, 5, "4+5", ""), item("0.1", 9, 0, "9+0", "")]).starts_with('+'));
    refuses(&[item("0.0", 4090, 4, "4090+4", ",\"alignment\":3")], "doesn't lie in");
}

#[test]
fn places_are_those_of_the_bytes() {
    assert_eq!(tree(&[item("0.0", 16, 8, "16+8", "")]), "+tree 2");
    for place in ["16+9", "17+8", "0+4096 16+8", "16+8 0+8"] {
        refuses(&[item("0.0", 16, 8, place, "")], "the place is not");
    }
    assert_eq!(tree(&packed(30)), "+tree 3");
    for place in ["100+50 11+20", "100+50 10+21", "4106+20", "100+51 10+20", "100+50 100+50 10+20"] {
        refuses(&with(packed(30), 1, &common::ranges("100+50 10+20"), &common::ranges(place)), "the place is not");
    }
}

#[test]
fn an_item_is_named_by_place_and_type() {
    let same = |rest: &str| tree(&[item("0.0", 0, 9, "0+9", ""), item("0.0.0", 0, 9, "0+9", rest)]);
    assert_eq!(same(r#","type":"free-space""#), "+tree 3");
    assert!(same("").contains("same place and type"));
    let inner = |at: u64| format!(r#","type":"free-space","packing":"xz","inner":{{"at":{at},"size":9}}"#);
    assert_eq!(tree(&[item("0.0", 0, 9, "0+9", ""), item("0.0.0", 0, 9, "0+9", &inner(4096))]), "+tree 3");
    // Another place, as it begins with that of the item around it
    let deeper = item("0.0.0", 4096, 9, "0+9 0+9", &inner(4105));
    assert_eq!(tree(&[item("0.0", 0, 9, "0+9", &inner(4096)), deeper]), "+tree 3");
}

#[test]
fn unpacked_data_lies_behind_the_image() {
    refuses(&with(packed(30), 0, "4096", "4095"), "doesn't begin at 4096");
    refuses(&with(packed(30), 0, "4096", "4097"), "doesn't begin at 4096");
    refuses(&packed(29), "doesn't lie in");
    let mut second = packed(30);
    second.push(item("0.1", 200, 5, "200+5", r#","packing":"later-one","inner":{"at":4126,"size":4294963170}"#));
    assert_eq!(tree(&second), "+tree 4");
    // The end of the last inner is bounded like a file, also if no data file is named
    refuses(&with(second.clone(), 2, "4294963170", "4294963171"), "behind the end");
    refuses(&with(second, 2, "4126", "4127"), "doesn't begin at 4126");
}

#[test]
fn packed_items_without_inner_have_ordinary_children() {
    let outer = item("0.0", 100, 50, "100+50", r#","packing":"huffman""#);
    let lines = |at: u64| vec![outer.clone(), item("0.0.0", at, 9, &format!("{at}+9"), "")];
    assert_eq!(tree(&lines(100)), "+tree 3");
    refuses(&lines(142), "doesn't lie in");
}

#[test]
fn joined_data_has_one_rest() {
    assert_eq!(tree(&joined()), "+tree 4");
    // The rest can lie before the item, and its line then comes first
    let rest_first = [
        item("0.0", 20, 30, "20+30", CONTINUES),
        item("0.1", 100, 50, "100+50", r#","inner":{"at":4096,"size":80}"#),
        item("0.1.0", 4136, 20, "100+50 40+20", &format!(",\"image_ranges\":{}", common::ranges("20+10 140+10"))),
    ];
    assert_eq!(tree(&rest_first), "+tree 4");
    refuses(&joined()[..2], "no item continues the item 0.0");
    let mut second = joined();
    second.push(joined()[2].replace("0.1", "0.2").replace("200", "300"));
    refuses(&second, "another item continues");
    refuses(&with(joined(), 0, "\"size\":80", "\"size\":81"), "another size");
    refuses(&with(joined(), 0, "\"size\":80", "\"size\":49"), "smaller");
    let continues = &format!(r#"{},"type":"padding"}}}}"#, common::ranges("100+50"));
    for other in [
        format!(r#"{},"type":"free-space"}}}}"#, common::ranges("100+50")),
        format!(r#"{},"type":"padding"}}}}"#, common::ranges("100+49")),
        format!(r#"{},"type":"padding"}}}}"#, common::ranges("200+30")),
        format!(r#"{},"type":"padding","guid":"{}"}}}}"#, common::ranges("100+50"), GUIDS[0]),
    ] {
        assert!(tree(&with(joined(), 2, continues, &other)).starts_with('-'), "{other}");
    }
    refuses(&with(joined(), 0, ",\"inner\"", r#","packing":"chunks","inner""#), "image_ranges is not allowed");
    let own_type = r#""type":"padding","subtype":"data""#;
    refuses(&with(joined(), 2, own_type, r#""type":"free-space""#), "another type");
}

#[test]
fn a_rest_has_only_a_body() {
    for (old, new) in [
        (r#""header":0,"body":30"#, r#""header":1,"body":29"#), (r#""header":0,"body":30"#,
        r#""header":0,"body":29,"tail":1"#),
        ("\"header\":0", r#""alignment":1,"header":0"#), ("\"header\":0", r#""packing":"lz4","header":0"#),
        ("\"header\":0", r#""inner":{"at":4176,"size":1},"header":0"#),
        ("\"header\":0", r#""image_ranges":[{"at":200,"size":30}],"header":0"#),
    ] {
        assert!(tree(&with(joined(), 2, old, new)).starts_with('-'), "{new}");
    }
    let mut child = joined();
    child.push(item("0.1.0", 200, 1, "200+1", ""));
    refuses(&child, "has an item in it");
}

#[test]
fn image_ranges_belong_to_joined_data() {
    let ranges = |new: &str| tree(&with(joined(), 1, &common::ranges("140+10 200+10"), new));
    for good in ["140+10", "0+4096", "4096+0", "0+1 1+1"] {
        assert!(ranges(&common::ranges(good)).starts_with('+'), "{good}");
    }
    for bad in ["200+10 140+10", "0+2 1+1", "0+0 0+1", "4096+1", "0+1 1+1 2+1"] {
        assert!(ranges(&common::ranges(bad)).starts_with('-'), "{bad}");
    }
    assert!(ranges("[]").starts_with('-'));
    refuses(&with(joined(), 1, ",\"image_ranges\"", ",\"x-image_ranges\""), "missing");
    refuses(&[item("0.0", 0, 1, "0+1", r#","image_ranges":[{"at":0,"size":1}]"#)], "not allowed");
    // Data that was unpacked from joined data lies at no place of the image any more
    let mut deeper = joined();
    let ranges = r#","packing":"lz4","inner":{"at":4176,"size":5},"image_ranges":[{"at":0,"size":1}]"#;
    deeper[1] = item("0.0.0", 4136, 20, "100+50 40+20", ranges);
    deeper.insert(2, item("0.0.0.0", 4176, 5, "100+50 40+20 0+5", ""));
    assert_eq!(tree(&deeper), "+tree 5");
    // An item in unpacked data can't be joined
    refuses(&with(packed(30), 1, "\"kind\"", r#""inner":{"at":4126,"size":20},"kind""#), "joined data lies in");
}

#[test]
fn types_have_their_fields() {
    let one = |rest: &str| tree(&[item("0.0", 0, 9, "0+9", rest)]).starts_with('+');
    let guid = format!(r#","guid":"{}""#, GUIDS[0]);
    let file = r#","type":"file","subtype":"raw""#;
    assert!(one(&format!("{file},\"number\":1")) && one(&format!("{file},\"number\":1{guid}")));
    assert!(!one(file) && !one(&format!("{file},\"number\":256")));
    assert!(!one(&format!(r#"{file},"number":1{guid},"name":"a""#)));
    assert!(one(r#","type":"file","subtype":"later","number":1"#) && !one(r#","type":"file","number":1"#));
    assert!(!one(r#","type":"file","subtype":"Later","number":1"#));
    assert!(one(r#","type":"free-space""#) && one(r#","type":"free-space","subtype":"later""#));
    assert!(one(&format!(r#","type":"volume","subtype":"ffs2"{guid}"#)));
    assert!(!one(r#","type":"volume","subtype":"ffs2","number":1"#));
    assert!(!one(&format!(r#","type":"region","subtype":"bios"{guid}"#)) && !one(r#","type":"region""#));
    assert!(one(r#","type":"intel-microcode","microcode":"0x906ea""#) && !one(r#","type":"intel-microcode""#));
    assert!(!one(r#","type":"padding","subtype":"zero","microcode":"0x1""#));
    for (rest, is_good) in [
        (",\"tail\":0", false), (",\"alignment\":0", false), (",\"later\":null", true), (",\"module\":1", false),
        (r#","coverage":{"amount":"full","by":"hash","result":"valid"}"#, true),
        (r#","coverage":{"amount":"full","by":"hash"}"#, false), (",\"coverage\":[]", false), (r#","info":"""#,
        false),
        (r#","packing":"Lzma""#, false), (r#","address":"0xfff00000""#, true), (",\"address\":5", false),
    ] {
        assert_eq!(one(rest), is_good, "{rest}");
    }
}

#[test]
fn any_other_type_has_its_fields_or_not() {
    let one = |rest: &str| tree(&[item("0.0", 0, 9, "0+9", &format!(r#","type":"later"{rest}"#))]).starts_with('+');
    let guid = format!(r#","guid":"{}""#, GUIDS[0]);
    let fields = [r#","subtype":"later""#, ",\"number\":255", guid.as_str(), r#","microcode":"0x906ea""#];
    for choice in 0..1 << fields.len() {
        let some = fields.iter().enumerate().filter(|(i, _)| choice >> i & 1 == 1).map(|(_, field)| *field);
        assert!(one(&some.collect::<String>()), "{choice}");
    }
    // Their form counts as ever, and so does the rule on name and guid
    for bad in [
        r#","subtype":"Later""#, ",\"subtype\":7", ",\"number\":256", r#","number":"1""#, r#","guid":"later""#,
        ",\"microcode\":7", r#","microcode":"906ea""#, &format!(r#"{guid},"name":"a""#),
    ] {
        assert!(!one(bad), "{bad}");
    }
    assert!(tree(&[item("0.0", 0, 9, "0+9", r#","type":"Later""#)]).starts_with('-'));
    assert_eq!(say(&[&start("tree", ""), &root().replace("\"image\",", "\"later\","), &end("done")]), "+tree 1");
}

#[test]
fn types_are_the_same_if_their_names_are() {
    let two = |outer: &str, inner: &str| {
        let one = |path: &str, kind: &str| item(path, 0, 9, "0+9", &format!(r#","type":"{kind}""#));
        tree(&[one("0.0", outer), one("0.0.0", inner)])
    };
    assert_eq!(two("later", "later-too"), "+tree 3");
    assert!(two("later", "later").contains("same place and type"));
    // The two parts of an item
    let own_type = r#""type":"padding","subtype":"data""#;
    let first = with(joined(), 0, own_type, r#""type":"later""#);
    let both = with(first.clone(), 2, own_type, r#""type":"later""#);
    let continues = |kind: &str| {
        with(both.clone(), 2, r#""type":"padding"}"#, &format!(r#""type":"{kind}"}}"#))
    };
    assert_eq!(tree(&continues("later")), "+tree 4");
    refuses(&continues("later-too"), "no item fits");
    refuses(&continues("padding"), "no item fits");
    let other = with(first, 2, own_type, r#""type":"later-too""#);
    refuses(&with(other, 2, r#""type":"padding"}"#, r#""type":"later"}"#), "another type");
}

#[test]
fn a_tree_is_finished() {
    let one = |last: &str| say(&[&start("tree", ""), &root(), last]);
    assert!(one(&end("wrong-file")).contains("not finished"));
    assert!(one(&line("end", r#""exit":"done""#)).contains("exit_code"));
}
