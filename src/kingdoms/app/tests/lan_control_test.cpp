// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Exercises Kingdoms network match control through LanRoom:
// - 0x18 pause and speed (including relay recording 513a65dedcef72)
// - end-of-game 0x2A, 0x24 scores and 0x1A disconnect through the shared kill path
// - real Reject.gui stall countdown window drawn through the installed game's text table
// - real-socket loopback sessions: 3-room stall countdown and reason-6 drop,
//   3-room peer socket close via DirectPlay destroy-player and host handover,
//   2-room 0x2E map download onto disk, and 2-room 0x23 integrity notice
// - rooms of two and three that load on a clock the check moves: a slow player is waited
//   for, one who has gone is noticed at the limit, and one who leaves at once
// - a guest's press on Ready that crosses the host's change of a seat, in both orders
// - a 2-room session in which one datagram's updates are applied over several ticks
// - a live 2-room battle whose players change its speed, by the options and by the keys
// - a live 2-room battle of the installed game: the slowing-down line, the Reject window
//   where the original program draws it, and play under the result.

#include "game_sound.hpp"
#include "lan.hpp"
#include "load_announcement.hpp"
#include "load_clock.hpp"
#include "loopback_address.hpp"
#include "match_keys.hpp"
#include "match_setup.hpp"
#include "match_state.hpp"
#include "menu_controls.hpp"
#include "network_box.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "skirmish.hpp"
#include "sound_requests.hpp"
#include "stand_in_menu.hpp"
#include "terrain.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/app/menu_input.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/content_digest.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/netgame/control.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/status_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/hand_mixed_output.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#if defined(__linux__)
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

namespace app = oa::kingdoms::app;
namespace bytes = oa::base::bytes;
namespace combat = oa::kingdoms::sim::combat;
namespace control = oa::kingdoms::netgame::control;
namespace languages = oa::kingdoms::data::languages;
namespace map = oa::kingdoms::sim::map;
namespace phases = oa::kingdoms::sim::core::phases;
namespace pool = oa::kingdoms::sim::core::pool;
namespace records = oa::kingdoms::netgame::records;
namespace recording = oa::kingdoms::session::recording;
namespace status = oa::kingdoms::netgame::match_status;
namespace surface = oa::kingdoms::present::surface;
namespace units_ns = oa::kingdoms::sim::core::units;
namespace video = oa::kingdoms::media::video;
namespace victory_ns = oa::kingdoms::sim::scenario::victory;
namespace visibility = oa::kingdoms::sim::visibility;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsNetSession;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;

#if defined(__linux__)
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/lan_control_test.txt"
};

enum PacedUpdatesBuffer : int8_t {
    paced_updates_queue,
    paced_updates_frame,
    paced_updates_copy,
    paced_updates_ring
};

struct PacedUpdatesCase {
    const char* name{};
    oa::test::Ref p_queue{};
    oa::test::Ref p_frame{};
    uint32_t length{};
    int32_t tick{};
    uint32_t source{};
    uint32_t destination{};
    uint32_t fresh{};
    int32_t queue_previous{};
    uint32_t queue_capacity{};
    uint32_t queue_retries{};
    oa::test::Ref queue_copy{};
    oa::test::Ref queue_ring{};
    uint32_t queue_sender{};
    uint32_t queue_target{};
    uint8_t frame_data[64]{};
    uint32_t ring_used{};
    uint32_t ring_read{};
    int32_t ring_write{};
    int32_t ring_stamp0{};
    oa::test::Ref ring_record0{};
    uint32_t ring_length0{};
    int32_t ring_stamp1{};
    oa::test::Ref ring_record1{};
    uint32_t ring_length1{};
    int32_t ring_stamp2{};
    oa::test::Ref ring_record2{};
    uint32_t ring_length2{};
    int32_t ring_stamp3{};
    oa::test::Ref ring_record3{};
    uint32_t ring_length3{};
    int32_t ring_stamp4{};
    oa::test::Ref ring_record4{};
    uint32_t ring_length4{};
    int32_t ring_stamp5{};
    oa::test::Ref ring_record5{};
    uint32_t ring_length5{};
    uint32_t result{};
    /// Index into paced_updates_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& paced_updates_cases = reference_file.cases<PacedUpdatesCase, 3>("paced_updates");
inline const auto& paced_updates_changes = reference_file.changes<171>("paced_updates");

#endif

struct ClockBox {
    double seconds{};
};

double read_clock(void* context) {
    return static_cast<const ClockBox*>(context)->seconds;
}

struct ChatEntry {
    std::string text;
    uint8_t channel{};
    uint16_t flags{};
    uint8_t seat{};
};

struct TestLabels : languages::TranslationTable {
    bool load(oa::AssetStore& store, const char* language_name = nullptr) {
        return languages::load_translation_table(this, store, language_name);
    }

    ~TestLabels() { languages::translation_table_free(this); }
};

/// Minimal mounted Reject.gui + translation table used when running without installed archives.
struct FallbackRejectAssets {
    std::filesystem::path root{};
    std::unique_ptr<oa::AssetStore> store{};
    TestLabels labels{};

    FallbackRejectAssets() {
        std::random_device rng;
        const auto tag =
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
            std::to_string(rng());
        root = std::filesystem::temp_directory_path() / ("oa-kingdoms-reject-ui-" + tag);
        std::error_code ec;
        std::filesystem::create_directories(root / "guis", ec);
        std::filesystem::create_directories(root / "text", ec);
        {
            using namespace app::stand_in;
            std::ofstream(root / "guis" / "reject.gui")
                << window("RejectPlayer", 320, 160, 2) << ' '
                << static_control("Message", 16, 24, 288, 40, "", "") << ' '
                << button_control("Reject", 110, 100, 100, 32, "", "");
        }
        {
            std::ofstream txt(root / "text" / "english.tdf");
            txt << "[TEXT]\n"
                   "{\n"
                   "  %s will be rejected in %d seconds=%s will be rejected in %d seconds;\n"
                   "}\n";
        }
        store = std::make_unique<oa::AssetStore>(root);
        labels.load(*store, nullptr);
    }

    ~FallbackRejectAssets() {
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
    }
};

/// Wires `LanRoom`'s real `sim_destroy_player_units`, `ReportTables`, `Reject.gui` and play hooks.
struct RoomServices {
    app::LanRoom* room{};
    ClockBox clock{};
    video::DisplayTables display{};
    video::Countdowns timers{};
    KingdomsMatchSettings rules{};
    oa::kingdoms::sim::core::commands::GameSpeed speed{};
    KingdomsNetSession dummy_net{};
    std::array<uint8_t, 64> scratch{};
    records::Session events;
    victory_ns::Controller controller{};
    units_ns::MissionHeader mission{};
    oa::kingdoms::sim::core::session::SeatInfoHooks seat_hooks{};
    victory_ns::Hooks victory_hooks{};
    records::StatusVictory victory_state;
    status::FinishHooks finish_hooks{};
    status::UnitStreamHooks stream_hooks{};
    std::array<KingdomsUnit, 16> units{};
    std::array<KingdomsUnitDef, 2> defs{};
    std::array<map::MapPlot, 4> plots{};
    std::array<uint8_t, 4> los_bytes{};
    std::array<uint16_t, 4> sight_words{};
    std::array<uint8_t, 4> height_bytes{};
    visibility::SightQueue sight_queue{};
    visibility::SightHooks sight_hooks{};
    combat::Announcements announcements;
    status::ReportHooks report_hooks{};
    std::vector<ChatEntry> chats{};
    std::vector<uint8_t> speeds{};
    std::vector<std::pair<uint8_t, bool>> finishes{};
    std::vector<uint16_t> exploded_slots{};
    std::vector<uint16_t> marked_death_slots{};
    std::vector<uint16_t> removed_slots{};
    std::vector<std::pair<int32_t, uint8_t>> submitted_reports{};
    int victory_banners{};
    int defeat_banners{};

    RoomServices(
        app::LanRoom& target, const oa::AssetStore* artwork, const languages::TranslationTable* l
    )
        : room(&target), events(
                             app::LoadProbe::game(target),
                             dummy_net,
                             target.state().env,
                             target.state().info,
                             scratch
                         ),
          victory_state{controller, mission, seat_hooks, victory_hooks},
          announcements(target.state().env) {
        auto& g = app::LoadProbe::game(target);
        auto& env = target.state().env;
        g.map_tiles_x = 2;
        g.map_tiles_y = 2;
        rules.can_drop_player = 1;
        rules.multi_timeout_secs = 30;
        rules.unit_modulus = 100;
        mission.kind = 3;
        speed.target = 10;
        speed.live = 10;

        defs[1].max_damage = 100;
        env.units = units.data();
        env.unit_count = static_cast<uint32_t>(units.size());
        env.defs = defs.data();
        env.def_count = static_cast<int32_t>(defs.size());
        env.plots = plots;
        env.los_bytes = los_bytes.data();
        env.sight_words = sight_words.data();
        env.height_bytes = height_bytes.data();
        env.map = map::MapWorld{
            .game = &g,
            .plots = plots.data(),
            .units = units.data(),
            .units_end = &units.back(),
            .definitions = defs.data(),
            .definition_count = static_cast<int32_t>(defs.size()),
        };
        env.settings = &rules;
        env.mission = &mission;
        env.sight_queue = &sight_queue;
        env.sight = &sight_hooks;

        env.footprint.context = this;
        env.footprint.cell_height = [](void*, int16_t, int16_t) -> uint8_t { return 0; };
        env.footprint.note_motion_tick = [](void*, oa::kingdoms::oa_ref32, uint32_t) {};
        env.footprint.retarget_grid_link = [](void*, KingdomsUnit&, uint32_t) {};
        env.footprint.unlink_grid_unit = [](void*, KingdomsUnit&) {};
        env.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        env.footprint.refresh_window = [](void*, uint32_t, uint32_t) {};
        env.footprint.grow_footprint = [](void*, uint32_t, uint32_t) {};

        env.calls.context = this;
        env.calls.mission_removed = [](void*, KingdomsGame&, KingdomsUnit&) {};
        env.calls.notify_removed = [](void* c, KingdomsUnit& u) {
            static_cast<RoomServices*>(c)->removed_slots.push_back(u.slot_index);
        };
        env.calls.mission_word_three = [](void*, uint32_t) {};
        env.calls.mission_word_two = [](void*, KingdomsPlayer&) {};
        env.calls.place_feature = [](void*, KingdomsUnit&, int32_t, int32_t, int32_t, int32_t) {};

        announcements.calls.context = this;
        announcements.calls.explode = [](void* c, KingdomsUnit& u, int32_t) {
            static_cast<RoomServices*>(c)->exploded_slots.push_back(u.slot_index);
        };
        announcements.calls.credit_id = [](void*, uint8_t) -> uint32_t { return 0; };
        announcements.calls.send_death = [](void*, uint32_t, const pool::KillRecord&) {};

        announcements.death.context = this;
        announcements.death.credit_seat = [](void*, uint32_t) -> uint8_t { return 0; };
        announcements.death.mark_death = [](void* c, KingdomsUnit& u, int32_t) {
            static_cast<RoomServices*>(c)->marked_death_slots.push_back(u.slot_index);
        };
        announcements.death.assign_squad = [](void*, KingdomsUnit&, int32_t) {};
        announcements.death.stop_orders = [](void*, KingdomsUnit&, int32_t) {};
        announcements.death.clear_callbacks = [](void*, KingdomsUnit&) {};
        announcements.death.hold = [](void*, const KingdomsUnit&) -> int8_t { return 0; };

        report_hooks.context = this;
        report_hooks.submit = [](void* c, int32_t event, uint8_t routes) -> uint32_t {
            static_cast<RoomServices*>(c)->submitted_reports.emplace_back(event, routes);
            return 0;
        };

        video::video_set_time_scale(
            display, 30, timers, {.context = &clock, .seconds = read_clock}
        );
        target.bind_load_clock(display, {.context = &clock, .seconds = read_clock});
        target.bind_match_services(announcements, artwork, l, 640, 480, &report_hooks);

        seat_hooks.context = this;
        seat_hooks.info_at = [](void* c, const KingdomsPlayer& player) -> KingdomsPlayerInfo* {
            return &static_cast<RoomServices*>(c)->room->state().info[player.player_info - 1];
        };

        finish_hooks.context = this;
        finish_hooks.display = &display;
        finish_hooks.clock = {.context = &clock, .seconds = read_clock};
        finish_hooks.victory = [](void* c, int32_t) {
            ++static_cast<RoomServices*>(c)->victory_banners;
        };
        finish_hooks.defeat = [](void* c, int32_t) {
            ++static_cast<RoomServices*>(c)->defeat_banners;
        };
        finish_hooks.sweep_enabled = [](void*) -> uint8_t { return 0; };

        events.hooks.context = this;
        events.hooks.chat =
            [](void* c, std::string_view text, uint8_t channel, uint16_t flags, uint8_t seat) {
                static_cast<RoomServices*>(c)->chats.push_back(
                    {std::string(text), channel, flags, seat}
                );
            };
        events.hooks.speed = [](void* c, uint8_t value, int32_t send) {
            auto& self = *static_cast<RoomServices*>(c);
            self.speeds.push_back(value);
            records::net_send_speed(
                app::LoadProbe::delivery(*self.room),
                self.speed,
                value,
                send != 0,
                {
                    .context = c,
                    .online_speed_fixed = [](void*) { return false; },
                    .mission_kind = [](void*) { return 3; },
                    .lookup_text = [](void*, const char* key) { return key; },
                    .post_text =
                        [](void* raw, const char* line, uint32_t kind, uint32_t, uint8_t seat) {
                            static_cast<RoomServices*>(raw)->chats.push_back(
                                {line ? line : "", static_cast<uint8_t>(kind), 0, seat}
                            );
                        },
                }
            );
        };
        events.hooks.finish = [](void* c, uint8_t seat, bool won) {
            auto& self = *static_cast<RoomServices*>(c);
            self.finishes.emplace_back(seat, won);
            auto& game_state = app::LoadProbe::game(*self.room);
            if (won)
                status::net_mark_respawn_wait(game_state, seat, self.finish_hooks);
            else
                status::net_clear_respawn_wait(game_state, seat, self.finish_hooks);
        };
    }

    void place_unit(uint8_t seat, uint16_t slot) {
        auto& g = app::LoadProbe::game(*room);
        auto& p = g.players[seat];
        auto& u = units[slot];
        u = {};
        u.slot_index = slot;
        u.seat = static_cast<oa::kingdoms::oa_ref32>(seat + 1);
        u.seat_byte = seat;
        u.def = 1;
        u.type_index = 1;
        u.health = 100;
        u.flags = OA_KINGDOMS_UNIT_ALIVE;
        if (p.units_begin == 0 || slot < p.units_begin)
            p.units_begin = slot;
        if (slot > p.units_end)
            p.units_end = slot;
        ++p.unit_limit;
    }

    bool dispatch(app::LanPace pace = app::LanPace::live) {
        return room->dispatch(rules, stream_hooks, events, victory_state, pace);
    }
};

struct ArmedFixture {
    std::ostringstream log;
    app::LanRoom room;
    std::unique_ptr<RoomServices> svc;

    ArmedFixture(
        bool hosting,
        uint32_t local_id,
        uint32_t remote_id,
        const oa::AssetStore* artwork,
        const languages::TranslationTable* labels
    )
        : room(hosting, log, quiet) {
        app::LoadProbe::arm(room, local_id, remote_id);
        app::LoadProbe::reach(room, app::LanStage::placed);
        auto& g = app::LoadProbe::game(room);
        g.match_phase = 3;
        svc = std::make_unique<RoomServices>(room, artwork, labels);
        (void)app::LoadProbe::take_sent(room);
    }
};

void test_pause_and_speed(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    ArmedFixture f(true, 100, 200, artwork, labels);
    auto& g = app::LoadProbe::game(f.room);

    // 0x18 and 0x2A require placed stage and exact wire length; 0x2E is rejected during play.
    OA_CHECK(!app::LoadProbe::accept_record(f.room, std::array<uint8_t, 2>{0x18, 0x00}));
    OA_CHECK(!app::LoadProbe::accept_record(f.room, std::array<uint8_t, 1>{0x2a}));
    OA_CHECK(!app::LoadProbe::accept_record(f.room, std::array<uint8_t, 5>{0x2e, 0, 0, 0, 0}));
    app::LoadProbe::reach(f.room, app::LanStage::catalogue);
    OA_CHECK(
        app::LoadProbe::accept_record(
            f.room, std::array<uint8_t, sizeof(records::TransferHeader)>{0x2e}
        )
    );
    app::LoadProbe::reach(f.room, app::LanStage::loading);
    OA_CHECK(!app::LoadProbe::accept_record(f.room, std::array<uint8_t, 3>{0x18, 0x01, 11}));
    OA_CHECK(!app::LoadProbe::accept_record(f.room, std::array<uint8_t, 2>{0x2a, 0x01}));
    OA_CHECK(
        app::LoadProbe::accept_record(
            f.room, std::array<uint8_t, sizeof(records::TransferHeader)>{0x2e}
        )
    );
    app::LoadProbe::reach(f.room, app::LanStage::placed);

    // bind_load_clock arms ping_stamp one step behind so the first ping at t = 2.0s sends.
    f.svc->clock.seconds = 2.0;
    f.room.send_ping();
    const auto first_ping = app::LoadProbe::take_sent(f.room);
    OA_CHECK(first_ping.size() == 1 && first_ping[0][0] == 0x02);

    // Receive pause on (18 00 01) and off (18 00 00) through LanRoom::dispatch.
    app::LoadProbe::feed(f.room, std::array<uint8_t, 3>{0x18, 0x00, 0x01});
    OA_CHECK(f.svc->dispatch());
    OA_CHECK((g.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0);

    app::LoadProbe::feed(f.room, std::array<uint8_t, 3>{0x18, 0x00, 0x00});
    OA_CHECK(f.svc->dispatch());
    OA_CHECK((g.pause_bit & OA_KINGDOMS_PAUSE_BIT) == 0);

    // Receive the four speed records observed in relay game 513a65dedcef72 (11..14).
    for (uint8_t s : {uint8_t{11}, uint8_t{12}, uint8_t{13}, uint8_t{14}}) {
        app::LoadProbe::feed(f.room, std::array<uint8_t, 3>{0x18, 0x01, s});
        OA_CHECK(f.svc->dispatch());
        OA_CHECK(f.svc->speed.target == s);
        OA_CHECK(f.svc->speed.live == s);
    }
    OA_CHECK(f.svc->speeds == (std::vector<uint8_t>{11, 12, 13, 14}));
    OA_CHECK(app::LoadProbe::take_sent(f.room).empty());

    // Local pause toggle broadcasts 0x18.
    records::net_broadcast_pause_toggle(app::LoadProbe::delivery(f.room));
    auto sent = app::LoadProbe::take_sent(f.room);
    OA_CHECK(sent.size() == 1);
    OA_CHECK(sent[0] == (std::vector<uint8_t>{0x18, 0x00, 0x01}));

    // A malformed record fed into the inbox causes dispatch to fail cleanly.
    app::LoadProbe::feed(f.room, std::array<uint8_t, 2>{0x18, 0x00});
    OA_CHECK(!f.svc->dispatch());
    ArmedFixture f_fixed(true, 100, 200, artwork, labels);
    app::LoadProbe::feed(f_fixed.room, std::array<uint8_t, 2>{0x18, 0x00});
    OA_CHECK(!f_fixed.svc->dispatch(app::LanPace::locked));

    // Without a bound scaled clock or artwork, stall polling never runs on milliseconds,
    // and dropping a unitless seat without combat announcements does not abort.
    {
        std::ostringstream unbound_log;
        app::LanRoom unbound(true, unbound_log, quiet);
        app::LoadProbe::arm(unbound, 100, 200);
        app::LoadProbe::reach(unbound, app::LanStage::placed);
        auto& ug = app::LoadProbe::game(unbound);
        ug.match_phase = 3;
        KingdomsMatchSettings urules{};
        urules.can_drop_player = 1;
        urules.multi_timeout_secs = 30;
        status::UnitStreamHooks ustream{};
        KingdomsNetSession unet{};
        std::array<uint8_t, 64> uscratch{};
        records::Session uevents(ug, unet, unbound.state().env, unbound.state().info, uscratch);
        victory_ns::Controller uctrl{};
        units_ns::MissionHeader umission{};
        oa::kingdoms::sim::core::session::SeatInfoHooks useats{};
        victory_ns::Hooks uvhooks{};
        records::StatusVictory uvictory{uctrl, umission, useats, uvhooks};
        uevents.hooks.chat = [](void*, std::string_view, uint8_t, uint16_t, uint8_t) {};

        app::LoadProbe::feed(
            unbound, std::array<uint8_t, 9>{0x02, 0x64, 0x00, 0x00, 0x00, 0x10, 0x27, 0x00, 0x00}
        );
        OA_CHECK(unbound.dispatch(urules, ustream, uevents, uvictory, app::LanPace::live));
        OA_CHECK(ug.players[1].clock_sample == 0);
        OA_CHECK(unbound.dispatch(urules, ustream, uevents, uvictory, app::LanPace::live));
        OA_CHECK(!unbound.reject_dialog_open());

        // Bind a clock with null seconds hook: still yields 0, never milliseconds.
        ClockBox uclock{100.0};
        video::DisplayTables udisp{};
        video::Countdowns utimers{};
        video::video_set_time_scale(
            udisp, 30, utimers, {.context = &uclock, .seconds = read_clock}
        );
        unbound.bind_load_clock(udisp, {.context = &uclock, .seconds = nullptr});
        app::LoadProbe::feed(
            unbound, std::array<uint8_t, 9>{0x02, 0x64, 0x00, 0x00, 0x00, 0x10, 0x27, 0x00, 0x00}
        );
        OA_CHECK(unbound.dispatch(urules, ustream, uevents, uvictory, app::LanPace::live));
        OA_CHECK(ug.players[1].clock_sample == 0);

        unbound.bind_load_clock(udisp, {.context = &uclock, .seconds = read_clock});
        combat::Announcements uann(unbound.state().env);
        // Bind null artwork with non-null labels: no stall dialog opens.
        unbound.bind_match_services(uann, nullptr, labels, 640, 480);
        OA_CHECK(unbound.dispatch(urules, ustream, uevents, uvictory, app::LanPace::live));
        OA_CHECK(!unbound.reject_dialog_open());

        // Drop a unitless seat on a fresh room without bound announcements: does not abort.
        std::ostringstream drop_log;
        app::LanRoom unitless(true, drop_log, quiet);
        app::LoadProbe::arm(unitless, 100, 200);
        app::LoadProbe::reach(unitless, app::LanStage::placed);
        auto& dg = app::LoadProbe::game(unitless);
        dg.match_phase = 3;
        records::Session devents(dg, unet, unitless.state().env, unitless.state().info, uscratch);
        devents.hooks.chat = [](void*, std::string_view, uint8_t, uint16_t, uint8_t) {};
        app::LoadProbe::feed(unitless, std::array<uint8_t, 6>{0x19, 200, 0, 0, 0, 6});
        OA_CHECK(unitless.dispatch(urules, ustream, devents, uvictory, app::LanPace::live));
        OA_CHECK(dg.players[1].occupied == 0);
    }
}

void test_end_of_game_and_scores(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    ArmedFixture f(true, 100, 200, artwork, labels);
    auto& g = app::LoadProbe::game(f.room);
    g.finish_clock = -1;
    f.svc->clock.seconds = 20.0; // 600 scaled ticks

    // 0x24 PlayerStatus updates remote seat scores.
    records::wire::PlayerStatus st{};
    st.type = 0x24;
    st.request = 0;
    bytes::store_le32(st.kills, 7);
    bytes::store_le32(st.losses, 3);
    bytes::store_le32(st.score, 4200);
    bytes::store_le32(st.tick, 930);
    bytes::store_le32(st.units_built, 15);
    std::array<uint8_t, sizeof(st)> status_bytes{};
    std::memcpy(status_bytes.data(), &st, sizeof(st));
    app::LoadProbe::feed(f.room, status_bytes);
    OA_CHECK(f.svc->dispatch());
    OA_CHECK(g.players[1].kills == 7);
    OA_CHECK(g.players[1].losses == 3);
    OA_CHECK(g.players[1].score == 4200);
    OA_CHECK(g.players[1].pos_tick == 930);
    OA_CHECK(g.players[1].units_built == 15);

    // 0x2A with selector 1 marks victory (net_mark_respawn_wait).
    app::LoadProbe::feed(f.room, std::array<uint8_t, 2>{0x2a, 0x01});
    OA_CHECK(f.svc->dispatch());
    OA_CHECK(f.svc->victory_banners == 1);
    OA_CHECK((g.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0);
    OA_CHECK(g.finish_clock == 690);

    // 0x2A with selector 0 marks defeat, then 0x1A drops seat through K3.L4 kill path and real reports.
    ArmedFixture f_lose(true, 100, 200, artwork, labels);
    auto& gl = app::LoadProbe::game(f_lose.room);
    gl.finish_clock = -1;
    f_lose.svc->clock.seconds = 10.0; // 300 scaled ticks
    f_lose.svc->place_unit(1, 2);
    f_lose.svc->place_unit(1, 3);
    // Activate the match's real ReportTables so net_submit_match_report routes through it.
    f_lose.room.state().reports.active = 1;
    // Put seats 0 and 1 on the same team so clear_team rebuilds alliance rows.
    phases::info_alliance_mark(app::LoadProbe::info(f_lose.room, 0)).mark = 0;
    phases::info_alliance_mark(app::LoadProbe::info(f_lose.room, 1)).mark = 0;

    app::LoadProbe::feed(f_lose.room, std::array<uint8_t, 2>{0x2a, 0x00});
    OA_CHECK(f_lose.svc->dispatch());
    OA_CHECK(f_lose.svc->defeat_banners == 1);
    OA_CHECK((gl.link_flags & OA_KINGDOMS_LINK_CLEARED) == 0);
    OA_CHECK(gl.finish_clock == 390);

    std::array<uint8_t, 5> disc{0x1a, 0, 0, 0, 0};
    bytes::store_le32(disc.data() + 1, 200);
    app::LoadProbe::feed(f_lose.room, disc);
    OA_CHECK(f_lose.svc->dispatch());
    OA_CHECK(f_lose.svc->chats.size() == 1);
    OA_CHECK(f_lose.svc->chats[0].text == "Player Join has disconnected");
    OA_CHECK(f_lose.svc->chats[0].channel == 4);
    OA_CHECK(gl.players[1].occupied == 0);
    // Verify K3.L4 shared kill path (sim_destroy_player_units -> net_send_unit_death -> sim_remove_unit).
    OA_CHECK(f_lose.svc->exploded_slots == (std::vector<uint16_t>{2, 3}));
    OA_CHECK(f_lose.svc->marked_death_slots == (std::vector<uint16_t>{2, 3}));
    OA_CHECK(f_lose.svc->removed_slots == (std::vector<uint16_t>{2, 3}));
    OA_CHECK((f_lose.svc->units[2].flags & OA_KINGDOMS_UNIT_ALIVE) == 0);
    OA_CHECK((f_lose.svc->units[3].flags & OA_KINGDOMS_UNIT_ALIVE) == 0);
    OA_CHECK(gl.players[1].unit_limit == 0);
    // Verify real MatchState::reports received (event 3, routes 3).
    OA_CHECK(f_lose.svc->submitted_reports == (std::vector<std::pair<int32_t, uint8_t>>{{3, 3}}));
    // The seat's id is cleared; the report table keeps the id the player left with.
    OA_CHECK(gl.players[1].directplay_id == 0xffffffffu);
    OA_CHECK(f_lose.room.state().reports.seats[1].player.net_id == 200);
    // Verify clear_team cleared seat 1's team mark and rebuilt seat 0's alliance row.
    OA_CHECK(phases::info_alliance_mark(app::LoadProbe::info(f_lose.room, 1)).mark == 4);
    OA_CHECK(gl.players[0].allied[1] == 0);
}

/// The words a control shows, and those of every control inside it.
void captions(const oa::formats::gui::Widget& widget, std::vector<std::string>& found) {
    for (const auto& line : widget.texts)
        found.push_back(line.text.text);
    for (const auto& child : widget.children)
        captions(child, found);
}

/// Diplomacy and Control read whole words and stand in the middle of the battlefield.
/// The places at 640x480 are the original's own.
void test_network_boxes_on_installed_game_screens() {
    const auto game_dir = oa::test::kingdoms_game_directory();
    if (game_dir.empty())
        return;
    oa::AssetStore store(game_dir);
    (void)store.discover(oa::kingdoms_discovery_plan());
    oa::kingdoms::ui::language::bind_files(&store);

    struct Place {
        const char* file;
        int32_t width, height, x, y;
    };

    for (const auto& place :
         {Place{"diplomacy", 640, 480, 13, 44},
          {"diplomacy", 1920, 1080, 653, 344},
          {"diplomacy", 2560, 1080, 973, 344},
          {"multiplayercontrol", 640, 480, 124, 44},
          {"multiplayercontrol", 1920, 1080, 764, 344},
          {"multiplayercontrol", 2560, 1080, 1084, 344}}) {
        oa::formats::gui::Widget root;
        OA_CHECK(app::read_network_box(store, place.file, place.width, place.height, root).empty());
        OA_CHECK(root.x == place.x && root.y == place.y);
        std::vector<std::string> words;
        captions(root, words);
        OA_CHECK(!words.empty() && std::ranges::none_of(words, [](const std::string& word) {
            return word.find('_') != std::string::npos;
        }));
        if (place.file == std::string_view("diplomacy"))
            OA_CHECK(std::ranges::find(words, "Units") != words.end());
    }
    oa::kingdoms::ui::language::bind_files(nullptr);
}

void test_reject_dialog_on_installed_game_screen() {
    const auto game_dir = oa::test::kingdoms_game_directory();
    if (game_dir.empty())
        return;
    oa::AssetStore store(game_dir);
    (void)store.discover(oa::kingdoms_discovery_plan());
    TestLabels labels{};
    OA_CHECK(labels.load(store, nullptr));
    const char* looked_up = languages::translate(&labels, "%s will be rejected in %d seconds");
    OA_CHECK(
        looked_up != nullptr && std::strcmp(looked_up, "%s will be rejected in %d seconds") == 0
    );

    const auto raw_gui = store.read("guis/reject.gui");
    const auto parsed_gui = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(raw_gui.bytes.data()), raw_gui.bytes.size()}
    );
    OA_CHECK(parsed_gui.ok() && !parsed_gui.value->roots.empty());
    const auto& gui_root = parsed_gui.value->roots.front();
    const auto find_child = [](const oa::formats::gui::Widget& w,
                               std::string_view name) -> const oa::formats::gui::Widget* {
        for (const auto& c : w.children)
            if (c.name.text == name)
                return &c;
        return nullptr;
    };
    const auto* raw_msg = find_child(gui_root, "Message");
    const auto* raw_btn = find_child(gui_root, "Reject");
    OA_CHECK(raw_msg != nullptr && raw_btn != nullptr);

    constexpr int32_t display_w = 800;
    constexpr int32_t display_h = 600;
    const int32_t shift_x = (display_w - gui_root.width) / 2 - gui_root.x;
    const int32_t shift_y = (display_h - gui_root.height) / 2 - gui_root.y;
    OA_CHECK(shift_x != 0 && shift_y != 0 && shift_x != shift_y);

    ArmedFixture f(true, 100, 200, &store, &labels);
    f.room.bind_match_services(
        f.svc->announcements, &store, &labels, display_w, display_h, &f.svc->report_hooks
    );
    auto& g = app::LoadProbe::game(f.room);
    f.svc->place_unit(1, 1);

    // Receive a ping at t = 10.0s so net_dispatch_records records clock_sample = 300.
    f.svc->clock.seconds = 10.0;
    app::LoadProbe::feed(
        f.room, std::array<uint8_t, 9>{0x02, 0x64, 0x00, 0x00, 0x00, 0x10, 0x27, 0x00, 0x00}
    );
    OA_CHECK(f.svc->dispatch());
    OA_CHECK(g.players[1].clock_sample == 300);
    (void)app::LoadProbe::take_sent(f.room);

    // Drive scaled clock to t = 40.5s (silent 30.5s > 30s): real Reject.gui opens on screen.
    f.svc->clock.seconds = 40.5;
    OA_CHECK(f.svc->dispatch());
    OA_CHECK(f.room.reject_dialog_open());
    OA_CHECK(f.room.reject_dialog_message() == "Join will be rejected in 20 seconds");

    // Draw the open Reject.gui dialog onto a headless 800x600 software frame and check its
    // centered coordinates and rendered text.
    surface::Frame frame(display_w, display_h);
    std::fill_n(frame.pixels(), static_cast<std::size_t>(frame.stride()) * frame.height(), 0);
    constexpr uint16_t white = 0x7fff;
    frame.pixels()[0] = white;
    app::PictureCache cache{};
    std::vector<std::string> drawn_lines{};
    const auto problem = f.room.draw_reject_dialog(store, frame, cache, &drawn_lines);
    OA_CHECK(problem.empty());
    const int32_t msg_x = raw_msg->x + shift_x;
    const int32_t msg_y = raw_msg->y + shift_y;
    const int32_t btn_x = raw_btn->x + shift_x;
    const int32_t btn_y = raw_btn->y + shift_y;
    const std::string expected_msg_pos =
        "at " + std::to_string(msg_x) + "," + std::to_string(msg_y) + ",";
    const std::string expected_btn_pos =
        "at " + std::to_string(btn_x) + "," + std::to_string(btn_y) + ",";
    const auto message_count = std::ranges::count_if(drawn_lines, [&](const std::string& line) {
        return line.find("Control Message:") != std::string::npos &&
               line.find(expected_msg_pos) != std::string::npos &&
               line.find("text \"Join will be rejected in 20 seconds\"") != std::string::npos;
    });
    const auto button_count = std::ranges::count_if(drawn_lines, [&](const std::string& line) {
        return line.find("Control Reject:") != std::string::npos &&
               line.find(expected_btn_pos) != std::string::npos;
    });
    OA_CHECK(message_count == 1);
    OA_CHECK(button_count == 1);
    // The window leaves the picture around it alone. The battle dims that, once
    // for all its boxes.
    OA_CHECK(frame.pixels()[0] == white);
    frame.pixels()[0] = 0;
    bool any_pixel = false;
    for (int32_t y = 0; y < frame.height() && !any_pixel; ++y) {
        const auto* row = frame.pixels() + y * frame.stride();
        for (int32_t x = 0; x < frame.width(); ++x) {
            if (row[x] != 0) {
                any_pixel = true;
                break;
            }
        }
    }
    OA_CHECK(any_pixel);

    // Pointer events on the open dialog: move, outside and root background ignore;
    // clicking Message consumes without closing; clicking Reject sends 0x19 code 0 and closes.
    {
        app::MenuEvent move_ev{};
        move_ev.kind = app::MenuEvent::Kind::move;
        move_ev.x = btn_x + 4;
        move_ev.y = btn_y + 4;
        OA_CHECK(!f.room.handle_reject_input(move_ev));
        app::MenuEvent outside_ev{};
        outside_ev.kind = app::MenuEvent::Kind::press;
        outside_ev.x = 0;
        outside_ev.y = 0;
        OA_CHECK(!f.room.handle_reject_input(outside_ev));
        app::MenuEvent root_ev{};
        root_ev.kind = app::MenuEvent::Kind::press;
        root_ev.x = gui_root.x + shift_x + 2;
        root_ev.y = gui_root.y + shift_y + 2;
        OA_CHECK(!f.room.handle_reject_input(root_ev));
        app::MenuEvent msg_ev{};
        msg_ev.kind = app::MenuEvent::Kind::press;
        msg_ev.x = msg_x + 4;
        msg_ev.y = msg_y + 4;
        OA_CHECK(f.room.handle_reject_input(msg_ev));
        OA_CHECK(f.room.reject_dialog_open());
        OA_CHECK(app::LoadProbe::take_sent(f.room).empty());
    }

    // Drive scaled clock to t = 60.0s (silent 50.0s == 30 + 20): reason-6 drop closes dialog.
    f.svc->clock.seconds = 60.0;
    OA_CHECK(f.svc->dispatch());
    OA_CHECK(!f.room.reject_dialog_open());
    auto sent = app::LoadProbe::take_sent(f.room);
    OA_CHECK(sent.size() == 1);
    if (sent.size() == 1)
        OA_CHECK(sent[0] == (std::vector<uint8_t>{0x19, 200, 0, 0, 0, 6}));
    OA_CHECK(g.players[1].occupied == 0);
    OA_CHECK(f.svc->removed_slots == (std::vector<uint16_t>{1}));

    // Second fixture: either button on the centered Reject closes the dialog, sends 0x19 and
    // plays the sound the button names. A build without the platform layer has no sound.
    oa::test::HandMixedOutput output;
    oa::audio::set_sound_output(&output);
    Requests heard;
    auto sound = std::make_unique<app::GameSound>();
    sound->open(g, store, {});
    const bool has_sound = sound->mixer.device_open;
    if (has_sound)
        heard.listen(sound->mixer);
    for (const bool right : {false, true}) {
        ArmedFixture click_f(true, 100, 200, &store, &labels);
        click_f.room.bind_match_services(
            click_f.svc->announcements,
            &store,
            &labels,
            display_w,
            display_h,
            &click_f.svc->report_hooks
        );
        click_f.svc->clock.seconds = 10.0;
        app::LoadProbe::feed(
            click_f.room,
            std::array<uint8_t, 9>{0x02, 0x64, 0x00, 0x00, 0x00, 0x10, 0x27, 0x00, 0x00}
        );
        OA_CHECK(click_f.svc->dispatch());
        (void)app::LoadProbe::take_sent(click_f.room);
        click_f.svc->clock.seconds = 40.5;
        OA_CHECK(click_f.svc->dispatch());
        OA_CHECK(click_f.room.reject_dialog_open());
        app::MenuEvent press_reject{};
        press_reject.kind = app::MenuEvent::Kind::press;
        press_reject.x = btn_x + 4;
        press_reject.y = btn_y + 4;
        press_reject.right = right;
        heard.requests.clear();
        OA_CHECK(click_f.room.handle_reject_input(press_reject, sound.get()));
        if (has_sound)
            OA_CHECK(heard.requests.size() == 1 && heard.requests.front().file == "sounds\\ok.wav");
        OA_CHECK(!click_f.room.reject_dialog_open());
        auto click_sent = app::LoadProbe::take_sent(click_f.room);
        OA_CHECK(click_sent.size() == 1);
        if (click_sent.size() == 1)
            OA_CHECK(click_sent[0] == (std::vector<uint8_t>{0x19, 200, 0, 0, 0, 6}));
    }
    sound.reset();
    oa::audio::set_sound_output(nullptr);
    std::puts("installed Reject.gui headless draw: Join will be rejected in 20 seconds");
}

/// The death of a unit can be lost while the spawn that reuses its slot arrives. The spawn is
/// taken and clears the slot; only a match that is still loading refuses a taken slot.
void test_spawn_on_a_slot_whose_death_was_lost(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    ArmedFixture f(true, 100, 200, artwork, labels);
    f.svc->place_unit(1, 5);
    units_ns::UnitSpawnMessage spawn{};
    spawn.message_type = 0x06;
    spawn.type = 1;
    spawn.slot = 5;
    std::array<uint8_t, sizeof spawn> bytes{};
    std::memcpy(bytes.data(), &spawn, sizeof spawn);
    OA_CHECK(!app::LoadProbe::accept_record(f.room, bytes));
    app::LoadProbe::bind_events(f.room, f.svc->events);
    OA_CHECK(app::LoadProbe::accept_record(f.room, bytes));
    // Another player's slot is still refused.
    spawn.slot = 9;
    std::memcpy(bytes.data(), &spawn, sizeof spawn);
    OA_CHECK(!app::LoadProbe::accept_record(f.room, bytes));

    // It is taken once that slot belongs to a computer player of the sender's machine.
    auto& game = app::LoadProbe::game(f.room);
    auto& computer = game.players[2];
    computer.occupied = 1;
    computer.status = 3;
    computer.directplay_id = 300;
    computer.units_begin = computer.units_end = 9;
    computer.group = 1;
    game.players[1].group = 2;
    OA_CHECK(!app::LoadProbe::accept_record(f.room, bytes));
    game.players[1].group = 1;
    OA_CHECK(app::LoadProbe::accept_record(f.room, bytes));
}

/// When a battle's host leaves, every machine finds the next host itself. Settings that player
/// wrote before knowing it arrive without the host's mark, and a player who knows it first sends
/// them with a mark this machine does not expect. Either is taken, and the seat keeps the mark
/// this machine gave it. Before the battle such settings are refused.
void test_settings_that_cross_a_handover(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    constexpr const char* map = "abnar's terrace";
    for (const bool hosting : {false, true}) {
        // The other machine's own settings, as it writes them.
        std::ostringstream log;
        app::LanRoom other(!hosting, log, quiet);
        app::LoadProbe::arm(other, 200, 100);
        const auto sent = app::LoadProbe::take_sent(other);
        const auto found = std::ranges::find_if(sent, [](const auto& record) {
            return record.size() == sizeof(records::wire::PlayerSetup) && record[0] == 0x1e;
        });
        OA_CHECK(found != sent.end());
        if (found == sent.end())
            return;
        records::wire::PlayerSetup setup{};
        std::memcpy(&setup, found->data(), sizeof setup);
        std::snprintf(setup.info.map_name, sizeof setup.info.map_name, "%s", map);

        ArmedFixture f(hosting, 100, 200, artwork, labels);
        auto& own = app::LoadProbe::info(f.room, 0);
        std::snprintf(own.map_name, sizeof own.map_name, "%s", map);
        auto& seat = app::LoadProbe::info(f.room, 1);
        const uint8_t known = hosting ? 0 : 1;
        const auto bytes = [&](uint8_t mark) {
            setup.info.host = mark;
            std::array<uint8_t, sizeof setup> record{};
            std::memcpy(record.data(), &setup, sizeof setup);
            return record;
        };
        app::LoadProbe::reach(f.room, app::LanStage::loading);
        OA_CHECK(app::LoadProbe::accept_record(f.room, bytes(known)));
        OA_CHECK(!app::LoadProbe::accept_record(f.room, bytes(!known)));
        app::LoadProbe::reach(f.room, app::LanStage::placed);
        for (const uint8_t mark : {uint8_t{0}, uint8_t{1}}) {
            seat.host = known;
            setup.info.colour = static_cast<uint8_t>(3 + mark);
            app::LoadProbe::feed(f.room, bytes(mark));
            OA_CHECK(f.svc->dispatch());
            OA_CHECK(seat.host == known);
            OA_CHECK(seat.colour == 3 + mark);
        }
    }
}

/// Every machine that destroys a carrier frees what it held, and an unload places its passenger,
/// so these records can name units of any player. Only a slot outside the pool is refused.
void test_links_and_places_name_any_players_unit(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    ArmedFixture f(true, 100, 200, artwork, labels);
    f.svc->place_unit(0, 2);
    f.svc->place_unit(1, 5);
    oa::kingdoms::sim::movement::CarryLinks links{};
    const auto accepts = [&](std::array<uint8_t, 2> child, std::array<uint8_t, 2> parent) {
        const std::array<uint8_t, 7> link{0x07, child[0], child[1], parent[0], parent[1], 0xff, 1};
        std::array<uint8_t, 15> place{0x29, child[0], child[1]};
        const bool taken = app::LoadProbe::accept_record(f.room, link);
        if (!parent[0] && !parent[1])
            OA_CHECK(app::LoadProbe::accept_record(f.room, place) == taken);
        return taken;
    };
    OA_CHECK(!accepts({2, 0}, {0, 0}));
    f.svc->events.links = &links;
    app::LoadProbe::bind_events(f.room, f.svc->events);
    OA_CHECK(accepts({2, 0}, {0, 0}));
    OA_CHECK(accepts({5, 0}, {0, 0}));
    OA_CHECK(accepts({2, 0}, {5, 0}));
    OA_CHECK(!accepts({16, 0}, {0, 0}));
    OA_CHECK(!accepts({2, 0}, {2, 1}));
}

/// A player asks for a vote and answers it by typing, which happens between the battle's
/// steps. The next step shows each line in the battle's messages, once and in order.
void test_votes_typed_between_steps(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    ArmedFixture f(true, 100, 200, artwork, labels);
    f.room.vote_on_removals(60, 90);
    oa::base::text::copy_terminated(app::LoadProbe::game(f.room).players[1].name, "Bea");
    const auto shown = [&] {
        std::vector<std::string> lines;
        for (const auto& chat : std::exchange(f.svc->chats, {}))
            lines.push_back(chat.text);
        return lines;
    };
    OA_CHECK(!f.room.cast_vote(true));

    // Before the battle's first step, then between two steps.
    const std::string asked = "Vote: reject Bea (1 yes/0 no/2, 60s)";
    OA_CHECK(f.room.propose_removal(1));
    OA_CHECK(shown().empty());
    OA_CHECK(f.svc->dispatch());
    OA_CHECK(shown() == std::vector{asked});
    OA_CHECK(f.room.cast_vote(true));
    OA_CHECK(f.room.cast_vote(false));
    OA_CHECK(shown().empty());
    OA_CHECK(f.svc->dispatch());
    const std::string refused = "Vote: reject Bea (0 yes/1 no/2, 60s)";
    const std::string kept = "Bea stays in the game";
    OA_CHECK(shown() == (std::vector{asked, refused, kept}));
    OA_CHECK(f.svc->dispatch());
    OA_CHECK(shown().empty());
    // The report has each line as it was said.
    OA_CHECK(
        f.log.str().find(asked + "\n" + asked + "\n" + refused + "\n" + kept + "\n") !=
        std::string::npos
    );
    std::puts("votes typed between steps: each line shown once by the next step");
}

#if defined(__linux__)
using app::tests::loopback_address;

/// A display clock that runs, as a program's does. A datagram's later records are due only as it does.
double running_clock(void*) {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration<double>(now).count();
}

struct LoopbackNode {
    std::ostringstream log{};
    std::unique_ptr<app::LanRoom> room{};
    std::string address{};
    std::string error{};
    std::atomic<bool> settled{};
    std::atomic<bool> failed{};
    std::atomic<std::size_t> seated{}; ///< players the room has seated, a host itself first
};

/// Finds and joins the game, or opens it, and keeps the battle room going until `done`.
/// `settled` follows whether this room sees every player ready.
template <class Done>
void settle_room(LoopbackNode& node, bool hosting, std::size_t count, Done done) {
    const auto fail = [&](std::string error) {
        node.error = std::move(error);
        node.failed = true;
    };
    if (!hosting) {
        for (int attempt = 0; !node.room->selection(); ++attempt) {
            if (attempt == 100 || done())
                return fail("the game was not listed");
            if (auto error = node.room->search(); !error.empty())
                return fail(std::move(error));
        }
    }
    if (auto error = node.room->connect(); !error.empty())
        return fail(std::move(error));
    bool toggled = false;
    while (!done()) {
        node.seated = node.room->game().player_count;
        if (auto error = node.room->poll(true); !error.empty()) {
            if (!done())
                fail(std::move(error));
            return;
        }
        if (!hosting && !toggled && node.room->stage() == app::LanStage::seated) {
            if (auto error = node.room->toggle_guest_ready(); !error.empty())
                return fail(std::move(error));
            toggled = true;
        }
        node.settled =
            node.room->stage() == app::LanStage::ready && node.room->game().player_count == count;
    }
}

/// Opens `count` real LanRoom sockets on distinct loopback addresses and settles their battle room.
/// @param show_frames have the logs list every frame
bool settle_loopback_rooms(
    std::vector<std::unique_ptr<LoopbackNode>>& nodes,
    std::span<const char* const> names,
    const char* title,
    int ip_base,
    bool show_frames = false
) {
    const auto count = names.size();
    nodes.clear();
    nodes.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        auto node = std::make_unique<LoopbackNode>();
        node->address = loopback_address(ip_base + static_cast<int>(i));
        node->room = std::make_unique<app::LanRoom>(i == 0, node->log, quiet);
        if (show_frames)
            node->room->show_frames();
        if (!node->room->name(names[i], title) ||
            !node->room->addresses(node->address, i == 0 ? "" : nodes[0]->address))
            return false;
        nodes.push_back(std::move(node));
    }

    std::atomic<bool> stop{};
    auto run = [&](std::size_t idx) {
        settle_room(*nodes[idx], idx == 0, count, [&] { return stop.load(); });
    };

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    const auto all_settled = [&] {
        return std::ranges::all_of(nodes, [](const auto& n) { return n->settled.load(); });
    };
    const auto any_failed = [&] {
        return std::ranges::any_of(nodes, [](const auto& n) { return n->failed.load(); });
    };
    const auto wait_for = [&](auto reached) {
        while (!reached() && !any_failed() && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    };
    // The host opens the room, then each guest comes once the host has seated the one before.
    std::vector<std::thread> threads;
    for (std::size_t i = 0; i < count; ++i) {
        threads.emplace_back(run, i);
        wait_for([&] { return nodes[0]->seated > i; });
    }
    wait_for(all_settled);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const bool ok = all_settled() && !any_failed();
    stop = true;
    for (auto& t : threads)
        t.join();
    if (!ok) {
        for (std::size_t i = 0; i < count; ++i)
            std::fprintf(
                stderr,
                "loopback %s (%s): %s\n%s\n",
                names[i],
                nodes[i]->address.c_str(),
                nodes[i]->error.c_str(),
                nodes[i]->log.str().c_str()
            );
    }
    return ok;
}

uint8_t seat_named(const app::LanRoom& room, std::string_view name) {
    const auto& g = room.game();
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        if (g.players[i].occupied && std::strcmp(g.players[i].name, name.data()) == 0)
            return i;
    }
    return OA_KINGDOMS_PLAYER_COUNT;
}

void enter_live_play(
    std::vector<std::unique_ptr<LoopbackNode>>& nodes,
    std::vector<std::unique_ptr<RoomServices>>& services,
    const oa::AssetStore* artwork,
    const languages::TranslationTable* labels
) {
    services.clear();
    for (auto& node : nodes) {
        app::LoadProbe::reach(*node->room, app::LanStage::placed);
        app::LoadProbe::game(*node->room).match_phase = 3;
        services.push_back(std::make_unique<RoomServices>(*node->room, artwork, labels));
    }
}

/// Seats a unit of the second player on this machine, which then reads that player's updates of it.
void take_updates(KingdomsGame& game, RoomServices& services) {
    game.unit_def_count = static_cast<int32_t>(services.defs.size());
    game.type_id_bits = 1;
    services.stream_hooks.settle = [](void*, KingdomsUnit&) {};
    services.stream_hooks.full = [](void*, KingdomsUnit&, oa::netgame::BitReader&) {};
    services.place_unit(1, 2);
}

/// Broadcasts a player's update with no change in it. In a hundredth tick it needs no unit's
/// full state after its list.
void send_empty_update(records::RecordSession& out, uint32_t owner, uint32_t tick) {
    std::array<uint8_t, 10> update{0x2c, 0x0a, 0, 0, 0, 0, 0, 0xff, 0xff, 0};
    bytes::store_le32(update.data() + 3, tick);
    OA_CHECK(records::net_broadcast_record(out, owner, update) != 0);
}

/// Has a guest press Ready while the host changes a seat, in both orders, and checks that both
/// rooms then agree that the guest is ready. No clock decides the order: one thread serves both
/// rooms, and each reads only when its turn comes. Both start without a mark.
/// @param poll_guest serves the guest's room once
/// @param press presses Ready on the guest's machine
template <class PollGuest, class Press>
void ready_crosses_changes_of_seats(
    app::LanRoom& host, app::LanRoom& guest, PollGuest poll_guest, Press press
) {
    using app::LanStage;
    using app::RowClick;
    constexpr uint8_t mark = 0x20;
    oa::kingdoms::ui::screens_skirmish::ComputerNames names;
    std::string host_problem;
    const auto until = [&](const char* what, bool serve_host, auto reached) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        bool there = reached();
        while (!there && host_problem.empty() && std::chrono::steady_clock::now() < deadline) {
            if (!poll_guest())
                break;
            if (serve_host)
                host_problem = host.poll(true);
            there = reached();
        }
        if (!there)
            std::fprintf(stderr, "no %s: host '%s'\n", what, host_problem.c_str());
        OA_CHECK(there);
        return there;
    };
    const auto marked = [&](bool ready) {
        return bool(host.info(1).session_flags & mark) == ready &&
               bool(guest.info(0).session_flags & mark) == ready;
    };
    const auto settled = [&](LanStage stage) {
        return host.stage() == stage && guest.stage() == stage && marked(stage == LanStage::ready);
    };
    // The first click seats a computer player, the next removes it and closes the row, and the
    // one after opens the row again.
    constexpr uint8_t row = 2;
    const auto seats_or_removes = [&] {
        if (host.closed(row))
            OA_CHECK(host.click_name(row, names) == RowClick::changed);
        OA_CHECK(host.click_name(row, names) == RowClick::changed);
    };
    for (const bool press_first : {false, true})
        for (const uint32_t players : {3u, 2u}) {
            if (press_first)
                press();
            seats_or_removes();
            if (!press_first) {
                // The guest reads of the change, and the host does not answer yet.
                if (!until("change on the guest's machine", false, [&] {
                        return guest.game().player_count == players &&
                               guest.stage() < LanStage::seated;
                    }))
                    return;
                press();
            }
            OA_CHECK(guest.info(0).session_flags & mark);
            if (!until("ready room", true, [&] {
                    return settled(LanStage::ready) && host.game().player_count == players &&
                           guest.game().player_count == players;
                }))
                return;
            // The host's own settings leave the mark alone too.
            const auto side = static_cast<uint8_t>(host.info(0).side ^ 1);
            OA_CHECK(host.choose_side(side, 0).empty());
            if (!until("side on the guest's machine", true, [&] {
                    return guest.info(1).side == side;
                }))
                return;
            OA_CHECK(settled(LanStage::ready) && host.may_start());
            press();
            if (!until("cleared mark", true, [&] { return settled(LanStage::seated); }))
                return;
        }
}

/// Two rooms: the guest's press reaches the host whatever the host does with its seats.
void test_ready_crosses_changes_of_seats() {
    constexpr std::array<const char*, 2> names{"Ada", "Bea"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "ReadyCross2", 150));
    if (nodes.size() != 2)
        return;
    auto& host = *nodes[0]->room;
    auto& guest = *nodes[1]->room;
    const auto press = [&] { OA_CHECK(guest.toggle_guest_ready().empty()); };
    press();
    std::string problem;
    const auto poll_guest = [&] {
        problem = guest.poll(true);
        if (!problem.empty())
            std::fprintf(stderr, "guest: %s\n", problem.c_str());
        return problem.empty();
    };
    while (host.stage() != app::LanStage::seated && poll_guest() && host.poll(true).empty())
        ;
    ready_crosses_changes_of_seats(host, guest, poll_guest, press);
}

/// The same with the whole game as the guest: the player presses the lamp in the battle room.
void test_a_pressed_lamp_crosses_changes_of_seats() {
    using Kind = app::MenuEvent::Kind;
    const auto folder = oa::test::kingdoms_game_directory();
    if (folder.empty())
        return;
    app::Runtime game(quiet);
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    auto hooks = game.game_hooks();
    OA_CHECK(hooks.create(hooks.context) && game.frame);
    if (!game.frame)
        return;
    app::bind_lan(game);
    const auto click = [&](int x, int y) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            game.cinema.input.push_back({kind, x, y});
            OA_CHECK(hooks.receive_input(hooks.context));
        }
    };
    click(518, 300); // Play an Opponent
    const auto host_address = loopback_address(152);
    std::ostringstream host_log, guest_log;
    app::LanRoom host(true, host_log, quiet);
    OA_CHECK(host.name("Ada", "Lamp") && host.addresses(host_address, ""));
    OA_CHECK(host.connect().empty());
    game.lan = std::make_unique<app::LanRoom>(false, guest_log, quiet);
    auto& guest = *game.lan;
    OA_CHECK(guest.name("Bea", "Lamp") && guest.addresses(loopback_address(153), host_address));
    {
        // The guest's search and its join wait for the host's answers.
        std::atomic<bool> joined{};
        std::thread serving([&] {
            while (!joined && host.poll(true).empty())
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
        });
        for (int attempt = 0; attempt < 40 && !guest.selection(); ++attempt)
            OA_CHECK(guest.search().empty());
        OA_CHECK(guest.selection() && guest.connect().empty());
        joined = true;
        serving.join();
    }
    game.headless = false;
    const auto poll_guest = [&] {
        (void)app::runtime_calls::poll_room(game);
        return game.problem.empty() && game.room_open();
    };
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while ((host.stage() != app::LanStage::seated || guest.stage() != app::LanStage::seated) &&
           std::chrono::steady_clock::now() < deadline) {
        (void)poll_guest();
        OA_CHECK(host.poll(true).empty());
    }
    OA_CHECK(poll_guest());
    ready_crosses_changes_of_seats(host, guest, poll_guest, [&] { click(76, 72); });
}

/// Real 3-room loopback: a peer that goes silent on the wire is counted down in Reject.gui
/// and dropped with 0x19 reason 6 at timeout + 20 s on the scaled clock, killing its units.
void test_loopback_three_rooms_stall_drop(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    constexpr std::array<const char*, 3> names{"Ada", "Bea", "Cy"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Stall3", 85));
    if (nodes.size() != 3)
        return;

    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    const uint8_t cy_on_ada = seat_named(*nodes[0]->room, "Cy");
    const uint8_t bea_on_ada = seat_named(*nodes[0]->room, "Bea");
    const uint8_t cy_on_bea = seat_named(*nodes[1]->room, "Cy");
    OA_CHECK(cy_on_ada < OA_KINGDOMS_PLAYER_COUNT);
    OA_CHECK(bea_on_ada < OA_KINGDOMS_PLAYER_COUNT);
    OA_CHECK(cy_on_bea < OA_KINGDOMS_PLAYER_COUNT);
    if (cy_on_ada >= OA_KINGDOMS_PLAYER_COUNT || bea_on_ada >= OA_KINGDOMS_PLAYER_COUNT ||
        cy_on_bea >= OA_KINGDOMS_PLAYER_COUNT)
        return;

    svc[0]->place_unit(cy_on_ada, 3);
    svc[0]->place_unit(cy_on_ada, 4);
    nodes[0]->room->state().reports.active = 1;

    // Drive all three scaled clocks to t = 5.0s (150 scaled ticks) and exchange real 0x02 pings.
    for (auto& s : svc)
        s->clock.seconds = 5.0;
    for (auto& n : nodes) {
        n->room->send_ping();
        OA_CHECK(n->room->flush(150, true));
    }
    const auto ping_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < ping_deadline &&
           (nodes[0]->room->game().players[bea_on_ada].clock_sample != 150 ||
            nodes[0]->room->game().players[cy_on_ada].clock_sample != 150 ||
            nodes[1]->room->game().players[cy_on_bea].clock_sample != 150)) {
        for (auto& s : svc)
            OA_CHECK(s->dispatch());
        for (auto& n : nodes)
            OA_CHECK(n->room->flush(150, true));
    }
    // Drain any in-flight 0x02 ping replies while all three clocks are still at t = 5.0s.
    const auto drain_until = std::chrono::steady_clock::now() + std::chrono::milliseconds(200);
    while (std::chrono::steady_clock::now() < drain_until) {
        for (auto& s : svc)
            OA_CHECK(s->dispatch());
        for (auto& n : nodes)
            OA_CHECK(n->room->flush(150, true));
    }
    // Clock samples came purely from wire traffic, never written by hand.
    OA_CHECK(nodes[0]->room->game().players[bea_on_ada].clock_sample == 150);
    OA_CHECK(nodes[0]->room->game().players[cy_on_ada].clock_sample == 150);
    OA_CHECK(nodes[1]->room->game().players[cy_on_bea].clock_sample == 150);

    // Both guests' records are waiting when Ada next looks, 31 s after the last ones. The late-player
    // scan runs once, after all of them: neither guest is counted down.
    svc[0]->clock.seconds = 36.0;
    svc[1]->clock.seconds = 36.0;
    svc[2]->clock.seconds = 36.0;
    for (const std::size_t guest : {std::size_t{1}, std::size_t{2}}) {
        nodes[guest]->room->send_ping();
        OA_CHECK(nodes[guest]->room->flush(1080, true));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    OA_CHECK(svc[0]->dispatch());
    OA_CHECK(nodes[0]->room->game().players[bea_on_ada].clock_sample == 1080);
    OA_CHECK(nodes[0]->room->game().players[cy_on_ada].clock_sample == 1080);
    OA_CHECK(!nodes[0]->room->reject_dialog_open());
    OA_CHECK(nodes[0]->log.str().find("will be rejected") == std::string::npos);
    for (auto& s : svc)
        s->clock.seconds = 5.0;
    app::LoadProbe::game(*nodes[0]->room).players[bea_on_ada].clock_sample = 150;
    app::LoadProbe::game(*nodes[0]->room).players[cy_on_ada].clock_sample = 150;

    // Ada's own clock runs on past the silent player's last update. A live match does not wait
    // for that update: a dispatch comes back at once and the match is still good.
    app::LoadProbe::game(*nodes[0]->room).players[0].body_tick = 600;
    const auto before_dispatch = std::chrono::steady_clock::now();
    OA_CHECK(svc[0]->dispatch());
    OA_CHECK(std::chrono::steady_clock::now() - before_dispatch < std::chrono::seconds(1));

    // Cy goes silent. Advance the scaled clock to t = 36.0s while Bea keeps pinging over the wire.
    svc[0]->clock.seconds = 36.0;
    svc[1]->clock.seconds = 36.0;
    nodes[1]->room->send_ping();
    OA_CHECK(nodes[1]->room->flush(1080, true));
    const auto bea_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < bea_deadline &&
           nodes[0]->room->game().players[bea_on_ada].clock_sample != 1080) {
        OA_CHECK(svc[0]->dispatch());
        OA_CHECK(nodes[0]->room->flush(1080, true));
    }
    OA_CHECK(nodes[0]->room->game().players[bea_on_ada].clock_sample == 1080);
    OA_CHECK(svc[0]->dispatch());
    OA_CHECK(nodes[0]->room->reject_dialog_open());
    OA_CHECK(nodes[0]->room->reject_dialog_message() == "Cy will be rejected in 19 seconds");
    OA_CHECK(nodes[0]->log.str().find("Cy will be rejected in 19 seconds\n") != std::string::npos);
    OA_CHECK(nodes[0]->room->game().players[cy_on_ada].occupied == 1);

    // Advance the scaled clock to t = 55.0s (Cy silent 50.0s == timeout 30 + grace 20).
    svc[0]->clock.seconds = 55.0;
    svc[1]->clock.seconds = 55.0;
    OA_CHECK(svc[0]->dispatch());
    OA_CHECK(nodes[0]->room->flush(1650, true));
    OA_CHECK(!nodes[0]->room->reject_dialog_open());
    OA_CHECK(nodes[0]->room->game().players[cy_on_ada].occupied == 0);
    OA_CHECK(nodes[0]->room->game().player_count == 2);
    OA_CHECK(svc[0]->removed_slots == (std::vector<uint16_t>{3, 4}));
    OA_CHECK(svc[0]->submitted_reports == (std::vector<std::pair<int32_t, uint8_t>>{{3, 3}}));

    // Bea receives Ada's 0x19 reason-6 broadcast over the wire and drops Cy too.
    const auto drop_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < drop_deadline &&
           nodes[1]->room->game().players[cy_on_bea].occupied != 0) {
        OA_CHECK(svc[1]->dispatch());
        OA_CHECK(nodes[1]->room->flush(1650, true));
    }
    OA_CHECK(nodes[1]->room->game().players[cy_on_bea].occupied == 0);
    OA_CHECK(nodes[1]->room->game().player_count == 2);
    std::puts("loopback 3-room stall drop: Cy counted down and dropped with 0x19 reason 6");
}

/// Real 3-room loopback: closing a peer's socket removes it through DirectPlay's destroy-player
/// system message (and migrates the host mark when the host's socket closes).
void test_loopback_three_rooms_socket_close(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    // Part 1: the peer occupying Ada's primary remote_id closes its socket; Ada and the other
    // guest drop it via DPSYS_DESTROYPLAYERORGROUP, Ada switches remote_id to the surviving
    // mirrored seat (skipping a computer seat), and closing the last peer stops Ada's dispatch.
    {
        constexpr std::array<const char*, 3> names{"Ada", "Bea", "Cy"};
        std::vector<std::unique_ptr<LoopbackNode>> nodes;
        OA_CHECK(settle_loopback_rooms(nodes, names, "CloseGuest3", 89));
        if (nodes.size() != 3)
            return;
        std::vector<std::unique_ptr<RoomServices>> svc;
        enter_live_play(nodes, svc, artwork, labels);
        auto& ada_game = app::LoadProbe::game(*nodes[0]->room);
        const std::size_t first_idx =
            nodes[1]->room->game().players[0].directplay_id == ada_game.players[1].directplay_id
                ? 1
                : 2;
        const std::size_t second_idx = 3 - first_idx;
        const char* first_name = names[first_idx];
        const char* second_name = names[second_idx];
        const uint8_t first_on_ada = seat_named(*nodes[0]->room, first_name);
        const uint8_t second_on_ada = seat_named(*nodes[0]->room, second_name);
        const uint8_t first_on_second = seat_named(*nodes[second_idx]->room, first_name);
        OA_CHECK(
            first_on_ada == 1 && second_on_ada == 2 && first_on_second < OA_KINGDOMS_PLAYER_COUNT
        );
        if (first_on_ada < OA_KINGDOMS_PLAYER_COUNT)
            svc[0]->place_unit(first_on_ada, 5);
        // Place a watcher seat on slot 3 (status 4: occupied, neither local nor mirrored)
        // so remote_id selection must skip non-mirrored seats.
        ada_game.players[3].occupied = 1;
        ada_game.players[3].status = 4;
        ada_game.players[3].index = 3;
        ada_game.players[3].player_info = 4;
        ada_game.players[3].directplay_id = ada_game.players[0].directplay_id;

        // Close first guest's socket cleanly (host_close -> engine_close -> delete_player).
        svc[first_idx].reset();
        nodes[first_idx]->room.reset();

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline &&
               (nodes[0]->room->game().players[first_on_ada].occupied != 0 ||
                nodes[second_idx]->room->game().players[first_on_second].occupied != 0)) {
            OA_CHECK(svc[0]->dispatch());
            OA_CHECK(svc[second_idx]->dispatch());
        }
        OA_CHECK(nodes[0]->room->game().players[first_on_ada].occupied == 0);
        OA_CHECK(nodes[0]->room->game().player_count == 2);
        OA_CHECK(svc[0]->removed_slots == (std::vector<uint16_t>{5}));
        OA_CHECK(nodes[second_idx]->room->game().players[first_on_second].occupied == 0);
        OA_CHECK(nodes[second_idx]->room->game().player_count == 2);

        // Close the last remaining peer: its units go and the match plays on alone.
        svc[0]->place_unit(second_on_ada, 6);
        svc[second_idx].reset();
        nodes[second_idx]->room.reset();
        const auto last_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < last_deadline &&
               nodes[0]->room->game().players[second_on_ada].occupied != 0)
            OA_CHECK(svc[0]->dispatch());
        OA_CHECK(nodes[0]->room->game().players[second_on_ada].occupied == 0);
        OA_CHECK(svc[0]->removed_slots == (std::vector<uint16_t>{5, 6}));
        OA_CHECK(svc[0]->dispatch());
        OA_CHECK(
            nodes[0]->log.str().find("The other Kingdoms player left the game.") !=
            std::string::npos
        );
    }

    // Part 2: host Ada closes its socket; Bea and Cy drop Ada via DPSYS_DESTROYPLAYERORGROUP
    // and elect the same highest remaining human DirectPlay id as host.
    {
        constexpr std::array<const char*, 3> names{"Ada", "Bea", "Cy"};
        std::vector<std::unique_ptr<LoopbackNode>> nodes;
        OA_CHECK(settle_loopback_rooms(nodes, names, "CloseHost3", 93));
        if (nodes.size() != 3)
            return;
        std::vector<std::unique_ptr<RoomServices>> svc;
        enter_live_play(nodes, svc, artwork, labels);
        const uint8_t ada_on_bea = seat_named(*nodes[1]->room, "Ada");
        const uint8_t ada_on_cy = seat_named(*nodes[2]->room, "Ada");
        const uint32_t bea_id = nodes[1]->room->game().players[0].directplay_id;
        const uint32_t cy_id = nodes[2]->room->game().players[0].directplay_id;
        const int32_t expected_host = static_cast<int32_t>(std::max(bea_id, cy_id));

        svc[0].reset();
        nodes[0]->room.reset();

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline &&
               (nodes[1]->room->game().players[ada_on_bea].occupied != 0 ||
                nodes[2]->room->game().players[ada_on_cy].occupied != 0)) {
            OA_CHECK(svc[1]->dispatch());
            OA_CHECK(svc[2]->dispatch());
        }
        OA_CHECK(nodes[1]->room->game().players[ada_on_bea].occupied == 0);
        OA_CHECK(nodes[2]->room->game().players[ada_on_cy].occupied == 0);
        OA_CHECK(nodes[1]->room->game().player_count == 2);
        OA_CHECK(nodes[2]->room->game().player_count == 2);
        OA_CHECK(nodes[1]->room->host_id() == expected_host);
        OA_CHECK(nodes[2]->room->host_id() == expected_host);

        // The two survivors still hear each other without the first host.
        const uint8_t cy_on_bea = seat_named(*nodes[1]->room, "Cy");
        const uint8_t bea_on_cy = seat_named(*nodes[2]->room, "Bea");
        for (const std::size_t i : {std::size_t{1}, std::size_t{2}}) {
            svc[i]->clock.seconds = 7.0;
            nodes[i]->room->send_ping();
            OA_CHECK(nodes[i]->room->flush(210, true));
        }
        const auto heard = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < heard &&
               (nodes[1]->room->game().players[cy_on_bea].clock_sample != 210 ||
                nodes[2]->room->game().players[bea_on_cy].clock_sample != 210)) {
            OA_CHECK(svc[1]->dispatch());
            OA_CHECK(svc[2]->dispatch());
        }
        OA_CHECK(nodes[1]->room->game().players[cy_on_bea].clock_sample == 210);
        OA_CHECK(nodes[2]->room->game().players[bea_on_cy].clock_sample == 210);

        // Bea's session loses Cy while messages from Cy still wait to be read. What Bea sends
        // before reading that Cy left is lost, and her match plays on.
        auto& bea = *nodes[1]->room;
        for (const double seconds : {60.0, 61.0, 62.0}) {
            svc[2]->clock.seconds = seconds;
            nodes[2]->room->send_ping();
            OA_CHECK(nodes[2]->room->flush(static_cast<uint32_t>(seconds * 30.0), true));
        }
        svc[2].reset();
        nodes[2]->room.reset();
        const auto lost = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        const auto in_session = [&] {
            return app::LoadProbe::player_address(bea, cy_id) != std::array<uint8_t, 4>{};
        };
        while (std::chrono::steady_clock::now() < lost && in_session())
            OA_CHECK(app::LoadProbe::dispatch(bea));
        OA_CHECK(!in_session() && bea.game().players[cy_on_bea].occupied != 0);
        app::LoadProbe::delivery(bea).relay = true;
        svc[1]->clock.seconds = 60.0;
        bea.send_ping();
        OA_CHECK(bea.flush(1800, true));
        while (std::chrono::steady_clock::now() < lost &&
               bea.game().players[cy_on_bea].occupied != 0)
            OA_CHECK(svc[1]->dispatch());
        OA_CHECK(bea.game().players[cy_on_bea].occupied == 0);
    }
    std::puts("loopback 3-room socket close: destroy-player and host handover over real sockets");
}

/// Real 2-room loopback: 0x2E map download travels over the wire from host to guest onto disk.
void test_loopback_map_download_over_wire() {
    std::random_device rng;
    const auto tag = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                     "-" + std::to_string(rng());
    const auto temp_root =
        std::filesystem::temp_directory_path() / ("oa-kingdoms-wire-map-test-" + tag);
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);
    const auto host_dir = temp_root / "host";
    const auto guest_dir = temp_root / "guest";
    std::filesystem::create_directories(host_dir / "MAPS", ec);
    std::filesystem::create_directories(guest_dir, ec);

    std::vector<uint8_t> map_bytes(1500);
    for (std::size_t i = 0; i < map_bytes.size(); ++i)
        map_bytes[i] = static_cast<uint8_t>((i * 53u + 7u) & 0xffu);
    {
        std::ofstream out(host_dir / "MAPS" / "arena.kmp", std::ios::binary);
        out.write(
            reinterpret_cast<const char*>(map_bytes.data()),
            static_cast<std::streamsize>(map_bytes.size())
        );
    }

    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "MapWire2", 97));
    if (nodes.size() != 2) {
        std::filesystem::remove_all(temp_root, ec);
        return;
    }

    auto& host = *nodes[0]->room;
    auto& guest = *nodes[1]->room;
    video::DisplayTables hdisp{}, gdisp{};
    video::Countdowns htimers{}, gtimers{};
    video::video_set_time_scale(hdisp, 30, htimers, {.seconds = running_clock});
    ClockBox clock{};
    const video::ClockHooks guest_clock{.context = &clock, .seconds = read_clock};
    video::video_set_time_scale(gdisp, 30, gtimers, guest_clock);
    host.bind_load_clock(hdisp, {.seconds = running_clock});
    guest.bind_load_clock(gdisp, guest_clock);
    host.bind_transfer_store(nullptr, host_dir);
    guest.bind_transfer_store(nullptr, guest_dir);
    app::LoadProbe::prepare_mission(host);
    app::LoadProbe::prepare_mission(guest);
    oa::base::text::copy_terminated(host.state().selected.mission_name, "arena");

    OA_CHECK(host.start_host());
    std::string host_err, guest_err;
    std::thread th([&] { host_err = host.start_loading(); });
    std::thread tg([&] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (guest.stage() < app::LanStage::starting &&
               std::chrono::steady_clock::now() < deadline) {
            if (auto err = guest.poll(false); !err.empty()) {
                guest_err = err;
                return;
            }
        }
        guest_err = guest.start_loading();
    });
    th.join();
    tg.join();
    OA_CHECK(host_err.empty());
    OA_CHECK(guest_err.empty());

    // Enter loading phase (phase 1) where 0x2E is admitted, and request the map over the wire.
    app::LoadProbe::reach(host, app::LanStage::loading);
    app::LoadProbe::reach(guest, app::LanStage::loading);
    app::LoadProbe::game(host).match_phase = 1;
    app::LoadProbe::game(guest).match_phase = 1;

    OA_CHECK(guest.request_map_file("MAPS\\arena.kmp", guest.game().players[1]));
    OA_CHECK(guest.file_transfer_pending() == 1);
    OA_CHECK(guest.flush(60, true));

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < deadline && guest.file_transfer_pending() != 0) {
        OA_CHECK(host.poll_load(&host, [](void*) { return 1u; }));
        OA_CHECK(guest.poll_load(&guest, [](void*) { return 1u; }));
    }
    OA_CHECK(guest.file_transfer_pending() == 0);
    OA_CHECK(guest.file_transfer_progress() == 100);

    std::ifstream in(guest_dir / "MAPS" / "arena.kmp", std::ios::binary);
    std::vector<uint8_t> got(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
    );
    OA_CHECK(got == map_bytes);
    std::filesystem::remove_all(temp_root, ec);
    std::puts("loopback 2-room 0x2E download: 1500 bytes received over wire onto disk");

    // The download ran even with the guest's clock held still. Now an
    // early poll must defer the departure until the next loading pass.
    OA_CHECK(guest.stage() == app::LanStage::loading);
    host.leave();
    OA_CHECK(guest.poll_load(&guest, nullptr));
    OA_CHECK(guest.host_id() != -1);
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (guest.host_id() != -1 && std::chrono::steady_clock::now() < limit) {
        clock.seconds += 1.0;
        if (!guest.poll_load(&guest, nullptr))
            break;
    }
    OA_CHECK(guest.host_id() == -1);
    OA_CHECK(
        nodes[1]->log.str().find("The other Kingdoms player left the game.") != std::string::npos
    );
    std::puts("loopback: host left during loading, guest notified and wait ended");
}

/// The rooms of one battle while it loads, over real sockets, on a clock that only the check moves.
class LoadingBattle {
  public:

    /// Settles the battle room and takes every machine to its first loading pass.
    /// @param late the third player's start reaches the second machine at once and the host only
    ///        after the second one's unit names; every machine then agrees on the names
    LoadingBattle(std::size_t count, int ip_base, bool late = false) {
        constexpr std::array<const char*, 3> names{"Host", "Bea", "Cy"};
        constexpr uint8_t entering = 0x80; // the player has started its match
        const auto title = "Loading" + std::to_string(ip_base);
        if (!settle_loopback_rooms(nodes, std::span(names).first(count), title.c_str(), ip_base))
            return;
        for (auto& node : nodes)
            app::LoadProbe::hold_clock(*node->room, now_ms);
        // The clock the battle is shown by starts with the match.
        started_ms = now_ms;
        for (auto& node : nodes) {
            auto& display = *displays.emplace_back(std::make_unique<Display>());
            const video::ClockHooks hooks{.context = this, .seconds = read_battle_clock};
            video::video_set_time_scale(display.tables, 30, display.timers, hooks);
            node->room->bind_load_clock(display.tables, hooks);
            app::LoadProbe::prepare_mission(*node->room);
        }
        if (!nodes[0]->room->start_host())
            return;
        std::vector<std::thread> starting;
        for (auto& node : nodes)
            starting.emplace_back([this, &node, &names, late] {
                const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
                while (node->room->stage() < app::LanStage::starting && node->error.empty() &&
                       std::chrono::steady_clock::now() < limit)
                    node->error = node->room->poll(false);
                if (late && &node == &nodes[1]) {
                    auto& heard =
                        app::LoadProbe::info(*node->room, seat_named(*node->room, names[2]));
                    heard.session_flags = static_cast<uint8_t>(heard.session_flags | entering);
                } else if (late && &node == &nodes[2]) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                }
                if (node->error.empty())
                    node->error = node->room->start_loading();
                if (late && node->error.empty())
                    node->error = agree_on_a_unit(*node->room);
                // The others wait on a clock that stands still, so they are told.
                if (late && !node->error.empty()) {
                    app::LoadProbe::release_clock(*node->room);
                    node->room->leave();
                }
            });
        for (auto& thread : starting)
            thread.join();
        for (auto& node : nodes) {
            auto& room = *node->room;
            if (!node->error.empty())
                return;
            app::LoadProbe::reach(room, app::LanStage::agreed);
            auto& game = app::LoadProbe::game(room);
            game.match_phase = 1;
            app::begin_load(game, &app::LoadProbe::info(room, 0), app::LoadProbe::roster(room), 0);
        }
        opened = true;
    }

    ~LoadingBattle() {
        for (auto& node : nodes)
            app::LoadProbe::release_clock(*node->room);
    }

    LoadingBattle(const LoadingBattle&) = delete;
    LoadingBattle& operator=(const LoadingBattle&) = delete;

    app::LanRoom& room(std::size_t machine) { return *nodes[machine]->room; }

    /// The machine's player gives up the match.
    void leave(std::size_t machine) {
        app::LoadProbe::release_clock(room(machine));
        room(machine).leave();
    }

    std::string said(std::size_t machine) const { return nodes[machine]->log.str(); }

    /// What ended each machine's start, empty when nothing did.
    std::string problems() const {
        std::string text;
        for (const auto& node : nodes)
            text += node->error;
        return text;
    }

    /// The machine has done its own part and enters the final wait for the others.
    void finish(std::size_t machine) {
        app::LoadProbe::game(room(machine)).loaded_gate |= OA_KINGDOMS_LOADED_GATE_BIT;
    }

    /// Lets time pass, with a loading pass each second on every machine named. The others
    /// are in one long step of their own, or have gone.
    /// @return false as soon as a machine gives up its wait
    bool pass(int seconds, const std::vector<std::size_t>& machines) {
        for (int second = 0; second < seconds; ++second) {
            now_ms += 1000;
            for (const auto machine : machines)
                if (room(machine).stage() != app::LanStage::loaded &&
                    !room(machine).poll_load(&room(machine), app::tests::send_loaded))
                    return false;
        }
        return true;
    }

    bool everyone_loaded() const {
        return std::ranges::all_of(nodes, [](const auto& node) {
            return node->room->stage() == app::LanStage::loaded;
        });
    }

    /// The machine reaches the wait for the others' monarchs, where its match has begun.
    void begin(std::size_t machine) {
        app::LoadProbe::reach(room(machine), app::LanStage::loaded);
        app::LoadProbe::game(room(machine)).match_phase = 3;
    }

    /// Gives the machine's network the battle's clock back after a check's services took it.
    void bind_clock(std::size_t machine) {
        room(machine).bind_load_clock(
            displays[machine]->tables, {.context = this, .seconds = read_battle_clock}
        );
    }

    bool opened{};

  private:

    struct Display {
        video::DisplayTables tables{};
        video::Countdowns timers{};
    };

    /// Exchanges the names of a match with one unit.
    static std::string agree_on_a_unit(app::LanRoom& room) {
        oa::kingdoms::data::defs_units::UnitTable units{};
        units.units.resize(2);
        units.units[1].stem = "araarch";
        return room.exchange_names(units);
    }

    static double read_battle_clock(void* battle) {
        const auto& self = *static_cast<const LoadingBattle*>(battle);
        return (self.now_ms.load() - self.started_ms) / 1000.0;
    }

    std::atomic<uint32_t> now_ms{};
    uint32_t started_ms{};
    std::vector<std::unique_ptr<Display>> displays{};
    std::vector<std::unique_ptr<LoopbackNode>> nodes{};
};

/// A machine that needs longer to load than a silent player gets is waited for, as long as it
/// sends, and so is one that is silent for a whole minute in one step. All enter the battle.
/// @return what went wrong, empty when nothing did
std::string wait_for_slow_loader(std::size_t count, std::size_t slow, int ip_base) {
    LoadingBattle battle(count, ip_base);
    if (!battle.opened)
        return "the rooms did not start loading";
    // The slow machine itself waits only 50 s for a silent player. After its long step it
    // must read what the others sent meanwhile before it counts their silence.
    oa::kingdoms::platform::Options options{};
    options.set_dword("GameOptions", "MultiTimeOutSecs", 30);
    battle.room(slow).read_drop_rule(options);
    std::vector<std::size_t> everyone, others;
    for (std::size_t machine = 0; machine < count; ++machine) {
        everyone.push_back(machine);
        if (machine == slow)
            continue;
        others.push_back(machine);
        battle.finish(machine);
    }
    if (!battle.pass(95, everyone))
        return "a player who still loads and sends was given up";
    if (!battle.pass(60, others))
        return "a player busy in one long step was given up";
    if (!battle.pass(3, everyone))
        return "the match did not go on after the long step";
    if (battle.everyone_loaded())
        return "the match began without the slow player";
    battle.finish(slow);
    for (int second = 0; second < 30 && !battle.everyone_loaded(); ++second)
        if (!battle.pass(1, everyone))
            return "the last wait failed";
    if (!battle.everyone_loaded())
        return "the battle did not begin";
    for (const auto machine : everyone)
        if (!battle.room(machine).close_load_screen())
            return "a player did not enter the battle";
    return {};
}

/// A player who has gone without a word is noticed 80 s after the last one, as in play, and one
/// who leaves at once, by a machine that still loads as by one in the final wait.
/// @return what went wrong, empty when nothing did
std::string notice_lost_loader(std::size_t lost, bool final_wait, bool leaves, int ip_base) {
    LoadingBattle battle(2, ip_base);
    if (!battle.opened)
        return "the rooms did not start loading";
    const std::size_t left = 1 - lost;
    if (final_wait)
        battle.finish(left);
    if (!battle.pass(3, {lost, left}))
        return "the match did not load";
    if (leaves) {
        battle.leave(lost);
        if (battle.pass(10, {left}))
            return "a player who left was still waited for";
    } else {
        // The last frame may be read a second after it was sent.
        if (!battle.pass(78, {left}))
            return "a silent player was given up too soon";
        if (battle.pass(3, {left}))
            return "a player who has gone was still waited for";
    }
    if (battle.room(left).close_load_screen())
        return "the battle began without the other player";
    if (battle.said(left).find("The other Kingdoms player left the game.") == std::string::npos)
        return "nobody was told that the other player has gone";
    return {};
}

std::size_t times_said(const std::string& log, std::string_view line) {
    std::size_t count = 0;
    for (auto at = log.find(line); at != std::string::npos; at = log.find(line, at + 1))
        ++count;
    return count;
}

/// A guest who leaves or is lost while three players load goes alone. The other two enter the
/// battle in the seats they had, and each is told once who has gone. Without the host, or
/// with one player left, the battle ends.
/// @param lost the machine that goes: 0 for the host, or a guest
/// @return what went wrong, empty when nothing did
std::string play_on_without(std::size_t lost, bool final_wait, bool leaves, int ip_base) {
    constexpr std::array<const char*, 3> names{"Host", "Bea", "Cy"};
    constexpr std::string_view ended = "The other Kingdoms player left the game.";
    LoadingBattle battle(names.size(), ip_base);
    if (!battle.opened)
        return "the rooms did not start loading";
    std::vector<std::size_t> others;
    std::vector<uint8_t> seats;
    for (std::size_t machine = 0; machine < names.size(); ++machine)
        if (machine != lost) {
            others.push_back(machine);
            seats.push_back(seat_named(battle.room(machine), names[lost]));
            // All three are one team, and the last of those who stay only watches.
            for (uint8_t seat = 0; seat < names.size(); ++seat) {
                auto& info = app::LoadProbe::info(battle.room(machine), seat);
                phases::info_alliance_mark(info).mark = 1;
                if (leaves && seat == seat_named(battle.room(machine), names[lost == 2 ? 1 : 2]))
                    info.flags_hi = static_cast<uint8_t>(info.flags_hi | OA_KINGDOMS_INFO_HI_OPEN);
            }
        }
    if (final_wait)
        for (const auto machine : others)
            battle.finish(machine);
    if (!battle.pass(3, {0, 1, 2}))
        return "the match did not load";
    if (leaves)
        battle.leave(lost);
    else if (lost != 0 && !battle.pass(78, others))
        return "a silent player was given up too soon";
    const bool went_on = battle.pass(leaves ? 10 : lost != 0 ? 4 : 82, others);
    if (lost == 0) {
        if (went_on)
            return "the battle loaded on without its host";
        for (const auto machine : others) {
            // Each machine notices by itself in its own pass.
            while (battle.room(machine).poll_load(&battle.room(machine), app::tests::send_loaded))
                if (!battle.pass(1, {}))
                    return "time stood still";
            if (battle.room(machine).close_load_screen())
                return "the battle began without its host";
            if (times_said(battle.said(machine), ended) != 1)
                return "a player was not told once that the battle ended";
        }
        return {};
    }
    if (!went_on)
        return "the battle ended for the players who are still there";
    // The units are given out by the seats while a machine loads. All machines need the same.
    for (std::size_t at = 0; at < others.size(); ++at)
        if ((battle.room(others[at]).game().players[seats[at]].occupied != 0) == final_wait)
            return final_wait ? "the seat was kept in the final wait"
                              : "the seat went before the machine had loaded";
    for (const auto machine : others)
        battle.finish(machine);
    const auto both_loaded = [&] {
        return std::ranges::all_of(others, [&](std::size_t machine) {
            return battle.room(machine).stage() == app::LanStage::loaded;
        });
    };
    for (int second = 0; second < 30 && !both_loaded(); ++second)
        if (!battle.pass(1, others))
            return "the last wait failed";
    if (!both_loaded())
        return "the battle did not begin";
    const auto told = "Kingdoms player " + std::string(names[lost]) + " left the game.";
    for (std::size_t at = 0; at < others.size(); ++at) {
        const auto machine = others[at];
        auto& room = battle.room(machine);
        const auto& game = room.game();
        if (!room.close_load_screen())
            return "a player did not enter the battle";
        if (game.players[seats[at]].occupied || game.player_count != 2)
            return "the player who has gone still has a seat";
        if (times_said(battle.said(machine), told) != 1 ||
            times_said(battle.said(machine), ended) != 0)
            return "a player was not told once who has gone";
        if (room.host_id() != static_cast<int32_t>(battle.room(0).game().players[0].directplay_id))
            return "the host changed";
        // The original names a player who left in the result by the id the seat had.
        if (room.state().reports.seats[seats[at]].player.net_id == 0)
            return "the result does not know who has gone";
        if (std::strcmp(game.players[seats[at]].name, names[lost]) != 0)
            return "the seat lost the name of its player";
        const auto mate = seat_named(room, names[others[1 - at]]);
        auto& info = app::LoadProbe::info(room, mate);
        const auto& self = game.players[seat_named(room, names[machine])];
        if (phases::info_alliance_mark(info).mark != 1 || !self.allied[mate] ||
            self.allied[seats[at]])
            return "the teams changed";
        const bool watches = leaves && others[1 - at] == others.back();
        if (((info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0) != watches)
            return "the watcher changed";
    }
    return {};
}

/// Two players watch a third, whose machine keeps sending but needs longer than a silent player
/// gets to place the monarch. The two who wait hear each other all the while. When the third
/// leaves instead, both enter the battle, take that player out in its first tick, and read who
/// it was.
/// @return what went wrong, empty when nothing did
std::string wait_for_a_monarch(int ip_base) {
    LoadingBattle battle(3, ip_base);
    if (!battle.opened)
        return "the rooms did not start loading";
    constexpr std::size_t builder = 2;
    for (std::size_t machine = 0; machine < 3; ++machine) {
        auto& room = battle.room(machine);
        for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat)
            if (room.game().players[seat].occupied &&
                std::strcmp(room.game().players[seat].name, "Cy") != 0) {
                auto& flags = app::LoadProbe::info(room, seat).flags_hi;
                flags = static_cast<uint8_t>(flags | OA_KINGDOMS_INFO_HI_OPEN);
            }
        battle.begin(machine);
    }
    std::array<std::string, 2> problems;
    std::array<std::unique_ptr<RoomServices>, 2> services;
    std::array<uint8_t, 2> seats{};
    std::array<std::atomic<bool>, 2> done{};
    const auto assets = std::make_unique<FallbackRejectAssets>();
    for (std::size_t machine = 0; machine < 2; ++machine) {
        seats[machine] = seat_named(battle.room(machine), "Cy");
        services[machine] = std::make_unique<RoomServices>(
            battle.room(machine), assets->store.get(), &assets->labels
        );
        battle.bind_clock(machine);
    }
    std::vector<std::thread> waiting;
    for (std::size_t machine = 0; machine < 2; ++machine)
        waiting.emplace_back([&, machine] {
            oa::kingdoms::sim::orders::ConstructionEnv build{};
            std::array<uint16_t, OA_KINGDOMS_PLAYER_COUNT> types{};
            types[seats[machine]] = 1;
            problems[machine] = battle.room(machine).exchange_commanders(build, types);
            done[machine] = true;
        });
    // A second of the match for each few milliseconds of the check.
    for (int second = 0; second < 95 && !done[0] && !done[1]; ++second) {
        battle.pass(1, {});
        battle.room(builder).send_ping();
        (void)battle.room(builder).flush(static_cast<uint32_t>(second) * 30, true);
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
    const bool gave_up = done[0] || done[1];
    battle.leave(builder);
    for (int second = 0; second < 300 && !(done[0] && done[1]); ++second) {
        battle.pass(gave_up ? 1 : 0, {});
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
    const bool stuck = !done[0] || !done[1];
    if (stuck)
        battle.pass(200, {});
    for (auto& thread : waiting)
        thread.join();
    if (gave_up)
        return "a player who waits was given up: " + problems[0] + problems[1];
    if (stuck)
        return "a player who left was still waited for";
    for (std::size_t machine = 0; machine < 2; ++machine) {
        auto& room = battle.room(machine);
        auto& game = room.game();
        if (!problems[machine].empty())
            return problems[machine];
        if (!game.players[seats[machine]].occupied || !room.left_loading(seats[machine]))
            return "the player was taken out before the battle could end the units";
        if (!services[machine]->dispatch() || game.players[seats[machine]].occupied ||
            room.left_loading(seats[machine]))
            return "the battle's first tick did not take the player out";
        (void)services[machine]->dispatch();
        const auto& chats = services[machine]->chats;
        if (chats.size() != 1 || chats[0].text != "Player Cy has disconnected")
            return "the battle did not show once who has gone";
    }
    return {};
}

/// What goes on beside a battle, as the War Room's session does, is served all the while a
/// player waits for a slow one, and a failure there ends that player's loading.
/// @return what went wrong, empty when nothing did
std::string serve_while_waiting(int ip_base) {
    LoadingBattle battle(2, ip_base);
    if (!battle.opened)
        return "the rooms did not start loading";
    int served = 0;
    bool broken = false;
    battle.room(0).bind_wait_service([&] {
        ++served;
        if (broken)
            throw std::runtime_error("the session broke");
    });
    battle.finish(0);
    constexpr int waited = 40;
    if (!battle.pass(waited, {0, 1}))
        return "the wait ended";
    if (served < waited)
        return "the session was left alone while the player waited";
    broken = true;
    if (battle.pass(1, {0}))
        return "the broken session was not noticed";
    if (times_said(battle.said(0), "Loading: the session broke") != 1)
        return "the failure was not told once";
    return {};
}

/// A player who has heard everybody start sends its unit names at once, also to a machine
/// that still waits to hear of the third player. There they wait too, and nobody is lost.
/// @return what went wrong, empty when nothing did
std::string names_before_the_last_start(int ip_base) {
    LoadingBattle battle(3, ip_base, true);
    if (!battle.opened)
        return "the rooms did not start loading: " + battle.problems();
    for (std::size_t machine = 0; machine < 3; ++machine)
        if (times_said(battle.said(machine), "Kingdoms agreed units 1 ") != 1)
            return "the names were not agreed";
    return {};
}

/// Each battle has rooms and a clock of its own, so they all load side by side.
void test_loading_waits() {
    std::vector<std::pair<std::string, std::future<std::string>>> battles;
    int ip_base = 150;
    for (const auto& [count, slow] : {std::pair{2, 0}, {2, 1}, {3, 0}, {3, 2}}) {
        battles.emplace_back(
            std::to_string(count) + " players, slow " + std::to_string(slow),
            std::async(std::launch::async, wait_for_slow_loader, count, slow, ip_base)
        );
        ip_base += count;
    }
    for (const int lost : {0, 1})
        for (const bool final_wait : {false, true})
            for (const bool leaves : {false, true}) {
                battles.emplace_back(
                    std::string(lost ? "guest" : "host") + (leaves ? " leaves" : " is lost") +
                        (final_wait ? " in the final wait" : " during loading"),
                    std::async(
                        std::launch::async, notice_lost_loader, lost, final_wait, leaves, ip_base
                    )
                );
                ip_base += 2;
            }
    for (const int lost : {0, 1, 2})
        for (const bool final_wait : {false, true})
            for (const bool leaves : {false, true}) {
                constexpr std::array<const char*, 3> who{"host", "first guest", "second guest"};
                battles.emplace_back(
                    "3 players, " + std::string(who[lost]) + (leaves ? " leaves" : " is lost") +
                        (final_wait ? " in the final wait" : " during loading"),
                    std::async(
                        std::launch::async, play_on_without, lost, final_wait, leaves, ip_base
                    )
                );
                ip_base += 3;
            }
    battles.emplace_back(
        "3 players, a slow monarch", std::async(std::launch::async, wait_for_a_monarch, ip_base)
    );
    ip_base += 3;
    battles.emplace_back(
        "2 players, a session beside it",
        std::async(std::launch::async, serve_while_waiting, ip_base)
    );
    ip_base += 2;
    battles.emplace_back(
        "3 players, names before the last start",
        std::async(std::launch::async, names_before_the_last_start, ip_base)
    );
    for (auto& [name, battle] : battles) {
        const auto problem = battle.get();
        std::printf("loading, %s: %s\n", name.c_str(), problem.empty() ? "ok" : problem.c_str());
        OA_CHECK(problem.empty());
    }
}

/// A machine whose last loading records are held up on the stream already gets the other
/// player's datagrams of play. They wait, in order, until this machine's match begins.
void test_play_that_overtakes_the_loading(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Overtake", 107));
    if (nodes.size() != 2)
        return;
    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    auto& host = *nodes[0]->room;
    auto& game = app::LoadProbe::game(host);
    take_updates(game, *svc[0]);
    app::LoadProbe::reach(host, app::LanStage::loaded);
    auto& out = app::LoadProbe::delivery(*nodes[1]->room);
    const auto owner = nodes[1]->room->game().players[0].directplay_id;
    uint32_t now = 60;
    for (uint8_t step = 1; step <= 3; ++step) {
        // The game speed leads the frame, before the update of the same tick. The unit
        // modulus is 100, and an update without a change in it is due every 100 ticks.
        const std::array<uint8_t, 3> speed{0x18, 0x01, static_cast<uint8_t>(10 + step)};
        std::array<uint8_t, 10> update{0x2c, 0x0a, 0, 0, 0, 0, 0, 0xff, 0xff, 0};
        bytes::store_le32(update.data() + 3, step * 100u);
        OA_CHECK(records::net_broadcast_record(out, owner, speed) != 0);
        OA_CHECK(records::net_broadcast_record(out, owner, update) != 0);
        OA_CHECK(nodes[1]->room->flush(now += 30, true));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    for (int pass = 0; pass < 10; ++pass)
        OA_CHECK(app::LoadProbe::dispatch(host));
    OA_CHECK(game.players[1].body_tick == 0 && svc[0]->speeds.empty());
    app::LoadProbe::reach(host, app::LanStage::placed);
    // The opening fixed step has no previous tick to receive, even with play already queued.
    game.sim_tick = 1;
    OA_CHECK(svc[0]->dispatch(app::LanPace::locked));
    OA_CHECK(game.players[1].body_tick == 0 && svc[0]->speeds.empty());
    OA_CHECK(svc[0]->dispatch());
    OA_CHECK(svc[0]->speeds == (std::vector<uint8_t>{11, 12, 13}));
    OA_CHECK(game.players[1].body_tick == 300);
}

/// The tick each record of the ring falls due at after a recorded call, in the ring's order.
/// @param first the ring slot the call wrote first
std::vector<int32_t> recorded_ticks(const PacedUpdatesCase& row, uint32_t first) {
    std::vector<int32_t> ticks;
    for (const auto& change :
         std::span(paced_updates_changes).subspan(row.first_change, row.change_count))
        if (change.buffer == paced_updates_ring && change.offset >= 12 * (first + 1) &&
            change.offset % 12 == 0)
            ticks.push_back(change.value);
    return ticks;
}

/// Real 2-room loopback: the updates of one datagram reach the match in the ticks of the display
/// clock that the original gives them, and the next datagram brings those still waiting at once.
/// @param row a datagram of six updates and the ticks of its records
/// @param next the same ring when another datagram comes in, or null to let the clock run on
void test_a_datagram_is_spread_over_ticks(
    const PacedUpdatesCase& row,
    const PacedUpdatesCase* next,
    int ip_base,
    const oa::AssetStore* artwork,
    const languages::TranslationTable* labels
) {
    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Spread", ip_base));
    if (nodes.size() != 2)
        return;
    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    auto& host = *svc[0];
    auto& game = app::LoadProbe::game(*nodes[0]->room);
    take_updates(game, host);
    auto& out = app::LoadProbe::delivery(*nodes[1]->room);
    const auto owner = nodes[1]->room->game().players[0].directplay_id;
    uint32_t now = 60;
    const auto send = [&] { OA_CHECK(nodes[1]->room->flush(now += 30, true)); };
    const auto set_tick = [&](int32_t tick) { host.clock.seconds = (tick + 0.5) / 30.0; };
    const auto dispatch_until = [&](auto done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!done() && std::chrono::steady_clock::now() < deadline)
            OA_CHECK(host.dispatch());
        OA_CHECK(done());
    };
    const auto set_speed = [&](uint8_t value) {
        const std::array<uint8_t, 3> speed{0x18, 0x01, value};
        OA_CHECK(records::net_broadcast_record(out, owner, speed) != 0);
        send();
    };
    const auto frames = [&] {
        const auto text = nodes[0]->log.str();
        std::size_t count = 0;
        for (auto at = text.find("Kingdoms received frame"); at != std::string::npos;
             at = text.find("Kingdoms received frame", at + 1))
            ++count;
        return count;
    };

    nodes[0]->room->show_frames();
    // Take in what the room still sent, then one datagram at the tick of the previous one.
    send();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    OA_CHECK(host.dispatch());
    set_tick(row.queue_previous);
    set_speed(11);
    dispatch_until([&] { return host.speeds.size() == 1; });

    set_tick(row.tick);
    const auto before = frames();
    constexpr std::size_t update_bytes = 10;
    const auto updates = std::span(row.frame_data).subspan(oa::netgame::frame_header_bytes);
    for (std::size_t at = 0; at < updates.size(); at += update_bytes)
        OA_CHECK(records::net_broadcast_record(out, owner, updates.subspan(at, update_bytes)) != 0);
    send();
    dispatch_until([&] { return game.players[1].body_tick != 0; });
    OA_CHECK(frames() == before + 1);

    const auto due = recorded_ticks(row, 0);
    OA_CHECK(due.size() == 6);
    // The updates carry the owner's ticks 100, 200 and so on.
    const auto applied_by = [&](int32_t tick) {
        return 100u * static_cast<uint32_t>(std::ranges::count_if(due, [&](int32_t at) {
                   return at <= tick;
               }));
    };
    const auto last = next ? next->tick : row.tick + 7;
    for (auto tick = row.tick; tick <= last; ++tick) {
        set_tick(tick);
        OA_CHECK(host.dispatch());
        OA_CHECK(game.players[1].body_tick == applied_by(tick));
    }
    if (!next)
        return;
    const auto brought = recorded_ticks(*next, 6);
    OA_CHECK(brought == std::vector<int32_t>(next->ring_used, next->tick));
    OA_CHECK(game.players[1].body_tick == 100 * next->ring_read);
    set_speed(12);
    dispatch_until([&] { return host.speeds.size() == 2; });
    OA_CHECK(game.players[1].body_tick == 600);
}

/// A room and its battle neither print nor keep the messages they carry, so nothing grows with
/// the battle. Only a check that asks for the frames sees them.
void test_messages_are_not_printed(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Quiet", 145));
    if (nodes.size() != 2)
        return;
    for (const auto& node : nodes)
        for (const char* shown : {"frame", "received"})
            OA_CHECK(node->log.str().find(shown) == std::string::npos);

    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    const std::array printed{nodes[0]->log.str(), nodes[1]->log.str()};
    constexpr std::size_t messages = 100;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    for (std::size_t message = 1; message <= messages; ++message) {
        const std::array<uint8_t, 3> speed{0x18, 0x01, static_cast<uint8_t>(10 + message % 10)};
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            auto& room = *nodes[i]->room;
            svc[i]->clock.seconds = static_cast<double>(message);
            const auto own = room.game().players[0].directplay_id;
            OA_CHECK(
                records::net_broadcast_record(app::LoadProbe::delivery(room), own, speed) != 0
            );
            OA_CHECK(room.flush(static_cast<uint32_t>(30 * message), true));
        }
        const auto taken = [&](const auto& one) { return one->speeds.size() == message; };
        while (!std::ranges::all_of(svc, taken) && std::chrono::steady_clock::now() < deadline)
            for (auto& one : svc)
                OA_CHECK(one->dispatch());
        OA_CHECK(std::ranges::all_of(svc, taken));
    }
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        OA_CHECK(nodes[i]->log.str() == printed[i]);
        OA_CHECK(app::LoadProbe::kept_records(*nodes[i]->room).empty());
    }
}

/// On fixed steps a step applies all of the datagram it takes, wherever the display clock stands,
/// so a hit sent behind the update of a tick lands in the same step on a fast and a slow machine.
void test_fixed_steps_apply_a_whole_datagram(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Whole", 147));
    if (nodes.size() != 2)
        return;
    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    auto& host = *svc[0];
    auto& game = app::LoadProbe::game(*nodes[0]->room);
    take_updates(game, host);
    game.players[1].units_built = 1;
    auto& out = app::LoadProbe::delivery(*nodes[1]->room);
    const auto owner = nodes[1]->room->game().players[0].directplay_id;
    // The display clock stands still between two steps, or moves on by one tick or by many.
    uint8_t step = 0;
    for (const double seconds : {10.0, 10.0, 10.0 + 1.0 / 30.0, 12.0, 12.0}) {
        ++step;
        host.clock.seconds = seconds;
        const uint32_t tick = 100u * step;
        game.players[0].body_tick = tick;
        const auto send_speed = [&](int value) {
            const std::array<uint8_t, 3> record{0x18, 0x01, static_cast<uint8_t>(value)};
            OA_CHECK(records::net_broadcast_record(out, owner, record) != 0);
        };
        send_speed(2 * step - 1);
        send_empty_update(out, owner, tick);
        send_speed(2 * step);
        OA_CHECK(nodes[1]->room->flush(60u + 30u * step, true));
        OA_CHECK(host.dispatch(app::LanPace::locked));
        OA_CHECK(game.players[1].body_tick == tick);
        OA_CHECK(host.speeds.size() == std::size_t{2} * step);
    }
}

/// Two headless matches on fixed steps keep together: one waits for the other's update of the
/// tick just played while that player still has units or has yet to get its first, and not at all
/// otherwise.
void test_fixed_steps_wait_for_the_owner(
    std::vector<std::unique_ptr<LoopbackNode>>& nodes,
    std::vector<std::unique_ptr<RoomServices>>& svc
) {
    using Clock = std::chrono::steady_clock;
    constexpr auto delay = std::chrono::milliseconds(300);
    auto& game = app::LoadProbe::game(*nodes[0]->room);
    const auto later = [&](auto send) {
        return std::thread([&nodes, send, delay] {
            std::this_thread::sleep_for(delay);
            send(app::LoadProbe::delivery(*nodes[1]->room));
            (void)nodes[1]->room->flush(60, true);
        });
    };
    const auto timed = [&] {
        const auto began = Clock::now();
        OA_CHECK(svc[0]->dispatch(app::LanPace::locked));
        return Clock::now() - began;
    };

    // A map's script gives a player its units in that player's first tick or later. Until then
    // it has none here, and it is waited for all the same: before its first update and after.
    const auto owner = nodes[1]->room->game().players[0].directplay_id;
    take_updates(game, *svc[0]);
    svc[0]->units[2].flags = 0;
    game.players[0].body_tick = 100;
    game.players[1].units_built = 0;
    const auto update_of_100 = [owner](records::RecordSession& out) {
        const std::array<uint8_t, 10> update{0x2c, 0x0a, 0, 100, 0, 0, 0, 0xff, 0xff, 0};
        (void)records::net_broadcast_record(out, owner, update);
    };
    for (const uint32_t heard : {0u, 99u}) {
        game.players[1].body_tick = heard;
        auto owner_sends = later(update_of_100);
        const auto taken = timed();
        owner_sends.join();
        OA_CHECK(taken >= delay && taken < std::chrono::seconds(5));
        OA_CHECK(game.players[1].body_tick == 100);
    }

    // A player who only watches never sends an update.
    auto& role = app::LoadProbe::info(*nodes[0]->room, 1).flags_hi;
    const auto playing = role;
    role |= OA_KINGDOMS_INFO_HI_OPEN;
    game.players[1].body_tick = 0;
    OA_CHECK(timed() < delay);
    role = playing;

    // A player who had units and has none left was beaten: there is nothing to wait for.
    game.players[1].units_built = 1;
    game.players[1].body_tick = 99;
    OA_CHECK(timed() < delay);

    // The owner's update of tick 100, with no change in it, ends the wait.
    svc[0]->units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
    auto other = later(update_of_100);
    auto waited = timed();
    other.join();
    OA_CHECK(waited >= delay && waited < std::chrono::seconds(5));
    OA_CHECK(game.players[1].body_tick == 100);

    // A machine that stands still for some seconds sends its update late, and the step waits
    // for it. The clock of the step's wait is moved by hand.
    std::atomic<uint32_t> now_ms{};
    app::LoadProbe::hold_clock(*nodes[0]->room, now_ms);
    game.players[0].body_tick = 200;
    other = later([&now_ms, owner](records::RecordSession& out) {
        now_ms += 5000;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        send_empty_update(out, owner, 200);
    });
    waited = timed();
    other.join();
    OA_CHECK(waited >= delay && waited < std::chrono::seconds(5));
    OA_CHECK(game.players[1].body_tick == 200);

    // An update lost on the wire never comes: that player's next one ends the wait.
    game.players[0].body_tick = 299;
    other = later([owner](records::RecordSession& out) { send_empty_update(out, owner, 300); });
    waited = timed();
    other.join();
    OA_CHECK(waited >= delay && waited < std::chrono::seconds(5));
    OA_CHECK(game.players[1].body_tick == 300);

    // When none comes, both machines may have lost one. The step plays on after ten seconds.
    game.players[0].body_tick = 301;
    other = std::thread([&now_ms, delay] {
        std::this_thread::sleep_for(delay);
        now_ms += 10000;
    });
    waited = timed();
    other.join();
    OA_CHECK(waited >= delay && waited < std::chrono::seconds(5));
    OA_CHECK(game.players[1].body_tick == 300);
    app::LoadProbe::release_clock(*nodes[0]->room);

    // A pause from the other machine ends the wait too.
    other = later([](records::RecordSession& out) { records::net_broadcast_pause_toggle(out); });
    waited = timed();
    other.join();
    OA_CHECK(waited >= delay && waited < std::chrono::seconds(5));
    OA_CHECK((game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0);

    // Level with the other machine, the match still takes in what has arrived.
    game.players[1].body_tick = 301;
    game.pause_bit = 0;
    game.players[1].clock_sample = 0xffff;
    records::net_broadcast_pause_toggle(app::LoadProbe::delivery(*nodes[1]->room));
    OA_CHECK(nodes[1]->room->flush(90, true));
    std::this_thread::sleep_for(delay);
    (void)timed();
    OA_CHECK(game.players[1].clock_sample != 0xffff);

    // A silent player is counted down here too, dropped, and leaves the session afterwards.
    svc[0]->clock.seconds = 100.0;
    game.players[1].clock_sample = 3000 - 31 * 30;
    OA_CHECK(timed() < delay);
    OA_CHECK(nodes[0]->room->reject_dialog_open());
    game.players[1].clock_sample = 3000 - 50 * 30;
    OA_CHECK(svc[0]->dispatch());
    OA_CHECK(game.players[1].occupied == 0);
    const auto left = [&] {
        return nodes[0]->log.str().find("The other Kingdoms player left the game.") !=
               std::string::npos;
    };
    OA_CHECK(!left());
    svc[1].reset();
    nodes[1]->room.reset();
    // A fixed step has nobody left to wait for or hear.
    std::this_thread::sleep_for(delay);
    for (int step = 0; step < 50; ++step)
        OA_CHECK(svc[0]->dispatch(app::LanPace::locked));
    OA_CHECK(!left());
    const auto deadline = Clock::now() + std::chrono::seconds(10);
    bool heard = true;
    while (heard && Clock::now() < deadline && !left())
        heard = svc[0]->dispatch();
    OA_CHECK(heard && left());

    // Once they have gone, nothing more is put on the wire.
    const auto sent = [&] {
        const auto text = nodes[0]->log.str();
        std::size_t count = 0;
        for (auto at = text.find("Kingdoms sent frame"); at != std::string::npos;
             at = text.find("Kingdoms sent frame", at + 1))
            ++count;
        return count;
    };
    const auto before = sent();
    OA_CHECK(before > 0);
    records::net_broadcast_pause_toggle(app::LoadProbe::delivery(*nodes[0]->room));
    OA_CHECK(nodes[0]->room->flush(120, true));
    OA_CHECK(sent() == before);
}

constexpr std::array<const char*, 8> room_names{
    "Ada", "Bea", "Cy", "Dee", "Eve", "Flo", "Gus", "Hal"
};

/// Only Bea missed the host's last update. When she drops Ada, the others
/// must hear about it even though their own grace period has one tick left.
void test_fixed_host_handover(
    std::size_t count,
    int ip_base,
    const oa::AssetStore* artwork,
    const languages::TranslationTable* labels
) {
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, std::span(room_names).first(count), "Handover", ip_base));
    if (nodes.size() != count)
        return;
    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    uint32_t heir = 0;
    for (std::size_t i = 1; i < count; ++i) {
        auto& room = *nodes[i]->room;
        auto& game = app::LoadProbe::game(room);
        heir = std::max(heir, game.players[0].directplay_id);
        const auto host = seat_named(room, room_names[0]);
        OA_CHECK(host < count);
        if (host >= count)
            return;
        game.sim_tick = 130;
        game.players[host].body_tick = i == 1 ? 100 : 101;
        svc[i]->place_unit(host, 1);
    }
    svc[0].reset();
    nodes[0]->room.reset();
    constexpr auto pace = app::LanPace::locked;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    for (std::size_t i = 1; i < count; ++i) {
        auto& node = *nodes[i];
        while (node.log.str().find("Ada left the game.") == std::string::npos &&
               std::chrono::steady_clock::now() < deadline)
            OA_CHECK(svc[i]->dispatch(pace));
        OA_CHECK(node.room->game().player_count == count);
        app::LoadProbe::game(*node.room).sim_tick = 131;
    }
    OA_CHECK(svc[1]->dispatch(pace));
    OA_CHECK(nodes[1]->room->flush(131, true));
    for (std::size_t i = 1; i < count; ++i) {
        auto& room = *nodes[i]->room;
        while (room.game().player_count == count && std::chrono::steady_clock::now() < deadline)
            OA_CHECK(svc[i]->dispatch(pace));
        OA_CHECK(room.game().player_count == count - 1);
        OA_CHECK(room.host_id() == static_cast<int32_t>(heir));
        OA_CHECK(svc[i]->removed_slots == std::vector<uint16_t>{1});
    }
}

/// On fixed steps a player who leaves level with this machine has played every tick, and its
/// units stay. One who leaves and falls behind was beaten: its units go, as in a live match,
/// so the last player standing wins whoever hosted and whoever left first.
/// @param leaving the rooms that close, in order; the first room of all is the host's
/// @param ip_base the first of the rooms' addresses
void test_fixed_steps_drop_the_beaten(
    std::span<const std::size_t> leaving,
    int ip_base,
    const oa::AssetStore* artwork,
    const languages::TranslationTable* labels
) {
    const auto& names = room_names;
    const auto count = leaving.size() + 1;
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    const auto title = "Beaten" + std::to_string(ip_base);
    OA_CHECK(settle_loopback_rooms(nodes, std::span(names).first(count), title.c_str(), ip_base));
    if (nodes.size() != count)
        return;
    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    std::size_t winner = 0;
    while (std::ranges::find(leaving, winner) != leaving.end())
        ++winner;
    auto& own = *svc[winner];
    auto& game = app::LoadProbe::game(*nodes[winner]->room);
    constexpr uint32_t last_heard = 100;
    game.sim_tick = last_heard;
    std::vector<uint16_t> slots;
    for (uint8_t seat = 0; seat < count; ++seat) {
        game.players[seat].body_tick = last_heard;
        if (seat != 0) {
            slots.push_back(static_cast<uint16_t>(seat + 1u));
            own.place_unit(seat, slots.back());
        }
    }

    const auto left = [&] {
        const auto text = nodes[winner]->log.str();
        std::size_t found = 0;
        for (auto at = text.find(" left the game."); at != std::string::npos;
             at = text.find(" left the game.", at + 1))
            ++found;
        return found;
    };
    for (std::size_t gone = 0; gone < leaving.size(); ++gone) {
        svc[leaving[gone]].reset();
        nodes[leaving[gone]]->room.reset();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (left() == gone && std::chrono::steady_clock::now() < deadline)
            OA_CHECK(own.dispatch(app::LanPace::locked));
        OA_CHECK(left() == gone + 1);
    }

    // Updates of the last second may have been lost on their way.
    game.sim_tick = last_heard + 30;
    OA_CHECK(own.dispatch(app::LanPace::locked));
    OA_CHECK(own.removed_slots.empty() && game.player_count == count);

    game.sim_tick = last_heard + 31;
    OA_CHECK(own.dispatch(app::LanPace::locked));
    OA_CHECK(own.removed_slots == slots);
    OA_CHECK(game.player_count == 1);
    for (uint8_t seat = 1; seat < count; ++seat)
        OA_CHECK(game.players[seat].occupied == 0);
    OA_CHECK(own.dispatch(app::LanPace::locked) && own.removed_slots == slots);
}

/// Players in the battle room measure the way to each other before any match.
void test_loopback_room_pings() {
    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "RoomPings2", 113));
    if (nodes.size() != 2)
        return;
    // No round trip takes less than no time, so a changed value is a measured one.
    constexpr int32_t unmeasured = -1;
    const auto other = [&](std::size_t node) -> KingdomsPlayer& {
        auto& room = *nodes[node]->room;
        return app::LoadProbe::game(room).players[seat_named(room, names[1 - node])];
    };
    other(0).clock_delta = other(1).clock_delta = unmeasured;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline &&
           (other(0).clock_delta == unmeasured || other(1).clock_delta == unmeasured))
        for (auto& node : nodes)
            OA_CHECK(node->room->poll(true).empty());
    OA_CHECK(other(0).clock_delta >= 0 && other(1).clock_delta >= 0);
}

/// Real 2-room loopback: changes to map features, damage to them and a unit given to a player
/// of the other machine all reach the other machine's battle.
void test_loopback_map_changes_over_wire(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "MapChanges2", 104));
    if (nodes.size() != 2)
        return;
    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    const auto guest_id = nodes[1]->room->game().players[0].directplay_id;
    const auto host_id = nodes[0]->room->game().players[0].directplay_id;

    struct Seen {
        std::vector<std::array<int32_t, 5>> changes{};
        std::vector<uint8_t> given{};
        uint16_t slot{};
        uint8_t receiver{};
    };

    static Seen seen;
    seen = {};
    auto& calls = svc[0]->events.hooks;
    calls.tile = [](void*, uint16_t x, uint16_t z, int32_t reclaim) {
        seen.changes.push_back({1, x, z, reclaim, 0});
    };
    calls.remove_tile = [](void*, uint16_t x, uint16_t z, int32_t received) {
        seen.changes.push_back({2, x, z, received, 0});
    };
    calls.damage =
        [](void*, const map::MapPlot* plot, uint16_t x, uint16_t z, uint16_t amount, uint8_t fire) {
            OA_CHECK(plot != nullptr);
            seen.changes.push_back({3, x, z, amount, fire});
        };
    calls.convert =
        [](void*, KingdomsUnit& unit, KingdomsPlayer& receiver, std::span<const uint8_t> bytes) {
            seen.slot = unit.slot_index;
            seen.receiver = receiver.index;
            seen.given.assign(bytes.begin(), bytes.end());
        };
    svc[0]->place_unit(1, 2);

    // The guest's own battle sends the changes through the calls its match uses.
    auto& out = app::LoadProbe::delivery(*nodes[1]->room);
    svc[1]->events.hooks.context = &out;
    svc[1]->events.hooks.broadcast =
        [](void* owner, uint32_t from, std::span<const uint8_t> bytes, records::Delivery) {
            return records::net_broadcast_record(
                *static_cast<records::RecordSession*>(owner), from, bytes
            );
        };
    OA_CHECK(records::net_send_feature_event(svc[1]->events, guest_id, {1, 1, 0}) != 0);
    OA_CHECK(records::net_send_feature_event(svc[1]->events, guest_id, {2, 0, 1}) != 0);
    OA_CHECK(records::net_send_feature_event(svc[1]->events, guest_id, {3, 1, 1}) != 0);
    constexpr std::array<uint8_t, 8> damage{0x0d, 1, 0, 1, 0, 0x2c, 0x01, 1};
    OA_CHECK(out.hooks.directed(out.hooks.context, guest_id, host_id, damage) != 0);
    records::wire::ConvertMessage given{};
    given.type = 0x13;
    bytes::store_le16(given.unit, 2);
    bytes::store_le32(given.new_owner, host_id);
    bytes::store_le32(given.health, 55);
    const auto gift = std::bit_cast<std::array<uint8_t, sizeof given>>(given);
    OA_CHECK(records::net_broadcast_record(out, guest_id, gift) != 0);
    OA_CHECK(nodes[1]->room->flush(30, true));

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    bool running = true;
    while (running && std::chrono::steady_clock::now() < deadline && seen.given.empty())
        running = svc[0]->dispatch();
    OA_CHECK(running);
    const std::vector<std::array<int32_t, 5>> expected{
        {1, 1, 0, 0, 0}, {2, 0, 1, 1, 0}, {1, 1, 1, 1, 0}, {3, 1, 1, 300, 1}
    };
    OA_CHECK(seen.changes == expected);
    OA_CHECK(seen.slot == 2 && seen.receiver == 0);
    OA_CHECK(std::ranges::equal(seen.given, gift));
}

/// Real 2-room loopback: a 0x23 integrity record sent over the wire posts 12 notices on channel 8.
void test_loopback_integrity_record_over_wire(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    constexpr std::array<const char*, 2> names{"Host", "Join"};
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Integrity2", 100, true));
    if (nodes.size() != 2)
        return;

    std::vector<std::unique_ptr<RoomServices>> svc;
    enter_live_play(nodes, svc, artwork, labels);
    const uint32_t guest_id = nodes[1]->room->game().players[0].directplay_id;

    std::array<uint8_t, 17> rec{};
    rec[0] = 0x23;
    bytes::store_le32(rec.data() + 1, guest_id);
    for (std::size_t i = 5; i < rec.size(); ++i)
        rec[i] = static_cast<uint8_t>(i * 17u);

    OA_CHECK(
        records::net_broadcast_record(app::LoadProbe::delivery(*nodes[1]->room), guest_id, rec) != 0
    );
    OA_CHECK(nodes[1]->room->flush(30, true));

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline && svc[0]->chats.size() < 12)
        OA_CHECK(svc[0]->dispatch());

    OA_CHECK(svc[0]->chats.size() == 12);
    for (const auto& entry : svc[0]->chats) {
        OA_CHECK(entry.text == "Join has modified his executable.  Game integrity breached.");
        OA_CHECK(entry.channel == 8);
        OA_CHECK(entry.seat == 1);
    }
    std::puts("loopback 2-room 0x23 integrity record: 12 notices posted on channel 8");
    test_fixed_steps_wait_for_the_owner(nodes, svc);
}

/// One machine of a live battle, loaded from the installed game.
struct LiveSide {
    oa::AssetStore store;
    app::BattleKeyboard keyboard{};
    std::optional<surface::Frame> frame{};
    app::GroundPicture ground{};
    std::shared_ptr<app::LiveBattle> battle{};
    std::optional<bool> victory{};
    std::vector<std::string> messages{};
    std::string report{};
    std::string problem{};
    bool completed{};

    explicit LiveSide(const std::filesystem::path& game_dir) : store(game_dir) {
        (void)store.discover(oa::kingdoms_discovery_plan());
    }

    void load(app::LanRoom& room, const oa::kingdoms::platform::Options& options = {}) {
        battle = app::begin_battle(options);
        ground.viewport = {640, 480};
        std::vector<uint16_t> bar;
        ground.present_loading = [&](const auto& loading) {
            OA_CHECK(loading.width() == 640 && loading.height() == 480);
            bar.push_back(loading.pixels()[448 * loading.stride() + 605]);
        };
        problem = app::check_terrain(
            keyboard,
            store,
            room.host_info().map_name,
            false,
            0,
            frame,
            report,
            completed,
            7,
            {},
            nullptr,
            false,
            &ground,
            battle.get(),
            nullptr,
            &room
        );
        ground.present_loading = {};
        OA_CHECK(bar.size() > 1 && bar.front() != bar.back());
        if (problem.empty() && !frame)
            frame.emplace(640, 480);
    }

    /// Plays in real time until `done`, for `seconds` at most.
    template <class Done>
    bool play(double seconds, Done done) {
        const auto limit =
            std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (problem.empty() && std::chrono::steady_clock::now() < limit) {
            problem = app::step_battle(*battle, victory, store, *frame, false, messages);
            if (done())
                return problem.empty();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    }

    /// Full-strength white pixels where the original draws the slowing-down line, (6,418) to
    /// (174,429) of a 640x480 screen.
    int white_line_pixels() const {
        int count = 0;
        for (int32_t y = 418; y < 430; ++y)
            for (int32_t x = 6; x < 175; ++x)
                count += (frame->pixels()[y * frame->stride() + x] & 0x7fff) == 0x7fff;
        return count;
    }
};

/// The names of the two players. The program in the capture of the original slowed down for a
/// player called Host, so the guest has that name here.
constexpr const char* live_names[] = {"Join", "Host"};

/// Opens one room of the live battle.
bool open_live_room(LoopbackNode& node, const std::string& own, const std::string& host) {
    const bool hosting = host.empty();
    node.address = own;
    node.room = std::make_unique<app::LanRoom>(hosting, node.log, quiet);
    return node.room->name(live_names[hosting ? 0 : 1], "Live2") && node.room->addresses(own, host);
}

/// The length of the match on fixed steps, in ticks.
constexpr uint32_t fixed_ticks = 40;

/// A room's log that holds its machine still once the match has loaded, before it enters the
/// battle, as a busy machine can be.
struct HeldAfterLoading : std::stringbuf {
    std::streamsize xsputn(const char* text, std::streamsize size) override {
        if (std::string_view(text, static_cast<std::size_t>(size)) == "Kingdoms loaded")
            std::this_thread::sleep_for(std::chrono::seconds(2));
        return std::stringbuf::xsputn(text, size);
    }
};

/// The guest's program: joins, loads and plays until its host's program stops it.
/// @param fixed play `fixed_ticks` fixed steps, each later than the host's, then wait
/// @param late enter the battle two seconds after the host
/// @return the exit status, which is only reached after a failure
int play_live_guest(const char* own, const char* host, bool fixed, bool late = false) {
    HeldAfterLoading held{};
    LoopbackNode node{};
    if (late)
        static_cast<std::ios&>(node.log).rdbuf(&held);
    LiveSide side(oa::test::kingdoms_game_directory());
    if (!open_live_room(node, own, host))
        return 1;
    settle_room(node, false, 2, [&] { return node.room->stage() >= app::LanStage::starting; });
    if (!node.failed) {
        side.load(*node.room);
        if (fixed) {
            const auto& game = node.room->game();
            while (side.problem.empty() && game.sim_tick < fixed_ticks) {
                std::this_thread::sleep_for(std::chrono::milliseconds(30));
                side.problem = app::step_battle(
                    *side.battle, side.victory, side.store, *side.frame, true, side.messages
                );
            }
            if (side.problem.empty())
                (void)::pause();
        } else {
            (void)side.play(60, [] { return false; });
        }
    }
    std::fprintf(
        stderr,
        "live guest: '%s' '%s'\n%s\n",
        node.error.c_str(),
        side.problem.c_str(),
        side.report.c_str()
    );
    return 1;
}

/// The guest's program, started beside this one, as a player's own machine runs it.
struct GuestProgram {
    pid_t pid{};

    GuestProgram(
        const char* mode,
        const std::string& own,
        const std::string& host,
        const std::string& result = {}
    ) {
        pid = ::fork();
        if (pid == 0) {
            ::execl(
                "/proc/self/exe",
                "lan_control_test",
                mode,
                own.c_str(),
                host.c_str(),
                result.empty() ? nullptr : result.c_str(),
                static_cast<char*>(nullptr)
            );
            ::_exit(127);
        }
    }

    GuestProgram(const GuestProgram&) = delete;
    GuestProgram& operator=(const GuestProgram&) = delete;

    ~GuestProgram() {
        if (pid > 0) {
            (void)::kill(pid, SIGKILL);
            (void)::waitpid(pid, nullptr, 0);
        }
    }
};

/// A live battle between two programs. The guest's is stopped, and the host's battle slows,
/// names the guest, offers to reject it, and plays on once the match is decided.
void test_live_battle_with_a_silent_guest() {
    const auto game_dir =
        oa::test::require_kingdoms_game_directory("a live battle with a silent guest");
    const auto host_address = loopback_address(103);
    LoopbackNode node{};
    OA_CHECK(open_live_room(node, host_address, ""));
    auto& host_room = *node.room;
    host_room.show_frames();

    // The player's options reach the rules of the match, within 30 to 150 seconds.
    oa::kingdoms::platform::Options options{};
    host_room.read_drop_rule(options);
    OA_CHECK(host_room.settings().multi_timeout_secs == 60);
    OA_CHECK(host_room.settings().can_drop_player == 1);
    options.set_dword("GameOptions", "MultiTimeOutSecs", 151);
    options.set_flag("GameOptions", "CanDropPlayer", false);
    host_room.read_drop_rule(options);
    OA_CHECK(host_room.settings().multi_timeout_secs == 150);
    OA_CHECK(host_room.settings().can_drop_player == 0);
    options.set_dword("GameOptions", "MultiTimeOutSecs", 29);
    options.set_flag("GameOptions", "CanDropPlayer", true);
    host_room.read_drop_rule(options);
    OA_CHECK(host_room.settings().multi_timeout_secs == 30);
    OA_CHECK(host_room.settings().can_drop_player == 1);

    const GuestProgram guest("--live-guest", loopback_address(104), host_address);
    OA_CHECK(guest.pid > 0);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    settle_room(node, true, 2, [&] {
        return node.settled || std::chrono::steady_clock::now() > deadline;
    });
    OA_CHECK(node.settled && host_room.start_host());
    if (!node.settled) {
        std::fprintf(stderr, "live host: '%s'\n%s\n", node.error.c_str(), node.log.str().c_str());
        return;
    }
    LiveSide host(game_dir);
    auto& game = app::LoadProbe::game(host_room);
    host.load(host_room);
    const bool played =
        host.problem.empty() && host.play(20, [&] { return game.players[1].body_tick >= 15; });
    OA_CHECK(played);
    if (!played) {
        std::fprintf(stderr, "live host: '%s'\n%s\n", host.problem.c_str(), host.report.c_str());
        return;
    }
    OA_CHECK(::kill(guest.pid, SIGSTOP) == 0);

    // The loaded match can ask for files over the wire.
    OA_CHECK(host_room.request_map_file("maps\\absent.kmp", game.players[0]));

    // The host's own keys still reach its battle beside the room's window.
    app::MenuEvent pause{};
    pause.kind = app::MenuEvent::Kind::key;
    pause.key = app::installed_key_for_command(*host.battle, "TogglePause");
    OA_CHECK(pause.key != 0);
    (void)app::battle_input(*host.battle, pause, host.messages);
    OA_CHECK(host.play(2, [&] { return (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0; }));
    (void)app::battle_input(*host.battle, pause, host.messages);
    OA_CHECK(host.play(2, [&] { return (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) == 0; }));
    OA_CHECK(host.white_line_pixels() == 0);

    // Diplomacy dims the battle behind it once, and so does a line being typed.
    const auto corner = [&] { return host.frame->pixels()[470 * host.frame->stride() + 300]; };
    const uint16_t bright = corner();
    const auto half = static_cast<uint16_t>((bright >> 1) & 0x3def);
    OA_CHECK((bright & 0x7fff) != 0);
    app::MenuEvent key{};
    key.kind = app::MenuEvent::Kind::key;
    const int32_t diplomacy = app::installed_key_for_command(*host.battle, "DiplomacyMenu");
    for (const int32_t open : {diplomacy, app::menu_keys::enter}) {
        OA_CHECK(!app::battle_dimmed(*host.battle));
        key.key = open;
        (void)app::battle_input(*host.battle, key, host.messages);
        OA_CHECK(app::battle_dimmed(*host.battle));
        OA_CHECK(host.play(2, [&] { return corner() == half; }));
        key.key = app::menu_keys::escape;
        (void)app::battle_input(*host.battle, key, host.messages);
        OA_CHECK(host.play(2, [&] { return corner() == bright; }));
    }

    // 450 ticks behind: the battle says whom it waits for. Only the host's tick is moved on.
    // The original's "Slowing down to wait for Host" has 596 white pixels.
    game.sim_tick += 460;
    OA_CHECK(host.play(2, [&] { return host.white_line_pixels() == 596; }));

    // 31 seconds without a word: the window opens, over a picture at half strength.
    OA_CHECK(!host_room.reject_dialog_open());
    game.players[1].clock_sample -= 31 * 30;
    OA_CHECK(host.play(2, [&] { return host_room.reject_dialog_open(); }));
    OA_CHECK(host.play(1, [&] { return host.white_line_pixels() == 0; }));
    OA_CHECK(corner() == half);
    // The frame of the original's window, from a capture: its top two rows and its left column.
    const auto shown = [&](int32_t x, int32_t y) {
        return host.frame->pixels()[y * host.frame->stride() + x] & 0x7fff;
    };
    OA_CHECK(shown(300, 111) == 0x420f);
    OA_CHECK(shown(300, 112) == 0x2949);
    OA_CHECK(shown(13, 200) == 0x4630);
    OA_CHECK(shown(14, 200) == 0x20e8);

    // The original's window lies at (13,111) of its 640x480 screen, so the door of its Reject
    // button is at (440,285) there. A press on it drops the player and tells them.
    app::MenuEvent press{};
    press.kind = app::MenuEvent::Kind::press;
    press.x = 440;
    press.y = 285;
    const auto guest_id = game.players[1].directplay_id;
    (void)app::battle_input(*host.battle, press, host.messages);
    OA_CHECK(!host_room.reject_dialog_open());
    OA_CHECK(game.players[1].occupied == 0);
    std::array<uint8_t, 4> id{};
    bytes::store_le32(id.data(), guest_id);
    std::string rejected = "19";
    for (const uint8_t byte : id) {
        constexpr const char* digits = "0123456789abcdef";
        rejected += digits[byte >> 4];
        rejected += digits[byte & 15];
    }
    OA_CHECK(node.log.str().find(rejected + "06") != std::string::npos);

    // The result is first looked at in tick 900. The match is played on under it, and is
    // announced once, until the finish deadline has gone.
    OA_CHECK(game.finish_clock < 0);
    game.sim_tick = 890;
    OA_CHECK(app::battle_cursor(*host.battle) != app::wait_cursor_sequence);
    OA_CHECK(host.play(5, [&] { return game.finish_clock >= 0; }));
    const auto decided = game.sim_tick;
    OA_CHECK(!host.victory);
    // The original's pointer is an hourglass under "Victory", in a network battle too.
    OA_CHECK(app::battle_cursor(*host.battle) == app::wait_cursor_sequence);
    OA_CHECK(host.play(10, [&] { return host.victory.has_value(); }));
    OA_CHECK(host.victory == true);
    OA_CHECK(game.sim_tick >= decided + 60);
    OA_CHECK(std::ranges::count_if(host.messages, [](const std::string& line) {
                 return line.starts_with("Network battle at tick ");
             }) == 2);

    // A match on fixed steps plays on under its result too, until the deadline has gone.
    game.link_flags = static_cast<uint16_t>(game.link_flags & ~OA_KINGDOMS_LINK_LOCAL_LOST);
    game.clock_accum = 0.0F; // fixed steps leave no part of a tick over
    host.victory.reset();
    const auto last = game.sim_tick;
    const auto step = [&] {
        host.problem = app::step_battle(
            *host.battle, host.victory, host.store, *host.frame, true, host.messages
        );
        return host.problem.empty();
    };
    OA_CHECK(step() && !host.victory && game.sim_tick == last + 1);
    if (!host.problem.empty())
        std::fprintf(stderr, "fixed step: %s\n", host.problem.c_str());
    game.link_flags = static_cast<uint16_t>(game.link_flags | OA_KINGDOMS_LINK_LOCAL_LOST);
    OA_CHECK(step() && host.victory == true && game.sim_tick == last + 1);
    std::puts("live 2-room battle: slowed, rejected the silent guest and played on to victory");
}

/// The tick after which the match of the speed checks ends, on both machines.
constexpr uint32_t speed_match_ticks = 300;

/// One player of the speed checks: a machine of the battle with the options of its game.
struct SpeedPlayer {
    LiveSide side;
    app::Runtime run{quiet};

    explicit SpeedPlayer(uint32_t saved_speed) : side(oa::test::kingdoms_game_directory()) {
        run.headless = true;
        run.store = std::make_unique<oa::AssetStore>(oa::test::kingdoms_game_directory());
        (void)run.store->discover(oa::kingdoms_discovery_plan());
        run.options.set_dword("InterfaceOptions", "GameSpeed", saved_speed);
    }

    void load(app::LanRoom& room) {
        side.load(room, run.options);
        run.battle = side.battle;
        run.showing_battle = side.problem.empty();
    }

    [[nodiscard]] app::Setup& match() { return *side.battle->state; }

    [[nodiscard]] int32_t speed() { return app::battle_speed(*side.battle); }

    /// @return the Game Speed the player's options hold
    [[nodiscard]] uint32_t saved() const {
        return run.options.dword("InterfaceOptions", "GameSpeed", 10);
    }

    bool play_to(uint32_t tick) {
        return side.play(30, [&] { return match().game.sim_tick >= tick; });
    }

    bool play_until_speed(int32_t wanted) {
        return side.play(30, [&] { return speed() == wanted; });
    }

    void open_options() { app::runtime_calls::open_installed_options(run); }

    void click(int32_t x, int32_t y) {
        for (const auto kind : {app::MenuEvent::Kind::press, app::MenuEvent::Kind::release})
            if (run.options_dialog)
                (void)app::runtime_calls::take_options_dialog(run, {kind, x, y});
    }

    /// Presses the arrow at the right end of the Game Speed slider.
    void faster() { click(415, 205); }

    /// Takes the slider pressed last one step back, by the key.
    void slower() {
        app::MenuEvent key{};
        key.kind = app::MenuEvent::Kind::key;
        key.key = app::menu_keys::left;
        (void)app::runtime_calls::take_options_dialog(run, key);
    }

    void accept() {
        click(500, 374);
        OA_CHECK(!run.options_dialog);
    }

    /// Plays on to the last tick. The unit that was moved has long arrived by then.
    /// @return the units the match ended with, without the tick, which may differ by a frame's
    std::string finish() {
        OA_CHECK(play_to(speed_match_ticks));
        const auto units = app::match_calls::unit_digest(match());
        return units.substr(0, units.find(" at tick"));
    }
};

/// The guest of the speed checks. It changes the speed by the key once the host has, and
/// writes what it played into the file named after its address.
int play_speed_guest(const char* own, const char* host, const char* result) {
    LoopbackNode node{};
    SpeedPlayer guest(5);
    if (!open_live_room(node, own, host))
        return 1;
    settle_room(node, false, 2, [&] { return node.room->stage() >= app::LanStage::starting; });
    if (node.failed)
        return 1;
    guest.load(*node.room);
    if (!guest.side.problem.empty())
        return 1;
    const int32_t first = guest.speed();
    const bool heard = guest.play_until_speed(11);
    // The host has the options open again by then.
    (void)guest.play_to(guest.match().game.sim_tick + 60);
    app::MenuEvent key{};
    key.kind = app::MenuEvent::Kind::key;
    key.key = app::installed_key_for_command(*guest.side.battle, "IncreaseSpeed");
    (void)app::battle_input(*guest.side.battle, key, guest.side.messages);
    (void)guest.play_until_speed(12);
    const auto units = guest.finish();
    const int32_t last = guest.speed();
    const std::filesystem::path file(result);
    {
        std::ofstream out(file.string() + ".part");
        out << first << ' ' << heard << ' ' << last << ' ' << guest.match().speed.live << '\n'
            << units << '\n'
            << guest.side.problem << '\n';
    }
    std::filesystem::rename(file.string() + ".part", file);
    (void)::pause();
    return 1;
}

/// Two players whose options hold 15 and 5 play a battle. It starts at 10 for both. OK in
/// the options changes the speed for both, as the keys do, and sends nothing when the player
/// left the slider alone. Both end with the same units.
void test_speed_of_a_network_battle() {
    (void)oa::test::require_kingdoms_game_directory("the speed of a network battle");
    const auto folder = oa::test::make_scratch_directory("lan-speed");
    const auto result = folder / "guest";
    const auto host_address = loopback_address(130);
    LoopbackNode node{};
    OA_CHECK(open_live_room(node, host_address, ""));
    auto& room = *node.room;
    room.show_frames();
    const GuestProgram guest("--speed-guest", loopback_address(131), host_address, result.string());
    OA_CHECK(guest.pid > 0);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    settle_room(node, true, 2, [&] {
        return node.settled || std::chrono::steady_clock::now() > deadline;
    });
    OA_CHECK(node.settled && room.start_host());
    if (!node.settled)
        return;
    SpeedPlayer host(15);
    host.load(room);
    OA_CHECK(host.side.problem.empty());
    if (!host.side.problem.empty())
        return;
    auto& game = host.match().game;
    OA_CHECK(host.speed() == 10 && host.match().speed.live == 10);
    std::ostringstream moved;
    OA_CHECK(
        app::match_calls::issue_replay_move(
            host.match(),
            app::match_calls::first_live_slot(game.players[game.local_seat], host.match().slots),
            moved
        )
    );
    OA_CHECK(host.side.play(20, [&] { return game.players[1].body_tick >= 15; }));

    // What this machine sends for an action, when no time passes with it.
    const auto sent = [&](auto action) {
        OA_CHECK(room.flush(game.sim_tick, true));
        const auto before = node.log.str().size();
        action();
        OA_CHECK(room.flush(game.sim_tick, true));
        return node.log.str().substr(before);
    };
    const auto tells_speed = [](const std::string& frames) {
        return frames.find("1801") != std::string::npos;
    };
    const auto nothing = sent([] {});
    OA_CHECK(sent([&] {
                 host.open_options();
                 host.accept();
             }) == nothing);
    OA_CHECK(host.speed() == 10 && host.saved() == 10);
    // The slider there and back is no change either.
    OA_CHECK(!tells_speed(sent([&] {
        host.open_options();
        host.faster();
        host.slower();
        host.accept();
    })));
    OA_CHECK(host.speed() == 10);

    // A player whose record is marked open may not change it, by the options or the keys.
    auto& own = *app::player_info(&host.match(), game.players[game.local_seat].player_info);
    own.flags_hi |= OA_KINGDOMS_INFO_HI_OPEN;
    OA_CHECK(!tells_speed(sent([&] {
        host.open_options();
        host.faster();
        host.accept();
    })));
    OA_CHECK(host.speed() == 10 && host.saved() == 10);
    own.flags_hi = static_cast<decltype(own.flags_hi)>(own.flags_hi & ~OA_KINGDOMS_INFO_HI_OPEN);

    // Nobody may change the speed where the launch fixes it.
    host.match().online_speed_fixed = true;
    OA_CHECK(!tells_speed(sent([&] {
        host.open_options();
        host.faster();
        host.accept();
    })));
    OA_CHECK(host.speed() == 10 && host.match().speed.live == 10 && host.saved() == 10);
    host.match().online_speed_fixed = false;

    const auto told = sent([&] {
        host.open_options();
        host.faster();
        OA_CHECK(host.speed() == 10);
        host.accept();
    });
    OA_CHECK(told.find("18010b") != std::string::npos);
    OA_CHECK(host.speed() == 11 && host.match().speed.live == 11 && host.saved() == 11);

    // The other player changes the speed while the options are open.
    host.open_options();
    OA_CHECK(host.play_until_speed(12));
    OA_CHECK(!tells_speed(sent([&] { host.accept(); })));
    OA_CHECK(host.speed() == 12 && host.match().speed.live == 12 && host.saved() == 12);
    const auto units = host.finish();
    if (!host.side.problem.empty())
        std::fprintf(stderr, "speed host: '%s'\n", host.side.problem.c_str());
    OA_CHECK(host.side.problem.empty());
    OA_CHECK(host.speed() == 12 && host.match().speed.live == 12);

    for (int waited = 0; waited < 300 && !std::filesystem::exists(result); ++waited)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::ifstream in(result);
    std::string played, other;
    std::getline(in, played);
    std::getline(in, other);
    if (played != "10 1 12 12" || other != units)
        std::fprintf(
            stderr, "guest: '%s'\n%s\nhost:\n%s\n", played.c_str(), other.c_str(), units.c_str()
        );
    OA_CHECK(played == "10 1 12 12");
    OA_CHECK(units.ends_with(" of 2 units") && other == units);
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::puts("live 2-room battle: one speed for both players");
}

/// @return the first unit that a player's seat has on this machine, null for none
const KingdomsUnit* first_unit(app::LanRoom& room, uint8_t seat) {
    const auto& env = room.state().env;
    for (uint32_t slot = 1; slot < static_cast<uint32_t>(env.unit_count); ++slot)
        if ((env.units[slot].flags & OA_KINGDOMS_UNIT_ALIVE) && env.units[slot].seat_byte == seat)
            return &env.units[slot];
    return nullptr;
}

constexpr uint8_t spawn_type = 0x06, carry_type = 0x07, hit_type = 0x08, death_type = 0x09;
constexpr uint8_t fading_hit = 5;

/// Sends records in this machine's name, as they are, in one message.
void send_as_is(app::LanRoom& room, std::initializer_list<std::span<const uint8_t>> list) {
    const auto from = room.game().players[0].directplay_id;
    for (const auto record : list)
        (void)records::net_broadcast_record(app::LoadProbe::delivery(room), from, record);
    (void)room.flush(room.game().sim_tick + 1000, true);
}

template <class Record>
std::array<uint8_t, sizeof(Record)> as_sent(const Record& record) {
    return std::bit_cast<std::array<uint8_t, sizeof(Record)>>(record);
}

std::array<uint8_t, sizeof(oa::kingdoms::KingdomsCarryRecord)>
carry(uint16_t child, uint16_t parent, int8_t piece) {
    oa::kingdoms::KingdomsCarryRecord link{};
    link.type = carry_type;
    bytes::store_le16(link.child, child);
    bytes::store_le16(link.parent, parent);
    link.piece = piece;
    link.mode = 1;
    return as_sent(link);
}

/// Joins the live battle and plays until the host's records arrive.
/// @return whether both players have a unit on this machine
bool join_live_battle(LoopbackNode& node, LiveSide& side, const char* own, const char* host) {
    if (!open_live_room(node, own, host))
        return false;
    settle_room(node, false, 2, [&] { return node.room->stage() >= app::LanStage::starting; });
    if (node.failed)
        return false;
    auto& room = *node.room;
    side.load(room);
    (void)side.play(20, [&] { return room.game().players[1].body_tick >= 15; });
    if (side.problem.empty() && first_unit(room, 0) && first_unit(room, 1))
        return true;
    std::fprintf(stderr, "guest: '%s'\n", side.problem.c_str());
    return false;
}

/// Waits for the other program in the open room, starts the match and loads it.
/// @return whether the other player has a unit on this machine
bool host_live_battle(LoopbackNode& node, LiveSide& host) {
    auto& room = *node.room;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    settle_room(node, true, 2, [&] {
        return node.settled || std::chrono::steady_clock::now() > deadline;
    });
    OA_CHECK(node.settled && room.start_host());
    if (!node.settled)
        return false;
    host.load(room);
    const bool ready = host.problem.empty() && first_unit(room, 1);
    OA_CHECK(ready);
    return ready;
}

/// The hostile player's program: it joins, loads and plays like any other, and then sends records
/// of the right size and shape whose contents no copy of the game would send.
int play_hostile_guest(const char* own, const char* host) {
    LoopbackNode node{};
    LiveSide side(oa::test::kingdoms_game_directory());
    if (!join_live_battle(node, side, own, host))
        return 1;
    auto& room = *node.room;
    const auto wait = [&](double seconds) { (void)side.play(seconds, [] { return false; }); };
    const auto* mine = first_unit(room, 0);
    const auto* theirs = first_unit(room, 1);
    const uint16_t monarch = mine->slot_index, target = theirs->slot_index;
    const auto extra = static_cast<uint16_t>(monarch + 1);

    // The session's own notice of a player's changed data.
    constexpr std::array<uint8_t, 4> data{1, 2, 3, 4};
    (void)app::LoadProbe::announce_data(room, data);
    wait(0.3);
    // Pieces that the carrier's model lacks.
    for (const int8_t piece : {int8_t{120}, int8_t{-100}}) {
        send_as_is(room, {carry(monarch, target, piece)});
        wait(0.3);
        send_as_is(room, {carry(monarch, 0, -1)});
        wait(0.3);
    }
    // A script function past the last one.
    std::array<uint8_t, 22> script{0x0e};
    bytes::store_le16(script.data() + 1, monarch);
    bytes::store_le16(script.data() + 3, 0x7fff);
    send_as_is(room, {script});
    wait(0.3);
    // One slot given to a new unit again and again, while the last one still fades away there.
    units_ns::UnitSpawnMessage spawn{};
    spawn.message_type = spawn_type;
    spawn.type = mine->type_index;
    spawn.slot = extra;
    spawn.pos_x = mine->pos_x;
    spawn.pos_y = mine->pos_y;
    spawn.pos_z = mine->pos_z;
    combat::HitRecord fade{};
    fade.record_type = hit_type;
    fade.target = extra;
    fade.source = monarch;
    fade.kind = fading_hit;
    for (int time = 0; time < 4; ++time)
        send_as_is(room, {as_sent(spawn), as_sent(fade)});
    wait(0.2);
    // A passenger for a carrier that is falling, whose slot is soon empty.
    pool::KillRecord death{};
    death.kind = death_type;
    death.slot = extra;
    send_as_is(room, {as_sent(death), carry(monarch, extra, 0)});
    wait(3);
    // A hit on the slot that never holds a unit.
    fade.target = 0;
    send_as_is(room, {as_sent(fade)});
    wait(30);
    return 0;
}

constexpr uint8_t shot_type = 0x0b, script_type = 0x0e, mana_type = 0x28;

/// One complete state record that names a unit of the sender's with the numbers given.
std::vector<uint8_t> full_state(
    app::LanRoom& room, const KingdomsUnit& unit, const oa::kingdoms::sim::movement::Motion& motion
) {
    namespace net = oa::netgame;
    const auto& game = room.game();
    std::array<uint8_t, net::unit_state_writer_words * net::bit_stream_word_bytes> buffer{};
    net::BitWriter writer{};
    net::bit_writer_init(&writer, buffer.data(), net::unit_state_writer_words);
    const uint32_t period = room.host_info().unit_modulus_low;
    const uint32_t row = unit.slot_index - game.players[0].units_begin;
    net::bit_writer_write(&writer, static_cast<uint8_t>(net::RecordType::unit_state), 8);
    net::bit_writer_write(&writer, 0, 16);
    // The tick names the slot that the record is about.
    net::bit_writer_write(&writer, game.sim_tick - game.sim_tick % period + row, 32);
    net::bit_writer_write(&writer, 0xffff, 16);
    records::UnitStateHooks hooks{};
    hooks.veteran_level = [](void*, const KingdomsUnit&) { return 15; };
    records::net_write_unit_full_state(
        writer,
        game,
        &unit,
        {.definition = &room.state().env.defs[unit.type_index], .motion = &motion},
        hooks
    );
    const auto length = net::bit_writer_byte_length(&writer);
    net::bit_writer_patch_byte(&writer, 1, static_cast<uint8_t>(length));
    net::bit_writer_patch_byte(&writer, 2, static_cast<uint8_t>(length >> 8));
    return {buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(length)};
}

/// The program of a player whose records are in order and whose numbers are not. It places a unit
/// of every type of the match. Each is moved to the ends of the number range with the speeds
/// found there, launches from there, and runs every function of its script with such numbers.
int play_extreme_guest(const char* own, const char* host) {
    LoopbackNode node{};
    LiveSide side(oa::test::kingdoms_game_directory());
    if (!join_live_battle(node, side, own, host))
        return 1;
    auto& room = *node.room;
    const auto wait = [&](double seconds) { (void)side.play(seconds, [] { return false; }); };
    const auto* mine = first_unit(room, 0);
    const auto* theirs = first_unit(room, 1);
    const uint16_t target = theirs->slot_index;
    const auto& env = room.state().env;
    constexpr int32_t least = std::numeric_limits<int32_t>::min();
    constexpr int32_t most = std::numeric_limits<int32_t>::max();
    constexpr std::array words{least, most, -1, 0x7fff0000};
    constexpr std::array places{int16_t{-32768}, int16_t{32767}, int16_t{-1}, int16_t{4000}};
    // The room refuses an amount that is no number, so the most that can be taken is taken twice.
    constexpr float huge = std::numeric_limits<float>::max();
    for (const float amount : {huge, -huge, -huge}) {
        records::wire::ManaMessage gift{mana_type, 255};
        bytes::store_le32(gift.amount, std::bit_cast<uint32_t>(amount));
        (void)records::net_send_directed_guaranteed(
            app::LoadProbe::delivery(room),
            room.game().players[0].directplay_id,
            room.game().players[1].directplay_id,
            as_sent(gift)
        );
    }

    constexpr uint16_t group = 24;
    const auto first = static_cast<uint16_t>(mine->slot_index + 1);
    for (int32_t type = 1; type < env.def_count; type = type + group) {
        const int32_t count = std::min<int32_t>(group, env.def_count - type);
        const auto each = [&](auto act) {
            for (int32_t i = 0; i < count; ++i)
                act(static_cast<uint16_t>(first + i), static_cast<uint16_t>(type + i));
            wait(0.2);
        };
        each([&](uint16_t slot, uint16_t kind) {
            units_ns::UnitSpawnMessage spawn{};
            spawn.message_type = spawn_type;
            spawn.type = kind;
            spawn.slot = slot;
            spawn.pos_x = mine->pos_x;
            spawn.pos_y = mine->pos_y;
            spawn.pos_z = mine->pos_z;
            spawn.speed = most;
            send_as_is(room, {as_sent(spawn)});
        });
        for (std::size_t round = 0; round < words.size(); ++round) {
            each([&](uint16_t slot, uint16_t kind) {
                KingdomsUnit unit = *mine;
                unit.slot_index = slot;
                unit.type_index = kind;
                unit.pos_x = places[round] * 65536;
                unit.pos_y = places[(round + slot) % places.size()] * 65536;
                unit.pos_z = places[(round + kind) % places.size()] * 65536;
                unit.motion = env.defs[kind].max_velocity > 0;
                oa::kingdoms::sim::movement::Motion motion{};
                motion.speed = words[round];
                motion.along = words[(round + slot) % words.size()];
                motion.cross = words[(round + kind) % words.size()];
                motion.lateral = words[(round + 1) % words.size()];
                send_as_is(room, {full_state(room, unit, motion)});
            });
            each([&](uint16_t slot, uint16_t kind) {
                for (uint8_t weapon = 0; weapon < 3; ++weapon) {
                    combat::ProjectileNotice shot{};
                    shot.type = shot_type;
                    shot.x = places[(round + weapon) % places.size()];
                    shot.y = places[(round + slot) % places.size()];
                    shot.z = places[(round + kind) % places.size()];
                    shot.shooter = slot;
                    shot.target = round % 2 ? target : uint16_t{};
                    shot.weapon_index = weapon;
                    send_as_is(room, {as_sent(shot)});
                }
            });
        }
        for (uint16_t function = 0; function < 48; ++function)
            for (int32_t i = 0; i < count; ++i) {
                std::array<uint8_t, 22> script{script_type};
                bytes::store_le16(script.data() + 1, static_cast<uint16_t>(first + i));
                bytes::store_le16(script.data() + 3, function);
                script[5] = 4;
                for (std::size_t at = 0; at < 4; ++at)
                    bytes::store_le32(
                        script.data() + 6 + 4 * at,
                        static_cast<uint32_t>(at % 2 ? words[(function + at) % words.size()] : 0)
                    );
                send_as_is(room, {script});
                if (i % 12 == 11)
                    wait(0.02);
            }
        wait(1);
    }
    // The hit that costs this player its place says that all of it was sent.
    combat::HitRecord last{};
    last.record_type = hit_type;
    last.source = mine->slot_index;
    last.kind = fading_hit;
    send_as_is(room, {as_sent(last)});
    wait(30);
    return 0;
}

/// A battle against that program goes on to its end.
void test_live_battle_with_extreme_numbers() {
    const auto game_dir =
        oa::test::require_kingdoms_game_directory("a live battle with extreme numbers");
    const auto host_address = loopback_address(250);
    LoopbackNode node{};
    OA_CHECK(open_live_room(node, host_address, ""));
    auto& room = *node.room;
    const GuestProgram guest("--extreme-guest", loopback_address(251), host_address);
    LiveSide host(game_dir);
    if (!host_live_battle(node, host))
        return;
    const auto& env = room.state().env;
    const auto& guest_seat = room.game().players[1];
    const auto& mana = env.pools[0];
    std::vector<bool> placed(static_cast<std::size_t>(env.def_count));
    constexpr int32_t far = std::numeric_limits<int32_t>::max();
    bool fast = false, launched = false, taken = false;
    double longest = 0;
    auto before = std::chrono::steady_clock::now();
    const bool refused = host.play(240, [&] {
        const auto now = std::chrono::steady_clock::now();
        longest = std::max(longest, std::chrono::duration<double>(now - before).count());
        before = now;
        for (auto slot = guest_seat.units_begin; slot && slot <= guest_seat.units_end; ++slot) {
            const auto& unit = env.units[slot];
            if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
                continue;
            placed.at(unit.type_index) = true;
            fast = fast || (unit.motion && env.motion.blocks[unit.motion - 1].speed == far);
        }
        for (const auto& shot : env.shots->pool->shots)
            launched = launched || (shot.owner_byte == 1 && shot.pos_a >= 32767 * 65536);
        taken = taken || mana.wasted < -1e38;
        return node.log.str().find("Kingdoms refused a hit from Host") != std::string::npos;
    });
    OA_CHECK(refused);
    if (!refused)
        std::fprintf(
            stderr, "extreme battle: '%s'\n%s\n", host.problem.c_str(), node.log.str().c_str()
        );
    const auto types = std::ranges::count(placed, true);
    OA_CHECK(types > 20);
    OA_CHECK(fast && launched && taken);
    // What was taken left the pool empty for one sample.
    OA_CHECK(mana.level > 0 && mana.level <= mana.cap);
    const auto tick = room.game().sim_tick;
    OA_CHECK(host.play(10, [&] { return room.game().sim_tick > tick + 30; }));
    std::printf(
        "live battle: units of %td types with extreme numbers, longest frame %.2f s\n",
        types,
        longest
    );
}

/// A battle against a program that sends such records. None of them ends this one: what they ask
/// for is passed over, and the last costs the sender its place.
void test_live_battle_with_a_hostile_guest() {
    const auto game_dir =
        oa::test::require_kingdoms_game_directory("a live battle with a hostile guest");
    const auto host_address = loopback_address(240);
    LoopbackNode node{};
    OA_CHECK(open_live_room(node, host_address, ""));
    auto& room = *node.room;
    const GuestProgram guest("--hostile-guest", loopback_address(241), host_address);
    LiveSide host(game_dir);
    if (!host_live_battle(node, host))
        return;
    const auto& game = room.game();
    const auto& env = room.state().env;
    const auto monarch = first_unit(room, 1)->slot_index;
    const auto extra = static_cast<uint16_t>(monarch + 1);
    const auto free_motions = env.motion.free_count;
    bool carried = false, faded = false, held_by_the_fallen = false;
    int32_t fewest = free_motions;
    const bool refused = host.play(40, [&] {
        const auto& passenger = env.units[monarch];
        const auto& other = env.units[extra];
        const bool alive = (other.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
        carried = carried || (passenger.carrier != 0 && !alive);
        faded = faded || (other.flags & OA_KINGDOMS_UNIT_DYING) != 0;
        held_by_the_fallen = held_by_the_fallen || (passenger.carrier != 0 && alive);
        fewest = std::min(fewest, env.motion.free_count);
        return node.log.str().find("Kingdoms refused a hit from Host") != std::string::npos;
    });
    OA_CHECK(refused);
    OA_CHECK(carried && faded && !held_by_the_fallen);
    // The four units in that slot had one motion between them, and gave it back.
    OA_CHECK(fewest == free_motions - 1);
    OA_CHECK(!(env.units[extra].flags & OA_KINGDOMS_UNIT_ALIVE));
    if (!refused)
        std::fprintf(
            stderr, "hostile battle: '%s'\n%s\n", host.problem.c_str(), node.log.str().c_str()
        );
    const auto tick = game.sim_tick;
    OA_CHECK(host.play(10, [&] { return game.sim_tick > tick + 30; }));
    OA_CHECK(game.players[1].occupied == 0);
    std::puts(
        "live battle: a hostile player's records were passed over, then the player was put out"
    );
}

/// Polls rooms in turn until `done`. A room that has ended is left alone.
template <class Done>
bool poll_rooms(std::vector<std::unique_ptr<LoopbackNode>>& nodes, Done done) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!done() && std::chrono::steady_clock::now() < deadline)
        for (auto& node : nodes)
            if (node->error.empty())
                node->error = node->room->poll(true);
    return done();
}

/// In the open room a record that no copy of the game sends there costs its sender the seat. The
/// host and the other guest go on together. What the players said is not on the output.
void test_open_room_outlives_a_bad_record() {
    constexpr std::array<const char*, 3> names{"Ada", "Bea", "Cy"};
    constexpr std::size_t kept_lines = 512;
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Hostile3", 230));
    if (nodes.size() != 3)
        return;
    auto& host = *nodes[0]->room;
    auto& bea = *nodes[1]->room;
    auto& cy = *nodes[2]->room;

    // A player who never stops talking fills no store: the oldest lines go.
    for (std::size_t line = 0; line < kept_lines + 88; ++line) {
        OA_CHECK(cy.send_chat("line " + std::to_string(line)).empty());
        if (line % 50 == 49)
            (void)poll_rooms(nodes, [&, pass = 0]() mutable { return ++pass > 3; });
    }
    const auto last = "line " + std::to_string(kept_lines + 87);
    // A poll takes one message, and an idle room's poll waits for one, so a busy machine can need
    // longer than one wait for all the lines. They only have to keep coming, to both who listen.
    const auto newest = [](const app::LanRoom& room) {
        return room.chat_lines().empty() ? std::string{} : room.chat_lines().back().text;
    };
    for (const app::LanRoom* listener : {&host, &bea}) {
        for (auto heard = newest(*listener); !heard.ends_with(last); heard = newest(*listener))
            if (!poll_rooms(nodes, [&] { return newest(*listener) != heard; }))
                break;
        OA_CHECK(newest(*listener).ends_with(last));
    }
    OA_CHECK(host.chat_lines().size() == kept_lines);

    std::array<uint8_t, sizeof(units_ns::UnitSpawnMessage)> placement{spawn_type};
    send_as_is(cy, {placement});
    OA_CHECK(poll_rooms(nodes, [&] {
        return host.game().player_count == 2 && bea.game().player_count == 2;
    }));
    OA_CHECK(seat_named(host, "Cy") == OA_KINGDOMS_PLAYER_COUNT);
    OA_CHECK(seat_named(bea, "Cy") == OA_KINGDOMS_PLAYER_COUNT);
    OA_CHECK(nodes[0]->error.empty() && nodes[1]->error.empty());
    OA_CHECK(nodes[0]->log.str().find("Kingdoms refused a record from Cy") != std::string::npos);
    for (const auto& node : nodes)
        for (const char* shown :
             {"frame", "sealed", "Kingdoms host received", "Kingdoms join received"})
            OA_CHECK(node->log.str().find(shown) == std::string::npos);
    std::puts("open room: a bad record put its sender out, and the room went on");
}

/// Somebody joins an open room and then sends nothing at all. The host puts them out before
/// anybody has waited too long, and the players who were there go on together.
void test_open_room_outlives_a_silent_joiner() {
    constexpr std::array<const char*, 2> names{"Ada", "Bea"};
    constexpr auto longest = std::chrono::seconds(40); // past the time a room waits for a step
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Silent3", 250));
    if (nodes.size() != 2)
        return;
    auto& host = *nodes[0]->room;
    LoopbackNode silent{};
    silent.address = loopback_address(252);
    silent.room = std::make_unique<app::LanRoom>(false, silent.log, quiet);
    OA_CHECK(silent.room->name("Cy", "Silent3"));
    OA_CHECK(silent.room->addresses(silent.address, nodes[0]->address));
    std::atomic<bool> joined{};
    std::thread joining([&] {
        for (int attempt = 0; attempt < 100 && !silent.room->selection(); ++attempt)
            if (!silent.room->search().empty())
                break;
        if (silent.room->selection())
            silent.error = silent.room->connect();
        joined = true;
    });
    const auto begin = std::chrono::steady_clock::now();
    const auto poll_until = [&](auto done) {
        while (!done() && std::chrono::steady_clock::now() - begin < longest) {
            for (auto& node : nodes)
                if (node->error.empty())
                    node->error = node->room->poll(true);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return done();
    };
    const auto everybody_has = [&](uint32_t players) {
        return std::ranges::all_of(nodes, [&](const auto& node) {
            return node->error.empty() && node->room->game().player_count == players;
        });
    };
    // The host seats Cy. Bea may never hear of a player who does not go on.
    OA_CHECK(poll_until([&] { return joined && host.game().player_count == 3; }));
    joining.join();
    OA_CHECK(silent.error.empty());
    OA_CHECK(poll_until([&] {
        return everybody_has(2) && std::ranges::all_of(nodes, [](const auto& node) {
                   return node->room->stage() >= app::LanStage::seated;
               });
    }));
    for (const auto& node : nodes)
        if (!node->error.empty())
            std::fprintf(
                stderr, "silent joiner: '%s'\n%s\n", node->error.c_str(), node->log.str().c_str()
            );
    OA_CHECK(seat_named(host, "Cy") == OA_KINGDOMS_PLAYER_COUNT);
    OA_CHECK(
        nodes[0]->log.str().find("Kingdoms refused a long silence from Cy") != std::string::npos
    );
    std::puts("open room: a silent joiner was put out, and the room went on");
}

/// More messages wait for a machine in play than its receive queue holds. One step takes no more
/// than that, so nobody who sends without end can stop a battle, and the next ones take the rest.
void test_a_step_takes_part_of_a_backlog() {
    constexpr std::array<const char*, 2> names{"Ada", "Bea"};
    constexpr std::size_t lines = 1400;
    static_assert(lines > oa::netgame::dplay::receive_queue_entries);
    std::vector<std::unique_ptr<LoopbackNode>> nodes;
    OA_CHECK(settle_loopback_rooms(nodes, names, "Backlog2", 253));
    if (nodes.size() != 2)
        return;
    const FallbackRejectAssets assets;
    std::vector<std::unique_ptr<RoomServices>> services;
    enter_live_play(nodes, services, assets.store.get(), &assets.labels);
    for (std::size_t line = 0; line < lines; ++line)
        OA_CHECK(nodes[1]->room->send_chat("line " + std::to_string(line)).empty());
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const auto& heard = services[0]->chats;
    OA_CHECK(services[0]->dispatch());
    const auto first = heard.size();
    OA_CHECK(first > 0 && first <= oa::netgame::dplay::receive_queue_entries);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (heard.size() < lines && std::chrono::steady_clock::now() < deadline)
        OA_CHECK(services[0]->dispatch());
    OA_CHECK(heard.size() == lines);
    for (std::size_t line = 0; line < heard.size(); ++line)
        if (!heard[line].text.ends_with("line " + std::to_string(line))) {
            std::fprintf(stderr, "line %zu reads '%s'\n", line, heard[line].text.c_str());
            OA_CHECK(false);
            break;
        }
    std::printf("live battle: the first step took %zu of %zu messages\n", first, lines);
}

/// Two rooms whose match has started and whose loading has begun.
struct StartedPair {
    std::vector<std::unique_ptr<LoopbackNode>> nodes{};
    std::array<video::DisplayTables, 2> displays{};
    std::array<video::Countdowns, 2> timers{};
    bool started{};

    StartedPair(const char* title, int ip_base) {
        constexpr std::array<const char*, 2> names{"Host", "Join"};
        if (!settle_loopback_rooms(nodes, names, title, ip_base))
            return;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            video::video_set_time_scale(displays[i], 30, timers[i], {.seconds = running_clock});
            nodes[i]->room->bind_load_clock(displays[i], {.seconds = running_clock});
            app::LoadProbe::prepare_mission(*nodes[i]->room);
        }
        if (!nodes[0]->room->start_host())
            return;
        both([](app::LanRoom& room) -> std::string {
            const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(15);
            while (room.stage() < app::LanStage::starting &&
                   std::chrono::steady_clock::now() < limit)
                if (auto error = room.poll(false); !error.empty())
                    return error;
            return room.start_loading();
        });
        started = nodes[0]->error.empty() && nodes[1]->error.empty();
    }

    /// Runs one step of the start on both machines at once and keeps what each one said.
    template <class Step>
    void both(Step step) {
        std::thread other([&] { nodes[1]->error = step(*nodes[1]->room); });
        nodes[0]->error = step(*nodes[0]->room);
        other.join();
    }

    void load() {
        for (auto& node : nodes) {
            app::LoadProbe::reach(*node->room, app::LanStage::loading);
            app::LoadProbe::game(*node->room).match_phase = 1;
        }
    }
};

/// A table of units with these file names.
oa::kingdoms::data::defs_units::UnitTable units_named(const std::vector<std::string>& names) {
    oa::kingdoms::data::defs_units::UnitTable units{};
    units.units.resize(names.size() + 1);
    for (std::size_t i = 0; i < names.size(); ++i)
        units.units[i + 1].stem = names[i];
    return units;
}

/// Players whose unit files differ play with the files both have, whichever has more of them.
/// Until the other's list is there, the loading screen is drawn with the other's name.
/// @param both the names both lists hold
void test_different_unit_files(
    const std::vector<std::string>& host,
    const std::vector<std::string>& guest,
    const std::vector<std::string>& both,
    int ip_base
) {
    StartedPair pair("Units", ip_base);
    OA_CHECK(pair.started);
    if (!pair.started)
        return;
    std::array<std::vector<std::string>, 2> waited;
    pair.both([&](app::LanRoom& room) {
        const bool hosting = &room == pair.nodes[0]->room.get();
        return room.exchange_names(units_named(hosting ? host : guest), [&] {
            const auto* name = room.waiting_name();
            waited[hosting ? 0 : 1].emplace_back(name ? name : "nobody");
        });
    });
    for (std::size_t i = 0; i < pair.nodes.size(); ++i) {
        const auto& node = *pair.nodes[i];
        if (!node.error.empty())
            std::fprintf(
                stderr, "%zu and %zu names: '%s'\n", host.size(), guest.size(), node.error.c_str()
            );
        OA_CHECK(node.error.empty());
        OA_CHECK(node.room->shared_units() == both);
        OA_CHECK(node.room->units_differ() == (host != guest));
        // Each waits for the other and then for nobody.
        const std::vector<std::string> expected{i == 0 ? "Join" : "Host", "nobody"};
        OA_CHECK(waited[i] == expected);
    }
}

/// Releases before this one leave when the lists differ. The player who stays reads why.
void test_a_player_leaves_over_unit_files() {
    StartedPair pair("Leaves", 250);
    OA_CHECK(pair.started);
    if (!pair.started)
        return;
    pair.both([&](app::LanRoom& room) -> std::string {
        const bool hosting = &room == pair.nodes[0]->room.get();
        const auto units =
            hosting ? units_named({"araking", "tarnecro"}) : units_named({"araking"});
        if (auto error = room.exchange_names(units); !error.empty())
            return error;
        if (!hosting) {
            room.leave();
            return {};
        }
        return room.exchange_units(units, {});
    });
    if (pair.nodes[0]->error != "The players selected different unit files.")
        std::fprintf(stderr, "left alone: '%s'\n", pair.nodes[0]->error.c_str());
    OA_CHECK(pair.nodes[0]->error == "The players selected different unit files.");
}

/// The host sends the selected map to a guest and nothing else to anybody, and a guest sends
/// nothing. The one who asked is refused as for a file that is missing.
/// @param asker the machine that asks: 0 the host, 1 the guest
void test_only_the_selected_map_is_sent(std::size_t asker, const std::string& path, int ip_base) {
    const auto root =
        std::filesystem::temp_directory_path() /
        ("oa-kingdoms-refused-file-" + std::to_string(::getpid()) + "-" + std::to_string(ip_base));
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    const auto giver = 1 - asker;
    auto file = path;
    std::ranges::replace(file, '\\', '/');
    const auto kept = root / std::to_string(giver) / file;
    std::filesystem::create_directories(kept.parent_path(), ec);
    std::filesystem::create_directories(root / std::to_string(asker), ec);
    std::ofstream(kept, std::ios::binary) << std::string(3000, 's');
    {
        StartedPair pair("Files", ip_base);
        OA_CHECK(pair.started);
        if (!pair.started)
            return;
        for (std::size_t i = 0; i < 2; ++i) {
            auto& room = *pair.nodes[i]->room;
            room.bind_transfer_store(nullptr, root / std::to_string(i));
            oa::base::text::copy_terminated(room.state().selected.mission_name, "arena");
            room.show_frames();
        }
        pair.load();
        auto& asking = *pair.nodes[asker]->room;
        auto& giving = *pair.nodes[giver]->room;
        OA_CHECK(asking.request_map_file(path, asking.game().players[1]));
        OA_CHECK(asking.flush(60, true));
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        bool going = true;
        while (going && asking.file_transfer_pending() &&
               std::chrono::steady_clock::now() < deadline) {
            OA_CHECK(giving.poll_load(&giving, [](void*) { return 1u; }));
            going = asking.poll_load(&asking, [](void*) { return 1u; });
        }
        OA_CHECK(!asking.file_transfer_pending() || !going);
        OA_CHECK(std::chrono::steady_clock::now() < deadline);
        // The file's own bytes never left the machine that has it.
        OA_CHECK(pair.nodes[asker]->log.str().find("7373737373737373") == std::string::npos);
        OA_CHECK(!std::filesystem::exists(root / std::to_string(asker) / file));
    }
    std::filesystem::remove_all(root, ec);
}

/// Records that come before the battle can take them wait, up to a limit. A player who sends more
/// loses its place, and this machine goes on loading.
void test_early_records_are_limited() {
    StartedPair pair("Early", 246);
    OA_CHECK(pair.started);
    if (!pair.started)
        return;
    pair.load();
    auto& host = *pair.nodes[0]->room;
    auto& guest = *pair.nodes[1]->room;
    app::LoadProbe::game(host).loaded_ack[1] = 1;
    std::array<uint8_t, sizeof(units_ns::UnitSpawnMessage)> placement{spawn_type};
    const auto refused = [&] {
        return pair.nodes[0]->log.str().find("Kingdoms refused more early records than are kept") !=
               std::string::npos;
    };
    std::size_t sent = 0;
    for (; sent < 100000 && !refused(); sent += 100) {
        for (int i = 0; i < 100; ++i)
            (void)records::net_broadcast_record(
                app::LoadProbe::delivery(guest), guest.game().players[0].directplay_id, placement
            );
        (void)guest.flush(60, true);
        for (int reads = 0; reads < 8; ++reads)
            (void)app::LoadProbe::dispatch(host);
    }
    OA_CHECK(refused());
    // The limit is four million bytes, so far more records than a player's own units wait.
    OA_CHECK(sent > 10000);
    std::printf("early records: refused after %zu\n", sent);
}

/// @param part one part by its name, or nothing for every short part that needs no game files
void test_hostile_players(std::string_view part) {
    const auto wanted = [&](std::string_view name) { return part.empty() || part == name; };
    if (wanted("room"))
        test_open_room_outlives_a_bad_record();
    if (wanted("backlog"))
        test_a_step_takes_part_of_a_backlog();
    if (wanted("names")) {
        const std::vector<std::string> few{"araking", "tarnecro"};
        std::vector<std::string> many = few;
        for (int i = 100; i < 998; ++i)
            many.push_back("unit" + std::to_string(i));
        test_different_unit_files({"araking"}, {"araking", "extra", "tarnecro"}, {"araking"}, 234);
        test_different_unit_files(
            {"added", "araking", "tarnecro"}, {"araking", "other", "tarnecro"}, few, 236
        );
        test_different_unit_files(few, many, few, 238);
        test_different_unit_files(few, few, few, 240);
        test_a_player_leaves_over_unit_files();
    }
    if (wanted("files")) {
        test_only_the_selected_map_is_sent(1, "SAVES\\mine.sav", 242);
        test_only_the_selected_map_is_sent(1, "MAPS\\other.kmp", 244);
        test_only_the_selected_map_is_sent(0, "MAPS\\arena.kmp", 248);
    }
    if (wanted("early"))
        test_early_records_are_limited();
    if (part == "silent")
        test_open_room_outlives_a_silent_joiner();
    if (part == "battle")
        test_live_battle_with_a_hostile_guest();
    if (part == "numbers")
        test_live_battle_with_extreme_numbers();
}

/// A headless match on fixed steps against a slower program. The host is done first, and still
/// waits for the guest's update of the last tick before it closes.
/// @param late the guest also enters the battle two seconds after the host, on a map whose
///        script gives the players their units, so the host knows none of the guest's till then
void test_fixed_match_hears_the_last_update(bool late) {
    const auto game_dir = oa::test::require_kingdoms_game_directory("a match on fixed steps");
    const auto host_address = loopback_address(late ? 145 : 105);
    LoopbackNode node{};
    OA_CHECK(open_live_room(node, host_address, ""));
    const std::array<std::string, 1> scripted{"king of the hill"};
    if (late)
        node.room->bind_map_scripts([&](std::string_view name) { return name == scripted[0]; });
    const GuestProgram guest(
        late ? "--late-guest" : "--fixed-guest", loopback_address(late ? 146 : 106), host_address
    );
    OA_CHECK(guest.pid > 0);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    settle_room(node, true, 2, [&] {
        return node.settled || std::chrono::steady_clock::now() > deadline;
    });
    if (node.settled && late) {
        node.room->set_maps(scripted);
        OA_CHECK(node.room->choose_map(scripted[0]).empty());
        while (node.room->stage() != app::LanStage::ready &&
               std::chrono::steady_clock::now() < deadline)
            OA_CHECK(node.room->poll(true).empty());
    }
    OA_CHECK(node.settled && node.room->start_host());
    if (!node.settled) {
        std::fprintf(stderr, "fixed host: '%s'\n%s\n", node.error.c_str(), node.log.str().c_str());
        return;
    }
    const std::string map = node.room->host_info().map_name;
    const auto play = [&](app::LanRoom* room) {
        LiveSide side(game_dir);
        const auto problem = app::check_terrain(
            side.keyboard,
            side.store,
            map,
            false,
            fixed_ticks,
            side.frame,
            side.report,
            side.completed,
            7,
            {},
            nullptr,
            false,
            nullptr,
            nullptr,
            nullptr,
            room
        );
        if (!problem.empty())
            std::fprintf(stderr, "fixed match: '%s'\n%s\n", problem.c_str(), side.report.c_str());
        return problem.empty() && side.completed;
    };
    OA_CHECK(play(node.room.get()));
    OA_CHECK(node.room->game().sim_tick == fixed_ticks);
    OA_CHECK(node.room->game().players[1].body_tick == fixed_ticks);
    if (late) {
        std::puts("fixed 2-room match: the host waited for the guest who entered late");
        return;
    }

    // The same match without a room has no other machine to hear.
    OA_CHECK(play(nullptr));
    std::puts("fixed 2-room match: the slower guest's last update was received");
}
#endif

std::filesystem::path find_named(const std::filesystem::path& root, std::string_view filename) {
    std::error_code ec;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec)) {
        if (entry.is_regular_file(ec) && entry.path().filename() == filename)
            return entry.path();
    }
    return {};
}

void test_relay_game_speed_and_status_records(
    const oa::AssetStore* artwork, const languages::TranslationTable* labels
) {
    const auto dir = oa::test::kingdoms_corpus_directory();
    if (dir.empty())
        return;
    const auto layout = records::kingdoms_record_layout();
    constexpr const char* streams[] = {
        "513a65dedcef72-steve-out.rec.zst",
        "513a65dedcef72-second-out.rec.zst",
    };

    int total_speeds = 0;
    int total_statuses = 0;
    std::vector<uint8_t> observed_speeds;
    for (const char* name : streams) {
        const auto path = find_named(dir, name);
        OA_CHECK(!path.empty());
        if (path.empty())
            continue;
        std::ifstream in(path, std::ios::binary);
        std::vector<uint8_t> raw(
            (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
        );
        std::vector<uint8_t> blob;
        std::vector<recording::Cgr1Record> timed;
        OA_CHECK(recording::inflate_recording(raw, blob) && recording::parse_cgr1(blob, timed));

        ArmedFixture f(true, 100, 200, artwork, labels);
        recording::CaptureCounts counts{};
        recording::Frames frames;
        for (const auto& one : timed) {
            (void)recording::split_capture_payload(
                one.payload,
                &layout,
                counts,
                recording::CaptureFraming::relay,
                [&](std::span<const uint8_t> rec) {
                    if (rec.empty())
                        return true;
                    if (rec[0] == 0x18) {
                        ++total_speeds;
                        app::LoadProbe::feed(f.room, rec);
                        OA_CHECK(f.svc->dispatch());
                        observed_speeds.push_back(static_cast<uint8_t>(f.svc->speed.target));
                    } else if (rec[0] == 0x24) {
                        ++total_statuses;
                        app::LoadProbe::feed(f.room, rec);
                        OA_CHECK(f.svc->dispatch());
                    }
                    return true;
                },
                frames
            );
        }
    }
    if (total_speeds > 0 || total_statuses > 0) {
        OA_CHECK(total_speeds == 10);
        OA_CHECK(observed_speeds == (std::vector<uint8_t>{11, 12, 13, 14, 15, 16, 17, 18, 19, 20}));
        OA_CHECK(total_statuses == 301);
        std::printf(
            "relay 513a65dedcef72 control records: %d speed (11..20), %d status\n",
            total_speeds,
            total_statuses
        );
    }
}

} // namespace

int main(int argc, char** argv) {
#if defined(__linux__)
    if (argc == 4 && std::string_view(argv[1]) == "--live-guest")
        return play_live_guest(argv[2], argv[3], false);
    if (argc == 4 && std::string_view(argv[1]) == "--fixed-guest")
        return play_live_guest(argv[2], argv[3], true);
    if (argc == 4 && std::string_view(argv[1]) == "--late-guest")
        return play_live_guest(argv[2], argv[3], true, true);
    if (argc == 5 && std::string_view(argv[1]) == "--speed-guest")
        return play_speed_guest(argv[2], argv[3], argv[4]);
    if (argc > 1 && std::string_view(argv[1]) == "--speed") {
        test_speed_of_a_network_battle();
        return oa::test::check_exit_status();
    }
    if (argc > 1 && std::string_view(argv[1]) == "--fixed") {
        test_fixed_match_hears_the_last_update(false);
        test_fixed_match_hears_the_last_update(true);
        return oa::test::check_exit_status();
    }
    if (argc > 1 && std::string_view(argv[1]) == "--loading") {
        test_loading_waits();
        return oa::test::check_exit_status();
    }
    if (argc == 4 && std::string_view(argv[1]) == "--hostile-guest")
        return play_hostile_guest(argv[2], argv[3]);
    if (argc == 4 && std::string_view(argv[1]) == "--extreme-guest")
        return play_extreme_guest(argv[2], argv[3]);
    if (argc > 1 && std::string_view(argv[1]) == "--hostile") {
        test_hostile_players(argc > 2 ? argv[2] : "");
        return oa::test::check_exit_status();
    }
    if (argc > 1 && std::string_view(argv[1]) == "--live") {
        test_live_battle_with_a_silent_guest();
        return oa::test::check_exit_status();
    }
#else
    if (argc > 1)
        return app::tests::skip_rooms("the rooms of " + std::string(argv[1]));
#endif
    // Prefer the installed Kingdoms archives and translation table when present.
    std::unique_ptr<oa::AssetStore> installed_store{};
    std::unique_ptr<TestLabels> installed_labels{};
    std::unique_ptr<FallbackRejectAssets> fallback{};
    const auto game_dir = oa::test::kingdoms_game_directory();
    if (!game_dir.empty()) {
        installed_store = std::make_unique<oa::AssetStore>(game_dir);
        (void)installed_store->discover(oa::kingdoms_discovery_plan());
        installed_labels = std::make_unique<TestLabels>();
        OA_CHECK(installed_labels->load(*installed_store, nullptr));
    } else {
        fallback = std::make_unique<FallbackRejectAssets>();
    }
    const oa::AssetStore* artwork = installed_store ? installed_store.get() : fallback->store.get();
    const languages::TranslationTable* labels =
        installed_labels ? installed_labels.get() : &fallback->labels;

    test_pause_and_speed(artwork, labels);
    test_votes_typed_between_steps(artwork, labels);
    test_end_of_game_and_scores(artwork, labels);
    test_network_boxes_on_installed_game_screens();
    test_reject_dialog_on_installed_game_screen();
    test_spawn_on_a_slot_whose_death_was_lost(artwork, labels);
    test_links_and_places_name_any_players_unit(artwork, labels);
    test_settings_that_cross_a_handover(artwork, labels);
#if defined(__linux__)
    test_loopback_three_rooms_stall_drop(artwork, labels);
    test_loopback_three_rooms_socket_close(artwork, labels);
    test_loopback_map_download_over_wire();
    test_loopback_room_pings();
    test_ready_crosses_changes_of_seats();
    test_a_pressed_lamp_crosses_changes_of_seats();
    test_loopback_integrity_record_over_wire(artwork, labels);
    test_loopback_map_changes_over_wire(artwork, labels);
    test_play_that_overtakes_the_loading(artwork, labels);
    test_messages_are_not_printed(artwork, labels);
    test_a_datagram_is_spread_over_ticks(
        paced_updates_cases[0], &paced_updates_cases[2], 109, artwork, labels
    );
    test_a_datagram_is_spread_over_ticks(paced_updates_cases[1], nullptr, 111, artwork, labels);
    test_fixed_steps_apply_a_whole_datagram(artwork, labels);
    test_fixed_host_handover(3, 133, artwork, labels);
    test_fixed_host_handover(8, 136, artwork, labels);
    // The host leaves, the guest leaves, the host leaves first and last of three, first of eight.
    test_fixed_steps_drop_the_beaten(std::array<std::size_t, 1>{0}, 115, artwork, labels);
    test_fixed_steps_drop_the_beaten(std::array<std::size_t, 1>{1}, 117, artwork, labels);
    test_fixed_steps_drop_the_beaten(std::array<std::size_t, 2>{0, 1}, 119, artwork, labels);
    test_fixed_steps_drop_the_beaten(std::array<std::size_t, 2>{2, 0}, 122, artwork, labels);
    test_fixed_steps_drop_the_beaten(
        std::array<std::size_t, 7>{0, 3, 1, 7, 2, 6, 4}, 125, artwork, labels
    );
#endif
    test_relay_game_speed_and_status_records(artwork, labels);
#if defined(__linux__)
    return oa::test::check_exit_status();
#else
    return app::tests::skip_rooms("the battles of several machines");
#endif
}
