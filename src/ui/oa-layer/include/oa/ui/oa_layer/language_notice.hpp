// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A missing language pack over the main menu, in the language the player
// asked for and in English. The game supplies its offers and installs a
// download. The layer follows the queue and records Use English.
#pragma once

#include "oa/app/content/language_cards.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/oa_layer.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace oa::ui::oa_layer {

/// The language the notice is about, and which of the two cases it is.
struct MissingLanguage {
    std::string tag;    ///< the language's tag
    bool system_case{}; ///< the operating system asked, not the setting
};

/// Returns the language wanted but not installed.
///
/// @param values the stored preferences, including previous dismissals
/// @param choice the setting in effect
/// @param catalogues offers this game keeps outside the language registry, if any
/// @return the pack to offer, or nothing when no notice is needed
[[nodiscard]] std::optional<MissingLanguage> missing_language(
    const oa::platform::preferences::Values& values,
    std::string_view choice,
    const oa::app::content::Snapshot* catalogues = nullptr
);

/// What the game supplies to its notice.
struct LanguageNoticeHost {
    /// Returns the registered offer. Unset for a game that reads offers
    /// from its catalogues and uses only its own game fonts.
    std::function<oa::app::content::OfferedLanguage()> offer{};
    /// Returns the current catalogues; null while none is open.
    std::function<std::shared_ptr<const oa::app::content::Snapshot>()> catalogues{};
    /// Returns the downloads; empty when no queue has started.
    std::function<std::vector<oa::app::content::DownloadView>()> queue{};
    /// Tells whether the title can be drawn in the language's own letters.
    std::function<bool(std::string_view)> draws{};
    /// Starts the download; false when it could not be queued.
    std::function<bool(const oa::app::content::OfferedLanguage&)> download{};
    /// Rescans after installation. Unset when the game follows installations itself.
    std::function<void(uint64_t item)> installed{};
    /// Changes the game's language to English.
    std::function<void()> use_english{};
    /// Keeps a controller dismissal for the run.
    std::function<void()> dismiss{};
};

/// Finds the notice showing or waiting.
///
/// @param layer the layer, null before it opens
/// @return the notice, null when none
[[nodiscard]] LayerScreen* language_notice_screen(OaLayer* layer);

/// Shows the notice when the menu is free.
///
/// @param layer the layer to show it on
/// @param main_menu the game's id of its main menu
/// @param wanted the missing language
/// @param host the game's offers and actions
void show_language_notice(
    OaLayer& layer, GameScreen main_menu, MissingLanguage wanted, LanguageNoticeHost host
);

} // namespace oa::ui::oa_layer
