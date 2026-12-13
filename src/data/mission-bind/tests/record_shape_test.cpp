// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared mission fields take the record as a parameter. This shape is not
// either game's: the fields sit in another order, with extra members, and the
// placement numbers are the caller's.
#include "oa/data/mission_bind.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

struct ToyFile {
    int extra{};
    char mission_name[32]{};
    int32_t mission_index{};
    int32_t mission_file_size{};
    struct ToyUnit* units{};
    int32_t unit_count{};
    struct ToyRule* rules{};
    int32_t rule_count{};
    struct ToyFeature* features{};
    int32_t feature_count{};
    uint8_t noted_player{};
};

struct ToyUnit {
    int32_t mark{};
    const char* unit_name{};
    const char* ident{};
    const char* initial_mission{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int16_t angle{};
    int16_t health_percent{};
    int32_t creation_countdown{};
    int16_t build_priority{};
    uint8_t player{};
    uint8_t flags{};
};

struct ToyRule {
    int spare{};
    int type{};
    int32_t index{};
    int16_t x{};
    int16_t z{};
};

struct ToyFeature {
    int spare{};
    char name[32]{};
    int32_t x{};
    int32_t z{};
};

struct ShiftPolicy {
    static constexpr int32_t horizontal_scale = 4;
    static constexpr uint32_t pool_granule = 0x2000;
    static constexpr uint32_t string_limit = 64;
    static constexpr bool immunity_low_bit = false;
    static constexpr bool signed_angle = true;
    static constexpr uint8_t immunity_bit = 0x01;
    static constexpr uint8_t mission_critical = 0x10;
    static constexpr uint8_t ai_ignore = 0x20;
    static constexpr uint8_t ai_priority = 0x40;
    static constexpr uint8_t initial_group_mask = 0x0f;
    static constexpr int rule_none = 0;
    static constexpr int rule_start = 1;

    static void note_player(ToyFile* file, uint8_t player) { file->noted_player = player; }

    static void extra_keys(ToyFile*, ToyUnit& unit, const oa::formats::tdf::Block* entry) {
        unit.mark = oa::formats::tdf::get_int(entry, "ManaPercentage", 0);
    }
};

struct LowBitPolicy : ShiftPolicy {
    static constexpr bool immunity_low_bit = true;
    static constexpr uint8_t immunity_bit = 0x01;
    static constexpr int32_t horizontal_scale = 1;
};

void release(ToyFile& file) {
    std::free(file.units);
    std::free(file.rules);
    std::free(file.features);
    file.units = nullptr;
    file.rules = nullptr;
    file.features = nullptr;
}

const char* kScaled = R"([globalheader]
{
[schema]
{
[units]
{
[unit0]
{
Unitname=Arm;
Ident=hero;
InitialMission=hold;
XPos=2;
YPos=3;
ZPos=4;
Angle=90;
Player=0;
HealthPercentage=40;
Immunity=3;
ManaPercentage=9;
}
}
[specials]
{
[start]
{
specialwhat=StartPos1;
XPos=5;
ZPos=6;
}
}
[features]
{
[feat]
{
Featurename=Tree;
XPos=7;
ZPos=8;
}
}
}
}
)";

const char* kImmune = R"([globalheader]
{
[schema]
{
[units]
{
[unit0]
{
Unitname=Arm;
Immunity=1;
Player=2;
}
}
}
}
)";

} // namespace

int main() {
    using oa::data::mission_bind::mission_file_size;
    using oa::data::mission_bind::mission_index;
    using oa::data::mission_bind::mission_name;
    using oa::data::mission_bind::placed_angle;
    using oa::data::mission_bind::placed_horizontal;
    using oa::data::mission_bind::placed_vertical;
    using oa::data::mission_bind::unit_block_bytes;

    ToyFile named{};
    named.extra = 7;
    std::memcpy(named.mission_name, "Hold", 5);
    named.mission_file_size = 12;
    named.mission_index = 3;
    OA_CHECK(std::strcmp(mission_name(&named), "Hold") == 0);
    OA_CHECK(mission_file_size(&named) == 12);
    OA_CHECK(mission_index(&named) == 3);

    OA_CHECK(placed_horizontal(2, 3) == 2 * 3 * 65536);
    OA_CHECK(placed_vertical(9) == (9 << 16));
    OA_CHECK(placed_angle(90, false) == 16384);
    OA_CHECK(placed_angle(90, true) == 16384);
    OA_CHECK(placed_angle(-40000, false) != placed_angle(-40000, true));
    constexpr std::size_t unit_bytes = 0x28;
    OA_CHECK(unit_block_bytes(1, 1, 0x2000, unit_bytes) == 0x4028);
    OA_CHECK(unit_block_bytes(1, 1, 0x400, unit_bytes) == 0x828);

    oa::formats::tdf::OwnedDocument scaled;
    OA_CHECK(scaled.parse(kScaled));
    ToyFile file{};
    const bool scaled_units =
        oa::data::mission_bind::parse_schema<ToyFile, ToyUnit, ToyRule, ToyFeature, ShiftPolicy>(
            &file, "schema", scaled.get(), "units"
        );
    OA_CHECK(scaled_units);
    OA_CHECK(file.unit_count == 1);
    OA_CHECK(file.units != nullptr);
    OA_CHECK(std::strcmp(file.units[0].unit_name, "Arm") == 0);
    OA_CHECK(std::strcmp(file.units[0].ident, "hero") == 0);
    OA_CHECK(std::strcmp(file.units[0].initial_mission, "hold") == 0);
    OA_CHECK(file.units[0].x == 2 * 4 * 65536);
    OA_CHECK(file.units[0].y == (3 << 16));
    OA_CHECK(file.units[0].z == 4 * 4 * 65536);
    OA_CHECK(file.units[0].angle == 16384);
    OA_CHECK(file.units[0].player == 1);
    OA_CHECK(file.noted_player == 1);
    OA_CHECK(file.units[0].health_percent == 40);
    OA_CHECK(file.units[0].flags == 0x80);
    OA_CHECK(file.units[0].mark == 9);
    OA_CHECK(file.rule_count == 1);
    OA_CHECK(file.rules[0].type == 1);
    OA_CHECK(file.rules[0].index == 0);
    OA_CHECK(file.rules[0].x == 20);
    OA_CHECK(file.rules[0].z == 24);
    OA_CHECK(file.feature_count == 1);
    OA_CHECK(std::strcmp(file.features[0].name, "Tree") == 0);
    OA_CHECK(file.features[0].x == 28);
    OA_CHECK(file.features[0].z == 32);
    release(file);

    oa::formats::tdf::OwnedDocument immune;
    OA_CHECK(immune.parse(kImmune));
    ToyFile low{};
    const bool low_units =
        oa::data::mission_bind::parse_schema<ToyFile, ToyUnit, ToyRule, ToyFeature, LowBitPolicy>(
            &low, "schema", immune.get(), "units"
        );
    OA_CHECK(low_units);
    OA_CHECK(low.units[0].flags == 0x01);
    OA_CHECK(low.units[0].player == 2);
    OA_CHECK(low.noted_player == 2);
    release(low);
    return oa::test::check_exit_status();
}
