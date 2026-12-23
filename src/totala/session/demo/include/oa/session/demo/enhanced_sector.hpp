// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The Enhanced Mode sector of a recording, read once for playback and for
// the build list. A recording without the sector plays the original mode.

#include "oa/data/enhanced_mode.hpp"
#include "oa/formats/tad.hpp"

#include <string>

namespace oa::session::demo {

/// How far a recording's Enhanced Mode sector could be read.
enum class EnhancedSectorStatus : uint8_t {
    absent,           ///< the recording has no Enhanced Mode sector
    unreadable,       ///< the sector is present and its bytes do not decode
    unknown_features, ///< the sector decodes and names a feature this build refuses
    read,             ///< the revision and the features are known
};

/// The Enhanced Mode sector of one recording.
struct EnhancedSector {
    EnhancedSectorStatus status{EnhancedSectorStatus::absent};
    /// The revision and features, when `status` is read.
    data::enhanced_mode::Choice choice{};
    /// `major.minor.patch` when the sector stored a version; empty otherwise.
    std::string version{};
};

/// Reads the Enhanced Mode sector.
///
/// A recording without the sector is the original mode. A sector whose bytes
/// do not decode, and one whose feature bits this build refuses, are told
/// apart so each caller can use its own sentence.
///
/// @param demo the recording, its sectors read
/// @return the sector, or absent when the recording has none
[[nodiscard]] EnhancedSector enhanced_sector(const formats::tad::Demo& demo);

} // namespace oa::session::demo
