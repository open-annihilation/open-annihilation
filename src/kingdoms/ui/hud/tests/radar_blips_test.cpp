// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar teardown, drag selection and the local seat's control groups.
#include "oa/kingdoms/ui/hud/radar_blips.hpp"

#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
namespace orders = oa::kingdoms::sim::orders;
namespace walk = oa::kingdoms::sim::core::walk;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/hud/tests/cases/radar_blips_test.txt"};

enum RadarSlotBuffer : int8_t { radar_slot_radar };

struct RadarSlotCase {
    uint32_t radar_background{};
    oa::test::Ref slot{};
    oa::test::Ref result{};
    /// Index into radar_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadarSlotCalled : uint8_t { radar_slot_calls_allocate };
using RadarSlotCall = oa::test::Call<RadarSlotCalled, 1>;

inline const auto& radar_slot_cases = reference_file.cases<RadarSlotCase, 4>("radar_slot");
inline const auto& radar_slot_changes = reference_file.changes<254>("radar_slot");
inline const auto& radar_slot_calls = reference_file.calls<RadarSlotCalled, 1, 3>("radar_slot");


enum BlipLoadBuffer : int8_t { blip_load_map };

struct BlipLoadCase {
    oa::test::Ref self{};
    /// Index into blip_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blip_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BlipLoadCalled : uint8_t { blip_load_calls_rectangles, blip_load_calls_pictures, blip_load_calls_load, blip_load_calls_find };
using BlipLoadCall = oa::test::Call<BlipLoadCalled, 2>;

inline const auto& blip_load_cases = reference_file.cases<BlipLoadCase, 3>("blip_load");
inline const auto& blip_load_changes = reference_file.changes<153>("blip_load");
inline const auto& blip_load_calls = reference_file.calls<BlipLoadCalled, 2, 39>("blip_load");

// clang-format on

struct MarkerLoad {
    std::span<const BlipLoadCall> calls{};
    std::size_t current{};

    BlipLoadCall take(BlipLoadCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static void rectangles(void* context, Radar& radar) {
        OA_CHECK(radar.expanded == 0);
        static_cast<MarkerLoad*>(context)->take(blip_load_calls_rectangles);
    }

    static void pictures(void* context, Radar&) {
        static_cast<MarkerLoad*>(context)->take(blip_load_calls_pictures);
    }

    static oa_ref32 load(void* context, std::string_view path) {
        OA_CHECK(path == "anims\\blips.gaf");
        return static_cast<oa_ref32>(
            static_cast<MarkerLoad*>(context)->take(blip_load_calls_load).result.offset
        );
    }

    static oa_ref32 find(void* context, oa_ref32 archive, std::string_view name) {
        constexpr std::string_view expected[] = {
            "radblips01",
            "radhilite01",
            "radblips02",
            "radhilite02",
            "radblips03",
            "radhilite03",
            "radblips04",
            "radhilite04",
            "radblips05",
            "radhilite05"
        };
        auto& self = *static_cast<MarkerLoad*>(context);
        const auto call = self.take(blip_load_calls_find);
        OA_CHECK(archive == call.arguments[0].offset);
        OA_CHECK(self.current < std::size(expected) && expected[self.current] == name);
        ++self.current;
        return static_cast<oa_ref32>(call.result.offset);
    }
};

void load_markers() {
    for (const auto& c : blip_load_cases) {
        std::array<uint8_t, sizeof(Radar)> expected{};
        expected.fill(0x55);
        auto radar = std::bit_cast<Radar>(expected);
        MarkerLoad load{std::span{blip_load_calls}.subspan(c.first_call, c.call_count)};
        render_load_radar_blips(
            radar,
            {&load,
             MarkerLoad::rectangles,
             MarkerLoad::pictures,
             MarkerLoad::load,
             MarkerLoad::find}
        );
        OA_CHECK(load.calls.empty());
        for (const auto& change :
             std::span{blip_load_changes}.subspan(c.first_change, c.change_count))
            expected[change.offset] = change.value;
        OA_CHECK(std::memcmp(&radar, expected.data(), expected.size()) == 0);
    }
}

struct RadarAllocation {
    std::unique_ptr<Radar> storage{};
    std::span<const RadarSlotCall> calls{};

    static std::unique_ptr<Radar> take(void* context) {
        auto& self = *static_cast<RadarAllocation*>(context);
        OA_CHECK(self.calls.size() == 1);
        if (self.calls.empty())
            return {};
        const auto& call = self.calls.front();
        self.calls = self.calls.subspan(1);
        OA_CHECK(call.called == radar_slot_calls_allocate);
        OA_CHECK(call.arguments[0].offset == sizeof(Radar));
        return call.result.buffer == radar_slot_radar ? std::move(self.storage) : nullptr;
    }
};

void radar_slot() {
    for (const auto& c : radar_slot_cases) {
        std::array<uint8_t, sizeof(Radar)> bytes{};
        bytes.fill(0x55);
        std::memcpy(bytes.data() + 16, &c.radar_background, sizeof c.radar_background);
        RadarAllocation allocation{
            std::make_unique<Radar>(std::bit_cast<Radar>(bytes)),
            std::span{radar_slot_calls}.subspan(c.first_call, c.call_count)
        };
        auto* storage = allocation.storage.get();
        std::unique_ptr<Radar> slot;
        if (c.slot.buffer == radar_slot_radar)
            slot = std::move(allocation.storage);
        auto* result = render_effect_singleton(slot, RadarAllocation::take, &allocation);
        OA_CHECK(result == (c.result.buffer == radar_slot_radar ? storage : nullptr));
        OA_CHECK(slot.get() == result);
        OA_CHECK(allocation.calls.empty());
        for (const auto& change :
             std::span{radar_slot_changes}.subspan(c.first_change, c.change_count))
            bytes[change.offset] = change.value;
        OA_CHECK(std::memcmp(storage, bytes.data(), bytes.size()) == 0);
    }
}

// clang-format off

enum GroupBuffer : int8_t { group_game, group_units };

struct GroupCase {
    const char* name{};
    int32_t number{};
    uint8_t game_seat{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_group0{};
    int32_t units_group1{};
    int32_t units_group2{};
    int32_t units_group3{};
    int32_t units_group4{};
    oa::test::Ref match{};
    /// Index into group_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroupCalled : uint8_t { group_calls_assign };
using GroupCall = oa::test::Call<GroupCalled, 2>;

inline const auto& group_cases = reference_file.cases<GroupCase, 5>("group");
inline const auto& group_calls = reference_file.calls<GroupCalled, 2, 6>("group");

enum DragBuffer : int8_t { drag_game, drag_units, drag_gesture };

struct DragCase {
    const char* name{};
    oa::test::Ref input{};
    uint8_t game_seat{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_pool{};
    oa::test::Ref game_end{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_start[3]{};
    int32_t game_finish[3]{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_pos1[3]{};
    int32_t units_pos2[3]{};
    int32_t units_pos3[3]{};
    uint32_t units_remaining{};
    uint32_t units_follow{};
    oa::test::Ref units_carrier{};
    uint32_t gesture_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DragCalled : uint8_t { drag_calls_refresh, drag_calls_sound };
using DragCall = oa::test::Call<DragCalled, 2>;

inline const auto& drag_cases = reference_file.cases<DragCase, 13>("drag");
inline const auto& drag_changes = reference_file.changes<12>("drag");
inline const auto& drag_calls = reference_file.calls<DragCalled, 2, 10>("drag");

// clang-format on

/// Applies the recorded changes to a copy, so every other byte must stay intact.
template <class T, class Change>
T changed(T before, std::span<const Change> changes, int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : changes) {
        OA_CHECK(change.buffer == buffer && change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return before;
}

/// Consumes one call, keeping unexpected calls visible as failed checks.
template <class Call>
Call take(std::span<const Call>& calls) {
    OA_CHECK(!calls.empty());
    if (calls.empty())
        return {};
    const auto call = calls.front();
    calls = calls.subspan(1);
    return call;
}

using Units = std::array<KingdomsUnit, 5>;
constexpr oa_ref32 pool_base = 4096;

/// Loads the local seat's inclusive unit window and the units on either side.
template <class Case>
void prepare(const Case& c, KingdomsGame& game, Units& units) {
    game.local_seat = c.game_seat;
    auto& player = game.players[game.local_seat];
    player.units_begin = pool_base + static_cast<oa_ref32>(c.game_first.offset);
    player.units_end = pool_base + static_cast<oa_ref32>(c.game_last.offset);
    units[0].flags = c.units_flags0;
    units[1].flags = c.units_flags1;
    units[2].flags = c.units_flags2;
    units[3].flags = c.units_flags3;
    units[4].flags = c.units_flags4;
}

void check_groups() {
    for (const auto& c : group_cases) {
        KingdomsGame game{};
        Units units{};
        prepare(c, game, units);
        units[0].squad_index = static_cast<uint32_t>(c.units_group0);
        units[1].squad_index = static_cast<uint32_t>(c.units_group1);
        units[2].squad_index = static_cast<uint32_t>(c.units_group2);
        units[3].squad_index = static_cast<uint32_t>(c.units_group3);
        units[4].squad_index = static_cast<uint32_t>(c.units_group4);
        const auto before = units;
        game.unit_array_begin = pool_base;
        Desktop desktop{game, units};

        struct Assignments {
            Units& pool;
            std::span<const GroupCall> calls;
        } expected{units, std::span(group_calls).subspan(c.first_call, c.call_count)};

        sim::core::units::UnitCalls services{};
        services.context = &expected;
        services.assign_squad = [](void* context, KingdomsUnit& unit, int32_t number) {
            auto& row = *static_cast<Assignments*>(context);
            const auto call = take(row.calls);
            OA_CHECK(call.called == group_calls_assign && call.argument_count == 2);
            OA_CHECK(call.arguments[0].buffer == group_units);
            OA_CHECK(call.arguments[0].offset == (&unit - row.pool.data()) * 312);
            OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == number);
        };
        ui_hud_file_control_group(desktop, c.number, services);
        OA_CHECK(expected.calls.empty());
        OA_CHECK(std::memcmp(&units, &before, sizeof(units)) == 0);
    }
}

struct DragEvents {
    std::span<const DragCall> calls{};
    bool cleared{};
};

void play_sound(void* context, int32_t id, const char* cue, int32_t, int32_t) {
    auto& events = *static_cast<DragEvents*>(context);
    const auto call = take(events.calls);
    OA_CHECK(call.called == drag_calls_sound && call.argument_count == 2);
    OA_CHECK(call.arguments[0].buffer == drag_units && call.arguments[0].offset == id * 312);
    OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == 15);
    OA_CHECK(std::string_view(cue) == "select");
}

void set_position(KingdomsUnit& unit, const int32_t (&point)[3]) {
    unit.pos_x = point[0];
    unit.pos_y = point[1];
    unit.pos_z = point[2];
}

void check_drags() {
    static Units units{};
    walk::WalkHooks lookup{};
    lookup.record_at = [](void*, walk::RecordKind kind, oa_ref32 ref) -> void* {
        OA_CHECK(kind == walk::RecordKind::unit_position);
        return &units.at((ref - pool_base) / sizeof(KingdomsUnit));
    };
    for (const auto& c : drag_cases) {
        KingdomsGame game{};
        units = {};
        prepare(c, game, units);
        game.unit_array_begin = pool_base + static_cast<oa_ref32>(c.game_pool.offset);
        game.unit_array_end = pool_base + static_cast<oa_ref32>(c.game_end.offset);
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        game.drag_x0 = c.game_start[0];
        game.drag_z0 = c.game_start[1];
        game.drag_y0 = c.game_start[2];
        game.drag_x1 = c.game_finish[0];
        game.drag_z1 = c.game_finish[1];
        game.drag_y1 = c.game_finish[2];
        set_position(units[1], c.units_pos1);
        set_position(units[2], c.units_pos2);
        set_position(units[3], c.units_pos3);
        units[1].carrier = c.units_carrier.buffer < 0
                               ? 0u
                               : pool_base + static_cast<oa_ref32>(c.units_carrier.offset);
        units[1].occupy_follow = c.units_follow;
        units[1].build_remaining = std::bit_cast<float>(c.units_remaining);
        std::array<KingdomsUnitDef, 5> types{};
        for (uint32_t i = 0; i < units.size(); ++i) {
            units[i].def = i;
            types[i].sound_class = static_cast<int32_t>(i);
        }
        const auto expected = changed(
            units, std::span(drag_changes).subspan(c.first_change, c.change_count), drag_units
        );
        const auto before = game;
        DragEvents events{std::span(drag_calls).subspan(c.first_call, c.call_count)};
        orders::DispatchHooks desktop{};
        desktop.context = &events;
        desktop.refresh_selection = [](void* context) {
            const auto call = take(static_cast<DragEvents*>(context)->calls);
            OA_CHECK(call.called == drag_calls_refresh && call.argument_count == 0);
        };
        // The dispatcher clears the panel only when the drag returns zero.
        desktop.show_desktop = [](void* context) {
            static_cast<DragEvents*>(context)->cleared = true;
        };
        orders::OrderSoundHooks sounds{};
        sounds.context = &events;
        sounds.play_named_sound = play_sound;
        orders::IssueOrderHooks issue{};
        issue.envs.sound_hooks = &sounds;
        issue.envs.sound_override = -1;
        issue.envs.sound_voice = 1;
        orders::OrderCommandWorld world{};
        world.tables.units = units.data();
        world.tables.unit_count = static_cast<uint32_t>(units.size());
        world.tables.definitions = types.data();
        world.tables.definition_count = static_cast<uint32_t>(types.size());
        orders::OrderCommandHooks commands{};
        orders::UnitList collected{}, local{};
        uint32_t state{}, seed{};
        orders::DispatchEnv env{
            game,
            world,
            commands,
            issue,
            desktop,
            collected,
            local,
            state,
            seed,
            lookup,
            walk::clear_selected_units
        };
        orders::OrderGesture gesture{};
        gesture.flags = c.gesture_flags;
        orders::sim_issue_or_select(gesture, 0, env);
        OA_CHECK(static_cast<int32_t>(!events.cleared) == c.result);
        OA_CHECK(events.calls.empty());
        OA_CHECK(std::memcmp(&game, &before, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(&units, &expected, sizeof(units)) == 0);
    }
}

} // namespace

int main() {
    radar_slot();
    load_markers();
    check_groups();
    check_drags();
    return oa::test::check_exit_status();
}
