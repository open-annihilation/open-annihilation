// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit definitions: copyright, orders, yards, weapons and both installed sets.
#include "oa/kingdoms/data/defs_units.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

namespace units = oa::kingdoms::data::defs_units;
namespace movement = oa::kingdoms::data::defs_movement;
namespace sides = oa::kingdoms::data::defs_sides;

using oa::kingdoms::KingdomsUnitDef;
using units::BehaviorKind;
using units::LoadContext;
using units::LoadedUnit;
using units::ShowRange;
using units::UnitSet;
using units::UnitTable;

// A unit file's copyright sentence; the company's name is written as bytes.
constexpr char kCopyright[] =
    "Copyright 1999 "
    "\x48\x75\x6d\x6f\x6e\x67\x6f\x75\x73\x20\x45\x6e\x74\x65\x72\x74\x61\x69\x6e\x6d\x65\x6e\x74"
    ". All rights reserved.";
constexpr double kTick = 1.0 / 30.0;
// Least byte first: 9e 96 cf 57 4b 10 43 3f.
constexpr double kGuided = 0x1.3104b57cf969ep-11;
static_assert(std::bit_cast<uint64_t>(kGuided) == 0x3f43104b57cf969eu);
constexpr uint32_t kGuided180 = 0x3dd67750u;
constexpr uint32_t kGuided120 = 0x3d8efa35u;
// Standing orders on, and a missing self-destruct countdown stored as 2.
constexpr uint32_t kStandingCaps = OA_KINGDOMS_CAP_MOBILE_STAND | OA_KINGDOMS_CAP_FIRE_STAND |
                                   OA_KINGDOMS_CAP_UNIT_STAND | (2u << 21);

uint32_t bits_of(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

void expect_u32(const char* label, uint32_t got, uint32_t want) {
    if (got != want)
        std::fprintf(stderr, "%s got %#x want %#x\n", label, got, want);
    OA_CHECK(got == want);
}

void expect_i32(const char* label, int32_t got, int32_t want) {
    if (got != want)
        std::fprintf(stderr, "%s got %d want %d\n", label, got, want);
    OA_CHECK(got == want);
}

bool load_one(
    const std::string& text, const char* stem, UnitTable* table, const LoadContext* context
) {
    return units::load_text(
        text.data(), static_cast<uint32_t>(text.size()), stem, table, context, nullptr
    );
}

std::string info_file(const std::string& body) {
    return std::string("[UNITINFO]\n{\nCopyright=") + kCopyright + ";\n" + body + "\n}\n";
}

std::string file_with(const std::string& body, const std::string& extra) {
    return info_file(body) + extra;
}

std::string info_inside(const std::string& body, const std::string& nested) {
    return std::string("[UNITINFO]\n{\nCopyright=") + kCopyright + ";\n" + body + "\n" + nested +
           "}\n";
}

const LoadedUnit* only_unit(const UnitTable& table) {
    OA_CHECK(table.units.size() == 2);
    if (table.units.size() != 2)
        return nullptr;
    OA_CHECK(std::strcmp(table.units[0].def.unitname, "None") == 0);
    OA_CHECK(table.units[0].def.id == 0);
    OA_CHECK((table.units[0].def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) != 0);
    return &table.units[1];
}

void mobile(std::string* body) {
    *body += "bmcode=1;\nturnrate=1;\nbrakerate=1;\n";
}

void empty_and_broken_text() {
    UnitTable table;
    table.units.resize(1);
    OA_CHECK(!units::load_text(nullptr, 0, "x", &table, nullptr, nullptr));
    OA_CHECK(table.units.empty());
    OA_CHECK(!units::load_text("", 0, "x", &table, nullptr, nullptr));
    const char broken[] = "[UNITINFO]\n{\nunitname\n}\n";
    OA_CHECK(!load_one(broken, "bad", &table, nullptr));
    OA_CHECK(table.units.empty());
    OA_CHECK(!units::load_text(broken, sizeof broken - 1, "bad", nullptr, nullptr, nullptr));
}

void copyright_and_version() {
    UnitTable table;
    OA_CHECK(load_one(info_file("unitname=Alpha;\n"), "alpha", &table, nullptr));
    const LoadedUnit* unit = only_unit(table);
    if (unit == nullptr)
        return;
    OA_CHECK(std::strcmp(unit->def.unitname, "Alpha") == 0);
    OA_CHECK(unit->def.id == 1);
    OA_CHECK(unit->stem == "alpha");
    OA_CHECK((unit->def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) != 0);
    OA_CHECK(unit->def.file_token == 0);

    const char village[] = "[UNITINFO]\n{\nunitname=Village;\n}\n";
    OA_CHECK(load_one(village, "village", &table, nullptr));
    OA_CHECK(table.units.size() == 1);
    OA_CHECK(std::strcmp(table.units[0].def.unitname, "None") == 0);

    std::string wrong_year = info_file("unitname=Nope;\n");
    const auto year = wrong_year.find("1999");
    OA_CHECK(year != std::string::npos);
    wrong_year.replace(year, 4, "NOPE");
    OA_CHECK(load_one(wrong_year, "nope", &table, nullptr));
    const LoadedUnit* kept = only_unit(table);
    if (kept != nullptr)
        OA_CHECK(std::strcmp(kept->def.unitname, "Nope") == 0);

    std::string wrong = info_file("unitname=Nope;\n");
    const auto word = wrong.find("\x48\x75\x6d\x6f\x6e\x67\x6f\x75\x73");
    OA_CHECK(word != std::string::npos);
    wrong.replace(word, 9, "SomebodyX");
    OA_CHECK(load_one(wrong, "nope", &table, nullptr));
    OA_CHECK(table.units.size() == 1);

    std::string newer = info_file("Version=2;\nunitname=New;\n");
    OA_CHECK(load_one(newer, "new", &table, nullptr));
    OA_CHECK(table.units.size() == 1);

    const char bare[] = "unitname=Bare;\n";
    OA_CHECK(load_one(bare, "bare", &table, nullptr));
    OA_CHECK(table.units.size() == 1);
}

void defaults_of_a_mobile_unit() {
    std::string body = "unitname=Walker;\nname=Walker;\ndescription=A walker;\n";
    mobile(&body);
    UnitTable table;
    OA_CHECK(load_one(info_file(body), "walker", &table, nullptr));
    const LoadedUnit* unit = only_unit(table);
    if (unit == nullptr)
        return;
    const KingdomsUnitDef& def = unit->def;
    expect_u32("trait", def.trait_flags, 0x0080002au);
    expect_u32("capability", def.capability_flags, kStandingCaps);
    expect_u32("special", def.special_flags, 0);
    OA_CHECK(def.bmcode == 1);
    OA_CHECK(def.experience == 0x29a);
    OA_CHECK(def.total_allowed == 0xffffffffu);
    OA_CHECK(def.road_multiplier == 0x13333);
    OA_CHECK(def.water_multiplier == 0x10000);
    OA_CHECK(def.damage_modifier == 0x10000);
    OA_CHECK(def.build_time == 100.0f);
    OA_CHECK(def.build_cost == 100.0f);
    expect_u32("rate", bits_of(def.build_rate), bits_of(0.01f));
    OA_CHECK(std::strcmp(def.body_type, "default") == 0);
    OA_CHECK(unit->assets.sound_class == "unit_default");
    OA_CHECK(unit->assets.bad_primary == "none");
    OA_CHECK(unit->assets.categories.size() == 1 && unit->assets.categories[0] == "ALL");
    OA_CHECK(def.object_name == units::named_asset);
    OA_CHECK(def.object_name_length == 0 && def.object_name_capacity == 1);
    OA_CHECK(def.blood_1 == 0xffff0000u && def.blood_2 == 0xffff0000u);
    OA_CHECK(def.pitch_scale == 0x8000 && def.bank_scale == 0x8000);
    OA_CHECK(def.speed_byte == 0xff);
    OA_CHECK(def.adjust_armor.kind == 1 && def.adjust_armor.adjustment == 1.0f);
    OA_CHECK(def.adjust_joy.kind == 0 && def.adjust_attack.radius == 0);
    OA_CHECK(def.weapon_1 == 0 && def.explode_as == 0 && def.self_destruct_as == 0);
    OA_CHECK(table.weapons.empty());
}

void standing_orders() {
    const uint32_t want[] = {0x00800000u, 0x00800018u, 0x00800029u, 0x0080002au};
    for (int order = 0; order < 4; ++order) {
        std::string body = "unitname=Stand;\nstandingunitorder=" + std::to_string(order) + ";\n";
        mobile(&body);
        UnitTable table;
        OA_CHECK(load_one(info_file(body), "stand", &table, nullptr));
        const LoadedUnit* unit = only_unit(table);
        if (unit == nullptr)
            return;
        expect_u32("standing", unit->def.trait_flags, want[order]);
        expect_u32("caps", unit->def.capability_flags, kStandingCaps);
    }
}

void speed_pitch_and_build() {
    std::string body = "unitname=Pace;\nmaxvelocity=1;\n";
    mobile(&body);
    UnitTable table;
    OA_CHECK(load_one(info_file(body), "pace", &table, nullptr));
    const LoadedUnit* pace = only_unit(table);
    if (pace == nullptr)
        return;
    OA_CHECK(pace->def.max_velocity == 65536);
    OA_CHECK(pace->def.speed_byte == 6);
    OA_CHECK(pace->def.pitch_scale == 0x8000);

    struct PaceRow {
        const char* velocity{};
        int32_t fixed{};
        uint8_t byte{};
    };

    const PaceRow rows[] = {
        {"0.00002", 1, 1},
        {"0.00008", 5, 1},
        {"0.0001", 6, 255},
        {"0.00013", 8, 1},
        {"0.0003", 19, 255},
        {"1.3", 85196, 5},
        {"27000", 1769472000, 1},
        {"27307", 1789591552, 1},
        {"30000", 1966080000, 1},
    };
    for (const PaceRow& row : rows) {
        std::string paced = "unitname=Pace;\nmaxvelocity=" + std::string(row.velocity) + ";\n";
        mobile(&paced);
        OA_CHECK(load_one(info_file(paced), "pace", &table, nullptr));
        const LoadedUnit* unit = only_unit(table);
        if (unit == nullptr)
            return;
        OA_CHECK(unit->def.max_velocity == row.fixed);
        OA_CHECK(unit->def.speed_byte == row.byte);
    }

    body = "unitname=Fly;\nmaxvelocity=1;\ncanfly=1;\n";
    mobile(&body);
    OA_CHECK(load_one(info_file(body), "fly", &table, nullptr));
    const LoadedUnit* fly = only_unit(table);
    if (fly == nullptr)
        return;
    OA_CHECK(fly->def.speed_byte == 0xff);
    OA_CHECK(fly->def.pitch_scale == 0);
    OA_CHECK((fly->def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0);

    body = "unitname=Cheap;\nbuildtime=0;\nbuildcost=-4;\nbmcode=0;\n";
    OA_CHECK(load_one(info_file(body), "cheap", &table, nullptr));
    const LoadedUnit* cheap = only_unit(table);
    if (cheap == nullptr)
        return;
    OA_CHECK(cheap->def.build_time == 100.0f && cheap->def.build_cost == 100.0f);
    OA_CHECK(cheap->def.bmcode == 0);
    expect_u32(
        "special",
        cheap->def.special_flags,
        OA_KINGDOMS_SPECIAL_CANT_STONE | OA_KINGDOMS_SPECIAL_CANT_FREEZE
    );
    OA_CHECK((cheap->def.capability_flags & OA_KINGDOMS_CAP_CANT_CAPTURE) != 0);
}

void cloak_and_range_display() {
    std::string body = "unitname=Hide;\ncloakcost=1;\nbmcode=0;\n";
    UnitTable table;
    OA_CHECK(load_one(info_file(body), "hide", &table, nullptr));
    const LoadedUnit* hide = only_unit(table);
    if (hide == nullptr)
        return;
    const double once = 1.0 * kTick;
    expect_u32("cloak", bits_of(hide->def.cloak_cost), bits_of(static_cast<float>(once)));
    expect_u32(
        "moving", bits_of(hide->def.cloak_cost_moving), bits_of(static_cast<float>(once * kTick))
    );
    OA_CHECK(hide->def.min_cloak_distance == 0x50);

    body = "unitname=Far;\ncloakcost=30;\ncloakcostmoving=60;\nmincloakdistance=4;\nbmcode=0;\n";
    OA_CHECK(load_one(info_file(body), "far", &table, nullptr));
    const LoadedUnit* far = only_unit(table);
    if (far == nullptr)
        return;
    OA_CHECK(far->def.cloak_cost == 1.0f);
    expect_u32(
        "far", bits_of(far->def.cloak_cost_moving), bits_of(static_cast<float>(60.0 * kTick))
    );
    OA_CHECK(far->def.min_cloak_distance == 4);

    body = "unitname=Show;\nbmcode=0;\nshowrangeattrib=Joy;\n";
    OA_CHECK(load_one(info_file(body), "show", &table, nullptr));
    OA_CHECK(only_unit(table)->def.show_range == 0);
    body = "unitname=Show;\nbmcode=0;\nshowrangeattrib=joy;\n";
    OA_CHECK(load_one(info_file(body), "show", &table, nullptr));
    const LoadedUnit* joy = only_unit(table);
    OA_CHECK(joy->assets.show_range == ShowRange::joy);
    OA_CHECK(joy->def.show_range == static_cast<uint32_t>(offsetof(KingdomsUnitDef, adjust_joy)));
    body = "unitname=Show;\nbmcode=0;\nshowrangeattrib=armor;\n";
    OA_CHECK(load_one(info_file(body), "show", &table, nullptr));
    OA_CHECK(only_unit(table)->assets.show_range == ShowRange::armor);
    body = "unitname=Show;\nbmcode=0;\nshowrangeattrib=attack;\n";
    OA_CHECK(load_one(info_file(body), "show", &table, nullptr));
    OA_CHECK(only_unit(table)->assets.show_range == ShowRange::attack);
}

void yard_marks() {
    std::string body = "unitname=Yard;\nbmcode=0;\nFootPrintX=2;\nFootPrintZ=2;\nYardMap=y.Xo;\n";
    UnitTable table;
    OA_CHECK(load_one(info_file(body), "yard", &table, nullptr));
    const LoadedUnit* yard = only_unit(table);
    if (yard == nullptr)
        return;
    OA_CHECK(yard->def.footprint_x == 2 && yard->def.footprint_z == 2);
    OA_CHECK(yard->def.yard == units::named_asset);
    OA_CHECK(yard->assets.yard.size() == 4);
    OA_CHECK(yard->assets.yard[0] == 0x29);
    OA_CHECK(yard->assets.yard[1] == 0);
    OA_CHECK(yard->assets.yard[2] == 0x2f && yard->assets.yard[3] == 0x2f);
    OA_CHECK(yard->def.transported_size == 4);

    body = "unitname=Solid;\nbmcode=0;\nFootPrintX=1;\nFootPrintZ=2;\nYardMap=S;\n";
    OA_CHECK(load_one(info_file(body), "solid", &table, nullptr));
    const LoadedUnit* solid = only_unit(table);
    OA_CHECK(solid->assets.yard.size() == 2);
    OA_CHECK(solid->assets.yard[0] == 0x8f && solid->assets.yard[1] == 0x8f);
    OA_CHECK((solid->def.capability_flags & OA_KINGDOMS_CAP_YARD_SOLID) != 0);

    body = "unitname=Roll;\nbmcode=1;\nturnrate=0;\nFootPrintX=2;\nFootPrintZ=1;\nYardMap=.;\n";
    OA_CHECK(load_one(info_file(body), "roll", &table, nullptr));
    const LoadedUnit* roll = only_unit(table);
    OA_CHECK(roll->def.bmcode == 0);
    OA_CHECK(roll->assets.yard.size() == 2);
    OA_CHECK(roll->assets.yard[0] == 0x29 && roll->assets.yard[1] == 0x29);
}

void auras_and_categories() {
    const char extra[] =
        "[AdjustArmor]\n{Adjustment=1.5;\nRadius=4;\nEdgeEffectiveness=0.25;\nAffectsEnemy=3;\n}\n"
        "[AdjustJoy]\n{Adjustment=2;\nRadius=8;\n}\n";
    std::string body = "unitname=Aura;\nbmcode=0;\ncategory=ARA Monarch;\nDamageCategory=Core;\n";
    UnitTable table;
    OA_CHECK(load_one(info_inside(body, extra), "aura", &table, nullptr));
    const LoadedUnit* aura = only_unit(table);
    if (aura == nullptr)
        return;
    OA_CHECK(aura->def.adjust_armor.adjustment == 1.5f);
    OA_CHECK(aura->def.adjust_armor.radius == 4);
    OA_CHECK(aura->def.adjust_armor.edge_effectiveness == 0.25f);
    OA_CHECK(aura->def.adjust_armor.affects_enemy == 1);
    OA_CHECK(aura->def.adjust_armor.kind == 1);
    OA_CHECK(aura->def.adjust_joy.adjustment == 2.0f && aura->def.adjust_joy.kind == 0);
    OA_CHECK(aura->def.adjust_attack.adjustment == 1.0f);
    OA_CHECK(aura->assets.categories.size() == 3);
    OA_CHECK(aura->assets.categories[0] == "ARA" && aura->assets.categories[2] == "ALL");
    const std::string folded = "core";
    const uint32_t hash = oa::formats::tdf::buffer_hash(
        reinterpret_cast<const uint8_t*>(folded.data()), static_cast<int32_t>(folded.size())
    );
    OA_CHECK(aura->def.damage_category == hash);
    OA_CHECK(aura->assets.damage_category == "Core");

    const char top[] = "[AdjustArmor]\n{Adjustment=9;\nRadius=9;\nEdgeEffectiveness=0.5;\n}\n";
    OA_CHECK(load_one(file_with("unitname=Top;\nbmcode=0;\n", top), "top", &table, nullptr));
    const LoadedUnit* ignored = only_unit(table);
    if (ignored == nullptr)
        return;
    OA_CHECK(ignored->def.adjust_armor.adjustment == 1.0f);
    OA_CHECK(ignored->def.adjust_armor.radius == 0);
    OA_CHECK(ignored->def.adjust_armor.edge_effectiveness == 0.0f);
    OA_CHECK(ignored->def.adjust_armor.kind == 1);
}

void one_weapon(const char* kind_text, BehaviorKind kind) {
    const std::string extra = std::string("[WEAPON1]\n{\nname=Shot;\ntype=") + kind_text +
                              ";\nrange=0;\nreloadtime=1.5;\nweaponvelocity=0;\n"
                              "[DAMAGE]\n{default=10;\n}\n}\n";
    UnitTable table;
    OA_CHECK(load_one(file_with("unitname=Gun;\nbmcode=0;\n", extra), "gun", &table, nullptr));
    const LoadedUnit* gun = only_unit(table);
    if (gun == nullptr)
        return;
    OA_CHECK(gun->def.weapon_1 == 1 && gun->def.weapon_2 == 0);
    OA_CHECK((gun->def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0);
    OA_CHECK((gun->def.capability_flags & OA_KINGDOMS_CAP_WEAPON1) != 0);
    OA_CHECK(gun->assets.mission == "Guard_NoMove");
    OA_CHECK(table.weapons.size() == 1);
    const auto& weapon = table.weapons[0];
    OA_CHECK(std::strcmp(weapon.weapon.name, "Shot") == 0);
    OA_CHECK(weapon.weapon.range == 2);
    OA_CHECK(weapon.weapon.reload_time == 45);
    OA_CHECK(weapon.weapon.switch_reload_time == 45);
    OA_CHECK(weapon.weapon.damage_default == 10);
    OA_CHECK(weapon.weapon.damage == 0);
    OA_CHECK(weapon.assets.kind == kind);
    OA_CHECK(weapon.weapon.behavior == (kind == BehaviorKind::unset ? 0u : units::named_asset));
    OA_CHECK(weapon.weapon.velocity_step == 1 && weapon.weapon.velocity_divisor == 1);
    OA_CHECK(
        (weapon.weapon.flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK) == OA_KINGDOMS_WEAPON_DAMAGE_DEFAULT
    );
}

// Both the travelling spell and its bolt use the same animation and impact times.
void expect_area_spell(const units::WeaponAssets& assets) {
    const auto& wave = assets.remote;
    const auto& bolt = assets.bolt;
    OA_CHECK(wave.shot_art == bolt.shot_art);
    OA_CHECK(wave.sprite_count == bolt.sprite_count);
    OA_CHECK(wave.ring_count == bolt.ring_count);
    OA_CHECK(wave.ring_duration == bolt.ring_duration);
    OA_CHECK(wave.ring_delay == bolt.ring_delay);
    OA_CHECK(wave.buildup_time == bolt.buildup_time);
    OA_CHECK(wave.decay_time == bolt.decay_time);
}

void weapon_kinds() {
    one_weapon("Melee", BehaviorKind::melee);
    one_weapon("Ballistic", BehaviorKind::ballistic);
    one_weapon("Nope", BehaviorKind::unset);
    one_weapon("Line of Sight", BehaviorKind::line_other);

    const char dropped[] =
        "[WEAPON1]\n{name=Drop;\ntype=Ballistic;\nsubtype=Dropped;\nlobpreferred=1;\n"
        "gravityadjustment=0.5;\nweaponvelocity=30;\ndamagetype=fire;\nlightmap=medium;\n"
        "waterweapon=1;\nsoundhit=hit;\n[DAMAGE]\n{default=8;\nARMOR=1.5;\n}\n}\n";
    UnitTable table;
    OA_CHECK(load_one(
        file_with("unitname=Drop;\nbmcode=1;\nturnrate=1;\nbrakerate=1;\n", dropped),
        "drop",
        &table,
        nullptr
    ));
    const auto& drop = table.weapons[0];
    OA_CHECK(drop.assets.kind == BehaviorKind::dropped);
    OA_CHECK(drop.assets.ballistic.lob_preferred == 1);
    OA_CHECK(drop.assets.ballistic.gravity_adjustment == 0.5f);
    OA_CHECK(drop.weapon.damage_default == 8);
    OA_CHECK(drop.weapon.damage == units::named_asset);
    OA_CHECK(drop.assets.damage.size() == 1);
    OA_CHECK(drop.assets.damage[0].name == "armor" && drop.assets.damage[0].damage == 12);
    OA_CHECK(drop.weapon.lightmap == 1);
    OA_CHECK(
        (drop.weapon.flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK) == OA_KINGDOMS_WEAPON_DAMAGE_FIRE
    );
    OA_CHECK((drop.weapon.flags & OA_KINGDOMS_WEAPON_WATER) != 0);
    OA_CHECK(drop.weapon.sound_hit == OA_KINGDOMS_SOUND_NONE);
    OA_CHECK(drop.assets.sound_hit == "hit");
    OA_CHECK(drop.weapon.velocity_divisor != 0);

    const char bolt[] =
        "[WEAPON1]\n{name=Bolt;\ntype=Line of Sight;\nsubtype=lightning;\ninnercolor=1 2 3;\n"
        "hweffect=spark;\n}\n";
    LoadContext hardware;
    hardware.hardware_lightning = true;
    OA_CHECK(load_one(file_with("unitname=Bolt;\nbmcode=0;\n", bolt), "bolt", &table, &hardware));
    OA_CHECK(table.weapons[0].assets.kind == BehaviorKind::lightning);
    OA_CHECK(table.weapons[0].assets.lightning.bolt_count == 2);
    OA_CHECK(table.weapons[0].assets.lightning.jagginess == 0xb);
    OA_CHECK(table.weapons[0].assets.lightning.inner_color == 0xff010203u);
    OA_CHECK(std::strcmp(table.weapons[0].assets.lightning.hardware_effect, "spark") == 0);

    const char saturated[] = "[WEAPON1]\n{name=Wide;\ntype=Line of Sight;\nsubtype=lightning;\n"
                             "innercolor=4294967296 0 0;\n}\n";
    OA_CHECK(
        load_one(file_with("unitname=Wide;\nbmcode=0;\n", saturated), "wide", &table, nullptr)
    );
    OA_CHECK(table.weapons[0].assets.lightning.inner_color == 0xffff0000u);

    const char flame[] =
        "[WEAPON1]\n{name=Flame;\ntype=Line of Sight;\nsubtype=bluefire;\nemittime=4;\n}\n";
    OA_CHECK(load_one(file_with("unitname=Flame;\nbmcode=0;\n", flame), "flame", &table, nullptr));
    OA_CHECK(table.weapons[0].assets.kind == BehaviorKind::bluefire);
    OA_CHECK(
        table.weapons[0].assets.flame.kind == 1 && table.weapons[0].assets.flame.emit_time == 4
    );

    const char remote[] =
        "[WEAPON1]\n{name=Wave;\ntype=Remote Effect;\nringcount=0;\nringdelay=0.3;\n"
        "radiusart0=ring;\nBuildupTime=1;\n}\n"
        "[EXPLODEAS]\n{name=Die;\ntype=Ballistic;\n[DAMAGE]\n{default=3;\n}\n}\n"
        "[SELFDESTRUCTAS]\n{name=Boom;\ntype=Melee;\n}\n";
    OA_CHECK(load_one(file_with("unitname=Wave;\nbmcode=0;\n", remote), "wave", &table, nullptr));
    const LoadedUnit* wave = only_unit(table);
    OA_CHECK(wave->def.explode_as == 2 && wave->def.self_destruct_as == 3);
    OA_CHECK(table.weapons[0].assets.kind == BehaviorKind::remote_other);
    OA_CHECK(table.weapons[0].assets.remote.ring_count == 1);
    OA_CHECK(table.weapons[0].assets.remote.ring_delay == 9);
    OA_CHECK(table.weapons[0].assets.remote.buildup_time == 30);
    OA_CHECK(table.weapons[0].assets.radius_art.size() == 1);
    OA_CHECK(std::strcmp(table.weapons[1].weapon.name, "Die") == 0);
    OA_CHECK(std::strcmp(table.weapons[2].weapon.name, "Boom") == 0);

    const char hail[] =
        "[WEAPON1]\n{name=Hail;\ntype=Remote Effect;\nsubtype=hailstorm;\nduration=2;\n"
        "particlespersecond=5;\n}\n";
    OA_CHECK(load_one(file_with("unitname=Hail;\nbmcode=0;\n", hail), "hail", &table, nullptr));
    OA_CHECK(table.weapons[0].assets.kind == BehaviorKind::hail);
    OA_CHECK(table.weapons[0].assets.hail.duration == 60);
    OA_CHECK(table.weapons[0].assets.hail.particles_per_second == 5);

    const char guided[] = "[WEAPON1]\n{name=Seek;\ntype=Guided;\nturnrate=180;\nswitchreloadtime=2;"
                          "\nreloadtime=1;\n}\n";
    OA_CHECK(load_one(file_with("unitname=Seek;\nbmcode=0;\n", guided), "seek", &table, nullptr));
    OA_CHECK(table.weapons[0].assets.kind == BehaviorKind::guided);
    OA_CHECK(table.weapons[0].weapon.turn_rate == 6);
    OA_CHECK(table.weapons[0].weapon.reload_time == 30);
    OA_CHECK(table.weapons[0].weapon.switch_reload_time == 60);
    expect_u32("guided", bits_of(table.weapons[0].assets.guided.guided_turn), kGuided180);

    const char wander[] =
        "[WEAPON1]\n{name=Wind;\ntype=Wandering;\nwanderstartart=start;\nduration=0.5;\n"
        "maxvariation=3;\n}\n";
    OA_CHECK(load_one(file_with("unitname=Wind;\nbmcode=0;\n", wander), "wind", &table, nullptr));
    OA_CHECK(table.weapons[0].assets.kind == BehaviorKind::wandering);
    OA_CHECK(table.weapons[0].assets.wander_start == "start");
    OA_CHECK(table.weapons[0].assets.wandering.wander_start_art == units::named_asset);
    OA_CHECK(table.weapons[0].assets.wandering.wander_duration == 15);
    OA_CHECK(table.weapons[0].assets.wandering.max_variation == 3);

    const char mind[] =
        "[WEAPON1]\n{name=Mind;\ntype=Remote Effect;\nsubtype=mindcontrol;\nshoweffect=0;\n}\n";
    OA_CHECK(load_one(file_with("unitname=Mind;\nbmcode=0;\n", mind), "mind", &table, nullptr));
    OA_CHECK(table.weapons[0].assets.kind == BehaviorKind::remote_mind);
    expect_area_spell(table.weapons[0].assets);
    OA_CHECK(table.weapons[0].assets.bolt.show_effect == 0);
    OA_CHECK(table.weapons[0].assets.bolt.bolt_count == 2);
}

void side_and_movement() {
    const char move_text[] =
        "[CLASS0]\n{name=GROUND2;\nfootprintx=3;\nfootprintz=4;\nmaxwaterdepth=20;\n"
        "minwaterdepth=-5;\nbadmaxwaterdepth=9;\nbadminwaterdepth=-8;\nmaxslope=30;\n"
        "maxwaterslope=40;\n}\n";
    movement::MovementTable moves;
    OA_CHECK(movement::load_text(move_text, sizeof move_text - 1, &moves, nullptr));
    oa::kingdoms::KingdomsSide side{};
    std::memcpy(side.nameprefix, "ARA", 3);
    LoadContext context;
    context.movement = &moves;
    context.sides = &side;
    context.side_count = 1;
    UnitTable table;
    const std::string text = std::string("[UNITINFO]\n{\nCopyright=") + kCopyright +
                             ";\n"
                             "unitname=Side;\nside=ara;\nmovementclass=ground2;\nbmcode=0;\n"
                             "FootPrintX=9;\nFootPrintZ=9;\n}\n";
    OA_CHECK(load_one(text, "side", &table, &context));
    const LoadedUnit* unit = only_unit(table);
    if (unit == nullptr)
        return;
    OA_CHECK(unit->def.side == 1);
    OA_CHECK(unit->def.movement_class == 1);
    OA_CHECK(unit->def.footprint_x == 3 && unit->def.footprint_z == 4);
    OA_CHECK(unit->def.max_water_depth == 20 && unit->def.min_water_depth == -5);
    OA_CHECK(unit->def.bad_max_water_depth == 9 && unit->def.bad_min_water_depth == -8);
    OA_CHECK(unit->def.max_slope == 30 && unit->def.max_water_slope == 40);
    OA_CHECK(unit->def.transported_size == 12);
    OA_CHECK(unit->assets.yard.size() == 12);
}

void hostile_numbers() {
    const std::string huge =
        info_file("unitname=Huge;\nbmcode=0;\nFootPrintX=30000;\nFootPrintZ=30000;\n") +
        "[WEAPON1]\n{name=A;\nreloadtime=1e300;\nweaponvelocity=1e300;\nturnrate=1e300;\n"
        "nimbustime=1e300;\nshakeduration=1e300;\n"
        "[DAMAGE]\n{default=65535;\narmor=1e300;\n}\n}\n"
        "[WEAPON2]\n{name=B;\ntype=Melee;\n}\n"
        "[WEAPON3]\n{name=C;\ntype=Melee;\n}\n"
        "[EXPLODEAS]\n{name=D;\ntype=Melee;\n}\n"
        "[SELFDESTRUCTAS]\n{name=E;\ntype=Melee;\n}\n";
    UnitTable table;
    OA_CHECK(load_one(huge, "huge", &table, nullptr));
    const LoadedUnit* unit = only_unit(table);
    if (unit == nullptr)
        return;
    OA_CHECK(unit->def.footprint_x == 30000 && unit->def.footprint_z == 30000);
    OA_CHECK(unit->assets.yard.empty());
    OA_CHECK(unit->def.yard == 0);
    OA_CHECK(table.weapons.size() == 5);
    OA_CHECK(unit->def.weapon_1 == 1 && unit->def.weapon_2 == 2 && unit->def.weapon_3 == 3);
    OA_CHECK(unit->def.explode_as == 4 && unit->def.self_destruct_as == 5);
    const auto& shot = table.weapons[0];
    OA_CHECK(shot.weapon.reload_time == 0);
    OA_CHECK(shot.weapon.turn_rate == 0);
    OA_CHECK(shot.weapon.nimbus_time == 0);
    OA_CHECK(shot.weapon.shake_duration == 0);
    OA_CHECK(shot.weapon.velocity_step == 1 && shot.weapon.velocity_divisor == 1);
    OA_CHECK(shot.weapon.damage_default == 65535);
    OA_CHECK(shot.assets.damage.size() == 1);
    if (!shot.assets.damage.empty())
        OA_CHECK(shot.assets.damage[0].damage == 0);

    const std::string rolling = info_file(
        "unitname=Roll;\nbmcode=1;\nturnrate=1;\nbrakerate=1;\n"
        "FootPrintX=30000;\nFootPrintZ=30000;\n"
    );
    OA_CHECK(load_one(rolling, "roll", &table, nullptr));
    const LoadedUnit* mobile = only_unit(table);
    if (mobile == nullptr)
        return;
    OA_CHECK(mobile->assets.yard.empty());
    OA_CHECK(mobile->def.yard == 0);

    const auto edges = [](int32_t cells, int32_t min_x, int32_t max_x) {
        const std::string text = info_file(
            "unitname=Wide;\nbmcode=0;\nFootPrintX=" + std::to_string(cells) +
            ";\nFootPrintZ=" + std::to_string(cells) + ";\n"
        );
        UnitTable edges_table;
        OA_CHECK(load_one(text, "wide", &edges_table, nullptr));
        const LoadedUnit* wide = only_unit(edges_table);
        if (wide == nullptr)
            return;
        expect_i32("min", wide->def.extent_min_x, min_x);
        expect_i32("max", wide->def.extent_max_x, max_x);
    };
    expect_i32("huge-min", unit->def.extent_min_x, -696254464);
    expect_i32("huge-max", unit->def.extent_max_x, 696254464);
    edges(2, -1048576, 1048576);
    edges(2048, -1073741824, -1073741824);
    edges(4096, 0, 0);
    edges(30000, -696254464, 696254464);
}

void dropped_middle_unit() {
    const auto folder = std::filesystem::temp_directory_path() / "k211b-units";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "units");
    const auto write = [&](const char* name, const std::string& text) {
        std::ofstream out(folder / "units" / name, std::ios::binary);
        out << text;
    };
    write("a.fbi", info_file("unitname=Alpha;\nbmcode=0;\n"));
    write(
        "b.fbi",
        "[UNITINFO]\n{\nunitname=Bad;\nCopyright=no;\n[WEAPON1]\n{name=Gone;\ntype=Melee;\n}\n}\n"
    );
    write(
        "c.fbi", file_with("unitname=Cee;\nbmcode=0;\n", "[WEAPON1]\n{name=Kept;\ntype=Melee;\n}\n")
    );
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    UnitTable table;
    OA_CHECK(units::load_installed(store, UnitSet::standard, &table, nullptr, nullptr));
    OA_CHECK(table.units.size() == 3);
    if (table.units.size() == 3) {
        OA_CHECK(
            std::strcmp(table.units[1].def.unitname, "Alpha") == 0 && table.units[1].def.id == 1
        );
        OA_CHECK(
            std::strcmp(table.units[2].def.unitname, "Cee") == 0 && table.units[2].def.id == 2
        );
        OA_CHECK(table.units[2].stem == "c");
    }
    OA_CHECK(table.weapons.size() == 1);
    if (!table.weapons.empty())
        OA_CHECK(std::strcmp(table.weapons[0].weapon.name, "Kept") == 0);
    OA_CHECK(units::find_by_unitname(&table, "alpha")->def.id == 1);
    OA_CHECK(units::find_by_stem(&table, "C")->def.id == 2);
    OA_CHECK(units::find_by_unitname(&table, "Bad") == nullptr);
    std::filesystem::remove_all(folder);
}

/// A building without a yard map takes its cells from the map read before it.
void left_over_yard() {
    const auto folder = std::filesystem::temp_directory_path() / "left-over-yard";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "units");
    const auto write = [&](const char* name, const std::string& yard) {
        std::ofstream(folder / "units" / name, std::ios::binary)
            << info_file("unitname=Y;\nbmcode=0;\nFootPrintX=3;\nFootPrintZ=2;\n" + yard);
    };
    write("a.fbi", "");
    write("b.fbi", "YardMap=ooocccooo;\n");
    write("c.fbi", "");
    write("d.fbi", "");
    write("e.fbi", "YardMap=o;\n");
    write("f.fbi", "");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    UnitTable table;
    OA_CHECK(units::load_installed(store, UnitSet::standard, &table, nullptr, nullptr));
    OA_CHECK(table.units.size() == 7);
    if (table.units.size() == 7) {
        using Yard = std::vector<uint8_t>;
        const auto yard = [&](std::size_t unit) { return table.units[unit].assets.yard; };
        OA_CHECK((yard(1) == Yard{0x6f, 0x6f, 0x6f, 0x6f, 0x6f, 0x6f}));
        OA_CHECK((yard(2) == Yard{0x2f, 0x2f, 0x2f, 0x2d, 0x2d, 0x2d}));
        OA_CHECK((yard(3) == Yard{0x2f, 0x2f, 0x2d, 0x2d, 0x2d, 0x2f}));
        OA_CHECK((yard(4) == yard(3)));
        OA_CHECK((yard(6) == yard(1)));
    }
    std::filesystem::remove_all(folder);
}

struct Sample {
    const char* stem{};
    const char* unitname{};
    const char* side{};
    const char* move{};
    int32_t velocity{};
    int speed{};
    int bm{};
    int fly{};
    int commander{};
    float build_time{};
    float build_cost{};
    const char* weapon{};
    const char* type{};
    BehaviorKind kind{};
    int range{};
    int reload{};
    int damage{};
};

constexpr Sample kSamples[] = {
    {"araking",
     "ARAKING",
     "ARA",
     "GROUND2",
     111411,
     3,
     1,
     0,
     1,
     10.0f,
     100000.0f,
     "Lightning",
     "Line of Sight",
     BehaviorKind::lightning,
     250,
     75,
     950},
    {"aracastl",
     "ARACASTL",
     "ARA",
     nullptr,
     0,
     255,
     0,
     0,
     0,
     1522.0f,
     9204.0f,
     nullptr,
     nullptr,
     BehaviorKind::unset,
     0,
     0,
     0},
    {"arafly",
     "arafly",
     "ARA",
     nullptr,
     229376,
     255,
     1,
     1,
     0,
     480.0f,
     2529.0f,
     nullptr,
     nullptr,
     BehaviorKind::unset,
     0,
     0,
     0},
    {"verball",
     "VERBALL",
     "VER",
     nullptr,
     98304,
     255,
     1,
     1,
     0,
     185.0f,
     1611.0f,
     "dropped cannonball of love",
     "Ballistic",
     BehaviorKind::dropped,
     200,
     66,
     1070},
    {"tarkam",
     "TARKAM",
     "TAR",
     "GROUND2",
     104857,
     4,
     1,
     0,
     0,
     348.0f,
     1682.0f,
     "Bite",
     "Melee",
     BehaviorKind::melee,
     500,
     51,
     10},
    {"zonsham",
     "ZONSHAM",
     "ZON",
     "GROUND3",
     85196,
     5,
     1,
     0,
     0,
     905.0f,
     6899.0f,
     "lightning",
     "Line of Sight",
     BehaviorKind::lightning,
     407,
     96,
     626},
    {"lifbird",
     "LIFBIRD",
     "LIF",
     nullptr,
     150732,
     255,
     1,
     1,
     0,
     825.0f,
     100.0f,
     nullptr,
     nullptr,
     BehaviorKind::unset,
     0,
     0,
     0},
    {"arabow",
     "ARABOW",
     "ARA",
     "GROUND2",
     91750,
     4,
     1,
     0,
     0,
     170.0f,
     977.0f,
     "Standard Arrow",
     "ballistic",
     BehaviorKind::ballistic,
     550,
     79,
     476},
    {"zongod",
     "ZONGOD",
     "ZON",
     nullptr,
     294912,
     255,
     1,
     1,
     0,
     36000.0f,
     360000.0f,
     "Hurricane",
     "wandering",
     BehaviorKind::wandering,
     500,
     45,
     7000},
    {"zonorc",
     "ZONORC",
     "ZON",
     "GROUND3",
     85196,
     5,
     1,
     0,
     0,
     195.0f,
     1397.0f,
     "South Paw Sally",
     "Melee",
     BehaviorKind::melee,
     300,
     52,
     999},
    {"aracan",
     "ARACAN",
     "ARA",
     "GROUND4",
     36044,
     9,
     1,
     0,
     0,
     285.0f,
     2009.0f,
     "Cannon",
     "Ballistic",
     BehaviorKind::ballistic,
     600,
     135,
     2000},
    {"monboar",
     "MONBOAR",
     "MON",
     "GROUND2",
     196608,
     2,
     1,
     0,
     0,
     825.0f,
     10.0f,
     "Tusks",
     "Melee",
     BehaviorKind::melee,
     300,
     48,
     305},
    {"verpill",
     "verpill",
     "VER",
     nullptr,
     0,
     255,
     0,
     0,
     0,
     1899.0f,
     3008.0f,
     nullptr,
     nullptr,
     BehaviorKind::unset,
     0,
     0,
     0},
    {"aragren",
     "ARAGREN",
     "ARA",
     "GROUND2",
     131072,
     3,
     1,
     0,
     0,
     377.0f,
     2874.0f,
     "Explosive",
     "Ballistic",
     BehaviorKind::ballistic,
     503,
     57,
     1003},
    {"tarspout",
     "TARSPOUT",
     "TAR",
     "GROUND3",
     78643,
     5,
     1,
     0,
     0,
     175.0f,
     944.0f,
     "Real fire",
     "Line of Sight",
     BehaviorKind::fire,
     255,
     90,
     610},
    {"zonlode",
     "zonlode",
     "ZON",
     nullptr,
     0,
     255,
     0,
     0,
     0,
     159.0f,
     492.0f,
     nullptr,
     nullptr,
     BehaviorKind::unset,
     0,
     0,
     0},
    {"araarch",
     "ARAARCH",
     "ARA",
     "GROUND2",
     81920,
     5,
     1,
     0,
     0,
     125.0f,
     325.0f,
     "Bow and Arrows",
     "Ballistic",
     BehaviorKind::ballistic,
     450,
     90,
     213},
    {"vergod",
     "VERGOD",
     "VER",
     "HOVER2",
     124518,
     2,
     1,
     0,
     0,
     36000.0f,
     360000.0f,
     "Trident of the Angel",
     "Melee",
     BehaviorKind::melee,
     1000,
     81,
     13500},
    {"tarwitch",
     "TARWITCH",
     "TAR",
     "GROUND2",
     88473,
     4,
     1,
     0,
     0,
     232.0f,
     1403.0f,
     "Tornado",
     "wandering",
     BehaviorKind::wandering,
     150,
     120,
     50},
    {"zongiant",
     "ZONGIANT",
     "ZON",
     "GROUND4",
     52428,
     9,
     1,
     0,
     0,
     425.0f,
     2951.0f,
     "Flying Stones",
     "ballistic",
     BehaviorKind::ballistic,
     900,
     114,
     1269},
};

// One Crusades Balance row, read from that set's installed text.
constexpr Sample kCrusades[] = {
    {"zonsham",
     "ZONSHAM",
     "ZON",
     "GROUND3",
     85196,
     5,
     1,
     0,
     0,
     705.0f,
     4599.0f,
     "lightning",
     "Line of Sight",
     BehaviorKind::lightning,
     407,
     96,
     926},
};

bool prefix_is(const oa::kingdoms::KingdomsSide& side, const char* want) {
    char text[5] = {};
    std::memcpy(text, side.nameprefix, 3);
    return oa::formats::tdf::compare_nocase(text, want) == 0;
}

void expect_sample(
    const UnitTable& table,
    const movement::MovementTable& moves,
    const sides::SideTable& side_table,
    const Sample& sample
) {
    const LoadedUnit* unit = units::find_by_stem(&table, sample.stem);
    if (unit == nullptr) {
        std::fprintf(stderr, "missing %s\n", sample.stem);
        OA_CHECK(unit != nullptr);
        return;
    }
    if (std::strcmp(unit->def.unitname, sample.unitname) != 0)
        std::fprintf(stderr, "%s unitname %s\n", sample.stem, unit->def.unitname);
    OA_CHECK(std::strcmp(unit->def.unitname, sample.unitname) == 0);
    OA_CHECK(unit->def.side >= 1);
    if (unit->def.side >= 1)
        OA_CHECK(prefix_is(side_table.sides[unit->def.side - 1], sample.side));
    expect_i32("velocity", unit->def.max_velocity, sample.velocity);
    OA_CHECK(unit->def.speed_byte == static_cast<uint8_t>(sample.speed));
    OA_CHECK(unit->def.bmcode == static_cast<uint8_t>(sample.bm));
    OA_CHECK(((unit->def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0) == (sample.fly != 0));
    OA_CHECK(
        ((unit->def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0) == (sample.commander != 0)
    );
    OA_CHECK(unit->def.build_time == sample.build_time);
    OA_CHECK(unit->def.build_cost == sample.build_cost);
    expect_u32("rate", bits_of(unit->def.build_rate), bits_of(1.0f / sample.build_time));
    if (sample.move == nullptr) {
        OA_CHECK(unit->def.movement_class == 0);
    } else {
        const int slot = movement::find(&moves, sample.move);
        OA_CHECK(slot >= 0);
        if (slot >= 0) {
            OA_CHECK(unit->def.movement_class == moves.classes[slot].name);
            OA_CHECK(unit->def.footprint_x == moves.classes[slot].footprint_x);
            OA_CHECK(unit->def.footprint_z == moves.classes[slot].footprint_z);
        }
    }
    if (sample.weapon == nullptr) {
        OA_CHECK(unit->def.weapon_1 == 0);
        return;
    }
    OA_CHECK(unit->def.weapon_1 != 0);
    if (unit->def.weapon_1 == 0 || unit->def.weapon_1 > table.weapons.size())
        return;
    const auto& weapon = table.weapons[unit->def.weapon_1 - 1];
    OA_CHECK(std::strcmp(weapon.weapon.name, sample.weapon) == 0);
    OA_CHECK(weapon.assets.kind == sample.kind);
    OA_CHECK(weapon.weapon.range == sample.range);
    OA_CHECK(weapon.weapon.reload_time == static_cast<uint16_t>(sample.reload));
    OA_CHECK(weapon.weapon.damage_default == static_cast<uint16_t>(sample.damage));
}

void installed_sets() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed unit files");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const oa::AssetData move_file = store.read("gamedata/moveinfo.tdf");
    const oa::AssetData side_file = store.read("gamedata/sidedata.tdf");
    movement::MovementTable moves;
    sides::SideTable side_table;
    OA_CHECK(
        movement::load_text(
            reinterpret_cast<const char*>(move_file.bytes.data()),
            static_cast<uint32_t>(move_file.bytes.size()),
            &moves,
            nullptr
        )
    );
    OA_CHECK(
        sides::load_text(
            reinterpret_cast<const char*>(side_file.bytes.data()),
            static_cast<uint32_t>(side_file.bytes.size()),
            &side_table,
            nullptr
        )
    );
    LoadContext context;
    context.movement = &moves;
    context.sides = side_table.sides;
    context.side_count = side_table.count;

    UnitTable standard;
    OA_CHECK(units::load_installed(store, UnitSet::standard, &standard, &context, nullptr));
    OA_CHECK(standard.units.size() == 204);
    UnitTable crusades;
    OA_CHECK(units::load_installed(store, UnitSet::crusades, &crusades, &context, nullptr));
    OA_CHECK(crusades.units.size() == 198);
    const char* absent[] = {"monelem", "monmum", "tarcship", "tarhel", "tarnecr2", "zonspide"};
    for (const UnitTable* table : {&standard, &crusades}) {
        OA_CHECK(std::strcmp(table->units[0].def.unitname, "None") == 0);
        for (std::size_t index = 0; index < table->units.size(); ++index) {
            const LoadedUnit& unit = table->units[index];
            OA_CHECK(unit.def.id == static_cast<uint16_t>(index));
            OA_CHECK(unit.def.file_token == 0);
            OA_CHECK(unit.def.unitname[0] != '\0');
            if (index == 0)
                continue;
            OA_CHECK(!unit.stem.empty());
            OA_CHECK((unit.def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) != 0);
        }
    }
    for (const char* stem : absent) {
        OA_CHECK(units::find_by_stem(&standard, stem) != nullptr);
        OA_CHECK(units::find_by_stem(&crusades, stem) == nullptr);
    }
    for (const Sample& sample : kSamples)
        expect_sample(standard, moves, side_table, sample);
    for (const Sample& sample : kCrusades)
        expect_sample(crusades, moves, side_table, sample);

    const auto expect_aura = [](const oa::kingdoms::KingdomsAdjust& adjust,
                                double amount,
                                int32_t radius,
                                double edge,
                                uint8_t kind) {
        expect_u32("aura", bits_of(adjust.adjustment), bits_of(static_cast<float>(amount)));
        OA_CHECK(adjust.radius == radius);
        expect_u32("edge", bits_of(adjust.edge_effectiveness), bits_of(static_cast<float>(edge)));
        OA_CHECK(adjust.kind == kind);
    };
    const LoadedUnit* priest = units::find_by_stem(&standard, "arapries");
    if (priest != nullptr)
        expect_aura(priest->def.adjust_joy, 250.0, 200, 0.6, 0);
    const LoadedUnit* smith = units::find_by_stem(&standard, "arasmith");
    if (smith != nullptr)
        expect_aura(smith->def.adjust_armor, 1.4, 200, 0.6, 1);
    const LoadedUnit* sham = units::find_by_stem(&standard, "zonsham");
    if (sham != nullptr)
        expect_aura(sham->def.adjust_attack, 1.2, 200, 0.1, 1);

    const auto expect_cast = [&](std::size_t ref, BehaviorKind kind, const char* name) {
        OA_CHECK(ref != 0 && ref <= standard.weapons.size());
        if (!ref || ref > standard.weapons.size())
            return;
        const auto& spell = standard.weapons[ref - 1];
        OA_CHECK(std::strcmp(spell.weapon.name, name) == 0);
        OA_CHECK(spell.assets.kind == kind);
        expect_area_spell(spell.assets);
    };
    const auto* mind = units::find_by_stem(&standard, "tarmind");
    const auto* dragon = units::find_by_stem(&standard, "credrag");
    OA_CHECK(mind != nullptr && dragon != nullptr);
    if (mind)
        expect_cast(mind->def.weapon_2, BehaviorKind::remote_mind, "Area Mind Control");
    if (dragon)
        expect_cast(dragon->def.weapon_3, BehaviorKind::remote_frozen, "Freezing Storm");

    const LoadedUnit* king = units::find_by_stem(&standard, "araking");
    OA_CHECK(king != nullptr && king->def.weapon_1 != 0 && king->def.weapon_3 != 0);
    if (king != nullptr && king->def.weapon_1 != 0) {
        const auto& bolt = standard.weapons[king->def.weapon_1 - 1];
        OA_CHECK(bolt.weapon.velocity_step == 546133u);
        OA_CHECK(bolt.weapon.velocity_divisor == 2);
        OA_CHECK(bolt.weapon.aim_tolerance == 1024);
        OA_CHECK(bolt.assets.lightning.inner_color == 0xffffffffu);
        OA_CHECK(bolt.assets.lightning.middle_color == 0xffc8e6ffu);
        OA_CHECK(bolt.assets.lightning.outer_color == 0xffb4c8ffu);
        OA_CHECK(bolt.assets.hardware_effect == "lightning");
        OA_CHECK(bolt.assets.lightning.hardware_effect[0] == '\0');
        OA_CHECK(king->def.blood_1 == 0xffa02300u);
        const auto& wave = standard.weapons[king->def.weapon_3 - 1];
        OA_CHECK(wave.assets.kind == BehaviorKind::remote_other);
        OA_CHECK(wave.assets.remote.ring_count == 3);
        OA_CHECK(wave.assets.remote.ring_delay == 3);
        OA_CHECK(wave.assets.remote.ring_duration == 36);
        OA_CHECK(wave.assets.remote.buildup_time == 30);
        OA_CHECK(wave.assets.remote.decay_time == 27);
        OA_CHECK(wave.assets.radius_art.size() >= 1 && wave.assets.radius_art[0] == "ring_fx_redA");
    }
    const LoadedUnit* ball = units::find_by_stem(&standard, "verball");
    if (ball != nullptr && ball->def.weapon_1 != 0) {
        const auto& shot = standard.weapons[ball->def.weapon_1 - 1];
        OA_CHECK(shot.assets.damage.size() == 1);
        OA_CHECK(shot.assets.damage[0].name == "monarch" && shot.assets.damage[0].damage == 535);
        OA_CHECK(ball->def.explode_as != 0);
    }
    const LoadedUnit* bow = units::find_by_stem(&standard, "arabow");
    if (bow != nullptr && bow->def.weapon_2 != 0) {
        const auto& guided = standard.weapons[bow->def.weapon_2 - 1];
        OA_CHECK(guided.assets.kind == BehaviorKind::guided);
        OA_CHECK(guided.weapon.turn_rate == 6);
        expect_u32("arrow", bits_of(guided.assets.guided.guided_turn), kGuided180);
    }
    const LoadedUnit* ship = units::find_by_stem(&standard, "tarcship");
    if (ship != nullptr && ship->def.weapon_1 != 0) {
        const auto& shot = standard.weapons[ship->def.weapon_1 - 1];
        OA_CHECK(shot.assets.kind == BehaviorKind::guided);
        expect_u32("ship", bits_of(shot.assets.guided.guided_turn), kGuided120);
    }
    const LoadedUnit* cloak = units::find_by_stem(&standard, "tarkam");
    if (cloak != nullptr) {
        expect_u32("cloak", bits_of(cloak->def.cloak_cost), bits_of(0.5f));
        expect_u32(
            "moving",
            bits_of(cloak->def.cloak_cost_moving),
            bits_of(static_cast<float>(25.0 * kTick))
        );
        OA_CHECK(cloak->def.min_cloak_distance == 50);
    }
    const LoadedUnit* castle = units::find_by_stem(&standard, "aracastl");
    if (castle != nullptr) {
        OA_CHECK(castle->def.footprint_x == 7 && castle->def.footprint_z == 14);
        OA_CHECK(castle->assets.yard.size() == 98);
        OA_CHECK(castle->assets.yard.front() == 0);
    }
    // The null keep has no yard map. The gate's is read before it.
    UnitTable pair;
    for (const char* name : {"ARANGATE", "ARANULL"}) {
        LoadedUnit unit;
        std::snprintf(unit.def.unitname, sizeof unit.def.unitname, "%s", name);
        OA_CHECK(units::load_unit_body(store, UnitSet::standard, pair, unit, context));
        pair.units.push_back(unit);
    }
    const std::vector<uint8_t> left_over{
        0x2f,
        0x2f,
        0x2f,
        0x2d,
        0x2d,
        0x2d,
        0x2d,
        0x2d,
        0x2d,
        0x2f,
        0x2f,
        0x2f,
        0x2f,
        0x2f,
        0x2f,
        0x2f,
    };
    OA_CHECK(pair.units[1].assets.yard == left_over);

    const LoadedUnit* king_cb = units::find_by_stem(&crusades, "araking");
    OA_CHECK(king_cb != nullptr);
    if (king_cb != nullptr && king_cb->def.weapon_1 != 0) {
        OA_CHECK(king_cb->def.build_time == 100000.0f);
        OA_CHECK(king_cb->def.build_cost == 100000.0f);
        OA_CHECK(crusades.weapons[king_cb->def.weapon_1 - 1].weapon.damage_default == 1250);
    }
    const LoadedUnit* sham_cb = units::find_by_stem(&crusades, "zonsham");
    if (sham_cb != nullptr)
        expect_aura(sham_cb->def.adjust_attack, 1.2, 200, 0.1, 1);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_sets();
    else {
        empty_and_broken_text();
        copyright_and_version();
        defaults_of_a_mobile_unit();
        standing_orders();
        speed_pitch_and_build();
        cloak_and_range_display();
        yard_marks();
        auras_and_categories();
        hostile_numbers();
        weapon_kinds();
        side_and_movement();
        dropped_middle_unit();
        left_over_yard();
    }
    return oa::test::check_exit_status();
}
