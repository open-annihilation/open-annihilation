// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key layout a command line names for one run: an installed layout's id,
// or a file, folder or package read here and never installed.
#pragma once

#include "oa/formats/oakeys/manifest.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace oa::app::package_install::oakeys {

/// A layout's manifest as read from a file, or the lines that say why not.
struct LayoutFile {
    bool ok{};                                ///< the manifest was read
    oa::formats::oakeys::Manifest manifest{}; ///< the manifest, when `ok`
    std::vector<std::string> lines{};         ///< what is wrong with it, otherwise
};

/// Reads oakeys.yaml, or the oakeys.yaml inside a folder.
///
/// @param path a file or a folder
/// @return the manifest, or the lines that say why it cannot be read
[[nodiscard]] LayoutFile read_layout_file(const std::filesystem::path& path);

/// What `--keys` named.
struct NamedLayout {
    /// The manifest of the file, folder or package. None when `--keys` named
    /// an id, which the caller looks up in the Keys folder.
    std::optional<oa::formats::oakeys::Manifest> manifest{};
    std::string refusal{};            ///< why the run cannot use it; empty when it can
    std::vector<std::string> lines{}; ///< each problem found, before the refusal
};

/// Opens the layout `--keys` names, when it names a path. A `.oakeys` file
/// is checked as an install checks it and read in memory. Nothing is written.
///
/// A separator, an absolute path, a name that is there, and a name that ends
/// in oakeys.yaml or `.oakeys` are paths. Anything else is an id.
///
/// @param named the option's value, or empty
/// @return the manifest, nothing for an id, or the refusal
[[nodiscard]] NamedLayout open_named_layout(const std::string& named);

} // namespace oa::app::package_install::oakeys
