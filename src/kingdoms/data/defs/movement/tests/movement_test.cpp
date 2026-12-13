// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movement classes: a fresh table starts from the open limits, a bad limit
// copies the limit just read, and the installed file's eleven classes match.
#include "oa/kingdoms/data/defs_movement.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstring>
#include <filesystem>
#include <string>

namespace {

namespace movement = oa::kingdoms::data::defs_movement;

using movement::MovementClass;
using movement::MovementTable;

bool same_name(const char* left, const char* right) {
    return std::strcmp(left, right) == 0;
}

void expect_open(const MovementClass& item) {
    OA_CHECK(item.name == 0);
    OA_CHECK(item.footprint_x == 0 && item.footprint_z == 0);
    OA_CHECK(item.max_water_depth == 10000 && item.min_water_depth == -10000);
    OA_CHECK(item.bad_max_water_depth == 10000 && item.bad_min_water_depth == -10000);
    OA_CHECK(item.max_slope == 255 && item.bad_slope == 255);
    OA_CHECK(item.max_water_slope == 255 && item.bad_water_slope == 255);
}

void expect_limits(
    const MovementClass& item,
    int16_t max_depth,
    int16_t min_depth,
    int16_t bad_max,
    int16_t bad_min,
    int max_slope,
    int bad_slope,
    int max_water_slope,
    int bad_water_slope
) {
    OA_CHECK(item.max_water_depth == max_depth && item.min_water_depth == min_depth);
    OA_CHECK(item.bad_max_water_depth == bad_max && item.bad_min_water_depth == bad_min);
    OA_CHECK(item.max_slope == max_slope && item.bad_slope == bad_slope);
    OA_CHECK(item.max_water_slope == max_water_slope && item.bad_water_slope == bad_water_slope);
}

void limits_start_open_and_chain() {
    const char text[] =
        "[CLASS0]{name=GROUND2; footprintx=2; footprintz=2; maxwaterdepth=20; maxslope=30; "
        "maxwaterslope=30;}"
        "[CLASS2]{Name=GROUND4; FootPrintX=4; FootPrintZ=4; MaxWaterDepth=10; MaxSlope=15; "
        "MaxWaterSlope=30;}"
        "[CLASS3]{name=WATER2; footprintx=2; footprintz=2; minwaterdepth=13; badminwaterdepth=43;}"
        "[CLASS7]{name=GHOST; maxslope=12; badslope=12; maxwaterslope=255; badwaterslope=255;}"
        "[CLASS9]{name=HOVER3; maxslope=100; badslope=100; maxwaterslope=100; badwaterslope=100; "
        "maxwaterdepth=0; badmaxwaterdepth=5;}"
        "[CLASS10]{name=CLAMP; maxslope=200; maxwaterslope=100; badwaterslope=180;}"
        "[CLASS12]{name=STEEP; maxslope=10; badslope=90;}";
    MovementTable table;
    OA_CHECK(movement::load_text(text, sizeof text - 1, &table, nullptr));

    const MovementClass& ground = table.classes[0];
    OA_CHECK(ground.name == 1 && same_name(table.names[0], "GROUND2"));
    OA_CHECK(ground.footprint_x == 2 && ground.footprint_z == 2);
    expect_limits(ground, 20, -10000, 20, -10000, 30, 15, 30, 15);

    expect_open(table.classes[1]);
    OA_CHECK(table.names[1][0] == '\0');

    const MovementClass& wide = table.classes[2];
    OA_CHECK(same_name(table.names[2], "GROUND4"));
    expect_limits(wide, 10, -10000, 10, -10000, 15, 7, 30, 15);

    const MovementClass& water = table.classes[3];
    expect_limits(water, 10000, 13, 10000, 43, 255, 127, 255, 127);

    const MovementClass& ghost = table.classes[7];
    expect_limits(ghost, 10000, -10000, 10000, -10000, 12, 12, 255, 255);

    const MovementClass& hover = table.classes[9];
    expect_limits(hover, 0, -10000, 5, -10000, 100, 100, 100, 100);

    const MovementClass& clamped = table.classes[10];
    expect_limits(clamped, 10000, -10000, 10000, -10000, 100, 100, 100, 100);

    const MovementClass& steep = table.classes[12];
    OA_CHECK(steep.name == 13 && table.names[12][0] != '\0');
    expect_limits(steep, 10000, -10000, 10000, -10000, 10, 10, 255, 127);

    OA_CHECK(movement::find(&table, "water2") == 3);
    OA_CHECK(movement::find(&table, "missing") == -1);
    expect_open(table.classes[11]);
    expect_open(table.classes[31]);
}

void empty_name_is_still_a_class() {
    const char text[] = "[CLASS4]{maxslope=10; maxwaterslope=255;}";
    MovementTable table;
    OA_CHECK(movement::load_text(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.classes[4].name == 5 && table.names[4][0] == '\0');
    expect_limits(table.classes[4], 10000, -10000, 10000, -10000, 10, 5, 255, 127);
    OA_CHECK(movement::find(&table, "") == 4);
    expect_open(table.classes[0]);
}

void load_clears_three_carried_words() {
    const char text[] = "[CLASS0]{name=X; maxslope=10; maxwaterslope=255;}";
    oa::formats::tdf::Document document;
    oa::formats::tdf::document_init(&document);
    OA_CHECK(oa::formats::tdf::parse_text(&document, text, sizeof text - 1, true, nullptr));
    const oa::formats::tdf::Block* block = oa::formats::tdf::find_child(document.root, "CLASS0");
    MovementClass record{};
    std::memset(record.carried, 0x5a, sizeof record.carried);
    std::memset(record.kept, 0x5a, sizeof record.kept);
    record.noted_unit = 0x5a5a5a5au;
    record.near_tick = 0x5a5a5a5au;
    record.far_tick = 0x5a5a5a5au;
    record.max_water_depth = 10000;
    record.min_water_depth = -10000;
    record.max_slope = 255;
    record.max_water_slope = 255;
    movement::load_limits(&record, block);
    OA_CHECK(record.noted_unit == 0);
    OA_CHECK(record.near_tick == 0);
    OA_CHECK(record.far_tick == 0);
    OA_CHECK(record.kept[0] == 0x5a && record.kept[sizeof record.kept - 1] == 0x5a);
    OA_CHECK(record.carried[0] == 0x5a && record.carried[sizeof record.carried - 1] == 0x5a);
    oa::formats::tdf::document_free(&document);
}

void empty_text_fails() {
    MovementTable table;
    table.classes[0].name = 1;
    table.classes[0].max_slope = 0;
    OA_CHECK(!movement::load_text("", 0, &table, nullptr));
    expect_open(table.classes[0]);
    OA_CHECK(!movement::load_text(nullptr, 4, &table, nullptr));
    expect_open(table.classes[31]);
}

void broken_text_fails() {
    const char text[] = "[CLASS0]{name=GROUND2";
    MovementTable table;
    oa::formats::tdf::ParseError error;
    OA_CHECK(!movement::load_text(text, sizeof text - 1, &table, &error));
    expect_open(table.classes[0]);
}

bool ends_with(const std::filesystem::path& path, const char* name) {
    const std::string file = path.filename().string();
    const std::string wanted(name);
    if (file.size() != wanted.size())
        return false;
    for (std::size_t index = 0; index < file.size(); ++index) {
        const char left = file[index] >= 'A' && file[index] <= 'Z'
                              ? static_cast<char>(file[index] - 'A' + 'a')
                              : file[index];
        const char right = wanted[index] >= 'A' && wanted[index] <= 'Z'
                               ? static_cast<char>(wanted[index] - 'A' + 'a')
                               : wanted[index];
        if (left != right)
            return false;
    }
    return true;
}

struct Installed {
    uint32_t slot{};
    const char* name{};
    int16_t footprint_x{};
    int16_t footprint_z{};
    int16_t max_depth{};
    int16_t min_depth{};
    int16_t bad_max{};
    int16_t bad_min{};
    int max_slope{};
    int bad_slope{};
    int max_water_slope{};
    int bad_water_slope{};
};

void installed_classes() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed movement classes");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const oa::AssetData file = store.read("gamedata/moveinfo.tdf");
    OA_CHECK(file.archived);
    OA_CHECK(ends_with(file.source, "V3Rocket.hpi"));

    MovementTable table;
    OA_CHECK(
        movement::load_text(
            reinterpret_cast<const char*>(file.bytes.data()),
            static_cast<uint32_t>(file.bytes.size()),
            &table,
            nullptr
        )
    );

    const Installed expected[] = {
        {0, "GROUND2", 2, 2, 20, -10000, 20, -10000, 30, 15, 30, 15},
        {1, "GROUND3", 3, 3, 20, -10000, 20, -10000, 30, 15, 30, 15},
        {2, "GROUND4", 4, 4, 10, -10000, 10, -10000, 15, 7, 30, 15},
        {3, "WATER2", 2, 2, 10000, 13, 10000, 43, 255, 127, 255, 127},
        {4, "WATER3", 3, 3, 10000, 14, 10000, 44, 255, 127, 255, 127},
        {5, "WATER4", 4, 4, 10000, 15, 10000, 45, 255, 127, 255, 127},
        {6, "WATER5", 5, 5, 10000, 15, 10000, 45, 255, 127, 255, 127},
        {7, "GHOST", 4, 4, 10000, -10000, 10000, -10000, 12, 12, 255, 255},
        {8, "HOVER2", 2, 2, 10000, -10000, 10000, -10000, 30, 30, 255, 255},
        {9, "HOVER3", 3, 3, 0, -10000, 0, -10000, 100, 100, 100, 100},
        {10, "GROUND5", 4, 4, 10, -10000, 10, -10000, 30, 15, 30, 15},
    };
    for (const Installed& item : expected) {
        const MovementClass& record = table.classes[item.slot];
        OA_CHECK(record.name == item.slot + 1);
        OA_CHECK(same_name(table.names[item.slot], item.name));
        OA_CHECK(record.footprint_x == item.footprint_x && record.footprint_z == item.footprint_z);
        expect_limits(
            record,
            item.max_depth,
            item.min_depth,
            item.bad_max,
            item.bad_min,
            item.max_slope,
            item.bad_slope,
            item.max_water_slope,
            item.bad_water_slope
        );
    }
    expect_open(table.classes[11]);
    expect_open(table.classes[31]);
    OA_CHECK(movement::find(&table, "GROUND5") == 10);
    OA_CHECK(movement::find(&table, "hover2") == 8);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_classes();
    else {
        limits_start_open_and_chain();
        empty_name_is_still_a_class();
        load_clears_three_carried_words();
        empty_text_fails();
        broken_text_fails();
    }
    return oa::test::check_exit_status();
}
