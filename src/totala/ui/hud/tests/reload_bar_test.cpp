// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "check.hpp"
#include "fixtures.hpp"

#include "oa/ui/hud/reload_bar.hpp"

#include <array>

using namespace oa;
using namespace oa::ui::hud;

namespace {

/// A unit at full health with a marked weapon 1 of 100 ticks' reload in its
/// first slot, an unmarked 2 of 900 in its second and a marked 3 of 200 in
/// its third.
struct ArmedUnit {
    hud_test::TestWorld w;
    std::array<data::match_rules::WeaponTypeRules, 4> keys{};
    Unit& unit = w.world->units[1];

    ArmedUnit() {
        auto& game = w.world->game;
        for (uint32_t index = 0; index < 256; ++index)
            game.ui_colors[index] = static_cast<uint8_t>(index);
        const std::array<int16_t, 4> times{0, 100, 900, 200};
        for (uint16_t id = 1; id < 4; ++id) {
            oa_weapon_def_set_id(&game.weapon_defs[id], id);
            game.weapon_defs[id].reload_time = times[id];
            unit.weapons[id - 1].def = oa_ref_from_index(id);
        }
        keys[1].reload_bar = keys[3].reload_bar = true;
        unit.health = 100;
    }

    /// The bar of the unit whose health bar is centred on column 100, row 50.
    bool lay_out(HealthBar& bar, const HealthBarSize& size = {}) const {
        return unit_reload_bar(*w.world, unit, {nullptr, {}, keys}, 100, 50, bar, size);
    }
};

// A ready weapon's bar is full, touches the health bar from below, and takes
// the brightest colour; it fills and brightens over the reload.
void fills_over_the_reload() {
    ArmedUnit armed;
    HealthBar bar{};
    CHECK(armed.lay_out(bar));
    CHECK(bar.trough.x1 == 83 && bar.trough.x2 == 117);
    CHECK(bar.trough.y1 == 53 && bar.trough.y2 == 57);
    CHECK(bar.fill.x1 == 84 && bar.fill.x2 == 116);
    CHECK(bar.fill.y1 == 54 && bar.fill.y2 == 56);
    CHECK(bar.trough_color == 0 && bar.fill_color == 138);
    // The third weapon takes longest, so the first one's reload is not shown.
    armed.unit.weapons[0].reload = 100;
    armed.unit.weapons[2].reload = 100;
    CHECK(armed.lay_out(bar));
    CHECK(bar.fill.x2 == 84 + 16 && bar.fill_color == 144 - 3);
    armed.unit.weapons[2].reload = 200;
    CHECK(armed.lay_out(bar));
    CHECK(bar.fill.x2 < bar.fill.x1 && bar.fill_color == 144);
    // A slowed reload can wait longer than the weapon's own time.
    armed.unit.weapons[2].reload = 260;
    CHECK(armed.lay_out(bar) && bar.fill.x2 < bar.fill.x1);
}

// The bar shrinks with the health bar as the view zooms out.
void follows_the_health_bar_size() {
    ArmedUnit armed;
    HealthBar bar{};
    CHECK(armed.lay_out(bar, {6, 1, 3}));
    CHECK(bar.trough.x1 == 94 && bar.trough.y1 == 52 && bar.trough.y2 == 54);
    CHECK(bar.fill.x1 == 95 && bar.fill.x2 == 105 && bar.fill.y1 == bar.fill.y2);
}

// No marked weapon, a stockpiled one, a unit being built and a dead one.
void shows_none() {
    ArmedUnit armed;
    HealthBar bar{};
    armed.unit.build_remaining = 0.5F;
    CHECK(!armed.lay_out(bar));
    armed.unit.build_remaining = 0.0F;
    armed.unit.health = 0;
    CHECK(!armed.lay_out(bar));
    armed.unit.health = 100;
    armed.w.world->game.weapon_defs[3].flags = OA_WEAPON_FLAG_STOCKPILE;
    armed.keys[1].reload_bar = false;
    CHECK(!armed.lay_out(bar));
}

} // namespace

int main() {
    fills_over_the_reload();
    follows_the_health_bar_size();
    shows_none();
    return 0;
}
