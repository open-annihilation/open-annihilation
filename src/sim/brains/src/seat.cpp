// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seats one brain: the package's bytes are copied, every network's digest is
// checked, each network is built, then the entry, fits and start run. A
// failure removes the seat and installs no hooks. A reload saves the running
// brain's state, closes its seat and seats new code the same way.

#include "oa/sim/brains/detail/internal.hpp"

#include "oa/sim/brains/detail/lua_game.hpp"
#include "oa/sim/brains/detail/orders.hpp"

#include "oa/data/neural/network.hpp"
#include "oa/data/script_host/plain_data.hpp"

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

Seat::Seat() {
    // A load check has no world, but the two stores still have names.
    hooks.resources = [](void*, ResourceAmount* out, int32_t room) {
        if (room < 2)
            return 0;
        out[0].name = "metal";
        out[1].name = "energy";
        return 2;
    };
}

Seat::~Seat() {
    delete[] incoming.items;
    delete[] delivering.items;
    std::free(log_text);
    log_text = nullptr;
    hooks.release(*this);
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

} // namespace

bool refuse(SeatOutcome& outcome, std::string_view text) {
    outcome.result = SeatResult::refused;
    write_reason(outcome.reason, text);
    return false;
}

namespace {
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
    if (difficulty == 0)
        return "easy";
    if (difficulty == 2)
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

void fail_sandbox_host(SeatOutcome& outcome, Seat& seat, const script_host::ScriptError& error) {
    outcome.result = SeatResult::failed;
    outcome.error = error;
    seat.hooks.prints(seat);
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
    seat.hooks.prints(seat);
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

} // namespace

int push_seat_start(void* context, lua_State* state) {
    auto* box = static_cast<SeatStart*>(context);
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
        const uint32_t match_seed = seat.hooks.seed;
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
            seat.hooks.instructions(seat);
            fail_sandbox_host(outcome, seat, error);
            return false;
        }
        outcome.load_instructions = seat.sandbox->instructions_used();
        seat.hooks.instructions(seat);
        seat.hooks.prints(seat);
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
            seat.hooks.begin_turn(seat, seat.opening_tick, true);
            seat.hooks.call(seat, "fits", nullptr, 0);

            struct EndLog {
                Seat& held;

                ~EndLog() { held.hooks.end_turn(held); }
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
                seat.hooks.instructions(seat);
                fail_sandbox_host(outcome, seat, error);
                return false;
            }
            outcome.fits_instructions = seat.sandbox->instructions_used();
            seat.hooks.instructions(seat);
            if (fits.status == 1) {
                seat.hooks.prints(seat);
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
            seat.hooks.prints(seat);
        }
    } catch (const std::exception&) {
        write_reason(outcome.reason, "the seat could not be stored");
        outcome.result = SeatResult::failed;
        seat.hooks.prints(seat);
        seat.sandbox.reset();
        return false;
    }
    return true;
}

struct ToolSeat::Body {
    // The seat points into this storage, so the rows outlive the seat.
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
    const int64_t shown = box->turn;
    box->seat->hooks.call(*box->seat, "onTick", &shown, 1);
    lua_pushinteger(state, static_cast<lua_Integer>(box->turn));
    return 1;
}

void forward_tool_print(void* context, std::string_view line) {
    const auto& seat = *static_cast<const Seat*>(context);
    seat.tool_prints.printed(seat.tool_prints.context, seat.player, seat.tool_tick, line);
}

/// Points a tool seat's log and printed lines at the hooks its spec gave.
void bind_tool_streams(Seat& seat, const ToolSeatSpec& spec) noexcept {
    seat.tool_log = spec.log;
    seat.tool_prints = spec.prints;
    seat.tool_tick = spec.opening_tick;
    seat.opening_tick = spec.opening_tick;
    if (spec.log.lines != nullptr || spec.log.sample != nullptr) {
        seat.hooks.log = [](const Seat& held) { return held.tool_log; };
        seat.hooks.begin_turn = log_begin_turn;
        seat.hooks.end_turn = log_end_turn;
        seat.hooks.call = log_call;
        seat.hooks.debug = log_debug;
        seat.hooks.pause = log_pause;
        seat.hooks.integer = log_own_integer;
        seat.hooks.floating = log_own_float;
        seat.hooks.order = log_played_order;
    }
    if (spec.prints.printed != nullptr)
        seat.hooks.prints = [](Seat& held) {
            if (held.sandbox)
                held.sandbox->drain_printed(&held, forward_tool_print);
        };
}

/// Hands over what a tool seat printed. A seat with nowhere to send its
/// lines keeps them in the sandbox, for a caller that reads them there.
void drain_tool_prints(Seat& seat) {
    if (seat.tool_prints.printed != nullptr)
        seat.hooks.prints(seat);
}

/// Ends a tool seat's logged turn, however the turn ends.
struct ToolTurnLog {
    Seat& seat;

    ~ToolTurnLog() {
        try {
            drain_tool_prints(seat);
        } catch (const std::exception&) {
            // A line that could not be handed over must not end the turn.
        }
        seat.hooks.end_turn(seat);
    }
};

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
    held.match = nullptr;
    if (!copy_spec_into(held, spec.spec)) {
        error = {};
        error.kind = script_host::ErrorKind::runtime;
        error.phase = "open";
        error.message = "the seat could not be stored";
        return std::nullopt;
    }
    held.hooks = spec.hooks;
    if (spec.bind)
        spec.bind(held, spec.binding);
    bind_tool_streams(held, spec);
    if (spec.replaces != nullptr && spec.replaces->body != nullptr) {
        const Seat& old = spec.replaces->body->seat;
        held.match_orders = old.match_orders;
        held.setup_ready = old.setup_ready;
        held.setup_copy = old.setup_copy;
    } else if (spec.setup_stream) {
        held.setup_ready = true;
        held.setup_copy = *spec.setup_stream;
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
        SeatStart starting;
        starting.seat = &held;
        starting.saved = spec.spec.saved.data();
        starting.saved_count = spec.spec.saved.size();
        script_host::CallHooks start_hooks;
        start_hooks.context = &starting;
        start_hooks.push = push_seat_start;
        outcome.start_ran = true;
        held.hooks.begin_turn(held, held.opening_tick, true);
        const ToolTurnLog turn_log{held};
        held.hooks.call(held, "start", nullptr, 0);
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
        ++held.rested_turns;
        return ToolTurn::rested;
    }
    held.tool_tick = turn;
    held.hooks.begin_turn(held, turn, true);
    const ToolTurnLog turn_log{held};
    begin_order_turn(held);
    held.hooks.set_tick(held.hooks.context, turn);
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
        ++held.cut_turns;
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

SaveOutcome ToolSeat::save(const SaveHooks& hooks, script_host::ScriptError& error) {
    if (body == nullptr || !body->seat.sandbox.has_value())
        return SaveOutcome::absent;
    return save_seat(body->seat, hooks, error);
}

SeatOrders ToolSeat::orders() const noexcept {
    return body != nullptr ? orders_of(body->seat) : SeatOrders{};
}

SeatDebt ToolSeat::debt() const noexcept {
    return body != nullptr ? debt_of(body->seat) : SeatDebt{};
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
