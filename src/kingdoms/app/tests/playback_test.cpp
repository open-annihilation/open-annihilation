// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Plays every corpus recording to its end in the battle the game runs, and
// stops two of them part way. Expected places come from the recordings: a
// placement record holds a commander's start, and a player's full unit states,
// one each tick, hold where a unit stood on that tick.

#include "match_keys.hpp"
#include "match_setup.hpp"
#include "skirmish.hpp"
#include "packet_capture.hpp"
#include "terrain.hpp"

#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

using namespace oa::kingdoms;
using oa::test::capture::Recording;

/// Plays a recording to a tick.
/// @param[out] live keeps the battle open for more steps, absent for a bounded run
/// @return why the battle stopped early, empty when it reached the tick
std::string play_to(
    oa::AssetStore& store,
    const session::demo::Watch& watch,
    std::size_t ticks,
    std::string& report,
    bool& completed,
    app::LiveBattle* live = nullptr
) {
    // An open battle reads its keys after this call.
    static app::BattleKeyboard keyboard{};
    std::optional<present::surface::Frame> frame{std::in_place, 640, 480};
    // A recording is always played with the installed units, whatever is asked for.
    const std::vector<oa::data::mutators::ResolvedMutator> asked(1);
    return app::check_terrain(
        keyboard,
        store,
        watch.map,
        false,
        ticks,
        frame,
        report,
        completed,
        7,
        {},
        nullptr,
        false,
        nullptr,
        live,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        {},
        nullptr,
        nullptr,
        asked,
        {},
        false,
        {},
        {},
        {},
        {},
        &watch
    );
}

/// Plays a recording to a tick and returns what the battle reported.
std::string play(oa::AssetStore& store, const session::demo::Watch& watch, std::size_t ticks) {
    std::string report;
    bool completed = false;
    const auto problem = play_to(store, watch, ticks, report, completed);
    if (!problem.empty())
        std::fprintf(stderr, "%s\n", problem.c_str());
    OA_CHECK(problem.empty());
    OA_CHECK(completed);
    return report;
}

int count(std::string_view text, std::string_view part) {
    int found = 0;
    for (auto at = text.find(part); at != std::string_view::npos; at = text.find(part, at + 1))
        ++found;
    return found;
}

void expect(const std::string& report, std::initializer_list<const char*> parts) {
    for (const auto* part : parts) {
        const bool found = report.find(part) != std::string::npos;
        if (!found)
            std::fprintf(stderr, "missing: %s\n%s\n", part, report.c_str());
        OA_CHECK(found);
    }
}

struct Capture {
    const char* folder{};
    uint32_t host_last{};
    uint32_t join_last{};
    /// The places the two placement records name.
    const char* join_unit{};
    const char* host_unit{};
};

constexpr Capture captures[] = {
    {"2026-12-12-two-client-tcp",
     1939,
     1933,
     "slot 44 ARAKING #14 XYZ 225443840,4063232,39845888 ",
     "slot 252 ARAKING #14 XYZ 38797312,4063232,199229440 "},
    {"two-player-aramon",
     1945,
     1957,
     "slot 145 ARAKING #14 XYZ 38797312,4063232,199229440 ",
     "slot 295 ARAKING #14 XYZ 225443840,4063232,39845888 "},
    {"password",
     1910,
     2522,
     "slot 26 ARAKING #14 XYZ 38797312,4063232,199229440 ",
     "slot 156 ARAKING #14 XYZ 225443840,4063232,39845888 "},
    {"chat",
     1921,
     1933,
     "slot 114 ARAKING #14 XYZ 225443840,4063232,39845888 ",
     "slot 264 TARNECRO #59 XYZ 38797312,4063232,199229440 "},
    {"team-change",
     1939,
     1951,
     "slot 42 ARAKING #14 XYZ 225443840,4063232,39845888 ",
     "slot 192 TARNECRO #59 XYZ 38797312,4063232,199229440 "},
};

std::string ended(uint32_t tick) {
    return "Recording ended at tick " + std::to_string(tick) + ", ";
}

/// The state line the battle prints for a tick.
std::string state_at(const std::string& report, const char* tick) {
    const auto at = report.find(std::string("Tick ") + tick + ": state ");
    OA_CHECK(at != std::string::npos);
    return at == std::string::npos ? std::string{} : report.substr(at, report.find('\n', at) - at);
}

void captures_play_to_their_ends(oa::AssetStore& store, const std::filesystem::path& corpus) {
    for (const auto& pin : captures) {
        const auto folder = corpus / "captures" / pin.folder;
        const auto host_watch =
            session::demo::prepare_watch(Recording(folder / "host.pcap").file());
        const auto join_watch =
            session::demo::prepare_watch(Recording(folder / "join.pcap").file());
        OA_CHECK(host_watch.last_tick == pin.host_last);
        OA_CHECK(join_watch.last_tick == pin.join_last);
        const auto host = play(store, host_watch, pin.host_last);
        const auto join = play(store, join_watch, pin.join_last);
        for (const auto* report : {&host, &join}) {
            expect(
                *report,
                {"Loading screen players: Join 100% Host 100%\n",
                 "Recorded player Join: ARAMON, colour 1, slots 1-150,",
                 "slots 151-300,",
                 pin.join_unit,
                 pin.host_unit}
            );
            OA_CHECK(count(*report, "FINAL slot ") == 2);
        }
        expect(host, {ended(pin.host_last).c_str()});
        expect(join, {ended(pin.join_last).c_str()});
        // The two machines recorded one match, so their battles agree on the way.
        OA_CHECK(state_at(host, "1000") == state_at(join, "1000"));
    }
}

void relay_logs_play_to_their_ends(oa::AssetStore& store, const std::filesystem::path& corpus) {
    const auto folder = corpus / "relay" / "513a65dedcef72";
    const auto steve = session::demo::prepare_watch(folder / "513a65dedcef72-steve-out.rec.zst");
    OA_CHECK(steve.last_tick == 16986);

    // The monarch is placed, walks, and stands at two further places. Its full
    // states at ticks 525 and 925 hold 5896,62,3504 and 5912,68,3415 world units.
    const auto start = play(store, steve, 325);
    expect(start, {"FINAL slot 126 ARAKING #14 XYZ 382730240,4849664,217055232 "});
    // Only a network match and the end of a recording sum up the units.
    OA_CHECK(start.find("Unit digest ") == std::string::npos);
    OA_CHECK(count(start, "FINAL slot ") == 1);
    const auto walked = play(store, steve, 525);
    expect(walked, {"FINAL slot 126 ARAKING #14 XYZ 386400256,4063232,229638144 "});
    // The lodestone's placement record is sent on tick 460.
    expect(walked, {"FINAL slot 169 ARALODE #16 XYZ 389021696,4063232,230686720 "});
    const auto later = play(store, steve, 925);
    expect(
        later,
        {"FINAL slot 126 ARAKING #14 XYZ 387448832,4456448,223805440 ",
         // Placed on tick 838.
         "FINAL slot 81 ARAKEEP #13 XYZ 392691712,4063232,216006656 "}
    );
    OA_CHECK(later.find("Recording ended") == std::string::npos);

    // steve's units outlive the battle and all die as steve leaves, on the last tick.
    OA_CHECK(count(play(store, steve, 16985), "FINAL slot ") == 46);
    const auto steve_end = play(store, steve, 16986);
    expect(
        steve_end,
        {"Loading screen players: steve 100% Player 2 100%\n",
         "Recorded player Player 2: TAROS, colour 1, slots 201-400,",
         ended(16986).c_str(),
         // The log's last status record holds 4 kills and the score 208. The units
         // that die as steve leaves come after it and add to the losses.
         "Recorded player steve ended with 4 kills, ",
         " losses, score 208.\n",
         // The battle counts the other side from steve's losses, and reaches the
         // figures the other player's own log ends with.
         "Recorded player Player 2 ended with 15 kills, ",
         " losses, score 167.\n"}
    );
    OA_CHECK(count(steve_end, "FINAL slot ") == 0);

    // The guest's monarch, its last unit, dies on tick 16664.
    const auto second = session::demo::prepare_watch(folder / "513a65dedcef72-second-out.rec.zst");
    OA_CHECK(second.last_tick == 16971);
    const auto alive = play(store, second, 16663);
    expect(alive, {"FINAL slot 260 TARNECRO #59 "});
    OA_CHECK(count(alive, "FINAL slot ") == 1);
    const auto second_end = play(store, second, 16971);
    expect(
        second_end,
        {"Loading screen players: Player 1 100% second 100%\n",
         "Recorded player second: TAROS, colour 1, slots 201-400,",
         ended(16971).c_str(),
         "ended with 15 kills, 5 losses, score 167.\n"}
    );
    OA_CHECK(count(second_end, "FINAL slot ") == 0);
}

/// A record that names no unit of the battle stops the recording.
void unplayable_records_stop_the_battle(
    oa::AssetStore& store, const std::filesystem::path& corpus
) {
    using sim::core::units::UnitSpawnMessage;
    const auto watch = session::demo::prepare_watch(
        corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst"
    );
    const auto problem = [&](const session::demo::Watch& changed, std::size_t ticks) {
        std::string report;
        bool completed = false;
        return play_to(store, changed, ticks, report, completed);
    };
    // The first record is the monarch's placement.
    const auto placed = [&](uint16_t type, uint16_t slot) {
        auto changed = watch;
        auto& bytes = changed.records.front().bytes;
        UnitSpawnMessage message{};
        OA_CHECK(bytes.size() == sizeof message);
        std::memcpy(&message, bytes.data(), sizeof message);
        message.type = type;
        message.slot = slot;
        std::memcpy(bytes.data(), &message, sizeof message);
        return problem(changed, 1);
    };
    constexpr auto refused = "Match stopped at a recorded game record.";
    constexpr uint16_t monarch = 14, types = 70, last_slot = 200;
    OA_CHECK(placed(monarch, 1).empty());
    OA_CHECK(placed(monarch, last_slot).empty());
    OA_CHECK(placed(monarch, 0) == refused);
    OA_CHECK(placed(monarch, last_slot + 1) == refused);
    OA_CHECK(placed(0, 1) == refused);
    OA_CHECK(placed(types + 1, 1) == refused);

    // A second unit cannot take the slot of a live one.
    auto twice = watch;
    twice.records.insert(twice.records.begin(), twice.records.front());
    OA_CHECK(problem(twice, 1) == refused);

    // Three seats hold 200 slots each: the two players and the watcher.
    const auto struck = [&](uint16_t target) {
        auto changed = watch;
        const sim::combat::HitRecord message{.record_type = 0x08, .target = target};
        session::demo::WatchRecord record{
            std::vector<uint8_t>(sizeof message), watch.records.front().sender, 1
        };
        std::memcpy(record.bytes.data(), &message, sizeof message);
        const auto at =
            std::ranges::upper_bound(changed.records, 1u, {}, &session::demo::WatchRecord::tick);
        changed.records.insert(at, record);
        return problem(changed, 1);
    };
    OA_CHECK(struck(1).empty());
    OA_CHECK(struck(600).empty());
    OA_CHECK(struck(0) == refused);
    OA_CHECK(struck(601) == refused);

    auto other_units = watch;
    other_units.names_checksum ^= 0x10000;
    OA_CHECK(
        problem(other_units, 1) ==
        "The recording was played with other unit files than this installation's."
    );
    OA_CHECK(problem(watch, 16987) == "The recording ends at tick 16986.");
}

/// The recorded speed drives a battle on the display's clock. A battle of one
/// tick a frame keeps its own pace.
void recorded_speed_follows_the_display(
    oa::AssetStore& store, const std::filesystem::path& corpus
) {
    auto watch = session::demo::prepare_watch(
        corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-second-out.rec.zst"
    );
    // The last of the log's ten speed records asks for 20. It is moved to tick 3.
    const auto last =
        std::find_if(watch.records.rbegin(), watch.records.rend(), [](const auto& record) {
            return record.bytes.front() == 0x18;
        });
    OA_CHECK(last != watch.records.rend());
    if (last == watch.records.rend())
        return;
    auto record = *last;
    record.tick = 3;
    watch.records.insert(
        std::ranges::upper_bound(watch.records, record.tick, {}, &session::demo::WatchRecord::tick),
        record
    );
    const auto steps = [&](bool fixed) {
        const auto battle = app::begin_battle();
        std::string report;
        bool completed = false;
        OA_CHECK(play_to(store, watch, 0, report, completed, battle.get()).empty());
        present::surface::Frame frame{640, 480};
        std::optional<bool> victory;
        std::vector<std::string> messages;
        // Ten frames pass the record at one tick a frame. The clock gets a few seconds.
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(fixed ? 60 : 10);
        std::string all;
        for (int step = 0; std::chrono::steady_clock::now() < until; ++step) {
            if (fixed ? step == 10 : all.find("Game speed ") != std::string::npos)
                break;
            OA_CHECK(app::step_battle(*battle, victory, store, frame, fixed, messages).empty());
            for (const auto& message : messages)
                all += message + "\n";
            messages.clear();
            if (!fixed)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return all;
    };
    expect(steps(false), {"Game speed 20 at tick 3."});
    OA_CHECK(steps(true).find("Game speed ") == std::string::npos);
}

/// A player who left takes their units with them, on the tick they leave.
void a_departure_ends_the_units(oa::AssetStore& store, const std::filesystem::path& corpus) {
    auto watch = session::demo::prepare_watch(
        corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst"
    );
    // Only the placement of steve's monarch is left of the log. Steve has the first seat.
    constexpr uint32_t last_tick = 5;
    watch.records.resize(1);
    watch.last_tick = last_tick;
    OA_CHECK(watch.seats.front().name == "steve");
    watch.departures.push_back({0, last_tick});
    const auto left = play(store, watch, last_tick);
    expect(left, {ended(last_tick).c_str(), " of 0 units at tick 5."});
    watch.departures.front().seat = 1;
    expect(play(store, watch, last_tick), {ended(last_tick).c_str(), " of 1 units at tick 5."});
}

/// The battle says that the recording has ended, in the message list.
void the_end_is_announced(oa::AssetStore& store, const std::filesystem::path& corpus) {
    auto watch = session::demo::prepare_watch(
        corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst"
    );
    // Only the monarch's placement and one status record are left of the log.
    constexpr uint32_t last_tick = 5;
    const auto status = std::ranges::find_if(watch.records, [](const auto& record) {
        return record.bytes.front() == 0x24;
    });
    OA_CHECK(status != watch.records.end());
    if (status == watch.records.end())
        return;
    auto end = *status;
    end.tick = last_tick;
    watch.records.resize(1);
    watch.records.push_back(end);
    watch.last_tick = last_tick;
    const auto battle = app::begin_battle();
    std::string report;
    bool completed = false;
    OA_CHECK(play_to(store, watch, 0, report, completed, battle.get()).empty());
    present::surface::Frame frame{640, 480};
    std::optional<bool> victory;
    std::vector<std::string> messages;
    std::vector<std::vector<uint16_t>> shown;
    for (uint32_t tick = 1; tick <= last_tick + 3; ++tick) {
        OA_CHECK(app::step_battle(*battle, victory, store, frame, true, messages).empty());
        shown.emplace_back(frame.pixels(), frame.pixels() + frame.pixel_count());
    }
    // The last record adds the notice at the top of the view, and nothing moves after it.
    const auto& before = shown[last_tick - 2];
    const auto& after = shown[last_tick - 1];
    const auto differs = std::ranges::mismatch(before, after).in1 - before.begin();
    OA_CHECK(before != after);
    OA_CHECK(differs / frame.stride() < 40);
    OA_CHECK(shown.back() == after);
}

/// A recorded battle has no room, so its start has a host to name and no one to ask for a file.
void a_recorded_battle_fetches_nothing(oa::AssetStore& store, const std::filesystem::path& corpus) {
    const auto watch = session::demo::prepare_watch(
        Recording(corpus / "captures" / "2026-12-12-two-client-tcp" / "host.pcap").file()
    );
    const auto battle = app::begin_battle();
    std::string report;
    bool completed = false;
    OA_CHECK(play_to(store, watch, 0, report, completed, battle.get()).empty());
    OA_CHECK(battle->state != nullptr);
    if (!battle->state)
        return;
    auto& match = *battle->state;
    OA_CHECK(match.room == nullptr);
    const auto& hooks = match.hooks;
    const auto host = hooks.host_seat(&match);
    OA_CHECK(host < OA_KINGDOMS_PLAYER_COUNT);
    if (host >= OA_KINGDOMS_PLAYER_COUNT)
        return;
    // The player who hosted the captured game called themselves Host.
    OA_CHECK(std::string_view(match.game.players[host].name) == "Host");
    char path[] = "MAPS\\abnar's terrace.KMP";
    hooks.request_file(&match, path, match.game.players[host]);
    OA_CHECK(hooks.file_pending(&match) == 0);
    OA_CHECK(hooks.file_progress(&match) == 100);
}

} // namespace

int main(int argc, char** argv) {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "kingdoms app playback", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("kingdoms app playback"));
    store.discover(oa::kingdoms_discovery_plan());
    if (argc > 1 && std::string_view(argv[1]) == "relay")
        relay_logs_play_to_their_ends(store, corpus);
    else if (argc > 1 && std::string_view(argv[1]) == "refused")
        unplayable_records_stop_the_battle(store, corpus);
    else if (argc > 1 && std::string_view(argv[1]) == "speed")
        recorded_speed_follows_the_display(store, corpus);
    else if (argc > 1 && std::string_view(argv[1]) == "notice")
        the_end_is_announced(store, corpus);
    else if (argc > 1 && std::string_view(argv[1]) == "departure")
        a_departure_ends_the_units(store, corpus);
    else if (argc > 1 && std::string_view(argv[1]) == "roomless")
        a_recorded_battle_fetches_nothing(store, corpus);
    else
        captures_play_to_their_ends(store, corpus);
    return oa::test::check_exit_status();
}
