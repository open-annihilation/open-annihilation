// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match terrain, object placement and removal.
#include "oa/kingdoms/sim/features/objects.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/features/tests/cases/objects_test.txt"
};

enum LocateBuffer : int8_t {
    locate_game,
    locate_plots,
    locate_defs,
    locate_point,
    locate_cell,
    locate_size
};

struct LocateCase {
    const char* name{};
    oa::test::Ref position{};
    oa::test::Ref anchor{};
    oa::test::Ref extent{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint16_t plots_index{};
    uint16_t plots_continuation{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint32_t cell_tile{};
    oa::test::Ref match{};
    uint16_t result{};
    /// Index into locate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& locate_cases = reference_file.cases<LocateCase, 9>("locate");
inline const auto& locate_changes = reference_file.changes<21>("locate");

enum CentreBuffer : int8_t { centre_game, centre_plots, centre_defs, centre_cell, centre_point };

struct CentreCase {
    const char* name{};
    oa::test::Ref out{};
    oa::test::Ref anchor{};
    oa::test::Ref definition{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint16_t plots_index{};
    uint16_t plots_continuation{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    uint32_t cell_tile{};
    oa::test::Ref match{};
    oa::test::Ref result{};
    /// Index into centre_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& centre_cases = reference_file.cases<CentreCase, 5>("centre");
inline const auto& centre_changes = reference_file.changes<60>("centre");

enum TakeBuffer : int8_t { take_game, take_anims };

struct TakeCase {
    const char* name{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t anims_deep{};
    uint32_t anims_owner{};
    uint32_t anims_attachment{};
    uint32_t anims_last{};
    uint32_t anims_first{};
    uint32_t anims_second{};
    uint32_t anims_third{};
    uint32_t anims_model{};
    oa::test::Ref anims_effect{};
    uint8_t anims_allow{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into take_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& take_cases = reference_file.cases<TakeCase, 4>("take");
inline const auto& take_changes = reference_file.changes<84>("take");

enum RemoveBuffer : int8_t {
    remove_game,
    remove_plots,
    remove_defs,
    remove_anims,
    remove_sites,
    remove_object,
    remove_table
};

struct RemoveCase {
    const char* name{};
    oa::test::Ref target{};
    uint32_t force{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t game_unit{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint16_t plots_beyond_x{};
    uint16_t plots_beyond_z{};
    uint16_t plots_east_marks{};
    uint16_t plots_tile{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_east{};
    uint16_t plots_south{};
    uint16_t plots_far{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint32_t defs_old_size{};
    uint32_t defs_old_flags{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    uint32_t defs_model{};
    uint32_t defs_palette{};
    /// Bit pattern.
    uint32_t defs_sacred{};
    uint8_t defs_height{};
    uint32_t defs_flags{};
    uint32_t anims_deep{};
    uint32_t anims_owner{};
    uint32_t anims_attachment{};
    uint32_t anims_last{};
    uint32_t anims_first{};
    uint32_t anims_second{};
    uint32_t anims_third{};
    uint32_t anims_model{};
    oa::test::Ref anims_effect{};
    uint8_t anims_allow{};
    uint32_t sites_site0{};
    uint32_t sites_site1{};
    uint32_t sites_site2{};
    oa::test::Ref object_table{};
    oa::test::Ref match{};
    oa::test::Ref begin{};
    oa::test::Ref end{};
    oa::test::Ref limit{};
    int32_t result{};
    /// Index into remove_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remove_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RemoveCalled : uint8_t { remove_calls_stamp, remove_calls_release, remove_calls_destroy };

using RemoveCall = oa::test::Call<RemoveCalled, 2>;

inline const auto& remove_cases = reference_file.cases<RemoveCase, 10>("remove");
inline const auto& remove_changes = reference_file.changes<95>("remove");
inline const auto& remove_calls = reference_file.calls<RemoveCalled, 2, 13>("remove");

enum PlaceBuffer : int8_t {
    place_game,
    place_plots,
    place_defs,
    place_anims,
    place_sites,
    place_point,
    place_angles,
    place_model,
    place_bounds
};

struct PlaceCase {
    const char* name{};
    oa::test::Ref target{};
    uint16_t index{};
    oa::test::Ref position{};
    oa::test::Ref rotation{};
    uint8_t metal{};
    oa::test::Ref game_anims{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t game_unit{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint16_t plots_beyond_x{};
    uint16_t plots_beyond_z{};
    uint16_t plots_east_marks{};
    uint16_t plots_tile{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_east{};
    uint16_t plots_south{};
    uint16_t plots_far{};
    uint16_t plots_back{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint32_t defs_old_size{};
    uint32_t defs_old_flags{};
    uint16_t defs_sx{};
    uint16_t defs_sz{};
    uint32_t defs_model{};
    uint32_t defs_palette{};
    /// Bit pattern.
    uint32_t defs_sacred{};
    uint8_t defs_height{};
    uint32_t defs_flags{};
    uint32_t anims_deep{};
    uint32_t anims_owner{};
    uint32_t anims_attachment{};
    uint32_t anims_last{};
    uint32_t anims_first{};
    uint32_t anims_second{};
    uint32_t anims_third{};
    uint32_t anims_model{};
    oa::test::Ref anims_effect{};
    uint8_t anims_allow{};
    uint32_t sites_site0{};
    uint32_t sites_site1{};
    uint32_t sites_site2{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    int16_t angles_xy{};
    int16_t angles_xz{};
    int16_t angles_yz{};
    oa::test::Ref match{};
    oa::test::Ref begin{};
    oa::test::Ref end{};
    oa::test::Ref limit{};
    oa::test::Ref result{};
    /// Index into place_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into place_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlaceCalled : uint8_t {
    place_calls_stamp,
    place_calls_release,
    place_calls_create,
    place_calls_reserve,
    place_calls_bind
};

using PlaceCall = oa::test::Call<PlaceCalled, 5>;

inline const auto& place_cases = reference_file.cases<PlaceCase, 16>("place");
inline const auto& place_changes = reference_file.changes<590>("place");
inline const auto& place_calls = reference_file.calls<PlaceCalled, 5, 31>("place");

/// Exposes a fixture or array as a byte buffer.
template <class T>
std::span<std::byte> bytes(T& value) {
    return std::as_writable_bytes(std::span{&value, 1});
}

/// Builds the expected state by changing only the recorded bytes.
template <class Row, class Change, class... Buffers>
void apply_changes(const Row& row, const Change& changes, Buffers&... buffers) {
    std::array<std::span<std::byte>, sizeof...(buffers)> storage{bytes(buffers)...};
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        const auto buffer = static_cast<std::size_t>(change.buffer);
        OA_CHECK(buffer < storage.size());
        if (buffer >= storage.size())
            continue;
        OA_CHECK(change.offset < storage[buffer].size());
        if (change.offset < storage[buffer].size())
            storage[buffer][change.offset] = std::byte{change.value};
    }
}

/// Fills a packed array, including bytes that the operation must leave alone.
template <class T>
void fill(T& value, uint8_t byte) {
    const auto buffer = bytes(value);
    std::fill(buffer.begin(), buffer.end(), std::byte{byte});
}

/// Writes the two bytes shared by slot numbers and backwards offsets.
void set_slot(map::MapPlot& plot, uint16_t slot) {
    plot.back_z = static_cast<uint8_t>(slot);
    plot.back_x = static_cast<uint8_t>(slot >> 8);
}

/// Splits a packed tile into its stored coordinates.
movement::PathTile tile(uint32_t pair) {
    return {static_cast<uint16_t>(pair), static_cast<uint16_t>(pair >> 16)};
}

constexpr oa_ref32 effect_token = 83;
constexpr oa_ref32 model_token = 84;
constexpr oa_ref32 bounds_token = 85;
constexpr std::size_t bounds_offset = 372;

/// Supplies only storage owned by the match and the attached model service.
struct State {
    KingdomsGame game{};
    std::array<map::MapPlot, 16> plots{};
    std::array<KingdomsFeature, 2> defs{};
    std::array<FeatureAnimation, 514> anims{};
    std::array<movement::PathShoreSample, 4> sites{};
    std::array<std::byte, 384> model{};

    /// Checks all the mutable bytes and the definitions.
    void check(const State& expected) const {
        OA_CHECK(std::memcmp(&game, &expected.game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&plots, &expected.plots, sizeof plots) == 0);
        OA_CHECK(std::memcmp(&defs, &expected.defs, sizeof defs) == 0);
        OA_CHECK(std::memcmp(&anims, &expected.anims, sizeof anims) == 0);
        OA_CHECK(std::memcmp(&sites, &expected.sites, sizeof sites) == 0);
        OA_CHECK(model == expected.model);
    }

    /// Writes the common map dimensions, corner heights and footprint.
    template <class Row>
    void terrain(const Row& row) {
        game.map_tiles_x = row.game_width;
        game.map_tiles_y = row.game_height;
        game.feature_defs = 2;
        game.plot_memory = 3;
        plots[5].height = row.plots_h5;
        plots[6].height = row.plots_h6;
        plots[9].height = row.plots_h9;
        plots[10].height = row.plots_h10;
        set_slot(plots[10], row.plots_back);
        defs[1].footprint_x = row.defs_sx;
        defs[1].footprint_z = row.defs_sz;
    }

    /// Loads the anchor and the cell one row and column beyond it.
    template <class Row>
    void lookup(const Row& row) {
        terrain(row);
        plots[5].feature = row.plots_index;
        plots[10].feature = row.plots_continuation;
    }

    /// Seeds the three list heads and each pair of links.
    template <class Row>
    void pool(const Row& row) {
        game.feature_anim = 4;
        game.feature_index = row.game_active;
        game.feature_slot = row.game_settled;
        game.feature_extra = static_cast<uint32_t>(row.game_free);
        fill(anims, 0xa7);
        const std::array links{row.anims_first, row.anims_second, row.anims_third};
        for (std::size_t i = 0; i < links.size(); ++i) {
            anims[i].next = static_cast<int16_t>(links[i]);
            anims[i].prev = static_cast<int16_t>(links[i] >> 16);
        }
        anims[1].model = row.anims_model;
        anims[1].effect = row.anims_effect.buffer < 0
                              ? static_cast<oa_ref32>(row.anims_effect.offset)
                              : effect_token;
        anims[1].allow = row.anims_allow;
        anims[257].next = static_cast<int16_t>(row.anims_deep);
        anims[257].prev = static_cast<int16_t>(row.anims_deep >> 16);
        anims[257].model = row.anims_owner;
        anims[257].effect = row.anims_attachment;
        anims[513].next = static_cast<int16_t>(row.anims_last);
        anims[513].prev = static_cast<int16_t>(row.anims_last >> 16);
    }

    /// Supplies a shared match to the placement and removal cases.
    template <class Row>
    FeatureObjects prepare(const Row& row, FeatureObjectHooks hooks) {
        fill(plots, 0xff);
        terrain(row);
        pool(row);
        game.feature_unit = row.game_unit;
        plots[5].feature = row.plots_tile;
        plots[5].marks = row.plots_marks;
        set_slot(plots[5], row.plots_slot);
        plots[6].feature = row.plots_east;
        plots[6].marks = row.plots_east_marks;
        plots[7].feature = row.plots_beyond_x;
        plots[13].feature = row.plots_beyond_z;
        plots[9].feature = row.plots_south;
        plots[10].feature = row.plots_far;
        defs[0].footprint_x = static_cast<uint16_t>(row.defs_old_size);
        defs[0].footprint_z = static_cast<uint16_t>(row.defs_old_size >> 16);
        defs[0].flags = row.defs_old_flags;
        defs[1].model = row.defs_model;
        defs[1].palette = row.defs_palette;
        defs[1].sacred_site = std::bit_cast<float>(row.defs_sacred);
        defs[1].height = row.defs_height;
        defs[1].flags = row.defs_flags;
        fill(sites, 3);
        sites[0].tile = tile(row.sites_site0);
        sites[1].tile = tile(row.sites_site1);
        sites[2].tile = tile(row.sites_site2);
        const auto count =
            static_cast<std::size_t>(row.end.offset - row.begin.offset) / sizeof(sites[0]);
        return {game, plots, defs, anims, sites, count, hooks};
    }
};

/// Checks both optional outputs, including sentinel bytes on a miss.
void check_lookup() {
    for (const auto& row : locate_cases) {
        auto state = std::make_unique<State>();
        state->lookup(row);
        auto expected = std::make_unique<State>(*state);
        map::CellPoint point{row.point_x, row.point_y, row.point_z};
        uint32_t anchor = row.cell_tile;
        uint32_t extent = 0xcdcdcdcd;
        auto wanted_anchor = anchor;
        auto wanted_extent = extent;
        auto wanted_point = point;
        apply_changes(
            row,
            locate_changes,
            expected->game,
            expected->plots,
            expected->defs,
            wanted_point,
            wanted_anchor,
            wanted_extent
        );
        const auto index = sim_feature_at_point(
            state->game,
            state->plots,
            state->defs,
            point,
            row.anchor.buffer == locate_cell ? &anchor : nullptr,
            row.extent.buffer == locate_size ? &extent : nullptr
        );
        OA_CHECK(index == row.result);
        OA_CHECK(anchor == wanted_anchor);
        OA_CHECK(extent == wanted_extent);
        OA_CHECK(std::memcmp(&point, &wanted_point, sizeof point) == 0);
        state->check(*expected);
    }
}

/// Checks ground interpolation, edges and the signed half-cell arithmetic.
void check_centre() {
    for (const auto& row : centre_cases) {
        auto state = std::make_unique<State>();
        state->lookup(row);
        auto expected = std::make_unique<State>(*state);
        auto anchor = row.cell_tile;
        map::CellPoint wanted{};
        fill(wanted, 0xc3);
        apply_changes(
            row, centre_changes, expected->game, expected->plots, expected->defs, anchor, wanted
        );
        const auto index =
            static_cast<std::size_t>(row.definition.offset) / sizeof(KingdomsFeature);
        const auto point =
            sim_feature_centre(state->game, state->plots, row.cell_tile, state->defs[index]);
        OA_CHECK(row.result.buffer == centre_point && row.result.offset == 0);
        OA_CHECK(std::memcmp(&point, &wanted, sizeof point) == 0);
        OA_CHECK(anchor == row.cell_tile);
        state->check(*expected);
    }
}

/// Checks every cleared and preserved field and all links.
void check_take() {
    for (const auto& row : take_cases) {
        auto state = std::make_unique<State>();
        state->pool(row);
        auto expected = std::make_unique<State>(*state);
        apply_changes(row, take_changes, expected->game, expected->anims);
        FeatureObjects objects{state->game, state->plots, state->defs, state->anims};
        OA_CHECK(sim_take_feature_slot(objects) == row.result);
        state->check(*expected);
    }
}

/// Matches service calls in order, rejecting extra calls.
template <class Call>
struct Log {
    std::span<const Call> pending{};

    /// Advances by one call and checks its identity and argument count.
    const Call& take(uint8_t operation, uint8_t count) {
        if (pending.empty()) {
            OA_CHECK(false);
            static constexpr Call missing{};
            return missing;
        }
        const auto& call = pending.front();
        pending = pending.subspan(1);
        OA_CHECK(call.called == operation);
        OA_CHECK(call.argument_count == count);
        return call;
    }
};

/// Checks releases before movement cost changes, even for a picture with a slot.
void check_remove() {
    for (const auto& row : remove_cases) {
        auto state = std::make_unique<State>();
        Log<RemoveCall> log{std::span{remove_calls}.subspan(row.first_call, row.call_count)};
        FeatureObjectHooks hooks{&log};
        hooks.stamp = [](void* ctx, uint32_t cell, uint32_t footprint) {
            const auto& call = static_cast<Log<RemoveCall>*>(ctx)->take(remove_calls_stamp, 2);
            OA_CHECK(cell == call.arguments[0].offset);
            OA_CHECK(footprint == call.arguments[1].offset);
        };
        hooks.release_model = [](void* ctx, oa_ref32 model) {
            const auto& call = static_cast<Log<RemoveCall>*>(ctx)->take(remove_calls_release, 1);
            OA_CHECK(model == call.arguments[0].offset);
        };
        hooks.release_effect = [](void* ctx, oa_ref32 effect, int32_t free_memory) {
            const auto& call = static_cast<Log<RemoveCall>*>(ctx)->take(remove_calls_destroy, 2);
            OA_CHECK(effect == effect_token && call.arguments[0].buffer == remove_object);
            OA_CHECK(free_memory == call.arguments[1].offset);
        };
        auto objects = state->prepare(row, hooks);
        auto expected = std::make_unique<State>(*state);
        apply_changes(
            row,
            remove_changes,
            expected->game,
            expected->plots,
            expected->defs,
            expected->anims,
            expected->sites
        );
        auto* target =
            &state->plots[static_cast<std::size_t>(row.target.offset) / sizeof(map::MapPlot)];
        // An off-map cell is missing just like the empty terrain entry.
        if (std::string_view(row.name) == "empty")
            OA_CHECK(net_test_feature_cell(objects, nullptr, row.force) == row.result);
        OA_CHECK(net_test_feature_cell(objects, target, row.force) == row.result);
        OA_CHECK(log.pending.empty());
        OA_CHECK(objects.site_count == 3);
        state->check(*expected);
    }
}

/// Stores bound references in the model owner's own memory.
struct Models {
    Log<PlaceCall> log;
    State& state;

    /// Returns the services used while placing a model.
    FeatureObjectHooks hooks() {
        FeatureObjectHooks services{this};
        services.stamp = [](void* ctx, uint32_t cell, uint32_t footprint) {
            const auto& call = static_cast<Models*>(ctx)->log.take(place_calls_stamp, 2);
            OA_CHECK(cell == call.arguments[0].offset);
            OA_CHECK(footprint == call.arguments[1].offset);
        };
        services.create_model = [](void* ctx, oa_ref32 model, oa_ref32 palette) {
            const auto& call = static_cast<Models*>(ctx)->log.take(place_calls_create, 2);
            OA_CHECK(model == call.arguments[0].offset);
            OA_CHECK(palette == call.arguments[1].offset);
            OA_CHECK(call.result.buffer == place_model);
            return model_token;
        };
        services.bind_bounds = [](void* ctx, oa_ref32 model, const FeatureBounds& bounds) {
            auto& owner = *static_cast<Models*>(ctx);
            OA_CHECK(model == model_token);
            const auto& reserve = owner.log.take(place_calls_reserve, 1);
            OA_CHECK(reserve.arguments[0].offset == 32);
            OA_CHECK(reserve.result.buffer == place_bounds);
            const auto& call = owner.log.take(place_calls_bind, 5);
            OA_CHECK(call.arguments[0].buffer == place_bounds);
            OA_CHECK(call.arguments[1].offset == bounds.unit);
            OA_CHECK(call.arguments[2].offset == bounds.radius);
            OA_CHECK(call.arguments[3].offset == bounds.height);
            OA_CHECK(call.arguments[4].offset == bounds.range);
            OA_CHECK(call.result.buffer == place_bounds);
            std::memcpy(
                owner.state.model.data() + bounds_offset, &bounds_token, sizeof bounds_token
            );
        };
        return services;
    }
};

/// Checks placement calls, full buffers and partial removals on failure.
void check_place() {
    for (const auto& row : place_cases) {
        auto state = std::make_unique<State>();
        Models models{{std::span{place_calls}.subspan(row.first_call, row.call_count)}, *state};
        auto objects = state->prepare(row, models.hooks());
        auto expected = std::make_unique<State>(*state);
        const map::CellPoint point{row.point_x, row.point_y, row.point_z};
        const core::battle::AxisAngles angles{row.angles_xy, row.angles_xz, row.angles_yz};
        auto wanted_point = point;
        auto wanted_angles = angles;
        apply_changes(
            row,
            place_changes,
            expected->game,
            expected->plots,
            expected->defs,
            expected->anims,
            expected->sites,
            wanted_point,
            wanted_angles,
            expected->model
        );
        FeatureAnimation* result = nullptr;
        if (row.result.buffer == place_anims) {
            const auto slot =
                static_cast<std::size_t>(row.result.offset) / sizeof(FeatureAnimation);
            result = &state->anims[slot];
            // The model and its bounds are references into different buffers.
            // Compare them using the same tokens as the model owner.
            oa_ref32 attached{};
            std::memcpy(&attached, expected->model.data() + bounds_offset, sizeof attached);
            OA_CHECK(attached != 0 && expected->anims[slot].model != 0);
            OA_CHECK(attached != expected->anims[slot].model);
            std::memcpy(expected->model.data() + bounds_offset, &bounds_token, sizeof bounds_token);
            expected->anims[slot].model = model_token;
        } else {
            OA_CHECK(row.result.buffer == -1 && row.result.offset == 0);
        }
        auto* target =
            &state->plots[static_cast<std::size_t>(row.target.offset) / sizeof(map::MapPlot)];
        if (expected->sites[3].live == 1) {
            oa::test::expect_abort([&] {
                objects.sites = objects.sites.first(objects.site_count);
                (void)net_place_map_object(
                    objects,
                    target,
                    row.index,
                    row.position.buffer == place_point ? &point : nullptr,
                    row.rotation.buffer == place_angles ? &angles : nullptr,
                    row.metal
                );
            });
        }
        auto* actual = net_place_map_object(
            objects,
            target,
            row.index,
            row.position.buffer == place_point ? &point : nullptr,
            row.rotation.buffer == place_angles ? &angles : nullptr,
            row.metal
        );
        OA_CHECK(actual == result);
        OA_CHECK(models.log.pending.empty());
        OA_CHECK(objects.site_count == (expected->sites[3].live == 1 ? 4u : 3u));
        OA_CHECK(std::memcmp(&point, &wanted_point, sizeof point) == 0);
        OA_CHECK(std::memcmp(&angles, &wanted_angles, sizeof angles) == 0);
        state->check(*expected);
    }
}

enum RemainsBuffer : int8_t {
    remains_game,
    remains_unit,
    remains_type,
    remains_defs,
    remains_grid,
    remains_slot
};

struct RemainsCase {
    const char* name{};
    oa::test::Ref source{};
    int32_t level{};
    int32_t effect{};
    int32_t stone{};
    int32_t ice{};
    oa::test::Ref game_features{};
    uint8_t game_sea{};
    int32_t game_width{};
    int32_t game_depth{};
    oa::test::Ref game_plots{};
    oa::test::Ref unit_definition{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_cx{};
    int16_t unit_cz{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    uint8_t unit_seat{};
    uint16_t type_corpse{};
    uint16_t type_stone{};
    uint16_t type_ice{};
    int16_t type_dx{};
    int16_t type_dz{};
    uint32_t type_flags{};
    uint16_t defs_next{};
    uint16_t defs_later{};
    uint32_t defs_duration{};
    uint32_t defs_second{};
    uint32_t defs_third{};
    uint32_t defs_fourth{};
    uint8_t grid_height{};
    uint16_t slot_id{};
    int32_t slot_vy{};
    int32_t slot_vz{};
    int32_t slot_timer{};
    int32_t slot_sink{};
    oa::test::Ref match{};
    /// Index into remains_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remains_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RemainsCalled : uint8_t { remains_calls_place, remains_calls_column };

inline const auto& remains_cases = reference_file.cases<RemainsCase, 18>("remains");
inline const auto& remains_changes = reference_file.changes<24>("remains");
inline const auto& remains_calls = reference_file.calls<RemainsCalled, 5, 22>("remains");

void check_remains() {
    // Low words of the recorded placement arguments in call order.
    constexpr std::array<uint16_t, 13> choices{0, 2, 3, 0, 1, 2, 0, 2, 0, 0, 0, 0, 0};
    size_t used = 0;
    for (const auto& c : remains_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->map_tiles_x = c.game_width;
        game->map_tiles_y = c.game_depth;
        game->sea_level = c.game_sea;
        game->feature_extra = 0;
        game->feature_index = game->feature_slot = -1;
        KingdomsUnit unit{};
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        unit.cell[0] = c.unit_cx;
        unit.cell[1] = c.unit_cz;
        unit.bank = c.unit_bank;
        unit.heading = c.unit_heading;
        unit.pitch = c.unit_pitch;
        unit.seat_byte = c.unit_seat;
        KingdomsUnitDef kind{};
        kind.corpse = c.type_corpse;
        kind.stone = c.type_stone;
        kind.frozen = c.type_ice;
        kind.corpse_adjust_x = c.type_dx;
        kind.corpse_adjust_z = c.type_dz;
        kind.trait_flags = c.type_flags;
        std::array<map::MapPlot, 16> plots{};
        for (auto& plot : plots)
            plot.feature = map::feature_none;
        plots[5].height = c.grid_height;
        std::array<KingdomsFeature, 4> defs{};
        for (auto& def : defs)
            def.footprint_x = def.footprint_z = 1;
        defs[0].dead_feature = c.defs_next;
        defs[1].dead_feature = c.defs_later;
        defs[0].decompose_time = c.defs_duration;
        defs[1].decompose_time = c.defs_second;
        defs[2].decompose_time = c.defs_third;
        defs[3].decompose_time = c.defs_fourth;
        FeatureAnimation slot{};
        slot.next = slot.prev = -1;
        slot.velocity_y = c.slot_vy;
        slot.velocity_z = c.slot_vz;
        FeatureAnimation expected = slot;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& delta = remains_changes[c.first_change + i];
            OA_CHECK(delta.buffer == remains_slot);
            reinterpret_cast<uint8_t*>(&expected)[delta.offset] = delta.value;
        }
        const auto* call = c.call_count ? &remains_calls[c.first_call] : nullptr;
        if (call && call->result.buffer != remains_slot)
            for (auto& def : defs)
                def.flags |= OA_KINGDOMS_FEATURE_PICTURE;

        struct Trace {
            uint32_t stamps{}, models{}, bounds{};
        } trace;

        FeatureObjects objects{*game, plots, defs, {&slot, 1}};
        objects.hooks.context = &trace;
        objects.hooks.stamp = [](void* context, uint32_t, uint32_t) {
            ++static_cast<Trace*>(context)->stamps;
        };
        objects.hooks.create_model = [](void* context, oa_ref32, oa_ref32) {
            return ++static_cast<Trace*>(context)->models;
        };
        objects.hooks.bind_bounds = [](void* context, oa_ref32, const FeatureBounds&) {
            ++static_cast<Trace*>(context)->bounds;
        };
        sim_place_unit_remains(
            objects,
            unit,
            kind,
            c.level,
            c.effect,
            static_cast<uint8_t>(c.stone),
            static_cast<uint8_t>(c.ice)
        );
        OA_CHECK(trace.stamps == (call ? 1u : 0u));
        OA_CHECK(trace.models == (call && call->result.buffer == remains_slot ? 1u : 0u));
        OA_CHECK(trace.bounds == trace.models);
        if (!call)
            continue;
        OA_CHECK(call->called == remains_calls_place && call->arguments[0].buffer == remains_grid);
        const auto& plot =
            plots.at(static_cast<size_t>(call->arguments[0].offset) / sizeof(map::MapPlot));
        OA_CHECK(plot.feature == choices.at(used++));
        OA_CHECK(plot.metal == static_cast<uint8_t>(call->arguments[4].offset));
        if (call->result.buffer != remains_slot)
            continue;
        OA_CHECK(slot.definition == plot.feature);
        OA_CHECK(slot.pos_x == c.unit_x && slot.pos_y == c.unit_y && slot.pos_z == c.unit_z);
        OA_CHECK(
            static_cast<uint16_t>(slot.angle_xy) == c.unit_bank &&
            static_cast<uint16_t>(slot.angle_xz) == c.unit_heading &&
            static_cast<uint16_t>(slot.angle_yz) == c.unit_pitch
        );
        OA_CHECK(slot.velocity_y == expected.velocity_y && slot.velocity_z == expected.velocity_z);
        OA_CHECK(
            slot.sink_ticks == expected.sink_ticks && slot.decompose_time == expected.decompose_time
        );
    }
    OA_CHECK(used == choices.size());
}

/// Under units.airborne-wrecks-fall a wreck at rest above dry ground starts down.
void check_falling_wreck() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = game->map_tiles_y = 4;
    std::array<map::MapPlot, 16> plots{};
    std::array<KingdomsFeature, 1> defs{};
    defs[0].footprint_x = defs[0].footprint_z = 1;
    KingdomsUnitDef kind{};
    KingdomsUnit unit{};
    unit.cell[0] = unit.cell[1] = 1;
    unit.pos_x = unit.pos_z = 24 << 16;
    const auto speed = [&](int32_t height, bool rule) {
        for (auto& plot : plots) {
            plot.feature = map::feature_none;
            plot.height = 10;
        }
        game->feature_extra = 0;
        game->feature_index = game->feature_slot = -1;
        FeatureAnimation slot{};
        slot.next = slot.prev = -1;
        unit.pos_y = height << 16;
        FeatureObjects objects{*game, plots, defs, {&slot, 1}};
        objects.airborne_wrecks_fall = rule;
        objects.hooks.stamp = [](void*, uint32_t, uint32_t) {};
        objects.hooks.create_model = [](void*, oa_ref32, oa_ref32) { return oa_ref32{1}; };
        objects.hooks.bind_bounds = [](void*, oa_ref32, const FeatureBounds&) {};
        sim_place_unit_remains(objects, unit, kind, 1, 0, 0, 0);
        OA_CHECK(plots[5].feature == 0);
        return slot.velocity_y;
    };
    OA_CHECK(speed(80, false) == 0);
    OA_CHECK(speed(80, true) == -1);
    OA_CHECK(speed(10, true) == 0);
}

} // namespace

int main() {
    check_lookup();
    check_centre();
    check_take();
    check_remove();
    check_remains();
    check_falling_wreck();
    check_place();
    return oa::test::check_exit_status();
}
