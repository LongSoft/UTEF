// SPDX-License-Identifier: BSD-2-Clause
// utef-check: says what is in a file of UTEF streams, as tests/README.md describes it
#include "utef/files.h"
#include "utef/reader.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <fcntl.h>
#include <io.h>
#endif

namespace {

using namespace utef;

const int ALL_ACCEPTED = 0;
const int SOME_REFUSED = 1;
const int CANT_READ = 2;  // Also for wrong arguments

struct Options {
    bool has_data = false, has_tree = false, has_image = false, has_list = false;
    std::string data, tree, image, list, stream;
    bool is_without_image = false;
    bool is_many = false;
};

// Collects what goes to the standard output
class Output {
public:
    void add(const std::string& text) {
        text_ += text;
        if (text_.size() >= MOST) {
            flush();
        }
    }
    void flush() {
        if (!text_.empty() && std::fwrite(text_.data(), 1, text_.size(), stdout) != text_.size()) {
            has_failed_ = true;
        }
        has_failed_ = std::fflush(stdout) != 0 || has_failed_;
        text_.clear();
    }
    // Forgets what was added for a file that turned out to be unreadable
    void drop() { text_.clear(); }
    bool has_failed() const { return has_failed_; }

private:
    static const std::size_t MOST = 1u << 20;

    std::string text_;
    bool has_failed_ = false;
};

void complain(const std::string& text) { std::fprintf(stderr, "utef-check: %s\n", text.c_str()); }

// Texts from the reader have printable ASCII only, so two characters need an escape
std::string quoted(const std::string& text) {
    std::string made = "\"";
    for (const char c : text) {
        made += c == '"' || c == '\\' ? std::string("\\") + c : std::string(1, c);
    }
    return made + "\"";
}

void write_found(const Result& result, Output& output) {
    output.add(",\"found\":[");
    bool is_first = true;
    for (const Found& entry : result.found) {
        output.add((is_first ? "{\"line\":" : ",{\"line\":") + std::to_string(entry.line) + ",\"items\":[");
        is_first = false;
        for (std::size_t i = 0; i < entry.count; ++i) {
            output.add((i ? ",\"" : "\"") + result.finder->tree().path_of(result.item_of(entry, i)) + "\"");
        }
        output.add("]}");
    }
    output.add("]");
}

void write_stream(const Result& result, Output& output) {
    if (!result.is_accepted) {
        output.add("{\"accepted\":false,\"reason\":" + quoted(result.reason) + "}\n");
        return;
    }
    const std::string content = string_of(names_of(List::Content)[static_cast<std::size_t>(result.content)]);
    output.add("{\"accepted\":true,\"content\":\"" + content + "\"");
    if (result.tree) {
        output.add(",\"items\":" + std::to_string(result.tree->size()));
    } else if (result.has_found) {
        write_found(result, output);
    }
    output.add("}\n");
}

int check_file(const std::string& name, const Options& options, Held held, Output& output) {
    File file;
    if (!file.open(name)) {
        return CANT_READ;
    }
    // A pipe has no name to derive that of the data file from, and no folder for the files that changes name
    held.has_folder = file.is_regular();
    held.data_name = options.has_data ? options.data : file.is_regular() ? name + ".data" : std::string();
    Reader reader(file, held);
    int code = ALL_ACCEPTED;
    for (;;) {
        Result result;
        switch (reader.next(result)) {
        case Reader::Status::Stream:
            write_stream(result, output);
            code = result.is_accepted ? code : SOME_REFUSED;
            break;
        case Reader::Status::Behind:
            output.add("{\"behind\":" + quoted(result.reason) + "}\n");
            break;
        case Reader::Status::Finished:
            return code;
        case Reader::Status::Failed:
            output.drop();
            return CANT_READ;
        }
        if (!file.is_regular()) {
            output.flush();  // Whoever writes into a pipe may wait for the answer
        }
    }
}

int check_many(const Options& options, const Held& held, Output& output) {
    File file;
    std::vector<char> chunk(65536);
    std::string names;
    if (!file.open(options.stream)) {
        complain("can't read " + options.stream);
        return CANT_READ;
    }
    for (;;) {
        std::size_t got = 0;
        const Input::Got what = file.read(chunk, chunk.size(), got);
        if (what == Input::Got::Failed) {
            complain("can't read " + options.stream);
            return CANT_READ;
        }
        if (what == Input::Got::End) {
            break;
        }
        append(names, view_of(chunk).part(0, got));
    }
    for (View<char> left = view_of(names); !left.empty();) {
        const std::size_t size = find(left, '\n');
        std::string name = string_of(left.part(0, size));
        left = left.from(size < left.size() ? size + 1 : size);
#ifdef _WIN32
        if (!name.empty() && name[name.size() - 1] == '\r') {
            name.erase(name.size() - 1);  // Text files end their lines so here
        }
#endif
        if (check_file(name, options, held, output) == CANT_READ) {
            complain("can't read " + name);
        }
        output.add("\n");
    }
    return ALL_ACCEPTED;
}

bool parse(const std::vector<std::string>& words, Options& options) {
    bool has_stream = false;
    for (std::size_t i = 0; i < words.size(); ++i) {
        const std::string& word = words[i];
        bool* is_given = nullptr;
        std::string* value = nullptr;
        if (word == "--data") {
            is_given = &options.has_data;
            value = &options.data;
        } else if (word == "--tree") {
            is_given = &options.has_tree;
            value = &options.tree;
        } else if (word == "--image") {
            is_given = &options.has_image;
            value = &options.image;
        } else if (word == "--list") {
            is_given = &options.has_list;
            value = &options.list;
        } else if (word == "--no-image") {
            options.is_without_image = true;
            continue;
        } else if (word == "--many") {
            options.is_many = true;
            continue;
        } else if (has_stream || word.compare(0, 2, "--") == 0) {
            return false;
        } else {
            has_stream = true;
            options.stream = word;
            continue;
        }
        if (*is_given || ++i == words.size()) {
            return false;
        }
        *is_given = true;
        *value = words[i];
    }
    return has_stream && !(options.has_image && options.is_without_image);
}

bool read_held(const Options& options, Held& held, std::string& why) {
    bool has_data = false;
    if (options.has_tree && !read_tree(options.tree, held.finder, has_data, why)) {
        return false;
    }
    if (options.has_image) {
        if (!read_image(options.image, held.image, why)) {
            return false;
        }
        if (options.has_tree && !(held.finder->tree().image() == held.image)) {
            why = "the tree is of another image";
            return false;
        }
        held.has_image = true;
    } else if (has_data && !options.is_without_image) {
        held.image = held.finder->tree().image();
        held.has_image = true;
    }
    if (options.has_list) {
        File file;
        if (!file.open(options.list) || !read_list(file, held.list, why)) {
            why = "the list can't be read";
            return false;
        }
        held.has_list = true;
    }
    return true;
}

int run(const std::vector<std::string>& words) {
    Options options;
    if (!parse(words, options)) {
        complain("usage: utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] [--many] "
                 "STREAM");
        return CANT_READ;
    }
    Held held;
    std::string why;
    if (!read_held(options, held, why)) {
        complain(why.empty() ? "the memory doesn't suffice" : why);
        return CANT_READ;
    }
    Output output;
    const int code = options.is_many ? check_many(options, held, output)
                                     : check_file(options.stream, options, held, output);
    if (code == CANT_READ && !options.is_many) {
        complain("can't read " + options.stream);
    }
    output.flush();
    if (output.has_failed()) {
        complain("can't write the answer");
        return CANT_READ;
    }
    return code;
}

#ifdef _WIN32

std::string in_utf8(const wchar_t* text) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    std::vector<char> bytes(size > 0 ? static_cast<std::size_t>(size) : 1);
    WideCharToMultiByte(CP_UTF8, 0, text, -1, bytes.data(), size, nullptr, nullptr);
    return std::string(bytes.data());
}

// The arguments of main() are in a code page that doesn't have all names
std::vector<std::string> words_of(int, char**) {
    std::vector<std::string> words;
    int count = 0;
    wchar_t** const given = CommandLineToArgvW(GetCommandLineW(), &count);
    const View<wchar_t*> all(given, given && count > 0 ? static_cast<std::size_t>(count) : 0);
    for (std::size_t i = 1; i < all.size(); ++i) {
        words.push_back(in_utf8(all[i]));
    }
    LocalFree(given);
    _setmode(_fileno(stdout), _O_BINARY);  // Lines end with a line feed alone
    return words;
}

#else

std::vector<std::string> words_of(int count, char** given) {
    std::vector<std::string> words;
    const View<char*> all(given, count > 0 ? static_cast<std::size_t>(count) : 0);
    for (std::size_t i = 1; i < all.size(); ++i) {
        words.push_back(all[i]);
    }
    return words;
}

#endif

}  // namespace

int main(int count, char** given) {
    try {
        return run(words_of(count, given));
    } catch (...) {
        complain("the memory doesn't suffice");
        return CANT_READ;
    }
}
