// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Digests of the files a Kingdoms match plays beyond its unit and weapon
// values: the unit scripts, the models, the feature definitions and the
// menu screens. Two machines compare one digest per kind before a match,
// so a machine whose files of one kind differ is named by that kind.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::content_digest {

/// How many kinds of file this module digests.
inline constexpr std::size_t kind_count = 4;

/// Which kind of file one digest covers, in the order `Digests` holds them.
enum class Kind : std::size_t {
    scripts = 0,  ///< scripts/*.cob, the unit scripts
    models = 1,   ///< objects3d/*.3do, the unit and feature models
    features = 2, ///< features/**/*.tdf, the feature definitions
    menus = 3,    ///< guis/*.gui, the menu screens
};

/// One SHA-256 per kind, in `Kind` order.
struct Digests {
    std::array<std::array<uint8_t, 32>, kind_count> kinds{};
};

/// The words a room names one kind with, such as "scripts" for `Kind::scripts`.
///
/// @param kind the kind's index, below `kind_count`
/// @return the kind's name, or an empty view for any other index
[[nodiscard]] std::string_view kind_name(std::size_t kind);

/// Digests every file of the four kinds the mounted store provides.
///
/// Each kind's digest covers the effective files of that kind in name
/// order, each file's name followed by its bytes as the store reads it, so
/// a loose file or a layer file that replaces an installed one, a file a
/// machine has and the other lacks, and any byte changed in a file all
/// change that kind's digest and no other kind's.
///
/// @param store the mounted game files, with any mod and mutator layers applied
/// @param played tells whether a battle plays the file with this folded, '/'-separated name.
///     The others are left out. Null keeps every file.
/// @return the digest of each kind
[[nodiscard]] Digests content_digests(
    const AssetStore& store, const std::function<bool(const std::string&)>& played = {}
);

} // namespace oa::kingdoms::data::content_digest
