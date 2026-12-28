// SPDX-License-Identifier: BSD-2-Clause
//! The files that a reader has besides the stream: an image, its tree, a list of changes and the data file

use crate::envelope::List;
use crate::limits;
use crate::segments::{Event, Segments};
use crate::sha256::Sha256;
use crate::targets::Targets;
use crate::values::FileId;
use std::fs::File;
use std::io::{self, BufReader, Read, Seek};
use std::path::{Path, PathBuf};

/// What the user has. It is the same for all streams.
#[derive(Default)]
pub struct Held {
    /// The image, by its hash and size, as nothing else of it is needed
    pub image: Option<FileId>,
    /// Whether the reader looks for the items that streams point to. Otherwise it only reads.
    pub looks_for_items: bool,
    /// The tree of exactly this image. Without the image it is of no use, as places mean nothing then.
    pub targets: Option<Targets>,
    /// The list that an outcome answers
    pub list: Option<ListFile>,
}

/// Where the streams come from
#[derive(Default)]
pub struct Source {
    /// The data file that goes with them, whether it exists or not
    pub data: Option<PathBuf>,
    /// Whether they lie in a folder. Those from a pipe don't, and can't name files.
    pub has_folder: bool,
}

/// A list of changes, as an outcome names it
pub struct ListFile {
    /// The hash of the whole file, for a list in text
    whole: String,
    /// The hash of its only stream, if that is complete
    stream: Option<String>,
    /// How many lines legally begin a stream
    starts: u64,
}

impl ListFile {
    /// Reads the file, in whatever form it is
    pub fn read(path: &Path) -> io::Result<Self> {
        let mut file = open_regular(path)?;
        let whole = hash(&mut file, u64::MAX, None)?.0;
        file.rewind()?;
        let mut segments = Segments::with_hash(BufReader::new(file));
        let (mut stream, mut starts) = (None, 0);
        loop {
            match segments.next_event()? {
                Event::Start(_) => starts += 1,
                Event::End(_) => stream = segments.hash(),
                Event::Finished => return Ok(Self { whole, stream, starts }),
                _ => (),
            }
        }
    }

    /// Checks whether an outcome means this list
    pub fn check(&self, list: &List) -> Result<(), String> {
        if list.is_utef && self.starts > 1 {
            return Err(format!("the list has {} streams, so that no hash can name it", self.starts));
        }
        let held = if list.is_utef { self.stream.as_ref() } else { Some(&self.whole) };
        match list.sha256.is_none() || list.sha256.as_ref() == held {
            true => Ok(()),
            false => Err("the outcome answers another list than the one that is held".to_string()),
        }
    }
}

/// Opens a file only if it is one, so that this never waits for the writer of a pipe
fn open_regular(path: &Path) -> io::Result<File> {
    let not_regular = || io::Error::other("it is no regular file");
    if !std::fs::metadata(path)?.is_file() {
        return Err(not_regular());
    }
    let file = File::open(path)?;
    match file.metadata()?.is_file() {
        true => Ok(file),
        false => Err(not_regular()),
    }
}

/// Hashes at most this many bytes. Returns the hash, that of the first `part` bytes if there are so many, and how many
/// bytes there were.
fn hash(input: &mut impl Read, most: u64, part: Option<u64>) -> io::Result<(String, Option<String>, u64)> {
    let mut input = input.take(most);
    let mut buffer = vec![0; 1 << 16];
    let mut whole = Sha256::default();
    let mut length = 0;
    let mut hash_of_part = (part == Some(0)).then(|| whole.clone());
    loop {
        let count = match input.read(&mut buffer) {
            Ok(0) => break,
            Ok(count) => count,
            Err(fault) if fault.kind() == io::ErrorKind::Interrupted => continue,
            Err(fault) => return Err(fault),
        };
        let bytes = buffer.get(..count).unwrap_or_default();
        length += count as u64;
        // Bytes behind the end of the part, which are all of them once it is over
        let behind = part.map_or(0, |part| length.saturating_sub(part)).min(count as u64) as usize;
        let (first, second) = bytes.split_at(count - behind);
        whole.update(first);
        if hash_of_part.is_none() && part.is_some_and(|part| length >= part) {
            hash_of_part = Some(whole.clone());
        }
        whole.update(second);
    }
    Ok((whole.hex(), hash_of_part.map(Sha256::hex), length))
}

/// The hash and size of an image that the user has. One over the limit is no image that a stream can name.
pub fn image_id(path: &Path) -> io::Result<FileId> {
    let (sha256, _, size) = hash(&mut open_regular(path)?, limits::FILE_BYTES + 1, None)?;
    Ok(FileId { sha256, size })
}

/// Checks the data file of a tree against both hashes that its `start` has
pub fn verify_data(path: Option<&Path>, data: &FileId, image: &FileId) -> Result<(), String> {
    let path = path.ok_or("the tree has a data file, but none is known")?;
    let fault = |fault: io::Error| format!("the data file can't be read: {fault}");
    let mut file = open_regular(path).map_err(fault)?;
    if file.metadata().map_err(fault)?.len() != data.size {
        return Err("the data file has another size".to_string());
    }
    // One byte more than declared is enough to notice a file that grew
    let (whole, first, size) = hash(&mut file, data.size + 1, Some(image.size)).map_err(fault)?;
    if size != data.size || whole != data.sha256 {
        return Err("the data file is another one".to_string());
    }
    match first.as_ref() == Some(&image.sha256) {
        true => Ok(()),
        false => Err("the data file doesn't begin with the image".to_string()),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hashes_a_part_too() {
        let bytes: Vec<u8> = (0..200_000u32).map(|i| (i / 7) as u8).collect();
        let hash_of = |bytes: &[u8]| hash(&mut &bytes[..], u64::MAX, None).unwrap().0;
        for part in [0, 1, 65_535, 65_536, 65_537, 131_072, 199_999, 200_000] {
            let (whole, first, length) = hash(&mut &bytes[..], u64::MAX, Some(part)).unwrap();
            assert_eq!((whole, length), (hash_of(&bytes), 200_000));
            assert_eq!(first, Some(hash_of(&bytes[..part as usize])), "{part}");
        }
        assert_eq!(hash(&mut &bytes[..], u64::MAX, Some(200_001)).unwrap().1, None);
        assert_eq!(hash(&mut &bytes[..], 10, None).unwrap().2, 10);
    }
}
