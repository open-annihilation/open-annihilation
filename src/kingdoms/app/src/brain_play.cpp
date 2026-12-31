// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seats Kingdoms brains through the shared host. Mana, the order queue, the
// sides and the monarchs are the calls this match supplies.
#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/app/brain_publish.hpp"
#include "brain_lab_seats.hpp"
#include "brain_library.hpp"
#include "classic_kingdoms.hpp"
#include "package_checks.hpp"

#include "oa/kingdoms/app/brain_order.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/sim/brains.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/app/brain_package.hpp"
#include "oa/base/text.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/brains/shadow.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

/// The words this game refuses a package with, and its rules. The folder of
/// a brain named by its path need not have the brain's id.
constexpr oa::app::PackagePolicy package_policy{
    .missing = "the brain folder could not be read",
    .unreadable = "the brain folder could not be read",
    .link = "a brain package cannot hold a symbolic link",
    .outside_path = "the brain folder could not be read",
    .too_large = "the brain package is larger than 128 MiB",
    .refuse_folder_link = true,
};

struct SeatView {
    BrainMatch* match{};
    uint8_t player{};
};

struct HeldSeat {
    SeatView view{};
    bool used{false};
    bool builtin{false};
    bool stopped{false};
    /// The seat's first turn has been logged, which only a match without a
    /// tick budget does.
    bool announced{false};
    uint32_t stopped_tick{};
    std::string stop_reason{};
    std::string id{};
    std::string name{};
    std::string version{};
    std::string level{};
    /// 0 easy, 1 medium, 2 hard. The report's built-in word is read from this.
    /// The original computer player has one profile and does not read it.
    int builtin_difficulty{2};
    int side{};
    std::string commander{};
    uint64_t instructions{};
    oa::sim::brains::TurnCosts costs{};
    oa::sim::brains::ToolSeat tool{};
    /// The code the seat plays, as it was read.
    std::shared_ptr<const oa::app::InstalledBrain> package{};
};

} // namespace

struct BrainMatch {
    KingdomsGame* game{};
    KingdomsUnit* units{};
    int unit_count{};
    const KingdomsUnitDef* defs{};
    int def_count{};
    KingdomsPlayerPool* pools{};
    int pool_count{};
    sim::orders::OrderQueueEnv* queue{};
    sim::orders::OrderPieceEnv* pieces{};
    std::span<const uint16_t> products{};
    const KingdomsPlayerInfo* info{};
    int info_count{};
    uint32_t seed{1};
    uint64_t ticks{};
    std::string map_name{};
    std::array<HeldSeat, OA_KINGDOMS_PLAYER_COUNT> seats{};
    uint8_t issuing{255};
    bool ended{false};
    uint32_t end_tick{};
    uint8_t winner{255};
    oa::app::BrainMatchEnd reason{oa::app::BrainMatchEnd::going};
    std::string read_name{};
    std::vector<uint16_t> menu_runs{};
    std::vector<oa::sim::brains::PublishedType> definitions{};
    std::array<std::vector<uint16_t>, OA_KINGDOMS_PLAYER_COUNT> seen_slots{};
    bool (*sees_unit)(void* context, uint8_t viewer, uint16_t slot){};
    void* sees_context{};
    int32_t map_cells_x{};
    int32_t map_cells_z{};
    int32_t map_world_x{};
    int32_t map_world_z{};
    const KingdomsWeapon* weapons{};
    int weapon_count{};
    void (*bind_extras)(
        void* context, uint8_t seat, bool full_awareness, BrainSeatExtras& extras
    ){};
    void* extras_context{};
    uint32_t (*draw)(void* context, uint32_t bound){};
    void (*section)(void* context, const char* name){};
    BrainSeating seating{BrainSeating::all};
    bool classic_calls{};
    /// What Brain Lab hears, and the code its replay seats. Null elsewhere.
    std::unique_ptr<const BrainLabSeating> lab{};
    /// The match as its brains are told of it, which a reload tells again.
    oa::data::brain_facts::GameFacts facts{};
    std::filesystem::path packages_folder{};
    /// The bank a test gives every brain, in place of the default.
    std::optional<oa::data::script_host::Bank> bank{};
};

namespace {

std::string packed_text(const char* text, int bytes) {
    std::string out;
    if (text == nullptr || bytes <= 0)
        return out;
    out.reserve(static_cast<std::size_t>(bytes));
    for (int index = 0; index < bytes && text[index] != '\0'; ++index)
        out.push_back(text[index]);
    return out;
}

const char* order_command(const char* name, bool flag) {
    if (name == nullptr)
        return nullptr;
    if (std::strcmp(name, "move") == 0)
        return "Move_Ground";
    if (std::strcmp(name, "patrol") == 0)
        return "Patrol";
    if (std::strcmp(name, "attack") == 0)
        return "Attack_Chase";
    if (std::strcmp(name, "attack_ground") == 0)
        return "Attack_NoMove";
    if (std::strcmp(name, "attack_point") == 0)
        return "Attack_NoMove";
    if (std::strcmp(name, "dgun") == 0)
        return "AttackSpecial";
    if (std::strcmp(name, "guard") == 0)
        return "Follow_Ground";
    if (std::strcmp(name, "stop") == 0)
        return "Stop";
    if (std::strcmp(name, "load") == 0)
        return "Ground_Pickup";
    if (std::strcmp(name, "unload") == 0)
        return "Ground_Unload";
    if (std::strcmp(name, "reclaim") == 0)
        return "Reclaim";
    if (std::strcmp(name, "repair") == 0)
        return "RepairUnit";
    if (std::strcmp(name, "help") == 0)
        return "HelpBuild";
    if (std::strcmp(name, "cloak") == 0)
        return flag ? "Cloak_On" : "Cloak_Off";
    if (std::strcmp(name, "activate") == 0)
        return flag ? "Activate" : "Deactivate";
    if (std::strcmp(name, "stance") == 0)
        return "Standing_UnitOrder";
    if (std::strcmp(name, "move_order") == 0)
        return "Standing_MoveOrder";
    if (std::strcmp(name, "fire_order") == 0)
        return "Standing_FireOrder";
    if (std::strcmp(name, "build") == 0)
        return "MobileBuild";
    if (std::strcmp(name, "queue") == 0)
        return "BuildingBuild";
    if (std::strcmp(name, "requeue") == 0)
        return "BuildingBuild";
    if (std::strcmp(name, "self_destruct") == 0)
        return "SelfDestruct";
    if (std::strcmp(name, "spell") == 0)
        return "AttackSpecial";
    return name;
}

int side_of(const BrainMatch& match, int player) {
    if (match.game == nullptr || player < 0 || player >= OA_KINGDOMS_PLAYER_COUNT)
        return player;
    const KingdomsPlayer seat = match.game->players[player];
    const oa_ref32 ref = seat.player_info;
    if (match.info == nullptr || ref == 0 || ref > static_cast<oa_ref32>(match.info_count))
        return player;
    const KingdomsPlayerInfo info = match.info[ref - 1];
    return info.side;
}

void remember_side(BrainMatch& match, int player) {
    HeldSeat& held = match.seats[static_cast<std::size_t>(player)];
    held.side = side_of(match, player);
    held.commander.clear();
    if (match.game == nullptr || held.side < 0 || held.side >= match.game->side_count)
        return;
    if (held.side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
        return;
    const KingdomsSide side = match.game->sides[held.side];
    held.commander = packed_text(side.commander, OA_KINGDOMS_SIDE_TEXT_BYTES);
}

int type_index_of(const BrainMatch& match, const KingdomsUnit& unit) {
    if (match.defs == nullptr || match.def_count <= 0)
        return -1;
    // A live unit's type index is the definition. Zero is the unused slot.
    if (unit.type_index != 0 && unit.type_index < match.def_count)
        return unit.type_index;
    const oa_ref32 ref = unit.def;
    if (ref != 0 && ref < static_cast<oa_ref32>(match.def_count))
        return static_cast<int>(ref);
    const oa_ref32 base = match.game != nullptr ? match.game->unit_defs : 0;
    const oa_ref32 width = static_cast<oa_ref32>(sizeof(KingdomsUnitDef));
    if (base != 0 && ref >= base && width != 0 && (ref - base) % width == 0) {
        const oa_ref32 index = (ref - base) / width;
        if (index < static_cast<oa_ref32>(match.def_count))
            return static_cast<int>(index);
    }
    return -1;
}

bool monarch_of(const BrainMatch& match, const KingdomsUnit& unit) {
    const int index = type_index_of(match, unit);
    if (index < 0)
        return false;
    const KingdomsUnitDef def = match.defs[index];
    if ((def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
        return true;
    if (unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    const std::string& commander = match.seats[unit.seat_byte].commander;
    if (commander.empty())
        return false;
    const std::string unit_name = packed_text(def.unitname, 0x20);
    const std::string shown = packed_text(def.name, 0x20);
    return oa::base::text::iequals(unit_name, commander) ||
           oa::base::text::iequals(shown, commander);
}

int prepare_types(BrainMatch& match) {
    return publish_types(
        match.definitions,
        match.menu_runs,
        match.defs,
        match.weapons,
        match.products,
        match.def_count,
        match.weapon_count
    );
}

std::string type_name_of(const BrainMatch& match, const KingdomsUnit& unit) {
    const int index = type_index_of(match, unit);
    if (index < 0)
        return {};
    const KingdomsUnitDef def = match.defs[index];
    const char* text = def.unitname[0] != '\0' ? def.unitname : def.name;
    return packed_text(text, 0x20);
}

using oa::sim::brains::UnitValue;
using oa::sim::brains::UnitField;
using oa::sim::brains::UnitStanding;

uint32_t own_slots(void* context, uint16_t* out, uint32_t room) {
    const auto& view = *static_cast<SeatView*>(context);
    const auto& match = *view.match;
    if (!match.units)
        return 0;
    constexpr uint32_t roster_limit = 4096;
    uint32_t written = 0;
    for (int index = 0; index < match.unit_count && written < room && written < roster_limit;
         ++index) {
        const KingdomsUnit& unit = match.units[index];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || unit.seat_byte != view.player)
            continue;
        if (out)
            out[written] = static_cast<uint16_t>(index);
        ++written;
    }
    return written;
}

oa::sim::brains::SeatHooks seat_readers(SeatView& view) {
    auto hooks = oa::sim::brains::unanswered_seat_hooks(&view, "Kingdoms");
    hooks.sightings = [](void* context) {
        const auto& source = *static_cast<SeatView*>(context);
        return publish_sightings(source.match, source.player);
    };
    hooks.sees_unit = [](void* context, uint16_t slot, bool) {
        const auto& source = *static_cast<SeatView*>(context);
        const auto& match = *source.match;
        return match.sees_unit && match.units && slot < match.unit_count &&
               (match.units[slot].flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
               match.units[slot].seat_byte != source.player &&
               match.sees_unit(match.sees_context, source.player, slot);
    };
    hooks.monarchs = true;
    hooks.checks_targets = true;
    hooks.own_units = own_slots;
    hooks.unit_count = [](void* context) {
        return own_slots(context, nullptr, oa::sim::brains::most_own_units);
    };
    hooks.unit_standing = [](void* context, uint16_t slot, uint32_t generation) {
        const auto& source = *static_cast<SeatView*>(context);
        const auto& match = *source.match;
        if (generation != 0 || !match.units || slot >= match.unit_count ||
            (match.units[slot].flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            return UnitStanding::absent;
        return match.units[slot].seat_byte == source.player ? UnitStanding::own
                                                            : UnitStanding::other;
    };
    hooks.unit_place = [](void* context, uint16_t slot, oa::FixedVec3* out) {
        const auto& unit = static_cast<SeatView*>(context)->match->units[slot];
        *out = {unit.pos_x, unit.pos_y, unit.pos_z};
        return true;
    };
    hooks.unit_field = [](void* context, uint16_t slot, UnitField field, UnitValue* out) {
        auto& match = *static_cast<SeatView*>(context)->match;
        const KingdomsUnit& unit = match.units[slot];
        using Kind = UnitValue::Kind;
        switch (field) {
        case UnitField::owner:
            *out = {Kind::whole, unit.seat_byte};
            break;
        case UnitField::type_index: {
            const int index = type_index_of(match, unit);
            *out = {Kind::whole, index < 0 ? 0 : static_cast<uint16_t>(index)};
            break;
        }
        case UnitField::type_name:
            match.read_name = type_name_of(match, unit);
            out->kind = Kind::text;
            out->text = match.read_name;
            break;
        case UnitField::x:
            *out = {Kind::fixed, unit.pos_x};
            break;
        case UnitField::y:
            *out = {Kind::fixed, unit.pos_y};
            break;
        case UnitField::z:
            *out = {Kind::fixed, unit.pos_z};
            break;
        case UnitField::position:
            out->kind = Kind::place;
            out->place = {unit.pos_x, unit.pos_y, unit.pos_z};
            break;
        case UnitField::health:
            *out = {Kind::whole, unit.health};
            break;
        case UnitField::max_health: {
            const int index = type_index_of(match, unit);
            const uint32_t damage = index < 0 ? 0 : match.defs[index].max_damage;
            *out = {
                Kind::whole,
                index < 0            ? unit.health
                : damage > INT32_MAX ? INT32_MAX
                                     : static_cast<int32_t>(damage)
            };
            break;
        }
        case UnitField::monarch:
            *out = {Kind::truth, monarch_of(match, unit)};
            break;
        default:
            break;
        }
    };
    return hooks;
}

int32_t resources_of(void* context, oa::sim::brains::ResourceAmount* out, int32_t capacity) {
    const auto& view = *static_cast<SeatView*>(context);
    const uint8_t player = view.player;
    const auto* match = view.match;
    if (!out || capacity < 1)
        return 0;
    out[0] = {};
    out[0].name = "Mana";
    if (match == nullptr || match->game == nullptr || player >= OA_KINGDOMS_PLAYER_COUNT)
        return 1;
    const KingdomsPlayer seat = match->game->players[player];
    const oa_ref32 pool_ref = seat.float_object;
    if (match->pools == nullptr || pool_ref == 0 ||
        pool_ref > static_cast<oa_ref32>(match->pool_count))
        return 1;
    const KingdomsPlayerPool pool = match->pools[pool_ref - 1];
    out[0].stored = pool.level;
    out[0].storage = pool.cap;
    out[0].produced = pool.produced;
    out[0].requested = pool.requested;
    out[0].surplus = 0;
    out[0].known = true;
    out[0].spent_known = false;
    return 1;
}

bool play_order_of(void* context, const oa::sim::brains::PlayedOrder* order) {
    auto* match = static_cast<SeatView*>(context)->match;
    if (match == nullptr || match->queue == nullptr || match->issuing >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    const char* command = order_command(order->name, order->flag);
    if (command == nullptr)
        return false;
    BrainOrderRequest request;
    request.command = command;
    request.detail = order->detail;
    request.unit_slot = static_cast<int32_t>(order->slot);
    request.target_slot = order->target;
    request.x = order->x;
    request.y = order->y;
    request.z = order->z;
    request.value = order->number;
    request.type = order->type;
    request.defs = match->defs;
    request.def_count = match->def_count;
    request.products = match->products;
    request.pieces = match->pieces;
    if (request.unit_slot >= 0 && request.unit_slot < match->unit_count &&
        match->units != nullptr) {
        const int builder = type_index_of(*match, match->units[request.unit_slot]);
        if (builder >= 0)
            request.builder = &match->defs[builder];
    }
    request.has_point = order->has_point;
    request.has_target = order->target >= 0;
    return issue_brain_order(
        *match->queue, match->units, match->unit_count, static_cast<int>(match->issuing), request
    );
}

std::string open_reason(const oa::data::script_host::ScriptError& error) {
    const std::string text = oa::data::script_host::describe(error);
    if (!text.empty())
        return text;
    if (!error.message.empty())
        return error.message;
    return "the brain was not seated";
}

/// What a seat is opened with, besides its code.
struct Opening {
    bool classic_calls{};
    /// What the code it replaces kept for it.
    std::span<const uint8_t> saved{};
    /// The seat it replaces, or null at a match's start.
    const oa::sim::brains::ToolSeat* replaces{};
};

/// Opens a seat's code over the match.
///
/// @param[in,out] match the match; its seat's view is pointed at it
/// @param player the seat
/// @param installed the code
/// @param resolved its level, options and networks
/// @param opening what it is opened with
/// @param[out] error why it was not seated
/// @return the seat, or empty
std::optional<oa::sim::brains::ToolSeat> open_tool(
    BrainMatch& match,
    uint8_t player,
    const oa::app::InstalledBrain& installed,
    const oa::app::ResolvedSeat& resolved,
    const Opening& opening,
    oa::data::script_host::ScriptError& error
) {
    HeldSeat& held = match.seats[player];
    std::vector<oa::sim::brains::PackageFile> files;
    std::vector<oa::sim::brains::OptionValue> options;
    std::vector<oa::sim::brains::NetworkFile> networks;
    oa::sim::brains::ToolSeatSpec spec;
    spec.spec = oa::app::seat_spec(player, installed, resolved, files, options, networks);
    spec.spec.classic_calls = opening.classic_calls;
    spec.spec.saved = opening.saved;
    if (match.bank)
        spec.spec.bank = *match.bank;
    held.view = {&match, player};
    spec.hooks = seat_readers(held.view);
    spec.hooks.resources = resources_of;
    spec.hooks.named_orders = true;
    spec.hooks.play_order = play_order_of;
    const uint16_t* runs = match.menu_runs.empty() ? nullptr : match.menu_runs.data();
    bind_seat_view(
        spec.hooks,
        match.map_cells_x,
        match.map_cells_z,
        match.map_world_x,
        match.map_world_z,
        runs,
        static_cast<uint32_t>(match.menu_runs.size())
    );
    BrainSeatExtras extras;
    if (match.bind_extras != nullptr)
        match.bind_extras(match.extras_context, player, spec.spec.full_awareness, extras);
    spec.hooks.library = extras.library;
    spec.setup_stream = extras.opening_stream;
    if (extras.draw != nullptr) {
        match.draw = extras.draw;
        spec.hooks.random = [](void* context, uint32_t bound) {
            const auto& owner = *static_cast<SeatView*>(context)->match;
            return owner.draw(owner.extras_context, bound);
        };
    }
    if (extras.section != nullptr) {
        match.section = extras.section;
        spec.hooks.section = [](void* context, const char* name) {
            const auto& owner = *static_cast<SeatView*>(context)->match;
            owner.section(owner.extras_context, name);
        };
    }
    spec.facts = match.facts;
    spec.hooks.types = match.definitions;
    if (match.lab) {
        spec.log = match.lab->watch.log;
        spec.prints = match.lab->watch.prints;
        spec.opening_tick = match.game != nullptr ? match.game->sim_tick : 0;
    }
    spec.replaces = opening.replaces;
    return oa::sim::brains::ToolSeat::open(spec, error);
}

/// Notes the code a seat was opened with, and what opening it ran.
///
/// @param[in,out] held the seat, its code already open
/// @param installed the code
/// @param resolved its level and version
void note_seated(
    HeldSeat& held,
    std::shared_ptr<const oa::app::InstalledBrain> installed,
    const oa::app::ResolvedSeat& resolved
) {
    held.id = installed->manifest.id;
    held.name = installed->manifest.name;
    held.version = resolved.version;
    held.level = resolved.level;
    held.package = std::move(installed);
    held.used = true;
    const oa::sim::brains::SeatOutcome& outcome = held.tool.outcome();
    if (outcome.load_ran)
        held.instructions += outcome.load_instructions;
    if (outcome.fits_ran)
        held.instructions += outcome.fits_instructions;
    if (outcome.start_ran)
        held.instructions += outcome.start_instructions;
}

std::string seat_package(
    BrainMatch& match,
    int player,
    const std::filesystem::path& folder,
    bool named_by_folder,
    std::string_view asked_level,
    std::span<const std::pair<std::string, std::string>> asked_options,
    std::ostream& out
) {
    HeldSeat& held = match.seats[static_cast<std::size_t>(player)];
    if (held.used)
        return {};
    std::string error;
    const auto& own = shipped_classic_kingdoms();
    const auto archive = oa::app::shipped_brain_archive(own.id);
    std::shared_ptr<const oa::app::InstalledBrain> code;
    if (match.lab)
        code = match.lab->packages[static_cast<std::size_t>(player)];
    // Brain Lab gives a Workbench copy of Classic Kingdoms the calls it was
    // written with, and its seat from the first pass, as Classic itself has.
    const bool copied =
        match.lab && named_by_folder && classic_kingdoms_copy(match.packages_folder, folder);
    if (!code) {
        std::optional<oa::app::InstalledBrain> installed =
            !named_by_folder && folder == archive
                ? oa::app::read_shipped_brain(own, archive, error)
                : oa::app::read_brain_package(folder, package_policy, error);
        if (!installed)
            return error;
        auto package =
            oa::app::package_for_seat(std::move(*installed), named_by_folder, own, archive);
        code = std::make_shared<const oa::app::InstalledBrain>(std::move(package.brain));
        if (match.seating == BrainSeating::first_pass && !copied && !own.is_this_builds(*code))
            return {};
        oa::app::log_shipped_brain(
            static_cast<uint8_t>(player), own, package.swapped, package.archive_note
        );
    } else if (match.seating == BrainSeating::first_pass && !copied && !own.is_this_builds(*code)) {
        return {};
    }
    held.id = code->manifest.id;
    held.name = code->manifest.name;
    oa::app::ResolvedSeat resolved;
    if (!oa::app::resolve_package_seat(*code, asked_level, asked_options, true, resolved, error))
        return error;
    resolved.difficulty = static_cast<int32_t>(resolved.manifest_difficulty);

    oa::data::script_host::ScriptError open_error;
    std::optional<oa::sim::brains::ToolSeat> opened = open_tool(
        match,
        static_cast<uint8_t>(player),
        *code,
        resolved,
        {.classic_calls = match.classic_calls || copied},
        open_error
    );
    if (!opened)
        return open_reason(open_error);
    held.tool = std::move(*opened);
    note_seated(held, std::move(code), resolved);
    remember_side(match, player);
    // A match with a tick budget names its seats in the report at its end.
    if (match.ticks == 0)
        oa::app::write_brain_match_brain(
            out, player + 1, held.id, held.version, held.level, held.side
        );
    for (const auto& [id, value] : asked_options)
        out << "brain match: seat " << player + 1 << " option " << id << ' ' << value << '\n';
    return {};
}

std::string seat_one(
    BrainMatch& match,
    int player,
    std::string_view spec,
    std::string_view level,
    std::span<const std::pair<std::string, std::string>> options,
    const std::filesystem::path& packages_folder,
    std::ostream& out
) {
    if (player < 0 || player >= OA_KINGDOMS_PLAYER_COUNT)
        return "the seat is out of range";
    HeldSeat& held = match.seats[static_cast<std::size_t>(player)];
    held.id = oa::app::seat_name({}, spec);
    if (oa::app::brain_match_builtin(spec)) {
        if (match.seating == BrainSeating::first_pass)
            return {};
        held.used = true;
        held.builtin = true;
        held.builtin_difficulty = 2;
        if (level == "easy")
            held.builtin_difficulty = 0;
        else if (level == "medium")
            held.builtin_difficulty = 1;
        held.level = level.empty() ? std::string("hard") : std::string(level);
        remember_side(match, player);
        return {};
    }
    std::filesystem::path folder;
    const bool named_by_folder = oa::app::brain_match_folder(spec);
    if (named_by_folder) {
        folder = oa::platform::path_from_utf8(spec);
    } else {
        const oa::data::brain_library::Listing listing = seat_brains(packages_folder);
        const oa::data::brain_library::InstalledBrain* found =
            oa::data::brain_library::find(listing, spec);
        if (found == nullptr)
            return "the brain is not installed";
        folder = found->folder;
    }
    return seat_package(match, player, folder, named_by_folder, level, options, out);
}

void refuse_seat(
    std::ostream& out, int seat, std::string_view id, std::string_view reason, std::string& error
) {
    oa::app::write_brain_match_unseated(out, seat, id, reason);
    oa::app::write_brain_match_unseated(std::cout, seat, id, reason);
    std::cout.flush();
    error = std::string(reason);
}

/// Describes the active rules and sides for both a check and a computer seat.
oa::data::brain_facts::GameFacts facts_of(
    std::span<const KingdomsSide> sides,
    const oa::data::mod_profile::ModProfile* profile,
    const std::vector<std::string>& expansions
) {
    oa::data::brain_facts::GameFacts facts;
    facts.base = "kingdoms";
    facts.mode = oa::data::brain_facts::GameMode::skirmish;
    facts.engine = OA_ENGINE_VERSION;
    facts.expansions = expansions;
    facts.mod.id = "kingdoms";
    facts.mod.name = "Total Annihilation Kingdoms";
    facts.mod.version = "2.0";
    if (profile)
        facts.mod = oa::data::brain_facts::mod_facts_of(profile);
    for (const auto& side : sides) {
        oa::data::brain_facts::SideFacts row;
        row.name = packed_text(side.name, OA_KINGDOMS_SIDE_TEXT_BYTES);
        row.prefix = packed_text(side.nameprefix, OA_KINGDOMS_SIDE_PREFIX_BYTES);
        row.commander = packed_text(side.commander, OA_KINGDOMS_SIDE_TEXT_BYTES);
        facts.mod.sides.push_back(std::move(row));
    }
    return facts;
}

void monarch_counts(const BrainMatch& match, std::array<uint32_t, 2>& live) {
    live = {0, 0};
    if (match.units == nullptr || match.unit_count <= 0)
        return;
    for (int index = 0; index < match.unit_count; ++index) {
        const KingdomsUnit unit = match.units[index];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || unit.seat_byte > 1)
            continue;
        if (!monarch_of(match, unit))
            continue;
        live[unit.seat_byte] = 1;
    }
}

int64_t live_count(const BrainMatch& match, int seat) {
    if (match.units == nullptr || match.unit_count <= 0)
        return 0;
    int64_t count = 0;
    for (int index = 0; index < match.unit_count; ++index) {
        const KingdomsUnit unit = match.units[index];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
            unit.seat_byte == static_cast<uint8_t>(seat))
            ++count;
    }
    return count;
}

void pool_amounts(const BrainMatch& match, int seat, double& stored, double& produced) {
    stored = 0;
    produced = 0;
    if (match.game == nullptr || match.pools == nullptr || seat < 0 ||
        seat >= OA_KINGDOMS_PLAYER_COUNT)
        return;
    const KingdomsPlayer player = match.game->players[seat];
    const oa_ref32 ref = player.float_object;
    if (ref == 0 || ref > static_cast<oa_ref32>(match.pool_count))
        return;
    const KingdomsPlayerPool pool = match.pools[ref - 1];
    stored = pool.level;
    produced = pool.produced;
}

/// The brain the room chose for a seat. Only a computer player has one.
///
/// @return the library spec; empty leaves the seat to whoever sits in it
std::string_view room_brain(const BrainMatchSources& sources, uint8_t seat) {
    if (seat < sources.network.size())
        return sources.network[seat].brain;
    if (sources.battle && ui::screens_skirmish::computer_seat(*sources.battle, seat))
        return sources.battle->brains[seat];
    return {};
}

/// Points a match at the units, rules and map its seats read.
std::unique_ptr<BrainMatch, BrainMatchDelete> match_of(const BrainMatchSources& sources) {
    auto match = std::unique_ptr<BrainMatch, BrainMatchDelete>(new BrainMatch);
    match->game = sources.game;
    match->units = sources.units;
    match->unit_count = sources.unit_count;
    match->defs = sources.defs;
    match->def_count = sources.def_count;
    match->pools = sources.pools;
    match->pool_count = sources.pool_count;
    match->queue = sources.queue;
    match->pieces = sources.pieces;
    match->products = sources.products;
    match->info = sources.info;
    match->info_count = sources.info_count;
    match->seed = sources.seed;
    match->ticks = sources.ticks;
    match->map_name = sources.map_name;
    match->bind_extras = sources.bind_extras;
    match->classic_calls = sources.classic_calls;
    match->extras_context = sources.extras_context;
    match->packages_folder = sources.packages_folder;
    if (sources.lab != nullptr)
        match->lab = std::make_unique<const BrainLabSeating>(*sources.lab);
    if (sources.bank != nullptr)
        match->bank = *sources.bank;
    copy_match_view(*match, sources);
    prepare_types(*match);
    return match;
}

/// Describes the match to the scripts of its seats.
oa::data::brain_facts::GameFacts
match_facts(const BrainMatch& match, const BrainMatchSources& sources) {
    std::span<const KingdomsSide> sides;
    if (match.game) {
        const int count = match.game->side_count;
        sides = {
            match.game->sides,
            static_cast<std::size_t>(std::clamp(count, 0, int(OA_KINGDOMS_SIDE_SLOT_COUNT)))
        };
    }
    auto facts = facts_of(sides, sources.profile, sources.expansions);
    facts.map_name = match.map_name;
    if (!sources.network.empty())
        facts.mode = oa::data::brain_facts::GameMode::network;
    return facts;
}

/// Adds one turn to what a brain's turns have cost.
void note_costs(
    oa::sim::brains::TurnCosts& costs,
    const oa::data::script_host::Sandbox& box,
    uint32_t tick,
    std::chrono::steady_clock::duration took
) {
    if (costs.turns++ == 0)
        costs.lowest_bank = costs.bank_limit = box.bank_limit();
    costs.lowest_bank = std::min(costs.lowest_bank, box.bank_balance());
    if (box.instructions_used() > costs.most_instructions) {
        costs.most_instructions = box.instructions_used();
        costs.most_tick = tick;
    }
    const auto spent = std::chrono::duration_cast<std::chrono::microseconds>(took).count();
    costs.longest_microseconds = std::max(costs.longest_microseconds, static_cast<uint32_t>(spent));
}

uint32_t tick_limit(uint64_t ticks) {
    return ticks > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(ticks);
}

} // namespace

std::function<std::optional<oa::ui::library::Verdict>(const std::atomic<bool>&)> brain_check(
    const std::filesystem::path& folder,
    const std::string& id,
    std::span<const KingdomsSide> sides,
    const oa::data::mod_profile::ModProfile* profile,
    const std::vector<std::string>& expansions,
    std::string summary
) {
    auto facts = facts_of(sides, profile, expansions);
    return oa::app::content::brain_check_work(
        std::move(facts),
        std::move(summary),
        [folder, id](
            oa::app::InstalledBrain& installed, oa::app::ResolvedSeat& resolved, std::string& error
        ) {
            auto policy = package_policy;
            policy.expected_id = id;
            auto package = oa::app::read_brain_package(folder, policy, error);
            if (!package)
                return false;
            installed = std::move(*package);
            if (!oa::app::resolve_package_seat(installed, {}, {}, true, resolved, error))
                return false;
            resolved.difficulty = static_cast<int32_t>(resolved.manifest_difficulty);
            return true;
        }
    );
}

oa::data::brain_library::Listing seat_brains(const std::filesystem::path& packages_folder) {
    namespace library = oa::data::brain_library;
    auto listing =
        library::list_installed(packages_folder / std::string(library::brains_folder_name));
    std::erase_if(listing.brains, [](const library::InstalledBrain& brain) {
        return brain.manifest.id == "classic";
    });
    const auto& own = shipped_classic_kingdoms();
    if (library::find(listing, own.id) != nullptr)
        return listing;
    const auto archive = oa::app::shipped_brain_archive(own.id);
    std::string unread;
    auto shipped = oa::app::read_shipped_brain(own, archive, unread);
    if (!shipped || shipped->manifest.id != own.id || !own.is_this_builds(*shipped))
        return listing;
    library::InstalledBrain brain;
    brain.folder_name = own.id;
    brain.folder = archive;
    brain.manifest = std::move(shipped->manifest);
    const auto at = std::lower_bound(
        listing.brains.begin(),
        listing.brains.end(),
        brain.manifest.id,
        [](const library::InstalledBrain& held, const std::string& id) {
            return held.manifest.id < id;
        }
    );
    listing.brains.insert(at, std::move(brain));
    return listing;
}

std::vector<int32_t>
failed_brains(std::span<const oa::data::saves::ContentBrain> seats, BrainMatchSources sources) {
    // Opening runs the script's fit and start hooks. They may read the match
    // but not order its units.
    sources.queue = nullptr;
    const auto installed = seat_brains(sources.packages_folder);
    std::vector<int32_t> failed;
    for (const auto& seat : seats) {
        const auto* found = oa::data::brain_library::find(installed, seat.id);
        if (!found || seat.player < 0 || seat.player >= OA_KINGDOMS_PLAYER_COUNT)
            continue;
        const auto trial = match_of(sources);
        trial->facts = match_facts(*trial, sources);
        std::ostringstream report;
        if (!seat_package(*trial, seat.player, found->folder, false, seat.level, {}, report)
                 .empty())
            failed.push_back(seat.player);
    }
    return failed;
}

std::vector<oa::data::saves::ContentBrain> played_brains(const BrainMatch* match) {
    std::vector<oa::data::saves::ContentBrain> brains;
    if (!match)
        return brains;
    for (uint8_t seat = 0; seat < match->seats.size(); ++seat) {
        const auto& held = match->seats[seat];
        if (held.used && !held.builtin)
            brains.push_back({seat, held.id, held.version, held.level, held.name});
    }
    return brains;
}

void destroy_brain_match(BrainMatch* match) {
    delete match;
}

std::unique_ptr<BrainMatch, BrainMatchDelete> open_brain_match(
    const BrainMatchSources& sources,
    std::ostream& out,
    std::string& error,
    std::unique_ptr<BrainMatch, BrainMatchDelete> opened
) {
    error.clear();
    bool room_named = false;
    if (sources.brain_match.empty()) {
        for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
            if (!room_brain(sources, seat).empty())
                room_named = true;
        }
    }
    if (sources.brain_match.empty() && !room_named)
        return nullptr;

    const bool first_pass = sources.seating == BrainSeating::first_pass;
    auto match = opened ? std::move(opened) : match_of(sources);
    match->seating = sources.seating;
    match->facts = match_facts(*match, sources);

    if (!sources.brain_match.empty()) {
        std::string parse_error;
        const std::optional<std::array<oa::app::BrainMatchSeat, 2>> parsed =
            oa::app::parse_brain_match(sources.brain_match, sources.brain_levels, parse_error);
        if (!parsed && first_pass)
            return nullptr;
        if (!parsed) {
            out << parse_error << '\n';
            std::cout << parse_error << '\n';
            std::cout.flush();
            error = parse_error;
            return nullptr;
        }
        for (int index = 0; index < 2; ++index) {
            const oa::app::BrainMatchSeat& asked = (*parsed)[static_cast<std::size_t>(index)];
            const std::string reason =
                seat_one(*match, index, asked.spec, asked.level, {}, sources.packages_folder, out);
            if (!reason.empty() && !first_pass) {
                const std::string id = match->seats[static_cast<std::size_t>(index)].id.empty()
                                           ? oa::app::seat_name({}, asked.spec)
                                           : match->seats[static_cast<std::size_t>(index)].id;
                refuse_seat(out, index + 1, id, reason, error);
                return nullptr;
            }
        }
        return match;
    }

    for (uint8_t index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
        const std::string_view spec = room_brain(sources, index);
        if (spec.empty())
            continue;
        const auto& choice = index < sources.network.size() ? sources.network[index]
                                                            : sources.battle->brain_choices[index];
        const std::string reason = seat_one(
            *match, index, spec, choice.level, choice.options, sources.packages_folder, out
        );
        if (!reason.empty() && !first_pass) {
            HeldSeat& held = match->seats[static_cast<std::size_t>(index)];
            const std::string id = held.id;
            refuse_seat(out, index + 1, id, reason, error);
            if (sources.refused == nullptr)
                return nullptr;
            error.clear();
            sources.refused->push_back({index, held.name.empty() ? id : held.name, reason});
            held = {};
            held.used = true;
            held.builtin = true;
            remember_side(*match, index);
        }
    }
    return match;
}

bool brain_match_playing(const BrainMatch* match, uint8_t seat) {
    if (match == nullptr || seat >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    const HeldSeat& held = match->seats[seat];
    return held.used && !held.builtin && !held.stopped;
}

BrainStop brain_match_stopped(const BrainMatch* match, uint8_t seat) {
    if (match == nullptr || seat >= OA_KINGDOMS_PLAYER_COUNT)
        return {};
    const HeldSeat& held = match->seats[seat];
    return {held.stopped, held.stopped_tick, held.stop_reason, held.name};
}

BrainReading brain_match_reading(BrainMatch* match, uint8_t seat) {
    if (match == nullptr || seat >= OA_KINGDOMS_PLAYER_COUNT)
        return {};
    HeldSeat& held = match->seats[seat];
    if (!held.used || held.builtin)
        return {};
    return {
        held.tool.sandbox(),
        held.instructions,
        held.tool.orders(),
        held.tool.debt(),
        held.name.empty() ? held.id : held.name
    };
}

std::shared_ptr<const oa::app::InstalledBrain>
brain_match_package(const BrainMatch* match, uint8_t seat) {
    return match != nullptr && seat < OA_KINGDOMS_PLAYER_COUNT ? match->seats[seat].package
                                                               : nullptr;
}

std::optional<oa::app::InstalledBrain>
read_seat_brain(const std::filesystem::path& folder, std::string& error) {
    return oa::app::read_brain_package(folder, package_policy, error);
}

bool classic_kingdoms_copy(
    const std::filesystem::path& packages_folder, const std::filesystem::path& folder
) {
    namespace library = oa::data::brain_library;
    const auto workbench = packages_folder / std::string(library::brains_folder_name) /
                           std::string(library::workbench_folder_name);
    return folder.parent_path().lexically_normal() == workbench.lexically_normal() &&
           oa::platform::path_to_utf8(folder.filename()) == shipped_classic_kingdoms().id;
}

std::optional<std::vector<std::pair<std::string, std::vector<uint8_t>>>>
classic_kingdoms_files(const std::filesystem::path& packages_folder, std::string_view id) {
    const auto& own = shipped_classic_kingdoms();
    if (id != own.id)
        return std::nullopt;
    const auto listing = seat_brains(packages_folder);
    const auto* found = oa::data::brain_library::find(listing, id);
    if (found == nullptr)
        return std::nullopt;
    std::string error;
    const auto archive = oa::app::shipped_brain_archive(own.id);
    auto installed = found->folder == archive
                         ? oa::app::read_shipped_brain(own, archive, error)
                         : oa::app::read_brain_package(found->folder, package_policy, error);
    if (!installed)
        return std::nullopt;
    return oa::app::package_for_seat(std::move(*installed), false, own, archive).brain.files;
}

oa::sim::brains::ReloadOutcome brain_match_reseat(
    BrainMatch* match,
    uint8_t seat,
    const oa::app::InstalledBrain& installed,
    const oa::app::ResolvedSeat& resolved,
    bool classic_calls
) {
    oa::sim::brains::ReloadOutcome result;
    result.seated.result = oa::sim::brains::SeatResult::refused;
    if (match == nullptr || seat >= OA_KINGDOMS_PLAYER_COUNT || !match->seats[seat].used ||
        match->seats[seat].builtin)
        return result;
    HeldSeat& held = match->seats[seat];
    std::vector<uint8_t> saved;
    if (!held.stopped) {
        oa::sim::brains::SaveHooks hooks;
        hooks.context = &saved;
        hooks.accept = [](void* context, std::span<const uint8_t> bytes) {
            static_cast<std::vector<uint8_t>*>(context)->assign(bytes.begin(), bytes.end());
        };
        oa::data::script_host::ScriptError unsaved;
        result.saved = held.tool.save(hooks, unsaved);
        if (result.saved != oa::sim::brains::SaveOutcome::stored)
            saved.clear();
    }
    result.saved_bytes = saved.size();
    std::optional<oa::sim::brains::ToolSeat> opened = open_tool(
        *match,
        seat,
        installed,
        resolved,
        {.classic_calls = classic_calls, .saved = saved, .replaces = &held.tool},
        result.seated.error
    );
    held.tool = opened ? std::move(*opened) : oa::sim::brains::ToolSeat{};
    held.stopped = !opened;
    if (!opened) {
        held.stopped_tick = match->game != nullptr ? match->game->sim_tick : 0;
        held.stop_reason = open_reason(result.seated.error);
        result.seated.result = oa::sim::brains::SeatResult::failed;
        return result;
    }
    held.stop_reason.clear();
    note_seated(held, std::make_shared<const oa::app::InstalledBrain>(installed), resolved);
    result.seated = held.tool.outcome();
    return result;
}

oa::sim::brains::TurnCosts brain_match_costs(const BrainMatch* match, uint8_t seat) {
    if (match == nullptr || seat >= OA_KINGDOMS_PLAYER_COUNT)
        return {};
    return match->seats[seat].costs;
}

void brain_match_play(BrainMatch* match, uint8_t seat) {
    if (!brain_match_playing(match, seat))
        return;
    HeldSeat& held = match->seats[seat];
    if (match->ticks == 0 && !std::exchange(held.announced, true))
        std::cout << "brain match: seat " << seat + 1 << " playing" << std::endl;
    match->issuing = seat;
    oa::data::script_host::ScriptError error;
    const uint32_t tick = match->game != nullptr ? match->game->sim_tick : 0;
    const auto began = std::chrono::steady_clock::now();
    const oa::sim::brains::ToolTurn turn = held.tool.tick(tick, error);
    match->issuing = 255;
    // A turn skipped while the brain rests ran nothing.
    if (turn == oa::sim::brains::ToolTurn::rested)
        return;
    if (turn == oa::sim::brains::ToolTurn::failed) {
        held.stopped = true;
        held.stopped_tick = tick;
        held.stop_reason = open_reason(error);
        held.tool = oa::sim::brains::ToolSeat{};
        if (match->lab && match->lab->watch.stopped != nullptr)
            match->lab->watch.stopped(match->lab->watch.context, seat, tick, error);
        return;
    }
    if (turn == oa::sim::brains::ToolTurn::cut && match->lab && match->lab->watch.cut != nullptr)
        match->lab->watch.cut(match->lab->watch.context, seat, tick, error);
    // A turn cut short counts what it ran, and the brain plays on.
    if (const oa::data::script_host::Sandbox* box = held.tool.sandbox()) {
        held.instructions += box->instructions_used();
        note_costs(held.costs, *box, tick, std::chrono::steady_clock::now() - began);
    }
}

void brain_match_note(BrainMatch* match, uint32_t tick) {
    if (match == nullptr || match->ended || match->ticks == 0)
        return;
    std::array<uint32_t, 2> live{};
    monarch_counts(*match, live);
    uint8_t winner = 255;
    const oa::app::BrainMatchEnd reason =
        oa::app::brain_match_end(live, tick, tick_limit(match->ticks), winner);
    if (reason == oa::app::BrainMatchEnd::going)
        return;
    match->ended = true;
    match->end_tick = tick;
    match->winner = winner;
    match->reason = reason;
}

bool brain_match_ended(const BrainMatch* match) {
    return match != nullptr && match->ended;
}

void write_brain_match_report(const BrainMatch* match, std::ostream& out) {
    if (match == nullptr)
        return;
    uint32_t tick = match->game != nullptr ? match->game->sim_tick : 0;
    uint8_t winner = 255;
    oa::app::BrainMatchEnd reason = oa::app::BrainMatchEnd::going;
    if (match->ended) {
        tick = match->end_tick;
        winner = match->winner;
        reason = match->reason;
    } else {
        std::array<uint32_t, 2> live{};
        monarch_counts(*match, live);
        reason = oa::app::brain_match_end(live, tick, tick_limit(match->ticks), winner);
        if (reason == oa::app::BrainMatchEnd::going) {
            reason = oa::app::BrainMatchEnd::time;
            winner = 255;
        }
    }
    oa::app::BrainMatchReport report;
    report.map = match->map_name;
    report.seed = match->seed;
    report.ticks = match->ticks;
    report.tick = tick;
    report.winner = winner;
    report.reason = reason;
    for (int player = 0; player < 2; ++player) {
        const auto index = static_cast<std::size_t>(player);
        const HeldSeat& held = match->seats[index];
        auto& row = report.rows[index];
        row.builtin = !held.used || held.builtin;
        row.side = held.used ? held.side : player;
        if (row.builtin) {
            if (held.builtin_difficulty == 0)
                row.level = "easy";
            else if (held.builtin_difficulty == 1)
                row.level = "medium";
        } else {
            row.id = held.id;
            row.version = held.version;
            row.level = held.level;
            row.instructions = held.instructions;
            if (held.stopped) {
                row.stopped_tick = held.stopped_tick;
                row.stop_reason = held.stop_reason;
            }
        }
        double stored = 0;
        double produced = 0;
        pool_amounts(*match, player, stored, produced);
        row.units = live_count(*match, player);
        row.metal = oa::app::brain_match_whole(stored);
        row.metal_produced = oa::app::brain_match_whole(produced);
    }
    std::vector<sim::brains::DigestUnit> units;
    if (match->units != nullptr && match->unit_count > 0) {
        for (int index = 0; index < match->unit_count; ++index) {
            const KingdomsUnit unit = match->units[index];
            const uint32_t flags = unit.flags;
            if ((flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                continue;
            sim::brains::DigestUnit row{};
            row.slot = index;
            row.x = unit.pos_x;
            row.y = unit.pos_y;
            row.z = unit.pos_z;
            row.health = unit.health;
            const float mana = unit.mana_current;
            uint32_t bits = 0;
            std::memcpy(&bits, &mana, sizeof bits);
            row.mana_bits = bits;
            row.flags = flags;
            units.push_back(row);
        }
    }
    report.digest = sim::brains::world_digest(
        units.empty() ? nullptr : units.data(), static_cast<int>(units.size()), tick
    );
    oa::app::write_brain_match_report(out, report);
}

} // namespace oa::kingdoms::app
