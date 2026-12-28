// SPDX-License-Identifier: BSD-2-Clause
//! `utef-check`, the command that `tests/README.md` describes

use std::ffi::OsString;
use std::fs::File;
use std::io::{self, BufReader, BufWriter, Write};
use std::path::{Path, PathBuf};
use std::process::ExitCode;
use utef::check::{Found, Reader, Verdict};
use utef::held::{image_id, Held, ListFile, Source};
use utef::json::quote;
use utef::schema::Names;
use utef::targets::Targets;
use utef::tree::Tree;

const USAGE: &str =
    "utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] [--many] STREAM";

#[derive(Default)]
struct Options {
    data: Option<PathBuf>,
    tree: Option<PathBuf>,
    image: Option<PathBuf>,
    list: Option<PathBuf>,
    has_no_image: bool,
    is_many: bool,
    stream: PathBuf,
}

impl Options {
    fn read(mut words: impl Iterator<Item = OsString>) -> Result<Self, String> {
        let mut options = Self::default();
        let mut stream = None;
        while let Some(word) = words.next() {
            let name = word.to_string_lossy().into_owned();
            let file = match name.as_str() {
                "--data" => &mut options.data,
                "--tree" => &mut options.tree,
                "--image" => &mut options.image,
                "--list" => &mut options.list,
                "--no-image" => {
                    options.has_no_image = true;
                    continue;
                }
                "--many" => {
                    options.is_many = true;
                    continue;
                }
                _ if name.starts_with("--") => return Err(format!("there is no option {name}")),
                _ if stream.is_some() => return Err("there is more than one STREAM".to_string()),
                _ => {
                    stream = Some(PathBuf::from(word));
                    continue;
                }
            };
            let value = words.next().ok_or(format!("{name} needs a file"))?;
            if file.replace(PathBuf::from(value)).is_some() {
                return Err(format!("{name} is there twice"));
            }
        }
        if options.image.is_some() && options.has_no_image {
            return Err("--image and --no-image exclude each other".to_string());
        }
        options.stream = stream.ok_or("STREAM is missing")?;
        Ok(options)
    }
}

fn main() -> ExitCode {
    let options = match Options::read(std::env::args_os().skip(1)) {
        Ok(options) => options,
        Err(why) => {
            complain(&format!("{why}\n{USAGE}"));
            return ExitCode::from(2);
        }
    };
    match check(&options) {
        Ok(true) => ExitCode::SUCCESS,
        Ok(false) => ExitCode::from(1),
        Err(why) => {
            complain(&why);
            ExitCode::from(2)
        }
    }
}

/// Doesn't use `eprintln`, which panics if nobody listens
fn complain(why: &str) {
    let _ = writeln!(io::stderr(), "{why}");
}

/// Whether nothing was refused
fn check(options: &Options) -> Result<bool, String> {
    let names = Names::load()?;
    let held = hold(options, &names)?;
    let mut out = BufWriter::new(io::stdout().lock());
    if !options.is_many {
        let is_good = check_file(&options.stream, options, &names, &held, &mut out)?;
        out.flush().map_err(|fault| fault.to_string())?;
        return Ok(is_good);
    }
    let files = std::fs::read(&options.stream).map_err(|fault| about(&options.stream, fault))?;
    for file in files.split_inclusive(|c| *c == b'\n') {
        let name = file_name(file.strip_suffix(b"\n").unwrap_or(file));
        // One file that can't be read must not end the others, and its empty line keeps them apart
        if let Err(why) = check_file(&name, options, &names, &held, &mut out) {
            complain(&why);
        }
        out.write_all(b"\n").and_then(|()| out.flush()).map_err(|fault| fault.to_string())?;
    }
    Ok(true)
}

#[cfg(unix)]
fn file_name(bytes: &[u8]) -> PathBuf {
    use std::os::unix::ffi::OsStringExt;
    PathBuf::from(OsString::from_vec(bytes.to_vec()))
}

#[cfg(not(unix))]
fn file_name(bytes: &[u8]) -> PathBuf {
    PathBuf::from(String::from_utf8_lossy(bytes).trim_end_matches('\r'))
}

fn about(path: &Path, fault: impl std::fmt::Display) -> String {
    format!("{}: {fault}", path.display())
}

/// The data file beside a stream
fn beside(path: &Path) -> PathBuf {
    let mut name = path.as_os_str().to_owned();
    name.push(".data");
    PathBuf::from(name)
}

/// Reads all that is the same for each stream
fn hold(options: &Options, names: &Names) -> Result<Held, String> {
    let list = options.list.as_deref().map(|path| ListFile::read(path).map_err(|fault| about(path, fault)));
    let image = options.image.as_deref().map(|path| image_id(path).map_err(|fault| about(path, fault)));
    let tree = options.tree.as_deref().map(|path| read_tree(path, names).map_err(|why| about(path, why)));
    let (list, mut image, tree) = (list.transpose()?, image.transpose()?, tree.transpose()?);
    let looks_for_items = tree.is_some();
    if let (None, false, Some(tree)) = (&image, options.has_no_image, &tree) {
        image = tree.image.clone().filter(|_| tree.has_data);
    }
    if let (Some(path), true) = (&options.image, tree.as_ref().is_some_and(|tree| tree.image != image)) {
        return Err(about(path, "the tree is of another image"));
    }
    let tree = tree.filter(|_| image.is_some()); // Without the image nobody looks for items
    Ok(Held { image, looks_for_items, targets: tree.map(|tree| Targets::new(names, tree)), list })
}

/// Takes the first stream of a file, which has to be a good tree
fn read_tree(path: &Path, names: &Names) -> Result<Tree, String> {
    let input = BufReader::new(File::open(path).map_err(|fault| fault.to_string())?);
    let (held, source) = (Held::default(), Source { data: Some(beside(path)), has_folder: true });
    let verdict = Reader::new(input, names, &held, &source).next_verdict();
    match verdict.map_err(|fault| fault.to_string())? {
        Some(Verdict::Accepted { tree: Some(tree), .. }) if !tree.items().is_empty() => Ok(tree),
        Some(Verdict::Accepted { .. }) => Err("it has no items".to_string()),
        Some(Verdict::Refused(why)) => Err(why),
        _ => Err("it is empty".to_string()),
    }
}

/// Writes a line for each stream of a file. Returns whether none was refused.
fn check_file(
    path: &Path,
    options: &Options,
    names: &Names,
    held: &Held,
    out: &mut impl Write,
) -> Result<bool, String> {
    let fault = |fault| about(path, fault);
    let input = File::open(path).map_err(fault)?;
    // What comes from a pipe has neither a folder nor a file beside it
    let is_file = input.metadata().map_err(fault)?.is_file();
    let data = options.data.clone().or(is_file.then(|| beside(path)));
    let source = Source { data, has_folder: is_file };
    let mut reader = Reader::new(BufReader::with_capacity(1 << 16, input), names, held, &source);
    let mut is_good = true;
    while let Some(verdict) = reader.next_verdict().map_err(fault)? {
        is_good &= !matches!(verdict, Verdict::Refused(_));
        write_verdict(&verdict, held, out).map_err(|fault| fault.to_string())?;
    }
    Ok(is_good)
}

fn write_verdict(verdict: &Verdict, held: &Held, out: &mut impl Write) -> io::Result<()> {
    match verdict {
        Verdict::Accepted { content, tree, found, .. } => {
            write!(out, "{{\"accepted\":true,\"content\":\"{}\"", content.name())?;
            if let Some(tree) = tree {
                write!(out, ",\"items\":{}", tree.items().len())?;
            }
            if let (Some(found), Some(targets)) = (found, &held.targets) {
                write_found(found, targets.tree(), out)?;
            }
            writeln!(out, "}}")
        }
        Verdict::Refused(why) => writeln!(out, "{{\"accepted\":false,\"reason\":{}}}", quote(why)),
        Verdict::Behind(why) => writeln!(out, "{{\"behind\":{}}}", quote(why)),
    }
}

/// Written piece by piece, as many changes that each mean many items make a very long line
fn write_found(found: &[Found], tree: &Tree, out: &mut impl Write) -> io::Result<()> {
    write!(out, ",\"found\":[")?;
    for (i, one) in found.iter().enumerate() {
        write!(out, "{}{{\"line\":{},\"items\":[", if i == 0 { "" } else { "," }, one.line)?;
        for (j, position) in one.items.iter().enumerate() {
            write!(out, "{}\"{}\"", if j == 0 { "" } else { "," }, tree.path(*position))?;
        }
        write!(out, "]}}")?;
    }
    write!(out, "]")
}
