// SPDX-License-Identifier: BSD-2-Clause
// Reads UTEF, version 1: this is the header that a program needs. Nothing here throws. If the memory doesn't suffice,
// that is a failure like that of a file.
#ifndef UTEF_READER_H
#define UTEF_READER_H

#include "held.h"
#include "json.h"
#include "names.h"
#include "tree.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace utef {

// The items that a line or a question ends at
struct Found {
    std::uint64_t line = 0;  // In the stream, from 1 on
    bool is_group = false;   // Whether they are in the members of the finder, and not in the items of the result
    std::size_t at = 0;
    std::size_t count = 0;
};

struct Result {
    bool is_accepted = false;
    std::string reason;                    // Why it is refused, or why something behind the last stream was not read
    Content content = Content::Tree;       // Only of an accepted stream, as all that follows
    std::shared_ptr<const Tree> tree;      // Of a `tree`. It has no items if there is a `problem` instead
    bool has_data = false;                 // Whether a tree names a data file, which is right then
    bool has_found = false;                // Whether items were looked for
    std::vector<Found> found;
    std::vector<ItemIndex> items;
    std::shared_ptr<const Finder> finder;  // The one that has found them

    // The item number `at` of an entry in `found`
    ItemIndex item_of(const Found& entry, std::size_t at) const noexcept {
        return at >= entry.count ? NO_ITEM : (entry.is_group ? finder->members() : items)[entry.at + at];
    }
};

// Is told of each line that is well-formed and allowed, for a program that wants more than the result has. Whether the
// stream is accepted is only known at its end, so nothing may be done for good before that
class Listener {
public:
    virtual ~Listener() {}
    virtual void take_line(std::uint64_t number, const json::Document& line) = 0;
};

class Reader {
public:
    enum class Status {
        Stream,    // A stream was read, and is accepted or refused
        Behind,    // Something is behind the last stream, and was not read
        Finished,  // There is nothing more
        Failed     // The input can't be read, or the memory doesn't suffice
    };

    // Both have to stay there as long as the reader
    Reader(Input& input, const Held& held) noexcept;
    ~Reader();
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    void set_listener(Listener* listener) noexcept { listener_ = listener; }

    // Reads the next stream. It returns as soon as the `end` of that stream is there
    Status next(Result& result) noexcept;

private:
    struct State;
    Status read(Result& result);

    Input& input_;
    const Held& held_;
    Listener* listener_ = nullptr;
    std::unique_ptr<State> state_;
    bool is_over_ = false;
};

}  // namespace utef

#endif
