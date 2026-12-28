// SPDX-License-Identifier: BSD-2-Clause
//! A reader of UTEF, the UEFITool Exchange Format, version 1.
//!
//! It is written from `spec/utef.md` alone and uses only the standard library. [`check::Reader`] takes the streams of a
//! file one by one and says of each what it found. What the user holds besides the stream (an image, its tree, a list
//! of changes) comes in a [`held::Held`].

pub mod change_item;
pub mod changes;
pub mod check;
pub mod envelope;
pub mod fields;
pub mod file_name;
pub mod held;
pub mod items;
pub mod json;
pub mod limits;
pub mod outcome;
pub mod run;
pub mod schema;
pub mod segments;
pub mod sha256;
pub mod targets;
pub mod tree;
pub mod values;
