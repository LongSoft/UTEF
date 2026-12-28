// SPDX-License-Identifier: BSD-2-Clause
#include "segments.h"

#include "bounds.h"

namespace utef {

Segments::Event Segments::next() {
    why_.clear();
    const LineReader::Got got = lines_.next(line_);
    if (got == LineReader::Got::Failed) {
        return Event::Failed;
    }
    if (!is_open_) {
        number_ = size_ = 0;
    }
    ++number_;
    size_ += line_.size + 1;
    if (got == LineReader::Got::End) {
        why_ = "the end of the stream is missing";
        return is_open_ ? Event::Broken : Event::Finished;
    }

    // The order of the checks is that of the text: framing, size, token rules, and then the kind
    if (!line_.fault.empty()) {
        why_ = string_of(line_.fault);
        return !is_open_ && has_ended_ ? Event::Behind : Event::Broken;
    }
    bool is_start = false, is_end = false, is_read = false;
    if (line_.is_too_long) {
        why_ = "it is longer than 1048576 bytes";
    } else if (document_.parse(view_of(line_.text), why_)) {
        is_read = true;
        const json::Value kind = document_.root().find(literal("kind"));
        is_start = kind.is(json::Type::String) && kind.text() == literal("start");
        is_end = kind.is(json::Type::String) && kind.text() == literal("end");
    }
    if (is_open_) {
        if (is_start) {
            why_ = "a stream begins in another one";
            return Event::Broken;
        }
        is_open_ = !is_end;
        has_ended_ = has_ended_ || is_end;
        return is_end ? Event::End : is_read ? Event::Line : Event::Unread;
    }
    if (is_start) {
        is_open_ = true;
        return Event::Start;
    }
    why_ = why_.empty() ? "it is no `start`" : why_;
    return has_ended_ ? Event::Behind : Event::Broken;
}

}  // namespace utef
