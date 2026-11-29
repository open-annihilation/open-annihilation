// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "renderer_live_models.hpp"
#include "oa/present/gpu_world/card_rotation.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <span>

namespace oa::app::renderer_live_scene {
namespace parallel_model_cards_detail {

inline constexpr uint32_t first_shadow_depth = 65534;
inline constexpr uint32_t shadow_depth_divisor = 65535;
inline constexpr uint32_t maximum_shadow_depths = 65000;
inline constexpr uint32_t corner_mask = (uint32_t{1} << renderer_live_gpu::model_corner_bits) - 1;

/// Returns one shadow's depth, using the ordinary cast's expression order.
[[nodiscard]] inline float shadow_depth(uint32_t index) noexcept {
    return static_cast<float>(first_shadow_depth - index) / float{shadow_depth_divisor};
}

/// Tests a range without overflowing either end.
[[nodiscard]] inline bool within(std::size_t first, std::size_t count, std::size_t size) noexcept {
    return first <= size && count <= size - first;
}

/// Checks the records a model run's relative indices name.
[[nodiscard]] inline bool runs_valid(const ModelCards& cards, bool shadow) noexcept {
    const auto& runs = shadow ? cards.cast_runs : cards.runs;
    const auto& indices = shadow ? cards.cast_indices : cards.indices;
    const auto instances = shadow ? cards.casts.size() : cards.instances.size();
    for (const auto& run : runs) {
        if (!within(run.first_index, run.index_count, indices.size()) || run.index_count % 3 != 0 ||
            run.first_instance > instances)
            return false;
        for (std::size_t at = run.first_index; at < std::size_t{run.first_index} + run.index_count;
             ++at) {
            const auto encoded = indices[at];
            const auto relative = encoded >> renderer_live_gpu::model_corner_bits;
            if (relative >= renderer_live_gpu::model_run_instances ||
                relative >= instances - run.first_instance)
                return false;
            const auto index = std::size_t{run.first_instance} + relative;
            const auto instance = shadow ? cards.casts[index].instance : index;
            if (instance >= cards.instances.size() ||
                (encoded & corner_mask) >= cards.instances[instance].corner_count)
                return false;
        }
    }
    return true;
}

/// Checks each ordered cast source without expanding repeated local corners.
[[nodiscard]] inline bool procedural_shadows_valid(const ModelCards& cards) noexcept {
    namespace gpu = renderer_live_gpu;
    const auto& stream = cards.shadow_indices;
    const auto& store = stream.patterns;
    if (stream.casts.size() != cards.casts.size() ||
        (store && store->patterns.size() > gpu::shadow_template_pattern_limit))
        return false;
    std::array<bool, gpu::shadow_template_pattern_limit> checked{};
    std::size_t next_cast{}, next_word{}, logical{};
    for (const auto& run : stream.runs) {
        if (run.first_cast != next_cast || run.cast_count == 0 ||
            run.cast_count > gpu::model_run_instances || run.first_index != 0 || run.pattern != 0 ||
            !within(run.first_cast, run.cast_count, cards.casts.size()) ||
            run.index_count % 3 != 0 || logical > gpu::largest_vertex_count ||
            run.index_count > gpu::largest_vertex_count - logical)
            return false;
        std::size_t run_indices{};
        for (std::size_t cast = run.first_cast; cast < std::size_t{run.first_cast} + run.cast_count;
             ++cast) {
            const auto& source = stream.casts[cast];
            const auto actor = cards.casts[cast].instance;
            if (actor >= cards.instances.size() || source.index_count % 3 != 0 ||
                source.index_count > run.index_count - run_indices)
                return false;
            run_indices += source.index_count;
            const auto& instance = cards.instances[actor];
            if (source.pattern == 0) {
                if (source.first_index != next_word ||
                    !within(source.first_index, source.index_count, stream.indices.size()))
                    return false;
                next_word += source.index_count;
                for (std::size_t at = source.first_index; at < next_word; ++at)
                    if (stream.indices[at] > corner_mask ||
                        stream.indices[at] >= instance.corner_count)
                        return false;
                continue;
            }
            if (!store || source.pattern > store->patterns.size() || source.first_index != 0 ||
                cards.casts[cast].kind != gpu::shadow_cast_picture)
                return false;
            const auto named = source.pattern - 1;
            const auto& pattern = store->patterns[named];
            if (pattern.indices_per_cast == 0 || pattern.indices_per_cast % 3 != 0 ||
                source.index_count != pattern.indices_per_cast ||
                pattern.type_corner_count > corner_mask + 1 || pattern.selected_mask == 0 ||
                instance.corners != pattern.type_corners ||
                instance.corner_count != pattern.type_corner_count || instance.piece_count > 64 ||
                (instance.piece_count < 64 &&
                 (pattern.selected_mask >> instance.piece_count) != 0) ||
                !within(
                    pattern.first_index,
                    std::size_t{pattern.indices_per_cast} * gpu::model_run_instances,
                    store->indices.size()
                ))
                return false;
            if (!checked[named]) {
                for (std::size_t at = pattern.first_index;
                     at < std::size_t{pattern.first_index} + pattern.indices_per_cast;
                     ++at)
                    if (store->indices[at] >= pattern.type_corner_count)
                        return false;
                checked[named] = true;
            }
        }
        if (run_indices != run.index_count)
            return false;
        next_cast += run.cast_count;
        logical += run.index_count;
    }
    return next_cast == cards.casts.size() && next_word == stream.indices.size() &&
           logical == stream.logical_indices;
}

/// Checks compact run ownership and bindings without expanding repeated words.
[[nodiscard]] inline bool compact_shadows_valid(const ModelCards& cards) noexcept {
    namespace gpu = renderer_live_gpu;
    const auto& stream = cards.shadow_indices;
    if (!stream.enabled)
        return !stream.procedural && stream.indices.empty() && stream.runs.empty() &&
               stream.casts.empty() && stream.logical_indices == 0;
    if (!cards.cast_indices.empty() || !cards.cast_runs.empty() ||
        stream.logical_indices > gpu::largest_vertex_count ||
        stream.indices.size() > gpu::largest_vertex_count ||
        stream.candidate_count > stream.candidates.size())
        return false;
    const auto& store = stream.patterns;
    if (store && (store->revision == 0 || store->type_revision == 0 ||
                  store->keys.size() != store->patterns.size() ||
                  store->patterns.size() > gpu::shadow_template_pattern_limit ||
                  store->indices.size() > gpu::shadow_template_byte_limit / sizeof(uint32_t)))
        return false;
    if (stream.procedural)
        return procedural_shadows_valid(cards);
    if (!stream.casts.empty())
        return false;
    std::array<bool, gpu::shadow_template_pattern_limit> checked{};
    std::size_t next_cast{}, next_word{}, logical{};
    for (const auto& run : stream.runs) {
        if (run.first_cast != next_cast || run.cast_count == 0 ||
            run.cast_count > gpu::model_run_instances ||
            !within(run.first_cast, run.cast_count, cards.casts.size()) ||
            run.index_count % 3 != 0 || logical > gpu::largest_vertex_count ||
            run.index_count > gpu::largest_vertex_count - logical)
            return false;
        next_cast += run.cast_count;
        logical += run.index_count;
        if (run.pattern == 0) {
            if (run.first_index != next_word ||
                !within(run.first_index, run.index_count, stream.indices.size()))
                return false;
            next_word += run.index_count;
            for (std::size_t at = run.first_index; at < next_word; ++at) {
                const auto encoded = stream.indices[at];
                const auto relative = encoded >> gpu::model_corner_bits;
                if (relative >= run.cast_count)
                    return false;
                const auto actor = cards.casts[run.first_cast + relative].instance;
                if (actor >= cards.instances.size() ||
                    (encoded & corner_mask) >= cards.instances[actor].corner_count)
                    return false;
            }
            continue;
        }
        if (!store || run.pattern > store->patterns.size() || run.first_index != 0 ||
            run.cast_count < gpu::shadow_template_minimum_casts)
            return false;
        const auto named = run.pattern - 1;
        const auto& pattern = store->patterns[named];
        if (pattern.indices_per_cast == 0 || pattern.indices_per_cast % 3 != 0 ||
            uint64_t{pattern.indices_per_cast} * run.cast_count != run.index_count ||
            pattern.type_corner_count > corner_mask + 1 ||
            !within(
                pattern.first_index,
                std::size_t{pattern.indices_per_cast} * gpu::model_run_instances,
                store->indices.size()
            ))
            return false;
        if (!checked[named]) {
            for (std::size_t at = pattern.first_index;
                 at < std::size_t{pattern.first_index} + pattern.indices_per_cast;
                 ++at)
                if (store->indices[at] >= pattern.type_corner_count)
                    return false;
            checked[named] = true;
        }
        for (uint32_t cast = run.first_cast; cast < run.first_cast + run.cast_count; ++cast) {
            const auto actor = cards.casts[cast].instance;
            if (actor >= cards.instances.size() ||
                cards.instances[actor].corners != pattern.type_corners ||
                cards.instances[actor].corner_count != pattern.type_corner_count)
                return false;
        }
    }
    return next_cast == cards.casts.size() && next_word == stream.indices.size() &&
           logical == stream.logical_indices;
}

/// Requires one format and one immutable frame snapshot across joined bands.
[[nodiscard]] inline bool
same_shadow_stream(const ModelCards& into, const ModelCards& from) noexcept {
    const auto& a = into.shadow_indices;
    const auto& b = from.shadow_indices;
    return a.enabled == b.enabled && a.procedural == b.procedural &&
           (!a.enabled ||
            (a.patterns.get() == b.patterns.get() && !a.patterns.owner_before(b.patterns) &&
             !b.patterns.owner_before(a.patterns)));
}

/// Checks a pass's owned ranges and its ordinary consecutive shadow depths.
[[nodiscard]] inline bool layout_valid(const ModelCards& cards) noexcept {
    namespace gpu = renderer_live_gpu;
    if ((!cards.shadow_indices.enabled &&
         (cards.shadow_indices.procedural || !cards.shadow_indices.casts.empty())) ||
        cards.positions.size() % 3 != 0 || cards.textures.size() % 4 != 0 ||
        cards.slot_states.size() != cards.textures.size() / 4 ||
        cards.instances.size() > gpu::largest_model_instance_count ||
        cards.positions.size() / 3 > gpu::largest_vertex_count ||
        cards.root_prefix_points.size() > gpu::largest_vertex_count ||
        cards.root_prefix_poses.size() > gpu::largest_model_instance_count ||
        cards.root_prefix_recipes.size() != cards.root_prefix_poses.size() ||
        cards.indices.size() > gpu::largest_vertex_count ||
        cards.cast_indices.size() > gpu::largest_vertex_count ||
        cards.casts.size() > gpu::largest_model_instance_count * 2 ||
        cards.cast_depths > maximum_shadow_depths)
        return false;
    for (std::size_t index = 0; index < cards.root_prefix_poses.size(); ++index) {
        const auto& pose = cards.root_prefix_poses[index];
        const auto& recipe = cards.root_prefix_recipes[index];
        if (!recipe.geometry || !recipe.geometry->model ||
            !within(pose.first_point, pose.point_count, cards.root_prefix_points.size()) ||
            pose.point_count > recipe.geometry->points.size() ||
            pose.sine < -gpu::root_prefix_coefficient_one ||
            pose.sine > gpu::root_prefix_coefficient_one ||
            pose.cosine < -gpu::root_prefix_coefficient_one ||
            pose.cosine > gpu::root_prefix_coefficient_one || pose.sine != recipe.rotation.sine ||
            pose.cosine != recipe.rotation.cosine ||
            pose.placement !=
                std::array{recipe.placement.x, recipe.placement.y, recipe.placement.z})
            return false;
    }
    // Each placement's vertices after the one before's, its records among
    // the pass's.
    namespace card = present::gpu_world;
    if (cards.piece_records.size() % card::card_piece_words != 0 ||
        cards.placements.size() > gpu::largest_model_instance_count ||
        cards.placed_vertices > gpu::largest_vertex_count)
        return false;
    std::size_t placed{};
    for (const auto& placement : cards.placements) {
        if (placement.first_vertex != placed ||
            placement.record > cards.piece_records.size() / card::card_piece_words ||
            placement.vertex_count > cards.placed_vertices - placed)
            return false;
        placed += placement.vertex_count;
    }
    if (placed != cards.placed_vertices)
        return false;
    for (const auto& instance : cards.instances) {
        if (!within(instance.pieces, instance.piece_count, cards.piece_frames.size()) ||
            !within(instance.textures, instance.texture_count, cards.slot_states.size()) ||
            instance.corner_count > corner_mask + 1 || instance.position_count > corner_mask + 1 ||
            instance.piece_count > (uint32_t{1} << gpu::model_piece_shift) ||
            instance.texture_count > (uint32_t{1} << gpu::model_texture_bits))
            return false;
        if (instance.placement != 0) {
            if (instance.root_prefix != 0 || instance.placement > cards.placements.size() ||
                instance.positions != cards.placements[instance.placement - 1].first_vertex ||
                instance.position_count != cards.placements[instance.placement - 1].vertex_count)
                return false;
        } else if (instance.root_prefix == 0) {
            if (!within(instance.positions, instance.position_count, cards.positions.size() / 3))
                return false;
        } else {
            const auto prefix = instance.root_prefix - 1;
            if (prefix >= cards.root_prefix_poses.size() || instance.positions != 0 ||
                instance.position_count != cards.root_prefix_poses[prefix].point_count ||
                instance.piece_count != cards.root_prefix_recipes[prefix].geometry->objects.size())
                return false;
        }
    }
    for (const auto& table : cards.tables)
        if (table.first > cards.slot_states.size())
            return false;
    std::size_t listed_vertex = 0;
    for (const auto& listing : cards.listings) {
        if (listing.instance >= cards.instances.size() || listing.vertex < listed_vertex)
            return false;
        listed_vertex = listing.vertex;
    }
    for (const auto& unit : cards.units) {
        if ((unit.listed ? unit.marker || unit.first_index != 0
                         : !within(unit.first_index, unit.index_count, cards.indices.size())) ||
            unit.index_count % 3 != 0 ||
            (unit.marker ? unit.instance >= cards.markers.size()
                         : unit.instance >= cards.instances.size()))
            return false;
        if (unit.marker ? unit.root_prefix
                        : unit.root_prefix != (cards.instances[unit.instance].root_prefix != 0))
            return false;
    }
    uint32_t depths{};
    const renderer_live_gpu::ShadowCast* previous = nullptr;
    for (const auto& cast : cards.casts) {
        if (cast.instance >= cards.instances.size() || cast.kind > gpu::shadow_cast_cut)
            return false;
        if (previous != nullptr && cast.depth == previous->depth) {
            if (previous->kind != gpu::shadow_cast_cut || cast.kind != gpu::shadow_cast_sheared ||
                previous->instance != cast.instance)
                return false;
        } else {
            if (depths >= cards.cast_depths || cast.depth != shadow_depth(depths))
                return false;
            ++depths;
        }
        previous = &cast;
    }
    return depths == cards.cast_depths && runs_valid(cards, false) &&
           (cards.shadow_indices.enabled ? compact_shadows_valid(cards) : runs_valid(cards, true));
}

/// Tests an addition against the limit before performing it.
[[nodiscard]] inline bool fits(std::size_t first, std::size_t count, std::size_t limit) noexcept {
    return first <= limit && count <= limit - first;
}

/// What a band's placements were moved by when they joined another list.
struct PlacedBase {
    uint32_t vertices{};   ///< the placed vertices before them
    uint32_t placements{}; ///< the placements before them
};

/// Appends a band's piece records and placements, each record's parent and
/// each placement's records and vertices counted after those already
/// listed; capacity is reserved by the caller.
///
/// @param[in,out] into the earlier records and destination
/// @param from the following band
/// @return what its placed instances' vertices and placements move by
inline PlacedBase append_placements(ModelCards& into, const ModelCards& from) {
    namespace card = present::gpu_world;
    const PlacedBase base{
        static_cast<uint32_t>(into.placed_vertices), static_cast<uint32_t>(into.placements.size())
    };
    const auto records = static_cast<uint32_t>(into.piece_records.size() / card::card_piece_words);
    for (std::size_t word = 0; word < from.piece_records.size(); ++word) {
        const uint32_t value = from.piece_records[word];
        into.piece_records.push_back(
            word % card::card_piece_words == 0 && value != card::card_no_piece ? value + records
                                                                               : value
        );
    }
    for (auto placement : from.placements) {
        placement.record += records;
        placement.first_vertex += base.vertices;
        into.placements.push_back(placement);
    }
    into.placed_vertices += from.placed_vertices;
    return base;
}

} // namespace parallel_model_cards_detail

/// Tests whether an independent, marker-free model band can be joined.
///
/// Both lists must have their ordinary local shadow depths, before a scene
/// supplies the shadow map. A destination may already contain serial markers;
/// their shared fan and all its ranges stay where they were. Source lookup
/// caches are temporary and are not needed by the joined drawing or picking.
///
/// @param into the records already listed in drawing order
/// @param from the following independent band
/// @param vertex_base its first ordinary vertex in the destination pass
/// @return whether all layout checks and offset bounds pass, without mutation
[[nodiscard]] inline bool can_append_parallel_model_cards(
    const ModelCards& into, const ModelCards& from, std::size_t vertex_base
) noexcept {
    namespace detail = parallel_model_cards_detail;
    namespace gpu = renderer_live_gpu;
    constexpr auto word_limit = std::numeric_limits<uint32_t>::max();
    constexpr auto size_limit = std::numeric_limits<std::size_t>::max();
    if (into.shadow_indices.enabled || from.shadow_indices.enabled || &into == &from ||
        !from.markers.empty() || !from.marker_runs.empty() ||
        std::any_of(
            from.units.begin(), from.units.end(), [](const auto& unit) { return unit.marker; }
        ) ||
        !detail::layout_valid(into) || !detail::layout_valid(from) ||
        !detail::fits(
            into.instances.size(), from.instances.size(), gpu::largest_model_instance_count
        ) ||
        !detail::fits(
            into.positions.size() / 3, from.positions.size() / 3, gpu::largest_vertex_count
        ) ||
        !detail::fits(into.placed_vertices, from.placed_vertices, gpu::largest_vertex_count) ||
        !detail::fits(
            into.placements.size(), from.placements.size(), gpu::largest_model_instance_count
        ) ||
        !detail::fits(
            into.piece_records.size() / present::gpu_world::card_piece_words,
            from.piece_records.size() / present::gpu_world::card_piece_words,
            present::gpu_world::card_no_piece
        ) ||
        !detail::fits(
            into.root_prefix_points.size(),
            from.root_prefix_points.size(),
            gpu::largest_vertex_count
        ) ||
        !detail::fits(
            into.root_prefix_poses.size(),
            from.root_prefix_poses.size(),
            gpu::largest_model_instance_count
        ) ||
        !detail::fits(into.indices.size(), from.indices.size(), gpu::largest_vertex_count) ||
        !detail::fits(
            into.cast_indices.size(), from.cast_indices.size(), gpu::largest_vertex_count
        ) ||
        !detail::fits(
            into.casts.size(), from.casts.size(), gpu::largest_model_instance_count * 2
        ) ||
        !detail::fits(into.cast_depths, from.cast_depths, detail::maximum_shadow_depths) ||
        !detail::fits(into.piece_frames.size(), from.piece_frames.size(), word_limit) ||
        !detail::fits(into.textures.size(), from.textures.size(), word_limit) ||
        !detail::fits(into.vertices, from.vertices, gpu::largest_vertex_count) ||
        !detail::fits(into.units.size(), from.units.size(), size_limit) ||
        !detail::fits(into.tables.size(), from.tables.size(), size_limit) ||
        !detail::fits(into.runs.size(), from.runs.size(), size_limit) ||
        !detail::fits(into.listings.size(), from.listings.size(), size_limit) ||
        !detail::fits(into.cast_runs.size(), from.cast_runs.size(), size_limit))
        return false;
    for (const auto& listing : from.listings)
        if (!detail::fits(vertex_base, listing.vertex, size_limit))
            return false;
    for (const auto& run : from.runs)
        if (!detail::fits(vertex_base, run.vertex, size_limit))
            return false;
    for (const auto& run : from.cast_runs)
        if (!detail::fits(vertex_base, run.vertex, size_limit))
            return false;
    for (const auto& unit : from.units)
        if (!detail::fits(vertex_base, unit.vertex, size_limit))
            return false;
    return true;
}

/// Joins one marker-free model band while preserving triangle and pick order.
///
/// Relative indices stay relative to their own runs. Every absolute range is
/// rebased, and shadow depths are formed again from their global integer
/// sequence, preserving a building's shared picture/cut depth exactly. The
/// caller keeps the same floating-point control as the drawing workers.
/// Structural rejection changes neither list. Allocation failure may throw
/// while reserving; sizes and records are still unchanged at that point.
///
/// @param[in,out] into the earlier records and destination
/// @param from the following independent band, retained unchanged
/// @param vertex_base its first ordinary vertex in the destination pass
/// @return false for an unsafe join; true after appending every record
[[nodiscard]] inline bool
append_parallel_model_cards(ModelCards& into, const ModelCards& from, std::size_t vertex_base) {
    if (!can_append_parallel_model_cards(into, from, vertex_base))
        return false;
    const auto instances = static_cast<uint32_t>(into.instances.size());
    const auto positions = static_cast<uint32_t>(into.positions.size() / 3);
    const auto prefix_points = static_cast<uint32_t>(into.root_prefix_points.size());
    const auto prefix_poses = static_cast<uint32_t>(into.root_prefix_poses.size());
    const auto pieces = static_cast<uint32_t>(into.piece_frames.size());
    const auto textures = static_cast<uint32_t>(into.slot_states.size());
    const auto indices = static_cast<uint32_t>(into.indices.size());
    const auto casts = static_cast<uint32_t>(into.casts.size());
    const auto cast_indices = static_cast<uint32_t>(into.cast_indices.size());
    const auto depths = into.cast_depths;
    // Every allocation precedes the first record change.
    into.instances.reserve(into.instances.size() + from.instances.size());
    into.positions.reserve(into.positions.size() + from.positions.size());
    into.piece_records.reserve(into.piece_records.size() + from.piece_records.size());
    into.placements.reserve(into.placements.size() + from.placements.size());
    into.root_prefix_points.reserve(
        into.root_prefix_points.size() + from.root_prefix_points.size()
    );
    into.root_prefix_poses.reserve(into.root_prefix_poses.size() + from.root_prefix_poses.size());
    into.root_prefix_recipes.reserve(
        into.root_prefix_recipes.size() + from.root_prefix_recipes.size()
    );
    into.piece_frames.reserve(into.piece_frames.size() + from.piece_frames.size());
    into.textures.reserve(into.textures.size() + from.textures.size());
    into.slot_states.reserve(into.slot_states.size() + from.slot_states.size());
    into.tables.reserve(into.tables.size() + from.tables.size());
    into.indices.reserve(into.indices.size() + from.indices.size());
    into.runs.reserve(into.runs.size() + from.runs.size());
    into.listings.reserve(into.listings.size() + from.listings.size());
    into.units.reserve(into.units.size() + from.units.size());
    into.casts.reserve(into.casts.size() + from.casts.size());
    into.cast_indices.reserve(into.cast_indices.size() + from.cast_indices.size());
    into.cast_runs.reserve(into.cast_runs.size() + from.cast_runs.size());
    into.positions.insert(into.positions.end(), from.positions.begin(), from.positions.end());
    const auto placed = parallel_model_cards_detail::append_placements(into, from);
    into.root_prefix_points.insert(
        into.root_prefix_points.end(),
        from.root_prefix_points.begin(),
        from.root_prefix_points.end()
    );
    for (auto pose : from.root_prefix_poses) {
        pose.first_point += prefix_points;
        into.root_prefix_poses.push_back(pose);
    }
    into.root_prefix_recipes.insert(
        into.root_prefix_recipes.end(),
        from.root_prefix_recipes.begin(),
        from.root_prefix_recipes.end()
    );
    into.root_prefix_ranges.clear();
    std::fill(into.root_prefix_slots.begin(), into.root_prefix_slots.end(), 0);
    into.piece_frames.insert(
        into.piece_frames.end(), from.piece_frames.begin(), from.piece_frames.end()
    );
    into.textures.insert(into.textures.end(), from.textures.begin(), from.textures.end());
    into.slot_states.insert(
        into.slot_states.end(), from.slot_states.begin(), from.slot_states.end()
    );
    into.indices.insert(into.indices.end(), from.indices.begin(), from.indices.end());
    into.cast_indices.insert(
        into.cast_indices.end(), from.cast_indices.begin(), from.cast_indices.end()
    );
    for (auto instance : from.instances) {
        if (instance.placement != 0) {
            instance.positions += placed.vertices;
            instance.placement += placed.placements;
        } else if (instance.root_prefix == 0) {
            instance.positions += positions;
        } else {
            instance.root_prefix += prefix_poses;
        }
        instance.pieces += pieces;
        instance.textures += textures;
        into.instances.push_back(instance);
    }
    for (auto table : from.tables) {
        table.first += textures;
        into.tables.push_back(table);
    }
    for (auto run : from.runs) {
        run.vertex += vertex_base;
        run.first_index += indices;
        run.first_instance += instances;
        into.runs.push_back(run);
    }
    for (auto listing : from.listings) {
        listing.vertex += vertex_base;
        listing.instance += instances;
        into.listings.push_back(listing);
    }
    for (auto unit : from.units) {
        unit.vertex += vertex_base;
        unit.instance += instances;
        if (!unit.listed)
            unit.first_index += indices;
        into.units.push_back(unit);
    }
    uint32_t depth{};
    for (std::size_t index = 0; index < from.casts.size(); ++index) {
        auto cast = from.casts[index];
        if (index != 0 && cast.depth != from.casts[index - 1].depth)
            ++depth;
        cast.instance += instances;
        cast.depth = parallel_model_cards_detail::shadow_depth(depths + depth);
        into.casts.push_back(cast);
    }
    for (auto run : from.cast_runs) {
        run.vertex += vertex_base;
        run.first_index += cast_indices;
        run.first_instance += casts;
        into.cast_runs.push_back(run);
    }
    into.vertices += from.vertices;
    into.cast_depths += from.cast_depths;
    into.draw_instance = -1;
    return true;
}

namespace parallel_model_cards_detail {

/// Counts the records retained after the complete ordered batch.
struct BatchSize {
    std::size_t instances{}, positions{}, pieces{}, textures{}, tables{}, indices{}, runs{};
    std::size_t units{}, casts{}, cast_indices{}, cast_runs{}, vertices{}, depths{};
    std::size_t shadow_words{}, shadow_runs{}, logical_shadows{}, shadow_casts{};
    std::size_t root_prefix_points{}, root_prefix_poses{};
    std::size_t listings{};
    std::size_t piece_records{}, placements{}, placed_vertices{};
};

/// Reads the destination sizes before considering any following bands.
[[nodiscard]] inline BatchSize batch_size(const ModelCards& cards) noexcept {
    BatchSize result{
        cards.instances.size(),
        cards.positions.size() / 3,
        cards.piece_frames.size(),
        cards.textures.size(),
        cards.tables.size(),
        cards.indices.size(),
        cards.runs.size(),
        cards.units.size(),
        cards.casts.size(),
        cards.cast_indices.size(),
        cards.cast_runs.size(),
        cards.vertices,
        cards.cast_depths
    };
    result.listings = cards.listings.size();
    result.shadow_words = cards.shadow_indices.indices.size();
    result.shadow_runs = cards.shadow_indices.runs.size();
    result.logical_shadows = shadow_index_count(cards);
    result.shadow_casts = cards.shadow_indices.casts.size();
    result.root_prefix_points = cards.root_prefix_points.size();
    result.root_prefix_poses = cards.root_prefix_poses.size();
    result.piece_records = cards.piece_records.size();
    result.placements = cards.placements.size();
    result.placed_vertices = cards.placed_vertices;
    return result;
}

/// Checks cumulative ranges and advances only the private scalar totals.
[[nodiscard]] inline bool
include_band(BatchSize& size, const ModelCards& from, std::size_t vertex_base) noexcept {
    namespace gpu = renderer_live_gpu;
    constexpr auto word_limit = std::numeric_limits<uint32_t>::max();
    constexpr auto size_limit = std::numeric_limits<std::size_t>::max();
    if (!fits(size.instances, from.instances.size(), gpu::largest_model_instance_count) ||
        !fits(size.positions, from.positions.size() / 3, gpu::largest_vertex_count) ||
        !fits(size.placed_vertices, from.placed_vertices, gpu::largest_vertex_count) ||
        !fits(size.placements, from.placements.size(), gpu::largest_model_instance_count) ||
        !fits(
            size.piece_records / present::gpu_world::card_piece_words,
            from.piece_records.size() / present::gpu_world::card_piece_words,
            present::gpu_world::card_no_piece
        ) ||
        !fits(size.root_prefix_points, from.root_prefix_points.size(), gpu::largest_vertex_count) ||
        !fits(
            size.root_prefix_poses, from.root_prefix_poses.size(), gpu::largest_model_instance_count
        ) ||
        !fits(size.indices, from.indices.size(), gpu::largest_vertex_count) ||
        !fits(size.cast_indices, from.cast_indices.size(), gpu::largest_vertex_count) ||
        !fits(size.casts, from.casts.size(), gpu::largest_model_instance_count * 2) ||
        !fits(size.depths, from.cast_depths, maximum_shadow_depths) ||
        !fits(size.pieces, from.piece_frames.size(), word_limit) ||
        !fits(size.textures, from.textures.size(), word_limit) ||
        !fits(size.vertices, from.vertices, gpu::largest_vertex_count) ||
        !fits(size.units, from.units.size(), size_limit) ||
        !fits(size.tables, from.tables.size(), size_limit) ||
        !fits(size.runs, from.runs.size(), size_limit) ||
        !fits(size.listings, from.listings.size(), size_limit) ||
        !fits(size.cast_runs, from.cast_runs.size(), size_limit) ||
        !fits(size.shadow_words, from.shadow_indices.indices.size(), gpu::largest_vertex_count) ||
        !fits(size.shadow_runs, from.shadow_indices.runs.size(), size_limit) ||
        !fits(
            size.shadow_casts,
            from.shadow_indices.casts.size(),
            gpu::largest_model_instance_count * 2
        ) ||
        !fits(size.logical_shadows, shadow_index_count(from), gpu::largest_vertex_count))
        return false;
    for (const auto& run : from.runs)
        if (!fits(vertex_base, run.vertex, size_limit))
            return false;
    for (const auto& run : from.cast_runs)
        if (!fits(vertex_base, run.vertex, size_limit))
            return false;
    for (const auto& unit : from.units)
        if (!fits(vertex_base, unit.vertex, size_limit))
            return false;
    for (const auto& listing : from.listings)
        if (!fits(vertex_base, listing.vertex, size_limit))
            return false;
    for (const auto& run : from.shadow_indices.runs)
        if (!fits(vertex_base, run.vertex, size_limit))
            return false;
    size.instances += from.instances.size();
    size.positions += from.positions.size() / 3;
    size.placed_vertices += from.placed_vertices;
    size.placements += from.placements.size();
    size.piece_records += from.piece_records.size();
    size.root_prefix_points += from.root_prefix_points.size();
    size.root_prefix_poses += from.root_prefix_poses.size();
    size.pieces += from.piece_frames.size();
    size.textures += from.textures.size();
    size.tables += from.tables.size();
    size.indices += from.indices.size();
    size.runs += from.runs.size();
    size.listings += from.listings.size();
    size.units += from.units.size();
    size.casts += from.casts.size();
    size.cast_indices += from.cast_indices.size();
    size.cast_runs += from.cast_runs.size();
    size.vertices += from.vertices;
    size.depths += from.cast_depths;
    size.shadow_words += from.shadow_indices.indices.size();
    size.shadow_runs += from.shadow_indices.runs.size();
    size.logical_shadows += shadow_index_count(from);
    size.shadow_casts += from.shadow_indices.casts.size();
    return true;
}

/// Appends already checked records to capacities reserved for the entire batch.
inline void
append_prevalidated_band(ModelCards& into, const ModelCards& from, std::size_t vertex_base) {
    const auto instances = static_cast<uint32_t>(into.instances.size());
    const auto positions = static_cast<uint32_t>(into.positions.size() / 3);
    const auto prefix_points = static_cast<uint32_t>(into.root_prefix_points.size());
    const auto prefix_poses = static_cast<uint32_t>(into.root_prefix_poses.size());
    const auto pieces = static_cast<uint32_t>(into.piece_frames.size());
    const auto textures = static_cast<uint32_t>(into.slot_states.size());
    const auto indices = static_cast<uint32_t>(into.indices.size());
    const auto casts = static_cast<uint32_t>(into.casts.size());
    const auto cast_indices = static_cast<uint32_t>(into.cast_indices.size());
    const auto depths = into.cast_depths;
    const auto shadow_words = static_cast<uint32_t>(into.shadow_indices.indices.size());
    into.positions.insert(into.positions.end(), from.positions.begin(), from.positions.end());
    const auto placed = parallel_model_cards_detail::append_placements(into, from);
    into.root_prefix_points.insert(
        into.root_prefix_points.end(),
        from.root_prefix_points.begin(),
        from.root_prefix_points.end()
    );
    for (auto pose : from.root_prefix_poses) {
        pose.first_point += prefix_points;
        into.root_prefix_poses.push_back(pose);
    }
    into.root_prefix_recipes.insert(
        into.root_prefix_recipes.end(),
        from.root_prefix_recipes.begin(),
        from.root_prefix_recipes.end()
    );
    into.root_prefix_ranges.clear();
    std::fill(into.root_prefix_slots.begin(), into.root_prefix_slots.end(), 0);
    into.piece_frames.insert(
        into.piece_frames.end(), from.piece_frames.begin(), from.piece_frames.end()
    );
    into.textures.insert(into.textures.end(), from.textures.begin(), from.textures.end());
    into.slot_states.insert(
        into.slot_states.end(), from.slot_states.begin(), from.slot_states.end()
    );
    into.indices.insert(into.indices.end(), from.indices.begin(), from.indices.end());
    into.cast_indices.insert(
        into.cast_indices.end(), from.cast_indices.begin(), from.cast_indices.end()
    );
    for (auto instance : from.instances) {
        if (instance.placement != 0) {
            instance.positions += placed.vertices;
            instance.placement += placed.placements;
        } else if (instance.root_prefix == 0) {
            instance.positions += positions;
        } else {
            instance.root_prefix += prefix_poses;
        }
        instance.pieces += pieces;
        instance.textures += textures;
        into.instances.push_back(instance);
    }
    for (auto table : from.tables) {
        table.first += textures;
        into.tables.push_back(table);
    }
    for (auto run : from.runs) {
        run.vertex += vertex_base;
        run.first_index += indices;
        run.first_instance += instances;
        into.runs.push_back(run);
    }
    for (auto listing : from.listings) {
        listing.vertex += vertex_base;
        listing.instance += instances;
        into.listings.push_back(listing);
    }
    for (auto unit : from.units) {
        unit.vertex += vertex_base;
        unit.instance += instances;
        if (!unit.listed)
            unit.first_index += indices;
        into.units.push_back(unit);
    }
    uint32_t depth{};
    for (std::size_t index = 0; index < from.casts.size(); ++index) {
        auto cast = from.casts[index];
        if (index != 0 && cast.depth != from.casts[index - 1].depth)
            ++depth;
        cast.instance += instances;
        cast.depth = shadow_depth(depths + depth);
        into.casts.push_back(cast);
    }
    for (auto run : from.cast_runs) {
        run.vertex += vertex_base;
        run.first_index += cast_indices;
        run.first_instance += casts;
        into.cast_runs.push_back(run);
    }
    auto& shadow = into.shadow_indices;
    const auto& following = from.shadow_indices;
    shadow.indices.insert(shadow.indices.end(), following.indices.begin(), following.indices.end());
    for (auto run : following.runs) {
        run.vertex += vertex_base;
        run.first_cast += casts;
        if (!following.procedural && run.pattern == 0)
            run.first_index += shadow_words;
        shadow.runs.push_back(run);
    }
    for (auto cast : following.casts) {
        if (cast.pattern == 0)
            cast.first_index += shadow_words;
        shadow.casts.push_back(cast);
    }
    shadow.logical_indices += following.logical_indices;
    for (uint32_t key = 0; key < following.candidate_count; ++key)
        remember_shadow_index_key(shadow, following.candidates[key]);
    into.vertices += from.vertices;
    into.cast_depths += from.cast_depths;
    into.draw_instance = -1;
}

} // namespace parallel_model_cards_detail

/// Joins up to four immutable model bands after validating every layout once.
///
/// The destination and each following band receive the same structural checks
/// as the single-band join. All cumulative offsets and limits are proved before
/// mutation; required capacities are reserved once for the complete batch.
/// Allocation failure may change capacities but leaves sizes and records intact.
/// Source aliases of the destination and null pointers are refused; a source
/// may occur more than once. An empty batch succeeds without changing anything.
///
/// @param[in,out] into the earlier records and destination
/// @param bands the independent marker-free bands, in exact drawing order
/// @param vertex_base their common first ordinary vertex in the destination pass
/// @return false without record changes for an unsafe batch; true after every band
[[nodiscard]] inline bool append_parallel_model_card_bands(
    ModelCards& into, std::span<const ModelCards* const> bands, std::size_t vertex_base
) {
    namespace detail = parallel_model_cards_detail;
    constexpr std::size_t maximum_bands = 4;
    if (bands.empty())
        return true;
    if (bands.size() > maximum_bands || !detail::layout_valid(into))
        return false;
    auto size = detail::batch_size(into);
    for (const auto* from : bands) {
        if (from == nullptr || from == &into || !from->markers.empty() ||
            !from->marker_runs.empty() ||
            std::any_of(
                from->units.begin(), from->units.end(), [](const auto& unit) { return unit.marker; }
            ) ||
            !detail::same_shadow_stream(into, *from) || !detail::layout_valid(*from) ||
            !detail::include_band(size, *from, vertex_base))
            return false;
    }
    // Every possible allocation precedes the first record change.
    into.instances.reserve(size.instances);
    into.positions.reserve(size.positions * 3);
    into.piece_records.reserve(size.piece_records);
    into.placements.reserve(size.placements);
    into.root_prefix_points.reserve(size.root_prefix_points);
    into.root_prefix_poses.reserve(size.root_prefix_poses);
    into.root_prefix_recipes.reserve(size.root_prefix_poses);
    into.piece_frames.reserve(size.pieces);
    into.textures.reserve(size.textures);
    into.slot_states.reserve(size.textures / 4);
    into.tables.reserve(size.tables);
    into.indices.reserve(size.indices);
    into.runs.reserve(size.runs);
    into.listings.reserve(size.listings);
    into.units.reserve(size.units);
    into.casts.reserve(size.casts);
    into.cast_indices.reserve(size.cast_indices);
    into.cast_runs.reserve(size.cast_runs);
    into.shadow_indices.indices.reserve(size.shadow_words);
    into.shadow_indices.runs.reserve(size.shadow_runs);
    into.shadow_indices.casts.reserve(size.shadow_casts);
    for (const auto* from : bands)
        detail::append_prevalidated_band(into, *from, vertex_base);
    return true;
}

} // namespace oa::app::renderer_live_scene
