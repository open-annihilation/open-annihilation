// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Mod account of a savegame: the mod and mod profile a game was played
// with, kept as one blob of text beside the Mutators account. A save written
// without a mod has no such account, so its bytes are unchanged, and the
// original game does not read the account.
#pragma once

#include "oa/data/save_bank/bank.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace oa::data::saves {

/// Account and blob names of the Mod account.
namespace mod_key {
/// The account a save uses for the mod.
inline constexpr std::string_view account = "Mod";
/// The blob that holds the mod's lines.
inline constexpr std::string_view mod = "Mod";
} // namespace mod_key

/// Most bytes the Mod blob may hold.
inline constexpr std::size_t save_mod_most_bytes = 1024;

/// The mod a save was played with.
struct SavedMod {
    std::string id{};      ///< the mod's id, from its profile; empty when it has none
    std::string name{};    ///< the mod's name, as the player saw it
    std::string version{}; ///< the mod's version; may be empty
    /// The profile's sim hash, 64 lower-case hexadecimal digits; empty when
    /// the mod has no profile.
    std::string profile{};
    /// Compares two mods.
    friend bool operator==(const SavedMod&, const SavedMod&) = default;
};

/// Writes the Mod account: lines `id`, `name`, `version` and `profile`,
/// each `key=value`. A value holding a line break is refused, and so is a
/// mod with neither an id nor a name.
///
/// @param[in,out] bank the save being written; the account is left open
/// @param mod the mod
/// @return false when the mod is refused or the blob cannot be written
bool save_write_mod(save_bank::Bank* bank, const SavedMod& mod);

/// Reads the Mod account.
///
/// A save with no such account, or a blob that is empty, over the limit or
/// names neither an id nor a name, reads as none. An unknown line is skipped.
///
/// @param[in,out] bank a save read whole; the account is left open when present
/// @return the mod, or nullopt when the save has none
[[nodiscard]] std::optional<SavedMod> save_read_mod(save_bank::Bank* bank);

} // namespace oa::data::saves
