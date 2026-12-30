// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player's keys as Open Annihilation's screens over Kingdoms read them:
// the installed key table under the player's layout, in the menus as well as
// in a battle, for the key editor, the settings and the screens' own keys.
#pragma once

#include "match_keys.hpp"

#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/resolver.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace oa::kingdoms::app {

struct MenuEvent;
struct Runtime;

/// The bindings of a run's OA screens. A battle keeps bindings of its own
/// (BattleKeys), made from the same table and the same layouts.
class ScreenKeys {
  public:

    /// @param runtime the run, which outlives this
    explicit ScreenKeys(Runtime& runtime) : runtime_(runtime) {}

    /// Reads the player's layouts and the installed key table again.
    void reload();

    /// Returns the keys, read the first time they are asked for.
    ///
    /// @return the keys
    [[nodiscard]] BattleKeys& current();

    /// Puts the player's keyboard helpers in effect without reading the layouts.
    /// A read that has not happened yet keeps the choice for when it does.
    ///
    /// @param access the helpers in effect
    void apply_access(const KeyAccess& access);

    /// Tells what a key fires, and keeps it until the next event.
    ///
    /// @param event the event; anything but a key fires nothing
    /// @param contexts what is open in the game
    void take(const MenuEvent& event, const oa::ui::key_bindings::Contexts& contexts);

    /// Moves the clock, so a held-back key, a hold and a repeating key can fire.
    ///
    /// @param now_ms the clock, in milliseconds
    /// @param contexts what is open in the game
    void advance(uint64_t now_ms, const oa::ui::key_bindings::Contexts& contexts);

    /// @return the actions the last event fired
    [[nodiscard]] std::span<const oa::ui::key_bindings::ActionEvent> events() const noexcept {
        return events_;
    }

  private:

    Runtime& runtime_;
    BattleKeys keys_{};
    std::vector<oa::ui::key_bindings::ActionEvent> events_{};
};

} // namespace oa::kingdoms::app
