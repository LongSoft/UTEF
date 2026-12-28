// SPDX-License-Identifier: BSD-2-Clause
#include "reader.h"

#include "segments.h"
#include "stream.h"

#include <utility>

namespace utef {

struct Reader::State {
    explicit State(Input& input) noexcept : segments(input) {}

    Segments segments;
    bool has_data = false;  // Whether a `start` so far names a data file, as one input can have only one
};

Reader::Reader(Input& input, const Held& held) noexcept : input_(input), held_(held) {}

Reader::~Reader() {}

Reader::Status Reader::next(Result& result) noexcept {
    result = Result();
    if (is_over_) {
        return Status::Finished;
    }
    try {
        return read(result);
    } catch (...) {
        is_over_ = true;
        return Status::Failed;
    }
}

Reader::Status Reader::read(Result& result) {
    if (!state_) {
        state_.reset(new State(input_));
    }
    Segments& segments = state_->segments;
    std::unique_ptr<Stream> stream;
    for (;;) {
        const Segments::Event event = segments.next();
        const std::uint64_t number = segments.line_number();
        switch (event) {
        case Segments::Event::Start:
            stream.reset(new Stream(held_, state_->has_data));
            stream->take_start(segments.document());
            state_->has_data = state_->has_data || segments.document().root().find(literal("data")).exists();
            break;
        case Segments::Event::Line:
        case Segments::Event::Unread:
        case Segments::Event::End:
            if (!stream) {
                stop();  // The segments never have a line without a `start` before it
            }
            stream->check_size(number, segments.size());
            if (event == Segments::Event::Line) {
                stream->take_line(segments.document(), number);
            } else if (event == Segments::Event::Unread) {
                stream->refuse(number, segments.why());
            } else {
                stream->take_end(segments.document(), number);
            }
            break;
        case Segments::Event::Broken:
            is_over_ = true;
            if (stream) {
                stream->refuse(number, segments.why());
                result = stream->take_result();
            } else {
                result.reason = "line " + std::to_string(number) + ": " + segments.why();
            }
            return Status::Stream;
        case Segments::Event::Behind:
            is_over_ = true;
            result.reason = segments.why();
            return Status::Behind;
        case Segments::Event::Finished:
        case Segments::Event::Failed:
            is_over_ = true;
            return event == Segments::Event::Failed ? Status::Failed : Status::Finished;
        }
        if (listener_ && !stream->is_refused()) {
            listener_->take_line(number, segments.document());
        }
        if (event == Segments::Event::End) {
            result = stream->take_result();
            return Status::Stream;
        }
    }
}

}  // namespace utef
