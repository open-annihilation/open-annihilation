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

  private:

    struct State;
    std::shared_ptr<State> state;
};

#if defined(__linux__)
/// Advertises a room until the guest completes its visit and checks admission.
void with_host(const std::string& address, const std::function<void()>& visit);
#endif

} // namespace oa::kingdoms::app::fixture
