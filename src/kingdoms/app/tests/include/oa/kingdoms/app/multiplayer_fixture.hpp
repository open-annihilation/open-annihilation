// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include <functional>
#include <memory>
#include <string>

namespace oa::kingdoms::app::fixture {

/// Loads the installed menu faces for a room outside the menu loop.
void bind_chat_font(ui::screens_multiplayer::Session& session, AssetStore& assets);

/// Measures text and counts pictures for the War Room's lists as the menu does.
void bind_measures(ui::screens_multiplayer::Session& session, AssetStore& assets);

/// Finds words of a panel that a player cannot read in full.
///
/// Each label is drawn as the menu draws it, and once more with room to spare.
/// A label that loses part of a line, or a whole line, draws less the first
/// time. A tick's own words are not drawn, so a label must repeat them.
class CutWords {
  public:

    /// @param assets the installed game files
    explicit CutWords(AssetStore& assets);

    /// @param panel the panel as it is shown
    /// @return the control and the words that are cut or missing; empty when all can be read
    [[nodiscard]] std::string find(const formats::gui::Widget& panel);

    /// Looks for cut words in a battle room, whose rows hold words on buttons too.
    ///
    /// @param room the room's panel as it is shown
    /// @return the control and the words that are cut or missing; empty when all can be read
    [[nodiscard]] std::string find_cell(formats::gui::Widget room);

    /// Finds words of a battle room that stand over other words or over a lamp, a slider or
    /// a picture button.
    ///
    /// @param room the room's panel as it is shown
    /// @return the two controls and the words; empty when none meet
    [[nodiscard]] std::string find_covered(const formats::gui::Widget& room);

  private:

    struct State;
    std::shared_ptr<State> state;
};

#if defined(__linux__)
/// Advertises a room until the guest completes its visit and checks admission.
void with_host(const std::string& address, const std::function<void()>& visit);
#endif

} // namespace oa::kingdoms::app::fixture
