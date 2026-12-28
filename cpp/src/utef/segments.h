// SPDX-License-Identifier: BSD-2-Clause
// Finds the streams in an input. This needs only the framing, the token rules and the `kind` of each line, so it goes
// on in a stream that is refused, up to the `end` of that stream
#ifndef UTEF_SEGMENTS_H
#define UTEF_SEGMENTS_H

#include "json.h"
#include "lines.h"

#include <cstdint>
#include <string>

namespace utef {

class Segments {
public:
    enum class Event {
        Start,     // The `start` line of a stream
        Line,      // A line in it
        Unread,    // A line in it that breaks a limit or a token rule. That refuses the stream, but not what follows
        End,       // Its `end` line
        Broken,    // Refuses the open stream, or the lines before a first one, and all that follows
        Behind,    // A line behind an `end` that is no `start`. Nothing from it on is read
        Finished,  // The input ends where it may
        Failed     // It can't be read
    };

    explicit Segments(Input& input) noexcept : lines_(input) {}

    // What comes next. After Broken, Behind, Finished and Failed there is nothing more
    Event next();

    // The line of the last event, for Start, Line and End
    const json::Document& document() const& noexcept { return document_; }
    const json::Document& document() const&& = delete;
    // What is wrong with the line, for Unread, Broken and Behind
    const std::string& why() const& noexcept { return why_; }
    const std::string& why() const&& = delete;
    // The number of the line in its stream, from 1 on
    std::uint64_t line_number() const noexcept { return number_; }
    // The bytes of the stream so far, with the line feeds
    std::uint64_t size() const noexcept { return size_; }

    LineReader& lines() noexcept { return lines_; }

private:
    LineReader lines_;
    Line line_;
    json::Document document_;
    std::string why_;
    bool is_open_ = false;  // Whether a stream is
    bool has_ended_ = false;  // Whether one has ended before
    std::uint64_t number_ = 0;
    std::uint64_t size_ = 0;
};

}  // namespace utef

#endif
