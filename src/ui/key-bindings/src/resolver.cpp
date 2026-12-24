// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Keeps one resolution and the dispatcher that searches it, and resolves
// anew only when what it was made from changes (resolver.hpp).

#include "oa/ui/key_bindings/resolver.hpp"

#include <cstddef>
#include <utility>

namespace oa::ui::key_bindings {
namespace {

/// Whether two resolutions list the same action ids in the same order.
///
/// @param before the bindings in use
/// @param after the bindings just made
/// @return true when every id matches
bool same_action_ids(const Resolved& before, const Resolved& after) {
    if (before.actions.size() != after.actions.size())
        return false;
    for (std::size_t action_index = 0; action_index < before.actions.size(); ++action_index) {
        if (before.actions[action_index].id != after.actions[action_index].id)
            return false;
    }
    return true;
}

} // namespace

void KeyResolver::set_layouts(LoadedKeys loaded) {
    base_ = loaded.base;
    chosen_ = std::move(loaded.chosen);
    layout_id_ = std::move(loaded.base_id);
    own_ = std::move(loaded.own);
    toggle_ = std::move(loaded.toggle);
    hold_to_confirm_ = std::move(loaded.hold_to_confirm);
    ready_ = false;
}

void KeyResolver::set_helpers(
    std::vector<std::string> toggle, std::optional<std::vector<std::string>> hold_to_confirm
) {
    toggle_ = std::move(toggle);
    hold_to_confirm_ = std::move(hold_to_confirm);
}

KeyResolver::Change KeyResolver::update(const ResolverFacts& facts) {
    const bool map_changed = facts.keyboard != nullptr;
    const bool same_platform = platform_.primary_is_meta == facts.platform.primary_is_meta &&
                               platform_.modifier_symbols == facts.platform.modifier_symbols;
    const bool same = ready_ && !map_changed && same_platform && hacks_on_ == facts.hacks_on &&
                      scheme_ == facts.scheme && number_keys_ == facts.number_keys_select_groups &&
                      pointer_keys_ == facts.pointer_keys &&
                      game_generation_ == facts.game_generation;
    if (same && shown_panel_ == facts.shown_panel && shown_menus_ == facts.shown_menus)
        return Change::none;

    // A new page or new menus change nothing resolution reads, so they start
    // again from the kept resolution: with a mod's thousands of GUI keys,
    // resolving anew would stall the frame at every selection.
    if (!same) {
        Layout table;
        ModData menus;
        if (facts.game_keys != nullptr)
            facts.game_keys(facts.game_context, table, menus);
        ResolveInput input;
        input.base = base_;
        input.game = &table;
        input.chosen = chosen_ ? &*chosen_ : nullptr;
        input.mod = &menus;
        input.own = own_ ? &*own_ : nullptr;
        input.keyboard = map_changed ? facts.keyboard : &dispatcher_.keyboard();
        input.platform = facts.platform;
        input.hacks_on = facts.hacks_on;
        input.scheme = facts.scheme;
        input.number_keys_select_groups = facts.number_keys_select_groups;
        input.action_use = facts.action_use;
        input.action_context = facts.game_context;
        // resolve copies what it keeps: the bindings do not point into the
        // table or the menus' keys.
        kept_ = resolve(input);
    }
    ShownGuis shown;
    shown.panel = facts.shown_panel;
    shown.menus = facts.shown_menus;
    Resolved resolved = bindings_for_screen(kept_, shown, facts.pointer_keys);
    resolved.hold_to_confirm = hold_to_confirm_;
    // Other files on screen keep the same action ids, so a held page key and
    // a latch stay. Anything else replaces the bindings.
    const bool keep_held = same && same_action_ids(dispatcher_.bindings(), resolved);
    if (keep_held) {
        dispatcher_.retarget(std::move(resolved));
    } else {
        // The keys held under the old bindings are released into them.
        (void)dispatcher_.release_all(facts.now_ms);
        if (map_changed)
            dispatcher_.set_keyboard(*facts.keyboard);
        dispatcher_.set_platform(facts.platform);
        dispatcher_.set_bindings(std::move(resolved));
        std::vector<std::string> latching;
        for (const std::string& id : toggle_) {
            if (facts.game_latches == nullptr || !facts.game_latches(facts.game_context, id))
                latching.push_back(id);
        }
        dispatcher_.set_toggle(std::move(latching));
    }
    platform_ = facts.platform;
    hacks_on_ = facts.hacks_on;
    scheme_ = facts.scheme;
    number_keys_ = facts.number_keys_select_groups;
    pointer_keys_ = facts.pointer_keys;
    game_generation_ = facts.game_generation;
    shown_panel_ = facts.shown_panel;
    shown_menus_ = facts.shown_menus;
    ready_ = true;
    return keep_held ? Change::shown : Change::replaced;
}

Fed KeyResolver::feed(const InputEvent& event, const Contexts& contexts) {
    dispatcher_.set_contexts(contexts);
    return dispatcher_.feed(event);
}

Fed KeyResolver::advance(uint64_t now_ms, const Contexts& contexts) {
    dispatcher_.set_contexts(contexts);
    return dispatcher_.advance(now_ms);
}

Dispatcher& KeyResolver::dispatcher() noexcept {
    return dispatcher_;
}

const Dispatcher& KeyResolver::dispatcher() const noexcept {
    return dispatcher_;
}

bool KeyResolver::ready() const noexcept {
    return ready_;
}

Base KeyResolver::base() const noexcept {
    return base_;
}

const Layout* KeyResolver::chosen() const noexcept {
    return chosen_ ? &*chosen_ : nullptr;
}

const std::string& KeyResolver::layout_id() const noexcept {
    return layout_id_;
}

const Layout* KeyResolver::own() const noexcept {
    return own_ ? &*own_ : nullptr;
}

const std::vector<std::string>& KeyResolver::toggle() const noexcept {
    return toggle_;
}

const std::optional<std::vector<std::string>>& KeyResolver::hold_to_confirm() const noexcept {
    return hold_to_confirm_;
}

Platform KeyResolver::platform() const noexcept {
    return platform_;
}

const std::vector<std::string>& KeyResolver::hacks_on() const noexcept {
    return hacks_on_;
}

PointerScheme KeyResolver::scheme() const noexcept {
    return scheme_;
}

} // namespace oa::ui::key_bindings
