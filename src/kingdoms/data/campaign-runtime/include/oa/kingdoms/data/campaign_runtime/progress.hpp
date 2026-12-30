// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Iron Plague availability.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <span>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::campaign_runtime::progress {

#pragma pack(push, 1)

struct ExpansionCache {
    uint8_t checked{};
    uint8_t available{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(ExpansionCache, 2);
OA_ASSERT_OFFSET(ExpansionCache, checked, 0);
OA_ASSERT_OFFSET(ExpansionCache, available, 1);

/// File and option services for the expansion check. Each is required when reached.
struct ExpansionHooks {
    void* context{};
    /// Returns the switch byte that hides the expansion. Null ends the program.
    uint8_t (*pretend_no_expansion)(void*){};
    /// Writes the terminated path for a variant (null for the base directory),
    /// directory, stem and extension. The result is read from out. Null ends the program.
    void (*build_path)(
        void*,
        const char* variant,
        std::span<char> out,
        const char* directory,
        const char* stem,
        const char* extension
    ){};
    /// Opens for binary reading, skipping loose files when keyed. Returns a full
    /// file slot or zero on failure. Null ends the program.
    oa_ref32 (*open)(void*, const char* path){};
    /// Releases the open slot under the file lock. Null ends the program.
    void (*close)(void*, oa_ref32 file){};
};

/// Checks that both Iron Plague campaign files open, unless expansions are hidden.
///
/// @param[in,out] cache per-installation check and result bytes
/// @param hooks option and file services for the first check
/// @return the remembered byte, set to one on success and zero on failure
[[nodiscard]] uint8_t campaign_has_iron_plague(ExpansionCache& cache, const ExpansionHooks& hooks);

/// Checks the campaign files mounted for the active installation.
/// @param store mounted files
/// @param[in,out] cache shared by visits to the same installation
/// @param suppressed whether to hide expansion content for this run
/// @return true if both books are available and enabled
[[nodiscard]] bool
iron_plague_installed(const AssetStore& store, ExpansionCache& cache, bool suppressed);

} // namespace oa::kingdoms::data::campaign_runtime::progress
