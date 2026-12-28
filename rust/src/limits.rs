// SPDX-License-Identifier: BSD-2-Clause
//! The read-time limits. All are of the chapter "Limits", so that every reader refuses the same streams.

/// The largest whole number that every JSON library reads exactly
pub const NUMBER: u64 = (1 << 53) - 1;
/// Bytes of a line without its line feed
pub const LINE_BYTES: usize = 1_048_576;
/// Lines of a stream, `start` and `end` included
pub const STREAM_LINES: u64 = 1_000_000;
/// Bytes of a stream with its line feeds
pub const STREAM_BYTES: u64 = 268_435_456;
/// Objects and arrays in each other; the object of the line itself is the first
pub const DEPTH: usize = 64;
/// Ranges of a `place`
pub const PLACE_RANGES: usize = 32;
/// Rows of a `path`
pub const PATH_ROWS: usize = 128;
/// Unicode code points of a text, counted behind the decoding of escapes
pub const TEXT_CODE_POINTS: usize = 65_536;
/// Bytes of an image, a data file or a payload
pub const FILE_BYTES: u64 = 4_294_967_296;
/// Patches of one change
pub const CHANGE_PATCHES: usize = 64;
/// Patches of all changes of a stream
pub const STREAM_PATCHES: usize = 4096;
/// Bytes that one `find` stands for, which is half the number of its characters
pub const FIND_BYTES: usize = 4096;
/// Bytes that all `find` of a stream stand for
pub const STREAM_FIND_BYTES: usize = 1 << 20;
/// Bytes of UTF-8 in the name of a payload file
pub const NAME_BYTES: usize = 4096;
/// Bytes of UTF-8 between two `/` of such a name
pub const SEGMENT_BYTES: usize = 255;
