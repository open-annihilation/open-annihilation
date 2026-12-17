// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_campaign/loading.hpp"

#include "controls.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"

#include <algorithm>
#include <string_view>

namespace oa::kingdoms::ui::screens_campaign {
namespace {

using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
constexpr int32_t complete = 100;
constexpr int32_t colour_record = 3;
constexpr oa::formats::gui::Colour loading_colour{colour_record, {13, 14, 240, 75}};

/// Updates the displayed caption, retaining the font and text alignment.
void caption(Widget& widget, std::string_view text) {
    if (static_cast<std::size_t>(widget.state) >= widget.texts.size())
        return;
    auto& shown = widget.texts[static_cast<std::size_t>(widget.state)].text;
    shown.text = text;
    shown.length = static_cast<int32_t>(shown.text.size());
}

/// Binds one named control at a time. Each row update finishes before the next lookup.
struct Rows {
    Widget& root;
    const KingdomsGame& game;
    const frontend::LoadStageMarks& stages;
    const frontend::DialogHooks& session;
    Widget* current{};
    KingdomsProgress bar{};
    KingdomsStatic label{};

    /// Sets the player bar's brush and makes this row visible.
    static void colour(void* context, KingdomsWindow*, int32_t r, int32_t g, int32_t b, int32_t a) {
        auto& widget = *static_cast<Rows*>(context)->current;
        widget.colour = {colour_record, {r, g, b, a}};
        widget.enabled = 1;
    }

    /// Resolves the matching caption or progress bar, skipping absent controls.
    static KingdomsWindow* find(void* context, void*, const char* name, const char* kind) {
        auto& rows = *static_cast<Rows*>(context);
        rows.current = find_control(rows.root, name);
        if (!rows.current)
            return nullptr;
        if (kind && std::string_view(kind) == "Progress") {
            if (rows.current->kind != Kind::progress)
                return nullptr;
            rows.bar.range = rows.current->range;
            return &rows.bar.window;
        }
        return rows.current->kind == Kind::static_widget ? &rows.label : nullptr;
    }

    /// Copies a caption before its temporary text expires. Player names have fixed storage.
    static void show(void* context, KingdomsWindow*, const char* text, int32_t) {
        auto& rows = *static_cast<Rows*>(context);
        auto& widget = *rows.current;
        widget.enabled = 1;
        for (const auto& seat : rows.game.players) {
            if (text == seat.name) {
                const auto* end = std::find(text, text + sizeof seat.name - 1, '\0');
                caption(widget, {text, static_cast<std::size_t>(end - text)});
                return;
            }
        }
        caption(widget, text);
    }

    /// A value outside the inclusive range leaves the bar where it was.
    static void progress(void* context, KingdomsWindow*, int32_t value) {
        auto& rows = *static_cast<Rows*>(context);
        auto& widget = *rows.current;
        widget.range = rows.bar.range;
        if (value >= 0 && value <= widget.range)
            widget.value = value;
    }

    /// Uses the same stage weights as the battle display.
    static int32_t percent(void* context) {
        const auto& rows = *static_cast<Rows*>(context);
        const auto& s = rows.stages;
        return hud::hud_load_progress(
            rows.game, s.textures, {s.map, s.terrain, s.map_data, s.units, s.features, s.move_info}
        );
    }
};

} // namespace

void fill_loading(
    Widget& root,
    std::string_view map,
    KingdomsGame& game,
    const frontend::LoadStageMarks& stages,
    const frontend::DialogHooks& session
) {
    for (auto& widget : root.children) {
        const std::string_view name = widget.name.text;
        if (name == "LoadMap")
            caption(widget, map);
        else if (name == "MainProgress") {
            widget.range = complete;
            widget.colour = loading_colour;
        } else if (name.starts_with("PlayerProgress")) {
            widget.enabled = 0;
            widget.value = 0;
        } else if (name.starts_with("PlayerName") || name.starts_with("PlayerPercent")) {
            widget.enabled = 0;
            caption(widget, "");
        }
    }
    Rows rows{root, game, stages, session};
    frontend::LoadScreen screen{};
    frontend::DialogHooks hooks{};
    hooks.context = &rows;
    if (session.mission_kind)
        hooks.mission_kind = [](void* context, uint32_t mission) {
            const auto& owner = static_cast<Rows*>(context)->session;
            return owner.mission_kind(owner.context, mission);
        };
    if (session.load_mark)
        hooks.load_mark = [](void* context, oa_ref32 info) {
            const auto& owner = static_cast<Rows*>(context)->session;
            return owner.load_mark(owner.context, info);
        };
    if (session.waiting_name)
        hooks.waiting_name = [](void* context) {
            const auto& owner = static_cast<Rows*>(context)->session;
            return owner.waiting_name(owner.context);
        };
    if (session.lookup)
        hooks.lookup = [](void* context, const char* key) {
            const auto& owner = static_cast<Rows*>(context)->session;
            return owner.lookup(owner.context, key);
        };
    hooks.load_percent = Rows::percent;
    hooks.find_widget = Rows::find;
    hooks.set_caption = Rows::show;
    hooks.set_progress = Rows::progress;
    hooks.place_bar = Rows::colour;
    frontend::ui_set_load_status(screen, game, stages, hooks);
}

} // namespace oa::kingdoms::ui::screens_campaign
