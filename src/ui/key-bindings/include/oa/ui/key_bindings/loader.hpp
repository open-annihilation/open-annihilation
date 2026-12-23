// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which layouts a run plays with: the one the command line or the
// preferences name, and the player's own changes on it. The loader opens no
// file and reads no preference: the caller passes what it read.
#pragma once

#include "oa/data/key_library/library.hpp"
#include "oa/formats/oakeys/manifest.hpp"
#include "oa/ui/key_bindings/layout.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::key_bindings {

/// The id of the layout that is the registry's defaults.
inline constexpr std::string_view builtin_layout_id = "oa-default";

/// The preference that names the layout in use. A mod's own choice is this
/// key, a dot and the mod's id.
inline constexpr std::string_view layout_preference = "open-annihilation.keys.layout";

/// What the caller read for one load.
struct LoadInput {
    /// The command line asked for the built-in layout, for this run alone.
    bool reset{};
    /// The layout the command line named, as written: an installed layout's
    /// id, or the path `opened` was read from. Empty when it named none.
    std::string asked{};
    /// The manifest of the file, folder or package `asked` names, which the
    /// caller opened. Null when `asked` is an id to look up in `listing`.
    const oa::formats::oakeys::Manifest* opened{};
    /// The stored layout id (`layout_preference`). Empty, `oa-default` and
    /// `same` are the built-in layout.
    std::string preferred{};
    /// The played mod's own stored id. Empty and `same` follow `preferred`.
    std::string preferred_for_mod{};
    /// What the player's Keys folder holds. Null is an empty folder.
    const oa::data::key_library::Listing* listing{};
};

/// The layouts one load chose.
struct LoadedKeys {
    /// Why the layout the command line named cannot be used. Empty when the
    /// load chose its layouts; otherwise nothing below is set.
    std::string refusal{};
    Base base{Base::oa_default};    ///< the base the chosen layout names
    std::optional<Layout> chosen{}; ///< the chosen layout; none is the built-in one
    /// The id of the layout in use, which names the folder of the player's
    /// own changes on it.
    std::string base_id{builtin_layout_id};
    /// The player's own changes belong to this run. False for a layout the
    /// command line chose, which plays as written.
    bool own_applies{};
    std::optional<Layout> own{}; ///< the player's own changes, when they read
    /// The manifest of the player's own changes as the listing holds it.
    std::optional<oa::formats::oakeys::Manifest> own_manifest{};
    /// The own changes' folder is there and what it holds cannot be used.
    bool own_broken{};
    /// The actions that latch: the chosen layout's helper, or the own one.
    std::vector<std::string> toggle{};
    /// The actions that need a hold while Hold to confirm is on, as
    /// `Resolved::hold_to_confirm` reads them: the chosen layout's helper, or
    /// the own one.
    std::optional<std::vector<std::string>> hold_to_confirm{};
    /// What to write on the keys log, in order.
    std::vector<std::string> log{};
};

/// True when an id can be one path segment of the Keys folder.
///
/// @param id the layout id
/// @return false for an empty id, a dot segment, an own folder, or a separator
[[nodiscard]] bool safe_layout_id(std::string_view id) noexcept;

/// Turns a manifest into a layout a run can use.
///
/// @param manifest the manifest
/// @param[out] layout the layout, when every chord parsed
/// @param[in,out] log receives one line for each problem, as
///        `oakeys.yaml:<line>:<column>: <key>: <message>`
/// @return true when every chord parsed and no problem is an error
[[nodiscard]] bool usable_layout(
    const oa::formats::oakeys::Manifest& manifest, Layout& layout, std::vector<std::string>& log
);

/// Chooses the layouts a run plays with.
///
/// `reset` is the built-in layout. Otherwise the layout the command line
/// named: the opened manifest, or the installed layout of that id, and a
/// refusal when it is not installed or does not read. Otherwise the mod's
/// stored id, then the stored id; one that is not installed, or does not
/// read, is logged and the built-in layout plays.
///
/// The player's own changes apply unless the command line chose the layout.
/// They are the listed layout whose folder is `own-` and the chosen id. A
/// folder of that name the listing left out is there and cannot be read.
///
/// @param input what the caller read
/// @return the layouts, or the refusal
[[nodiscard]] LoadedKeys load_key_bindings(const LoadInput& input);

} // namespace oa::ui::key_bindings
