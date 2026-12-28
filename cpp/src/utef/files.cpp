// SPDX-License-Identifier: BSD-2-Clause
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64  // For files over 2 GiB on systems of 32 bits
#endif
#include "files.h"

#include <algorithm>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace utef {

namespace {
const std::size_t MOST_AT_ONCE = 1u << 30;  // Some systems take no more than 2 GiB in one call
}

#ifdef _WIN32

bool File::open(const std::string& name, bool only_regular) noexcept {
    close();
    try {
        const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.c_str(), -1, nullptr, 0);
        if (size <= 0 || name.find('\0') != std::string::npos) {
            return false;
        }
        std::vector<wchar_t> wide(static_cast<std::size_t>(size));
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.c_str(), -1, wide.data(), size) != size) {
            return false;
        }
        const HANDLE handle = CreateFileW(wide.data(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE) {
            return false;
        }
        handle_ = handle;
    } catch (...) {
        return false;
    }
    LARGE_INTEGER bytes = {};
    is_regular_ = GetFileType(handle_) == FILE_TYPE_DISK && GetFileSizeEx(handle_, &bytes);
    size_ = is_regular_ ? static_cast<std::uint64_t>(bytes.QuadPart) : 0;
    if (only_regular && !is_regular_) {
        close();
        return false;
    }
    return true;
}

void File::close() noexcept {
    if (handle_) {
        CloseHandle(handle_);
    }
    handle_ = nullptr;
    is_regular_ = false;
    size_ = 0;
}

Input::Got File::read(std::vector<char>& bytes, std::size_t most, std::size_t& got) {
    got = 0;
    DWORD count = 0;
    const std::size_t wanted = std::min(std::min(most, bytes.size()), MOST_AT_ONCE);
    if (!handle_) {
        return Got::Failed;
    }
    if (!ReadFile(handle_, bytes.data(), static_cast<DWORD>(wanted), &count, nullptr)) {
        return GetLastError() == ERROR_BROKEN_PIPE ? Got::End : Got::Failed;  // How a pipe says that it ends
    }
    got = count;
    return got ? Got::Bytes : Got::End;
}

#else

bool File::open(const std::string& name, bool only_regular) noexcept {
    close();
    if (name.find('\0') != std::string::npos) {
        return false;
    }
    // Without O_NONBLOCK, opening a named pipe would wait for somebody who writes into it
    const int flags = O_RDONLY | O_CLOEXEC | (only_regular ? O_NONBLOCK : 0);
    do {
        descriptor_ = ::open(name.c_str(), flags);
    } while (descriptor_ < 0 && errno == EINTR);
    if (descriptor_ < 0) {
        return false;
    }
    struct stat facts = {};
    if (::fstat(descriptor_, &facts) || S_ISDIR(facts.st_mode) || (only_regular && !S_ISREG(facts.st_mode))) {
        close();
        return false;
    }
    is_regular_ = S_ISREG(facts.st_mode);
    size_ = is_regular_ && facts.st_size > 0 ? static_cast<std::uint64_t>(facts.st_size) : 0;
    return true;
}

void File::close() noexcept {
    if (descriptor_ >= 0) {
        ::close(descriptor_);
    }
    descriptor_ = -1;
    is_regular_ = false;
    size_ = 0;
}

Input::Got File::read(std::vector<char>& bytes, std::size_t most, std::size_t& got) {
    got = 0;
    const std::size_t wanted = std::min(std::min(most, bytes.size()), MOST_AT_ONCE);
    for (;;) {
        const ssize_t count = ::read(descriptor_, bytes.data(), wanted);
        if (count >= 0) {
            got = static_cast<std::size_t>(count);
            return got ? Got::Bytes : Got::End;
        }
        if (errno != EINTR) {
            return Got::Failed;
        }
    }
}

#endif

}  // namespace utef
