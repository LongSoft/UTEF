// SPDX-License-Identifier: BSD-2-Clause
#include "held.h"

#include "files.h"
#include "bounds.h"
#include "reader.h"
#include "segments.h"

#include <algorithm>
#include <vector>

namespace utef {

namespace {

const std::size_t CHUNK_SIZE = 262144;

bool fail(std::string& why, const std::string& text) {
    why = text;
    return false;
}

// Adds up to `size` bytes of a file to a hash. Returns how many there were, or fails
bool hash_bytes(File& file, std::vector<char>& chunk, std::uint64_t size, Sha256& hash, std::uint64_t& had) {
    had = 0;
    while (had < size) {
        std::size_t got = 0;
        const std::size_t most = static_cast<std::size_t>(std::min<std::uint64_t>(size - had, chunk.size()));
        const Input::Got what = file.read(chunk, most, got);
        if (what != Input::Got::Bytes) {
            return what == Input::Got::End;
        }
        hash.add(view_of(chunk).part(0, got));
        had += got;
    }
    return true;
}

bool scan_list(Input& input, ListFacts& facts) {
    Sha256 hash;
    Segments segments(input);
    segments.lines().hash_into(&hash);
    ListFacts made;
    for (std::uint64_t starts = 0; starts < 2;) {
        const Segments::Event event = segments.next();
        if (event == Segments::Event::Failed) {
            return false;
        }
        if (event == Segments::Event::Start && ++starts == 2) {
            made.has_several = true;
        } else if (event == Segments::Event::End && !made.has_stream) {
            made.has_stream = true;
            made.stream = hash.hash();  // A first stream begins with the first byte, so this is the hash of it alone
        } else if (event == Segments::Event::Broken || event == Segments::Event::Behind
                   || event == Segments::Event::Finished) {
            break;
        }
    }
    if (!segments.lines().read_rest()) {
        return false;
    }
    made.whole = hash.hash();
    facts = made;
    return true;
}

}  // namespace

bool read_image(const std::string& name, FileId& image, std::string& why) noexcept {
    try {
        File file;
        std::vector<char> chunk(CHUNK_SIZE);
        Sha256 hash;
        FileId made;
        // One byte more than an image can have is enough to know that no stream is about this one
        if (!file.open(name) || !hash_bytes(file, chunk, MAX_FILE_SIZE + 1, hash, made.size)) {
            return fail(why, "the image can't be read");
        }
        made.sha256 = hash.hash();
        image = made;
        return true;
    } catch (...) {
        return false;
    }
}

bool read_list(Input& input, ListFacts& facts, std::string& why) noexcept {
    try {
        return scan_list(input, facts) || fail(why, "the list can't be read");
    } catch (...) {
        return false;
    }
}

bool read_tree(const std::string& name, std::shared_ptr<const Finder>& finder, bool& has_data,
               std::string& why) noexcept {
    try {
        File file;
        if (!file.open(name)) {
            return fail(why, "the tree can't be read");
        }
        Held nothing;
        nothing.data_name = name + ".data";
        Reader reader(file, nothing);
        Result result;
        // Only the first stream counts. What follows it can be about something else
        if (reader.next(result) != Reader::Status::Stream) {
            return fail(why, "the tree has no stream");
        }
        if (!result.is_accepted) {
            return fail(why, "the tree is refused, " + result.reason);
        }
        if (!result.tree || !result.tree->size()) {
            return fail(why, "the tree has no items");
        }
        finder = std::make_shared<const Finder>(result.tree);
        has_data = result.has_data;
        return true;
    } catch (...) {
        return false;
    }
}

bool check_data_file(const std::string& name, const FileId& data, const FileId& image, std::string& why) {
    File file;
    if (name.empty() || !file.open_regular(name)) {
        return fail(why, "the data file is missing, or is no regular file");
    }
    if (file.size() != data.size) {
        return fail(why, "the data file has another size than `data`");
    }
    std::vector<char> chunk(CHUNK_SIZE);
    Sha256 hash;
    std::uint64_t had = 0;
    if (!hash_bytes(file, chunk, image.size, hash, had) || had != image.size) {
        return fail(why, "the data file can't be read to its end");
    }
    if (hash.hash() != image.sha256) {
        return fail(why, "the data file doesn't begin with the image");
    }
    if (!hash_bytes(file, chunk, data.size - image.size, hash, had) || had != data.size - image.size) {
        return fail(why, "the data file can't be read to its end");
    }
    if (hash.hash() != data.sha256) {
        return fail(why, "the data file has another hash than `data`");
    }
    // It could have grown since it was opened
    Sha256 nothing;
    return (hash_bytes(file, chunk, 1, nothing, had) && !had) || fail(why, "the data file is longer than `data` says");
}

}  // namespace utef
