// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules of package_entries.hpp.

#include "package_entries.hpp"

#include "command.hpp"

#include <algorithm>
#include <cstddef>

namespace oa::tool::detail {
namespace {

namespace zip = oa::formats::zip;

/// Returns the first '/'-separated part of a relative path.
///
/// @param path the path
/// @return its first part
std::string_view first_part(std::string_view path) {
    return path.substr(0, path.find('/'));
}

/// Tells whether any part of a path is `folded_name`.
///
/// @param path the path, '/' between parts
/// @param folded_name the part, already folded
/// @return true when a part is that name
bool any_part_is(std::string_view path, std::string_view folded_name) {
    std::size_t start = 0;
    while (start < path.size()) {
        const std::size_t slash = path.find('/', start);
        const std::string_view part = slash == std::string_view::npos
                                          ? path.substr(start)
                                          : path.substr(start, slash - start);
        if (folded(part) == folded_name)
            return true;
        if (slash == std::string_view::npos)
            return false;
        start = slash + 1;
    }
    return false;
}

/// Tells whether a file's extension is one that is stored, without case.
///
/// A name whose only dot is its first character has no extension.
///
/// @param name the file's path inside the package
/// @return true for the stored extensions
bool stored_extension(std::string_view name) {
    const std::string_view base = last_part(name);
    const std::size_t dot = base.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 >= base.size())
        return false;
    const std::string extension = folded(base.substr(dot + 1));
    static constexpr std::string_view stored[] = {
        "png",
        "jpg",
        "jpeg",
        "gif",
        "ogg",
        "mp3",
        "zip",
        "gz",
        "bz2",
        "xz",
        "7z",
        "oamod",
        "oalang",
        "oamap",
    };
    for (const std::string_view one : stored)
        if (extension == one)
            return true;
    return false;
}

} // namespace

std::string utf8_of(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::string folded(std::string_view text) {
    std::string lowered(text);
    for (char& character : lowered)
        if (character >= 'A' && character <= 'Z')
            character = static_cast<char>(character - 'A' + 'a');
    return lowered;
}

std::string_view last_part(std::string_view path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

bool bytes_before(std::string_view left, std::string_view right) {
    const auto* left_bytes = reinterpret_cast<const uint8_t*>(left.data());
    const auto* right_bytes = reinterpret_cast<const uint8_t*>(right.data());
    return std::lexicographical_compare(
        left_bytes, left_bytes + left.size(), right_bytes, right_bytes + right.size()
    );
}

Omit omit_of(std::string_view relative) {
    const std::string first = folded(first_part(relative));
    if (first == "__macosx" || first == ".backup")
        return Omit::tree;
    if (any_part_is(relative, ".git") || any_part_is(relative, ".oa-origin.yaml"))
        return Omit::tree;
    const std::string last = folded(last_part(relative));
    if (last == ".ds_store" || last.starts_with("._"))
        return Omit::entry;
    return Omit::none;
}

std::string relative_of(const std::filesystem::path& folder, const std::filesystem::path& path) {
    const std::string text = utf8_of(path.lexically_relative(folder));
    if (text.empty() || text == "." || text == ".." || text.starts_with("../") ||
        text.starts_with("/"))
        throw Failure("the folder holds a path outside it");
    return text;
}

zip::Method method_of(const Item& item) {
    if (item.folder || item.bytes == 0 || stored_extension(item.name))
        return zip::Method::stored;
    return zip::Method::deflated;
}

} // namespace oa::tool::detail
