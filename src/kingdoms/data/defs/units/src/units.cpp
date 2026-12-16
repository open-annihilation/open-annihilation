// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/defs_units/unit_filter.hpp"

#include "oa/base/game_math.hpp"
#include "oa/data/move_classes/read.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::data::defs_units {
namespace {

using formats::tdf::Block;
using formats::tdf::Document;
using formats::tdf::OwnedDocument;
using oa::kingdoms::KingdomsAdjust;
using oa::kingdoms::KingdomsBallisticBehavior;
using oa::kingdoms::KingdomsFlameWeapon;
using oa::kingdoms::KingdomsGuidedBehavior;
using oa::kingdoms::KingdomsHailBehavior;
using oa::kingdoms::KingdomsLightningWeapon;
using oa::kingdoms::KingdomsRemoteBehavior;
using oa::kingdoms::KingdomsRemoteBolt;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWanderingBehavior;
using oa::kingdoms::KingdomsWeapon;
using oa::base::game_math::truncate_low32;
using oa::base::game_math::truncate_to_int64;

// The unit file's copyright sentence, with the year as four zero digits. The
// company's name is written as bytes.
constexpr char copyright_sentence[] =
    "Copyright 0000 "
    "\x48\x75\x6d\x6f\x6e\x67\x6f\x75\x73\x20\x45\x6e\x74\x65\x72\x74\x61\x69\x6e\x6d\x65\x6e\x74"
    ". All rights reserved.";
constexpr char copyright_fallback[] = "Run to the Village!  Warn your brother!";
constexpr double seconds_per_tick = 1.0 / 30.0;
constexpr double ticks_per_second = 30.0;
constexpr double velocity_per_second = 65536.0 / 30.0;
// Guided turn scale. Least byte first the value is 9e 96 cf 57 4b 10 43 3f.
constexpr double guided_turn_scale = 0x1.3104b57cf969ep-11;
static_assert(std::bit_cast<uint64_t>(guided_turn_scale) == 0x3f43104b57cf969eu);
constexpr int32_t text_cap = 499;
constexpr uint32_t blood_default = 0x000000ffu;
// Most cells a yard stores. A larger footprint keeps the yard reference clear.
constexpr uint32_t yard_cell_limit = 1u << 20;

struct PendingUnit {
    LoadedUnit unit{};
    std::string text;
};

int32_t ticks_of(double seconds) noexcept {
    return truncate_low32(seconds * ticks_per_second);
}

uint16_t ticks16(double seconds) noexcept {
    return static_cast<uint16_t>(ticks_of(seconds));
}

uint16_t low16(int32_t value) noexcept {
    return static_cast<uint16_t>(value);
}

void put_bit(uint32_t& word, uint32_t mask, int32_t value) noexcept {
    if ((value & 1) != 0)
        word |= mask;
    else
        word &= ~mask;
}

bool same_name(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr)
        return false;
    return formats::tdf::compare_nocase(left, right) == 0;
}

std::string lower_copy(std::string text) {
    for (char& character : text) {
        if (character >= 'A' && character <= 'Z')
            character = static_cast<char>(character - 'A' + 'a');
    }
    return text;
}

std::string read_text(const Block* block, const char* key, int32_t cap, const char* fallback) {
    if (cap < 1)
        cap = 1;
    std::vector<char> buffer(static_cast<std::size_t>(cap) + 1u);
    formats::tdf::get_string(block, key, buffer.data(), buffer.size(), fallback);
    return std::string(buffer.data());
}

bool key_present(const Block* block, const char* key) noexcept {
    return formats::tdf::find_value(block, key) != nullptr;
}

uint32_t pack_color(uint32_t bytes) noexcept {
    const uint32_t first = bytes & 0xffu;
    const uint32_t second = (bytes >> 8) & 0xffu;
    const uint32_t third = (bytes >> 16) & 0xffu;
    return 0xff000000u | (first << 16) | (second << 8) | third;
}

uint32_t read_color(const Block* block, const char* key, uint32_t fallback) noexcept {
    const char* text = formats::tdf::find_value(block, key);
    if (text == nullptr)
        return pack_color(fallback);
    uint8_t bytes[4] = {
        static_cast<uint8_t>(fallback),
        static_cast<uint8_t>(fallback >> 8),
        static_cast<uint8_t>(fallback >> 16),
        static_cast<uint8_t>(fallback >> 24),
    };
    const char* cursor = text;
    for (int channel = 0; channel < 3; ++channel) {
        char* end = nullptr;
        const unsigned long long parsed = std::strtoull(cursor, &end, 10);
        if (end == nullptr || end == cursor)
            break;
        const uint32_t value = parsed > 0xffffffffull ? 0xffffffffu : static_cast<uint32_t>(parsed);
        bytes[channel] = static_cast<uint8_t>(value);
        cursor = end;
    }
    const uint32_t packed = uint32_t{bytes[0]} | (uint32_t{bytes[1]} << 8) |
                            (uint32_t{bytes[2]} << 16) | (uint32_t{bytes[3]} << 24);
    return pack_color(packed);
}

uint8_t speed_byte(int32_t water, int32_t road, int32_t velocity) noexcept {
    if (velocity < 1)
        return 0xff;
    int32_t scale = water;
    if (road > scale)
        scale = road;
    if (scale < 0x10000)
        scale = 0x10000;
    // Low 32 bits of the shifted product, read as signed.
    const int32_t span =
        static_cast<int32_t>(static_cast<uint32_t>((static_cast<int64_t>(scale) * velocity) >> 16));
    // A span of 0 has no step and stores the smallest byte.
    if (span == 0)
        return 1;
    const double step = static_cast<double>(span) * (1.0 / 65536.0);
    const int16_t high = static_cast<int16_t>(
        static_cast<uint16_t>(static_cast<uint32_t>(truncate_low32(8.0 / step * 65536.0)) >> 16)
    );
    if (high < 1)
        return 1;
    if (high > 0xff)
        return 0xff;
    return static_cast<uint8_t>(high);
}

// Near and far edges. The cell count times 0x100000 wraps in 32 bits, then halves toward zero.
int32_t half_extent(int16_t cells, int32_t sign) noexcept {
    const uint32_t count = static_cast<uint32_t>(cells);
    const uint32_t extent = (sign < 0 ? 0u - count : count) << 20;
    // The wrapped extent is even, including the most negative value at 2048 cells.
    return static_cast<int32_t>(extent) >> 1;
}

int32_t wrapping_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

int32_t wrapping_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

void load_adjust(KingdomsAdjust* adjust, const Block* section, uint8_t kind) noexcept {
    if (section == nullptr) {
        adjust->adjustment = 1.0f;
        adjust->radius = 0;
        adjust->edge_effectiveness = 0.0f;
        adjust->affects_enemy = 0;
    } else {
        adjust->adjustment =
            static_cast<float>(formats::tdf::get_double(section, "Adjustment", 1.0));
        adjust->radius = formats::tdf::get_int(section, "Radius", 0);
        adjust->edge_effectiveness =
            static_cast<float>(formats::tdf::get_double(section, "EdgeEffectiveness", 0.0));
        adjust->affects_enemy =
            formats::tdf::get_int(section, "AffectsEnemy", 0) != 0 ? uint8_t{1} : uint8_t{0};
    }
    adjust->kind = kind;
}

std::vector<std::string> category_tokens(const std::string& text) {
    std::vector<std::string> tokens;
    std::size_t index = 0;
    while (index < text.size()) {
        while (index < text.size() && (text[index] == ' ' || text[index] == '\t' ||
                                       text[index] == '\n' || text[index] == '\r'))
            ++index;
        if (index >= text.size())
            break;
        const std::size_t start = index;
        while (index < text.size() && text[index] != ' ' && text[index] != '\t' &&
               text[index] != '\n' && text[index] != '\r')
            ++index;
        tokens.emplace_back(text, start, index - start);
    }
    tokens.emplace_back("ALL");
    return tokens;
}

uint8_t yard_mark(char character) noexcept {
    switch (character) {
    case '.':
        return 0;
    case 'Y':
        return 0x31;
    case 'y':
        return 0x29;
    case 'O':
        return 0x2b;
    case 'o':
        return 0x2f;
    case 'C':
        return 0x35;
    case 'c':
        return 0x2d;
    case 'f':
        return 0x6f;
    case 'w':
        return 0x37;
    case 'S':
        return 0x8f;
    default:
        return 0xff;
    }
}

std::vector<uint8_t>
parse_yard(const std::string& text, int16_t width, int16_t height, bool& solid) {
    solid = false;
    if (width <= 0 || height <= 0)
        return {};
    const int cells = static_cast<int>(width) * static_cast<int>(height);
    std::vector<uint8_t> yard(static_cast<std::size_t>(cells), 0);
    std::size_t cursor = 0;
    int filled = 0;
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            if (cursor >= text.size() || text[cursor] == '\0')
                return yard;
            const uint8_t mark = yard_mark(text[cursor]);
            if (mark == 0xff) {
                ++cursor;
                --column;
                continue;
            }
            yard[static_cast<std::size_t>(filled)] = mark;
            if (mark == 0x8f)
                solid = true;
            ++filled;
            if (cursor + 1 < text.size() && text[cursor + 1] != '\0')
                ++cursor;
        }
    }
    return yard;
}

void fill_remote(const Block* section, KingdomsRemoteBehavior* remote, WeaponAssets* assets) {
    const char* shot = formats::tdf::find_value(section, "shotart");
    if (shot != nullptr) {
        assets->shot_art = shot;
        remote->shot_art = named_asset;
    }
    remote->sprite_count = formats::tdf::get_int(section, "spritecount", 0);
    int32_t rings = formats::tdf::get_int(section, "ringcount", 0);
    if (rings < 1)
        rings = 1;
    remote->ring_count = rings;
    remote->ring_duration = ticks_of(formats::tdf::get_double(section, "ringduration", 1.0));
    remote->ring_delay = ticks_of(formats::tdf::get_double(section, "ringdelay", 0.3));
    for (int index = 0;; ++index) {
        char key[32];
        std::snprintf(key, sizeof key, "radiusart%d", index);
        const char* art = formats::tdf::find_value(section, key);
        if (art == nullptr)
            break;
        assets->radius_art.emplace_back(art);
    }
    remote->buildup_time = ticks_of(formats::tdf::get_double(section, "BuildupTime", 0.0));
    remote->decay_time = ticks_of(formats::tdf::get_double(section, "DecayTime", 0.0));
}

void copy_remote(KingdomsHailBehavior* hail, const KingdomsRemoteBehavior& remote) noexcept {
    hail->shot_art = remote.shot_art;
    hail->sprite_count = remote.sprite_count;
    hail->ring_count = remote.ring_count;
    hail->ring_duration = remote.ring_duration;
    hail->ring_delay = remote.ring_delay;
    hail->buildup_time = remote.buildup_time;
    hail->decay_time = remote.decay_time;
}

void copy_remote(KingdomsRemoteBolt* bolt, const KingdomsRemoteBehavior& remote) noexcept {
    bolt->shot_art = remote.shot_art;
    bolt->sprite_count = remote.sprite_count;
    bolt->ring_count = remote.ring_count;
    bolt->ring_duration = remote.ring_duration;
    bolt->ring_delay = remote.ring_delay;
    bolt->buildup_time = remote.buildup_time;
    bolt->decay_time = remote.decay_time;
}

void fill_bolt(const Block* section, KingdomsRemoteBolt* bolt) noexcept {
    bolt->bolt_count = formats::tdf::get_int(section, "boltcount", 2);
    bolt->jagginess = formats::tdf::get_int(section, "jagginess", 0xb);
    bolt->inner_color = read_color(section, "innercolor", 0);
    bolt->middle_color = read_color(section, "middlecolor", 0);
    bolt->outer_color = read_color(section, "outercolor", 0);
    bolt->show_effect =
        formats::tdf::get_int(section, "showeffect", 1) != 0 ? uint8_t{1} : uint8_t{0};
}

void select_behavior(
    const Block* section, WeaponAssets* assets, const LoadContext* context, double turn
) {
    const std::string type = read_text(section, "type", text_cap, "");
    assets->type = type;
    auto is = [&](const char* name) { return same_name(type.c_str(), name); };
    if (is("Melee")) {
        assets->kind = BehaviorKind::melee;
        return;
    }
    if (is("Ballistic")) {
        assets->subtype = read_text(section, "subtype", text_cap, "");
        assets->ballistic.lob_preferred = formats::tdf::get_int(section, "lobpreferred", 0);
        assets->ballistic.gravity_adjustment =
            static_cast<float>(formats::tdf::get_double(section, "gravityadjustment", 1.0));
        assets->kind = same_name(assets->subtype.c_str(), "Dropped") ? BehaviorKind::dropped
                                                                     : BehaviorKind::ballistic;
        return;
    }
    if (is("Line of Sight")) {
        assets->subtype = read_text(section, "subtype", text_cap, "");
        const std::string& subtype = assets->subtype;
        if (same_name(subtype.c_str(), "lightning")) {
            assets->kind = BehaviorKind::lightning;
            assets->lightning.bolt_count = formats::tdf::get_int(section, "boltcount", 2);
            assets->lightning.jagginess = formats::tdf::get_int(section, "jagginess", 0xb);
            assets->lightning.inner_color = read_color(section, "innercolor", 0);
            assets->lightning.middle_color = read_color(section, "middlecolor", 0);
            assets->lightning.outer_color = read_color(section, "outercolor", 0);
            if (key_present(section, "hweffect"))
                assets->hardware_effect = read_text(section, "hweffect", 31, "");
            if (context != nullptr && context->hardware_lightning &&
                !assets->hardware_effect.empty()) {
                std::snprintf(
                    assets->lightning.hardware_effect,
                    sizeof assets->lightning.hardware_effect,
                    "%s",
                    assets->hardware_effect.c_str()
                );
            }
            return;
        }
        if (same_name(subtype.c_str(), "fire") || same_name(subtype.c_str(), "bluefire") ||
            same_name(subtype.c_str(), "dieselflame")) {
            assets->flame.emit_time = formats::tdf::get_int(section, "emittime", 30);
            if (same_name(subtype.c_str(), "fire")) {
                assets->kind = BehaviorKind::fire;
                assets->flame.kind = 0;
            } else if (same_name(subtype.c_str(), "bluefire")) {
                assets->kind = BehaviorKind::bluefire;
                assets->flame.kind = 1;
            } else {
                assets->kind = BehaviorKind::dieselflame;
                assets->flame.kind = 2;
            }
            return;
        }
        if (same_name(subtype.c_str(), "mindcontrol"))
            assets->kind = BehaviorKind::line_mind;
        else if (same_name(subtype.c_str(), "turntostone"))
            assets->kind = BehaviorKind::line_stone;
        else if (same_name(subtype.c_str(), "turntofrozen"))
            assets->kind = BehaviorKind::line_frozen;
        else
            assets->kind = BehaviorKind::line_other;
        return;
    }
    if (is("Remote Effect")) {
        assets->subtype = read_text(section, "subtype", text_cap, "");
        KingdomsRemoteBehavior remote{};
        fill_remote(section, &remote, assets);
        const std::string& subtype = assets->subtype;
        if (same_name(subtype.c_str(), "earthquake")) {
            assets->kind = BehaviorKind::earthquake;
            assets->remote = remote;
            return;
        }
        if (same_name(subtype.c_str(), "hailstorm")) {
            assets->kind = BehaviorKind::hail;
            copy_remote(&assets->hail, remote);
            assets->hail.duration = ticks_of(formats::tdf::get_double(section, "duration", 0.0));
            assets->hail.particles_per_second =
                formats::tdf::get_int(section, "particlespersecond", 0);
            return;
        }
        if (same_name(subtype.c_str(), "mindcontrol") ||
            same_name(subtype.c_str(), "turntofrozen")) {
            assets->kind = same_name(subtype.c_str(), "mindcontrol") ? BehaviorKind::remote_mind
                                                                     : BehaviorKind::remote_frozen;
            assets->remote = remote;
            copy_remote(&assets->bolt, remote);
            fill_bolt(section, &assets->bolt);
            return;
        }
        assets->kind = BehaviorKind::remote_other;
        assets->remote = remote;
        return;
    }
    if (is("Guided")) {
        assets->kind = BehaviorKind::guided;
        assets->guided.guided_turn = static_cast<float>(turn * guided_turn_scale);
        return;
    }
    if (is("Wandering")) {
        assets->kind = BehaviorKind::wandering;
        auto present = [&](const char* key, std::string* dest) {
            if (!key_present(section, key))
                return false;
            *dest = read_text(section, key, text_cap, "");
            return true;
        };
        if (present("wanderstartart", &assets->wander_start))
            assets->wandering.wander_start_art = named_asset;
        if (present("wanderloopart", &assets->wander_loop))
            assets->wandering.wander_loop_art = named_asset;
        if (present("wanderendart", &assets->wander_end))
            assets->wandering.wander_end_art = named_asset;
        assets->wandering.wander_duration =
            ticks_of(formats::tdf::get_double(section, "duration", 0.0));
        assets->wandering.variation_time =
            ticks_of(formats::tdf::get_double(section, "variationtime", 0.0));
        assets->wandering.max_variation = formats::tdf::get_int(section, "maxvariation", 0);
        return;
    }
    assets->kind = BehaviorKind::unset;
}

void load_damage(const Block* weapon_section, KingdomsWeapon* weapon, WeaponAssets* assets) {
    const Block* damage = formats::tdf::find_child(weapon_section, "DAMAGE");
    if (damage == nullptr) {
        weapon->damage_default = 0;
        weapon->damage = 0;
        return;
    }
    weapon->damage_default = low16(formats::tdf::get_int(damage, "default", 0));
    const uint32_t count = formats::tdf::property_count(damage);
    for (uint32_t index = 0; index < count; ++index) {
        const char* key = formats::tdf::property_key_at(damage, static_cast<int32_t>(index));
        if (key == nullptr || same_name(key, "default"))
            continue;
        const char* value = formats::tdf::find_value(damage, key);
        std::string name = lower_copy(key);
        const double scale = value == nullptr ? 0.0 : formats::tdf::parse_double(value);
        DamageEntry entry;
        entry.name = std::move(name);
        entry.hash = formats::tdf::buffer_hash(
            reinterpret_cast<const uint8_t*>(entry.name.data()),
            static_cast<int32_t>(entry.name.size())
        );
        entry.damage = truncate_low32(static_cast<double>(weapon->damage_default) * scale);
        assets->damage.push_back(std::move(entry));
    }
    assets->damage_map = !assets->damage.empty();
    weapon->damage = assets->damage_map ? named_asset : 0u;
}

bool name_asset(const Block* section, const char* key, std::string* dest) {
    if (!key_present(section, key))
        return false;
    *dest = read_text(section, key, text_cap, "");
    return true;
}

void load_weapon(
    const Block* section, KingdomsWeapon* weapon, WeaponAssets* assets, const LoadContext* context
) {
    formats::tdf::get_string(section, "name", weapon->name, OA_KINGDOMS_WEAPON_NAME_BYTES, "");
    int32_t range = formats::tdf::get_int(section, "range", 0x7fff);
    if (range < 2)
        range = 2;
    weapon->range = range;
    weapon->min_range = formats::tdf::get_int(section, "minrange", 0);
    const double reload_seconds = formats::tdf::get_double(section, "reloadtime", 0.0);
    weapon->reload_time = ticks16(reload_seconds);
    if (key_present(section, "switchreloadtime"))
        weapon->switch_reload_time =
            ticks16(formats::tdf::get_double(section, "switchreloadtime", 0.0));
    else
        weapon->switch_reload_time = weapon->reload_time;
    weapon->mana_per_shot =
        static_cast<float>(formats::tdf::get_double(section, "ManaPerShot", 0.0));
    const double turn = formats::tdf::get_double(section, "turnrate", 0.0);
    select_behavior(section, assets, context, turn);
    weapon->behavior = assets->kind == BehaviorKind::unset ? 0u : named_asset;

    const double speed = formats::tdf::get_double(section, "weaponvelocity", 0.0);
    const int64_t scaled = truncate_to_int64(speed * velocity_per_second);
    const auto scaled32 = static_cast<uint32_t>(scaled);
    weapon->area_of_effect = low16(formats::tdf::get_int(section, "areaofeffect", 0));
    weapon->edge_effectiveness =
        static_cast<float>(formats::tdf::get_double(section, "edgeeffectiveness", 0.0));
    weapon->weapon_timer = ticks16(formats::tdf::get_double(section, "weapontimer", 0.0));
    weapon->turn_rate = static_cast<uint16_t>(truncate_low32(turn * seconds_per_tick));
    weapon->burst = low16(formats::tdf::get_int(section, "burst", 0));
    weapon->burst_rate = ticks16(formats::tdf::get_double(section, "burstrate", 0.0));
    weapon->spray_angle = low16(formats::tdf::get_int(section, "sprayangle", 0));
    weapon->random_decay = ticks16(formats::tdf::get_double(section, "randomdecay", 0.0));
    weapon->hold_time = ticks16(formats::tdf::get_double(section, "holdtime", 0.0));
    weapon->nimbus_time = ticks_of(formats::tdf::get_double(section, "nimbustime", 0.0));
    weapon->spin_pitch = low16(formats::tdf::get_int(section, "spinpitch", 0));
    weapon->spin_heading = low16(formats::tdf::get_int(section, "spinheading", 0));
    weapon->spin_roll = low16(formats::tdf::get_int(section, "spinroll", 0));
    weapon->hover_attack_distance = low16(formats::tdf::get_int(section, "hoverattackdistance", 0));
    weapon->hover_attack_altitude = low16(formats::tdf::get_int(section, "hoverattackaltitude", 0));
    weapon->air_to_air_distance = low16(formats::tdf::get_int(section, "airtoairdistance", 0));
    put_bit(
        weapon->flags,
        OA_KINGDOMS_WEAPON_FIRE_STARTER,
        formats::tdf::get_int(section, "firestarter", 0)
    );
    put_bit(
        weapon->flags,
        OA_KINGDOMS_WEAPON_SOUND_TRIGGER,
        formats::tdf::get_int(section, "soundtrigger", 0)
    );
    put_bit(weapon->flags, OA_KINGDOMS_WEAPON_TRACKS, formats::tdf::get_int(section, "tracks", 0));
    put_bit(
        weapon->flags, OA_KINGDOMS_WEAPON_UNITS_ONLY, formats::tdf::get_int(section, "unitsonly", 0)
    );
    put_bit(
        weapon->flags,
        OA_KINGDOMS_WEAPON_GROUND_BOUNCE,
        formats::tdf::get_int(section, "groundbounce", 0)
    );
    put_bit(
        weapon->flags, OA_KINGDOMS_WEAPON_WATER, formats::tdf::get_int(section, "waterweapon", 0)
    );
    put_bit(
        weapon->flags, OA_KINGDOMS_WEAPON_TO_AIR, formats::tdf::get_int(section, "toairweapon", 0)
    );
    put_bit(
        weapon->flags, OA_KINGDOMS_WEAPON_NO_AIR, formats::tdf::get_int(section, "noairweapon", 0)
    );
    put_bit(
        weapon->flags,
        OA_KINGDOMS_WEAPON_SMOKE_TRAIL,
        formats::tdf::get_int(section, "smoketrail", 0)
    );
    put_bit(
        weapon->flags,
        OA_KINGDOMS_WEAPON_COMMAND_FIRE,
        formats::tdf::get_int(section, "commandfire", 0)
    );
    put_bit(weapon->flags, OA_KINGDOMS_WEAPON_NIMBUS, formats::tdf::get_int(section, "nimbus", 0));
    put_bit(
        weapon->flags,
        OA_KINGDOMS_WEAPON_DONT_LEAD,
        formats::tdf::get_int(section, "dontleadtargets", 0)
    );
    weapon->coverage = formats::tdf::get_int(section, "coverage", 0);
    put_bit(
        weapon->flags, OA_KINGDOMS_WEAPON_DROPPED, formats::tdf::get_int(section, "dropped", 0)
    );
    put_bit(
        weapon->flags, OA_KINGDOMS_WEAPON_NO_RADAR, formats::tdf::get_int(section, "noradar", 0)
    );
    put_bit(
        weapon->flags,
        OA_KINGDOMS_WEAPON_START_SMOKE,
        formats::tdf::get_int(section, "startsmoke", 0)
    );
    put_bit(
        weapon->flags, OA_KINGDOMS_WEAPON_END_SMOKE, formats::tdf::get_int(section, "endsmoke", 0)
    );
    weapon->rock_unit = low16(formats::tdf::get_int(section, "RockUnit", 0));
    weapon->aim_tolerance = low16(formats::tdf::get_int(section, "AimTolerance", 0));
    weapon->shake_magnitude = formats::tdf::get_int(section, "shakemagnitude", 0);
    weapon->shake_duration = ticks_of(formats::tdf::get_double(section, "shakeduration", 0.0));
    weapon->smoke_delay = formats::tdf::get_int(section, "smokedelay", 0);
    if (name_asset(section, "model", &assets->model))
        weapon->model = named_asset;
    if (name_asset(section, "veteranmodel", &assets->veteran_model))
        weapon->veteran_model = named_asset;
    weapon->veteran_level = formats::tdf::get_int(section, "veteranlevel", 10);
    if (name_asset(section, "weaponart", &assets->weapon_art))
        weapon->weapon_art = named_asset;
    if (name_asset(section, "ButtonImageUp", &assets->button_up))
        weapon->button_up = named_asset;
    if (name_asset(section, "ButtonImageDown", &assets->button_down))
        weapon->button_down = named_asset;
    if (name_asset(section, "ButtonImageDisabled", &assets->button_disabled))
        weapon->button_disabled = named_asset;
    if (name_asset(section, "ButtonImageSelected", &assets->button_selected))
        weapon->button_selected = named_asset;
    weapon->explosion_class = OA_KINGDOMS_NO_EXPLOSION;
    if (key_present(section, "explosionclass"))
        assets->explosion_class = read_text(section, "explosionclass", text_cap, "");
    weapon->water_or_lava_class = OA_KINGDOMS_NO_EXPLOSION;
    const bool lava = context != nullptr && context->lava_map;
    const char* water_key = lava ? "lavaexplosionclass" : "waterexplosionclass";
    if (key_present(section, water_key))
        assets->water_or_lava_class = read_text(section, water_key, text_cap, "");
    if (key_present(section, "shadowgaf") && key_present(section, "shadowart")) {
        assets->shadow_gaf = read_text(section, "shadowgaf", text_cap, "");
        assets->shadow_art = read_text(section, "shadowart", text_cap, "");
        weapon->shadow = named_asset;
    }
    weapon->sound_start = OA_KINGDOMS_SOUND_NONE;
    if (key_present(section, "soundstart"))
        assets->sound_start = read_text(section, "soundstart", text_cap, "");
    weapon->sound_hit_class = OA_KINGDOMS_SOUND_CLASS_NONE;
    weapon->sound_hit = OA_KINGDOMS_SOUND_NONE;
    if (key_present(section, "soundhitclass"))
        assets->sound_hit_class = read_text(section, "soundhitclass", text_cap, "");
    else if (key_present(section, "soundhit"))
        assets->sound_hit = read_text(section, "soundhit", text_cap, "");
    weapon->sound_water = OA_KINGDOMS_SOUND_NONE;
    if (key_present(section, "soundwater"))
        assets->sound_water = read_text(section, "soundwater", text_cap, "");
    load_damage(section, weapon, assets);

    uint32_t damage_kind = OA_KINGDOMS_WEAPON_DAMAGE_DEFAULT;
    if (key_present(section, "damagetype")) {
        const std::string kind = read_text(section, "damagetype", text_cap, "");
        if (same_name(kind.c_str(), "fire"))
            damage_kind = OA_KINGDOMS_WEAPON_DAMAGE_FIRE;
        else if (same_name(kind.c_str(), "explosion"))
            damage_kind = OA_KINGDOMS_WEAPON_DAMAGE_EXPLOSION;
        else if (same_name(kind.c_str(), "paralyzer"))
            damage_kind = OA_KINGDOMS_WEAPON_DAMAGE_PARALYZER;
    }
    weapon->flags = (weapon->flags & ~OA_KINGDOMS_WEAPON_DAMAGE_MASK) | damage_kind;
    weapon->lightmap = -1;
    if (key_present(section, "lightmap")) {
        const std::string light = read_text(section, "lightmap", text_cap, "");
        if (same_name(light.c_str(), "small"))
            weapon->lightmap = 0;
        else if (same_name(light.c_str(), "medium"))
            weapon->lightmap = 1;
        else if (same_name(light.c_str(), "large"))
            weapon->lightmap = 2;
    }
    if (scaled32 == 0) {
        weapon->velocity_step = 1;
        weapon->velocity_divisor = 1;
    } else {
        const int16_t divisor =
            static_cast<int16_t>(static_cast<uint16_t>((scaled32 + 0xfffffu) >> 20));
        weapon->velocity_divisor = divisor;
        if (divisor != 0)
            weapon->velocity_step = scaled32 / static_cast<uint32_t>(divisor);
    }
}

bool copyright_matches(const Block* info) {
    char text[0x80];
    formats::tdf::get_string(info, "Copyright", text, sizeof text, copyright_fallback);
    // The year is compared as 0000, whatever four characters the file wrote there.
    text[10] = '0';
    text[11] = '0';
    text[12] = '0';
    text[13] = '0';
    return std::strcmp(text, copyright_sentence) == 0;
}

uint32_t resolve_side(const LoadContext* context, const std::string& side) {
    if (context == nullptr || context->sides == nullptr || side.empty())
        return 0;
    const int32_t count = context->side_count;
    for (int32_t index = 0; index < count && index < OA_KINGDOMS_SIDE_SLOT_COUNT; ++index) {
        if (same_name(context->sides[index].nameprefix, side.c_str()))
            return static_cast<uint32_t>(index + 1);
    }
    return 0;
}

void apply_header(const Block* info, LoadedUnit* loaded, const LoadContext* context) {
    KingdomsUnitDef& def = loaded->def;
    formats::tdf::get_string(info, "name", def.name, sizeof def.name, "");
    formats::tdf::get_string(info, "unitname", def.unitname, sizeof def.unitname, "");
    formats::tdf::get_string(info, "ai_weight", def.ai_weight, sizeof def.ai_weight, "");
    formats::tdf::get_string(info, "ai_limit", def.ai_limit, sizeof def.ai_limit, "");
    loaded->assets.side = read_text(info, "side", text_cap, "");
    def.side = resolve_side(context, loaded->assets.side);
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_NO_RESTRICT,
        formats::tdf::get_int(info, "norestrict", 0)
    );
    put_bit(def.capability_flags, OA_KINGDOMS_CAP_WACKY, formats::tdf::get_int(info, "wacky", 0));
    const int32_t version = formats::tdf::get_int(info, "Version", 0);
    if (version < 2)
        def.trait_flags |= OA_KINGDOMS_TRAIT_ACCEPTED;
    else
        def.trait_flags &= ~OA_KINGDOMS_TRAIT_ACCEPTED;
    if (!copyright_matches(info))
        def.trait_flags &= ~OA_KINGDOMS_TRAIT_ACCEPTED;
}

void copy_move_fields(KingdomsUnitDef* def, const defs_movement::MovementClass& move) noexcept {
    def->footprint_x = move.footprint_x;
    def->footprint_z = move.footprint_z;
    def->max_water_depth = move.max_water_depth;
    def->min_water_depth = move.min_water_depth;
    def->bad_max_water_depth = move.bad_max_water_depth;
    def->bad_min_water_depth = move.bad_min_water_depth;
    def->max_slope = move.max_slope;
    def->max_water_slope = move.max_water_slope;
}

void apply_movement(const Block* info, LoadedUnit* loaded, const LoadContext* context) {
    KingdomsUnitDef& def = loaded->def;
    if (key_present(info, "movementclass"))
        loaded->assets.movement_class = read_text(info, "movementclass", text_cap, "");
    bool resolved = false;
    if (context != nullptr && context->movement != nullptr &&
        !loaded->assets.movement_class.empty()) {
        const int slot =
            defs_movement::find(context->movement, loaded->assets.movement_class.c_str());
        if (slot >= 0) {
            copy_move_fields(&def, context->movement->classes[slot]);
            def.movement_class = context->movement->classes[slot].name;
            resolved = true;
        }
    }
    if (!resolved) {
        defs_movement::MovementClass fresh{};
        fresh.max_water_depth = oa::data::move_classes::default_max_water_depth;
        fresh.min_water_depth = oa::data::move_classes::default_min_water_depth;
        fresh.max_slope = oa::data::move_classes::default_slope;
        fresh.bad_slope = oa::data::move_classes::default_slope;
        fresh.max_water_slope = oa::data::move_classes::default_slope;
        fresh.bad_water_slope = oa::data::move_classes::default_slope;
        defs_movement::load_limits(&fresh, info);
        copy_move_fields(&def, fresh);
        def.movement_class = 0;
    }
    if (def.transported_size == 0) {
        def.transported_size = static_cast<uint16_t>(
            static_cast<int32_t>(def.footprint_x) * static_cast<int32_t>(def.footprint_z)
        );
    }
}

void apply_yard(const Block* info, LoadedUnit* loaded, uint8_t raw_bmcode) {
    KingdomsUnitDef& def = loaded->def;
    def.capability_flags &= ~OA_KINGDOMS_CAP_YARD_SOLID;
    if (def.footprint_x <= 0 || def.footprint_z <= 0)
        return;
    const int32_t cells =
        static_cast<int32_t>(def.footprint_x) * static_cast<int32_t>(def.footprint_z);
    // A yard past the cell limit is left clear. The rest of the definition still loads.
    if (cells <= 0 || static_cast<uint32_t>(cells) > yard_cell_limit)
        return;
    if (raw_bmcode != 0) {
        loaded->assets.yard.assign(static_cast<std::size_t>(cells), 0x29);
        def.yard = named_asset;
        return;
    }
    bool solid = false;
    const std::string map = read_text(info, "YardMap", 0x3ff, "");
    loaded->assets.yard = parse_yard(map, def.footprint_x, def.footprint_z, solid);
    if (!loaded->assets.yard.empty())
        def.yard = named_asset;
    if (solid)
        def.capability_flags |= OA_KINGDOMS_CAP_YARD_SOLID;
}

void apply_show_range(const Block* info, LoadedUnit* loaded) {
    KingdomsUnitDef& def = loaded->def;
    def.show_range = 0;
    if (!key_present(info, "showrangeattrib"))
        return;
    const std::string choice = read_text(info, "showrangeattrib", text_cap, "");
    // The compare is case-sensitive. Only these three words select an aura.
    if (choice == "joy") {
        loaded->assets.show_range = ShowRange::joy;
        def.show_range = static_cast<uint32_t>(offsetof(KingdomsUnitDef, adjust_joy));
    } else if (choice == "armor") {
        loaded->assets.show_range = ShowRange::armor;
        def.show_range = static_cast<uint32_t>(offsetof(KingdomsUnitDef, adjust_armor));
    } else if (choice == "attack") {
        loaded->assets.show_range = ShowRange::attack;
        def.show_range = static_cast<uint32_t>(offsetof(KingdomsUnitDef, adjust_attack));
    }
}

void apply_weapons(
    const Document* document,
    LoadedUnit* loaded,
    UnitTable* table,
    const LoadContext* context,
    uint8_t raw_bmcode
) {
    KingdomsUnitDef& def = loaded->def;
    const Block* root = document->root;
    def.trait_flags &= ~OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    const char* names[3] = {"WEAPON1", "WEAPON2", "WEAPON3"};
    uint32_t slots[3] = {};
    bool armed = false;
    for (int index = 0; index < 3; ++index) {
        const Block* section = formats::tdf::find_child(root, names[index]);
        if (section == nullptr)
            continue;
        slots[index] = add_weapon(table, section, context);
        armed = true;
    }
    def.weapon_1 = slots[0];
    def.weapon_2 = slots[1];
    def.weapon_3 = slots[2];
    if (armed)
        def.trait_flags |= OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    if (armed && raw_bmcode == 0 && loaded->assets.mission.empty())
        loaded->assets.mission = "Guard_NoMove";
    put_bit(def.capability_flags, OA_KINGDOMS_CAP_WEAPON1, def.weapon_1 != 0 ? 1 : 0);
    const char* extras[2] = {"EXPLODEAS", "SELFDESTRUCTAS"};
    uint32_t extra_slots[2] = {};
    for (int index = 0; index < 2; ++index) {
        const Block* section = formats::tdf::find_child(root, extras[index]);
        if (section != nullptr)
            extra_slots[index] = add_weapon(table, section, context);
    }
    def.explode_as = extra_slots[0];
    def.self_destruct_as = extra_slots[1];
}

void fill_unit(
    const Document* document, LoadedUnit* loaded, UnitTable* table, const LoadContext* context
) {
    const Block* info = formats::tdf::find_child(document->root, "UNITINFO");
    if (info == nullptr)
        return;
    KingdomsUnitDef& def = loaded->def;
    UnitAssets& assets = loaded->assets;
    formats::tdf::get_string(info, "description", def.description, sizeof def.description, "");
    assets.mission = read_text(info, "defaultmissiontype", text_cap, "");
    assets.bad_primary = read_text(info, "wpri_badTargetCategory", text_cap, "none");
    assets.bad_secondary = read_text(info, "wsec_badTargetCategory", text_cap, "none");
    assets.bad_special = read_text(info, "wspe_badTargetCategory", text_cap, "none");
    assets.no_target = read_text(info, "noTargetCategory", text_cap, "none");
    if (key_present(info, "DamageCategory")) {
        assets.damage_category = read_text(info, "DamageCategory", text_cap, "");
        const std::string folded = lower_copy(assets.damage_category);
        def.damage_category = formats::tdf::buffer_hash(
            reinterpret_cast<const uint8_t*>(folded.data()), static_cast<int32_t>(folded.size())
        );
    }
    if (key_present(info, "SoundClass"))
        assets.sound_class = read_text(info, "SoundClass", text_cap, "");
    else
        assets.sound_class = "unit_default";

    def.water_multiplier = formats::tdf::get_fixed(info, "watermultiplier", 0x10000);
    def.road_multiplier = formats::tdf::get_fixed(info, "roadmultiplier", 0x13333);
    def.max_velocity = formats::tdf::get_fixed(info, "maxvelocity", 0);
    def.speed_byte = speed_byte(def.water_multiplier, def.road_multiplier, def.max_velocity);
    def.brake_rate = formats::tdf::get_fixed(info, "brakerate", 0);
    def.acceleration = formats::tdf::get_fixed(info, "acceleration", 0);
    def.damage_modifier = formats::tdf::get_fixed(info, "damagemodifier", 0x10000);
    def.move_rate_1 = formats::tdf::get_fixed(info, "moverate1", def.max_velocity << 1);
    def.move_rate_2 = formats::tdf::get_fixed(info, "moverate2", def.max_velocity << 1);
    def.turn_rate = low16(formats::tdf::get_int(info, "turnrate", 0));
    def.turn_in_place_rate = low16(formats::tdf::get_int(info, "turninplacerate", 0));
    def.waterline = static_cast<uint8_t>(formats::tdf::get_int(info, "waterline", 0));
    def.transport_size = low16(formats::tdf::get_int(info, "transportsize", 0));
    def.transport_capacity = low16(formats::tdf::get_int(info, "transportcapacity", 0));
    def.transport_size_capacity = low16(formats::tdf::get_int(info, "transportsizecapacity", 0));
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_CANT_TRANSPORT,
        formats::tdf::get_int(info, "cantbetransported", 0)
    );
    def.transported_size = low16(formats::tdf::get_int(info, "transportedsize", 0));
    const int32_t wind_generator = formats::tdf::get_int(info, "windgenerator", 0);
    const int32_t wind =
        wind_generator != 0 ? wind_generator : formats::tdf::get_int(info, "wind", 0);
    put_bit(def.trait_flags, OA_KINGDOMS_TRAIT_WIND, wind != 0 ? 1 : 0);

    def.build_cost = static_cast<float>(formats::tdf::get_double(info, "buildcost", 0.0));
    def.build_time = static_cast<float>(formats::tdf::get_double(info, "buildtime", 0.0));
    if (def.build_time <= 0.0f)
        def.build_time = 100.0f;
    if (def.build_cost <= 0.0f)
        def.build_cost = def.build_time;
    def.build_rate = 1.0f / def.build_time;
    def.worker_time = static_cast<float>(formats::tdf::get_double(info, "workertime", 0.0));
    def.heal_time = static_cast<float>(formats::tdf::get_double(info, "healtime", 0.0));
    def.mogrium_bounty = static_cast<float>(formats::tdf::get_double(info, "mogriumbounty", 0.0));
    def.max_mana = static_cast<float>(formats::tdf::get_double(info, "MaxMana", 0.0));
    def.mana_recharge = static_cast<float>(
        formats::tdf::get_double(info, "ManaRechargeRate", 0.0) * seconds_per_tick
    );
    def.mogrium_storage = static_cast<float>(formats::tdf::get_double(info, "mogriumstorage", 0.0));
    def.mogrium_income = static_cast<float>(formats::tdf::get_double(info, "mogriumincome", 0.0));
    def.max_damage = static_cast<uint32_t>(formats::tdf::get_int(info, "maxdamage", 0));
    def.experience = static_cast<uint32_t>(formats::tdf::get_int(info, "experiencepoints", 0x29a));
    def.sight_distance = static_cast<int16_t>(formats::tdf::get_int(info, "sightdistance", 0));
    def.radar_distance = static_cast<int16_t>(formats::tdf::get_int(info, "radardistance", 0));
    const uint8_t raw_bmcode = static_cast<uint8_t>(formats::tdf::get_int(info, "bmcode", 0));
    def.bmcode = raw_bmcode;

    const uint32_t old_traits = def.trait_flags;
    const int32_t standing = formats::tdf::get_int(info, "standingunitorder", 3) & 3;
    if (standing == 3) {
        def.trait_flags = (old_traits & 0xffffffcfu) | 0x20u;
        const auto move =
            static_cast<uint32_t>(formats::tdf::get_int(info, "standingmoveorder", 2));
        def.trait_flags = ((def.trait_flags ^ move) & 3u) ^ def.trait_flags;
        const auto fire =
            static_cast<uint32_t>(formats::tdf::get_int(info, "standingfireorder", 2));
        def.trait_flags = ((fire & 3u) << 2) | (def.trait_flags & ~OA_KINGDOMS_TRAIT_STANDING_FIRE);
    } else if (standing == 2) {
        def.trait_flags = (old_traits & 0xffffffc9u) | 0x29u;
    } else if (standing == 1) {
        def.trait_flags = (old_traits & 0xffffffc8u) | 0x18u;
    } else {
        def.trait_flags = old_traits & 0xffffffc0u;
    }

    put_bit(
        def.trait_flags,
        OA_KINGDOMS_TRAIT_INIT_CLOAKED,
        formats::tdf::get_int(info, "init_cloaked", 0)
    );
    def.orientation = low16(formats::tdf::get_int(info, "orientation", 0));
    def.build_angle = low16(formats::tdf::get_int(info, "buildangle", 0));
    put_bit(
        def.trait_flags,
        OA_KINGDOMS_TRAIT_DOWNLOADABLE,
        formats::tdf::get_int(info, "downloadable", 0)
    );
    put_bit(def.trait_flags, OA_KINGDOMS_TRAIT_BUILDER, formats::tdf::get_int(info, "builder", 0));
    const double cloak = formats::tdf::get_double(info, "cloakcost", 0.0) * seconds_per_tick;
    def.cloak_cost = static_cast<float>(cloak);
    const double moving = key_present(info, "cloakcostmoving")
                              ? formats::tdf::get_double(info, "cloakcostmoving", 0.0)
                              : cloak;
    def.cloak_cost_moving = static_cast<float>(moving * seconds_per_tick);
    def.min_cloak_distance =
        static_cast<int16_t>(formats::tdf::get_int(info, "mincloakdistance", 0));
    def.build_distance = low16(formats::tdf::get_int(info, "builddistance", 0));
    def.transport_distance = low16(formats::tdf::get_int(info, "transportdistance", 0));
    def.sort_bias = low16(formats::tdf::get_int(info, "sortbias", 0));
    def.cruise_alt = static_cast<int16_t>(formats::tdf::get_int(info, "cruisealt", 0));
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_AIRBASE, formats::tdf::get_int(info, "isairbase", 0)
    );
    put_bit(
        def.trait_flags,
        OA_KINGDOMS_TRAIT_TARGETING_UPGRADE,
        formats::tdf::get_int(info, "istargetingupgrade", 0)
    );
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_TELEPORTER, formats::tdf::get_int(info, "teleporter", 0)
    );
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_HIDE_DAMAGE, formats::tdf::get_int(info, "hidedamage", 0)
    );
    put_bit(def.trait_flags, OA_KINGDOMS_TRAIT_SHOOT_ME, formats::tdf::get_int(info, "shootme", 0));
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_ARMORED, formats::tdf::get_int(info, "armoredstate", 0)
    );
    put_bit(
        def.trait_flags,
        OA_KINGDOMS_TRAIT_ACTIVATE_WHEN_BUILT,
        formats::tdf::get_int(info, "activatewhenbuilt", 0)
    );
    put_bit(def.trait_flags, OA_KINGDOMS_TRAIT_CAN_FLY, formats::tdf::get_int(info, "canfly", 0));
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
        def.speed_byte = 0xff;
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_CAN_HOVER, formats::tdf::get_int(info, "canhover", 0)
    );
    put_bit(def.trait_flags, OA_KINGDOMS_TRAIT_UPRIGHT, formats::tdf::get_int(info, "upright", 0));
    put_bit(def.trait_flags, OA_KINGDOMS_TRAIT_FLOATER, formats::tdf::get_int(info, "floater", 0));
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_AMPHIBIOUS, formats::tdf::get_int(info, "amphibious", 0)
    );
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_FEATURE, formats::tdf::get_int(info, "isfeature", 0)
    );
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_NO_SHADOW, formats::tdf::get_int(info, "noshadow", 0)
    );
    put_bit(
        def.trait_flags,
        OA_KINGDOMS_TRAIT_IMMUNE_PARALYZER,
        formats::tdf::get_int(info, "immunetoparalyzer", 0)
    );
    put_bit(
        def.trait_flags,
        OA_KINGDOMS_TRAIT_HOVER_ATTACK,
        formats::tdf::get_int(info, "hoverattack", 0)
    );
    def.hover_attack_distance = low16(formats::tdf::get_int(info, "hoverattackdistance", 0));
    def.hover_attack_altitude =
        static_cast<int16_t>(formats::tdf::get_int(info, "hoverattackaltitude", def.cruise_alt));
    int32_t air_default = 100;
    if (def.hover_attack_distance != 0) {
        const double altitude = def.hover_attack_altitude;
        const double distance = def.hover_attack_distance;
        air_default =
            static_cast<int32_t>(std::trunc(std::sqrt(altitude * altitude + distance * distance)));
    }
    def.air_to_air_distance = low16(formats::tdf::get_int(info, "airtoairdistance", air_default));
    put_bit(
        def.trait_flags,
        OA_KINGDOMS_TRAIT_ANTI_WEAPONS,
        formats::tdf::get_int(info, "antiweapons", 0)
    );
    put_bit(def.trait_flags, OA_KINGDOMS_TRAIT_DIGGER, formats::tdf::get_int(info, "digger", 0));
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_CANT_CAPTURE,
        formats::tdf::get_int(info, "cantbecaptured", 0)
    );
    put_bit(
        def.capability_flags, OA_KINGDOMS_CAP_ON_OFF, formats::tdf::get_int(info, "onoffable", 0)
    );
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_UNIT_STAND,
        formats::tdf::get_int(info, "unitstandorders", 1)
    );
    {
        const auto mobile =
            static_cast<uint32_t>(formats::tdf::get_int(info, "mobilestandorders", 1));
        def.capability_flags = ((def.capability_flags ^ mobile) & 1u) ^ def.capability_flags;
    }
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_FIRE_STAND,
        formats::tdf::get_int(info, "firestandorders", 1)
    );
    put_bit(
        def.capability_flags, OA_KINGDOMS_CAP_CAN_STOP, formats::tdf::get_int(info, "canstop", 0)
    );
    put_bit(
        def.capability_flags, OA_KINGDOMS_CAP_CAN_GUARD, formats::tdf::get_int(info, "canguard", 0)
    );
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_CAN_PATROL,
        formats::tdf::get_int(info, "canpatrol", 0)
    );
    put_bit(
        def.capability_flags, OA_KINGDOMS_CAP_CAN_MOVE, formats::tdf::get_int(info, "canmove", 0)
    );
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_CAN_TRANSPORT,
        formats::tdf::get_int(info, "cantransport", 0)
    );
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_CAN_RECLAIM,
        formats::tdf::get_int(info, "canreclaim", 0)
    );
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_CAN_RESURRECT,
        formats::tdf::get_int(info, "canresurrect", 0)
    );
    const int32_t can_animate = formats::tdf::get_int(info, "cananimate", 0);
    const uint32_t caps_before = def.capability_flags;
    const uint32_t animate_bit = (static_cast<uint32_t>(can_animate) & 1u) << 29;
    if (raw_bmcode == 0)
        def.capability_flags = animate_bit | (caps_before & 0xdffffbffu);
    else
        def.capability_flags = ((def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) << 2) | animate_bit |
                               (caps_before & 0xdffffbffu);
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_CAN_CAPTURE,
        formats::tdf::get_int(info, "cancapture", 0)
    );
    put_bit(
        def.capability_flags, OA_KINGDOMS_CAP_CAN_DGUN, formats::tdf::get_int(info, "candgun", 0)
    );
    def.maneuver_leash = low16(formats::tdf::get_int(info, "maneuverleashlength", 0));
    def.attack_run_length = low16(formats::tdf::get_int(info, "attackrunlength", 0));
    put_bit(
        def.trait_flags, OA_KINGDOMS_TRAIT_KAMIKAZE, formats::tdf::get_int(info, "kamikaze", 0)
    );
    def.kamikaze_distance = low16(formats::tdf::get_int(info, "kamikazedistance", 0));
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_NO_RESTRICT,
        formats::tdf::get_int(info, "norestrict", 0)
    );
    def.total_allowed = static_cast<uint32_t>(formats::tdf::get_int(info, "totalallowed", -1));
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_SHOW_PLAYER_NAME,
        formats::tdf::get_int(info, "showplayername", 0)
    );
    put_bit(
        def.capability_flags, OA_KINGDOMS_CAP_COMMANDER, formats::tdf::get_int(info, "commander", 0)
    );
    {
        const auto ghost = static_cast<uint32_t>(formats::tdf::get_int(info, "ghost", 0));
        def.special_flags = ((def.special_flags ^ ghost) & 1u) ^ def.special_flags;
    }
    put_bit(
        def.special_flags,
        OA_KINGDOMS_SPECIAL_ATTRACTS_GODS,
        formats::tdf::get_int(info, "attractsgods", 0)
    );
    put_bit(
        def.special_flags,
        OA_KINGDOMS_SPECIAL_NO_VETERAN,
        formats::tdf::get_int(info, "noveteran", 0)
    );
    put_bit(
        def.special_flags,
        OA_KINGDOMS_SPECIAL_OPTIMIZE,
        formats::tdf::get_int(info, "optimizeme", 0)
    );
    def.bank_scale = formats::tdf::get_fixed(info, "bankscale", 0x8000);
    const int32_t pitch_default =
        static_cast<int32_t>((~def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) << 4);
    def.pitch_scale = formats::tdf::get_fixed(info, "pitchscale", pitch_default);
    if (!key_present(info, "selfdestructcountdown"))
        def.capability_flags =
            (def.capability_flags & ~OA_KINGDOMS_CAP_SELF_DESTRUCT) | 0x00400000u;
    else {
        const auto countdown =
            static_cast<uint32_t>(formats::tdf::get_int(info, "selfdestructcountdown", 0));
        def.capability_flags =
            ((countdown & 7u) << 21) | (def.capability_flags & ~OA_KINGDOMS_CAP_SELF_DESTRUCT);
    }
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_FIRE_AT_WILL_RANDOM,
        formats::tdf::get_int(info, "fireatwillrandom", 0)
    );
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_BUILDER_LIMITED,
        formats::tdf::get_int(info, "builderlimited", 0)
    );
    put_bit(
        def.capability_flags,
        OA_KINGDOMS_CAP_WEAPON_SWITCHING,
        formats::tdf::get_int(info, "weaponswitching", 0)
    );
    {
        const uint32_t choice =
            (static_cast<uint32_t>(formats::tdf::get_int(info, "defaultweapon", 0)) & 3u) << 27;
        const uint32_t cleared = def.capability_flags & ~OA_KINGDOMS_CAP_DEFAULT_WEAPON;
        def.capability_flags = choice > 0x17ffffffu ? cleared : choice | cleared;
    }
    put_bit(def.capability_flags, OA_KINGDOMS_CAP_GATE, formats::tdf::get_int(info, "gate", 0));
    def.blood_1 = read_color(info, "bloodcolor1", blood_default);
    def.blood_2 = read_color(info, "bloodcolor2", blood_default);
    def.blood_3 = read_color(info, "bloodcolor3", blood_default);
    formats::tdf::get_string(info, "bodytype", def.body_type, sizeof def.body_type, "default");
    if (key_present(info, "animatetype"))
        assets.animate_type = read_text(info, "animatetype", text_cap, "");
    assets.categories = category_tokens(read_text(info, "category", text_cap, ""));
    def.corpse_adjust_x = 0;
    def.corpse_adjust_z = 0;
    def.corpse = OA_KINGDOMS_NO_FEATURE;
    if (key_present(info, "corpse")) {
        assets.corpse = read_text(info, "corpse", text_cap, "");
        def.corpse_adjust_x = static_cast<int16_t>(formats::tdf::get_int(info, "CorpseAdjustX", 0));
        def.corpse_adjust_z = static_cast<int16_t>(formats::tdf::get_int(info, "CorpseAdjustZ", 0));
    }
    put_bit(
        def.special_flags,
        OA_KINGDOMS_SPECIAL_CANT_STONE,
        formats::tdf::get_int(info, "cantbestoned", 0)
    );
    def.stone = OA_KINGDOMS_NO_FEATURE;
    if (key_present(info, "stone"))
        assets.stone = read_text(info, "stone", text_cap, "");
    const int32_t cant_freeze = formats::tdf::get_int(info, "cantbefrozen", 0);
    put_bit(def.special_flags, OA_KINGDOMS_SPECIAL_CANT_FREEZE, cant_freeze);
    def.frozen = OA_KINGDOMS_NO_FEATURE;
    if ((cant_freeze & 1) == 0 && key_present(info, "frozen"))
        assets.frozen = read_text(info, "frozen", text_cap, "");
    if ((def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0 || raw_bmcode != 1) {
        def.special_flags |= OA_KINGDOMS_SPECIAL_CANT_STONE | OA_KINGDOMS_SPECIAL_CANT_FREEZE;
        def.capability_flags |= OA_KINGDOMS_CAP_CANT_CAPTURE;
    }
    apply_movement(info, loaded, context);
    apply_yard(info, loaded, raw_bmcode);
    assets.object_name = read_text(info, "objectname", text_cap, "");
    def.object_name = named_asset;
    def.object_name_length = static_cast<uint32_t>(assets.object_name.size());
    def.object_name_capacity = def.object_name_length == 0 ? 1u : def.object_name_length;
    def.object_name_flag = 0;
    if (key_present(info, "shadowgaf") && key_present(info, "shadowart")) {
        assets.shadow_gaf = read_text(info, "shadowgaf", text_cap, "");
        assets.shadow_art = read_text(info, "shadowart", text_cap, "");
        def.shadow = named_asset;
    }
    apply_show_range(info, loaded);
    def.extent_min_y = 0;
    def.extent_min_x = half_extent(def.footprint_x, -1);
    def.extent_min_z = half_extent(def.footprint_z, -1);
    def.extent_max_x = half_extent(def.footprint_x, 1);
    def.model = 0;
    if (context && context->load_model)
        context->load_model(context->model_context, def);
    else
        def.extent_or_model = half_extent(def.footprint_z, -1);
    def.extent_max_z = half_extent(def.footprint_z, 1);
    def.extent_width_x = wrapping_sub(def.extent_max_x, def.extent_min_x);
    def.extent_width_y = wrapping_sub(def.extent_or_model, def.extent_min_y);
    def.extent_width_z = wrapping_sub(def.extent_max_z, def.extent_min_z);
    def.extent_third = wrapping_add(def.extent_width_z, def.extent_width_x) / 3;
    load_adjust(&def.adjust_armor, formats::tdf::find_child(info, "AdjustArmor"), 1);
    load_adjust(&def.adjust_attack, formats::tdf::find_child(info, "AdjustAttack"), 1);
    load_adjust(&def.adjust_joy, formats::tdf::find_child(info, "AdjustJoy"), 0);
    apply_weapons(document, loaded, table, context, raw_bmcode);
    if (def.bmcode != 0 && def.bmcode != 1)
        def.bmcode = 0;
    if (def.bmcode == 1 && (def.turn_rate == 0 || def.brake_rate == 0))
        def.bmcode = 0;
    if (def.cloak_cost > 0.0f && def.min_cloak_distance == 0)
        def.min_cloak_distance = 0x50;
}

LoadedUnit make_none() {
    LoadedUnit none;
    std::snprintf(none.def.unitname, sizeof none.def.unitname, "None");
    none.def.trait_flags = OA_KINGDOMS_TRAIT_ACCEPTED;
    none.def.id = 0;
    return none;
}

bool accepted(const LoadedUnit& unit) noexcept {
    return (unit.def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) != 0;
}

void drop_rejected(std::vector<PendingUnit>* pending) {
    int end = static_cast<int>(pending->size());
    int last = end - 1;
    for (int index = end - 1; index > 0; --index) {
        if (accepted((*pending)[static_cast<std::size_t>(index)].unit))
            continue;
        if (index == last) {
            --end;
            --last;
            continue;
        }
        (*pending)[static_cast<std::size_t>(index)] =
            std::move((*pending)[static_cast<std::size_t>(last)]);
        (*pending)[static_cast<std::size_t>(index)].unit.def.id = static_cast<uint16_t>(index);
        --end;
        --last;
    }
    pending->resize(static_cast<std::size_t>(end));
}

std::string stem_of(const std::string& path) {
    std::size_t start = path.find_last_of("\\/");
    start = start == std::string::npos ? 0 : start + 1;
    std::size_t end = path.size();
    if (end >= start + 4) {
        const std::string tail = lower_copy(path.substr(end - 4));
        if (tail == ".fbi")
            end -= 4;
    }
    return lower_copy(path.substr(start, end - start));
}

bool append_text(
    std::vector<PendingUnit>* pending,
    const char* text,
    uint32_t length,
    const std::string& stem,
    const LoadContext* context,
    formats::tdf::ParseError* error
) {
    PendingUnit pending_unit;
    pending_unit.unit.stem = stem;
    pending_unit.unit.def.id = static_cast<uint16_t>(pending->size());
    if (text == nullptr || length == 0)
        return false;
    pending_unit.text.assign(text, text + length);
    OwnedDocument document;
    if (!document.parse(pending_unit.text, error))
        return false;
    const Block* info = document.root() == nullptr
                            ? nullptr
                            : formats::tdf::find_child(document.root(), "UNITINFO");
    apply_header(info, &pending_unit.unit, context);
    pending->push_back(std::move(pending_unit));
    return true;
}

void finish(
    std::vector<PendingUnit>* pending,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
) {
    drop_rejected(pending);
    table->units.clear();
    table->weapons.clear();
    table->units.reserve(pending->size());
    for (PendingUnit& item : *pending) {
        table->units.push_back(std::move(item.unit));
        LoadedUnit& unit = table->units.back();
        if (unit.stem.empty() && unit.def.id == 0)
            continue;
        if ((unit.def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) == 0)
            continue;
        OwnedDocument document;
        if (!document.parse(item.text, error) || document.get() == nullptr)
            continue;
        fill_unit(document.get(), &unit, table, context);
    }
}

} // namespace

uint32_t add_weapon(UnitTable* table, const Block* section, const LoadContext* context) {
    table->weapons.push_back(LoadedWeapon{});
    LoadedWeapon& loaded = table->weapons.back();
    load_weapon(section, &loaded.weapon, &loaded.assets, context);
    return static_cast<uint32_t>(table->weapons.size());
}

void reset(UnitTable* table) noexcept {
    if (table == nullptr)
        return;
    table->units.clear();
    table->weapons.clear();
}

bool load_text(
    const char* text,
    uint32_t length,
    const char* stem,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
) {
    if (table == nullptr)
        return false;
    reset(table);
    if (text == nullptr || length == 0)
        return false;
    std::vector<PendingUnit> pending;
    pending.push_back(PendingUnit{});
    pending.back().unit = make_none();
    if (!append_text(
            &pending, text, length, stem == nullptr ? std::string{} : stem, context, error
        ))
        return false;
    finish(&pending, table, context, error);
    return true;
}

namespace {

/// Reads the whole directory or the local seat's list through one definition loader.
bool load_directory(
    const AssetStore& store,
    UnitSet set,
    const KingdomsGame* game,
    UnitNameFilter* filter,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
) {
    if (table == nullptr)
        return false;
    reset(table);
    const char* directory = set == UnitSet::crusades ? "unitscb" : "units";
    const std::string pattern = std::string(directory) + "\\*.fbi";
    const std::vector<FoundEntry> found = store.find(pattern);
    std::vector<PendingUnit> pending;
    pending.push_back(PendingUnit{});
    pending.back().unit = make_none();
    std::vector<std::string> seen;
    for (const FoundEntry& entry : found) {
        // A directory listing names the file, not its path. A later row of the
        // same name is a second listing of a file the first row already won.
        if (entry.directory || entry.name.empty() ||
            entry.name.find_first_of("\\/") != std::string::npos)
            continue;
        const std::string folded = lower_copy(entry.name);
        bool duplicate = false;
        for (const std::string& prior : seen) {
            if (prior == folded) {
                duplicate = true;
                break;
            }
        }
        if (duplicate)
            continue;
        seen.push_back(folded);
    }
    std::vector<std::string_view> files(seen.size());
    UnitNames selected{files};
    if (filter != nullptr) {
        for (auto& name : seen)
            name = stem_of(name);
        std::sort(seen.begin(), seen.end());
        if (set == UnitSet::crusades)
            net_filter_unit_names(*game, *filter, {}, seen, selected);
        else
            net_filter_unit_names(*game, *filter, seen, {}, selected);
    } else {
        for (const auto& name : seen)
            files[selected.count++] = name;
    }
    for (const std::string_view name : selected.names.first(selected.count)) {
        const std::string filename =
            filter == nullptr ? std::string(name) : std::string(name) + ".fbi";
        const std::string path = std::string(directory) + "\\" + filename;
        const AssetData file = store.read(path);
        if (!append_text(
                &pending,
                reinterpret_cast<const char*>(file.bytes.data()),
                static_cast<uint32_t>(file.bytes.size()),
                stem_of(filename),
                context,
                error
            ))
            return false;
    }
    finish(&pending, table, context, error);
    return true;
}

} // namespace

bool load_installed(
    const AssetStore& store,
    UnitSet set,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
) {
    return load_directory(store, set, nullptr, nullptr, table, context, error);
}

bool load_installed(
    const AssetStore& store,
    const KingdomsGame& game,
    UnitNameFilter& filter,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
) {
    const auto set = filter.crusades_balance != 0 ? UnitSet::crusades : UnitSet::standard;
    return load_directory(store, set, &game, &filter, table, context, error);
}

bool load_unit_body(
    const AssetStore& store,
    UnitSet set,
    UnitTable& table,
    LoadedUnit& unit,
    const LoadContext& context
) {
    const char* directory = set == UnitSet::crusades ? "unitscb" : "units";
    const auto file =
        store.read_if_present(std::string(directory) + "\\" + unit.def.unitname + ".fbi");
    if (!file)
        return true;
    OwnedDocument document;
    if (!document.parse(
            std::string_view(reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size())
        ))
        return false;
    fill_unit(document.get(), &unit, &table, &context);
    return true;
}

const LoadedUnit* find_by_unitname(const UnitTable* table, const char* unitname) {
    if (table == nullptr || unitname == nullptr || unitname[0] == '\0')
        return nullptr;
    for (const LoadedUnit& unit : table->units) {
        if (same_name(unit.def.unitname, unitname))
            return &unit;
    }
    return nullptr;
}

const LoadedUnit* find_by_stem(const UnitTable* table, const char* stem) {
    if (table == nullptr || stem == nullptr || stem[0] == '\0')
        return nullptr;
    for (const LoadedUnit& unit : table->units) {
        if (same_name(unit.stem.c_str(), stem))
            return &unit;
    }
    return nullptr;
}

} // namespace oa::kingdoms::data::defs_units
