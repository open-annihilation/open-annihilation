// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The demo export's line formats, on a small world: health and build in
// 65536ths, positions as whole world units, velocity from the callback, and
// the header, event and end lines in their key order.
#include "demo_export.hpp"

#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

void expect_same(const std::string& actual, const std::string& expected) {
    OA_CHECK(actual == expected);
    if (actual != expected)
        std::fprintf(stderr, "actual:\n%s\nexpected:\n%s\n", actual.c_str(), expected.c_str());
}

std::string read_text(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    OA_CHECK(static_cast<bool>(in));
    std::string text;
    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    in.seekg(0);
    if (size > 0) {
        text.resize(static_cast<std::size_t>(size));
        in.read(text.data(), static_cast<std::streamsize>(text.size()));
    }
    return text;
}

void set_name(char* field, std::size_t size, std::string_view name) {
    std::size_t used = 0;
    while (used + 1 < size && used < name.size()) {
        field[used] = name[used];
        ++used;
    }
    if (size != 0)
        field[used] = '\0';
}

void sample_velocity(void*, uint16_t id, int32_t& along_x, int32_t& along_z) {
    if (id == 2) {
        along_x = 131072;
        along_z = -65536;
        return;
    }
    along_x = 7;
    along_z = 9;
}

void check_lines() {
    const auto directory = oa::test::make_scratch_directory("F02-demo-export");
    const auto path = directory / "events.jsonl";
    {
        std::ofstream stale(path, std::ios::binary | std::ios::trunc);
        OA_CHECK(static_cast<bool>(stale));
        stale << "stale\n";
    }

    auto owned =
        std::unique_ptr<oa::World, void (*)(oa::World*)>(oa::world_create(), oa::world_destroy);
    OA_CHECK(owned != nullptr);
    if (owned == nullptr)
        return;
    const oa::WorldCapacity capacity{8, 4, 0};
    OA_CHECK(oa::world_alloc_tables(owned.get(), &capacity) != 0);
    oa::World& world = *owned;
    set_name(world.unit_defs[1].unit_name, sizeof world.unit_defs[1].unit_name, "Scout");
    world.unit_defs[1].max_damage = 3000;
    set_name(world.unit_defs[2].unit_name, sizeof world.unit_defs[2].unit_name, "Yard");
    set_name(world.unit_defs[3].unit_name, sizeof world.unit_defs[3].unit_name, "Lead");
    world.unit_defs[3].max_damage = 100;
    world.unit_defs[3].abilities = OA_UNIT_DEF_ABILITY_COMMANDER;

    auto& scout = world.units[1];
    scout.type_index = 1;
    scout.id = 2;
    scout.owner_index = 0;
    scout.position.x = (10 << 16) + 100;
    scout.position.z = -((3 << 16) + 50);
    scout.health = 1500;
    scout.build_remaining = 0.f;
    scout.movement = 1;

    auto& yard = world.units[2];
    yard.type_index = 2;
    yard.id = 1;
    yard.owner_index = 1;
    yard.health = 40;
    yard.build_remaining = 1.f;
    yard.movement = 0;

    auto& lead = world.units[5];
    lead.type_index = 3;
    lead.id = 5;
    lead.owner_index = 0;
    lead.health = 100;
    lead.build_remaining = 0.25f;
    lead.movement = 0;

    std::string awkward("a\"b\\c");
    awkward.push_back('\x01');
    oa::app::DemoExportHeader described;
    described.map = "Dry River";
    described.recorder = "recorder-1";
    described.unit_table_sha256 = "abc";
    described.players.push_back({0, "arm", 2, awkward});
    described.players.push_back({1, "core", 4, "Blue"});

    {
        oa::app::DemoExport out(path);
        out.write_header(described);
        out.write_tracks(30, world, sample_velocity, nullptr);
        out.write_created(4, 2, 0, "Scout", 10, -3);
        out.write_builder(5, 2, 5);
        out.write_finished(40, 2);
        out.write_killed(80, 2, 0, "Scout");
        out.write_shot(9, 5, "Bolt", std::nullopt, 4, 7);
        out.write_shot(10, 5, "Bolt", 2, 4, 7);
        out.write_give(11, 0, 1, "metal", 1.5f);
        out.write_give(12, 1, 0, "energy", 1.f);
        out.write_give(13, 0, 1, "unit", 1.f);
        world.units[1].type_index = 0;
        world.units[2].type_index = 0;
        world.units[5].type_index = 0;
        out.write_tracks(60, world, sample_velocity, nullptr);
        world.units[1].type_index = 1;
        world.units[2].type_index = 2;
        world.units[5].type_index = 3;
        const oa::app::DemoExportSeat seats[] = {
            oa::app::DemoExport::seat_of(world, 0),
            oa::app::DemoExport::seat_of(world, 1),
        };
        OA_CHECK(seats[0].slot == 0 && seats[0].units == 2 && seats[0].commander);
        OA_CHECK(seats[1].slot == 1 && seats[1].units == 1 && !seats[1].commander);
        out.write_end(90, seats, "demo summary: say \"done\"");
        out.close();
    }

    const char* expected =
        R"({"kind":"header","format":1,"map":"Dry River","recorder":"recorder-1","unit_table_sha256":"abc","mod":null,"players":[{"slot":0,"side":"arm","colour":2,"name":"a\"b\\c\u0001"},{"slot":1,"side":"core","colour":4,"name":"Blue"}]})"
        "\n"
        R"({"kind":"tracks","tick":30,"units":[[1,1,"Yard",0,0,0,0,0,0],[2,0,"Scout",10,-3,32768,65536,131072,-65536],[5,0,"Lead",0,0,65536,49152,0,0]]})"
        "\n"
        R"({"kind":"created","tick":4,"id":2,"slot":0,"type":"Scout","x":10,"z":-3})"
        "\n"
        R"({"kind":"builder","tick":5,"id":2,"builder":5})"
        "\n"
        R"({"kind":"finished","tick":40,"id":2})"
        "\n"
        R"({"kind":"killed","tick":80,"id":2,"slot":0,"type":"Scout"})"
        "\n"
        R"({"kind":"shot","tick":9,"id":5,"weapon":"Bolt","target":null,"x":4,"z":7})"
        "\n"
        R"({"kind":"shot","tick":10,"id":5,"weapon":"Bolt","target":2,"x":4,"z":7})"
        "\n"
        R"({"kind":"give","tick":11,"from":0,"to":1,"what":"metal","amount":1.5})"
        "\n"
        R"({"kind":"give","tick":12,"from":1,"to":0,"what":"energy","amount":1})"
        "\n"
        R"({"kind":"give","tick":13,"from":0,"to":1,"what":"unit","amount":1})"
        "\n"
        R"({"kind":"tracks","tick":60,"units":[]})"
        "\n"
        R"({"kind":"end","tick":90,"players":[{"slot":0,"units":2,"commander":true},{"slot":1,"units":1,"commander":false}],"summary":"demo summary: say \"done\""})"
        "\n";
    const std::string written = read_text(path);
    expect_same(written, expected);
    OA_CHECK(written.find("stale") == std::string::npos);

    described.mod = oa::app::DemoExportMod{"ridge", "ridge@28"};
    described.players.clear();
    described.recorder.clear();
    described.unit_table_sha256.clear();
    const auto mod_path = directory / "mod.jsonl";
    {
        oa::app::DemoExport out(mod_path);
        out.write_header(described);
        out.close();
    }
    expect_same(
        read_text(mod_path),
        "{\"kind\":\"header\",\"format\":1,\"map\":\"Dry River\",\"recorder\":\"\","
        "\"unit_table_sha256\":\"\",\"mod\":{\"id\":\"ridge\",\"version\":\"ridge@28\"},"
        "\"players\":[]}\n"
    );

    // A recorder may store a byte above 127. The line stays UTF-8.
    described.mod.reset();
    described.recorder = "0.93";
    described.recorder.push_back(static_cast<char>(0xdf));
    described.recorder.push_back('2');
    const auto latin_path = directory / "latin.jsonl";
    {
        oa::app::DemoExport out(latin_path);
        out.write_header(described);
        out.close();
    }
    expect_same(
        read_text(latin_path),
        "{\"kind\":\"header\",\"format\":1,\"map\":\"Dry River\",\"recorder\":\"0.93\\u00df2\","
        "\"unit_table_sha256\":\"\",\"mod\":null,\"players\":[]}\n"
    );

    bool refused = false;
    try {
        oa::app::DemoExport missing(directory / "missing" / "no.jsonl");
        (void)missing;
    } catch (const std::runtime_error& error) {
        refused = std::string_view(error.what()) == "could not write the demo export";
    }
    OA_CHECK(refused);
}

void check_gifts() {
    OA_CHECK(oa::app::resource_gift(1) == "energy");
    OA_CHECK(oa::app::resource_gift(2) == "metal");
    OA_CHECK(oa::app::resource_gift(3).empty());
    OA_CHECK(oa::app::resource_gift(0).empty());
}

} // namespace

int main() {
    check_lines();
    check_gifts();
    return oa::test::check_exit_status();
}
