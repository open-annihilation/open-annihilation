// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared mission fields take the record as a parameter. This shape is not
// either game's: the fields sit in another order, with extra members, and the
// placement numbers are the caller's.
#include "oa/data/campaign/campaign_file.hpp"
#include "oa/data/mission_bind.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef OA_CHECK_MISSION_TABLES
namespace {
volatile std::size_t reserved_bytes{};
void* volatile previous_features{};
} // namespace

extern "C" void* __real_calloc(std::size_t count, std::size_t size);
extern "C" void __real_free(void* data);

extern "C" void* __wrap_calloc(std::size_t count, std::size_t size) {
    reserved_bytes = count * size;
    return __real_calloc(count, size);
}

extern "C" void __wrap_free(void* data) {
    if (data == previous_features)
        previous_features = nullptr;
    __real_free(data);
}
#endif

namespace {

struct ToyFile {
    int extra{};
    int32_t scale{1};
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
    static int32_t horizontal_scale(const ToyFile& file) { return file.scale; }

    static constexpr uint32_t pool_granule = 0x2000;
    static constexpr uint32_t string_limit = 64;
    static constexpr uint8_t immunity_bit = 0x80;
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
    static constexpr uint8_t immunity_bit = 0x01;
};

struct PoolPolicy : ShiftPolicy {
    static constexpr uint32_t pool_granule = 0x400;
    static constexpr uint32_t string_limit = 0x400;
};

void release(ToyFile& file) {
    std::free(file.units);
    std::free(file.rules);
    std::free(file.features);
    file.units = nullptr;
    file.rules = nullptr;
    file.features = nullptr;
}

#ifdef OA_CHECK_MISSION_TABLES
/// Even an empty table owns one row. Only scenery replaces an earlier allocation.
void check_owned_tables() {
    oa::data::mission_bind::OwnedTables<ToyFile, ToyUnit, ToyRule, ToyFeature> tables;
    ToyFile file{};
    char* strings{};
    auto* units = tables.units(file, 1, 4096, strings);
    OA_CHECK(reserved_bytes == 4096);
    OA_CHECK(units != nullptr && units == file.units);
    OA_CHECK(units != nullptr && strings == reinterpret_cast<char*>(units + 1));
    auto* rules = tables.rules(file, 0);
    OA_CHECK(reserved_bytes == sizeof(ToyRule));
    OA_CHECK(rules != nullptr && rules == file.rules);
    std::free(rules);
    file.rules = nullptr;
    rules = tables.rules(file, 3);
    OA_CHECK(reserved_bytes == 3 * sizeof(ToyRule));
    OA_CHECK(rules != nullptr && rules == file.rules);
    auto* features = tables.features(file, 0);
    OA_CHECK(reserved_bytes == sizeof(ToyFeature));
    OA_CHECK(features != nullptr && features == file.features);
    previous_features = features;
    features = tables.features(file, 2);
    OA_CHECK(reserved_bytes == 2 * sizeof(ToyFeature));
    OA_CHECK(previous_features == nullptr);
    OA_CHECK(features != nullptr && features == file.features);
    release(file);
}
#endif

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
#ifdef OA_CHECK_MISSION_TABLES
    check_owned_tables();
#endif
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
    OA_CHECK(placed_angle(90) == 16384);
    OA_CHECK(placed_angle(40000) == 4370);
    constexpr std::size_t unit_bytes = 0x28;
    OA_CHECK(unit_block_bytes(1, 1, 0x2000, unit_bytes) == 0x4028);
    OA_CHECK(unit_block_bytes(1, 1, 0x400, unit_bytes) == 0x828);
    OA_CHECK(oa::data::campaign::campaign_unit_block_bytes(0, 0) == 2048);

    oa::formats::tdf::OwnedDocument scaled;
    OA_CHECK(scaled.parse(kScaled));
    ToyFile file{};
    file.scale = 5;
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
    OA_CHECK(file.scale == 5);
    OA_CHECK(file.units[0].x == 2 * 5 * 65536);
    OA_CHECK(file.units[0].y == (3 << 16));
    OA_CHECK(file.units[0].z == 4 * 5 * 65536);
    OA_CHECK(file.units[0].angle == 16384);
    OA_CHECK(file.units[0].player == 1);
    OA_CHECK(file.noted_player == 1);
    OA_CHECK(file.units[0].health_percent == 40);
    OA_CHECK(file.units[0].flags == 0x80);
    OA_CHECK(file.units[0].mark == 9);
    OA_CHECK(file.rule_count == 1);
    OA_CHECK(file.rules[0].type == 1);
    OA_CHECK(file.rules[0].index == 0);
    OA_CHECK(file.rules[0].x == 25);
    OA_CHECK(file.rules[0].z == 30);
    OA_CHECK(file.feature_count == 1);
    OA_CHECK(std::strcmp(file.features[0].name, "Tree") == 0);
    OA_CHECK(file.features[0].x == 35);
    OA_CHECK(file.features[0].z == 40);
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

    const char* kEdges = R"([globalheader]
{
[schema]
{
[specials]
{
[one]
{
specialwhat=StartPos;
XPos=1;
ZPos=2;
}
[two]
{
specialwhat=StartPos;
XPos=3;
ZPos=4;
}
}
[features]
{
[bare]
{
Featurename=Rock;
ZPos=6;
}
}
}
}
)";
    oa::formats::tdf::OwnedDocument edges;
    OA_CHECK(edges.parse(kEdges));
    ToyFile edge{};
    edge.scale = 1;
    const bool edge_units =
        oa::data::mission_bind::parse_schema<ToyFile, ToyUnit, ToyRule, ToyFeature, ShiftPolicy>(
            &edge, "schema", edges.get(), "units"
        );
    OA_CHECK(edge_units);
    OA_CHECK(edge.rule_count == 2);
    OA_CHECK(edge.rules[0].index == 0);
    OA_CHECK(edge.rules[1].index == 1);
    OA_CHECK(edge.feature_count == 1);
    OA_CHECK(edge.features[0].name[0] == '\0');
    OA_CHECK(edge.features[0].x == -1);
    OA_CHECK(edge.features[0].z == 6);
    release(edge);

    const char* kDefaults = R"([globalheader]
{
[schema]
{
[units]
{
[unit0]
{
Unitname=Arm;
}
}
[specials]
{
[one]
{
specialwhat=StartPos;
}
}
[features]
{
[bare]
{
Featurename=Rock;
}
}
}
}
)";
    oa::formats::tdf::OwnedDocument defaults;
    OA_CHECK(defaults.parse(kDefaults));
    ToyFile bare{};
    bare.scale = 1;
    const bool bare_units =
        oa::data::mission_bind::parse_schema<ToyFile, ToyUnit, ToyRule, ToyFeature, ShiftPolicy>(
            &bare, "schema", defaults.get(), "units"
        );
    OA_CHECK(bare_units);
    OA_CHECK(bare.unit_count == 1);
    OA_CHECK(bare.units[0].x == 0);
    OA_CHECK(bare.units[0].z == 0);
    OA_CHECK(bare.units[0].angle == 0);
    OA_CHECK(bare.rule_count == 1);
    OA_CHECK(bare.rules[0].type == 1);
    OA_CHECK(bare.rules[0].index == 0);
    OA_CHECK(bare.rules[0].x == 0);
    OA_CHECK(bare.rules[0].z == 0);
    OA_CHECK(bare.feature_count == 1);
    OA_CHECK(bare.features[0].name[0] == '\0');
    OA_CHECK(bare.features[0].x == -1);
    OA_CHECK(bare.features[0].z == -1);
    release(bare);

    oa::data::campaign::CampaignFile placed{};
    const bool placed_units =
        oa::data::campaign::campaign_parse_mission_data(&placed, "schema", defaults.get());
    OA_CHECK(placed_units);
    OA_CHECK(placed.unit_count == 1);
    OA_CHECK(placed.units[0].x == 0);
    OA_CHECK(placed.units[0].z == 0);
    OA_CHECK(placed.units[0].angle == 0);
    OA_CHECK(placed.rule_count == 1);
    OA_CHECK(placed.rules[0].x == 0);
    OA_CHECK(placed.rules[0].z == 0);
    OA_CHECK(placed.feature_count == 1);
    OA_CHECK(placed.features[0].z == -1);
    oa::data::campaign::campaign_free_owned_blocks(&placed);

    std::string long_name(512, 'N');
    const std::string long_text =
        std::string("[globalheader]\n{\n[schema]\n{\n[units]\n{\n[unit0]\n{\nUnitname=") +
        long_name + ";\n}\n}\n}\n}\n";
    oa::formats::tdf::OwnedDocument long_doc;
    OA_CHECK(long_doc.parse(long_text.c_str()));
    ToyFile pooled{};
    pooled.scale = 1;
    const bool pooled_units =
        oa::data::mission_bind::parse_schema<ToyFile, ToyUnit, ToyRule, ToyFeature, PoolPolicy>(
            &pooled, "schema", long_doc.get(), "units"
        );
    OA_CHECK(pooled_units);
    OA_CHECK(pooled.unit_count == 1);
    OA_CHECK(std::strlen(pooled.units[0].unit_name) == 512);
    OA_CHECK(std::strcmp(pooled.units[0].unit_name, long_name.c_str()) == 0);
    release(pooled);

    oa::data::campaign::CampaignFile loaded{};
    const bool loaded_units =
        oa::data::campaign::campaign_parse_mission_data(&loaded, "schema", long_doc.get());
    OA_CHECK(loaded_units);
    OA_CHECK(loaded.unit_count == 1);
    OA_CHECK(std::strlen(loaded.units[0].unit_name) == 512);
    oa::data::campaign::campaign_free_owned_blocks(&loaded);
    return oa::test::check_exit_status();
}
