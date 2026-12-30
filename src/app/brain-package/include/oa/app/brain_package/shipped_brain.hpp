// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain that travels beside the game: each game's own computer player,
// written in Lua. It plays a seat that asked for its id when the installed
// copy's files are not this build's.
#pragma once

#include "oa/app/brain_package.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app {

/// One game's shipped brain. The views last as long as the program.
struct ShippedBrain {
    /// The brain's id, such as `classic`. Its archive is `brains/ID.oabrain`.
    std::string_view id{};
    /// The brain's name in a sentence, such as `Classic`.
    std::string_view name{};
    /// The sentence when the archive cannot be read.
    std::string_view unreadable{};
    /// Whether a package's files are this build's. The id, the name and the
    /// folder are not consulted.
    bool (*is_this_builds)(const InstalledBrain& installed){};
};

/// The package a match seats for an installed brain.
struct SeatPackage {
    /// The package the seat plays.
    InstalledBrain brain;
    /// True when `brain` is the one that travels with the game, in place of
    /// an installed copy whose files differ.
    bool swapped{};
    /// Set when the installed copy's files differ and the shipped archive
    /// could not replace them. `brain` is then that copy. One sentence names
    /// the archive path and which case it is: missing, unreadable with the
    /// reader's reason, or not this build's. It also says the installed copy
    /// plays this seat.
    std::string archive_note;
};

/// The archive of a shipped brain, beside this program.
///
/// Empty when the program's folder cannot be named. On macOS that folder is
/// the bundle's Resources folder.
///
/// @param id the brain's id
/// @return the archive's path
[[nodiscard]] std::filesystem::path shipped_brain_archive(std::string_view id);

/// Reads a shipped brain from its archive.
///
/// @param shipped the game's shipped brain
/// @param archive the archive that travels with the game
/// @param[out] error a sentence when nothing is returned
/// @return the brain, or nothing when the archive cannot be read
[[nodiscard]] std::optional<InstalledBrain> read_shipped_brain(
    const ShippedBrain& shipped, const std::filesystem::path& archive, std::string& error
);

/// Puts the shipped brain in place of an installed copy whose files differ.
///
/// A folder the player named, a brain with another id, and a copy whose
/// files already match this build are returned unchanged.
///
/// @param installed the brain read from the player's folder
/// @param named_by_folder true when the seat was a folder path
/// @param shipped the game's shipped brain
/// @param archive the archive that travels with the game
/// @return the package the seat plays, and whether it was substituted
[[nodiscard]] SeatPackage package_for_seat(
    InstalledBrain installed,
    bool named_by_folder,
    const ShippedBrain& shipped,
    const std::filesystem::path& archive
);

/// Says, on standard error, that a seat plays the game's own copy, or why
/// that archive could not be used. A seat that needed neither prints nothing.
///
/// @param player the player index, as the seat log numbers it
/// @param shipped the game's shipped brain
/// @param swapped true when the shipped copy plays
/// @param archive_note why the archive could not be used; empty when it was
///     not needed or the swap succeeded
void log_shipped_brain(
    uint8_t player, const ShippedBrain& shipped, bool swapped, std::string_view archive_note
);

} // namespace oa::app
