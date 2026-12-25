// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The three tone sets. A token reads its colour from the set that is active.
// Aliases are not stored: they name another token's slot. Tints are mixed
// from the set's own colours as they are read, at badge_tint and
// field_ring_tint. The OA badge's plate, the bone, and absolute black and
// white are the same in every set. Total Annihilation is the set the screens
// have drawn. Kingdoms is the parchment recolour. Neutral is the grey set
// shown before a game is chosen.

#include "oa/ui/kit/theme.hpp"

#include <cstdint>

namespace {

using oa::ui::kit::Colour;
using oa::ui::kit::ToneSet;
using oa::ui::kit::ToneSlot;
using oa::ui::kit::badge_tint;
using oa::ui::kit::field_ring_tint;
using oa::ui::kit::mixed;

/// One opaque or translucent colour written as red, green and blue.
///
/// @param red red, 0 to 255
/// @param green green, 0 to 255
/// @param blue blue, 0 to 255
/// @param alpha opacity, 0 to 255
/// @return the colour
constexpr Colour
hex_colour(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255) noexcept {
    return Colour{red, green, blue, alpha};
}

/// The stored colours of one tone set. Tints are not stored.
struct ToneTable {
    Colour band{};
    Colour list{};
    Colour panel{};
    Colour hover{};
    Colour list_selected{};
    Colour rule{};
    Colour strong_edge{};
    Colour edge_dark{};
    Colour text{};
    Colour text_secondary{};
    Colour text_tertiary{};
    Colour accent{};
    Colour accent_light{};
    Colour accent_held{};
    Colour on_accent{};
    Colour filled{};
    Colour filled_light{};
    Colour filled_held{};
    Colour control_border{};
    Colour control_hover{};
    Colour switch_idle{};
    Colour raised{};
    Colour raised_hover{};
    Colour raised_border_hover{};
    Colour chip_face{};
    Colour lock{};
    Colour backdrop{};
    Colour chosen_card{};
    Colour chosen_card_hover{};
    Colour step_coming{};
    Colour spot_ring{};
    Colour danger{};
    Colour information{};
    Colour brand_light{};
    Colour brand{};
    Colour brand_shade{};
    Colour category_selection{};
    Colour category_groups{};
    Colour category_camera{};
    Colour category_game{};
    Colour category_chat{};
    Colour category_hacks{};
    Colour category_mod{};
    Colour category_developer{};
    Colour oa_plate{};
    Colour bone_outline{};
    Colour bone_fill{};
    Colour black{};
    Colour white{};
    Colour hud_panel{};
    Colour hud_sheet{};
    Colour hud_cell{};
    Colour hud_pressed{};
    Colour hud_edge{};
    Colour hud_lit{};
    Colour hud_lit_pressed{};
    Colour hud_ink{};
    Colour hud_label{};
    Colour hud_quiet{};
    Colour hud_danger{};
    Colour hud_danger_panel{};
    Colour hud_danger_label{};
    Colour hud_wedge_gap{};
};

// Each colour is red, green and blue.
constexpr ToneTable kTotalAnnihilation{
    .band = hex_colour(0x12, 0x14, 0x10),
    .list = hex_colour(0x17, 0x1a, 0x15),
    .panel = hex_colour(0x1d, 0x21, 0x19),
    .hover = hex_colour(0x25, 0x2a, 0x21),
    .list_selected = hex_colour(0x2c, 0x32, 0x27),
    .rule = hex_colour(0x2b, 0x30, 0x27),
    .strong_edge = hex_colour(0x4f, 0x57, 0x47),
    .edge_dark = hex_colour(0x08, 0x09, 0x07),
    .text = hex_colour(0xe7, 0xe8, 0xdf),
    .text_secondary = hex_colour(0xb9, 0xbf, 0xae),
    .text_tertiary = hex_colour(0x95, 0x9c, 0x8b),
    .accent = hex_colour(0x9c, 0xcc, 0x3c),
    .accent_light = hex_colour(0xb6, 0xe0, 0x5a),
    .accent_held = hex_colour(0x8a, 0xb8, 0x30),
    .on_accent = hex_colour(0x10, 0x12, 0x0d),
    .filled = hex_colour(0x3e, 0x52, 0x18),
    .filled_light = hex_colour(0x49, 0x60, 0x1c),
    .filled_held = hex_colour(0x35, 0x45, 0x14),
    .control_border = hex_colour(0x3a, 0x40, 0x34),
    .control_hover = hex_colour(0x5b, 0x63, 0x52),
    .switch_idle = hex_colour(0x7d, 0x84, 0x74),
    .raised = hex_colour(0x33, 0x39, 0x2d),
    .raised_hover = hex_colour(0x3c, 0x43, 0x35),
    .raised_border_hover = hex_colour(0x6f, 0x78, 0x64),
    .chip_face = hex_colour(0x2a, 0x2f, 0x25),
    .lock = hex_colour(0xe0, 0xb0, 0x4f),
    .backdrop = hex_colour(0x05, 0x06, 0x04),
    .chosen_card = hex_colour(0x1d, 0x21, 0x19),
    .chosen_card_hover = hex_colour(0x25, 0x2a, 0x21),
    .step_coming = hex_colour(0x3a, 0x40, 0x34),
    .spot_ring = hex_colour(0x9c, 0xcc, 0x3c),
    .danger = hex_colour(0xe8, 0x80, 0x6f),
    .information = hex_colour(0x7d, 0xb3, 0xde),
    .brand_light = hex_colour(0xf3, 0xcf, 0x76),
    .brand = hex_colour(0xd6, 0xa7, 0x47),
    .brand_shade = hex_colour(0x9c, 0x6f, 0x22),
    .category_selection = hex_colour(0x6e, 0xa8, 0xd6),
    .category_groups = hex_colour(0xc4, 0x9b, 0xe0),
    .category_camera = hex_colour(0x5f, 0xc0, 0xa8),
    .category_game = hex_colour(0xb9, 0xbf, 0xae),
    .category_chat = hex_colour(0xe5, 0x8f, 0xb0),
    .category_hacks = hex_colour(0xe0, 0x8a, 0x4f),
    .category_mod = hex_colour(0x8f, 0xd0, 0xe8),
    .category_developer = hex_colour(0x8a, 0x91, 0x80),
    .oa_plate = hex_colour(0x3c, 0x40, 0x38),
    .bone_outline = hex_colour(0x0c, 0x0a, 0x08),
    .bone_fill = hex_colour(0xf4, 0xef, 0xe0),
    .black = hex_colour(0x00, 0x00, 0x00),
    .white = hex_colour(0xff, 0xff, 0xff),
    .hud_panel = hex_colour(0x1b, 0x1e, 0x19, 217),
    .hud_sheet = hex_colour(0x14, 0x16, 0x12, 248),
    .hud_cell = hex_colour(0x24, 0x28, 0x20, 230),
    .hud_pressed = hex_colour(0x3b, 0x42, 0x35, 240),
    .hud_edge = hex_colour(0xff, 0xff, 0xff, 34),
    .hud_lit = hex_colour(0x9c, 0xcc, 0x3c),
    .hud_lit_pressed = hex_colour(0xb8, 0xde, 0x66),
    .hud_ink = hex_colour(0x1b, 0x1e, 0x19),
    .hud_label = hex_colour(0xf2, 0xf4, 0xee),
    .hud_quiet = hex_colour(0xb4, 0xb9, 0xae),
    .hud_danger = hex_colour(0xc0, 0x39, 0x2b),
    .hud_danger_panel = hex_colour(0x2a, 0x15, 0x12, 235),
    .hud_danger_label = hex_colour(0xf0, 0x8c, 0x80),
    .hud_wedge_gap = hex_colour(0x08, 0x09, 0x07),
};

constexpr ToneTable kKingdoms{
    .band = hex_colour(0xcd, 0xa3, 0x54),
    .list = hex_colour(0xd3, 0xa5, 0x54),
    .panel = hex_colour(0xe6, 0xba, 0x6f),
    .hover = hex_colour(0xe8, 0xc4, 0x78),
    .list_selected = hex_colour(0xf7, 0xee, 0xaa),
    .rule = hex_colour(0x6e, 0x69, 0x61),
    .strong_edge = hex_colour(0x32, 0x2f, 0x2a),
    .edge_dark = hex_colour(0x12, 0x12, 0x0e),
    .text = hex_colour(0x25, 0x1f, 0x18),
    .text_secondary = hex_colour(0x3e, 0x30, 0x1b),
    .text_tertiary = hex_colour(0x59, 0x34, 0x11),
    .accent = hex_colour(0x59, 0x34, 0x11),
    .accent_light = hex_colour(0x5c, 0x37, 0x13),
    .accent_held = hex_colour(0x21, 0x18, 0x07),
    .on_accent = hex_colour(0xf9, 0xf7, 0xdf),
    .filled = hex_colour(0xf9, 0xf7, 0xdf),
    .filled_light = hex_colour(0xff, 0xfb, 0xf0),
    .filled_held = hex_colour(0xf7, 0xee, 0xaa),
    .control_border = hex_colour(0x3a, 0x37, 0x32),
    .control_hover = hex_colour(0x4d, 0x4a, 0x44),
    .switch_idle = hex_colour(0x55, 0x51, 0x46),
    .raised = hex_colour(0xf9, 0xf7, 0xdf),
    .raised_hover = hex_colour(0xff, 0xfb, 0xf0),
    .raised_border_hover = hex_colour(0x25, 0x1f, 0x18),
    .chip_face = hex_colour(0xd3, 0xa5, 0x54),
    .lock = hex_colour(0x63, 0x0f, 0x00),
    .backdrop = hex_colour(0x12, 0x12, 0x0e),
    .chosen_card = hex_colour(0xf7, 0xee, 0xaa),
    .chosen_card_hover = hex_colour(0xff, 0xfb, 0xf0),
    .step_coming = hex_colour(0xf9, 0xf7, 0xdf),
    .spot_ring = hex_colour(0xe6, 0xba, 0x6f),
    .danger = hex_colour(0x7b, 0x13, 0x00),
    .information = hex_colour(0x07, 0x27, 0x6f),
    .brand_light = hex_colour(0x59, 0x34, 0x11),
    .brand = hex_colour(0x6e, 0x49, 0x1f),
    .brand_shade = hex_colour(0x3e, 0x30, 0x1b),
    .category_selection = hex_colour(0x07, 0x5a, 0x83),
    .category_groups = hex_colour(0x69, 0x45, 0x84),
    .category_camera = hex_colour(0x00, 0x60, 0x4d),
    .category_game = hex_colour(0x51, 0x57, 0x48),
    .category_chat = hex_colour(0x87, 0x3a, 0x5b),
    .category_hacks = hex_colour(0x89, 0x41, 0x05),
    .category_mod = hex_colour(0x09, 0x5c, 0x71),
    .category_developer = hex_colour(0x50, 0x57, 0x47),
    .oa_plate = hex_colour(0x3c, 0x40, 0x38),
    .bone_outline = hex_colour(0x0c, 0x0a, 0x08),
    .bone_fill = hex_colour(0xf4, 0xef, 0xe0),
    .black = hex_colour(0x00, 0x00, 0x00),
    .white = hex_colour(0xff, 0xff, 0xff),
    .hud_panel = hex_colour(0x54, 0x4c, 0x36, 217),
    .hud_sheet = hex_colour(0x32, 0x2f, 0x2a, 248),
    .hud_cell = hex_colour(0x5e, 0x5b, 0x47, 230),
    .hud_pressed = hex_colour(0x63, 0x5f, 0x51, 240),
    .hud_edge = hex_colour(0xf9, 0xf7, 0xdf, 34),
    .hud_lit = hex_colour(0x59, 0x34, 0x11),
    .hud_lit_pressed = hex_colour(0x5c, 0x37, 0x13),
    .hud_ink = hex_colour(0xf9, 0xf7, 0xdf),
    .hud_label = hex_colour(0xf9, 0xf7, 0xdf),
    .hud_quiet = hex_colour(0xf7, 0xee, 0xaa),
    .hud_danger = hex_colour(0xc3, 0x13, 0x07),
    .hud_danger_panel = hex_colour(0x4f, 0x0f, 0x00, 235),
    .hud_danger_label = hex_colour(0xff, 0xe3, 0x9f),
    .hud_wedge_gap = hex_colour(0x12, 0x12, 0x0e),
};

constexpr ToneTable kNeutral{
    .band = hex_colour(0x4c, 0x4c, 0x4c),
    .list = hex_colour(0x52, 0x52, 0x52),
    .panel = hex_colour(0x59, 0x59, 0x59),
    .hover = hex_colour(0x5d, 0x5d, 0x5d),
    .list_selected = hex_colour(0x61, 0x61, 0x61),
    .rule = hex_colour(0xab, 0xab, 0xab),
    .strong_edge = hex_colour(0xaa, 0xaa, 0xaa),
    .edge_dark = hex_colour(0x0e, 0x0e, 0x0e),
    .text = hex_colour(0xee, 0xee, 0xee),
    .text_secondary = hex_colour(0xe4, 0xe4, 0xe4),
    .text_tertiary = hex_colour(0xd0, 0xd0, 0xd0),
    .accent = hex_colour(0xe7, 0xe4, 0xc3),
    .accent_light = hex_colour(0xf8, 0xf5, 0xd4),
    .accent_held = hex_colour(0xd0, 0xcd, 0xae),
    .on_accent = hex_colour(0x19, 0x19, 0x19),
    .filled = hex_colour(0x6a, 0x6a, 0x6a),
    .filled_light = hex_colour(0x6c, 0x6c, 0x6c),
    .filled_held = hex_colour(0x68, 0x68, 0x68),
    .control_border = hex_colour(0xab, 0xab, 0xab),
    .control_hover = hex_colour(0xb9, 0xb9, 0xb9),
    .switch_idle = hex_colour(0xb9, 0xb9, 0xb9),
    .raised = hex_colour(0x64, 0x64, 0x64),
    .raised_hover = hex_colour(0x66, 0x66, 0x66),
    .raised_border_hover = hex_colour(0xba, 0xba, 0xba),
    .chip_face = hex_colour(0x52, 0x52, 0x52),
    .lock = hex_colour(0xff, 0xfa, 0xd7),
    .backdrop = hex_colour(0x0c, 0x0c, 0x0c),
    .chosen_card = hex_colour(0x59, 0x59, 0x59),
    .chosen_card_hover = hex_colour(0x5d, 0x5d, 0x5d),
    .step_coming = hex_colour(0xab, 0xab, 0xab),
    .spot_ring = hex_colour(0xe7, 0xe4, 0xc3),
    .danger = hex_colour(0xff, 0xf9, 0xe9),
    .information = hex_colour(0xef, 0xfb, 0xff),
    .brand_light = hex_colour(0xf6, 0xe3, 0xcc),
    .brand = hex_colour(0xba, 0xa8, 0x8d),
    .brand_shade = hex_colour(0x6e, 0x5d, 0x48),
    .category_selection = hex_colour(0x7a, 0xb4, 0xe2),
    .category_groups = hex_colour(0xc7, 0x9e, 0xe3),
    .category_camera = hex_colour(0x5d, 0xbe, 0xa7),
    .category_game = hex_colour(0xaa, 0xaf, 0x9f),
    .category_chat = hex_colour(0xea, 0x94, 0xb5),
    .category_hacks = hex_colour(0xf1, 0x98, 0x5d),
    .category_mod = hex_colour(0x75, 0xb6, 0xce),
    .category_developer = hex_colour(0xa9, 0xb0, 0x9f),
    .oa_plate = hex_colour(0x3c, 0x40, 0x38),
    .bone_outline = hex_colour(0x0c, 0x0a, 0x08),
    .bone_fill = hex_colour(0xf4, 0xef, 0xe0),
    .black = hex_colour(0x00, 0x00, 0x00),
    .white = hex_colour(0xff, 0xff, 0xff),
    .hud_panel = hex_colour(0x34, 0x34, 0x34, 217),
    .hud_sheet = hex_colour(0x22, 0x22, 0x22, 248),
    .hud_cell = hex_colour(0x40, 0x40, 0x40, 230),
    .hud_pressed = hex_colour(0x4f, 0x4f, 0x4f, 240),
    .hud_edge = hex_colour(0xee, 0xee, 0xee, 34),
    .hud_lit = hex_colour(0xe7, 0xe4, 0xc3),
    .hud_lit_pressed = hex_colour(0xf8, 0xf5, 0xd4),
    .hud_ink = hex_colour(0x19, 0x19, 0x19),
    .hud_label = hex_colour(0xee, 0xee, 0xee),
    .hud_quiet = hex_colour(0xd0, 0xd0, 0xd0),
    .hud_danger = hex_colour(0xa7, 0x48, 0x36),
    .hud_danger_panel = hex_colour(0x34, 0x19, 0x14, 235),
    .hud_danger_label = hex_colour(0xee, 0xee, 0xee),
    .hud_wedge_gap = hex_colour(0x0e, 0x0e, 0x0e),
};

static_assert(
    mixed(kTotalAnnihilation.accent, kTotalAnnihilation.panel, badge_tint) ==
    hex_colour(0x31, 0x3c, 0x1f)
);
static_assert(
    mixed(kTotalAnnihilation.lock, kTotalAnnihilation.panel, badge_tint) ==
    hex_colour(0x3c, 0x38, 0x22)
);
static_assert(
    mixed(kTotalAnnihilation.danger, kTotalAnnihilation.panel, badge_tint) ==
    hex_colour(0x3e, 0x30, 0x27)
);
static_assert(
    mixed(kTotalAnnihilation.information, kTotalAnnihilation.panel, badge_tint) ==
    hex_colour(0x2c, 0x38, 0x39)
);
static_assert(
    mixed(kTotalAnnihilation.brand, kTotalAnnihilation.panel, badge_tint) ==
    hex_colour(0x3b, 0x36, 0x20)
);
static_assert(
    mixed(kTotalAnnihilation.accent, kTotalAnnihilation.panel, field_ring_tint) ==
    hex_colour(0x3d, 0x4c, 0x22)
);

static_assert(mixed(kKingdoms.accent, kKingdoms.panel, badge_tint) == hex_colour(0xcf, 0xa5, 0x60));
static_assert(mixed(kKingdoms.lock, kKingdoms.panel, badge_tint) == hex_colour(0xd1, 0x9f, 0x5d));
static_assert(mixed(kKingdoms.danger, kKingdoms.panel, badge_tint) == hex_colour(0xd5, 0x9f, 0x5d));
static_assert(
    mixed(kKingdoms.information, kKingdoms.panel, badge_tint) == hex_colour(0xc2, 0xa2, 0x6f)
);
static_assert(mixed(kKingdoms.brand, kKingdoms.panel, badge_tint) == hex_colour(0xd3, 0xa8, 0x62));
static_assert(
    mixed(kKingdoms.accent, kKingdoms.panel, field_ring_tint) == hex_colour(0xc3, 0x99, 0x58)
);

static_assert(mixed(kNeutral.accent, kNeutral.panel, badge_tint) == hex_colour(0x70, 0x6f, 0x6a));
static_assert(mixed(kNeutral.lock, kNeutral.panel, badge_tint) == hex_colour(0x74, 0x73, 0x6d));
static_assert(mixed(kNeutral.danger, kNeutral.panel, badge_tint) == hex_colour(0x74, 0x73, 0x70));
static_assert(
    mixed(kNeutral.information, kNeutral.panel, badge_tint) == hex_colour(0x71, 0x73, 0x74)
);
static_assert(mixed(kNeutral.brand, kNeutral.panel, badge_tint) == hex_colour(0x69, 0x66, 0x61));
static_assert(
    mixed(kNeutral.accent, kNeutral.panel, field_ring_tint) == hex_colour(0x7d, 0x7c, 0x74)
);

/// The stored colours of the active set.
///
/// @param set the set
/// @return its table
const ToneTable& table_for(ToneSet set) noexcept {
    switch (set) {
    case ToneSet::kingdoms:
        return kKingdoms;
    case ToneSet::neutral:
        return kNeutral;
    case ToneSet::total_annihilation:
        return kTotalAnnihilation;
    }
    return kTotalAnnihilation;
}

/// The set a later read uses. The first read finds Total Annihilation.
///
/// @return the active set
ToneSet& active_set() noexcept {
    static ToneSet set = ToneSet::total_annihilation;
    return set;
}

/// The colour of one slot in the active set.
///
/// @param slot which colour
/// @return its red, green, blue and opacity
Colour tone_colour(ToneSlot slot) noexcept {
    const ToneTable& table = table_for(active_set());
    switch (slot) {
    case ToneSlot::band:
        return table.band;
    case ToneSlot::list:
        return table.list;
    case ToneSlot::panel:
        return table.panel;
    case ToneSlot::hover:
        return table.hover;
    case ToneSlot::list_selected:
        return table.list_selected;
    case ToneSlot::rule:
        return table.rule;
    case ToneSlot::strong_edge:
        return table.strong_edge;
    case ToneSlot::edge_dark:
        return table.edge_dark;
    case ToneSlot::text:
        return table.text;
    case ToneSlot::text_secondary:
        return table.text_secondary;
    case ToneSlot::text_tertiary:
        return table.text_tertiary;
    case ToneSlot::accent:
        return table.accent;
    case ToneSlot::accent_light:
        return table.accent_light;
    case ToneSlot::accent_held:
        return table.accent_held;
    case ToneSlot::on_accent:
        return table.on_accent;
    case ToneSlot::filled:
        return table.filled;
    case ToneSlot::filled_light:
        return table.filled_light;
    case ToneSlot::filled_held:
        return table.filled_held;
    case ToneSlot::control_border:
        return table.control_border;
    case ToneSlot::control_hover:
        return table.control_hover;
    case ToneSlot::switch_idle:
        return table.switch_idle;
    case ToneSlot::raised:
        return table.raised;
    case ToneSlot::raised_hover:
        return table.raised_hover;
    case ToneSlot::raised_border_hover:
        return table.raised_border_hover;
    case ToneSlot::chip_face:
        return table.chip_face;
    case ToneSlot::lock:
        return table.lock;
    case ToneSlot::backdrop:
        return table.backdrop;
    case ToneSlot::chosen_card:
        return table.chosen_card;
    case ToneSlot::chosen_card_hover:
        return table.chosen_card_hover;
    case ToneSlot::step_coming:
        return table.step_coming;
    case ToneSlot::spot_ring:
        return table.spot_ring;
    case ToneSlot::danger:
        return table.danger;
    case ToneSlot::information:
        return table.information;
    case ToneSlot::brand_light:
        return table.brand_light;
    case ToneSlot::brand:
        return table.brand;
    case ToneSlot::brand_shade:
        return table.brand_shade;
    case ToneSlot::category_selection:
        return table.category_selection;
    case ToneSlot::category_groups:
        return table.category_groups;
    case ToneSlot::category_camera:
        return table.category_camera;
    case ToneSlot::category_game:
        return table.category_game;
    case ToneSlot::category_chat:
        return table.category_chat;
    case ToneSlot::category_hacks:
        return table.category_hacks;
    case ToneSlot::category_mod:
        return table.category_mod;
    case ToneSlot::category_developer:
        return table.category_developer;
    case ToneSlot::oa_plate:
        return table.oa_plate;
    case ToneSlot::bone_outline:
        return table.bone_outline;
    case ToneSlot::bone_fill:
        return table.bone_fill;
    case ToneSlot::black:
        return table.black;
    case ToneSlot::white:
        return table.white;
    case ToneSlot::hud_panel:
        return table.hud_panel;
    case ToneSlot::hud_sheet:
        return table.hud_sheet;
    case ToneSlot::hud_cell:
        return table.hud_cell;
    case ToneSlot::hud_pressed:
        return table.hud_pressed;
    case ToneSlot::hud_edge:
        return table.hud_edge;
    case ToneSlot::hud_lit:
        return table.hud_lit;
    case ToneSlot::hud_lit_pressed:
        return table.hud_lit_pressed;
    case ToneSlot::hud_ink:
        return table.hud_ink;
    case ToneSlot::hud_label:
        return table.hud_label;
    case ToneSlot::hud_quiet:
        return table.hud_quiet;
    case ToneSlot::hud_danger:
        return table.hud_danger;
    case ToneSlot::hud_danger_panel:
        return table.hud_danger_panel;
    case ToneSlot::hud_danger_label:
        return table.hud_danger_label;
    case ToneSlot::hud_wedge_gap:
        return table.hud_wedge_gap;
    case ToneSlot::ok_tint:
        return mixed(table.accent, table.panel, badge_tint);
    case ToneSlot::caution_tint:
        return mixed(table.lock, table.panel, badge_tint);
    case ToneSlot::danger_tint:
        return mixed(table.danger, table.panel, badge_tint);
    case ToneSlot::information_tint:
        return mixed(table.information, table.panel, badge_tint);
    case ToneSlot::brand_tint:
        return mixed(table.brand, table.panel, badge_tint);
    case ToneSlot::field_ring:
        return mixed(table.accent, table.panel, field_ring_tint);
    }
    return {};
}

} // namespace

namespace oa::ui::kit {

ToneSet active_tone_set() noexcept {
    return active_set();
}

void set_active_tone_set(ToneSet set) noexcept {
    active_set() = set;
}

Colour ToneToken::get() const noexcept {
    return tone_colour(slot_);
}

ToneToken::operator Colour() const noexcept {
    return get();
}

ToneChannel::operator uint8_t() const noexcept {
    const Colour colour = tone_colour(slot_);
    return colour.*member_;
}

} // namespace oa::ui::kit
