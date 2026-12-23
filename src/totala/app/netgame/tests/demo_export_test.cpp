// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The demo export's line formats, on a small world: health and build in
// 65536ths, positions as whole world units, velocity from the callback, and
// the header, event, economy and end lines in their key order; a live match's
// lines from the match's reports; and a reader following the file while it is
// written, which only ever finds whole lines.
#include "demo_export.hpp"

#include "oa/core/player.h"
#include "oa/core/player_setup.h"
#include "oa/core/projectile.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"
#include "oa/core/world.h"
#include "oa/formats/tad.hpp"
#include "oa/netgame/frame.hpp"
#include "oa/netgame/network.hpp"
#include "oa/netgame/records.hpp"
#include "oa/netgame/wire_rules.hpp"
#include "oa/session/demo.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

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
        world.game.players[0].alliance[0] = 1;
        world.game.players[0].alliance[1] = 1;
        world.game.players[1].alliance[1] = 1;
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
        R"({"kind":"end","tick":90,"players":[{"slot":0,"units":2,"commander":true,"allies":[1]},{"slot":1,"units":1,"commander":false,"allies":[]}],"summary":"demo summary: say \"done\""})"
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
        "{\"kind\":\"header\",\"format\":1,\"map\":\"Dry River\",\"recorder\":\"0.93\xC3\x9F"
        "2\",\"unit_table_sha256\":\"\",\"mod\":null,\"players\":[]}\n"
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

void check_amounts(const std::filesystem::path& directory) {
    const auto path = directory / "amounts.jsonl";
    {
        oa::app::DemoExport out(path);
        out.write_give(1, 0, 1, "metal", std::numeric_limits<float>::quiet_NaN());
        out.write_give(2, 0, 1, "energy", std::numeric_limits<float>::infinity());
        out.close();
    }
    expect_same(
        read_text(path),
        "{\"kind\":\"give\",\"tick\":1,\"from\":0,\"to\":1,\"what\":\"metal\",\"amount\":null}\n"
        "{\"kind\":\"give\",\"tick\":2,\"from\":0,\"to\":1,\"what\":\"energy\",\"amount\":null}\n"
    );
}

/// A status datagram as playback reads it: a frame header, then the lobby block.
std::vector<uint8_t> status_datagram(const oa::PlayerSetupInfo& info) {
    std::vector<uint8_t> frame(oa::netgame::frame_header_bytes, 0xff);
    frame.push_back(static_cast<uint8_t>(oa::netgame::RecordType::player_info));
    const auto* block = reinterpret_cast<const uint8_t*>(&info);
    frame.insert(frame.end(), block, block + sizeof info);
    return oa::netgame::network::encode_frame(frame, false);
}

void check_header(const std::filesystem::path& directory) {
    oa::formats::tad::Demo demo;
    oa::formats::tad::Player core_chunk;
    core_chunk.number = 1;
    core_chunk.side = 7;
    core_chunk.color = 1;
    core_chunk.name.push_back(static_cast<char>(0x80));
    demo.players.push_back(core_chunk);
    oa::formats::tad::Player watcher_chunk;
    watcher_chunk.number = 2;
    watcher_chunk.side = 2;
    watcher_chunk.color = 9;
    watcher_chunk.name = "Eye";
    demo.players.push_back(watcher_chunk);
    oa::formats::tad::Player numbered;
    numbered.number = 3;
    numbered.side = 4;
    numbered.color = 2;
    numbered.name = "Dee";
    demo.players.push_back(numbered);

    oa::PlayerSetupInfo core_info{};
    core_info.side = static_cast<uint8_t>(oa::formats::tad::RecordedSide::core);
    core_info.color = 6;
    oa::PlayerSetupInfo watcher_info{};
    watcher_info.side = 2;
    watcher_info.color = 3;
    watcher_info.options = OA_SETUP_OPTION_WATCHER;
    const auto core_bytes = status_datagram(core_info);
    const auto watcher_bytes = status_datagram(watcher_info);
    oa::formats::tad::PlayerStatus core_status;
    core_status.number = 1;
    core_status.datagram = core_bytes;
    oa::formats::tad::PlayerStatus watcher_status;
    watcher_status.number = 2;
    watcher_status.datagram = watcher_bytes;
    demo.statuses.push_back(core_status);
    demo.statuses.push_back(watcher_status);

    const auto core = oa::session::demo::demo_recorded_player(demo, demo.players[0]);
    const auto watcher = oa::session::demo::demo_recorded_player(demo, demo.players[1]);
    const auto other = oa::session::demo::demo_recorded_player(demo, demo.players[2]);
    OA_CHECK(core.from_status && core.info.side == core_info.side && core.info.color == 6);
    OA_CHECK(
        watcher.from_status && (watcher.info.options & OA_SETUP_OPTION_WATCHER) != 0 &&
        watcher.info.color == 3
    );
    OA_CHECK(!other.from_status && other.info.side == 4 && other.info.color == 2);

    oa::app::DemoExportHeader described;
    described.map = "Dry River";
    described.players.push_back(
        oa::app::header_player(0, core.info.side, core.info.color, false, demo.players[0].name)
    );
    described.players.push_back(
        oa::app::header_player(
            1,
            watcher.info.side,
            watcher.info.color,
            (watcher.info.options & OA_SETUP_OPTION_WATCHER) != 0,
            demo.players[1].name
        )
    );
    described.players.push_back(
        oa::app::header_player(2, other.info.side, other.info.color, false, demo.players[2].name)
    );
    OA_CHECK(described.players[0].side == "core" && described.players[0].colour == 6);
    OA_CHECK(described.players[1].side == "watcher" && described.players[1].colour == 3);
    OA_CHECK(described.players[2].side == "4" && described.players[2].colour == 2);

    const auto path = directory / "header.jsonl";
    {
        oa::app::DemoExport out(path);
        out.write_header(described);
        out.close();
    }
    expect_same(
        read_text(path),
        "{\"kind\":\"header\",\"format\":1,\"map\":\"Dry River\",\"recorder\":\"\","
        "\"unit_table_sha256\":\"\",\"mod\":null,\"players\":["
        "{\"slot\":0,\"side\":\"core\",\"colour\":6,\"name\":\"\xE2\x82\xAC\"},"
        "{\"slot\":1,\"side\":\"watcher\",\"colour\":3,\"name\":\"Eye\"},"
        "{\"slot\":2,\"side\":\"4\",\"colour\":2,\"name\":\"Dee\"}]}\n"
    );
}

template <class Record>
std::vector<uint8_t> encoded(const Record& record) {
    std::vector<uint8_t> bytes(64);
    std::size_t written = 0;
    OA_CHECK(
        oa::netgame::encode_record(record, bytes.data(), bytes.size(), &written) ==
        oa::netgame::WireError::ok
    );
    bytes.resize(written);
    return bytes;
}

void seat_sender(oa::World& world, uint8_t slot, uint32_t id) {
    auto& player = world.game.players[slot];
    player.in_use = 1;
    player.status = OA_PLAYER_STATUS_MIRRORED;
    player.player_id = id;
    player.index = slot;
    player.first_unit = 1;
}

void check_records(const std::filesystem::path& directory) {
    auto owned =
        std::unique_ptr<oa::World, void (*)(oa::World*)>(oa::world_create(), oa::world_destroy);
    OA_CHECK(owned != nullptr);
    if (owned == nullptr)
        return;
    const oa::WorldCapacity capacity{8, 4, 0};
    OA_CHECK(oa::world_alloc_tables(owned.get(), &capacity) != 0);
    oa::World& world = *owned;
    set_name(world.unit_defs[1].unit_name, sizeof world.unit_defs[1].unit_name, "Scout");
    set_name(world.unit_defs[2].unit_name, sizeof world.unit_defs[2].unit_name, "Yard");
    set_name(world.game.weapon_defs[0].key, sizeof world.game.weapon_defs[0].key, "Bolt");
    oa_weapon_def_set_id(&world.game.weapon_defs[0], 4);
    seat_sender(world, 0, 10);
    seat_sender(world, 1, 11);
    world.game.tick = 15;

    auto& living = world.units[2];
    living.type_index = 1;
    living.id = 2;
    living.owner_index = 0;
    auto& staying = world.units[1];
    staying.type_index = 1;
    staying.id = 1;
    staying.owner_index = 0;
    staying.build_remaining = 1.f;
    auto& leaving = world.units[4];
    leaving.type_index = 1;
    leaving.id = 4;
    leaving.owner_index = 0;

    oa::netgame::ResourceGiveRecord give{};
    give.subtype = 2;
    give.from_id = 10;
    give.to_id = 11;
    give.amount = 2.5f;
    oa::netgame::UnitTransferRecord transfer{};
    transfer.unit_index = 2;
    transfer.new_owner_id = 11;
    oa::netgame::WeaponFireRecord narrow{};
    narrow.weapon_id = 4;
    narrow.source_unit_index = 5;
    narrow.target[0] = 8 << 16;
    narrow.target[2] = 2 << 16;
    oa::netgame::WideWeaponFireRecord wide{};
    wide.weapon_id = 9;
    wide.source_unit_index = 5;
    wide.target_unit_index = 6;
    wide.target[0] = 1 << 16;
    wide.target[2] = (2 << 16) + 5;
    oa::netgame::UnitKilledRecord empty_kill{};
    empty_kill.unit_index = 3;
    oa::netgame::UnitKilledRecord live_kill{};
    live_kill.unit_index = 2;

    const auto path = directory / "records.jsonl";
    std::vector<oa::app::DemoExportWatch> seen;
    {
        oa::app::DemoExport out(path);
        const auto protocol = oa::netgame::recorder_protocol_plain;
        const auto admit = [&](const std::vector<uint8_t>& bytes) {
            out.admit_record(world, 10, protocol, bytes.data(), bytes.size());
        };
        admit(encoded(give));
        admit(encoded(transfer));
        admit(encoded(narrow));
        admit(encoded(wide));
        admit(encoded(empty_kill));
        out.remember_units(world, seen);
        leaving.type_index = 0;
        world.game.tick = 30;
        out.note_frame(world, seen);
        world.game.tick = 40;
        admit(encoded(live_kill));
        living.type_index = 0;
        out.note_frame(world, seen);
        auto& arrived = world.units[6];
        arrived.type_index = 2;
        arrived.id = 6;
        arrived.owner_index = 1;
        arrived.position.x = 9 << 16;
        world.game.tick = 50;
        out.note_frame(world, seen);
        oa::netgame::UnitCreatedRecord repeat{};
        repeat.unit_def_index = 2;
        repeat.unit_index = 6;
        repeat.position[0] = 9 << 16;
        world.game.tick = 60;
        const auto repeated = encoded(repeat);
        out.admit_record(world, 11, protocol, repeated.data(), repeated.size());
        out.note_frame(world, seen);
        oa::netgame::UnitCreatedRecord created{};
        created.unit_def_index = 1;
        created.unit_index = 1;
        created.position[0] = 3 << 16;
        created.position[2] = 4 << 16;
        world.game.tick = 70;
        admit(encoded(created));
        out.note_frame(world, seen);
        staying.build_remaining = 0.f;
        world.game.tick = 90;
        out.note_frame(world, seen);
        staying.build_remaining = 1.f;
        world.game.tick = 100;
        out.note_frame(world, seen);
        staying.build_remaining = 0.f;
        world.game.tick = 110;
        out.note_frame(world, seen);
        auto& corpse = world.units[3];
        corpse.type_index = 1;
        corpse.id = 3;
        corpse.owner_index = 0;
        world.game.tick = 120;
        out.note_frame(world, seen);
        oa::netgame::UnitKilledRecord corpse_kill{};
        corpse_kill.unit_index = 3;
        world.game.tick = 130;
        admit(encoded(corpse_kill));
        out.note_frame(world, seen);
        corpse.type_index = 0;
        world.game.tick = 140;
        out.note_frame(world, seen);
        out.close();
    }
    expect_same(
        read_text(path),
        "{\"kind\":\"give\",\"tick\":15,\"from\":0,\"to\":1,\"what\":\"metal\",\"amount\":2.5}\n"
        "{\"kind\":\"give\",\"tick\":15,\"from\":0,\"to\":1,\"what\":\"unit\",\"amount\":1}\n"
        "{\"kind\":\"shot\",\"tick\":15,\"id\":5,\"weapon\":\"Bolt\",\"target\":null,\"x\":8,\"z\":"
        "2}\n"
        "{\"kind\":\"shot\",\"tick\":15,\"id\":5,\"weapon\":\"9\",\"target\":6,\"x\":1,\"z\":2}\n"
        "{\"kind\":\"killed\",\"tick\":30,\"id\":4,\"slot\":0,\"type\":\"Scout\"}\n"
        "{\"kind\":\"killed\",\"tick\":40,\"id\":2,\"slot\":0,\"type\":\"Scout\"}\n"
        "{\"kind\":\"created\",\"tick\":50,\"id\":6,\"slot\":1,\"type\":\"Yard\",\"x\":9,\"z\":0}\n"
        "{\"kind\":\"killed\",\"tick\":70,\"id\":1,\"slot\":0,\"type\":\"Scout\"}\n"
        "{\"kind\":\"created\",\"tick\":70,\"id\":1,\"slot\":0,\"type\":\"Scout\",\"x\":3,\"z\":4}"
        "\n"
        "{\"kind\":\"finished\",\"tick\":90,\"id\":1}\n"
        "{\"kind\":\"created\",\"tick\":120,\"id\":3,\"slot\":0,\"type\":\"Scout\",\"x\":0,\"z\":0}"
        "\n"
        "{\"kind\":\"killed\",\"tick\":130,\"id\":3,\"slot\":0,\"type\":\"Scout\"}\n"
    );
}

void check_alliances() {
    const auto directory = oa::test::make_scratch_directory("F15-demo-export");
    auto owned =
        std::unique_ptr<oa::World, void (*)(oa::World*)>(oa::world_create(), oa::world_destroy);
    OA_CHECK(owned != nullptr);
    if (owned == nullptr)
        return;
    const oa::WorldCapacity capacity{4, 2, 0};
    OA_CHECK(oa::world_alloc_tables(owned.get(), &capacity) != 0);
    oa::World& world = *owned;
    for (uint8_t slot = 0; slot < 4; ++slot)
        world.game.players[slot].alliance[slot] = 1;

    const auto path = directory / "alliances.jsonl";
    {
        oa::app::DemoExport out(path);
        out.note_alliances(0, world, 4);
        world.game.players[0].alliance[2] = 1;
        world.game.players[2].alliance[0] = 1;
        world.game.players[1].alliance[3] = 1;
        world.game.players[3].alliance[1] = 1;
        out.note_alliances(40, world, 4);
        out.note_alliances(41, world, 4);
        world.game.players[0].alliance[2] = 0;
        out.note_alliances(80, world, 4);
        out.close();
    }
    expect_same(
        read_text(path),
        "{\"kind\":\"alliance\",\"tick\":0,\"slot\":0,\"allies\":[]}\n"
        "{\"kind\":\"alliance\",\"tick\":0,\"slot\":1,\"allies\":[]}\n"
        "{\"kind\":\"alliance\",\"tick\":0,\"slot\":2,\"allies\":[]}\n"
        "{\"kind\":\"alliance\",\"tick\":0,\"slot\":3,\"allies\":[]}\n"
        "{\"kind\":\"alliance\",\"tick\":40,\"slot\":0,\"allies\":[2]}\n"
        "{\"kind\":\"alliance\",\"tick\":40,\"slot\":1,\"allies\":[3]}\n"
        "{\"kind\":\"alliance\",\"tick\":40,\"slot\":2,\"allies\":[0]}\n"
        "{\"kind\":\"alliance\",\"tick\":40,\"slot\":3,\"allies\":[1]}\n"
        "{\"kind\":\"alliance\",\"tick\":80,\"slot\":0,\"allies\":[]}\n"
    );
}

void check_tracks_spacing() {
    OA_CHECK(oa::app::demo_export_tracks_ticks == 30);
    OA_CHECK(!oa::app::demo_export_tracks_due(0, 30));
    OA_CHECK(!oa::app::demo_export_tracks_due(29, 30));
    OA_CHECK(oa::app::demo_export_tracks_due(30, 30));
    OA_CHECK(oa::app::demo_export_tracks_due(60, 30));
    OA_CHECK(!oa::app::demo_export_tracks_due(30, 150));
    OA_CHECK(oa::app::demo_export_tracks_due(150, 150));
    OA_CHECK(oa::app::demo_export_tracks_due(1, 1));
    OA_CHECK(!oa::app::demo_export_tracks_due(30, 0));
}

void check_economy(const std::filesystem::path& directory) {
    auto owned =
        std::unique_ptr<oa::World, void (*)(oa::World*)>(oa::world_create(), oa::world_destroy);
    OA_CHECK(owned != nullptr);
    if (owned == nullptr)
        return;
    const oa::WorldCapacity capacity{4, 2, 0};
    OA_CHECK(oa::world_alloc_tables(owned.get(), &capacity) != 0);
    oa::World& world = *owned;
    auto& first = world.game.players[0];
    first.metal = 926.5f;
    first.metal_storage = 1000.f;
    first.metal_produced = 1.75f;
    first.metal_requested = 0.5f;
    first.energy = 9.25f;
    first.energy_storage = 1000.f;
    first.energy_produced = 25.f;
    first.energy_requested = 30.f;

    const oa::app::DemoExportEconomy read = oa::app::DemoExport::economy_of(world, 0);
    OA_CHECK(read.slot == 0 && read.metal == 926.5f && read.metal_storage == 1000.f);
    OA_CHECK(read.metal_income == 1.75f && read.metal_spending == 0.5f);
    OA_CHECK(read.energy == 9.25f && read.energy_storage == 1000.f);
    OA_CHECK(read.energy_income == 25.f && read.energy_spending == 30.f);
    const oa::app::DemoExportEconomy past = oa::app::DemoExport::economy_of(world, OA_PLAYER_COUNT);
    OA_CHECK(past.slot == OA_PLAYER_COUNT && past.metal == 0.f && past.energy_spending == 0.f);

    const auto path = directory / "economy.jsonl";
    {
        oa::app::DemoExport out(path);
        const oa::app::DemoExportEconomy rows[] = {
            read,
            oa::app::DemoExport::economy_of(world, 1),
        };
        out.write_economy(30, rows);
        out.write_economy(60, {});
        out.close();
    }
    expect_same(
        read_text(path),
        "{\"kind\":\"economy\",\"tick\":30,\"players\":[[0,926.5,1000,1.75,0.5,9.25,1000,25,30],"
        "[1,0,0,0,0,0,0,0,0]]}\n"
        "{\"kind\":\"economy\",\"tick\":60,\"players\":[]}\n"
    );
}

void check_live_lines(const std::filesystem::path& directory) {
    auto owned =
        std::unique_ptr<oa::World, void (*)(oa::World*)>(oa::world_create(), oa::world_destroy);
    OA_CHECK(owned != nullptr);
    if (owned == nullptr)
        return;
    const oa::WorldCapacity capacity{8, 4, 0};
    OA_CHECK(oa::world_alloc_tables(owned.get(), &capacity) != 0);
    oa::World& world = *owned;
    set_name(world.unit_defs[1].unit_name, sizeof world.unit_defs[1].unit_name, "Lead");
    world.unit_defs[1].max_damage = 100;
    set_name(world.unit_defs[2].unit_name, sizeof world.unit_defs[2].unit_name, "Yard");
    world.unit_defs[2].max_damage = 100;
    set_name(world.game.weapon_defs[0].key, sizeof world.game.weapon_defs[0].key, "Bolt");
    oa_weapon_def_set_id(&world.game.weapon_defs[0], 4);

    // The commander is on the field when the export opens.
    auto& lead = world.units[1];
    lead.type_index = 1;
    lead.id = 1;
    lead.owner_index = 0;
    lead.position.x = 100 << 16;
    lead.position.z = 200 << 16;
    lead.health = 100;
    lead.build_remaining = 0.f;

    const auto path = directory / "live.jsonl";
    {
        oa::app::DemoExport out(path, oa::app::DemoExportFlush::by_caller);
        std::vector<oa::app::DemoExportWatch> seen;
        out.introduce_units(world, seen);
        OA_CHECK(seen.size() == world.unit_slot_count && seen[1].occupied && seen[1].finished);

        // Tick 5: the commander starts a yard, which the match reports created.
        world.game.tick = 5;
        auto& yard = world.units[3];
        yard.type_index = 2;
        yard.id = 3;
        yard.owner_index = 0;
        yard.position.x = (120 << 16) + 7;
        yard.position.z = 210 << 16;
        yard.health = 1;
        yard.build_remaining = 1.f;
        out.note_created(world, 3);
        out.note_created(world, 6); // an empty slot writes nothing
        out.note_frame(world, seen);

        // Tick 40: the yard is finished by the commander's work.
        world.game.tick = 40;
        yard.build_remaining = 0.f;
        out.note_finished(world, 3, 1);
        out.note_frame(world, seen);

        // Tick 50: a shot at the yard, a shot at the ground, a gift, then the
        // yard dies and leaves its slot.
        world.game.tick = 50;
        oa::Projectile shot{};
        shot.def = oa::oa_ref_from_index(0);
        shot.source = oa::oa_unit_ref_from_slot(1);
        shot.target.x = 7 << 16;
        shot.target.z = 9 << 16;
        const oa::FixedVec3 aim{(30 << 16) + 1, 0, -(40 << 16)};
        out.note_shot(world, shot, &aim, 3);
        out.note_shot(world, shot, nullptr, 0);
        out.note_given(world, 0, 1);
        out.note_died(world, 3);
        out.note_died(world, 3); // the same death again writes nothing
        yard.type_index = 0;
        out.note_frame(world, seen);
        out.close();
    }
    expect_same(
        read_text(path),
        "{\"kind\":\"created\",\"tick\":0,\"id\":1,\"slot\":0,\"type\":\"Lead\",\"x\":100,\"z\":"
        "200}\n"
        "{\"kind\":\"created\",\"tick\":5,\"id\":3,\"slot\":0,\"type\":\"Yard\",\"x\":120,\"z\":"
        "210}\n"
        "{\"kind\":\"builder\",\"tick\":40,\"id\":3,\"builder\":1}\n"
        "{\"kind\":\"finished\",\"tick\":40,\"id\":3}\n"
        "{\"kind\":\"shot\",\"tick\":50,\"id\":1,\"weapon\":\"Bolt\",\"target\":3,\"x\":30,\"z\":-"
        "40}\n"
        "{\"kind\":\"shot\",\"tick\":50,\"id\":1,\"weapon\":\"Bolt\",\"target\":null,\"x\":7,\"z\":"
        "9}\n"
        "{\"kind\":\"give\",\"tick\":50,\"from\":0,\"to\":1,\"what\":\"unit\",\"amount\":1}\n"
        "{\"kind\":\"killed\",\"tick\":50,\"id\":3,\"slot\":0,\"type\":\"Yard\"}\n"
    );
}

/// The bytes a reader that follows the file finds past what it has read.
///
/// @param path the file
/// @param offset how much of it the reader already has; advanced
/// @return the new bytes
std::string read_on(const std::filesystem::path& path, std::size_t& offset) {
    const std::string whole = read_text(path);
    OA_CHECK(whole.size() >= offset);
    if (whole.size() < offset)
        return {};
    std::string added = whole.substr(offset);
    offset = whole.size();
    return added;
}

void check_tailing_reader(const std::filesystem::path& directory) {
    auto owned =
        std::unique_ptr<oa::World, void (*)(oa::World*)>(oa::world_create(), oa::world_destroy);
    OA_CHECK(owned != nullptr);
    if (owned == nullptr)
        return;
    const oa::WorldCapacity capacity{8, 2, 0};
    OA_CHECK(oa::world_alloc_tables(owned.get(), &capacity) != 0);
    oa::World& world = *owned;
    set_name(world.unit_defs[1].unit_name, sizeof world.unit_defs[1].unit_name, "Scout");
    world.unit_defs[1].max_damage = 10;
    for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
        world.units[slot].type_index = 1;
        world.units[slot].id = static_cast<uint16_t>(slot);
        world.units[slot].health = 10;
    }

    const auto path = directory / "tail.jsonl";
    std::size_t offset = 0;
    std::size_t lines = 0;
    oa::app::DemoExport out(path, oa::app::DemoExportFlush::by_caller);
    // A reader that follows the file finds it empty until the first flush,
    // and after each flush whole lines only: every line it reads ends with
    // a newline and is one JSON object.
    for (uint32_t tick = 1; tick <= 200; ++tick) {
        world.game.tick = tick;
        // Far more than a playback's 64 KiB chunk before the tick's flush.
        for (uint32_t shot = 0; shot < 40; ++shot)
            out.write_shot(tick, shot % 7 + 1, "Bolt", std::nullopt, static_cast<int32_t>(tick), 0);
        out.write_tracks(tick, world, nullptr, nullptr);
        OA_CHECK(read_on(path, offset).empty());
        out.flush_lines();
        const std::string added = read_on(path, offset);
        OA_CHECK(!added.empty() && added.back() == '\n');
        std::size_t start = 0;
        while (start < added.size()) {
            const auto end = added.find('\n', start);
            OA_CHECK(end != std::string::npos);
            if (end == std::string::npos)
                break;
            const std::string_view line(added.data() + start, end - start);
            OA_CHECK(line.size() >= 2 && line.front() == '{' && line.back() == '}');
            start = end + 1;
            ++lines;
        }
    }
    out.close();
    OA_CHECK(lines == 200u * 41u);
    OA_CHECK(read_on(path, offset).empty());
}

} // namespace

int main() {
    const auto directory = oa::test::make_scratch_directory("F02-demo-export");
    check_lines();
    check_gifts();
    check_amounts(directory);
    check_header(directory);
    check_records(directory);
    check_alliances();
    const auto live = oa::test::make_scratch_directory("R27-demo-export");
    check_tracks_spacing();
    check_economy(live);
    check_live_lines(live);
    check_tailing_reader(live);
    return oa::test::check_exit_status();
}
