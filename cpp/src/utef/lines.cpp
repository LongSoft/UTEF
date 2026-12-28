// SPDX-License-Identifier: BSD-2-Clause
#include "lines.h"

#include "bounds.h"

#include <algorithm>

namespace utef {

namespace {
const std::size_t CHUNK_SIZE = 65536;
}

Input::Got MemoryInput::read(std::vector<char>& bytes, std::size_t most, std::size_t& got) {
    got = std::min(most, left_.size());
    if (!got) {
        return Got::End;
    }
    const View<char> now = left_.part(0, got);
    std::copy(now.begin(), now.end(), bytes.begin());
    left_ = left_.from(got);
    return Got::Bytes;
}

Input::Got LineReader::fill() {
    if (chunk_.empty()) {
        chunk_.resize(CHUNK_SIZE);
    }
    at_ = have_ = 0;
    std::size_t got = 0;
    const Input::Got what = input_.read(chunk_, chunk_.size(), got);
    if (what == Input::Got::Bytes) {
        have_ = std::min(got, chunk_.size());
    }
    return what == Input::Got::Bytes && !have_ ? Input::Got::End : what;
}

void LineReader::take(std::size_t count) noexcept {
    if (hash_) {
        hash_->add(left().part(0, count));
    }
    at_ += count;
}

LineReader::Got LineReader::next(Line& line) {
    line.text.clear();
    line.size = 0;
    line.is_too_long = false;
    line.fault = View<char>();
    char last = 0;
    for (;;) {
        if (at_ == have_) {
            const Input::Got what = fill();
            if (what == Input::Got::Failed) {
                return Got::Failed;
            }
            if (what == Input::Got::End) {
                line.fault = literal("the line feed at its end is missing");
                return line.size ? Got::Line : Got::End;
            }
        }
        const View<char> bytes = left();
        if (!line.size && bytes[0] != '{') {
            line.fault = literal("it doesn't begin with {");
            return Got::Line;
        }
        const std::size_t size = find(bytes, '\n');
        const View<char> piece = bytes.part(0, size);
        if (find(piece, '\r') != size) {
            line.fault = literal("it has a carriage return");
            return Got::Line;
        }
        if (size) {
            last = piece[size - 1];
            line.size += size;
        }
        if (line.size > MAX_LINE_SIZE) {
            line.is_too_long = true;
            line.text.clear();
        } else {
            append(line.text, piece);
        }
        const bool is_whole = size < bytes.size();
        take(size + is_whole);
        if (is_whole) {
            if (last != '}') {
                line.fault = literal("it doesn't end with }");
            }
            return Got::Line;
        }
    }
}

bool LineReader::read_rest() {
    for (;;) {
        take(have_ - at_);
        const Input::Got what = fill();
        if (what != Input::Got::Bytes) {
            return what == Input::Got::End;
        }
    }
}

}  // namespace utef
