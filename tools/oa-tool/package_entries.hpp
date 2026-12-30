// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which files of a folder a package leaves out, the paths the others have in
// it, their order and how each is stored. pack.cpp and pack_map.cpp follow
// the same rules.

#pragma once

#include "pack_names.hpp"

#include "oa/formats/zip/writer.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace oa::tool::detail {

/// How an entry the walk met is left out of the package.
enum class Omit : uint8_t {
    none,  ///< it may be packed
    entry, ///< this entry is left out; a folder is still entered
    tree,  ///< this entry and everything under it are left out
};

/// Returns a path's UTF-8 spelling, with '/' between parts.
///
/// @param path the path
/// @return its UTF-8 spelling
[[nodiscard]] std::string utf8_of(const std::filesystem::path& path);

/// Returns a text with its ASCII letters lowered.
///
/// @param text the text
/// @return the lowered text
[[nodiscard]] std::string folded(std::string_view text);

/// Returns the last '/'-separated part of a relative path.
///
/// @param path the path
/// @return its last part
[[nodiscard]] std::string_view last_part(std::string_view path);

/// Tells whether left sorts before right in unsigned byte order.
///
/// @param left one path
/// @param right the other
/// @return true when left comes first
[[nodiscard]] bool bytes_before(std::string_view left, std::string_view right);

/// Says whether a relative path is one the package leaves out.
///
/// __MACOSX and .backup are left out only as the first part, which is where
/// the installer leaves them out. .DS_Store and AppleDouble names are left
/// out at any depth. .git and .oa-origin.yaml are left out at any depth:
/// a package never carries them.
///
/// @param relative the path inside the folder
/// @return how it is left out
[[nodiscard]] Omit omit_of(std::string_view relative);

/// Returns the path of an entry inside the folder, or refuses one that is not.
///
/// @param folder the folder being packed
/// @param path the entry's path
/// @return the relative path, '/' between parts
/// @throws Failure when the entry lies outside the folder
[[nodiscard]] std::string
relative_of(const std::filesystem::path& folder, const std::filesystem::path& path);

/// Returns how an item is stored. Empty files and the stored extensions are
/// stored; every other file is deflated. A folder is stored.
///
/// @param item the item
/// @return the method
[[nodiscard]] oa::formats::zip::Method method_of(const Item& item);

} // namespace oa::tool::detail
