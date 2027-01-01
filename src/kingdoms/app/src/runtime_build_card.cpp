// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Settings > Build cards: the card of the build picture under the pointer,
// over the row of pictures, in the battle's own font on a dark plate with a
// bronze edge.

#include "match_setup.hpp"

#include "menu_controls.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/ui/build_card.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app::match_calls {

namespace {

namespace card = oa::ui::build_card;

/// The card's greatest width in the panels' own pixels.
constexpr int32_t widest = 240;
/// Pixels between the row of pictures and the card.
constexpr int32_t gap = 4;
/// The plate. It is opaque and not black: the enlarged panels' sheet takes a
/// zero sample for the battlefield.
constexpr int32_t plate[4]{24, 18, 12, 255};
/// The edge's lit top and left.
constexpr int32_t lit_edge[4]{176, 136, 72, 255};
/// The edge's shaded bottom and right, and the rule.
constexpr int32_t dark_edge[4]{88, 64, 32, 255};
/// Clear rows between two lines of text.
constexpr int32_t line_spacing = 3;

/// The colour of a text's letters.
using Ink = uint8_t[3];

/// Returns the letters' colour for a text of the card.
const Ink& ink_of(card::TextRole role) {
    static constexpr Ink gold{232, 192, 104};
    static constexpr Ink tan{176, 156, 124};
    static constexpr Ink blue{136, 184, 255};
    static constexpr Ink white{240, 236, 224};
    switch (role) {
    case card::TextRole::name:
        return gold;
    case card::TextRole::label:
        return tan;
    case card::TextRole::first_cost:
        return blue;
    case card::TextRole::second_cost:
    case card::TextRole::description:
    case card::TextRole::time:
        break;
    }
    return white;
}

/// The battle font the card measures with.
struct CardFont {
    PictureCache& cache;             ///< holds the font
    AssetStore& store;               ///< the game's files
    present::surface::Frame& screen; ///< the picture drawn on
};

/// Returns the seconds a builder takes, when its player has the mana.
int32_t build_seconds(const KingdomsUnitDef& builder, const KingdomsUnitDef& unit) {
    if (!(builder.worker_time > 0.f) || !(unit.build_time > 0.f))
        return 0;
    constexpr double most = 24 * 60 * 60;
    const double seconds =
        static_cast<double>(unit.build_time) / static_cast<double>(builder.worker_time);
    return static_cast<int32_t>(std::lround(std::clamp(seconds, 1.0, most)));
}

/// Tells what a unit is for, from its definition: that it builds or carries
/// units or produces mana, and its weapons' names. Empty where there is
/// none of these: the description in the unit's file names its kingdom alone.
std::string purpose(const Setup& state, const KingdomsUnitDef& unit) {
    const auto word = [](std::string_view english) {
        return std::string(oa::data::languages::interface_text(english));
    };
    std::string told;
    const auto tell = [&](const std::string& part) {
        if (!told.empty())
            told += ". ";
        told += part;
    };
    if (unit.worker_time > 0.f)
        tell(word("Builds units"));
    if (unit.transport_capacity > 0)
        tell(word("Carries units"));
    if (unit.mogrium_income > 0.f)
        tell(word("Produces mana"));
    std::vector<std::string> weapons;
    for (const oa_ref32 held : {unit.weapon_1, unit.weapon_2, unit.weapon_3}) {
        if (held == 0 || held > state.types.weapons.size())
            continue;
        const auto& weapon = state.types.weapons[held - 1].weapon;
        const std::string name = data::languages::pack_wording(weapon.name);
        if (!name.empty() && std::ranges::none_of(weapons, [&](const std::string& other) {
                return same_name(other, name);
            }))
            weapons.push_back(name);
    }
    if (!weapons.empty()) {
        std::string list = word("Weapons") + ": ";
        for (std::size_t at = 0; at < weapons.size(); ++at)
            list += (at == 0 ? "" : ", ") + weapons[at];
        tell(list);
    }
    return told;
}

/// Finds the build picture under the pointer.
///
/// @param root the battle's panels
/// @param x the pointer
/// @param y the pointer
/// @param[out] row the panel that holds the picture
/// @return the picture, or null
const formats::gui::Widget*
pointed_picture(const formats::gui::Widget& root, int32_t x, int32_t y, card::Rect& row) {
    for (const auto& panel : root.children) {
        if (!same_name(panel.name.text, "BuildMenu") || !panel.enabled)
            continue;
        row = {panel.x, panel.y, panel.width, panel.height};
        for (const auto& child : panel.children)
            if (child.kind == formats::gui::Kind::button && x >= child.x && y >= child.y &&
                x < child.x + child.width && y < child.y + child.height)
                return &child;
    }
    return nullptr;
}

} // namespace

void draw_build_card(
    Setup& state, const formats::gui::Widget& root, present::surface::Frame& frame
) {
    if (!state.build_cards || !state.pointer_received || !state.build_buttons ||
        !state.build_owner || state.photo)
        return;
    const auto& game = state.game;
    // The game's own hint names the picture under the pointer, or nothing
    // where a dialog or another panel has it.
    if (state.build_buttons->battle_help(game.mouse_x, game.mouse_y).empty())
        return;
    card::Rect row{};
    const auto* picture = pointed_picture(root, game.mouse_x, game.mouse_y, row);
    if (!picture)
        return;
    const auto found = std::ranges::find_if(state.definitions, [&](const KingdomsUnitDef& type) {
        return type.unitname[0] != '\0' && same_name(type.unitname, picture->name.text);
    });
    if (found == state.definitions.end())
        return;
    // Repeat and Pause stand on a factory's pictures, and the card over them.
    for (const auto& box : state.factory_buttons)
        if (box.height > 0 && box.y < row.y)
            row = {row.x, box.y, row.width, row.y + row.height - box.y};

    const auto& words = state.types.units.at(found->id).def;
    const std::string mana(oa::data::languages::interface_text("Mana"));
    const std::string time(oa::data::languages::interface_text("Build time"));
    const std::array<card::Cost, 1> costs{{{mana, static_cast<int32_t>(found->build_cost)}}};
    card::Facts facts;
    facts.name = found->name;
    if (const char* packed = data::languages::pack_wording(words.name); packed != words.name)
        facts.name = packed;
    const std::string told = purpose(state, *found);
    facts.description = told;
    facts.costs = costs;
    facts.time_label = time;
    facts.build_seconds =
        build_seconds(*unit_definition(&state, state.slots.at(state.build_owner)), *found);

    const std::string file(ui::text::fonts::default_font_file);
    CardFont font{state.battle_fonts, state.artwork, frame};
    card::Metrics metrics;
    metrics.context = &font;
    metrics.width = [](void* context, std::string_view text) {
        const auto& on = *static_cast<const CardFont*>(context);
        return on.cache.text_width(
            on.store, on.screen, std::string(ui::text::fonts::default_font_file), std::string(text)
        );
    };
    metrics.line_height =
        font.cache.text_height(font.store, frame, file, "0", widest) + line_spacing;
    const auto laid = card::lay_out(facts, metrics, widest);
    const auto& play = state.play_area;
    const auto at = card::place(
        {play.x1, play.y1, play.x2 - play.x1 + 1, play.y2 - play.y1 + 1},
        row,
        {picture->x, picture->y, picture->width, picture->height},
        laid.width,
        laid.height,
        gap,
        card::Side::above
    );
    if (!at)
        return;
    const auto fill = [&](card::Rect box, const int32_t (&colour)[4]) {
        fill_rectangle(frame, at->x + box.x, at->y + box.y, box.width, box.height, colour);
    };
    fill({0, 0, laid.width, laid.height}, dark_edge);
    fill({0, 0, laid.width - 1, 1}, lit_edge);
    fill({0, 0, 1, laid.height - 1}, lit_edge);
    fill({1, 1, laid.width - 2, laid.height - 2}, plate);
    fill({card::padding, laid.rule, laid.width - 2 * card::padding, 1}, dark_edge);
    for (const card::Text& text : laid.texts) {
        constexpr int32_t battle_font = -1;
        (void)font.cache.draw_label(
            font.store,
            frame,
            at->x + text.x,
            at->y + text.y,
            battle_font,
            text.text.c_str(),
            static_cast<int32_t>(text.text.size()),
            &ink_of(text.role)
        );
    }
    if (state.pointer_cursor_report) {
        auto& news = state.build_card_news;
        news = "Build card at " + std::to_string(at->x) + ',' + std::to_string(at->y) + " size " +
               std::to_string(laid.width) + 'x' + std::to_string(laid.height) + ':';
        for (const card::Text& text : laid.texts)
            news += " [" + text.text + ']';
    }
}

} // namespace oa::kingdoms::app::match_calls
