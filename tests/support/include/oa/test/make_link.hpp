// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Symbolic links for a test, where the system makes them.
//
// Windows makes links for administrators and in its developer mode only, and
// Wine reports a link made and makes none. Every other system must make one.
#pragma once

#include <cstdio>
#include <filesystem>
#include <system_error>

namespace oa::test {

/// Makes a symbolic link to a file or a folder. A test leaves out what it checks
/// of a link that is not there.
///
/// @param to what it links to; a relative path is taken from the link's folder
/// @param link the link's path
/// @return true when the link is there
inline bool make_link(const std::filesystem::path& to, const std::filesystem::path& link) {
    std::error_code error;
    std::error_code status;
    if (std::filesystem::is_directory(link.parent_path() / to, status))
        std::filesystem::create_directory_symlink(to, link, error);
    else
        std::filesystem::create_symlink(to, link, error);
    if (!error && std::filesystem::is_symlink(link, status))
        return true;
#ifndef _WIN32
    throw std::filesystem::filesystem_error("the test's link is not there", to, link, error);
#else
    std::fprintf(stderr, "this system made no link: %s\n", error.message().c_str());
    return false;
#endif
}

/// Puts a file or a folder at another place too: a link, and a copy where the
/// system makes none.
///
/// @param from the file or folder, by its whole path
/// @param place where a test looks for it
inline void bring_in(const std::filesystem::path& from, const std::filesystem::path& place) {
    if (!make_link(from, place))
        std::filesystem::copy(from, place, std::filesystem::copy_options::recursive);
}

} // namespace oa::test
