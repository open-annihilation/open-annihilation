// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bindings a game plays with, kept between frames: the layouts a load
// chose, one kept resolution, and the dispatcher that searches it. A game
// states what it resolves from each time it asks, and the resolver does the
// least work that gives the bindings those facts ask for.
#pragma once

#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/key_bindings/loader.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::key_bindings {

/// What the bindings are resolved from, besides the layouts a load chose.
struct ResolverFacts {
    /// A keyboard map read since the last update, or null to keep the map in
    /// use. The first update needs one.
    const KeyboardMap* keyboard{};
    Platform platform{};                              ///< which key Primary means
    std::vector<std::string> hacks_on{};              ///< the hacks that are on
    PointerScheme scheme{PointerScheme::right_click}; ///< the pointer scheme
    bool number_keys_select_groups{};                 ///< the number keys select groups
    bool pointer_keys{};                              ///< pointer keys are on
    /// The game's count of changes to its own keys. A new value resolves anew.
    uint64_t game_generation{};
    /// Reads the game's own key table and the keys of its menus. Called only
    /// when the bindings are resolved anew. Null is a game with neither.
    void (*game_keys)(void* context, Layout& table, ModData& menus){};
    /// What the game does with each action, as `ResolveInput::action_use`.
    ActionUseHook action_use{};
    void* game_context{}; ///< passed to `game_keys`, `action_use` and `game_latches`
    /// True for a hold action the game latches itself, which the dispatcher
    /// then never latches. Null is none.
    bool (*game_latches)(void* context, std::string_view action){};
    std::string shown_panel{};              ///< the match's side panel on screen, or empty
    std::vector<std::string> shown_menus{}; ///< the menu files on screen
    uint64_t now_ms{};                      ///< the clock, for keys released by new bindings
};

/// The bindings in use and what they were resolved from.
class KeyResolver {
  public:

    /// What an update did to the bindings.
    enum class Change {
        none,     ///< nothing: the facts are the ones the bindings were made from
        shown,    ///< other files are on screen; held keys and latches stay
        replaced, ///< new bindings; every held key was released
    };

    /// Takes the layouts a load chose. The next update resolves anew.
    ///
    /// @param loaded a load without a refusal
    void set_layouts(LoadedKeys loaded);

    /// Replaces the actions that latch and those that need a hold, for this
    /// run. The next update that changes the bindings applies them.
    ///
    /// @param toggle the actions that latch
    /// @param hold_to_confirm the actions that need a hold, as
    ///        `Resolved::hold_to_confirm` reads them
    void set_helpers(
        std::vector<std::string> toggle, std::optional<std::vector<std::string>> hold_to_confirm
    );

    /// Makes the dispatcher's bindings the ones the facts ask for.
    ///
    /// Facts equal to the last update's do nothing. A change of the files on
    /// screen alone starts again from the kept resolution. When that names
    /// the same actions in the same order, the bindings are retargeted, so a
    /// held key, a latch and a sticky modifier stay. Anything else resolves
    /// anew, with the game's table as `ResolveInput::game`, and replaces the
    /// bindings: every held key is released first, and the latches are the
    /// loaded layouts' without those the game latches itself.
    ///
    /// @param facts what to resolve from
    /// @return what changed
    Change update(const ResolverFacts& facts);

    /// Feeds one event to the dispatcher under the contexts open now.
    ///
    /// @param event the event
    /// @param contexts what is open in the game now
    /// @return what the dispatcher made of it
    [[nodiscard]] Fed feed(const InputEvent& event, const Contexts& contexts);

    /// Moves the dispatcher's clock under the contexts open now.
    ///
    /// @param now_ms the clock
    /// @param contexts what is open in the game now
    /// @return the events time alone started
    [[nodiscard]] Fed advance(uint64_t now_ms, const Contexts& contexts);

    /// @return the dispatcher that searches the bindings
    [[nodiscard]] Dispatcher& dispatcher() noexcept;

    /// @return the dispatcher that searches the bindings
    [[nodiscard]] const Dispatcher& dispatcher() const noexcept;

    /// @return true once an update has resolved the layouts in use
    [[nodiscard]] bool ready() const noexcept;

    /// @return the base the chosen layout names
    [[nodiscard]] Base base() const noexcept;

    /// @return the chosen layout, or null for the built-in one
    [[nodiscard]] const Layout* chosen() const noexcept;

    /// @return the id of the layout in use: the chosen layout's, or `oa-default`
    [[nodiscard]] const std::string& layout_id() const noexcept;

    /// @return the player's own changes, or null
    [[nodiscard]] const Layout* own() const noexcept;

    /// @return the actions that latch
    [[nodiscard]] const std::vector<std::string>& toggle() const noexcept;

    /// @return the actions that need a hold, as `Resolved::hold_to_confirm` reads them
    [[nodiscard]] const std::optional<std::vector<std::string>>& hold_to_confirm() const noexcept;

    /// @return which key Primary meant at the last update
    [[nodiscard]] Platform platform() const noexcept;

    /// @return the hacks that were on at the last update
    [[nodiscard]] const std::vector<std::string>& hacks_on() const noexcept;

    /// @return the pointer scheme of the last update
    [[nodiscard]] PointerScheme scheme() const noexcept;

  private:

    Dispatcher dispatcher_{};
    Base base_{Base::oa_default};
    std::optional<Layout> chosen_{};
    std::string layout_id_{builtin_layout_id};
    std::optional<Layout> own_{};
    std::vector<std::string> toggle_{};
    std::optional<std::vector<std::string>> hold_to_confirm_{};
    /// What `resolve` returned last, before the files on screen and pointer
    /// keys changed it. A new page or new menus start again from it.
    Resolved kept_{};
    bool ready_{};
    Platform platform_{};
    std::vector<std::string> hacks_on_{};
    PointerScheme scheme_{PointerScheme::right_click};
    bool number_keys_{};
    bool pointer_keys_{};
    uint64_t game_generation_{};
    std::string shown_panel_{};
    std::vector<std::string> shown_menus_{};
};

} // namespace oa::ui::key_bindings
