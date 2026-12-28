// SPDX-License-Identifier: BSD-2-Clause
//! Which items of a held tree the lines of other streams mean

mod common;
use common::{end, hold, item, line, ranges, root, say, say_with, start, start_without_image, tree, GUIDS};
use utef::held::Held;

/// What is said about a finding for each of these places, given as in [`ranges`] with a type behind a colon
fn find(held: &Held, places: &[&str]) -> String {
    let lines: String = places.iter().map(|place| {
        let (place, kind) = place.split_once(':').unwrap();
        let item = format!(r#"{{"place":{},"type":"{kind}"}}"#, ranges(place));
        line("message", &format!(r#""level":"info","code":"A","text":"a","item":{item}"#))
    }).collect();
    say_with(&[&start("findings", ""), &lines, &end("done")], held)
}

/// Whether a list of these changes is accepted, and the items it means
fn change(held: &Held, change: &str) -> String {
    say_with(&[&start("changes", ""), &line("change", change), "{\"kind\":\"end\"}\n"], held)
}

fn small_tree() -> Held {
    let inner = r#","packing":"lzma","inner":{"at":4096,"size":100}"#;
    hold(&[
        root(),
        item("0.0", 100, 200, "100+200", ""),
        item("0.0.0", 100, 100, "100+100", inner),
        item("0.0.0.0", 4096, 60, "100+100 0+60", ""),
        item("0.0.0.0.0", 4096, 60, "100+100 0+60", r#","type":"free-space""#),
        item("0.0.0.1", 4160, 10, "100+100 64+10", ""),
        item("0.0.1", 200, 0, "200+0", ""),
        item("0.0.2", 201, 99, "201+99", ""),
    ].concat())
}

#[test]
fn what_fits_exactly_comes_first() {
    let held = small_tree();
    let places = ["100+200:padding", "100+100 0+60:padding", "100+100 0+60:free-space", "200+0:padding"];
    assert_eq!(find(&held, &places), "+findings 2:0.0 3:0.0.0.0 4:0.0.0.0.0 5:0.0.1");
}

#[test]
fn the_smallest_item_around_comes_next() {
    let held = small_tree();
    for (place, path) in [
        ("150+1:file", "0.0.0"), ("100+100:file", "0.0.0"), ("0+1:file", "0"), ("199+2:file", "0.0"),
        // Of two equal ones the last in the order of the tree
        ("100+100 0+60:file", "0.0.0.0.0"), ("100+100 5+5:file", "0.0.0.0.0"), ("100+100 64+10:file", "0.0.0.1"),
        // Between the items there: one range less
        ("100+100 60+4:file", "0.0.0"), ("100+100 0+61:file", "0.0.0"), ("100+100 9000+1:file", "0.0.0"),
        // No item there has an inner, or none is there
        ("100+100 0+60 1+1:file", "0.0.0.0.0"), ("100+100 1+1 1+1:file", "0.0.0.0.0"), ("101+1 1+1:file", "0.0.0"),
        // Empty places lie at the ends of an item too
        ("300+0:file", "0.0.2"), ("4096+0:file", "0"), ("200+0:file", "0.0.1"), ("100+100 100+0:file", "0.0.0"),
        ("100+100 60+0:file", "0.0.0.0.0"), ("100+100 74+0:file", "0.0.0.1"),
    ] {
        assert_eq!(find(&held, &[place]), format!("+findings 2:{path}"), "{place}");
    }
    assert!(find(&held, &["4096+1:file"]).contains("behind the end of the image"));
}

#[test]
fn a_reader_without_a_tree_looks_for_nothing() {
    let place = ["1+1:file"];
    assert_eq!(find(&Held::default(), &place), "+findings");
    // Told to look, but without the image or its tree
    let held = Held { looks_for_items: true, ..Held::default() };
    assert!(find(&held, &place).contains("not held"));
    assert_eq!(find(&held, &[]), "+findings");
    assert_eq!(change(&held, r#""do":"keep","item":{"region":"bios"}"#), "+changes");
}

#[test]
fn outcomes_and_runs_tell_what_they_are_about() {
    let held = small_tree();
    let at = |place: &str| format!(r#"{{"place":{},"type":"file"}}"#, ranges(place));
    let (one, two) = (at("150+1"), at("0+1"));
    let question = r#""risk":"recovery","allowed":true,"text":"a""#;
    let lines = [
        line("remark", &format!(r#""level":"info","text":"a","items":[{one},{two}]"#)),
        line("log", &format!(r#""result":"packed","text":"a","causes":[{one}]"#)),
        line("question", &format!(r#"{question},"items":[{{"text":"a"}},{{"item":{two}}}]"#)),
        line("question", &format!(r#"{question},"items":[{{"text":"a"}}]"#)),
        line("note", &format!(r#""text":"a","item":{one}"#)),
    ].concat();
    assert_eq!(say_with(&[&start("outcome", ""), &lines, &end("wrong-file")], &held), "+outcome 2:0.0.0,0 4:0 6:0.0.0");
    let refusal = line("refusal", &format!(r#""reason":"build","tried":{{"item":{one}}}"#));
    assert_eq!(say_with(&[&start("outcome", ""), &refusal, &end("refused")], &held), "+outcome");
    let module = line("module", &format!(r#""id":1,"role":"main","item":{one}"#));
    assert_eq!(say_with(&[&start("run", ""), &module, &end("done")], &held), "+run 2:0.0.0");
    let blind = Held { looks_for_items: true, ..Held::default() };
    assert!(say_with(&[&start("outcome", ""), &refusal, &end("refused")], &blind).contains("not held"));
}

fn tree_for_changes() -> Held {
    let typed = |kind: &str, number: u8, guid: &str| {
        let guid = if guid.is_empty() { String::new() } else { format!(r#","guid":"{guid}""#) };
        format!(r#","type":"{kind}","subtype":"unknown","number":{number}{guid}"#)
    };
    let section = |number, guid| typed("section", number, guid);
    hold(&[
        root(),
        // The second child comes first in the lines, but not in the tree
        item("0.0", 0, 1000, "0+1000", &typed("file", 2, GUIDS[0])),
        item("0.1", 1000, 1000, "1000+1000", &typed("file", 2, GUIDS[1])),
        item("0.1.0", 1000, 100, "1000+100", &section(24, GUIDS[0])),
        item("0.1.1", 1100, 100, "1100+100", &section(24, GUIDS[1])),
        item("0.1.2", 1200, 100, "1200+100", &section(2, GUIDS[0])),
        item("0.1.2.0", 1200, 100, "1200+100", &typed("file", 2, "")),
        item("0.1.2.0.0", 1200, 50, "1200+50", &section(24, "")),
        item("0.0.0", 0, 100, "0+100", &section(24, "")),
        item("0.0.0.0", 0, 50, "0+50", &section(24, "")),
        item("0.2", 2000, 100, "2000+100", &format!(r#","type":"volume","subtype":"ffs2","guid":"{}""#, GUIDS[0])),
        item("0.3", 2100, 100, "2100+100", r#","type":"region","subtype":"bios""#),
        item("0.4", 2200, 100, "2200+100", r#","type":"region","subtype":"of-later""#),
        item("0.5", 2300, 100, "2300+100", r#","type":"amd-microcode","microcode":"0xa210""#),
        item("0.6", 2400, 100, "2400+100", r#","type":"intel-microcode","microcode":"0xa210""#),
        item("0.7", 2500, 100, "2500+100", r#","type":"intel-microcode","microcode":"0x906ea""#),
        item("0.8", 2600, 100, "2600+100", r#","type":"intel-microcode","microcode":"0x906ea""#),
    ].concat())
}

#[test]
fn changes_find_items_by_each_form() {
    let held = tree_for_changes();
    let keep = |item: &str| {
        let item = item.replace("G1", GUIDS[0]).replace("G2", GUIDS[1]).replace("G3", GUIDS[2]);
        change(&held, &format!(r#""do":"keep","item":{{{item}}}"#))
    };
    for (item, paths) in [
        (r#""guid":"G1""#, "0.0"),
        // In the order of the tree: two in the file with this GUID, and one with a GUID of its own
        (r#""guid":"G1","number":24,"which":"all""#, "0.0.0,0.0.0.0,0.1.0"),
        (r#""guid":"G1","number":24,"which":"3/3""#, "0.1.0"),
        (r#""guid":"G2","number":24,"which":"all""#, "0.1.0,0.1.1"),
        (r#""guid":"G2","number":2"#, "0.1.2"),
        (r#""volume":"G1""#, "0.2"),
        (r#""region":"bios""#, "0.3"),
        (r#""microcode":"0xa210","which":"2/2""#, "0.6"),
        (r#""microcode":"0xa20f10""#, "0.5"),
        (r#""microcode":"0x906ea","which":"1/2""#, "0.7"),
        (r#""place":[{"at":2100,"size":100}],"type":"region""#, "0.3"),
    ] {
        assert_eq!(keep(item), format!("+changes 2:{paths}"), "{item}");
    }
    for item in [
        r#""guid":"G3""#, r#""guid":"G3","which":"all""#, r#""guid":"G1","number":24"#,
        r#""guid":"G1","number":2"#,
        r#""guid":"G1","number":24,"which":"1/2""#, r#""guid":"G1","which":"1/2""#, r#""volume":"G2""#,
        r#""region":"me""#, r#""region":"unknown""#, r#""microcode":"0x906ea""#, r#""microcode":"0x9006fea""#,
        r#""place":[{"at":2100,"size":99}],"type":"region""#,
        r#""place":[{"at":2100,"size":100}],"type":"file""#,
        r#""place":[{"at":2100,"size":100}],"type":"region","guid":"G1""#,
    ] {
        assert!(keep(item).starts_with('-'), "{item}");
    }
}

#[test]
fn only_a_patch_by_guid_may_fit_any_number() {
    let held = tree_for_changes();
    let patch = |item: &str| {
        let item = item.replace("G1", GUIDS[0]).replace("G3", GUIDS[2]);
        change(&held, &format!(r#""do":"patch","item":{{{item}}},"patches":[{{"offset":0,"write":"00"}}]"#))
    };
    assert_eq!(patch(r#""guid":"G1","number":24"#), "+changes 2:0.0.0,0.0.0.0,0.1.0");
    assert_eq!(patch(r#""guid":"G3","number":24"#), "+changes 2:");
    assert!(patch(r#""guid":"G3","number":24,"which":"all""#).starts_with('-'));
    assert_eq!(patch(r#""place":[{"at":0,"size":50}],"type":"section""#), "+changes 2:0.0.0.0");
    assert!(patch(r#""place":[{"at":0,"size":51}],"type":"section""#).starts_with('-'));
}

/// A volume, a region and a microcode, and then these lines, the first of which is the item 0.3 at 1000
fn tree_beside(lines: &[String]) -> Held {
    let guid = format!(r#","guid":"{}""#, GUIDS[0]);
    let known = [
        root(),
        item("0.0", 0, 100, "0+100", &format!(r#","type":"volume","subtype":"ffs2"{guid}"#)),
        item("0.0.0", 0, 90, "0+90", &format!(r#","type":"file","subtype":"raw","number":2{guid}"#)),
        item("0.0.0.0", 0, 80, "0+80", r#","type":"section","subtype":"pe32","number":16"#),
        item("0.1", 100, 100, "100+100", r#","type":"region","subtype":"bios""#),
        item("0.2", 200, 100, "200+100", r#","type":"intel-microcode","microcode":"0x906ea""#),
    ];
    hold(&(known.concat() + &lines.concat()))
}

/// The forms that a change can name its item by but the place, and what each fits beside harmless items
fn changes_by_name() -> [(String, &'static str); 6] {
    let guid = GUIDS[0];
    let patches = r#""patches":[{"offset":0,"write":"00"}]"#;
    [
        (format!(r#""do":"keep","item":{{"guid":"{guid}"}}"#), "0.0.0"),
        (format!(r#""do":"keep","item":{{"guid":"{guid}","number":16}}"#), "0.0.0.0"),
        // This may fit nothing, and doesn't here
        (format!(r#""do":"patch","item":{{"guid":"{}","number":16}},{patches}"#, GUIDS[2]), ""),
        (format!(r#""do":"keep","item":{{"volume":"{guid}"}}"#), "0.0"),
        (r#""do":"keep","item":{"region":"bios"}"#.to_string(), "0.1"),
        (r#""do":"keep","item":{"microcode":"0x906ea"}"#.to_string(), "0.2"),
    ]
}

#[test]
fn an_unknown_type_that_could_be_meant_refuses_a_change() {
    let later = |fields: &str| item("0.3", 1000, 100, "1000+100", &format!(r#","type":"later"{fields}"#));
    let inside = |path: &str, kind: &str| {
        let fields = if kind == "file" || kind == "section" { ",\"number\":7" } else { "" };
        let subtype = if kind.starts_with("later") { "" } else { r#","subtype":"unknown""# };
        item(path, 1000, 100, "1000+100", &format!(r#","type":"{kind}"{subtype}{fields}"#))
    };
    let guid = format!(r#","guid":"{}""#, GUIDS[1]);
    for lines in [
        vec![later(",\"number\":0")], vec![later(&guid)], vec![later(r#","microcode":"0x0""#)],
        vec![later(""), inside("0.3.0", "section")],
        vec![later(""), inside("0.3.0", "volume"), inside("0.3.0.0", "section")],
        vec![later(""), inside("0.3.0", "later-too"), inside("0.3.0.0", "section")],
        // The file is around the item and not in it
        vec![inside("0.3", "file"), inside("0.3.0", "later"), inside("0.3.0.0", "section")],
        // A section in a file is fine, the one behind it isn't
        vec![
            later(""), item("0.3.0", 1000, 50, "1000+50", r#","type":"file","subtype":"raw","number":7"#),
            item("0.3.0.0", 1000, 50, "1000+50", r#","type":"section","subtype":"pe32","number":7"#),
            item("0.3.1", 1050, 50, "1050+50", r#","type":"section","subtype":"pe32","number":7"#),
        ],
    ] {
        let held = tree_beside(&lines);
        for (by_name, _) in changes_by_name() {
            let answer = change(&held, &by_name);
            assert!(answer.starts_with('-') && answer.contains("type later"), "{answer} {by_name} {lines:?}");
        }
        let place = |kind: &str| {
            change(&held, &format!(r#""do":"keep","item":{{"place":{},"type":"{kind}"}}"#, ranges("0+80")))
        };
        assert_eq!(place("section"), "+changes 2:0.0.0.0");
        assert!(place("later").starts_with('-'));
        // What isn't a change can point to it
        assert_eq!(find(&held, &["1000+100:later"]).matches(":0.3").count(), 1);
    }
}

#[test]
fn an_unknown_type_that_is_nothing_of_that_does_no_harm() {
    let later = |path: &str| item(path, 1000, 100, "1000+100", r#","type":"later","subtype":"later""#);
    let file = |path: &str| item(path, 1000, 100, "1000+100", r#","type":"file","subtype":"raw","number":7"#);
    let section = |path: &str| item(path, 1000, 100, "1000+100", r#","type":"section","subtype":"pe32","number":7"#);
    for lines in [
        vec![], vec![later("0.3")], vec![later("0.3"), file("0.3.0"), section("0.3.0.0")],
        vec![file("0.3"), section("0.3.0"), later("0.3.0.0")],
        // Unknown names of known types
        vec![item("0.3", 1000, 100, "1000+100", r#","type":"region","subtype":"later""#)],
        vec![item("0.3", 1000, 100, "1000+100", r#","type":"free-space","subtype":"later","packing":"later""#)],
    ] {
        let held = tree_beside(&lines);
        for (by_name, path) in changes_by_name() {
            assert_eq!(change(&held, &by_name), format!("+changes 2:{path}"), "{lines:?}");
        }
        for unknown in [r#""region":"later""#, r#""region":"unknown""#] {
            assert!(change(&held, &format!(r#""do":"keep","item":{{{unknown}}}"#)).starts_with('-'));
        }
    }
}

#[test]
fn what_points_to_an_unknown_type_finds_it() {
    let later = |path: &str, kind: &str| item(path, 1000, 100, "1000+100", &format!(r#","type":"{kind}""#));
    let held = tree_beside(&[later("0.3", "later"), later("0.3.0", "later-too")]);
    let places = ["1000+100:later", "1000+100:later-too", "1000+100:later-one", "1000+100:file", "1001+1:later"];
    // One that isn't there is as good as any other wrong type
    assert_eq!(find(&held, &places), "+findings 2:0.3 3:0.3.0 4:0.3.0 5:0.3.0 6:0.3.0");
}

#[test]
fn changes_without_an_image_are_looked_for_too() {
    let by_guid = line("change", &format!(r#""do":"keep","item":{{"guid":"{}"}}"#, GUIDS[0]));
    let lines = [&start_without_image("changes", ""), &by_guid, "{\"kind\":\"end\"}\n"];
    assert_eq!(say_with(&lines, &tree_for_changes()), "+changes 2:0.0");
    assert_eq!(say(&lines), "+changes");
}

/// A generator of numbers that is the same in each run
struct Random(u64);

impl Random {
    fn below(&mut self, end: u64) -> u64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        self.0 % end.max(1)
    }
}

type Place = Vec<(u64, u64)>;

struct Made {
    path: Vec<u64>,
    place: Place,
}

/// Fills a space with items in items, and returns the lines of each level behind those above it
fn fill(
    random: &mut Random,
    around: &Made,
    room: (u64, u64),
    depth: u64,
    base: u64,
    data_end: &mut u64,
    out: &mut Vec<(Made, String)>,
) {
    let mut at = room.0;
    for row in 0..random.below(4) {
        at += random.below(3);
        let size = random.below((room.0 + room.1).saturating_sub(at) + 1);
        if at + size > room.0 + room.1 {
            break;
        }
        let mut place = around.place.clone();
        *place.last_mut().unwrap() = (at - base, size);
        let made = Made { path: [&around.path[..], &[row]].concat(), place };
        let path = made.path.iter().map(u64::to_string).collect::<Vec<_>>().join(".");
        let text = made.place.iter().map(|one| format!("{}+{}", one.0, one.1)).collect::<Vec<_>>().join(" ");
        // The type makes items at the same place differ
        let kinds = ["free-space", "vss-store", "ftw-store", "fdc-store", "sysf-store", "evsa-store", "cmdb-store"];
        let kind = format!(r#","type":"{}""#, kinds[out.len() % kinds.len()]);
        let is_packed = random.below(4) == 0 && depth < 5;
        let inner = if is_packed { (*data_end, random.below(40)) } else { (0, 0) };
        let rest = if is_packed {
            *data_end += inner.1;
            format!(r#"{kind},"packing":"lz4","inner":{{"at":{},"size":{}}}"#, inner.0, inner.1)
        } else {
            kind
        };
        out.push((made, item(&path, at, size, &text, &rest)));
        let i = out.len() - 1;
        if depth < 5 {
            let mut around = Made { path: out[i].0.path.clone(), place: out[i].0.place.clone() };
            if is_packed {
                around.place.push((0, 0));
                fill(random, &around, inner, depth + 1, inner.0, data_end, out);
            } else {
                fill(random, &around, (at, size), depth + 1, base, data_end, out);
            }
        }
        at += size.max(1);
    }
}

/// The search as the text describes it, through all items for each number of ranges
fn slow_search(items: &[&Made], place: &Place) -> Vec<u64> {
    for length in (1..=place.len()).rev() {
        let (last, before) = place[..length].split_last().unwrap();
        let around = items.iter().filter(|item| {
            let own = item.place[item.place.len() - 1];
            item.place.len() == length && item.place[..length - 1] == *before
                && own.0 <= last.0 && last.0 + last.1 <= own.0 + own.1
        });
        let best = around.min_by_key(|item| (item.place[length - 1].1, std::cmp::Reverse(item.path.clone())));
        if let Some(best) = best {
            return best.path.clone();
        }
    }
    panic!("nothing lies around {place:?}");
}

#[test]
fn the_fast_search_finds_what_a_slow_one_does() {
    let mut random = Random(0x1234_5678_9abc_def1);
    let (mut with_ties, mut trees) = (0, 0);
    while trees < 400 {
        let top = Made { path: vec![0], place: vec![(0, 4096)] };
        let mut made = Vec::new();
        let mut data_end = 4096;
        fill(&mut random, &top, (0, 60), 0, 0, &mut data_end, &mut made);
        let lines: String = made.iter().map(|one| one.1.as_str()).collect();
        if tree(&[lines.clone()]).contains("same place") {
            continue; // Empty items can meet at one place in more ways than there are types here
        }
        trees += 1;
        let held = hold(&(root() + &lines));
        let mut items: Vec<&Made> = made.iter().map(|one| &one.0).collect();
        items.push(&top);
        let mut places: Vec<Place> = Vec::new();
        for _ in 0..60 {
            let mut place = items[random.below(items.len() as u64) as usize].place.clone();
            if random.below(3) == 0 {
                place.push((0, 0));
            }
            let last = place.len() - 1;
            place[last] = (random.below(64), random.below(3) * random.below(8));
            places.push(place);
        }
        let texts: Vec<String> = places.iter().map(|place| {
            place.iter().map(|one| format!("{}+{}", one.0, one.1)).collect::<Vec<_>>().join(" ") + ":file"
        }).collect();
        let wanted: String = places.iter().zip(2..).map(|(place, line)| {
            let path = slow_search(&items, place);
            with_ties += usize::from(items.iter().filter(|item| item.place == *place).count() > 1);
            format!(" {line}:{}", path.iter().map(u64::to_string).collect::<Vec<_>>().join("."))
        }).collect();
        assert_eq!(find(&held, &texts.iter().map(String::as_str).collect::<Vec<_>>()), format!("+findings{wanted}"));
    }
    assert!(with_ties > 0);
}
