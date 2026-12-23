// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/data/mod_profile.hpp"
#include "oa/formats/hpi.hpp"

#include <filesystem>
#include <optional>
#include <span>

namespace oa::data::mod_profile {

/// Finds the first entry matching a profile or settings name without regard to ASCII case.
/// @param folder the directory to search
/// @param name the entry to find
/// @return the actual path, or no path if there is no match
[[nodiscard]] std::optional<std::filesystem::path>
find_profile_file(const std::filesystem::path& folder, std::string_view name);

/// How a bounded profile read ended.
enum class ProfileRead { complete, open_failed, read_failed };

/// Reads up to one byte beyond the profile limit so the resolver can diagnose excess input.
/// @param file the profile path
/// @param[out] bytes the bytes obtained after opening the file
/// @return whether opening or reading failed, or the bounded read completed
[[nodiscard]] ProfileRead
read_profile_bytes(const std::filesystem::path& file, std::vector<uint8_t>& bytes);

/// Identifies a failed installation archive named by the profile.
/// @param file the profile path for the diagnostic
/// @param names the requested installation archive names
/// @param archive one discovery result
/// @return a diagnostic even if discovery supplied no message, or none for other outcomes
[[nodiscard]] std::optional<Diagnostic> installation_archive_error(
    const std::filesystem::path& file,
    std::span<const std::string> names,
    const DiscoveredArchive& archive
);

} // namespace oa::data::mod_profile
