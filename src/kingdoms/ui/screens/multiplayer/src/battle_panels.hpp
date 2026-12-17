// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"

namespace oa::kingdoms::ui::screens_multiplayer {

/// Keeps the installed F2 and Game Information controls attached to the
/// desktop records used by the battle menus throughout their lifetime.
class BattlePanels {
    struct Data;
    std::unique_ptr<Data> data_;

  public:

    ingame_menus::Menus& menus;
    /// Binds the installed menus to the match and the current language.
    BattlePanels(AssetStore&, Session&, KingdomsGame&, const data::languages::TranslationTable&);
    /// Closes the remaining panels and releases their hold on the match.
    ~BattlePanels();

    /// Checks a screen before handing its stream to the menu loader.
    bool prepare(std::string_view name);
    /// Transfers the loaded F2 controls with the seat's permissions.
    formats::gui::Widget take_pause(oa_ref32 ref);
    /// Opens the parent and its initial page.
    bool information(formats::gui::Widget& parent);
    /// Transfers the embedded page, positioned on the parent's guide.
    formats::gui::Widget page();
    /// Changes the visible tab, or dismisses the information dialog.
    Action click(formats::gui::Widget& parent, const std::string& name);
    /// Releases the information page and restores the match.
    void close_info();
};

} // namespace oa::kingdoms::ui::screens_multiplayer
