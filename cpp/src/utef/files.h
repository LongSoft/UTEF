// SPDX-License-Identifier: BSD-2-Clause
// Files, for POSIX and Windows. All code that differs between systems is in files.cpp
#ifndef UTEF_FILES_H
#define UTEF_FILES_H

#include "lines.h"

#include <cstdint>
#include <string>

namespace utef {

// A file or a pipe to read. All names are in UTF-8
class File : public Input {
public:
    File() noexcept {}
    ~File() override { close(); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;

    // Opens a file, a pipe or a device, but no folder. This waits until somebody writes into a named pipe
    bool open(const std::string& name) noexcept { return open(name, false); }
    // Opens a regular file only. This never waits for anything
    bool open_regular(const std::string& name) noexcept { return open(name, true); }
    void close() noexcept;

    // Whether it is a regular file, and its size then
    bool is_regular() const noexcept { return is_regular_; }
    std::uint64_t size() const noexcept { return size_; }

    Got read(std::vector<char>& bytes, std::size_t most, std::size_t& got) override;

private:
    bool open(const std::string& name, bool only_regular) noexcept;

#ifdef _WIN32
    void* handle_ = nullptr;
#else
    int descriptor_ = -1;
#endif
    bool is_regular_ = false;
    std::uint64_t size_ = 0;
};

}  // namespace utef

#endif
