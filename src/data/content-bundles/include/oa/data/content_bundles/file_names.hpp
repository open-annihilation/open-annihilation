// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the names of a bundle's files are compared: without regard to ASCII
// case or slash direction, and by the last name alone when a source gives a
// name with no directory. The table's own check, the copy and the installer
// readers all compare names this way.
#pragma once

#include "oa/data/content_bundles.hpp"

#include <stddef.h>
#include <string_view>

namespace oa::data::content_bundles {

/// Folds a path byte: ASCII capitals to lower case, and `\` to `/`.
///
/// @param byte a byte of a path
/// @return the folded byte
[[nodiscard]] constexpr char fold_byte(char byte) noexcept {
    if (byte == '\\')
        return '/';
    if (byte >= 'A' && byte <= 'Z')
        return static_cast<char>(byte - 'A' + 'a');
    return byte;
}

/// Reports whether two paths are the same without regard to ASCII case or slash direction.
///
/// @param left a path
/// @param right another path
/// @return true when they fold to the same bytes
[[nodiscard]] constexpr bool same_path(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (size_t index = 0; index < left.size(); ++index) {
        if (fold_byte(left[index]) != fold_byte(right[index]))
            return false;
    }
    return true;
}

/// Returns the last name of a path.
///
/// @param path a path, with `/` or `\`
/// @return the part after the last separator, or the whole path
[[nodiscard]] constexpr std::string_view last_name(std::string_view path) noexcept {
    size_t start = 0;
    for (size_t index = 0; index < path.size(); ++index) {
        if (path[index] == '/' || path[index] == '\\')
            start = index + 1;
    }
    return path.substr(start);
}

/// Reports whether a path names a directory.
///
/// @param path a path
/// @return true when it holds `/` or `\`
[[nodiscard]] constexpr bool has_directory(std::string_view path) noexcept {
    for (char byte : path) {
        if (byte == '/' || byte == '\\')
            return true;
    }
    return false;
}

/// Reports whether a name a source gives is one of a file's names.
///
/// A name with a directory must be the whole copy name or a whole source
/// name. A name without one may also be the last name of either.
///
/// @param listed the name the source gives
/// @param file a file of a bundle
/// @return true when the name is the file's
[[nodiscard]] constexpr bool
names_match(std::string_view listed, const ContentFile& file) noexcept {
    if (same_path(listed, file.copy_name))
        return true;
    for (std::string_view source_name : file.source_names) {
        if (same_path(listed, source_name))
            return true;
    }
    if (has_directory(listed))
        return false;
    if (same_path(listed, last_name(file.copy_name)))
        return true;
    for (std::string_view source_name : file.source_names) {
        if (same_path(listed, last_name(source_name)))
            return true;
    }
    return false;
}

} // namespace oa::data::content_bundles
