// SPDX-License-Identifier: BSD-2-Clause
// What a reader has besides the stream that it reads: the image, a tree of it, and the list that an outcome answers
#ifndef UTEF_HELD_H
#define UTEF_HELD_H

#include "finder.h"
#include "lines.h"
#include "tree.h"

#include <memory>
#include <string>

namespace utef {

// What an outcome can say about the list of changes that it answers
struct ListFacts {
    Hash whole = {{}};          // The hash of all bytes, for a list of form `text`
    bool has_stream = false;    // Whether the file begins with a stream that has an `end`
    Hash stream = {{}};         // The hash of that stream, for a list of form `utef`
    bool has_several = false;   // Whether another stream follows it
};

struct Held {
    bool has_image = false;
    FileId image;
    std::shared_ptr<const Finder> finder;  // Looks for items in the tree. Without one the reader only reads
    bool has_list = false;
    ListFacts list;
    std::string data_name;   // The data file for the stream that names one, or empty if there is none
    bool has_folder = true;  // Whether the names of payload files in `changes` have a folder. A pipe has none
};

// These read a whole file, and say in `why` what is wrong otherwise. A tree has its data beside it, in a file of the
// same name with .data behind it
bool read_image(const std::string& name, FileId& image, std::string& why) noexcept;
bool read_list(Input& input, ListFacts& facts, std::string& why) noexcept;
bool read_tree(const std::string& name, std::shared_ptr<const Finder>& finder, bool& has_data,
               std::string& why) noexcept;

// Compares a data file with what a stream says about it: the whole file, and the image at its beginning
bool check_data_file(const std::string& name, const FileId& data, const FileId& image, std::string& why);

}  // namespace utef

#endif
