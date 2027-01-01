// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Settings > Build cards: the card beside the build picture under the
// pointer, in the look of the performance statistics' panel: the battlefield
// darkened under it, a black outline and a raised gadget's edge.
#include "oa/app/runtime.hpp"

#include "oa_layer.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/data/languages/unit_texts.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/present/game_text.hpp"
#include "oa/present/surface.hpp"
#include "oa/ui/build_card.hpp"
#include "oa/ui/gadget_render.hpp"
#include "oa/ui/hud/unit_panel.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app {
namespace {

namespace card = oa::ui::build_card;
namespace hud = oa::ui::hud;
using oa::ui::display_layout::Rect;

/// GUI palette slot of a raised gadget's light top and left edges.
constexpr auto kLightSlot = static_cast<uint8_t>(oa::ui::gadget_render::color_slot::light_edge);
/// GUI palette slot of a raised gadget's dark edges, the outline and what the
/// card's ground darkens toward.
constexpr auto kDarkSlot = static_cast<uint8_t>(oa::ui::gadget_render::color_slot::dark_edge);
/// GUI palette slot of the description and the build time: a light gray.
constexpr uint8_t kTextSlot = 20;
/// GUI palette slot of the figures' labels: a mid gray.
constexpr uint8_t kLabelSlot = 23;
/// GUI palette slot of the rule: a dark gray.
constexpr uint8_t kRuleSlot = 27;
/// How much of the battlefield the card's ground hides, of 256. More than the
/// statistics' panel, as the card is read in passing.
constexpr uint32_t kGroundOpacity = 224;
/// The card's greatest width, in source pixels.
constexpr int32_t kWidest = 220;
/// Source pixels between the side column and the card.
constexpr int32_t kGap = 3;

/// The font the card measures with.
struct CardFont {
    const Runtime& runtime;
    const oa::formats::fnt::Font& font;
    int scale{};
};

} // namespace

void Runtime::draw_build_card() {
    build_card_place_.reset();
    build_card_texts_.clear();
    if (!engine_settings().build_cards || !match_ || !match_hud_ || !hovered_ ||
        pause_menu_shown() || unit_info_panel_.has_value() || team_panel_open() || photo_mode() ||
        touch_controls_active() || oa_layer().covers_pointer(pointer_x_, pointer_y_))
        return;
    const char* const button = hovered_gadget_name();
    if (button == nullptr || !match_hud_build_button(*hovered_))
        return;
    const auto& world = match_->state();
    const oa::UnitDef* const def = hud::build_button_type(world, button);
    const PanelText panel_text(*this);
    const oa::formats::fnt::Font* const font = match_label_font();
    if (def == nullptr || font == nullptr)
        return;
    ensure_ui_colors();

    const bool utf8 = game_text_utf8();
    const auto word = [utf8](std::string_view english) {
        return oa::present::encode_game_text(
            std::string(oa::data::languages::interface_text(english)), utf8
        );
    };
    const std::string metal = word("Metal");
    const std::string energy = word("Energy");
    const std::string time = word("Build time");
    const hud::UnitCost cost = hud::unit_cost(*def);
    const std::array<card::Cost, 2> costs{{{metal, cost.metal}, {energy, cost.energy}}};
    card::Facts facts;
    facts.name = oa::data::languages::unit_display_name(*def);
    facts.description = oa::data::languages::unit_display_description(*def);
    facts.costs = costs;
    facts.time_label = time;
    if (const auto* builder = oa::world_unit_at(&world, selected_match_unit_))
        if (const auto* type = oa::world_unit_def_of(&world, builder))
            facts.build_seconds = hud::build_seconds(*type, *def);

    const auto& gadget = match_hud_->layout.gadgets[*hovered_].common;
    const Rect picture = oa::ui::display_layout::source_rect_to_canvas(
        match_layout_, gadget.x, gadget.y, gadget.width, gadget.height
    );
    const Rect area = overlay_area();
    // The side column, which the card stands clear of.
    const Rect column{
        picture.x,
        picture.y,
        std::max(match_layout_.battlefield_x() - picture.x, picture.width),
        picture.height
    };
    // A card with no room at the interface's scale is drawn smaller.
    for (int scale = std::max(hud_text_scale(), 1); scale >= 1; --scale) {
        CardFont measured{*this, *font, scale};
        card::Metrics metrics;
        metrics.context = &measured;
        metrics.width = [](void* context, std::string_view text) -> int32_t {
            const auto& on = *static_cast<const CardFont*>(context);
            return (on.runtime.match_text_width(on.font, text, on.scale) + on.scale - 1) / on.scale;
        };
        metrics.line_height = static_cast<int32_t>(oa::formats::fnt::line_height(*font)) + 1;
        const card::Card laid = card::lay_out(facts, metrics, kWidest);
        const auto at = card::place(
            area,
            column,
            picture,
            laid.width * scale,
            laid.height * scale,
            kGap * scale,
            card::Side::right
        );
        if (!at)
            continue;
        build_card_place_ = Rect{at->x, at->y, laid.width * scale, laid.height * scale};
        paint_build_card(laid, *font, *at, scale);
        return;
    }
}

void Runtime::paint_build_card(
    const card::Card& laid,
    const oa::formats::fnt::Font& font,
    oa::ui::display_layout::Point corner,
    int scale
) {
    const auto origin = canvas_paint(corner.x, corner.y);
    const auto fill = [&](Rect box, uint8_t slot, uint32_t opacity) {
        const auto color = ui_color_rgb(slot);
        const int x = origin.x + box.x * scale;
        const int y = origin.y + box.y * scale;
        const int width = box.width * scale;
        const int height = box.height * scale;
        // In the Full tier the card draws a blend over the battlefield as its
        // quad, since this is painted on the overlay canvas.
        if (opacity < renderer::blend_opaque &&
            paint_world_blend(x, y, width, height, color, opacity))
            return;
        renderer::blend_rect(paint_target(), x, y, width, height, color, opacity);
    };
    const auto run = [&](Rect box, uint8_t slot) { fill(box, slot, renderer::blend_opaque); };
    const int32_t width = laid.width;
    const int32_t height = laid.height;
    fill({0, 0, width, height}, kDarkSlot, kGroundOpacity);
    run({0, 0, width, 1}, kDarkSlot);
    run({0, height - 1, width, 1}, kDarkSlot);
    run({0, 1, 1, height - 2}, kDarkSlot);
    run({width - 1, 1, 1, height - 2}, kDarkSlot);
    run({1, 1, width - 2, 1}, kLightSlot);
    run({1, 2, 1, height - 3}, kLightSlot);
    // A gray, so that the edge shows over unexplored ground too.
    run({width - 2, 2, 1, height - 3}, kRuleSlot);
    run({2, height - 2, width - 4, 1}, kRuleSlot);
    run({card::padding, laid.rule, width - 2 * card::padding, 1}, kRuleSlot);
    const auto color_of = [this](card::TextRole role) {
        switch (role) {
        case card::TextRole::name:
            return ui_color_rgb(static_cast<uint8_t>(kUiColorText));
        case card::TextRole::label:
            return ui_color_rgb(kLabelSlot);
        case card::TextRole::first_cost:
            return palette_rgb(side_hud_.metal_color);
        case card::TextRole::second_cost:
            return palette_rgb(side_hud_.energy_color);
        case card::TextRole::description:
        case card::TextRole::time:
            break;
        }
        return ui_color_rgb(kTextSlot);
    };
    for (const card::Text& text : laid.texts) {
        build_card_texts_.push_back(text.text);
        paint_text(
            font,
            origin.x + text.x * scale,
            origin.y + text.y * scale,
            text.text,
            color_of(text.role),
            scale
        );
    }
}

} // namespace oa::app
