// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/text.hpp"

#include <cstdio>
#include <span>

namespace oa::base::text {

/// Chooses a file in a variant directory when present, otherwise in the base directory.
///
/// @param[out] path room for the terminated path
/// @param directory base directory
/// @param name file name, including any extension to replace
/// @param extension new extension without the dot
/// @param variant suffix after the directory dash, null or empty for the base directory
/// @param exists tests whether the variant file can be opened
template <class Exists>
void build_variant_path(
    std::span<char> path,
    const char* directory,
    const char* name,
    const char* extension,
    const char* variant,
    Exists exists
) noexcept {
    if (path.empty())
        return;
    const auto finish = [&] {
        cut_at_last_dot(path.data());
        append_terminated(path, ".");
        append_terminated(path, extension);
    };
    if (variant && *variant) {
        std::snprintf(path.data(), path.size(), "%s-%s\\%s", directory, variant, name);
        finish();
        if (exists(path.data()))
            return;
    }
    std::snprintf(path.data(), path.size(), "%s\\%s", directory, name);
    finish();
}

} // namespace oa::base::text
