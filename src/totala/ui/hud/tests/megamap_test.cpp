// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of ui.megamap that read the game's records: the features it draws
// and the marks of those without a picture; the icon chosen for a unit; the
// sensor rings with their minimums and the interceptor rings, one for each
// weapon, dotted while it holds a missile; the weapon rings and their
// ballistic reach; rings cut to the picture; the blink of a unit hit lately;
// and the shots' marks.
#include "oa/ui/hud/megamap.hpp"

#include "check.hpp"
#include "fixtures.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace oa;
using namespace oa::ui::hud;

namespace {

void features() {
    // Only the indestructible features that cannot be reclaimed are drawn.
    FeatureDef def{};
    def.flags = OA_FEATURE_FLAG_INDESTRUCTIBLE;
    CHECK(megamap_draws_feature(def));
    def.flags = OA_FEATURE_FLAG_INDESTRUCTIBLE | OA_FEATURE_FLAG_RECLAIMABLE;
    CHECK(!megamap_draws_feature(def));
    def.flags = OA_FEATURE_FLAG_RECLAIMABLE;
    CHECK(!megamap_draws_feature(def));
    def.flags = 0;
    CHECK(!megamap_draws_feature(def));
    // The marks of those without a picture: metal, a "Spire" by its
    // description in any case, and the rest.
    std::snprintf(def.description, sizeof def.description, "%s", "SPIRE");
    CHECK(feature_mark_color(def) == feature_mark_spire);
    def.metal = 5.0F;
    CHECK(feature_mark_color(def) == feature_mark_metal);
    def.metal = 0.0F;
    std::snprintf(def.name, sizeof def.name, "%s", "Spire");
    std::snprintf(def.description, sizeof def.description, "%s", "Rock");
    CHECK(feature_mark_color(def) == feature_mark_other);
}

void icon_masks() {
    data::defs::CategoryRegistry registry{};
    data::defs::category_registry_init(&registry);
    for (int index = 0; index < 64; ++index) {
        const std::string name = "CAT" + std::to_string(index);
        CHECK(data::defs::category_registry_ref(&registry, name.c_str()) != 0);
    }
    CHECK(registry.count == 64 && registry.count == registry.capacity);
    const IconLine known{"cAt12", "x.pcx"};
    const auto* found = data::defs::category_registry_find(&registry, "CAT12");
    CHECK(icon_category_mask(registry, known) == found && found != nullptr);
    const IconLine missing{"no-such", "x.pcx"};
    CHECK(icon_category_mask(registry, missing) == nullptr);
    for (int index = 0; index < 70; ++index) {
        const IconLine line{index % 2 == 0 ? "cat3" : "absent", "f.pcx"};
        (void)icon_category_mask(registry, line);
    }
    CHECK(registry.count == 64 && registry.capacity == 64);
    data::defs::category_registry_clear(&registry);
}

void choosing() {
    std::array<uint32_t, 2> air_words{1u << 3, 0};
    std::array<uint32_t, 2> lab_words{(1u << 3) | (1u << 5), 0};
    const data::defs::CategoryMask air{air_words.data(), 2};
    const data::defs::CategoryMask lab{lab_words.data(), 2};
    const std::array<const data::defs::CategoryMask*, 3> masks{nullptr, &air, &lab};
    std::size_t line = 99;
    CHECK(choose_icon(false, 3, masks, line) == IconChoice::nothing);
    CHECK(choose_icon(true, 3, masks, line) == IconChoice::category && line == 1);
    CHECK(choose_icon(true, 5, masks, line) == IconChoice::category && line == 2);
    CHECK(choose_icon(true, 6, masks, line) == IconChoice::unknown);
}

void rings() {
    hud_test::TestWorld w;
    auto& game = w.game();
    for (uint8_t i = 0; i < 16; ++i)
        game.ui_colors[i] = static_cast<uint8_t>(0xb0 + i);
    UnitDef def{};
    def.radar_distance = 1200;
    def.sonar_distance = 100;
    def.radar_distance_jam = 64;
    def.sonar_distance_jam = 0;
    def.flags = OA_UNIT_DEF_FLAG_ANTI_WEAPONS;
    Unit unit{};
    unit.weapons[1].def = oa_ref_from_index(2);
    game.weapon_defs[2].flags = OA_WEAPON_FLAG_INTERCEPTOR;
    game.weapon_defs[2].coverage = 2000;
    std::array<MegamapRing, kMegamapRingLimit> out{};
    // 128, 128, 64, 64, 512: the sonar falls short of its minimum; the
    // interceptor's ring is at its coverage.
    auto count = megamap_rings(*w.world, unit, def, {128, 128, 64, 64, 512}, out);
    CHECK(count == 3 && out[0].radius == 1200 && out[0].color == 0xba);
    CHECK(
        out[1].radius == 64 && out[1].color == 0xbc && out[2].radius == 2000 &&
        out[2].color == 0xbf && !out[2].dotted
    );
    // One ring for each interceptor: one that stockpiles its missiles 512
    // inside its coverage, dotted while it holds a missile.
    unit.weapons[2].def = oa_ref_from_index(3);
    unit.weapons[2].stockpile = 1;
    game.weapon_defs[3].flags = OA_WEAPON_FLAG_INTERCEPTOR | OA_WEAPON_FLAG_STOCKPILE;
    game.weapon_defs[3].coverage = 1600;
    count = megamap_rings(*w.world, unit, def, {128, 128, 64, 64, 512}, out);
    CHECK(count == 4 && out[2].radius == 2000 && !out[2].dotted);
    CHECK(out[3].radius == 1600 - 512 && out[3].dotted);
    // Only above the minimum: 1088 is not above 1088.
    count = megamap_rings(*w.world, unit, def, {128, 128, 64, 64, 1088}, out);
    CHECK(count == 3 && out[2].radius == 2000);
    // A type without anti-weapons draws no interceptor ring.
    def.flags = 0;
    CHECK(megamap_rings(*w.world, unit, def, {128, 128, 64, 64, 512}, out) == 2);
    def.flags = OA_UNIT_DEF_FLAG_ANTI_WEAPONS;
    unit.weapons[2] = {};
    // 3.1c's minimums draw every ring above 0 but the anti-nuke's below 512.
    game.weapon_defs[2].coverage = 400;
    count = megamap_rings(*w.world, unit, def, {0, 0, 0, 0, 512}, out);
    CHECK(count == 3 && out[1].radius == 100);
}

void weapon_rings() {
    hud_test::TestWorld w;
    auto& game = w.game();
    game.ui_colors[6] = 0x77;
    game.gravity = 0x1fdb; // 112 map pixels a second each second
    Unit unit{};
    for (std::size_t slot = 0; slot < 3; ++slot) {
        unit.weapons[slot].def = oa_ref_from_index(static_cast<uint32_t>(4 + slot));
        unit.weapons[slot].flags = OA_UNIT_WEAPON_ENABLED;
    }
    game.weapon_defs[4].range = 300;
    // A ballistic weapon of velocity 250 a second reaches 250^2 / 112 = 558.
    game.weapon_defs[5].range = 900;
    game.weapon_defs[5].flags = OA_WEAPON_FLAG_BALLISTIC;
    game.weapon_defs[5].weapon_velocity = 250 * 65536 / 30;
    CHECK(megamap_weapon_reach(game.weapon_defs[5], game.gravity) == 558);
    game.weapon_defs[6].range = 0;
    std::array<MegamapWeaponRing, 3> out{};
    // The third has no range; the second, then the first.
    auto count = megamap_weapon_rings(*w.world, unit, out);
    CHECK(count == 2 && out[0].radius == 558 && out[0].color == 1);
    CHECK(out[1].radius == 300 && out[1].color == 0x77);
    // A ballistic weapon whose range is shorter keeps its range.
    game.weapon_defs[5].range = 400;
    CHECK(megamap_weapon_reach(game.weapon_defs[5], game.gravity) == 400);
    unit.weapons[0].flags = 0;
    CHECK(megamap_weapon_rings(*w.world, unit, out) == 1);
}

void ring_drawing() {
    // A 20x20 picture inside a 40x40 buffer: a ring round its corner stays in it.
    std::vector<uint8_t> buffer(40 * 40, 0);
    oa::Surface picture{};
    picture.width = 20;
    picture.height = 20;
    picture.pitch = 40;
    picture.pixels = buffer.data() + 10 * 40 + 10;
    picture.clip = {0, 0, 19, 19};
    draw_megamap_ring(picture, 2, 2, 15, 7, false, 0);
    int inside = 0, outside = 0;
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 40; ++x)
            if (buffer[static_cast<std::size_t>(y * 40 + x)] == 7)
                (x >= 10 && x < 30 && y >= 10 && y < 30 ? inside : outside) += 1;
    CHECK(inside > 0 && outside == 0);
    // A dotted ring draws every other chord, the others on the next blink.
    const auto drawn = [&](bool dotted, int32_t phase) {
        std::fill(buffer.begin(), buffer.end(), uint8_t{0});
        draw_megamap_ring(picture, 10, 10, 8, 9, dotted, phase);
        std::vector<uint8_t> pixels(buffer);
        return pixels;
    };
    const auto whole = drawn(false, 0);
    const auto first = drawn(true, 0);
    const auto second = drawn(true, 1);
    const auto count = [](const std::vector<uint8_t>& pixels) {
        return std::count(pixels.begin(), pixels.end(), uint8_t{9});
    };
    CHECK(count(first) > 0 && count(second) > 0 && first != second);
    CHECK(count(first) < count(whole) && count(second) < count(whole));
    CHECK(drawn(true, 2) == first);
    CHECK(count(drawn(false, 0)) == count(whole));
    std::fill(buffer.begin(), buffer.end(), uint8_t{0});
    draw_megamap_ring(picture, 10, 10, 0, 9, false, 0);
    CHECK(count(buffer) == 0);
}

void blink() {
    Unit unit{};
    // Not hit lately: always drawn.
    CHECK(megamap_icon_shown(unit, true, 0) && megamap_icon_shown(unit, true, 1));
    unit.damage_countdown = 0xf0;
    // Hit lately: drawn on the blink's odd phases only, and always with the flash off.
    CHECK(!megamap_icon_shown(unit, true, 0) && megamap_icon_shown(unit, true, 1));
    CHECK(!megamap_icon_shown(unit, true, 2) && megamap_icon_shown(unit, true, 3));
    CHECK(megamap_icon_shown(unit, false, 0));
}

void shot_marks() {
    WeaponDef weapon{};
    CHECK(megamap_shot_mark(weapon, false) == ShotMark::dot);
    CHECK(megamap_shot_mark(weapon, true) == ShotMark::none);
    weapon.flags = OA_WEAPON_FLAG_CRUISE;
    CHECK(megamap_shot_mark(weapon, false) == ShotMark::dot);
    weapon.flags = OA_WEAPON_FLAG_CRUISE | OA_WEAPON_FLAG_TARGETABLE;
    CHECK(megamap_shot_mark(weapon, false) == ShotMark::icon);
    weapon.flags = OA_WEAPON_FLAG_INTERCEPTOR;
    CHECK(megamap_shot_mark(weapon, false) == ShotMark::icon);
}

} // namespace

int main() {
    features();
    icon_masks();
    choosing();
    rings();
    weapon_rings();
    ring_drawing();
    blink();
    shot_marks();
    std::puts("ui-hud-megamap-test: ok");
    return 0;
}
