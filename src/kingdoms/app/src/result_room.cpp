// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The return to Play the Machine keeps the seats and selected map.
#include "result_room.hpp"

#include "menu_controls.hpp"
#include "oa/formats/ota.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {
namespace {

using formats::gui::Kind;
using formats::gui::Widget;

using ui::screens_endgame::name_of;

/// Keep each face's own text alignment while changing its label.
void label(Widget& widget, const std::string& text) {
    const auto faces = static_cast<std::size_t>(std::max(1, widget.state_count));
    if (widget.texts.size() < faces)
        widget.texts.resize(faces);
    for (auto& caption : widget.texts) {
        caption.text.text = text;
        caption.text.length = static_cast<int32_t>(text.size());
    }
}

/// Populate the named controls in a seat's group. Other groups, including the
/// option rows also named 0, do not contain a PlayerName button.
void seat_row(
    Widget& group,
    const KingdomsGame& game,
    const ui::screens_endgame::ResultHooks& hooks,
    KingdomsWindow& window,
    const ui::gui::ToolkitAccess& access
) {
    const auto& id = group.name.text;
    if (id.size() != 1 || id.front() < '0' || id.front() > '9' ||
        std::none_of(group.children.begin(), group.children.end(), [](const Widget& child) {
            return same_name(child.name.text, "PlayerName");
        }))
        return;
    const auto& player = game.players[id.front() - '0'];
    window.enabled = static_cast<uint8_t>(player.occupied != 0);
    if (!player.occupied)
        return;
    if (!hooks.player_info)
        throw std::runtime_error("Missing player information for the battle room.");
    auto info = hooks.player_info(hooks.context, player.player_info);
    if (info.side >= game.side_count || info.side >= std::size(game.sides))
        throw std::runtime_error("Missing side for a player in the battle room.");
    const auto& side = game.sides[info.side];
    int32_t slot = 0;
    for (auto& control : group.children) {
        auto& record = *access.child_at(&window, slot++);
        record.enabled = 1;
        const std::string_view control_name = control.name.text;
        if (same_name(control_name, "PlayerName")) {
            label(control, name_of(player.name));
        } else if (same_name(control_name, "PlayerSide")) {
            label(control, name_of(side.name));
        } else if (same_name(control_name, "PlayerColor") || control.kind == Kind::check_box) {
            formats::gui::Frame colour;
            colour.gaf.text = "teamlogos.gaf";
            colour.sequence.text = name_of(side.nameprefix) + "team";
            colour.frame = info.colour + 2;
            control.frames = {colour};
            record.state_index = 0;
        } else if (same_name(control_name, "PlayerTeam")) {
            record.state_index =
                ui::multiplayer::team_stage_base + sim::core::phases::info_alliance_mark(info).mark;
        }
    }
}

} // namespace

ResultRoom::ResultRoom(
    const AssetStore& mounted, std::string name, std::vector<std::string>& output
)
    : map(std::move(name)), files(mounted), reports(output) {
}

void ResultRoom::fill(
    netgame::lobby::BattleRoomMenu& menu,
    Widget& root,
    const KingdomsGame& game,
    const KingdomsMatchSettings& rules,
    const ui::screens_endgame::ResultHooks& hooks,
    MenuInput& input
) {
    menu.selected_player = game.local_seat;
    settings = rules;
    panel = root;
    const auto desktop = input.desktop_records();
    const ui::gui::ToolkitAccess access(desktop.store, desktop.hooks, desktop.desktop);
    std::string description;
    if (const auto file = files.read_if_present("maps/" + map + ".ota")) {
        const auto parsed = formats::ota::parse(
            {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()}
        );
        if (parsed.ok()) {
            description =
                ui::language::wording(nullptr, parsed.metadata->mission_description.c_str());
        }
    }
    int32_t slot = 0;
    for (auto& child : panel.children) {
        auto& window = *access.child_at(&menu.panel.window, slot++);
        if (child.kind == Kind::group_box)
            seat_row(child, game, hooks, window, access);
        else if (same_name(child.name.text, "MapDescription"))
            label(child, description);
    }
    // Bind the settings that have a face on the single-player screen.
    constexpr const char* names[] = {
        "MonarchDeath",
        "StartLocations",
        "Mapping",
        "LineOfSight",
        "CheatCodes",
        nullptr,
        nullptr,
        nullptr,
        "SlowGame",
        "CrusadesBalance",
        nullptr,
        "NumberOfUnits"
    };
    auto bind = [&](auto& self, const Widget& parent, KingdomsWindow& window) -> void {
        int32_t index = 0;
        for (const auto& child : parent.children) {
            auto& control = *access.child_at(&window, index++);
            for (size_t i = 0; i < std::size(names); ++i)
                if (names[i] && same_name(child.name.text, names[i]))
                    menu.options.picture[i] = access.reference(&control);
            self(self, child, control);
        }
    };
    bind(bind, panel, menu.panel.window);
    ui::frontend::MatchOptionHooks options{};
    options.store.context = desktop.store.context;
    options.store.bytes = desktop.store.bytes;
    options.context = &input;
    options.set_caption = [](void* c, KingdomsWindow& w, const char* text, int32_t style) {
        const auto records = static_cast<MenuInput*>(c)->desktop_records();
        ui::gui::ToolkitAccess(records.store, records.hooks, records.desktop)
            .static_set_caption(&w, text, style);
    };
    options.set_state = [](void*, KingdomsWindow& w, int32_t face) { w.state_index = face; };
    options.cheat_picture = [](void*, const KingdomsMatchSettings* settings, const int32_t*) {
        return settings->allow_cheating;
    };
    const auto& info = hooks.player_info(hooks.context, game.players[game.local_seat].player_info);
    ui::frontend::ui_apply_match_option_widgets(
        menu.options, 0, 1, rules, info, nullptr, 0, options
    );
    access.desktop_focus(&menu.panel.window);
    input.update(panel, {});
    // Setup owns the new desktop. Copy the visible faces before the old one goes away.
    for (auto& control : panel.children) {
        const std::string_view control_name = control.name.text;
        if (same_name(control_name, "PlayerName") || same_name(control_name, "PlayerSide") ||
            same_name(control_name, "PlayerTeam"))
            control.kind = Kind::static_widget;
        else if (same_name(control_name, "PlayerColor"))
            control.kind = Kind::window;
    }
    reports.emplace_back("Opened the skirmish room.");
}

void ResultRoom::show_choices(
    Widget& shown,
    const std::string& selected,
    const SkirmishSides& seats,
    const data::defs_sides::SideTable& sides
) {
    auto side_for = [&](const std::string& name) {
        for (int32_t i = 0; i < sides.count; ++i)
            if (same_name(sides.sides[i].name, name))
                return i;
        throw std::runtime_error("Unknown skirmish side " + name + ".");
    };
    settings.side = side_for(seats.player);
    settings.enemy_side = side_for(seats.computer);
    int names = 0;
    int colours = 0;
    for (auto& control : shown.children) {
        const std::string_view control_name = control.name.text;
        if (same_name(control_name, "PlayerSide"))
            label(control, names++ == 0 ? seats.player : seats.computer);
        else if (same_name(control_name, "PlayerColor") && !control.frames.empty()) {
            const auto& side = sides.sides[colours++ == 0 ? settings.side : settings.enemy_side];
            control.frames.front().sequence.text = name_of(side.nameprefix) + "team";
        } else if (same_name(control_name, "MapDescription") && !same_name(selected, map))
            label(control, selected);
    }
}

} // namespace oa::kingdoms::app
