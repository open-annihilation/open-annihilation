// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Definition files opened from the mounted game files.
#pragma once

#include "oa/kingdoms/data/tdf/reader.hpp"

#include <span>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::tdf::reader {

/// The mounted files a definition is opened from, and how the last open went.
struct AssetSource {
    /// Mounted game files. Must be set before a file is opened.
    const AssetStore* store{};
    /// True when the last file opened was there but could not be read whole.
    /// An absent or empty file leaves it false.
    bool failed{};
};

/// Binds the archived open, size, seek, read, flag and close to mounted files.
///
/// The context of the hooks is `source`. `describe` is left for the caller,
/// which also decides what a file that does not parse means. `open_loose` is
/// left unset. A file the store cannot open counts as absent and one it cannot
/// read whole is never described; both set `source.failed`.
///
/// @param source mounted files; must outlive the hooks
/// @return the hooks, without `describe` and `open_loose`
[[nodiscard]] OpenPathHooks asset_open_hooks(AssetSource& source) noexcept;

/// Answers that no variant directory is active.
///
/// @return null
[[nodiscard]] const char* base_variant(void* context) noexcept;

/// Writes the path of a definition in its base directory.
///
/// @param context not used
/// @param variant active variant; its directory is never chosen
/// @param[out] path room for the terminated path
/// @param directory base directory
/// @param stem file name without its extension
/// @param extension extension without the dot
void write_base_path(
    void* context,
    const char* variant,
    std::span<char> path,
    const char* directory,
    const char* stem,
    const char* extension
) noexcept;

} // namespace oa::kingdoms::data::tdf::reader
