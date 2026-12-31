// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_skirmish/room_controls.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
#include <array>
#include <iterator>

namespace oa::kingdoms::ui::screens_skirmish {
namespace {

using formats::gui::Kind;
using formats::gui::Widget;
using gui::panel::find_deep;
namespace face = gui::toolkit_ops::face;

/// The settings a room shows, in the order the options' painter numbers them.
enum Rule : std::size_t {
    monarch,
    starts,
    mapping,
    sight,
    power,
    watching,
    status,
    script,
    slow,
    balance,
    limit,
    amount,
    rule_count
};

constexpr std::array<std::string_view, rule_count> rule_names{
    "MonarchDeath",
    "StartLocations",
    "Mapping",
    "LineOfSight",
    "CheatCodes",
    "Watching",
    "GameStatus",
    "MapScript",
    "SlowGame",
    "CrusadesBalance",
    "MaxUnits",
    "NumberOfUnits"
};

/// The most units a player has when Slow Game is not ticked.
constexpr int32_t regular_limit = 200;

/// Writes a caption on each face the file gives one, keeping its place there.
void caption_faces(Widget& w, std::string_view text) {
    for (auto& line : w.texts)
        line.text = {static_cast<int32_t>(text.size()), std::string(text)};
}

Rule rule_of(std::string_view name) {
    const auto at = std::ranges::find_if(rule_names, [&](std::string_view rule) {
        return base::text::iequals(rule, name);
    });
    return static_cast<Rule>(at - rule_names.begin());
}

} // namespace

Widget* seat_row(Widget& root, std::size_t seat) {
    for (auto& group : root.children)
        if (group.kind == Kind::group_box && group.name.text == std::to_string(seat) &&
            find_deep(group, "PlayerName"))
            return &group;
    return nullptr;
}

void show_seat(Widget& row, const SeatRow& seat) {
    if (auto* name = find_deep(row, "PlayerName")) {
        caption_faces(*name, seat.name);
        // The row is narrower than some names that a player may have.
        for (auto& line : name->texts)
            line.alignment |= text::fonts::caption_whole;
        if (!seat.help.empty())
            name->help.text = {static_cast<int32_t>(seat.help.size()), seat.help};
    }
    for (const auto* part :
         {"PlayerPing", "PlayerReady", "PlayerSide", "PlayerColor", "PlayerTeam"})
        if (auto* w = find_deep(row, part))
            w->enabled = seat.seated;
    if (!seat.seated)
        return;
    if (auto* ping = find_deep(row, "PlayerPing"))
        caption_faces(*ping, seat.ping);
    if (auto* lamp = find_deep(row, "PlayerReady"))
        lamp->state = seat.ready ? face::checked_up : face::unchecked_up;
    if (auto* side = find_deep(row, "PlayerSide"))
        caption_faces(*side, side_caption(seat.side));
    if (auto* colour = find_deep(row, "PlayerColor")) {
        colour->enabled = seat.colour && !seat.logo.empty();
        if (colour->enabled)
            gui::panel::show_logo(*colour, seat.logo, *seat.colour);
    }
    if (auto* team = find_deep(row, "PlayerTeam"))
        team->state = multiplayer::team_stage_base + std::min(seat.team, multiplayer::no_team);
}

UnitSlider show_rules(
    Widget& root,
    const KingdomsMatchSettings& rules,
    int32_t unit_ceiling,
    int32_t unit_floor,
    bool network
) {
    struct Shown {
        std::array<Widget*, rule_count> widgets{};
        std::array<KingdomsWindow, rule_count> windows{};
        UnitSlider slider{};

        static Shown& get(void* p) { return *static_cast<Shown*>(p); }

        Widget& widget(const KingdomsWindow& window) {
            return *widgets[static_cast<std::size_t>(&window - windows.data())];
        }
    } shown;

    frontend::MatchOptionRow row{};
    for (std::size_t rule = 0; rule < rule_count; ++rule) {
        auto* w = find_deep(root, rule_names[rule]);
        if (!w || rule == watching || rule == status || (rule == script && !network))
            continue;
        shown.widgets[rule] = w;
        shown.windows[rule].state_index = w->state;
        row.picture[rule] = static_cast<oa_ref32>(rule + 1);
    }
    frontend::MatchOptionHooks h{};
    h.context = h.store.context = &shown;
    h.unit_ceiling = unit_ceiling;
    h.unit_floor = unit_floor;
    h.store.bytes = [](void* p, oa_ref32 picture) {
        return reinterpret_cast<uint8_t*>(&Shown::get(p).windows[picture - 1]);
    };
    h.set_state = [](void* p, KingdomsWindow& window, int32_t state) {
        window.state_index = Shown::get(p).widget(window).state = state;
    };
    h.cheat_picture = [](void*, const KingdomsMatchSettings* settings, const int32_t*) {
        return settings->allow_cheating;
    };
    h.set_range = [](void* p, KingdomsWindow&, int32_t range) {
        Shown::get(p).slider.range = range;
    };
    h.set_position = [](void* p, KingdomsWindow&, int32_t position) {
        Shown::get(p).slider.position = position;
    };
    h.set_caption = [](void* p, KingdomsWindow& window, const char* text, int32_t alignment) {
        auto& number = Shown::get(p).widget(window);
        caption_faces(number, text);
        for (auto& line : number.texts)
            line.alignment = alignment;
    };
    frontend::ui_apply_match_option_widgets(row, 0, 1, rules, {}, nullptr, 0, h);
    return shown.slider;
}

std::optional<bool> rule_ticked(const KingdomsMatchSettings& rules, std::string_view name) {
    switch (rule_of(name)) {
    case monarch:
        return rules.monarch_death == OA_KINGDOMS_MONARCH_DEATH_OFF;
    case starts:
        return rules.random_start_locations != 0;
    case mapping:
        return rules.mapping_on == 0;
    case sight:
        return rules.los_on != 0;
    case power:
        return rules.allow_cheating != 0;
    case watching:
        return rules.option_low != 0;
    case script:
        return rules.disable_map_script == 0;
    case slow:
        return rules.option_high != 0;
    case balance:
        return rules.crusades_balance != 0;
    default:
        return {};
    }
}

bool change_rule(KingdomsMatchSettings& rules, std::string_view name, bool ticked) {
    switch (rule_of(name)) {
    case monarch:
        rules.monarch_death = ticked ? OA_KINGDOMS_MONARCH_DEATH_OFF : OA_KINGDOMS_MONARCH_DEATH_ON;
        return true;
    case starts:
        rules.random_start_locations = ticked;
        return true;
    case mapping:
        rules.mapping_on = !ticked;
        return true;
    case sight:
        rules.los_on = ticked;
        return true;
    case power:
        rules.allow_cheating = ticked;
        return true;
    case watching:
        rules.option_low = ticked;
        return true;
    case script:
        rules.disable_map_script = !ticked;
        return true;
    case slow:
        rules.option_high = ticked;
        if (!ticked)
            rules.unit_modulus = std::min(rules.unit_modulus, regular_limit);
        return true;
    case balance:
        rules.crusades_balance = ticked;
        return true;
    default:
        return false;
    }
}

std::string rules_line(const KingdomsMatchSettings& rules) {
    std::string line;
    for (const auto name : rule_names)
        if (const auto ticked = rule_ticked(rules, name))
            line += std::string(name) + (*ticked ? " 1 " : " 0 ");
    return line + "units " + std::to_string(rules.unit_modulus);
}

} // namespace oa::kingdoms::ui::screens_skirmish
