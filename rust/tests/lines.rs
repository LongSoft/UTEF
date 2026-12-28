// SPDX-License-Identifier: BSD-2-Clause
//! The lines of changes, outcomes and runs, one rule after the other

mod common;
use common::{end, line, say, start, GUIDS, HASH};

const LIST: &str = r#","list":{"form":"text"}"#;

fn change(fields: &str) -> bool {
    let item = format!(r#""item":{{"guid":"{}","number":16}}"#, GUIDS[0]);
    let fields = fields.replace("ITEM", &item).replace("HASH", HASH);
    say(&[&start("changes", ""), &line("change", &fields), "{\"kind\":\"end\"}\n"]) == "+changes"
}

/// Checks lists of good and bad lines, given as their kind and their other fields
fn check(good: &[&str], bad: &[&str], fits: impl Fn(&str) -> bool) {
    good.iter().for_each(|fields| assert!(fits(fields), "{fields}"));
    bad.iter().for_each(|fields| assert!(!fits(fields), "{fields}"));
}

#[test]
fn each_change_has_its_fields() {
    check(
        &[
            r#""do":"replace",ITEM,"bytes":"00""#, r#""do":"replace",ITEM,"file":"a/b","part":"body""#,
            r#""do":"replace",ITEM,"file":"a","sha256":"HASH""#,
            r#""do":"replace",ITEM,"file":"a","size":4294967296"#,
            r#""do":"insert",ITEM,"position":"into","bytes":"00""#, r#""do":"remove",ITEM"#,
            r#""do":"keep",ITEM,"x-a":null"#,
            r#""do":"patch",ITEM,"patches":[{"find":"4.","write":".."},{"offset":0,"write":"00","x-a":1}]"#,
        ],
        &[
            r#""do":"remove""#, "ITEM", r#""do":"swap",ITEM"#, r#""do":"remove",ITEM,"later":1"#,
            r#""do":"replace",ITEM"#,
            r#""do":"replace",ITEM,"bytes":"""#, r#""do":"replace",ITEM,"bytes":"00","file":"a""#,
            r#""do":"replace",ITEM,"bytes":"00","size":1"#,
            r#""do":"replace",ITEM,"bytes":"00","sha256":"HASH""#,
            r#""do":"replace",ITEM,"file":"../a""#, r#""do":"replace",ITEM,"file":"a","size":4294967297"#,
            r#""do":"replace",ITEM,"bytes":"00","part":"header""#,
            r#""do":"replace",ITEM,"bytes":"00","position":"into""#,
            r#""do":"insert",ITEM,"bytes":"00""#, r#""do":"insert",ITEM,"position":"into""#,
            r#""do":"insert",ITEM,"position":"into","bytes":"00","part":"body""#,
            r#""do":"insert",ITEM,"place":"into","bytes":"00""#, r#""do":"remove",ITEM,"bytes":"00""#,
            r#""do":"keep",ITEM,"file":"a""#,
            r#""do":"remove",ITEM,"patches":[{"offset":0,"write":"00"}]"#,
            r#""do":"patch",ITEM"#, r#""do":"patch",ITEM,"patches":[]"#,
            r#""do":"patch",ITEM,"patches":[{"write":"00"}]"#,
            r#""do":"patch",ITEM,"patches":[{"offset":0}]"#,
            r#""do":"patch",ITEM,"patches":[{"at":0,"write":"00"}]"#,
            r#""do":"patch",ITEM,"patches":[{"offset":0,"find":"00","write":"00"}]"#,
            r#""do":"patch",ITEM,"patches":[{"offset":0,"write":"00","later":1}]"#,
            r#""do":"patch",ITEM,"patches":[{"offset":0,"write":"0"}]"#,
        ],
        change,
    );
}

#[test]
fn an_item_has_one_of_six_forms() {
    let of = |item: &str| {
        let place = r#""place":[{"at":0,"size":4096}],"type":"section""#;
        let item = item.replace("GUID", GUIDS[0]).replace("PLACE", place);
        change(&format!(r#""do":"remove","item":{{{item}}}"#))
    };
    check(
        &[
            r#""guid":"GUID""#, r#""guid":"GUID","number":0,"which":"1/2""#,
            r#""volume":"GUID","which":"all""#,
            r#""region":"me""#, r#""microcode":"0x0""#, "PLACE", r#"PLACE,"guid":"GUID","path":"0","x-a":1"#,
        ],
        &[
            "", "\"x-a\":1", r#""path":"0""#, "\"number\":16", r#""which":"all""#,
            r#""guid":"GUID","region":"me""#,
            r#""guid":"GUID","section":16"#, r#""volume":"GUID","number":16"#,
            r#""volume":"GUID","microcode":"0x0""#,
            r#""region":"later""#, r#"PLACE,"which":"all""#, "PLACE,\"number\":16", r#"PLACE,"region":"me""#,
            r#""guid":"GUID","path":"0""#, r#""type":"section""#,
            r#""guid":"GUID","which":{"number":1,"of":2}"#,
            "PLACE,\"path\":0", r#""place":[{"at":0,"size":4096}],"type":"later""#,
        ],
        of,
    );
    let patch = |item: &str| {
        let item = item.replace("GUID", GUIDS[0]);
        change(&format!(r#""do":"patch","item":{{{item}}},"patches":[{{"offset":0,"write":"00"}}]"#))
    };
    assert!(patch(r#""guid":"GUID","number":0"#) && patch(r#""place":[{"at":0,"size":1}],"type":"section""#));
    assert!(!patch(r#""guid":"GUID""#) && !patch(r#""volume":"GUID""#) && !patch(r#""region":"me""#));
    assert!(!patch(r#""place":[{"at":0,"size":1}],"type":"file""#));
}

fn outcome_with(rest: &str, lines: &str, exit: &str) -> bool {
    say(&[&start("outcome", rest), lines, exit]) == "+outcome"
}

fn done() -> String {
    line("end", &format!(r#""exit":"done","exit_code":0,"new_image":{{"sha256":"{HASH}","size":4096}}"#))
}

#[test]
fn each_line_of_an_outcome_has_its_fields() {
    let one = |fields: &str| {
        let fields = fields.replace("AT", r#"{"place":[{"at":0,"size":1}],"type":"file"}"#);
        let (kind, fields) = fields.split_once(' ').unwrap();
        // With this exit no line asks for another one
        outcome_with(LIST, &line(kind, fields), &end("wrong-list"))
    };
    check(
        &[
            r#"remark "level":"info","text":"a""#,
            r#"remark "level":"error","text":"a","line":1,"items":[AT]"#,
            r#"resolved "line":2,"items":[AT,AT]"#, r#"refusal "reason":"container""#, r#"refusal "reason":"build""#,
            r#"refusal "reason":"build","error":"no-room","missing":0,"ways_out":"a""#,
            r#"refusal "reason":"build","tried":{"item":AT},"in_the_way":{"text":"a","later":1}"#,
            r#"question "risk":"recovery","text":"a","allowed":true"#, r#"note "text":"a","item":AT"#,
            r#"question "risk":"recovery","text":"a","allowed":false,"items":[{"item":AT},{"text":"a"}]"#,
            r#"log "result":"packed","text":"a","item":AT,"causes":[AT],"packed_size":1"#,
            r#"message "level":"info","code":"A","text":"a""#, r#"note "text":"a","later":"""#,
            r#"refusal "reason":"later""#, r#"refusal "reason":"build","error":"later""#,
            r#"question "risk":"later","text":"a","allowed":true"#, r#"log "result":"later","text":"a""#,
            r#"note "text":"a","item":{"place":[{"at":0,"size":1}],"type":"later"}"#,
        ],
        &[
            r#"remark "level":"warning","text":"a""#, r#"remark "level":"info""#, r#"remark "text":"a""#,
            r#"remark "level":"info","text":"a","line":0"#,
            r#"remark "level":"info","text":"a","items":[]"#,
            "resolved \"line\":2", "resolved \"items\":[AT]", r#"refusal "error":"no-room""#,
            r#"refusal "reason":"later","error":"no-room""#, r#"refusal "reason":"Later""#,
            r#"refusal "reason":"build","error":"later","missing":1"#, r#"refusal "reason":"build","error":"a b""#,
            r#"question "risk":"later","text":"a""#, r#"question "risk":7,"text":"a","allowed":true"#,
            r#"log "result":"later""#, r#"log "result":"","text":"a""#, r#"remark "level":"later","text":"a""#,
            r#"refusal "reason":"container","error":"no-room""#,
            r#"refusal "reason":"build","error":"needs-version3""#,
            r#"refusal "reason":"build","error":"overlapping","missing":1"#,
            r#"refusal "reason":"build","missing":1"#,
            r#"refusal "reason":"build","tried":{}"#, r#"refusal "reason":"build","tried":{"later":1}"#,
            r#"refusal "reason":"build","in_the_way":[{"text":"a"}]"#,
            r#"question "risk":"recovery","text":"a""#,
            r#"question "risk":"recovery","text":"a","allowed":true,"items":[{}]"#, "note \"item\":AT",
            r#"log "result":"packed","text":"a","packed_size":0"#,
            r#"log "result":"packed","text":"a","causes":[]"#,
            r#"log "result":"packed","text":"a","written":[{"at":0,"size":1}]"#,
            r#"note "text":"a","line":1"#,
            r#"message "level":"info","code":"A","text":"a","module":1"#,
            r#"note "text":"a","item":{"type":"file"}"#,
        ],
        one,
    );
    let numbered = line("remark", r#""level":"info","text":"a","line":1"#);
    assert!(outcome_with(LIST, &numbered, &done()) && !outcome_with("", &numbered, &done()));
}

#[test]
fn an_exit_fits_the_lines_before_it() {
    let refusal = line("refusal", r#""reason":"container""#);
    let question = |allowed: bool| line("question", &format!(r#""risk":"recovery","text":"a","allowed":{allowed}"#));
    let (open, answered) = (question(false), question(true));
    let both = refusal.clone() + &open;
    for (lines, exit, is_good) in [
        ("", "refused", false), (refusal.as_str(), "refused", true), (&both, "refused", true), (&open, "refused",
        false),
        ("", "open-questions", false), (&open, "open-questions", true), (&answered, "open-questions", false),
        (&both, "open-questions", false), (&both, "wrong-list", true), ("", "nothing-to-change", true),
        (&open.replace("recovery", "later"), "open-questions", true), ("", "later", false),
        (&answered.replace("recovery", "later"), "open-questions", false),
        (&refusal.replace("container", "later"), "refused", true),
    ] {
        assert_eq!(outcome_with("", lines, &end(exit)), is_good, "{exit} {lines}");
    }
    assert!(outcome_with("", "", &done()) && outcome_with("", &answered, &done()));
    assert!(!outcome_with("", &refusal, &done()) && !outcome_with("", &open, &done()));
    assert!(outcome_with("", &answered.replace("recovery", "later"), &done()));
    assert!(!outcome_with("", &open.replace("recovery", "later"), &done()));
    let written = |range: &str| {
        line("log", &format!(r#""result":"moved","text":"a","written":{}"#, common::ranges(range)))
    };
    assert!(outcome_with("", &written("4096+0 0+4096"), &done()));
    assert!(!outcome_with("", &written("0+1 4096+1"), &done()));
    assert!(!outcome_with(",\"plan\":true", &written("0+1"), &end("done")));
}

#[test]
fn each_line_of_a_run_has_its_fields() {
    let one = |fields: &str| {
        let fields = fields.replace("GUID", GUIDS[0]);
        let (kind, fields) = fields.split_once(' ').unwrap();
        let module = line("module", r#""id":1,"role":"main""#);
        say(&[&start("run", ""), &module, &line(kind, fields), &end("done")]) == "+run"
    };
    check(
        &[
            r#"module "id":2,"role":"needed","wanted_for":"GUID","text":"a""#,
            r#"call "module":1,"what":"entry","ending":"returned","status":"0x0","status_name":"success""#,
            r#"call "module":1,"what":"entry","ending":"loop","reason":"a","address":"0x1""#,
            r#"call "module":1,"what":"handler","ending":"returned","status":"0x0","number":1,"guid":"GUID""#,
            r#"call "module":1,"what":"notification","ending":"returned","status":"0x0","guid":"GUID""#,
            r#"interface "guid":"GUID","change":"unmet""#,
            r#"interface "guid":"GUID","change":"found","module":1,"provider":1"#,
            r#"variable "module":1,"guid":"GUID","name":"a","change":"read","bytes":"""#,
            r#"handler "module":1,"how":"guid","guid":"GUID","function":"0x1""#,
            r#"handler "module":1,"how":"software","number":1,"function":"0x1""#,
            r#"handler "module":1,"how":"later","number":1,"function":"0x1""#,
            r#"handler "module":1,"how":"later","function":"0x1""#,
            r#"call "module":1,"what":"entry","ending":"later","reason":"a""#,
            r#"access "module":1,"how":"run","where":"buffer","address":"0x1","size":0,"from":"0x1","times":1"#,
            r#"code "port":"0x80","value":"0x1""#, r#"code "code_type":"0x2","value":"0x1""#,
            r#"hob "number":65535,"bytes":"""#, r#"service "name":"a","times":0,"module":1"#,
            r#"made-up "text":"a","times":1"#,
            r#"state "boot_mode":"0x0","ignored_writes":0,"buffer":"""#,
            r#"message "level":"info","code":"A","text":"a","module":1"#,
        ],
        &[
            r#"module "id":1,"role":"main""#, r#"module "id":0,"role":"main""#, "module \"id\":2",
            r#"module "id":2,"role":"main","wanted_for":"GUID""#,
            r#"call "module":2,"what":"entry","ending":"returned","status":"0x0""#,
            r#"call "module":1,"what":"entry","ending":"returned""#,
            r#"call "module":1,"what":"entry","ending":"returned","status":"0x0","reason":"a""#,
            r#"call "module":1,"what":"entry","ending":"loop""#,
            r#"call "module":1,"what":"entry","ending":"loop","status":"0x0""#,
            r#"call "module":1,"what":"entry","ending":"loop","reason":"a","status_name":"a""#,
            r#"call "module":1,"what":"entry","ending":"loop","reason":"a","guid":"GUID""#,
            r#"call "module":1,"what":"entry","ending":"loop","reason":"a","number":1"#,
            r#"call "module":1,"what":"notification","ending":"loop","reason":"a""#,
            r#"interface "guid":"GUID","change":"found","provider":2"#, r#"interface "change":"found""#,
            r#"variable "module":1,"guid":"GUID","name":"","change":"read""#,
            r#"variable "guid":"GUID","name":"a","change":"read""#,
            r#"handler "module":1,"how":"guid","function":"0x1""#,
            r#"handler "module":1,"how":"guid","guid":"GUID","number":1,"function":"0x1""#,
            r#"handler "module":1,"how":"software","guid":"GUID","function":"0x1""#,
            r#"handler "module":1,"how":"later","guid":"GUID","function":"0x1""#,
            r#"call "module":1,"what":"entry","ending":"later""#,
            r#"call "module":1,"what":"entry","ending":"later","status":"0x0""#,
            r#"call "module":1,"what":"entry","ending":"later","reason":"a","status":"0x0""#,
            // Unknown names in all other fields of a run
            r#"call "module":1,"what":"later","ending":"loop","reason":"a""#, r#"module "id":2,"role":"later""#,
            r#"interface "guid":"GUID","change":"later""#,
            r#"variable "module":1,"guid":"GUID","name":"a","change":"later""#,
            r#"access "module":1,"how":"later","where":"buffer","address":"0x1","size":0,"from":"0x1","times":1"#,
            r#"access "module":1,"how":"run","where":"later","address":"0x1","size":0,"from":"0x1","times":1"#,
            r#"access "module":1,"how":"run","where":"buffer","address":"0x1","size":0,"from":"0x1""#,
            r#"code "value":"0x1""#, r#"code "port":"0x80","code_type":"0x2","value":"0x1""#,
            r#"code "port":"0x80""#,
            r#"code "port":"0x80","value":"0x1","type":"0x2""#,
            r#"code "port":"0x80","value":"0x1","module":1"#,
            r#"hob "number":4,"bytes":"","type":4"#, r#"hob "number":65536,"bytes":"""#, "hob \"number\":4",
            r#"service "name":"a""#, r#"service "name":"a","times":0,"module":2"#, r#"made-up "text":"a""#,
            r#"state "boot_mode":"0x0""#, r#"message "level":"info","code":"A","text":"a","module":2"#,
        ],
        one,
    );
    let state = line("state", r#""boot_mode":"0x0","ignored_writes":0"#);
    assert_eq!(say(&[&start("run", ""), &state, &end("done")]), "+run");
    assert!(say(&[&start("run", ""), &state, &state, &end("done")]).contains("only one state"));
}
