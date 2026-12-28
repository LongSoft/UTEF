// SPDX-License-Identifier: BSD-2-Clause

package utef

// The limits of the chapter Limits that hold while a stream is read.
const (
	maxNumber        = 1<<53 - 1
	maxLine          = 1 << 20 // Bytes, without the line feed
	maxStreamLines   = 1_000_000
	maxStreamBytes   = 1 << 28 // With the line feeds
	maxDepth         = 64
	maxRanges        = 32
	maxRows          = 128
	maxText          = 65536   // Code points
	maxFileSize      = 1 << 32 // Of an image, a data file and a payload
	maxPatches       = 64
	maxStreamPatches = 4096
	maxFind          = 4096 // Bytes, so half as many characters
	maxStreamFind    = 1 << 20
	maxFileName      = 4096
	maxSegment       = 255
)
