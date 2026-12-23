// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/text.hpp"
#include "oa/data/defs/files.hpp"
#include "oa/data/defs/layout.hpp"

#include <array>
#include <exception>
#include <vector>

namespace oa::data::defs {

/// Collects TDF names in file order before a loader starts reading files.
struct TdfNames {
    std::vector<std::array<char, path_capacity>> names;
    bool failed{};

    /// Lists one directory, keeping the names collected even on failure.
    ///
    /// @param files file boundary
    /// @param directory directory to enumerate
    /// @param limit maximum number of names, zero for no loader limit
    TdfNames(const Files* files, DataDirectory directory, uint32_t limit = 0) noexcept
        : limit_(limit) {
        files->list(files->context, directory_name(directory), "tdf", collect, this);
    }

  private:

    uint32_t limit_{};

    /// Appends one file name, truncating it to a terminated path buffer.
    ///
    /// @param[in,out] user list being filled
    /// @param name file name without its directory
    static void collect(void* user, const char* name) noexcept {
        auto& list = *static_cast<TdfNames*>(user);
        if (list.limit_ != 0 && (list.failed || list.names.size() >= list.limit_)) {
            list.failed = true;
            return;
        }
        try {
            auto& path = list.names.emplace_back();
            base::text::copy_padded(path.data(), name, path_capacity - 1);
            path.back() = '\0';
        } catch (const std::exception&) {
            list.failed = true;
        }
    }
};

} // namespace oa::data::defs
