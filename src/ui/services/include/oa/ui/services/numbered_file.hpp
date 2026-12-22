// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Names for files kept in a numbered row, such as posters: each new file
// takes the number after the highest one already there.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace oa::ui::services {

/// The highest number the files of one folder carry after a shared prefix.
struct NumberedFiles {
    std::size_t skip{}; ///< characters of each name before its number
    int32_t highest{};  ///< the highest number seen, or the starting value

    /// Reads the decimal number after the prefix. A name shorter than the prefix is skipped,
    /// and one with no digits there counts as 0.
    /// @param name a listed file name, without its folder
    void keep(const char* name) noexcept;

    /// Names the file after the highest one seen, with at least four digits.
    /// @param stem everything before the number
    /// @param extension the file extension, without the dot
    /// @return the file name
    [[nodiscard]] std::string next(std::string_view stem, std::string_view extension) const;
};

} // namespace oa::ui::services
