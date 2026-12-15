// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Directory operations still needed by Kingdoms.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// The recursive scan must merge sources again at each level. The paired
/// sort and the listing with size tags still need a shared implementation.
inline constexpr std::array<std::string_view, 3> directory_not_implemented = {
    "net_walk_directory",
    "net_sort_two_name_lists",
    "net_compare_file_times",
};

} // namespace oa::kingdoms::netgame::records
