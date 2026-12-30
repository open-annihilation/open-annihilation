// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/services/numbered_file.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::ui::services {

void NumberedFiles::keep(const char* name) noexcept {
    if (std::strlen(name) < skip)
        return;
    highest = std::max<int32_t>(highest, std::atoi(name + skip));
}

std::string NumberedFiles::next(std::string_view stem, std::string_view extension) const {
    constexpr std::size_t number_bytes = 16;
    char number[number_bytes];
    std::snprintf(number, sizeof number, "%04i", highest + 1);
    return std::string(stem) + number + "." + std::string(extension);
}

} // namespace oa::ui::services
