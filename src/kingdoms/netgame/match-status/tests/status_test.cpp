// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Local results, scheduled seat work, radar, resource sharing and session updates.
#include "oa/kingdoms/netgame/match_status.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::match_status;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/match-status/tests/cases/status_test.txt"
};

enum ExpiryBuffer : int8_t { expiry_game };

struct ExpiryCase {
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    oa::test::Ref world{};
    /// Index into expiry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into expiry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExpiryCalled : uint8_t { expiry_calls_clock };

inline const auto& expiry_cases = reference_file.cases<ExpiryCase, 6>("expiry");
inline const auto& expiry_changes = reference_file.changes<2>("expiry");
inline const auto& expiry_calls = reference_file.calls<ExpiryCalled, 1, 4>("expiry");

enum MarkBuffer : int8_t { mark_game };

struct MarkCase {
    uint8_t seat{};
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    oa::test::Ref world{};
    /// Index into mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mark_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MarkCalled : uint8_t { mark_calls_victory, mark_calls_clock };

inline const auto& mark_cases = reference_file.cases<MarkCase, 5>("mark");
inline const auto& mark_changes = reference_file.changes<10>("mark");
inline const auto& mark_calls = reference_file.calls<MarkCalled, 1, 4>("mark");

enum ClearBuffer : int8_t { clear_game, clear_session };

struct ClearCase {
    uint8_t seat{};
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    oa::test::Ref session_table{};
    oa::test::Ref world{};
    oa::test::Ref match{};
    /// Index into clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClearCalled : uint8_t {
    clear_calls_defeat,
    clear_calls_clock,
    clear_calls_check,
    clear_calls_sweep
};

inline const auto& clear_cases = reference_file.cases<ClearCase, 6>("clear");
inline const auto& clear_changes = reference_file.changes<12>("clear");
inline const auto& clear_calls = reference_file.calls<ClearCalled, 1, 12>("clear");

enum AdvanceBuffer : int8_t {
    advance_game,
    advance_session,
    advance_search,
    advance_info,
    advance_pool
};

struct AdvanceCase {
    const char* name{};
    int32_t iterations{};
    int32_t left{};
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    uint32_t game_tick{};
    uint8_t game_viewer{};
    uint32_t game_timeline{};
    oa::test::Ref game_search{};
    uint32_t game_mission{};
    uint32_t game_end{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint16_t game_limit{};
    uint32_t game_pos{};
    int32_t game_stamp{};
    uint32_t game_due{};
    uint32_t game_squad{};
    oa::test::Ref game_setup{};
    oa::test::Ref game_store{};
    uint8_t game_share[10]{};
    uint8_t game_team{};
    oa::test::Ref game_store9{};
    uint8_t game_share9[10]{};
    uint32_t game_used9{};
    uint8_t game_kind9{};
    uint32_t game_time9{};
    uint32_t game_used10{};
    uint8_t game_kind10{};
    uint32_t game_time10{};
    oa::test::Ref session_table{};
    uint8_t search_first{};
    uint8_t search_batch{};
    uint8_t info_flags{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    oa::test::Ref world{};
    oa::test::Ref match{};
    uint32_t counter{};
    bool counter_written{};
    uint32_t counter_after{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into advance_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AdvanceCalled : uint8_t {
    advance_calls_paths,
    advance_calls_phase,
    advance_calls_ai,
    advance_calls_refresh,
    advance_calls_check,
    advance_calls_kind,
    advance_calls_won,
    advance_calls_lost,
    advance_calls_victory,
    advance_calls_defeat,
    advance_calls_clock,
    advance_calls_radar,
    advance_calls_units,
    advance_calls_picture,
    advance_calls_send,
    advance_calls_timer,
    advance_calls_give
};

inline const auto& advance_cases = reference_file.cases<AdvanceCase, 39>("advance");
inline const auto& advance_changes = reference_file.changes<198>("advance");
inline const auto& advance_calls = reference_file.calls<AdvanceCalled, 3, 193>("advance");

enum PublishBuffer : int8_t { publish_session, publish_title, publish_connection };

struct PublishCase {
    oa::test::Ref target{};
    oa::test::Ref caption{};
    uint32_t unused{};
    uint32_t one{};
    uint32_t two{};
    uint32_t three{};
    uint32_t four{};
    oa::test::Ref session_connection{};
    uint8_t title_text[20]{};
    oa::test::Ref connection_table{};
    uint32_t result{};
    /// Index into publish_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into publish_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PublishCalled : uint8_t { publish_calls_trace, publish_calls_copy, publish_calls_publish };

inline const auto& publish_cases = reference_file.cases<PublishCase, 3>("publish");
inline const auto& publish_changes = reference_file.changes<52>("publish");
inline const auto& publish_calls = reference_file.calls<PublishCalled, 3, 7>("publish");

constexpr int sweep = -1;

struct Expected {
    int operation{};
    oa::test::Ref args[3]{};
    uint8_t count{};
    uint32_t result{};
};

/// Represents a plain argument in a call.
oa::test::Ref word(uint32_t value) {
    return {-1, value};
}

struct Match {
    KingdomsGame game{};
    KingdomsGame expected{};
    media::video::DisplayTables display{};
    sim::core::units::UnitEnv world{};
    sim::combat::Announcements announcements{world};
    FinishHooks finish{};
    std::vector<Expected> calls{};
    size_t cursor{};
    uint8_t defeated[10]{};
    uint8_t expected_defeat[10]{};
    KingdomsUnit units[2]{};
    KingdomsUnitDef defs[2]{};
    sim::map::UnitGridCell cell{};
    uint32_t link{};
    uint8_t los{};
    uint16_t sight{};

    static Match& of(void* p) { return *static_cast<Match*>(p); }

    /// Keeps each call's argument widths and buffer identity across the four sets.
    template <class Case, class Call, class Map>
    void load(const Case& c, const Call& table, Map operation) {
        game.local_seat = c.game_local;
        game.finish_clock = c.game_finish;
        game.link_flags = c.game_flags;
        for (const auto& row : std::span(table).subspan(c.first_call, c.call_count)) {
            Expected event{operation(row.called)};
            event.count = row.argument_count;
            for (unsigned i = 0; i < event.count; ++i)
                event.args[i] = {row.arguments[i].buffer, row.arguments[i].offset};
            event.result = static_cast<uint32_t>(row.result.offset);
            calls.push_back(event);
        }
    }

    /// Consumes one expected call and checks every argument before returning the answer.
    uint32_t take(int operation, std::initializer_list<oa::test::Ref> args = {}) {
        OA_CHECK(cursor < calls.size());
        if (cursor == calls.size())
            return {};
        const auto& e = calls[cursor++];
        OA_CHECK(e.operation == operation);
        OA_CHECK(e.count == args.size());
        size_t index = 0;
        for (auto arg : args) {
            OA_CHECK(e.args[index].buffer == arg.buffer);
            OA_CHECK(e.args[index].offset == arg.offset);
            ++index;
        }
        return e.result;
    }

    /// Sets up a real removal so the sweep and the following marker can be observed separately.
    void prepare_sweep(uint8_t seat) {
        auto& player = game.players[seat];
        player.units_begin = 1;
        player.units_end = 1;
        player.unit_limit = 2;
        player.index = seat;
        units[1].seat = seat + 1u;
        units[1].seat_byte = seat;
        units[1].slot_index = 1;
        units[1].flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_DYING;
        world.units = units;
        world.unit_count = 2;
        units[1].def = 1;
        world.defs = defs;
        world.def_count = 2;
        world.los_bytes = &los;
        world.sight_words = &sight;
        world.map.unit_grid = &cell;
        world.footprint.context = this;
        world.footprint.grid_link = [](void* p, KingdomsUnit&) { return &of(p).link; };
        world.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        world.calls.context = this;
        world.calls.mission_removed = [](void* p, KingdomsGame&, KingdomsUnit& unit) {
            of(p).take(sweep, {word(unit.seat_byte)});
        };
        world.calls.notify_removed = [](void*, KingdomsUnit&) {};
    }

    Match() {
        world.game = &game;
        display.time_scale = 1000;
        finish.context = this;
        finish.display = &display;
        finish.announcements = &announcements;
        finish.clock.context = this;
        finish.clock.seconds = [](void* p) { return of(p).take(advance_calls_clock) / 1000.0; };
        finish.victory = [](void* p, int32_t stamp) {
            auto& m = of(p);
            OA_CHECK(m.game.link_flags == m.expected.link_flags);
            m.take(advance_calls_victory, {word(static_cast<uint32_t>(stamp))});
        };
        finish.defeat = [](void* p, int32_t stamp) {
            auto& m = of(p);
            OA_CHECK(m.game.link_flags == m.expected.link_flags);
            m.take(advance_calls_defeat, {word(static_cast<uint32_t>(stamp))});
        };
        finish.sweep_enabled = [](void* p) {
            return static_cast<uint8_t>(of(p).take(advance_calls_check, {{advance_session, 0}}));
        };
        finish.store_defeat = [](void* p, KingdomsPlayer& player, uint8_t value) {
            auto& m = of(p);
            OA_CHECK(m.cursor == m.calls.size());
            OA_CHECK(player.unit_limit == 1);
            m.defeated[&player - m.game.players] = value;
        };
    }

    /// Applies every recorded change to the starting image and compares all bytes.
    template <class Case, class Changes>
    void verify(const Case& c, const Changes& changes) {
        OA_CHECK(cursor == calls.size());
        for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == 0);
            if constexpr (std::is_same_v<Case, ClearCase>) {
                // The record owner stores the defeat marker separately from the sweep.
                if (change.offset < offsetof(KingdomsGame, finish_clock)) {
                    const auto seat =
                        (change.offset - offsetof(KingdomsGame, players)) / sizeof(KingdomsPlayer);
                    OA_CHECK(seat == c.seat);
                    expected_defeat[seat] = change.value;
                    expected.players[seat].unit_limit = 1;
                    continue;
                }
            }
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(defeated, expected_defeat, sizeof(defeated)) == 0);
        OA_CHECK(std::memcmp(&game, &expected, sizeof(game)) == 0);
    }
};

void check_missing_panel() {
    oa::test::expect_not_implemented("ui_hud_show_victory_text", [] {
        KingdomsGame game{};
        game.finish_clock = -1;
        net_mark_respawn_wait(game, 0, {});
    });
}

void check_finish() {
    for (const auto& c : expiry_cases) {
        auto m = std::make_unique<Match>();
        m->load(c, expiry_calls, [](ExpiryCalled) { return advance_calls_clock; });
        m->expected = m->game;
        net_check_finish_clock(m->game, m->finish);
        m->verify(c, expiry_changes);
    }
    for (const auto& c : mark_cases) {
        auto m = std::make_unique<Match>();
        m->load(c, mark_calls, [](MarkCalled op) {
            return op == mark_calls_clock ? advance_calls_clock : advance_calls_victory;
        });
        m->expected = m->game;
        net_mark_respawn_wait(m->game, c.seat, m->finish);
        m->verify(c, mark_changes);
    }
    for (const auto& c : clear_cases) {
        auto m = std::make_unique<Match>();
        m->load(c, clear_calls, [](ClearCalled op) {
            constexpr int operations[]{
                advance_calls_defeat, advance_calls_clock, advance_calls_check, sweep
            };
            return operations[op];
        });
        m->prepare_sweep(c.seat);
        m->expected = m->game;
        net_clear_respawn_wait(m->game, c.seat, m->finish);
        m->verify(c, clear_changes);
    }
}

struct Tick : Match {
    sim::map::PathSearch search{};
    sim::movement::SearchStores stores{};
    StatusState state{search, stores};
    sim::orders::SeatPicture pictures[10]{};
    sim::orders::BuildSquadTable roster{};
    sim::ai::knowledge::SeatHooks ai{};
    KingdomsPlayerPool pool{};
    KingdomsPlayerInfo info{};
    uint32_t seed{};
    uint32_t elapsed{};
    uint32_t delta{1};
    int32_t active[10]{1};
    bool paths{};
    bool ai_stepped{};

    static Tick& tick(void* p) { return *static_cast<Tick*>(p); }

    oa::test::Ref player_ref(const KingdomsPlayer& player) const {
        const auto seat = &player - game.players;
        return {
            advance_game,
            static_cast<int64_t>(
                offsetof(KingdomsGame, players) + static_cast<size_t>(seat) * sizeof(KingdomsPlayer)
            )
        };
    }

    /// Checks the real path pass before the first seat or timer callback.
    void check_paths() {
        OA_CHECK(state.caller.game == (paths ? &game : nullptr));
        OA_CHECK(search.pass_count == (paths ? 1 : 0));
    }

    explicit Tick(const AdvanceCase& c) {
        load(c, advance_calls, [](AdvanceCalled op) { return op; });
        game.sim_tick = c.game_tick;
        game.periodic_seat = c.game_viewer;
        game.phase_timer.phase_marks = c.game_timeline;
        game.phase_timer.sampling = 1;
        game.mission = c.game_mission;
        game.mission_end = c.game_end;
        game.player_count = 1;
        game.ai_search = static_cast<oa_ref32>(c.game_search.buffer);
        auto& player = game.players[0];
        player.occupied = c.game_occupied;
        player.status = c.game_status;
        player.index = c.game_index;
        player.unit_limit = c.game_limit;
        player.units_built = c.game_pos;
        player.pos_tick = c.game_stamp;
        player.schedule_tick = c.game_due;
        player.squad_group = c.game_squad;
        player.player_info = static_cast<oa_ref32>(c.game_setup.buffer);
        player.float_object = static_cast<oa_ref32>(c.game_store.buffer);
        std::copy_n(c.game_share, 10, player.share_with);
        player.team_seat[0] = c.game_team;
        game.players[9].float_object = c.game_store9.buffer == advance_pool ? advance_pool : 0;
        std::copy_n(c.game_share9, 10, game.players[9].share_with);
        game.players[9].occupied = c.game_used9;
        game.players[9].status = c.game_kind9;
        game.players[9].schedule_tick = c.game_time9;
        game.players[10].occupied = c.game_used10;
        game.players[10].status = c.game_kind10;
        game.players[10].schedule_tick = c.game_time10;
        info.flags_hi = c.info_flags;
        pool.level = std::bit_cast<float>(c.pool_level);
        pool.cap = std::bit_cast<float>(c.pool_cap);
        search.end_a = c.search_first;
        search.end_b = c.search_batch;
        search.share_numerator = -60;
        state.caller.active_counts = active;
        state.status_count = c.counter;
        state.finish = finish;
        expected = game;

        paths = !calls.empty() && calls.front().operation == advance_calls_paths;
        if (paths) {
            const auto& call = calls.front();
            OA_CHECK(call.args[0].buffer == advance_search);
            OA_CHECK(call.args[0].offset == 0);
            OA_CHECK(call.count == 2);
            ++cursor;
        }
        state.clock.context = this;
        state.clock.read_cycles = [](void* p) -> uint64_t {
            auto& m = tick(p);
            m.check_paths();
            OA_CHECK(m.cursor < m.calls.size());
            if (m.cursor == m.calls.size())
                return {};
            const auto& call = m.calls[m.cursor++];
            OA_CHECK(call.operation == advance_calls_phase);
            OA_CHECK(call.args[0].buffer == advance_game);
            OA_CHECK(call.args[0].offset == offsetof(KingdomsGame, phase_timer));
            const auto slot = call.args[1].offset;
            OA_CHECK(slot >= 0 && slot < 43);
            if (slot >= 0 && slot < 43)
                m.expected.phase_timer.accum[slot].low += m.delta;
            m.elapsed += m.delta;
            m.delta *= 2;
            m.expected.phase_timer.sample_lo = m.elapsed;
            return m.elapsed;
        };
        state.nearby.context = this;
        state.nearby.refresh_counts = [](void* p, sim::orders::SeatPicture& picture) {
            auto& m = tick(p);
            m.check_paths();
            const auto seat = static_cast<uint32_t>(&picture - m.pictures);
            m.take(advance_calls_refresh, {word(seat)});
        };
        for (unsigned i = 0; i < 10; ++i)
            state.pictures[i] = &pictures[i];
        auto& links = ai.orders.sites.links;
        links.context = this;
        links.seat_at = [](void* p, oa_ref32) {
            auto& m = tick(p);
            m.ai_stepped = true;
            return &m.game.players[0];
        };
        links.unit_at = [](void* p, oa_ref32) { return tick(p).units; };
        auto& h = state.hooks;
        h.context = this;
        h.squads = [](void* p, oa_ref32 ref) -> SquadStep {
            auto& m = tick(p);
            m.check_paths();
            m.take(advance_calls_ai, {word(ref)});
            return {m.roster, {m.units, m.units}, m.seed, m.ai};
        };
        h.info = [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            OA_CHECK(ref == advance_info);
            return tick(p).info;
        };
        h.pool = [](void* p, oa_ref32 ref) -> const KingdomsPlayerPool& {
            OA_CHECK(ref == advance_pool);
            return tick(p).pool;
        };
        h.mission_kind = [](void* p, oa_ref32 ref) {
            return static_cast<int32_t>(tick(p).take(advance_calls_kind, {word(ref)}));
        };
        h.won = [](void* p, oa_ref32 ref) {
            return static_cast<int32_t>(tick(p).take(advance_calls_won, {word(ref)}));
        };
        h.lost = [](void* p, oa_ref32 ref) {
            return static_cast<int32_t>(tick(p).take(advance_calls_lost, {word(ref)}));
        };
        h.radar = [](void* p) { return tick(p).take(advance_calls_radar); };
        h.mark_units = [](void* p, oa_ref32 ref) {
            tick(p).take(advance_calls_units, {word(ref)});
        };
        h.refresh_map = [](void* p, oa_ref32 ref) {
            tick(p).take(advance_calls_picture, {word(ref)});
        };
        h.send_status = [](void* p, KingdomsPlayer& source, uint32_t target, uint8_t flag) {
            auto& m = tick(p);
            m.take(advance_calls_send, {m.player_ref(source), word(target), word(flag)});
        };
        h.step_countdown = [](void* p) { tick(p).take(advance_calls_timer); };
        h.give = [](void* p, KingdomsPlayer& source, KingdomsPlayer& target, float amount) {
            auto& m = tick(p);
            m.take(
                advance_calls_give,
                {m.player_ref(source), m.player_ref(target), word(std::bit_cast<uint32_t>(amount))}
            );
        };
    }

    void run(const AdvanceCase& c) {
        net_tick_player_status(game, c.iterations, c.left, state);
        check_paths();
        if (paths && search.empty_count == 0) {
            const auto divisor = calls.front().args[1].offset;
            OA_CHECK(search.seat_share[0] * divisor == -60);
        }
        OA_CHECK(ai_stepped == std::any_of(calls.begin(), calls.end(), [](const Expected& e) {
                     return e.operation == advance_calls_ai;
                 }));
        OA_CHECK(state.status_count == (c.counter_written ? c.counter_after : c.counter));
        verify(c, advance_changes);
    }
};

/// Checks the session update's success convention and its two outstanding differences.
void check_session() {
    namespace session = oa::netgame::session;
    namespace dp = oa::netgame::dplay;
    for (const auto& c : publish_cases) {
        auto engine = std::make_unique<dp::Engine>();
        auto live = std::make_unique<session::Session>();
        KingdomsNetSession expected{};
        for (auto change : std::span(publish_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == publish_session);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        const auto calls = std::span(publish_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(calls.front().called == publish_calls_trace);
        const bool connected = c.session_connection.buffer == publish_connection;
        if (connected) {
            OA_CHECK(calls.size() == 3);
            OA_CHECK(calls[1].called == publish_calls_copy);
            OA_CHECK(calls[1].arguments[2].offset == 180);
            OA_CHECK(calls[2].called == publish_calls_publish);
            OA_CHECK(calls[2].arguments[1].offset == offsetof(KingdomsNetSession, desc_size));
            live->initialized = true;
            live->backend.engine = engine.get();
            engine->state = calls[2].result.offset == 0 ? dp::EngineState::open_host
                                                        : dp::EngineState::open_client;
        }
        const auto* name = reinterpret_cast<const char*>(c.title_text);
        const auto result = session::session_update_game_info(live.get(), name);
        OA_CHECK((result == dp::result::ok) == (c.result != 0));
        if (!connected) {
            OA_CHECK(live->session_name[0] == 0);
            OA_CHECK(c.change_count == 0);
            continue;
        }
        OA_CHECK(std::strcmp(expected.session_name, name) == 0);
        OA_CHECK(expected.desc_size == 80);
        OA_CHECK(expected.desc_user1 == c.one && expected.desc_user2 == c.two);
        OA_CHECK(expected.desc_user3 == c.three && expected.desc_user4 == c.four);
        OA_CHECK(
            std::string_view(live->session_name) == std::string_view(expected.session_name, 16)
        );
        OA_CHECK(std::strcmp(live->session_name, expected.session_name) != 0);
        for (auto user : live->desc.user)
            OA_CHECK(user == 0);
        if (c.result) {
            OA_CHECK(engine->desc.size == expected.desc_size);
            OA_CHECK(std::strcmp(engine->session_name, expected.session_name) == 0);
            OA_CHECK(engine->desc.user[0] != expected.desc_user1);
        }
    }
}

// clang-format off
enum MarkVisibleBuffer : int8_t { mark_visible_game, mark_visible_unit, mark_visible_defn, mark_visible_config_root, mark_visible_rules, mark_visible_info, mark_visible_coverage, mark_visible_grid };

struct MarkVisibleCase {
    const char* name{};
    uint32_t self{};
    uint16_t game_players{};
    uint8_t game_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t game_occupied{};
    oa::test::Ref game_info{};
    oa::test::Ref game_owned{};
    oa::test::Ref game_last{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    uint8_t game_status{};
    oa::test::Ref game_grid{};
    uint32_t game_tick{};
    uint32_t unit_flags{};
    uint8_t unit_who{};
    oa::test::Ref unit_owner{};
    oa::test::Ref unit_type{};
    uint32_t unit_remaining{};
    uint32_t unit_deadline{};
    uint8_t unit_activity{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint32_t defn_cost{};
    int16_t defn_radar{};
    int16_t defn_radius{};
    oa::test::Ref config_root_options{};
    uint8_t rules_on{};
    uint8_t info_flags{};
    uint8_t coverage_visible{};
    uint16_t grid_bits{};
    oa::test::Ref active{};
    oa::test::Ref config{};
    /// Index into mark_visible_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mark_visible_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MarkVisibleCalled : uint8_t { mark_visible_calls_search, mark_visible_calls_area };
using MarkVisibleCall = oa::test::Call<MarkVisibleCalled, 3>;

inline const auto& mark_visible_cases = reference_file.cases<MarkVisibleCase, 18>("mark_visible");
inline const auto& mark_visible_changes = reference_file.changes<17>("mark_visible");
inline const auto& mark_visible_calls = reference_file.calls<MarkVisibleCalled, 3, 4>("mark_visible");

enum RadarContactBuffer : int8_t { radar_contact_game, radar_contact_unit };

struct RadarContactCase {
    const char* name{};
    oa::test::Ref slot{};
    uint8_t game_viewer{};
    uint32_t unit_flags{};
    uint8_t unit_who{};
    uint8_t unit_activity{};
    oa::test::Ref active{};
    /// Index into radar_contact_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& radar_contact_cases = reference_file.cases<RadarContactCase, 5>("radar_contact");
inline const auto& radar_contact_changes = reference_file.changes<2>("radar_contact");

enum RadiusScanBuffer : int8_t { radius_scan_centre, radius_scan_game, radius_scan_cells, radius_scan_units, radius_scan_object, radius_scan_methods };

struct RadiusScanCase {
    const char* name{};
    oa::test::Ref point{};
    int32_t radius{};
    oa::test::Ref visit{};
    int32_t centre_x{};
    int32_t centre_z{};
    oa::test::Ref game_cells{};
    int32_t game_columns{};
    int32_t game_rows{};
    oa::test::Ref cells_first{};
    oa::test::Ref cells_next{};
    int32_t units_x0{};
    int32_t units_z0{};
    oa::test::Ref units_child0{};
    oa::test::Ref units_next0{};
    int32_t units_x1{};
    int32_t units_z1{};
    oa::test::Ref units_child1{};
    oa::test::Ref units_next1{};
    int32_t units_x2{};
    int32_t units_z2{};
    oa::test::Ref units_child2{};
    oa::test::Ref units_next2{};
    oa::test::Ref object_table{};
    uint32_t methods_check{};
    oa::test::Ref active{};
    /// Index into radius_scan_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadiusScanCalled : uint8_t { radius_scan_calls_touch };

inline const auto& radius_scan_cases = reference_file.cases<RadiusScanCase, 7>("radius_scan");
inline const auto& radius_scan_calls = reference_file.calls<RadiusScanCalled, 2, 8>("radius_scan");

// clang-format on

/// Start with the object's original bytes and apply only the recorded changes.
template <class Case, class Changes>
void check_changed_unit(
    KingdomsUnit original,
    const KingdomsUnit& after,
    const Case& c,
    const Changes& changes,
    int buffer
) {
    auto bytes = std::as_writable_bytes(std::span{&original, 1});
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& d = changes[c.first_change + i];
        OA_CHECK(d.buffer == buffer && d.offset < bytes.size());
        if (d.offset < bytes.size())
            bytes[d.offset] = std::byte{d.value};
    }
    OA_CHECK(std::memcmp(&original, &after, sizeof after) == 0);
}

struct SightCalls {
    const MarkVisibleCase& c;
    uint32_t calls{};

    const MarkVisibleCall& next(MarkVisibleCalled kind, const sim::map::CellPoint& point) {
        OA_CHECK(calls < c.call_count);
        const auto& call = mark_visible_calls[c.first_call + calls++];
        OA_CHECK(call.called == kind);
        OA_CHECK(point.x == c.unit_x && point.y == c.unit_y && point.z == c.unit_z);
        return call;
    }
};

void check_visibility() {
    for (const auto& c : radar_contact_cases) {
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        unit.seat_byte = c.unit_who;
        unit.activity = c.unit_activity;
        const KingdomsUnit original = unit;
        mark_radar_contact(c.game_viewer, unit);
        check_changed_unit(original, unit, c, radar_contact_changes, radar_contact_unit);
    }
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : mark_visible_cases) {
        game->player_count = c.game_players;
        game->periodic_seat = c.game_seat;
        game->sim_tick = c.game_tick;
        auto& player = game->players[0];
        player.occupied = c.game_occupied;
        player.status = c.game_status;
        player.los_pitch = c.game_pitch;
        player.los_rows = c.game_rows;
        player.units_begin = player.units_end = 1;
        KingdomsPlayerInfo info{};
        info.flags_hi = c.info_flags;
        KingdomsUnit pool[2]{};
        auto& unit = pool[1];
        unit.flags = c.unit_flags;
        unit.seat_byte = c.unit_who;
        unit.seat = 1;
        unit.def = 1;
        unit.build_remaining = std::bit_cast<float>(c.unit_remaining);
        unit.callback_cleared = c.unit_deadline;
        unit.activity = c.unit_activity;
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        KingdomsUnitDef types[2]{};
        types[1].cloak_cost = std::bit_cast<float>(c.defn_cost);
        types[1].radar_distance = c.defn_radar;
        types[1].min_cloak_distance = c.defn_radius;
        sim::map::MapWorld world{};
        world.game = game.get();
        world.units = pool;
        world.units_end = pool + 1;
        world.definitions = types;
        world.definition_count = 2;
        KingdomsMatchSettings settings{};
        settings.los_on = c.rules_on;
        uint8_t coverage[4] = {c.coverage_visible};
        uint16_t grid[4] = {c.grid_bits};
        sim::visibility::SightBuffers sight{};
        sight.grid = grid;
        sight.los[0] = coverage;
        SightCalls calls{c};
        RadarSightHooks hooks{};
        hooks.context = &calls;
        hooks.area = [](void* owner,
                        const sim::map::CellPoint& point,
                        int32_t radius,
                        void (*)(void*, KingdomsUnit&),
                        void*) {
            auto& log = *static_cast<SightCalls*>(owner);
            const auto& call = log.next(mark_visible_calls_area, point);
            OA_CHECK(call.arguments[0].buffer == mark_visible_unit);
            OA_CHECK(call.arguments[1].offset == radius);
        };
        hooks.nearby =
            [](void* owner, int32_t seat, const sim::map::CellPoint& point, int32_t radius) {
                auto& log = *static_cast<SightCalls*>(owner);
                const auto& call = log.next(mark_visible_calls_search, point);
                OA_CHECK(call.arguments[0].offset == seat);
                OA_CHECK(call.arguments[1].buffer == mark_visible_unit);
                OA_CHECK(call.arguments[2].offset == radius);
                return static_cast<int32_t>(call.result.offset);
            };
        const KingdomsUnit original = unit;
        net_mark_units_to_draw(world, info, settings, sight, hooks);
        OA_CHECK(calls.calls == c.call_count);
        check_changed_unit(original, unit, c, mark_visible_changes, mark_visible_unit);
    }
}

void check_radius_scan() {
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : radius_scan_cases) {
        game->unit_grid_x = c.game_columns;
        game->unit_grid_y = c.game_rows;
        game->unit_array_begin = 1;
        sim::map::GridCell cells[2]{};
        KingdomsUnit pool[4]{};
        const auto slot = [](oa::test::Ref ref) -> oa_ref32 {
            if (ref.buffer < 0)
                return 0;
            OA_CHECK(ref.buffer == radius_scan_units);
            return 1 +
                   static_cast<oa_ref32>(ref.offset) / static_cast<oa_ref32>(sizeof(KingdomsUnit));
        };
        cells[0].head = slot(c.cells_first);
        cells[1].head = slot(c.cells_next);
        const int32_t x[] = {c.units_x0, c.units_x1, c.units_x2};
        const int32_t z[] = {c.units_z0, c.units_z1, c.units_z2};
        const oa::test::Ref children[] = {c.units_child0, c.units_child1, c.units_child2};
        const oa::test::Ref next[] = {c.units_next0, c.units_next1, c.units_next2};
        for (int n = 0; n < 3; ++n) {
            auto& unit = pool[n + 1];
            unit.pos_x = x[n];
            unit.pos_z = z[n];
            const auto child = slot(children[n]);
            unit.chain =
                child ? game->unit_array_begin + child * static_cast<oa_ref32>(sizeof(KingdomsUnit))
                      : 0;
            unit.chain_next = slot(next[n]);
        }
        sim::map::MapWorld world{};
        world.game = game.get();
        world.units = pool;
        world.units_end = pool + 3;
        world.world_grid = cells;
        std::vector<KingdomsUnit*> visits;
        sim::map::sim_visit_area(
            {c.centre_x, 0, c.centre_z},
            c.radius,
            world,
            [](void* context, KingdomsUnit& unit) {
                static_cast<std::vector<KingdomsUnit*>*>(context)->push_back(&unit);
            },
            &visits
        );
        OA_CHECK(visits.size() == c.call_count);
        for (uint32_t n = 0; n < c.call_count && n < visits.size(); ++n) {
            const auto& call = radius_scan_calls[c.first_call + n];
            OA_CHECK(visits[n] == pool + slot(call.arguments[1]));
        }
    }
}

enum PlayingPeopleBuffer : int8_t { playing_people_game, playing_people_info };

struct PlayingPeopleCase {
    const char* name{};
    uint32_t game_occupied0{};
    oa::test::Ref game_info0{};
    int32_t game_built0{};
    uint16_t game_left0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_occupied4{};
    oa::test::Ref game_info4{};
    int32_t game_built4{};
    uint16_t game_left4{};
    uint8_t game_status4{};
    uint8_t game_index4{};
    uint32_t game_occupied9{};
    oa::test::Ref game_info9{};
    int32_t game_built9{};
    uint16_t game_left9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    uint8_t info_role0{};
    uint8_t info_marks0{};
    uint8_t info_role4{};
    uint8_t info_marks4{};
    uint8_t info_role9{};
    uint8_t info_marks9{};
    oa::test::Ref match_ref{};
    int32_t result{};
};

inline const auto& playing_people_cases =
    reference_file.cases<PlayingPeopleCase, 41>("playing_people");

enum OwnComputersBuffer : int8_t { own_computers_game, own_computers_info };

struct OwnComputersCase {
    const char* name{};
    uint32_t game_occupied0{};
    oa::test::Ref game_info0{};
    int32_t game_built0{};
    uint16_t game_left0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_occupied4{};
    oa::test::Ref game_info4{};
    int32_t game_built4{};
    uint16_t game_left4{};
    uint8_t game_status4{};
    uint8_t game_index4{};
    uint32_t game_occupied9{};
    oa::test::Ref game_info9{};
    int32_t game_built9{};
    uint16_t game_left9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    uint8_t info_role0{};
    uint8_t info_marks0{};
    uint8_t info_role4{};
    uint8_t info_marks4{};
    uint8_t info_role9{};
    uint8_t info_marks9{};
    oa::test::Ref match_ref{};
    int32_t result{};
};

inline const auto& own_computers_cases =
    reference_file.cases<OwnComputersCase, 41>("own_computers");

/// Builds a case's three seats with their player information and gives them to a count.
template <class Case, class Count>
void check_count(std::span<const Case> cases, Count count) {
    for (const auto& c : cases) {
        auto game = std::make_unique<KingdomsGame>();
        KingdomsPlayerInfo info[3]{};
        const auto seat = [&](std::size_t slot,
                              uint32_t occupied,
                              const auto& ref,
                              int32_t built,
                              uint16_t left,
                              uint8_t status,
                              uint8_t index) {
            auto& player = game->players[slot];
            player.occupied = occupied;
            player.player_info = static_cast<oa_ref32>(ref.offset / sizeof *info + 1);
            player.units_built = static_cast<decltype(player.units_built)>(built);
            player.unit_limit = left;
            player.status = status;
            player.index = index;
        };
        seat(
            0,
            c.game_occupied0,
            c.game_info0,
            c.game_built0,
            c.game_left0,
            c.game_status0,
            c.game_index0
        );
        seat(
            4,
            c.game_occupied4,
            c.game_info4,
            c.game_built4,
            c.game_left4,
            c.game_status4,
            c.game_index4
        );
        seat(
            9,
            c.game_occupied9,
            c.game_info9,
            c.game_built9,
            c.game_left9,
            c.game_status9,
            c.game_index9
        );
        info[0].lobby_role = c.info_role0;
        info[1].lobby_role = c.info_role4;
        info[2].lobby_role = c.info_role9;
        info[0].flags_hi = c.info_marks0;
        info[1].flags_hi = c.info_marks4;
        info[2].flags_hi = c.info_marks9;
        const sim::core::session::SeatInfoHooks hooks{
            info, [](void* context, const KingdomsPlayer& player) {
                return static_cast<KingdomsPlayerInfo*>(context) + player.player_info - 1;
            }
        };
        const int32_t result = count(*game, hooks);
        if (result != c.result)
            std::fprintf(stderr, "%s: %d, expected %d\n", c.name, result, c.result);
        OA_CHECK(result == c.result);
    }
}

void check_players_left() {
    check_count<PlayingPeopleCase>(playing_people_cases, net_count_playing_people);
    check_count<OwnComputersCase>(own_computers_cases, [](const auto& game, const auto&) {
        return net_count_own_computers(game);
    });
}
} // namespace

int main() {
    check_visibility();
    check_radius_scan();
    check_players_left();
    check_finish();
    check_missing_panel();
    for (const auto& c : advance_cases)
        std::make_unique<Tick>(c)->run(c);
    check_session();
    return oa::test::check_exit_status();
}
