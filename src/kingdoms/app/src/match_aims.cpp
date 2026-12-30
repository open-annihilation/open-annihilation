// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The page a chapter's battle opens under: the chapter, its name and its aims
// over the paused battlefield, until a key is pressed.

#include "match_setup.hpp"

#include "campaign.hpp"
#include "menu_controls.hpp"

#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"

#include <ostream>
#include <string>
#include <utility>

namespace oa::kingdoms::app {

namespace {

namespace campaign = ui::screens_campaign;

/// Fills the installed page and stands it in the middle of the battlefield.
std::string place_aims(Setup& state, AssetStore& store) {
    auto& aims = *state.aims;
    auto& frame = state.software->frame;
    if (auto problem = read_panel(store, "briefing", aims.root); !problem.empty())
        return problem;
    ui::gui::panel::word_captions(aims.root, data::languages::pack_wording);

    struct Wrap {
        Setup& state;
        AssetStore& store;
    } wrap{state, store};

    const auto word = [&](const char* key) {
        return data::languages::translate(&state.battle_labels, key);
    };
    aims.placed = {frame.width(), frame.height()};
    campaign::fill_briefing(
        aims.root,
        state.game,
        aims.held,
        state.selected.header.kind,
        state.selected.mission_index,
        word("CHAPTER"),
        word(state.selected.mission_name),
        state.chapter->aims,
        aims.placed,
        [](void* context, const formats::gui::Widget& label, std::string& text) {
            auto& owner = *static_cast<Wrap*>(context);
            wrap_briefing(
                owner.store, owner.state.software->frame, owner.state.panel_pictures, label, text
            );
        },
        &wrap
    );
    return {};
}

} // namespace

namespace match_calls {

std::string open_aims(Setup& state, AssetStore& store) {
    // A chapter without a text starts at once.
    if (!state.chapter || !state.selected.briefing)
        return {};
    state.aims.emplace();
    if (auto problem = place_aims(state, store); !problem.empty())
        return problem;
    *state.report << "Aims at " << state.aims->root.x << ',' << state.aims->root.y
                  << " opened at tick " << state.game.sim_tick << ".\n";
    return {};
}

std::string draw_aims(Setup& state, AssetStore& store) {
    auto& frame = state.software->frame;
    const auto& placed = state.aims->placed;
    if (placed.width != frame.width() || placed.height != frame.height())
        if (auto problem = place_aims(state, store); !problem.empty())
            return problem;
    return draw_controls(store, state.aims->root, frame, state.panel_pictures).problem;
}

} // namespace match_calls

bool battle_aims_open(const LiveBattle& battle) {
    return battle.state->aims.has_value();
}

void take_aims_input(
    LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages
) {
    using Kind = MenuEvent::Kind;
    // The mouse closes nothing here. A finger and a pad have no key to press.
    const bool pressed = (event.kind == Kind::key && !event.repeat) ||
                         (event.kind == Kind::pad && !event.released) ||
                         (event.kind == Kind::press && event.finger);
    if (!pressed)
        return;
    auto& state = *battle.state;
    campaign::dismiss_briefing(state.game, state.aims->held);
    state.aims.reset();
    if (state.pointer_seen)
        match_calls::update_playfield_pointer(state);
    state.game.last_clock = match_calls::display_clock(state);
    messages.push_back("Aims closed at tick " + std::to_string(state.game.sim_tick) + ".");
}

} // namespace oa::kingdoms::app
