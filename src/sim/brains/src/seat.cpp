// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seats one brain: the package's bytes are copied, every network's digest is
// checked, each network is built, then the entry, fits and start run. A
// failure removes the seat and installs no hooks. A reload saves the running
// brain's state, closes its seat and seats new code the same way.

#include "internal.hpp"

#include "lua_game.hpp"
#include "orders.hpp"

#include "oa/sim/brains/shadow.hpp"

#include "oa/core/game_state.h"
#include "oa/core/player.h"
#include "oa/core/player_setup.h"
#include "oa/core/world.h"
#include "oa/data/neural/network.hpp"
#include "oa/data/script_host/plain_data.hpp"
#include "oa/data/unit_definitions.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/seat_hooks.hpp"

#include "lua.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::sim::brains {

Seat::Seat() = default;

Seat::~Seat() {
    delete[] incoming.items;
    delete[] delivering.items;
    std::free(log_text);
    log_text = nullptr;
    shadow_release(*this);
}

void write_reason(std::array<char, 256>& reason, std::string_view text) {
    const std::size_t count = text.size() < reason_limit ? text.size() : reason_limit;
    for (std::size_t index = 0; index < count; ++index)
        reason[index] = text[index];
    reason[count] = '\0';
}

namespace {

constexpr const char* hook_names[] = {
    "fits",
    "start",
    "onTick",
    "onUnitCreated",
    "onUnitFinished",
    "onUnitDamaged",
    "onUnitDestroyed",
    "onUnitGiven",
    "onUnitSeen",
    "onUnitLost",
    "onRadarContact",
    "onRadarLost",
    "onUnitIdle",
    "onCommandDone",
    "onUnitLoaded",
    "onUnitUnloaded",
    "onPathFailed",
    "onAllianceChanged",
    "onPlayerDefeated",
    "onChat",
    "save",
    "report",
};

void write_parts(
    std::array<char, 256>& reason,
    std::string_view first,
    std::string_view second,
    std::string_view third
) {
    char buffer[256]{};
    std::size_t used = 0;
    const std::string_view pieces[] = {first, second, third};
    for (const std::string_view piece : pieces) {
        for (std::size_t index = 0; index < piece.size() && used < reason_limit; ++index)
            buffer[used++] = piece[index];
    }
    write_reason(reason, std::string_view(buffer, used));
}

bool refuse(SeatOutcome& outcome, std::string_view text) {
    outcome.result = SeatResult::refused;
    write_reason(outcome.reason, text);
    return false;
}

bool refuse_network(SeatOutcome& outcome, std::string_view id, std::string_view detail) {
    char buffer[256];
    const int id_n = id.size() > 80 ? 80 : static_cast<int>(id.size());
    const int detail_n = detail.size() > 160 ? 160 : static_cast<int>(detail.size());
    std::snprintf(
        buffer, sizeof buffer, "network %.*s: %.*s", id_n, id.data(), detail_n, detail.data()
    );
    outcome.result = SeatResult::refused;
    write_reason(outcome.reason, buffer);
    return false;
}

void copy_fit(char* dest, std::string_view text) {
    for (std::size_t index = 0; index < text.size(); ++index)
        dest[index] = text[index];
    dest[text.size()] = '\0';
}

bool same_text(const char* text, const char* literal) {
    if (text == nullptr || literal == nullptr)
        return false;
    while (*text != '\0' && *text == *literal) {
        ++text;
        ++literal;
    }
    return *text == *literal;
}

const char* difficulty_text(int32_t difficulty) noexcept {
    if (difficulty == OA_DIFFICULTY_EASY)
        return "easy";
    if (difficulty == OA_DIFFICULTY_HARD)
        return "hard";
    return "medium";
}

const PackageFile* find_file(const SeatSpec& spec, std::string_view path) {
    for (const PackageFile& file : spec.files) {
        if (file.path == path)
            return &file;
    }
    return nullptr;
}

/// Tells whether a player may take a seat: a computer player for a seat that
/// plays, a mirrored player for a replay seat during playback.
bool player_ready(
    match_runtime::Match& match, const SeatSpec& spec, SeatOutcome& outcome, bool replay
) {
    if (spec.player >= OA_PLAYER_COUNT)
        return refuse(outcome, "the player is outside 0 to 9");
    const oa::Player& record = match.state().game.players[spec.player];
    if (record.in_use == 0)
        return refuse(outcome, "the player is not in the game");
    if (!replay && record.status != OA_PLAYER_STATUS_COMPUTER)
        return refuse(outcome, "the player is not a computer");
    if (replay && record.status != OA_PLAYER_STATUS_MIRRORED)
        return refuse(outcome, "the player is not a recorded player");
    if (match.seat_hooks(spec.player).play != nullptr)
        return refuse(outcome, "the seat already has a brain");
    return true;
}

bool texts_fit(const SeatSpec& spec, SeatOutcome& outcome) {
    if (spec.id.size() > id_bytes)
        return refuse(outcome, "the brain id is longer than 64 bytes");
    if (spec.name.size() > name_bytes)
        return refuse(outcome, "the name is longer than 128 bytes");
    if (spec.version.size() > version_bytes)
        return refuse(outcome, "the version is longer than 32 bytes");
    if (spec.level.size() > level_bytes)
        return refuse(outcome, "the level is longer than 64 bytes");
    if (spec.entry.size() > path_bytes)
        return refuse(outcome, "the entry path is longer than 256 bytes");
    if (spec.options.size() > most_options)
        return refuse(outcome, "the seat has more than 16 options");
    for (const OptionValue& value : spec.options) {
        if (value.id.empty())
            return refuse(outcome, "an option has no id");
        if (value.id.size() > option_id_bytes)
            return refuse(outcome, "an option id is longer than 64 bytes");
        if (value.text.size() > option_text_bytes)
            return refuse(outcome, "an option value is longer than 64 bytes");
    }
    return true;
}

bool entry_present(const SeatSpec& spec, SeatOutcome& outcome) {
    if (find_file(spec, spec.entry) != nullptr)
        return true;
    outcome.result = SeatResult::refused;
    write_parts(outcome.reason, spec.entry, " is not among the package files", {});
    return false;
}

bool networks_match(const SeatSpec& spec, SeatOutcome& outcome) {
    std::size_t total = 0;
    for (const NetworkFile& network : spec.networks) {
        const PackageFile* file = find_file(spec, network.path);
        if (file == nullptr) {
            outcome.result = SeatResult::refused;
            write_parts(outcome.reason, network.path, " is not among the package files", {});
            return false;
        }
        if (file->bytes.size() > network_bytes_limit ||
            total > network_bytes_limit - file->bytes.size())
            return refuse(outcome, "the networks are larger than 64 MiB");
        total += file->bytes.size();
        if (base::sha256::digest_of(file->bytes) != network.sha256) {
            outcome.result = SeatResult::refused;
            write_parts(
                outcome.reason, network.path, " does not match its sha256 in oabrain.yaml", {}
            );
            return false;
        }
    }
    return true;
}

void close_seat(Brains& brains, uint8_t player) {
    brains.seats[player].reset();
}

void fail_host(
    SeatOutcome& outcome, Brains& brains, uint8_t player, const script_host::ScriptError& error
) {
    outcome.result = SeatResult::failed;
    outcome.error = error;
    if (Seat* sitting = brains.seats[player].get())
        note_prints(*sitting);
    close_seat(brains, player);
}

void fail_sandbox_host(SeatOutcome& outcome, Seat& seat, const script_host::ScriptError& error) {
    outcome.result = SeatResult::failed;
    outcome.error = error;
    note_prints(seat);
    seat.sandbox.reset();
}

void fail_sandbox_text(
    SeatOutcome& outcome,
    Seat& seat,
    std::string_view phase,
    std::string_view chunk,
    std::string_view message
) {
    outcome.result = SeatResult::failed;
    outcome.error.kind = script_host::ErrorKind::runtime;
    outcome.error.phase = phase;
    outcome.error.chunk = chunk;
    outcome.error.message = message;
    outcome.error.package_id = seat.id;
    write_reason(outcome.reason, message);
    note_prints(seat);
    seat.sandbox.reset();
}

bool copy_seat(Seat& seat, const SeatSpec& spec) {
    seat.player = spec.player;
    copy_fit(seat.id, spec.id);
    copy_fit(seat.level, spec.level);
    copy_fit(seat.difficulty, difficulty_text(spec.difficulty));
    seat.full_awareness = spec.full_awareness;
    seat.option_count = static_cast<uint8_t>(spec.options.size());
    for (std::size_t index = 0; index < spec.options.size(); ++index) {
        const OptionValue& value = spec.options[index];
        StoredOption& stored = seat.options[index];
        copy_fit(stored.id, value.id);
        stored.kind = value.kind;
        stored.toggle = value.toggle;
        stored.number = value.number;
        copy_fit(stored.text, value.text);
    }
    for (const PackageFile& file : spec.files) {
        if (!seat.sources.add(file.path, file.bytes))
            return false;
    }
    return true;
}

Brains* brains_from(match_runtime::Match& match, SeatOutcome& outcome) {
    auto& state = match.seat_state();
    if (!state) {
        Brains* created = nullptr;
        try {
            created = new Brains;
        } catch (const std::bad_alloc&) {
            outcome.result = SeatResult::failed;
            write_reason(outcome.reason, "the seat could not be stored");
            return nullptr;
        }
        state.reset(created, [](void* pointer) { delete static_cast<Brains*>(pointer); });
    }
    return static_cast<Brains*>(state.get());
}

struct LoadBox {
    Seat* seat{};
    int status{};
    const char* hook{};
};

void read_entry(void* context, lua_State* state, int results) {
    auto* box = static_cast<LoadBox*>(context);
    if (results < 1) {
        box->status = 1;
        return;
    }
    const int table = lua_gettop(state) - results + 1;
    if (lua_type(state, table) != LUA_TTABLE) {
        box->status = 1;
        return;
    }
    for (const char* name : hook_names) {
        lua_getfield(state, table, name);
        const int type = lua_type(state, -1);
        if (type != LUA_TNIL && type != LUA_TFUNCTION) {
            box->status = 2;
            box->hook = name;
            lua_pop(state, 1);
            return;
        }
        if (type == LUA_TFUNCTION && same_text(name, "fits"))
            box->seat->has_fits = true;
        if (type == LUA_TFUNCTION && same_text(name, "start"))
            box->seat->has_start = true;
        lua_pop(state, 1);
    }
    lua_pushvalue(state, table);
    box->seat->hooks_ref = luaL_ref(state, LUA_REGISTRYINDEX);
    box->status = 0;
}

struct FitsBox {
    Seat* seat{};
    int status{};
    char reason[256]{};
};

int push_fits(void* context, lua_State* state) {
    auto* box = static_cast<FitsBox*>(context);
    lua_rawgeti(state, LUA_REGISTRYINDEX, box->seat->hooks_ref);
    lua_getfield(state, -1, "fits");
    lua_remove(state, -2);
    lua_getglobal(state, "game");
    return 1;
}

void read_fits(void* context, lua_State* state, int results) {
    auto* box = static_cast<FitsBox*>(context);
    if (results < 1) {
        box->status = 2;
        return;
    }
    const int value = lua_gettop(state) - results + 1;
    if (lua_type(state, value) == LUA_TBOOLEAN && lua_toboolean(state, value) != 0) {
        box->status = 0;
        return;
    }
    if (lua_type(state, value) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(state, value, &length);
        const std::size_t count = length < reason_limit ? length : reason_limit;
        if (text != nullptr) {
            for (std::size_t index = 0; index < count; ++index)
                box->reason[index] = text[index];
        }
        box->reason[count] = '\0';
        box->status = 1;
        return;
    }
    box->status = 2;
}

struct StartBox {
    Seat* seat{};
    const uint8_t* saved{};
    std::size_t saved_count{};
};

int push_start(void* context, lua_State* state) {
    auto* box = static_cast<StartBox*>(context);
    lua_rawgeti(state, LUA_REGISTRYINDEX, box->seat->hooks_ref);
    lua_getfield(state, -1, "start");
    lua_remove(state, -2);
    lua_getglobal(state, "game");
    lua_getglobal(state, "me");
    if (box->saved == nullptr || box->saved_count == 0)
        lua_pushnil(state);
    else
        script_host::push_plain_data(state, std::span<const uint8_t>(box->saved, box->saved_count));
    return 3;
}

bool play_turn(void* context, match_runtime::Match& match, uint8_t player) {
    return deliver_turn(context, match, player);
}

/// One second of recorded play, in ticks. The same span a settlement covers.
constexpr uint32_t replay_ticks_per_second = 30;

float per_second(double later, double earlier, float seconds) noexcept {
    return static_cast<float>((later - earlier) / static_cast<double>(seconds));
}

/// Fills a replay seat's spent rates from the recording's running totals.
///
/// Produced and requested stay on the player, where playback put them. The
/// first sample only remembers the totals. A later sample, once any total or
/// store has changed, sets spent from how far produced grew, less wasted,
/// less the change in the store. A negative spent is 0. The player's own
/// per-second fields are left as playback set them.
///
/// @param seat the replay seat
/// @param match the match
void sample_replay_economy(Seat& seat, match_runtime::Match& match) {
    if (!seat.replay_seat || seat.player >= OA_PLAYER_COUNT)
        return;
    const oa::Player& record = match.state().game.players[seat.player];
    const uint32_t tick = match.state().game.tick;
    ReplayEconomy& rates = seat.replay_economy;
    if (!rates.sampled) {
        rates.sampled = true;
        rates.tick = tick;
        rates.energy_produced_total = record.energy_produced_total;
        rates.energy_requested_total = record.energy_requested_total;
        rates.energy_wasted_total = record.energy_wasted_total;
        rates.metal_produced_total = record.metal_produced_total;
        rates.metal_requested_total = record.metal_requested_total;
        rates.metal_wasted_total = record.metal_wasted_total;
        rates.energy = record.energy;
        rates.metal = record.metal;
        return;
    }
    const bool same = rates.energy_produced_total == record.energy_produced_total &&
                      rates.energy_requested_total == record.energy_requested_total &&
                      rates.energy_wasted_total == record.energy_wasted_total &&
                      rates.metal_produced_total == record.metal_produced_total &&
                      rates.metal_requested_total == record.metal_requested_total &&
                      rates.metal_wasted_total == record.metal_wasted_total &&
                      rates.energy == record.energy && rates.metal == record.metal;
    if (same || tick <= rates.tick)
        return;
    const float seconds =
        static_cast<float>(tick - rates.tick) / static_cast<float>(replay_ticks_per_second);
    if (!(seconds > 0.0F))
        return;
    const float energy_produced =
        per_second(record.energy_produced_total, rates.energy_produced_total, seconds);
    const float energy_wasted =
        per_second(record.energy_wasted_total, rates.energy_wasted_total, seconds);
    const float energy_store = (record.energy - rates.energy) / seconds;
    float energy_spent = energy_produced - energy_wasted - energy_store;
    if (!(energy_spent > 0.0F))
        energy_spent = 0.0F;
    rates.energy_spent = energy_spent;
    const float metal_produced =
        per_second(record.metal_produced_total, rates.metal_produced_total, seconds);
    const float metal_wasted =
        per_second(record.metal_wasted_total, rates.metal_wasted_total, seconds);
    const float metal_store = (record.metal - rates.metal) / seconds;
    float metal_spent = metal_produced - metal_wasted - metal_store;
    if (!(metal_spent > 0.0F))
        metal_spent = 0.0F;
    rates.metal_spent = metal_spent;
    rates.tick = tick;
    rates.energy_produced_total = record.energy_produced_total;
    rates.energy_requested_total = record.energy_requested_total;
    rates.energy_wasted_total = record.energy_wasted_total;
    rates.metal_produced_total = record.metal_produced_total;
    rates.metal_requested_total = record.metal_requested_total;
    rates.metal_wasted_total = record.metal_wasted_total;
    rates.energy = record.energy;
    rates.metal = record.metal;
}

/// A replay seat's turn: the same delivery as a computer seat's. The match does
/// not read what it returns. The economy rates are taken first, from the totals
/// this tick's records have already stored.
bool watch_turn(void* context, match_runtime::Match& match, uint8_t player) {
    if (context != nullptr)
        sample_replay_economy(*static_cast<Seat*>(context), match);
    return deliver_turn(context, match, player);
}

} // namespace

bool build_networks(Seat& seat, const SeatSpec& spec, SeatOutcome& outcome) {
    if (spec.networks.empty())
        return true;
    namespace neural = oa::data::neural;
    namespace oann = oa::formats::oann;
    try {
        auto held = std::make_unique<neural::NetworkSet>(neural::max_brain_network_bytes);
        std::size_t planned = 0;
        for (const NetworkFile& network : spec.networks) {
            const PackageFile* file = find_file(spec, network.path);
            if (file == nullptr) {
                outcome.result = SeatResult::refused;
                write_parts(outcome.reason, network.path, " is not among the package files", {});
                return false;
            }
            oann::Problem problem;
            const std::optional<oann::Model> model = oann::read(file->bytes, problem);
            if (!model)
                return refuse_network(outcome, network.id, problem.message);
            const std::size_t bytes = neural::Network::memory_bytes_of(*model);
            if (bytes > neural::max_brain_network_bytes ||
                planned > neural::max_brain_network_bytes - bytes) {
                uint64_t would = static_cast<uint64_t>(planned);
                const uint64_t more = static_cast<uint64_t>(bytes);
                if (would > ~uint64_t{0} - more)
                    would = ~uint64_t{0};
                else
                    would += more;
                char detail[160];
                std::snprintf(
                    detail,
                    sizeof detail,
                    "networks would take %llu bytes; a brain may hold %llu",
                    static_cast<unsigned long long>(would),
                    static_cast<unsigned long long>(neural::max_brain_network_bytes)
                );
                return refuse_network(outcome, network.id, detail);
            }
            planned += bytes;
            std::optional<neural::Network> built = neural::Network::build(*model, problem);
            if (!built)
                return refuse_network(outcome, network.id, problem.message);
            if (!held->add(network.id, std::move(*built), problem))
                return refuse_network(outcome, network.id, problem.message);
        }
        seat.networks = std::move(held);
    } catch (const std::exception&) {
        write_reason(outcome.reason, "the seat could not be stored");
        outcome.result = SeatResult::failed;
        return false;
    }
    return true;
}

bool package_acceptable(const SeatSpec& spec, SeatOutcome& outcome) {
    return texts_fit(spec, outcome) && entry_present(spec, outcome) &&
           networks_match(spec, outcome);
}

bool copy_spec_into(Seat& seat, const SeatSpec& spec) {
    return copy_seat(seat, spec);
}

bool open_and_fit(Seat& seat, const SeatSpec& spec, SeatOutcome& outcome) {
    try {
        script_host::OpenOptions options;
        options.package_id = spec.id;
        options.profile = brain_profile(seat, spec.bank);
        options.sources = seat.sources.hooks();
        uint32_t match_seed = 0;
        if (seat.match != nullptr)
            match_seed = seat.match->random_seed();
        options.random_seed = brain_random_seed(match_seed, seat.player, spec.id, spec.version);
        note_classic(seat, spec);
        script_host::ScriptError error;
        auto opened = script_host::Sandbox::open(options, error);
        if (!opened) {
            fail_sandbox_host(outcome, seat, error);
            return false;
        }
        seat.sandbox = std::move(*opened);

        LoadBox loaded;
        loaded.seat = &seat;
        loaded.status = 1;
        script_host::CallHooks load_hooks;
        load_hooks.context = &loaded;
        load_hooks.read = read_entry;
        outcome.load_ran = true;
        if (!seat.sandbox->run_file(spec.entry, "load", &load_hooks, error)) {
            outcome.load_instructions = seat.sandbox->instructions_used();
            note_call_instructions(seat);
            fail_sandbox_host(outcome, seat, error);
            return false;
        }
        outcome.load_instructions = seat.sandbox->instructions_used();
        note_call_instructions(seat);
        note_prints(seat);
        if (loaded.status == 1) {
            std::array<char, 256> message{};
            write_parts(message, spec.entry, " must return a table of hooks", {});
            fail_sandbox_text(outcome, seat, "load", spec.entry, message.data());
            return false;
        }
        if (loaded.status == 2) {
            const char* hook = loaded.hook != nullptr ? loaded.hook : "hook";
            std::array<char, 256> prefix{};
            write_parts(prefix, spec.entry, ": ", hook);
            std::array<char, 256> message{};
            write_parts(message, prefix.data(), " must be a function", {});
            fail_sandbox_text(outcome, seat, "load", spec.entry, message.data());
            return false;
        }

        if (seat.has_fits && !seat.shadow) {
            log_begin_turn(seat, seat.opening_tick, true);
            log_call(seat, "fits", nullptr, 0);

            struct EndLog {
                Seat& held;

                ~EndLog() { log_end_turn(held); }
            } end_log{seat};

            FitsBox fits;
            fits.seat = &seat;
            fits.status = 2;
            script_host::CallHooks fit_hooks;
            fit_hooks.context = &fits;
            fit_hooks.push = push_fits;
            fit_hooks.read = read_fits;
            outcome.fits_ran = true;
            if (!seat.sandbox->call("fits", fit_hooks, error)) {
                outcome.fits_instructions = seat.sandbox->instructions_used();
                note_call_instructions(seat);
                fail_sandbox_host(outcome, seat, error);
                return false;
            }
            outcome.fits_instructions = seat.sandbox->instructions_used();
            note_call_instructions(seat);
            if (fits.status == 1) {
                note_prints(seat);
                outcome.result = SeatResult::does_not_fit;
                write_reason(outcome.reason, fits.reason);
                seat.sandbox.reset();
                return false;
            }
            if (fits.status != 0) {
                fail_sandbox_text(
                    outcome, seat, "fits", spec.entry, "fits must return true or a reason"
                );
                return false;
            }
            note_prints(seat);
        }
    } catch (const std::exception&) {
        write_reason(outcome.reason, "the seat could not be stored");
        outcome.result = SeatResult::failed;
        note_prints(seat);
        seat.sandbox.reset();
        return false;
    }
    return true;
}

void copy_sections(char* out, std::string_view text) noexcept {
    const std::size_t count = text.size() < 255 ? text.size() : 255;
    for (std::size_t index = 0; index < count; ++index)
        out[index] = text[index];
    out[count] = '\0';
}

bool brain_seated(const match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return false;
    return match.seat_hooks(player).play == play_turn;
}

bool replay_brain_seated(const match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return false;
    return match.seat_hooks(player).play == watch_turn;
}

uint64_t seat_instructions(const match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return 0;
    const auto& state = match.seat_state();
    if (!state)
        return 0;
    const auto* brains = static_cast<const Brains*>(state.get());
    return brains->instructions[player];
}

SeatDebt seat_debt(const match_runtime::Match& match, uint8_t player) noexcept {
    SeatDebt debt;
    if (player >= OA_PLAYER_COUNT)
        return debt;
    const auto& state = match.seat_state();
    if (!state)
        return debt;
    const auto* brains = static_cast<const Brains*>(state.get());
    const Seat* seat = brains->seats[player].get();
    if (seat == nullptr || !seat->sandbox.has_value())
        return debt;
    debt.instructions = seat->sandbox->bank_debt();
    debt.time = seat->sandbox->bank_time_debt();
    debt.resting = seat->sandbox->bank_resting();
    debt.cut_turns = seat->cut_turns;
    debt.rested_turns = seat->rested_turns;
    return debt;
}

SeatOrders seat_orders(const match_runtime::Match& match, uint8_t player) noexcept {
    SeatOrders orders;
    if (player >= OA_PLAYER_COUNT)
        return orders;
    const auto& state = match.seat_state();
    if (!state)
        return orders;
    const auto* brains = static_cast<const Brains*>(state.get());
    const Seat* seat = brains->seats[player].get();
    if (seat == nullptr || seat->shadow)
        return orders;
    const OrderTally& tally = seat->match_orders;
    orders.given = tally.given;
    orders.not_own = tally.not_own;
    orders.dead = tally.dead;
    orders.not_seen = tally.not_seen;
    orders.not_buildable = tally.not_buildable;
    orders.over_limit = tally.over_limit;
    orders.by_engine = tally.by_engine;
    orders.replay = tally.replay;
    return orders;
}

void note_call_instructions(Seat& seat) noexcept {
    if (seat.match == nullptr || !seat.sandbox.has_value() || seat.player >= OA_PLAYER_COUNT)
        return;
    const auto& state = seat.match->seat_state();
    if (!state)
        return;
    auto* brains = static_cast<Brains*>(state.get());
    const uint64_t used = seat.sandbox->instructions_used();
    uint64_t& total = brains->instructions[seat.player];
    if (used > UINT64_MAX - total)
        total = UINT64_MAX;
    else
        total += used;
}

script_host::Sandbox* seat_sandbox(match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return nullptr;
    auto& state = match.seat_state();
    if (!state)
        return nullptr;
    auto* brains = static_cast<Brains*>(state.get());
    Seat* seat = brains->seats[player].get();
    if (seat == nullptr || !seat->sandbox.has_value())
        return nullptr;
    return &seat->sandbox.value();
}

namespace {

/// What a reloaded seat keeps of the seat it replaces.
struct KeptSeat {
    OrderTally orders{};                       ///< its orders and refusals over the match
    match_runtime::SetUpRecord setup{};        ///< the built-in player's set-up draws
    bool setup_ready{};                        ///< `setup` holds the seat's record
    match_runtime::SharedRandom setup_copy{1}; ///< the stream at the set-up record
    bool handed_over{};                        ///< made after the built-in set-up
};

/// Seats a brain, as seat_brain does, logging its load at a tick and
/// keeping what a reload keeps of the seat before it.
///
/// @param match the match
/// @param spec the package, the level and the options
/// @param tick the tick its fits and start are logged at
/// @param kept what the seat before it keeps; null for a new seat
/// @param replay true for a replay seat beside a recorded player, which needs a
///     mirrored player, keeps nothing and is never a comparison shadow
/// @return seated, refused, failed or does not fit
SeatOutcome seat_brain_at(
    match_runtime::Match& match,
    const SeatSpec& spec,
    uint32_t tick,
    const KeptSeat* kept,
    bool replay
);

} // namespace

SeatOutcome seat_brain(match_runtime::Match& match, const SeatSpec& spec) {
    return seat_brain_at(match, spec, 0, nullptr, false);
}

SeatOutcome seat_replay_brain(match_runtime::Match& match, const SeatSpec& spec) {
    // Opening the sandbox keeps the player's radar picture, and seating
    // starts the match's watch. A replay seat that is not seated leaves the
    // picture as it found it and the player unwatched.
    const bool watched = spec.player < OA_PLAYER_COUNT && match.player_watched(spec.player);
    const bool kept_before =
        spec.player < OA_PLAYER_COUNT && match.player_contacts_kept(spec.player);
    SeatOutcome outcome = seat_brain_at(match, spec, 0, nullptr, true);
    if (outcome.result != SeatResult::seated && spec.player < OA_PLAYER_COUNT) {
        if (!kept_before)
            match.keep_player_contacts(spec.player, false);
        if (!watched)
            match.watch_player(spec.player, false);
    }
    return outcome;
}

ReloadOutcome reload_brain(match_runtime::Match& match, const SeatSpec& spec) {
    ReloadOutcome outcome;
    outcome.seated.result = SeatResult::failed;
    if (spec.player >= OA_PLAYER_COUNT) {
        refuse(outcome.seated, "the player is outside 0 to 9");
        return outcome;
    }
    auto& state = match.seat_state();
    Brains* brains = state ? static_cast<Brains*>(state.get()) : nullptr;
    Seat* old = brains != nullptr ? brains->seats[spec.player].get() : nullptr;
    if (spec.shadow || (old != nullptr && old->shadow)) {
        refuse(outcome.seated, "a shadow seat is not reloaded");
        return outcome;
    }
    if (old != nullptr && old->replay_seat) {
        refuse(outcome.seated, "a replay seat is not reloaded");
        return outcome;
    }
    // The running code's state, as a saved game would keep it.
    script_host::PlainData saved;
    if (old != nullptr && old->sandbox.has_value() && brain_seated(match, spec.player)) {
        SaveHooks hooks;
        hooks.context = &saved;
        hooks.accept = [](void* context, std::span<const uint8_t> bytes) {
            std::ignore = static_cast<script_host::PlainData*>(context)->assign(bytes);
        };
        outcome.saved = save_brain_state(match, spec.player, hooks);
        if (outcome.saved != SaveOutcome::stored)
            saved.clear();
    }
    KeptSeat kept;
    const bool keeps = old != nullptr;
    if (keeps) {
        kept.orders = old->match_orders;
        kept.setup = old->setup;
        kept.setup_ready = old->setup_ready;
        kept.setup_copy = old->setup_copy;
        kept.handed_over = old->handed_over;
        // The old seat goes: its hooks first, so the turn after this one is
        // the new code's or the built-in player's.
        match.set_seat_hooks(spec.player, {});
        note_prints(*old);
        close_seat(*brains, spec.player);
    } else if (match.seat_hooks(spec.player).play != nullptr) {
        refuse(outcome.seated, "the seat already has a brain");
        return outcome;
    }
    SeatSpec fresh = spec;
    fresh.saved = saved.bytes();
    outcome.saved_bytes = fresh.saved.size();
    outcome.seated =
        seat_brain_at(match, fresh, match.state().game.tick, keeps ? &kept : nullptr, false);
    return outcome;
}

namespace {

SeatOutcome seat_brain_at(
    match_runtime::Match& match,
    const SeatSpec& spec,
    uint32_t tick,
    const KeptSeat* kept,
    bool replay
) {
    SeatOutcome outcome;
    outcome.result = SeatResult::failed;
    if (!player_ready(match, spec, outcome, replay) || !package_acceptable(spec, outcome))
        return outcome;
    // A replay seat is never a comparison shadow and
    // starts with no saved state.
    const bool compare = spec.shadow && !replay;

    Brains* brains = brains_from(match, outcome);
    if (brains == nullptr)
        return outcome;

    std::unique_ptr<Seat> created;
    try {
        created = std::make_unique<Seat>();
    } catch (const std::bad_alloc&) {
        write_reason(outcome.reason, "the seat could not be stored");
        return outcome;
    }
    if (!copy_spec_into(*created, spec)) {
        write_reason(outcome.reason, "the seat could not be stored");
        return outcome;
    }
    const uint8_t player = spec.player;
    created->match = &match;
    created->facts = &brains->facts;
    created->shadow = compare;
    created->replay_seat = replay;
    if (compare)
        copy_sections(created->shadow_sections, spec.shadow_sections);
    brains->seats[player] = std::move(created);
    Seat& seat = *brains->seats[player];
    seat.match = &match;
    const auto& computer_slot = match.computer_player_state();
    if (computer_slot && !replay) {
        const auto* computer_players =
            static_cast<const sim::ai::ComputerPlayers*>(computer_slot.get());
        seat.handed_over = computer_players->initialized != 0;
    }
    seat.opening_tick = tick;
    if (kept != nullptr) {
        seat.match_orders = kept->orders;
        seat.setup = kept->setup;
        seat.setup_ready = kept->setup_ready;
        seat.setup_copy = kept->setup_copy;
        seat.handed_over = kept->handed_over;
    }
    if (compare)
        shadow_attach(seat, shadow_section_mask(seat.shadow_sections));
    else
        seat.calls = seat_calls_for_match(match);
    if (compare && seat.shadow_body == nullptr) {
        write_reason(outcome.reason, "the seat could not be stored");
        close_seat(*brains, player);
        return outcome;
    }
    log_arm_seat(seat);

    // The match keeps a replay seat's player's sight and sightings from
    // before the load, so `fits` and `start` read them too.
    if (replay) {
        try {
            match.watch_player(player, true);
        } catch (const std::exception&) {
            write_reason(outcome.reason, "the seat could not be stored");
            close_seat(*brains, player);
            return outcome;
        }
    }

    if (!build_networks(seat, spec, outcome)) {
        close_seat(*brains, player);
        return outcome;
    }

    if (!open_and_fit(seat, spec, outcome)) {
        close_seat(*brains, player);
        return outcome;
    }

    try {
        script_host::ScriptError error;
        if (seat.has_start && !seat.shadow) {
            log_begin_turn(seat, seat.opening_tick, true);
            log_call(seat, "start", nullptr, 0);

            struct EndLog {
                Seat* held;

                ~EndLog() {
                    if (held != nullptr)
                        log_end_turn(*held);
                }
            } end_log{&seat};

            StartBox starting;
            starting.seat = &seat;
            if (!replay) {
                starting.saved = spec.saved.data();
                starting.saved_count = spec.saved.size();
            }
            script_host::CallHooks start_hooks;
            start_hooks.context = &starting;
            start_hooks.push = push_start;
            outcome.start_ran = true;
            if (!seat.sandbox->call("start", start_hooks, error)) {
                outcome.start_instructions = seat.sandbox->instructions_used();
                note_call_instructions(seat);
                // Failing closes the seat, so its prints and its log turn
                // are handed over first.
                note_prints(seat);
                log_end_turn(seat);
                end_log.held = nullptr;
                fail_host(outcome, *brains, player, error);
                return outcome;
            }
            outcome.start_instructions = seat.sandbox->instructions_used();
            note_call_instructions(seat);
            note_prints(seat);
        }

        if (!seat.shadow && !seat.replay_seat) {
            const auto host = sim::ai::match_computer_host(match);
            sim::ai::computer_players_set_difficulty(
                sim::ai::match_computer_players(match), player, spec.difficulty, &host
            );
        }
    } catch (const std::exception&) {
        write_reason(outcome.reason, "the seat could not be stored");
        outcome.result = SeatResult::failed;
        note_prints(seat);
        close_seat(*brains, player);
        return outcome;
    }

    match_runtime::SeatHooks hooks;
    hooks.context = brains->seats[player].get();
    if (seat.replay_seat) {
        hooks.play = watch_turn;
    } else if (seat.shadow) {
        hooks.play = shadow_play;
        hooks.set_up = shadow_set_up;
    } else {
        hooks.play = play_turn;
        hooks.set_up = playing_set_up;
    }
    match.set_seat_hooks(player, hooks);
    ensure_listener(*brains, match);
    outcome.result = SeatResult::seated;
    return outcome;
}

} // namespace

void set_match_game_facts(match_runtime::Match& match, oa::data::brain_facts::GameFacts facts) {
    SeatOutcome outcome;
    outcome.result = SeatResult::failed;
    Brains* brains = brains_from(match, outcome);
    if (brains == nullptr)
        return;
    brains->facts = std::move(facts);
}

void publish_match_starts(
    match_runtime::Match& match,
    oa::data::brain_facts::StartRule rule,
    std::span<const oa::data::brain_facts::MapStart> starts,
    const std::array<int16_t, OA_PLAYER_COUNT>& player_start
) {
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    if (brains == nullptr)
        return;
    brains->facts.starts = rule;
    brains->facts.map_starts.assign(starts.begin(), starts.end());
    brains->facts.player_start = player_start;
    if (rule == oa::data::brain_facts::StartRule::unknown)
        return;
    const char* text = rule == oa::data::brain_facts::StartRule::fixed ? "fixed" : "random";
    for (const std::unique_ptr<Seat>& seat : brains->seats) {
        if (seat == nullptr || !seat->sandbox.has_value())
            continue;
        lua_State* state = seat->sandbox->state();
        if (state == nullptr)
            continue;
        lua_pushlstring(state, text, std::strlen(text));
        set_game_field(state, *seat, "starts");
    }
}

void note_replay_birth(match_runtime::Match& match, uint16_t slot, bool complete) {
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    if (brains == nullptr)
        return;
    if (!complete && !brains->born_complete)
        return;
    try {
        if (!brains->born_complete) {
            uint32_t count = match.state().unit_slot_count;
            if (count <= slot)
                count = static_cast<uint32_t>(slot) + 1U;
            brains->born_complete = std::make_unique<uint8_t[]>(count);
            brains->born_complete_count = count;
        }
        if (slot < brains->born_complete_count)
            brains->born_complete[slot] =
                complete ? static_cast<uint8_t>(1) : static_cast<uint8_t>(0);
    } catch (const std::exception&) {
    }
}

void note_replay_commander_start(
    match_runtime::Match& match, uint8_t player, int32_t x, int32_t z
) {
    if (player >= OA_PLAYER_COUNT)
        return;
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    // A live match publishes its own starts and never sets this. Noting a
    // commander there would fill a start the live rules left empty.
    if (brains == nullptr || !brains->replay_starts || brains->facts.map_starts.empty())
        return;
    int32_t best_index = -1;
    uint64_t best_distance = ~uint64_t{0};
    const int64_t across = static_cast<int64_t>(x) >> 16;
    const int64_t down = static_cast<int64_t>(z) >> 16;
    for (const oa::data::brain_facts::MapStart& marker : brains->facts.map_starts) {
        const int64_t dx = static_cast<int64_t>(marker.x) - across;
        const int64_t dz = static_cast<int64_t>(marker.z) - down;
        const uint64_t distance = static_cast<uint64_t>(dx * dx) + static_cast<uint64_t>(dz * dz);
        if (best_index < 0 || distance < best_distance ||
            (distance == best_distance && marker.index < best_index)) {
            best_distance = distance;
            best_index = marker.index;
        }
    }
    if (best_index < 0 || best_index > 32767)
        return;
    const auto nearest = static_cast<int16_t>(best_index);
    // Only the first create is read. A start published before it is checked,
    // and a commander on another start replaces that one. A later commander
    // does not move it or count again.
    if (brains->commander_noted[player] != 0)
        return;
    brains->commander_noted[player] = 1;
    if (brains->facts.player_start[player] >= 0) {
        if (brains->facts.player_start[player] != nearest) {
            ++brains->start_disagreements;
            brains->facts.player_start[player] = nearest;
        }
        return;
    }
    brains->facts.player_start[player] = nearest;
}

uint32_t replay_start_disagreements(const match_runtime::Match& match) noexcept {
    const auto& held = match.seat_state();
    if (!held)
        return 0;
    const auto* brains = static_cast<const Brains*>(held.get());
    if (brains == nullptr)
        return 0;
    return brains->start_disagreements;
}

void publish_replay_start_list(
    match_runtime::Match& match,
    oa::data::brain_facts::StartRule rule,
    std::span<const oa::data::brain_facts::MapStart> starts,
    const std::array<int16_t, OA_PLAYER_COUNT>& dealt
) {
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    if (brains == nullptr || !brains->facts.map_starts.empty() || starts.empty())
        return;
    brains->replay_starts = true;
    std::array<int16_t, OA_PLAYER_COUNT> placed{};
    placed.fill(-1);
    if (rule == oa::data::brain_facts::StartRule::fixed) {
        for (std::size_t player = 0; player < placed.size(); ++player) {
            const int16_t index = dealt[player];
            if (index >= 0)
                placed[player] = index;
        }
    }
    publish_match_starts(match, rule, starts, placed);
}

bool replay_slot_born_complete(const match_runtime::Match& match, uint16_t slot) noexcept {
    const auto& held = match.seat_state();
    if (!held)
        return false;
    const auto* brains = static_cast<const Brains*>(held.get());
    if (brains == nullptr || slot >= brains->born_complete_count || !brains->born_complete)
        return false;
    return brains->born_complete[slot] != 0;
}

struct ToolSeat::Body {
    // The seat points into this storage, so the rows outlive the seat.
    std::unique_ptr<oa::data::unit_definitions::UnitDefinition[]> definitions;
    oa::data::brain_facts::GameFacts facts{};
    SeatOutcome outcome{};
    Seat seat;
};

namespace {

int tool_noop(lua_State*) {
    return 0;
}

struct ToolTick {
    Seat* seat{};
    uint32_t turn{};
};

int push_tool_tick(void* context, lua_State* state) {
    auto* box = static_cast<ToolTick*>(context);
    lua_rawgeti(state, LUA_REGISTRYINDEX, box->seat->hooks_ref);
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_pushcfunction(state, tool_noop);
        return 0;
    }
    lua_getfield(state, -1, "onTick");
    lua_remove(state, -2);
    if (lua_type(state, -1) != LUA_TFUNCTION) {
        lua_pop(state, 1);
        lua_pushcfunction(state, tool_noop);
        return 0;
    }
    lua_pushinteger(state, static_cast<lua_Integer>(box->turn));
    return 1;
}

struct ToolWork {
    Seat* seat{};
    void* context{};
    void (*work)(void*, lua_State*){};
};

void run_tool_work(void* context, lua_State* state) {
    auto* box = static_cast<ToolWork*>(context);
    const int base = lua_gettop(state);
    lua_rawgeti(state, LUA_REGISTRYINDEX, box->seat->hooks_ref);
    if (lua_type(state, -1) == LUA_TTABLE)
        lua_getfield(state, -1, "seat");
    else
        lua_pushnil(state);
    if (box->work != nullptr)
        box->work(box->context, state);
    lua_settop(state, base);
}

void note_open_failure(const SeatOutcome& outcome, script_host::ScriptError& error) {
    if (outcome.error.kind != script_host::ErrorKind::none) {
        error = outcome.error;
        return;
    }
    error = {};
    error.kind = script_host::ErrorKind::runtime;
    error.phase = "open";
    error.message = outcome.reason.data();
}

} // namespace

ToolSeat::ToolSeat() = default;

ToolSeat::~ToolSeat() = default;

ToolSeat::ToolSeat(ToolSeat&&) noexcept = default;

ToolSeat& ToolSeat::operator=(ToolSeat&&) noexcept = default;

std::optional<ToolSeat> ToolSeat::open(const ToolSeatSpec& spec, script_host::ScriptError& error) {
    std::unique_ptr<Body> created;
    try {
        created = std::make_unique<Body>();
    } catch (const std::bad_alloc&) {
        error = {};
        error.kind = script_host::ErrorKind::runtime;
        error.phase = "open";
        error.message = "the seat could not be stored";
        return std::nullopt;
    }
    std::size_t definition_count = 0;
    if (spec.definitions != nullptr && spec.definition_count > 0) {
        try {
            created->definitions = std::make_unique<oa::data::unit_definitions::UnitDefinition[]>(
                spec.definition_count
            );
            for (std::size_t index = 0; index < spec.definition_count; ++index)
                created->definitions[index] = spec.definitions[index];
            definition_count = spec.definition_count;
        } catch (const std::bad_alloc&) {
            error = {};
            error.kind = script_host::ErrorKind::runtime;
            error.phase = "open";
            error.message = "the seat could not be stored";
            return std::nullopt;
        }
    }
    try {
        created->facts = spec.facts;
    } catch (const std::bad_alloc&) {
        error = {};
        error.kind = script_host::ErrorKind::runtime;
        error.phase = "open";
        error.message = "the seat could not be stored";
        return std::nullopt;
    }
    Seat& held = created->seat;
    held.facts = &created->facts;
    held.plain_definitions = created->definitions.get();
    held.plain_definition_count = definition_count;
    held.match = nullptr;
    if (!copy_spec_into(held, spec.spec)) {
        error = {};
        error.kind = script_host::ErrorKind::runtime;
        error.phase = "open";
        error.message = "the seat could not be stored";
        return std::nullopt;
    }
    held.calls = spec.calls;
    held.match = nullptr;
    if (spec.setup != nullptr) {
        held.setup = *spec.setup;
        held.setup_ready = true;
        held.setup_copy.restore(spec.setup->stream_state);
        held.setup_cursor = 0;
        held.handed_over = spec.setup->handed_over;
    }
    SeatOutcome& outcome = created->outcome;
    if (!package_acceptable(spec.spec, outcome) || !build_networks(held, spec.spec, outcome)) {
        note_open_failure(outcome, error);
        return std::nullopt;
    }
    if (!open_and_fit(held, spec.spec, outcome)) {
        note_open_failure(outcome, error);
        return std::nullopt;
    }
    if (held.has_start && !held.shadow) {
        StartBox starting;
        starting.seat = &held;
        starting.saved = spec.spec.saved.data();
        starting.saved_count = spec.spec.saved.size();
        script_host::CallHooks start_hooks;
        start_hooks.context = &starting;
        start_hooks.push = push_start;
        outcome.start_ran = true;
        if (!held.sandbox->call("start", start_hooks, error)) {
            outcome.start_instructions = held.sandbox->instructions_used();
            outcome.result = SeatResult::failed;
            outcome.error = error;
            return std::nullopt;
        }
        outcome.start_instructions = held.sandbox->instructions_used();
    }
    outcome.result = SeatResult::seated;
    ToolSeat tool;
    tool.body = std::move(created);
    return tool;
}

ToolTurn ToolSeat::tick(uint32_t turn, script_host::ScriptError& error) {
    if (body == nullptr || !body->seat.sandbox.has_value())
        return ToolTurn::failed;
    Seat& held = body->seat;
    held.sandbox->refill_bank();
    if (held.sandbox->bank_resting()) {
        held.sandbox->rest_bank();
        return ToolTurn::rested;
    }
    begin_order_turn(held);
    if (held.calls.host.world != nullptr)
        held.calls.host.world->game.tick = turn;
    ToolTick box;
    box.seat = &held;
    box.turn = turn;
    script_host::CallHooks call;
    call.context = &box;
    call.push = push_tool_tick;
    switch (held.sandbox->call_banked("tick", call, error)) {
    case script_host::BankedEnd::finished:
        return ToolTurn::played;
    case script_host::BankedEnd::cut:
        return ToolTurn::cut;
    default:
        return ToolTurn::failed;
    }
}

bool ToolSeat::classic() const noexcept {
    return body != nullptr && body->seat.classic;
}

const SeatOutcome& ToolSeat::outcome() const noexcept {
    if (body == nullptr) {
        static const SeatOutcome empty{};
        return empty;
    }
    return body->outcome;
}

script_host::Sandbox* ToolSeat::sandbox() noexcept {
    if (body == nullptr || !body->seat.sandbox.has_value())
        return nullptr;
    return &body->seat.sandbox.value();
}

bool ToolSeat::with_seat(
    void* context, void (*work)(void* context, lua_State* state), script_host::ScriptError& error
) {
    if (body == nullptr || !body->seat.sandbox.has_value())
        return false;
    ToolWork box;
    box.seat = &body->seat;
    box.context = context;
    box.work = work;
    return body->seat.sandbox->run_host("seat", &box, run_tool_work, error);
}

bool ToolSeat::host(
    std::string_view phase,
    void* context,
    void (*work)(void* context, lua_State* state),
    script_host::ScriptError& error
) {
    if (body == nullptr || !body->seat.sandbox.has_value())
        return false;
    return body->seat.sandbox->run_host(phase, context, work, error);
}

} // namespace oa::sim::brains
