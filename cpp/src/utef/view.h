// SPDX-License-Identifier: BSD-2-Clause
// Checked views of memory that somebody else owns, as C++11 has neither string_view nor span.
//
// This is the only file with bare pointers into data. Each index is checked, as the hardened mode of the standard
// library does it for its containers: a wrong one ends the program, and never reads something else. No input may get
// that far, so such a stop is always a mistake of the reader itself.
#ifndef UTEF_VIEW_H
#define UTEF_VIEW_H

#include <array>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace utef {

// Ends the program after a wrong index
[[noreturn]] inline void stop() noexcept { std::abort(); }

template <class T>
class View {
public:
    constexpr View() noexcept : data_(nullptr), size_(0) {}
    // Where the bytes of a caller come in: the caller answers for the size. Everything else uses view_of()
    constexpr View(const T* data, std::size_t size) noexcept : data_(data), size_(size) {}

    constexpr std::size_t size() const noexcept { return size_; }
    constexpr bool empty() const noexcept { return size_ == 0; }
    constexpr const T* data() const noexcept { return data_; }
    const T* begin() const noexcept { return data_; }
    const T* end() const noexcept { return size_ ? data_ + size_ : data_; }

    const T& operator[](std::size_t at) const noexcept {
        if (at >= size_) {
            stop();
        }
        return data_[at];
    }

    // `count` elements from `at` on
    View part(std::size_t at, std::size_t count) const noexcept {
        if (at > size_ || count > size_ - at) {
            stop();
        }
        return count ? View(data_ + at, count) : View();
    }
    View from(std::size_t at) const noexcept {
        if (at > size_) {
            stop();
        }
        return part(at, size_ - at);
    }

private:
    const T* data_;
    std::size_t size_;
};

// The text of a literal, without the zero behind it
template <std::size_t N>
constexpr View<char> literal(const char (&text)[N]) noexcept {
    return View<char>(text, N - 1);
}

// Views of containers. One of a temporary would outlive it at once, so it doesn't compile
inline View<char> view_of(const std::string& text) noexcept { return View<char>(text.data(), text.size()); }
template <class T>
View<T> view_of(const std::vector<T>& all) noexcept { return View<T>(all.data(), all.size()); }
template <class T, std::size_t N>
View<T> view_of(const std::array<T, N>& all) noexcept { return View<T>(all.data(), N); }
template <class T, std::size_t N>
constexpr View<T> view_of(const T (&all)[N]) noexcept { return View<T>(all, N); }
View<char> view_of(const std::string&& text) = delete;
template <class T>
View<T> view_of(const std::vector<T>&& all) = delete;
template <class T, std::size_t N>
View<T> view_of(const std::array<T, N>&& all) = delete;

// Less than 0 if `one` comes first in the order of the bytes, 0 if both are the same, and more than 0 otherwise
inline int compare(View<char> one, View<char> other) noexcept {
    const std::size_t both = one.size() < other.size() ? one.size() : other.size();
    const int order = both ? std::memcmp(one.data(), other.data(), both) : 0;
    return order ? order : one.size() < other.size() ? -1 : one.size() > other.size() ? 1 : 0;
}

inline bool operator==(View<char> one, View<char> other) noexcept {
    return one.size() == other.size() && compare(one, other) == 0;
}

// Where `wanted` is for the first time, or the size if it is nowhere
inline std::size_t find(View<char> text, char wanted) noexcept {
    const void* found = text.empty() ? nullptr : std::memchr(text.data(), wanted, text.size());
    return found ? static_cast<std::size_t>(static_cast<const char*>(found) - text.data()) : text.size();
}

inline void append(std::string& to, View<char> text) {
    if (!text.empty()) {
        to.append(text.data(), text.size());
    }
}

inline std::string string_of(View<char> text) {
    std::string made;
    append(made, text);
    return made;
}

}  // namespace utef

#endif
