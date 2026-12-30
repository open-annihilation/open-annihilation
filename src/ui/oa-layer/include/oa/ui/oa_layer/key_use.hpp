// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// USE on a key layout in the Library, for every game: what the question's
// answer writes, the notice that says where the layout is now used, and the
// Undo on that notice. A game gives its part through KeyEditorHost.
#pragma once

#include "oa/ui/engine_settings.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::oa_layer {

/// What USE changed, so that Undo can put it back.
struct KeyUseUndo {
    /// The shared layout preference before USE; none when it was not set.
    std::optional<std::string> layout_before{};
    /// The played mod's layout preference before USE; none when it was not set.
    std::optional<std::string> mod_layout_before{};
    std::string mod_id{}; ///< the mod being played at USE; empty when none was
    /// The settings before USE, which the helpers left on change.
    oa::ui::engine_settings::EngineSettings settings_before{};
    bool settings_changed{}; ///< USE wrote the settings
    /// The layout whose own folder USE created; empty when it created none.
    /// Only that folder is ever removed; a folder that was there before stays.
    std::string created_own{};
    std::vector<std::string> toggle_before{}; ///< this run's latched actions before USE
    /// This run's hold-to-confirm actions before USE; none means every confirmable one.
    std::optional<std::vector<std::string>> hold_before{};
    bool applied{}; ///< USE changed something Undo can put back
};

/// Applies USE from the Library's question: copies own changes when Keep is
/// marked and the new layout has none, puts the helpers left on in the
/// settings, writes the layout preference, and loads that layout. The
/// interface mode is left as it is.
///
/// @param host the game
/// @param used what USE applies
/// @param question the question, still open, including helpers left off
/// @param played_mod_id the mod being played; empty when none is
/// @return what it changed, for undo_key_use
[[nodiscard]] KeyUseUndo apply_key_use(
    const KeyEditorHost& host,
    const oa::ui::library::KeyUseResult& used,
    const oa::ui::library::KeyUse& question,
    std::string_view played_mod_id
);

/// Undoes USE: the layout preferences and the helpers' settings return to
/// what they were, an own folder USE created is removed, the layout in use is
/// loaded again and this run's latch and hold lists return. The player's own
/// changes in any folder USE did not create are never touched.
///
/// @param host the game
/// @param undo what apply_key_use returned
void undo_key_use(const KeyEditorHost& host, const KeyUseUndo& undo);

/// The place of Undo among the notice's buttons.
inline constexpr int32_t key_use_undo_button = 1;

/// Returns the notice that says where a layout is now used, with OK and Undo.
///
/// @param library the Library, its question still open
/// @param used what USE applied
/// @return the notice
[[nodiscard]] oa::ui::kit::Question
key_use_notice(const oa::ui::library::Library& library, const oa::ui::library::KeyUseResult& used);

} // namespace oa::ui::oa_layer
