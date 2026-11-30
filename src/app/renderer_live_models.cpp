// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#include "renderer_live_models.hpp"
#include "oa/present/gpu_world/card_rotation.hpp"
#include "oa/present/model/model_draw.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstring>
#include <limits>
#include <map>
#include <new>
#include <span>
#include <stdexcept>
#include <utility>

namespace oa::app::renderer_live_scene {
namespace {

namespace gpu = renderer_live_gpu;
namespace model = present::model;
namespace card = present::gpu_world;

/// Matches the immutable model, prepared textures and complete piece object order.
/// @param type the retained model type
/// @param instance the model and current pieces
/// @param prepared the prepared textures used by the draw
/// @param detail none for complete geometry, otherwise a coarse body variant
/// @return true when the retained type describes the instance
bool same_card_type(
    const CardType& type,
    const sim::model_runtime::Instance& instance,
    const present::model::PreparedModel& prepared,
    std::optional<body_lod::Quality> detail = {}
) noexcept {
    const auto& handle = instance.model_handle();
    const auto pieces = instance.pieces();
    if (!handle || type.prepared != &prepared || type.body_detail != detail ||
        type.model.owner_before(handle) || handle.owner_before(type.model) ||
        type.objects.size() != pieces.size())
        return false;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece)
        if (type.objects[piece] != pieces[piece].object_index)
            return false;
    return true;
}

/// The most corners, vertices and pieces a type holds, and textures.
constexpr uint32_t field_limit = 1U << gpu::model_piece_shift;
constexpr uint32_t slot_limit = 1U << gpu::model_texture_bits;
constexpr uint32_t vertex_mask = field_limit - 1;
constexpr uint32_t slot_mask = slot_limit - 1;
constexpr uint32_t polygon_corner_mask = 3;
constexpr uint32_t corner_mask = (1U << gpu::model_corner_bits) - 1;
constexpr std::size_t shared_pose_count = 1024;
constexpr std::size_t shared_pose_points = 131072;
constexpr std::size_t pose_lookup_slots = shared_pose_count * 2;
constexpr std::size_t pose_lookup_probes = 8;
constexpr std::size_t recent_pose_types = 1024;
constexpr uint64_t pose_digest_start = 14695981039346656037ULL;
constexpr uint64_t pose_digest_factor = 1099511628211ULL;
constexpr float fixed_scale = formats::objects3d::kThreeDoUnitsPerWorldUnit;

/// Forgets the shared poses' and placements' lookup entries without
/// releasing their bounded memory.
void forget_poses(ModelCards& cards) noexcept {
    cards.poses.clear();
    cards.pose_points.clear();
    if (++cards.pose_epoch == 0) {
        std::fill(cards.pose_slots.begin(), cards.pose_slots.end(), CardPoseSlot{});
        std::fill(cards.recent_poses.begin(), cards.recent_poses.end(), CardPoseRecent{});
        cards.pose_epoch = 1;
    }
    if (++cards.placement_epoch == 0) {
        std::fill(cards.placement_slots.begin(), cards.placement_slots.end(), CardPoseSlot{});
        cards.placement_epoch = 1;
    }
}

/// What tells two textures of a type apart: a colour, a primitive's fixed
/// frame, a team's frames, a sequence's first frame, or a primitive's
/// running frame.
enum class SlotKind : uint8_t { color, fixed, team, first, running };

/// Returns a revision no scene has had before.
uint64_t new_revision() {
    static std::atomic<uint64_t> next{0};
    return next.fetch_add(1, std::memory_order_relaxed) + 1;
}

} // namespace

namespace {

/// Returns the second word of a polygon's triangle corners less its corner:
/// its textures, and model_image_key_bit for a polygon of the image key.
///
/// @param polygon the polygon
/// @return the word
uint32_t card_polygon_textures(const CardPolygon& polygon) noexcept {
    const bool key = polygon.colored && polygon.color == model::image_key;
    return uint32_t{polygon.first_slot} |
           (uint32_t{polygon.running_slot} << gpu::model_texture_bits) |
           (key ? gpu::model_image_key_bit : 0);
}

/// Fills a type in for an instance's model and pieces, and its triangle
/// corners, counted from its own first.
///
/// @param[out] type the type, its model and textures already set
/// @param[out] records its triangle corners
/// @param source the model
/// @param pieces the instance's pieces
/// @return false where the card cannot draw the model
bool fill_type(
    CardType& type,
    std::vector<uint32_t>& records,
    const formats::objects3d::Model& source,
    std::span<const sim::model_runtime::PieceState> pieces
) {
    if (pieces.size() > field_limit)
        return false;
    const auto& prepared = *type.prepared;
    std::map<std::pair<SlotKind, const void*>, uint16_t> slots;
    // Each texture once, as the first primitive to draw with it finds it.
    const auto slot = [&](SlotKind kind, const void* key, CardSlot made) -> int32_t {
        const auto found = slots.find({kind, key});
        if (found != slots.end())
            return found->second;
        if (type.slots.size() >= slot_limit)
            return -1;
        slots.emplace(std::pair{kind, key}, static_cast<uint16_t>(type.slots.size()));
        type.slots.push_back(made);
        return static_cast<int32_t>(type.slots.size() - 1);
    };
    uint32_t vertices = 0;
    for (uint32_t piece = 0; piece < pieces.size(); ++piece) {
        const uint32_t object_index = pieces[piece].object_index;
        if (object_index >= source.objects.size() || object_index >= prepared.objects.size())
            return false;
        const auto& object = source.objects[object_index];
        type.objects.push_back(object_index);
        type.piece_vertices.push_back(vertices);
        type.piece_polygons.push_back(static_cast<uint32_t>(type.polygons.size()));
        if (object.vertices.size() > field_limit - vertices)
            return false;
        for (const auto& primitive : prepared.objects[object_index].primitives) {
            if (static_cast<int32_t>(primitive.source_index) == object.selection_primitive)
                continue;
            if (primitive.source_index >= object.primitives.size())
                return false;
            const auto& corners = object.primitives[primitive.source_index].vertex_indices;
            if (corners.size() < 3)
                continue;
            const bool colored = (primitive.flags & model::primitive_colored) != 0;
            // A textured polygon draws only with four corners.
            if (!colored && corners.size() != 4)
                continue;
            for (const uint16_t corner : corners)
                if (corner >= object.vertices.size())
                    return false;
            int32_t first = 0;
            int32_t running = 0;
            if (colored) {
                first = running = slot(
                    SlotKind::color,
                    reinterpret_cast<const void*>(uintptr_t{primitive.color}),
                    {nullptr, false, primitive.color}
                );
            } else if ((primitive.flags & model::primitive_animated) == 0) {
                first = running = slot(SlotKind::fixed, primitive.frame, {&primitive, true});
            } else if ((primitive.flags & model::primitive_team) != 0) {
                first = running = slot(SlotKind::team, primitive.texture, {&primitive, true});
            } else {
                first = slot(SlotKind::first, primitive.texture, {&primitive, true});
                running = slot(SlotKind::running, &primitive, {&primitive, false});
            }
            if (first < 0 || running < 0)
                return false;
            CardPolygon polygon;
            polygon.piece = piece;
            polygon.primitive = primitive.source_index;
            polygon.record = static_cast<uint32_t>(records.size() / 2);
            polygon.corners = static_cast<uint32_t>(corners.size());
            polygon.first_slot = static_cast<uint16_t>(first);
            polygon.running_slot = static_cast<uint16_t>(running);
            polygon.colored = colored;
            polygon.color = primitive.color;
            if ((corners.size() - 2) * 3 > field_limit - polygon.record)
                return false;
            // A fan from the first corner, as the scene lists a polygon.
            const uint32_t textures = card_polygon_textures(polygon);
            for (std::size_t fan = 1; fan + 1 < corners.size(); ++fan)
                for (const std::size_t corner : {std::size_t{0}, fan, fan + 1}) {
                    records.push_back(
                        (vertices + corners[corner]) | (piece << gpu::model_piece_shift)
                    );
                    records.push_back(
                        textures | ((static_cast<uint32_t>(corner) & polygon_corner_mask)
                                    << gpu::model_polygon_corner_shift)
                    );
                }
            type.polygons.push_back(polygon);
        }
        vertices += static_cast<uint32_t>(object.vertices.size());
    }
    type.piece_vertices.push_back(vertices);
    type.piece_polygons.push_back(static_cast<uint32_t>(type.polygons.size()));
    return true;
}

/// Builds a coarse type from real piece vertices and the original materials.
/// Clear image-key faces retain their ordinary topology; the other faces form
/// a closed, lower-detail body and still follow every piece's current pose.
bool fill_body_type(
    CardType& type,
    std::vector<uint32_t>& records,
    const formats::objects3d::Model& source,
    std::span<const sim::model_runtime::PieceState> pieces,
    body_lod::Quality quality
) {
    CardType complete;
    complete.prepared = type.prepared;
    std::vector<uint32_t> complete_records;
    if (!fill_type(complete, complete_records, source, pieces))
        return false;
    type.objects = complete.objects;
    type.slots = std::move(complete.slots);
    uint32_t vertices{};
    for (uint32_t piece = 0; piece < pieces.size(); ++piece) {
        const auto& object = source.objects[type.objects[piece]];
        type.source_vertex_counts.push_back(static_cast<uint32_t>(object.vertices.size()));
        type.piece_vertices.push_back(vertices);
        type.piece_polygons.push_back(static_cast<uint32_t>(type.polygons.size()));
        const auto first = complete.piece_polygons[piece];
        const auto last = complete.piece_polygons[piece + 1];
        std::vector<uint32_t> primitives;
        for (uint32_t at = first; at < last; ++at) {
            const auto& polygon = complete.polygons[at];
            if (!polygon.colored || polygon.color != model::image_key)
                primitives.push_back(polygon.primitive);
        }
        const auto body = body_lod::make_piece(object, primitives, quality);
        if (!body.valid)
            return false;

        struct Face {
            std::array<uint16_t, 3> vertices{};
            uint32_t primitive{};
            bool reduced{};
        };

        std::vector<Face> faces;
        for (const auto& triangle : body.triangles)
            faces.push_back({triangle.vertices, triangle.primitive, body.reduced});
        for (uint32_t at = first; at < last; ++at) {
            const auto& polygon = complete.polygons[at];
            if (!polygon.colored || polygon.color != model::image_key)
                continue;
            const auto& corners = object.primitives[polygon.primitive].vertex_indices;
            for (std::size_t fan = 1; fan + 1 < corners.size(); ++fan)
                faces.push_back(
                    {{corners[0], corners[fan], corners[fan + 1]}, polygon.primitive, false}
                );
        }
        std::vector<uint32_t> compact(object.vertices.size(), field_limit);
        uint32_t piece_vertices{};
        for (const auto& face : faces)
            for (const auto vertex : face.vertices) {
                if (vertex >= object.vertices.size())
                    return false;
                if (compact[vertex] == field_limit) {
                    if (piece_vertices >= field_limit - vertices)
                        return false;
                    compact[vertex] = piece_vertices++;
                    type.source_vertices.push_back(vertex);
                }
            }
        for (const auto& face : faces) {
            const auto found = std::find_if(
                complete.polygons.begin() + first,
                complete.polygons.begin() + last,
                [&](const CardPolygon& polygon) { return polygon.primitive == face.primitive; }
            );
            if (found == complete.polygons.begin() + last)
                return false;
            CardPolygon polygon = *found;
            polygon.record = static_cast<uint32_t>(records.size() / 2);
            polygon.corners = 3;
            polygon.body_lod = true;
            if (polygon.record > field_limit - polygon.corners)
                return false;
            const auto& original = object.primitives[face.primitive].vertex_indices;
            const uint32_t textures = card_polygon_textures(polygon);
            for (std::size_t corner = 0; corner < face.vertices.size(); ++corner) {
                const auto compact_vertex = compact[face.vertices[corner]];
                polygon.body_vertices[corner] = static_cast<uint16_t>(compact_vertex);
                uint32_t texture_corner = static_cast<uint32_t>(corner);
                if (!face.reduced) {
                    const auto listed_corner =
                        std::find(original.begin(), original.end(), face.vertices[corner]);
                    if (listed_corner == original.end())
                        return false;
                    texture_corner = static_cast<uint32_t>(listed_corner - original.begin());
                }
                records.push_back((vertices + compact_vertex) | (piece << gpu::model_piece_shift));
                records.push_back(
                    textures |
                    ((texture_corner & polygon_corner_mask) << gpu::model_polygon_corner_shift)
                );
            }
            type.polygons.push_back(polygon);
        }
        vertices += piece_vertices;
    }
    type.piece_vertices.push_back(vertices);
    type.piece_polygons.push_back(static_cast<uint32_t>(type.polygons.size()));
    return true;
}

/// Adds a drawable type's points to the types' vertices (CardTypes::vertices),
/// in their order: each one's piece and its object's vertex as loaded, x and z
/// negated, as present::gpu_world::card_type_vertices lists an instance's.
///
/// @param type the type, filled in for its model
/// @param source the model
/// @param[in,out] vertices the types' vertices, which grow by the type's points
void add_type_vertices(
    const CardType& type, const formats::objects3d::Model& source, std::vector<uint32_t>& vertices
) {
    for (uint32_t piece = 0; piece + 1 < type.piece_vertices.size(); ++piece) {
        const auto& object = source.objects[type.objects[piece]];
        const uint32_t first = type.piece_vertices[piece];
        for (uint32_t point = first; point < type.piece_vertices[piece + 1]; ++point) {
            const auto& vertex =
                object.vertices[type.body_detail ? type.source_vertices[point] : point - first];
            vertices.insert(
                vertices.end(),
                {piece,
                 0U - std::bit_cast<uint32_t>(vertex.x),
                 std::bit_cast<uint32_t>(vertex.y),
                 0U - std::bit_cast<uint32_t>(vertex.z)}
            );
        }
    }
}

/// Counts a type's corners each piece casts (CardType::piece_picture_corners
/// and piece_silhouette_corners).
///
/// @param[in,out] type a drawable type, its polygons made
void count_cast_corners(CardType& type) {
    type.piece_picture_corners.clear();
    type.piece_silhouette_corners.clear();
    for (std::size_t piece = 0; piece + 1 < type.piece_polygons.size(); ++piece) {
        uint32_t picture{}, silhouette{};
        for (uint32_t at = type.piece_polygons[piece]; at < type.piece_polygons[piece + 1]; ++at) {
            const auto& polygon = type.polygons[at];
            const uint32_t count = (polygon.corners - 2) * 3;
            silhouette += count;
            if (!polygon.colored || polygon.color != model::image_key)
                picture += count;
        }
        type.piece_picture_corners.push_back(picture);
        type.piece_silhouette_corners.push_back(silhouette);
    }
}

} // namespace

int32_t card_type(
    CardTypes& types,
    const sim::model_runtime::Instance& instance,
    const present::model::PreparedModel& prepared
) {
    return card_type(types, instance, prepared, {});
}

int32_t card_type(
    CardTypes& types,
    const sim::model_runtime::Instance& instance,
    const present::model::PreparedModel& prepared,
    std::optional<body_lod::Quality> detail
) {
    const auto& handle = instance.model_handle();
    if (!handle)
        return -1;
    const auto pieces = instance.pieces();
    auto& made = types.by_model[handle.get()];
    for (const uint32_t index : made) {
        const auto& type = types.types[index];
        if (same_card_type(type, instance, prepared, detail))
            return type.drawable ? static_cast<int32_t>(index) : -1;
    }
    CardType type;
    type.model = handle;
    type.prepared = &prepared;
    type.body_detail = detail;
    std::vector<uint32_t> records;
    // A model the card cannot draw is kept too, its pieces alone, so that
    // the frames after find it at once.
    type.drawable = detail ? fill_body_type(type, records, *handle, pieces, *detail)
                           : fill_type(type, records, *handle, pieces);
    if (!type.drawable) {
        type.objects.clear();
        for (const auto& piece : pieces)
            type.objects.push_back(piece.object_index);
        type.piece_vertices.clear();
        type.source_vertices.clear();
        type.source_vertex_counts.clear();
        type.polygons.clear();
        type.piece_polygons.clear();
        type.slots.clear();
        records.clear();
    }
    type.first_record = static_cast<uint32_t>(types.records.size() / 2);
    type.record_count = static_cast<uint32_t>(records.size() / 2);
    type.first_vertex = static_cast<uint32_t>(types.vertices.size() / card::card_type_vertex_words);
    if (type.drawable) {
        count_cast_corners(type);
        add_type_vertices(type, *handle, types.vertices);
    }
    if (types.revision == 0)
        types.revision = new_revision();
    types.records.insert(types.records.end(), records.begin(), records.end());
    made.push_back(static_cast<uint32_t>(types.types.size()));
    types.types.push_back(std::move(type));
    return types.types.back().drawable ? static_cast<int32_t>(types.types.size() - 1) : -1;
}

bool cached_card_type(
    const CardTypes& types,
    const sim::model_runtime::Instance& instance,
    const present::model::PreparedModel& prepared
) noexcept {
    const auto& handle = instance.model_handle();
    if (!handle)
        return false;
    const auto found = types.by_model.find(handle.get());
    if (found == types.by_model.end())
        return false;
    for (const uint32_t index : found->second)
        if (index < types.types.size() && same_card_type(types.types[index], instance, prepared))
            return types.types[index].drawable;
    return false;
}

void trim_card_types(CardTypes& types) {
    if (types.records.size() / 2 <= card_records_kept)
        return;
    types.types.clear();
    types.by_model.clear();
    types.by_instance.clear();
    types.records.clear();
    types.vertices.clear();
    types.revision = new_revision();
}

void clear_cards(ModelCards& cards) noexcept {
    cards.instances.clear();
    cards.positions.clear();
    cards.root_prefix_points.clear();
    cards.root_prefix_poses.clear();
    cards.root_prefix_recipes.clear();
    cards.root_prefix_ranges.clear();
    std::fill(cards.root_prefix_slots.begin(), cards.root_prefix_slots.end(), 0);
    cards.piece_records.clear();
    cards.placements.clear();
    cards.placed_vertices = 0;
    cards.piece_frames.clear();
    cards.textures.clear();
    cards.slot_states.clear();
    cards.tables.clear();
    cards.indices.clear();
    cards.runs.clear();
    cards.listings.clear();
    cards.listed.clear();
    cards.groups.clear();
    cards.units.clear();
    cards.markers.clear();
    cards.marker_runs.clear();
    cards.marker_uv = {};
    cards.marker_first_index = 0;
    cards.vertices = 0;
    cards.casts.clear();
    cards.cast_types.clear();
    cards.cast_corners = 0;
    cards.cast_listed.clear();
    cards.cast_groups.clear();
    cards.cast_depths = 0;
    cards.shadow_map = {};
    cards.shadow_vertex = 0;
    cards.shadow_ground = 0;
    cards.draw_instance = -1;
    cards.mark = {};
    forget_poses(cards);
}

void mark_cards(ModelCards& cards) noexcept {
    cards.mark = {
        cards.instances.size(),
        cards.positions.size(),
        cards.piece_frames.size(),
        cards.indices.size(),
        cards.runs.size(),
        cards.units.size(),
        cards.casts.size(),
        cards.cast_corners,
        cards.cast_depths,
        cards.vertices,
        cards.markers.size(),
        cards.marker_runs.size(),
        cards.marker_first_index,
        cards.marker_uv
    };
    cards.draw_instance = -1;
    cards.mark.root_prefix_points = cards.root_prefix_points.size();
    cards.mark.root_prefix_poses = cards.root_prefix_poses.size();
    cards.mark.root_prefix_ranges = cards.root_prefix_ranges.size();
    cards.mark.listings = cards.listings.size();
    cards.mark.piece_records = cards.piece_records.size();
    cards.mark.placements = cards.placements.size();
    cards.mark.placed_vertices = cards.placed_vertices;
}

void unmark_cards(ModelCards& cards) noexcept {
    const auto& mark = cards.mark;
    cards.instances.resize(mark.instances);
    cards.positions.resize(mark.positions);
    cards.root_prefix_points.resize(mark.root_prefix_points);
    cards.root_prefix_poses.resize(mark.root_prefix_poses);
    cards.root_prefix_recipes.resize(mark.root_prefix_poses);
    cards.root_prefix_ranges.resize(mark.root_prefix_ranges);
    for (auto& slot : cards.root_prefix_slots)
        if (slot > mark.root_prefix_ranges)
            slot = std::numeric_limits<uint32_t>::max();
    cards.piece_records.resize(mark.piece_records);
    cards.placements.resize(mark.placements);
    cards.placed_vertices = mark.placed_vertices;
    cards.piece_frames.resize(mark.piece_frames);
    cards.indices.resize(mark.indices);
    cards.runs.resize(mark.runs);
    cards.listings.resize(mark.listings);
    cards.units.resize(mark.units);
    cards.casts.resize(mark.casts);
    cards.cast_types.resize(mark.casts);
    cards.cast_corners = mark.cast_corners;
    cards.cast_depths = mark.cast_depths;
    cards.vertices = mark.vertices;
    cards.markers.resize(mark.markers);
    cards.marker_runs.resize(mark.marker_runs);
    cards.marker_first_index = mark.marker_first_index;
    cards.marker_uv = mark.marker_uv;
    if (!cards.marker_runs.empty()) {
        auto& run = cards.marker_runs.back();
        run.instance_count = static_cast<uint32_t>(mark.markers - run.first_instance);
    }
    cards.draw_instance = -1;
    // A material retry may have discarded a range or a placement that a
    // lookup named.
    forget_poses(cards);
    // A run the draw grew goes back to what it held before.
    if (!cards.runs.empty()) {
        auto& run = cards.runs.back();
        run.index_count = static_cast<uint32_t>(mark.indices - run.first_index);
    }
}

namespace {

/// Lists only a coarse type's selected points, retaining exact pose-cache checks.
int64_t body_card_positions(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    std::span<const sim::model_runtime::PieceState> pieces,
    std::span<const std::vector<formats::objects3d::FixedVector3>> shown
) {
    using Point = formats::objects3d::FixedVector3;
    if (type.piece_vertices.size() != pieces.size() + 1 || type.piece_vertices.front() != 0 ||
        type.source_vertex_counts.size() != pieces.size())
        return -1;
    const std::size_t count = type.piece_vertices.back();
    if (type.source_vertices.size() != count)
        return -1;
    const auto points = [&](std::size_t piece) -> std::span<const Point> {
        return piece < shown.size() ? std::span<const Point>{shown[piece]}
                                    : std::span<const Point>{pieces[piece].transformed_vertices};
    };
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        const auto first = type.piece_vertices[piece];
        const auto last = type.piece_vertices[piece + 1];
        if (first > last || last > count ||
            points(piece).size() != type.source_vertex_counts[piece])
            return -1;
        for (std::size_t at = first; at < last; ++at)
            if (type.source_vertices[at] >= points(piece).size())
                return -1;
    }
    const auto visit = [&](auto&& action) {
        for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
            const auto source = points(piece);
            for (std::size_t at = type.piece_vertices[piece]; at < type.piece_vertices[piece + 1];
                 ++at)
                action(source[type.source_vertices[at]]);
        }
    };
    const auto matches = [&](const CardPose& pose) {
        if (pose.type != type_index || pose.point_count != count)
            return false;
        std::size_t at = pose.first_point;
        bool equal = true;
        visit([&](const Point& point) {
            const auto& before = cards.pose_points[at++];
            equal &= point.x == before.x && point.y == before.y && point.z == before.z;
        });
        return equal;
    };
    if (type_index < cards.recent_poses.size()) {
        const auto recent = cards.recent_poses[type_index];
        if (recent.epoch == cards.pose_epoch && recent.pose < cards.poses.size() &&
            matches(cards.poses[recent.pose]))
            return cards.poses[recent.pose].first_position;
    }
    uint64_t digest = (pose_digest_start ^ type_index) * pose_digest_factor;
    visit([&](const Point& point) {
        for (const int32_t coordinate : {point.x, point.y, point.z})
            digest = (digest ^ static_cast<uint32_t>(coordinate)) * pose_digest_factor;
    });
    if (cards.pose_slots.empty()) {
        cards.pose_slots.resize(pose_lookup_slots);
        cards.recent_poses.resize(recent_pose_types);
        cards.poses.reserve(shared_pose_count);
        cards.pose_points.reserve(shared_pose_points);
        if (cards.pose_epoch == 0)
            cards.pose_epoch = 1;
    }
    std::size_t empty = cards.pose_slots.size();
    for (std::size_t probe = 0; probe < pose_lookup_probes; ++probe) {
        const std::size_t at = (digest + probe) & (pose_lookup_slots - 1);
        const auto slot = cards.pose_slots[at];
        if (slot.epoch != cards.pose_epoch) {
            empty = at;
            break;
        }
        if (slot.digest == digest && slot.pose < cards.poses.size() &&
            matches(cards.poses[slot.pose])) {
            if (type_index < cards.recent_poses.size())
                cards.recent_poses[type_index] = {slot.pose, cards.pose_epoch};
            return cards.poses[slot.pose].first_position;
        }
    }
    const std::size_t first = cards.positions.size() / 3;
    if (count > gpu::largest_vertex_count || first > gpu::largest_vertex_count - count)
        return -1;
    cards.positions.resize(cards.positions.size() + count * 3);
    std::size_t at = first * 3;
    visit([&](const Point& point) {
        cards.positions[at++] = point.x / fixed_scale;
        cards.positions[at++] = point.y / fixed_scale;
        cards.positions[at++] = -(point.z / fixed_scale);
    });
    if (empty != cards.pose_slots.size() && cards.poses.size() < shared_pose_count &&
        count <= shared_pose_points - cards.pose_points.size()) {
        const auto pose = static_cast<uint32_t>(cards.poses.size());
        cards.poses.push_back(
            {type_index,
             static_cast<uint32_t>(first),
             static_cast<uint32_t>(cards.pose_points.size()),
             static_cast<uint32_t>(count)}
        );
        visit([&](const Point& point) { cards.pose_points.push_back(point); });
        cards.pose_slots[empty] = {digest, pose, cards.pose_epoch};
        if (type_index < cards.recent_poses.size())
            cards.recent_poses[type_index] = {pose, cards.pose_epoch};
    }
    return static_cast<int64_t>(first);
}

} // namespace

int64_t card_positions(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    std::span<const sim::model_runtime::PieceState> pieces,
    std::span<const std::vector<formats::objects3d::FixedVector3>> shown
) {
    if (type.body_detail)
        return body_card_positions(cards, type_index, type, pieces, shown);
    using Point = formats::objects3d::FixedVector3;
    static_assert(sizeof(Point) == 3 * sizeof(int32_t));
    if (type.piece_vertices.size() != pieces.size() + 1 || type.piece_vertices.front() != 0)
        return -1;
    const auto points = [&](std::size_t piece) -> std::span<const Point> {
        return piece < shown.size() ? std::span<const Point>{shown[piece]}
                                    : std::span<const Point>{pieces[piece].transformed_vertices};
    };
    for (std::size_t piece = 0; piece < pieces.size(); ++piece)
        if (type.piece_vertices[piece + 1] < type.piece_vertices[piece] ||
            points(piece).size() != type.piece_vertices[piece + 1] - type.piece_vertices[piece])
            return -1;
    const std::size_t count = type.piece_vertices.back();
    const auto matches = [&](const CardPose& pose) {
        if (pose.type != type_index || pose.point_count != count)
            return false;
        std::size_t at = pose.first_point;
        for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
            const auto vertices = points(piece);
            if (!vertices.empty() &&
                std::memcmp(
                    cards.pose_points.data() + at, vertices.data(), vertices.size_bytes()
                ) != 0)
                return false;
            at += vertices.size();
        }
        return true;
    };
    if (type_index < cards.recent_poses.size()) {
        const auto recent = cards.recent_poses[type_index];
        if (recent.epoch == cards.pose_epoch && recent.pose < cards.poses.size() &&
            matches(cards.poses[recent.pose]))
            return cards.poses[recent.pose].first_position;
    }
    uint64_t digest = (pose_digest_start ^ type_index) * pose_digest_factor;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece)
        for (const auto& point : points(piece))
            for (const int32_t coordinate : {point.x, point.y, point.z})
                digest = (digest ^ static_cast<uint32_t>(coordinate)) * pose_digest_factor;
    if (cards.pose_slots.empty()) {
        cards.pose_slots.resize(pose_lookup_slots);
        cards.recent_poses.resize(recent_pose_types);
        cards.poses.reserve(shared_pose_count);
        cards.pose_points.reserve(shared_pose_points);
        if (cards.pose_epoch == 0)
            cards.pose_epoch = 1;
    }
    std::size_t empty = cards.pose_slots.size();
    for (std::size_t probe = 0; probe < pose_lookup_probes; ++probe) {
        const std::size_t at = (digest + probe) & (pose_lookup_slots - 1);
        const auto slot = cards.pose_slots[at];
        if (slot.epoch != cards.pose_epoch) {
            empty = at;
            break;
        }
        if (slot.digest == digest && slot.pose < cards.poses.size() &&
            matches(cards.poses[slot.pose])) {
            if (type_index < cards.recent_poses.size())
                cards.recent_poses[type_index] = {slot.pose, cards.pose_epoch};
            return cards.poses[slot.pose].first_position;
        }
    }
    const std::size_t first = cards.positions.size() / 3;
    if (count > gpu::largest_vertex_count || first > gpu::largest_vertex_count - count)
        return -1;
    cards.positions.resize(cards.positions.size() + count * 3);
    std::size_t at = first * 3;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece)
        for (const auto& point : points(piece)) {
            cards.positions[at++] = point.x / fixed_scale;
            cards.positions[at++] = point.y / fixed_scale;
            cards.positions[at++] = -(point.z / fixed_scale);
        }
    if (empty != cards.pose_slots.size() && cards.poses.size() < shared_pose_count &&
        count <= shared_pose_points - cards.pose_points.size()) {
        const auto pose = static_cast<uint32_t>(cards.poses.size());
        cards.poses.push_back(
            {type_index,
             static_cast<uint32_t>(first),
             static_cast<uint32_t>(cards.pose_points.size()),
             static_cast<uint32_t>(count)}
        );
        for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
            const auto vertices = points(piece);
            cards.pose_points.insert(cards.pose_points.end(), vertices.begin(), vertices.end());
        }
        cards.pose_slots[empty] = {digest, pose, cards.pose_epoch};
        if (type_index < cards.recent_poses.size())
            cards.recent_poses[type_index] = {pose, cards.pose_epoch};
    }
    return static_cast<int64_t>(first);
}

namespace {

/// Returns a word of a run of piece records with its parent counted from
/// the run's first record, so that the runs of two instances compare.
///
/// @param records the records
/// @param first the run's first record
/// @param word the word, counted from the run's first
/// @return the word, or its parent less `first`
uint32_t relative_record_word(std::span<const uint32_t> records, uint32_t first, std::size_t word) {
    const uint32_t value = records[std::size_t{first} * card::card_piece_words + word];
    return word % card::card_piece_words == 0 && value != card::card_no_piece ? value - first
                                                                              : value;
}

/// Places a point of a type through its piece's record and each parent's up
/// to the root, with the model runtime's own turns, as rebuild_transforms
/// placed it from the pose the records were written from.
///
/// @param records the frame's piece records
/// @param piece the point's piece's record
/// @param point the point as loaded, x and z negated
/// @return the point placed, or as it was for a piece not under the root or a
///     record outside `records`
formats::objects3d::FixedVector3 placed_point(
    std::span<const uint32_t> records, uint32_t piece, formats::objects3d::FixedVector3 point
) {
    const std::size_t count = records.size() / card::card_piece_words;
    if (piece >= count ||
        (records[std::size_t{piece} * card::card_piece_words + 2] & card::card_piece_unplaced) != 0)
        return point;
    constexpr uint32_t half_bits = 16;
    constexpr uint32_t half_mask = 0xffffU;
    for (std::size_t level = 0; piece < count && level < count; ++level) {
        const auto record =
            records.subspan(std::size_t{piece} * card::card_piece_words, card::card_piece_words);
        sim::model_runtime::RotationWords turn{};
        turn.xy = static_cast<int16_t>(record[1] & half_mask);
        turn.yz = static_cast<int16_t>(record[1] >> half_bits);
        turn.xz = static_cast<int16_t>(record[2] & half_mask);
        point = sim::model_runtime::rotate_vector(point, turn);
        point.x = std::bit_cast<int32_t>(std::bit_cast<uint32_t>(point.x) + record[3]);
        point.y = std::bit_cast<int32_t>(std::bit_cast<uint32_t>(point.y) + record[4]);
        point.z = std::bit_cast<int32_t>(std::bit_cast<uint32_t>(point.z) + record[5]);
        piece = record[0];
    }
    return point;
}

} // namespace

namespace {

/// Places an instance's vertices on the card, as card_placement and
/// card_pose_placement describe, its records written from the built pose or
/// from `placer`'s.
///
/// @param[in,out] cards the frame's model draws
/// @param type_index the type's place in the scene's kept types
/// @param type the kept type
/// @param instance the instance
/// @param placer null to place the transforms last built; else a placer
///     reset to the instance's pose and `root`
/// @param root with a placer, the root rotation the instance's transforms
///     would be built with
/// @param known_box with a placer, the box of the visible pieces' placed
///     vertices where already known, or null
/// @return the placement's index, or -1, adding nothing
int64_t place_on_card(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    const sim::model_runtime::Instance& instance,
    model::PosePlacer* placer,
    const sim::model_runtime::RotationWords* root,
    const std::array<std::array<int32_t, 3>, 2>* known_box
) {
    using Point = formats::objects3d::FixedVector3;
    const auto pieces = instance.pieces();
    if ((placer == nullptr && !instance.transforms_built()) || !type.drawable ||
        !instance.model_handle() || type.objects.size() != pieces.size() ||
        type.piece_vertices.size() != pieces.size() + 1 || type.piece_vertices.front() != 0 ||
        (type.body_detail && (type.source_vertex_counts.size() != pieces.size() ||
                              type.source_vertices.size() != type.piece_vertices.back())))
        return -1;
    // The card places the type's points from the model's objects; each
    // piece's transformed vertices are its object's, placed.
    const auto& model = instance.model();
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if (pieces[piece].object_index != type.objects[piece] ||
            type.objects[piece] >= model.objects.size())
            return -1;
        const auto posed = placer != nullptr ? model.objects[type.objects[piece]].vertices.size()
                                             : pieces[piece].transformed_vertices.size();
        if (posed != model.objects[type.objects[piece]].vertices.size() ||
            type.piece_vertices[piece + 1] < type.piece_vertices[piece] ||
            (type.body_detail
                 ? type.source_vertex_counts[piece] != posed
                 : type.piece_vertices[piece + 1] - type.piece_vertices[piece] != posed))
            return -1;
    }
    const std::size_t count = type.piece_vertices.back();
    const std::size_t first_word = cards.piece_records.size();
    if (count > gpu::largest_vertex_count ||
        cards.placed_vertices > gpu::largest_vertex_count - count ||
        cards.placements.size() >= gpu::largest_model_instance_count ||
        first_word / card::card_piece_words + pieces.size() >= card::card_no_piece)
        return -1;
    const auto first = static_cast<uint32_t>(first_word / card::card_piece_words);
    if (placer != nullptr)
        card::card_piece_records(instance, *root, first, cards.piece_records);
    else if (!card::card_built_piece_records(instance, first, cards.piece_records))
        return -1;
    const std::size_t words = cards.piece_records.size() - first_word;
    // A placement of the type with the same records places the same
    // vertices.
    uint64_t digest = (pose_digest_start ^ type_index) * pose_digest_factor;
    for (std::size_t word = 0; word < words; ++word)
        digest =
            (digest ^ relative_record_word(cards.piece_records, first, word)) * pose_digest_factor;
    if (cards.placement_slots.empty()) {
        cards.placement_slots.resize(pose_lookup_slots);
        if (cards.placement_epoch == 0)
            cards.placement_epoch = 1;
    }
    std::size_t empty = cards.placement_slots.size();
    for (std::size_t probe = 0; probe < pose_lookup_probes; ++probe) {
        const std::size_t at = (digest + probe) & (pose_lookup_slots - 1);
        const auto slot = cards.placement_slots[at];
        if (slot.epoch != cards.placement_epoch) {
            empty = at;
            break;
        }
        if (slot.digest != digest || slot.pose >= cards.placements.size())
            continue;
        const auto& placed = cards.placements[slot.pose];
        if (placed.type_vertex != type.first_vertex || placed.vertex_count != count ||
            std::size_t{placed.record} * card::card_piece_words + words > first_word)
            continue;
        bool same = true;
        for (std::size_t word = 0; word < words && same; ++word)
            same = relative_record_word(cards.piece_records, placed.record, word) ==
                   relative_record_word(cards.piece_records, first, word);
        if (same) {
            cards.piece_records.resize(first_word);
            return slot.pose;
        }
    }
    // The box of the vertices it places, as the card writes them: a
    // coordinate's float keeps the order of the 16.16 words, and z is
    // negated.
    std::array<int32_t, 3> low{
        std::numeric_limits<int32_t>::max(),
        std::numeric_limits<int32_t>::max(),
        std::numeric_limits<int32_t>::max()
    };
    std::array<int32_t, 3> high{
        std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::min()
    };
    const auto take = [&](const Point& point) {
        low = {std::min(low[0], point.x), std::min(low[1], point.y), std::min(low[2], point.z)};
        high = {std::max(high[0], point.x), std::max(high[1], point.y), std::max(high[2], point.z)};
    };
    if (placer != nullptr && !type.body_detail) {
        // Only the vertices that can hold the box's corners are placed: of
        // every piece, or of the pieces a known box of the visible ones
        // leaves out.
        thread_local std::vector<uint8_t> chosen;
        thread_local std::vector<Point> extremes;
        chosen.resize(pieces.size());
        bool any = false;
        for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
            chosen[piece] = known_box == nullptr ||
                            (pieces[piece].flags &
                             static_cast<uint16_t>(sim::model_runtime::PieceFlag::visible)) == 0;
            any |= chosen[piece] != 0;
        }
        if (known_box != nullptr) {
            low = (*known_box)[0];
            high = (*known_box)[1];
        }
        constexpr std::array axes{
            model::PoseDirection{1, 0, 0, 0},
            model::PoseDirection{0, 1, 0, 0},
            model::PoseDirection{0, 0, 1, 0}
        };
        if (any)
            placer->extreme_points(chosen, axes, extremes);
        else
            extremes.clear();
        for (const auto& point : extremes)
            take(point);
    } else if (placer != nullptr) {
        thread_local std::vector<Point> posed;
        for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
            placer->piece_points(static_cast<uint32_t>(piece), posed);
            for (auto point = type.piece_vertices[piece]; point < type.piece_vertices[piece + 1];
                 ++point)
                take(posed[type.source_vertices[point]]);
        }
    } else {
        for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
            const auto& posed = pieces[piece].transformed_vertices;
            if (type.body_detail)
                for (auto point = type.piece_vertices[piece];
                     point < type.piece_vertices[piece + 1];
                     ++point)
                    take(posed[type.source_vertices[point]]);
            else
                for (const auto& point : posed)
                    take(point);
        }
    }
    if (count == 0)
        low = high = {};
    gpu::ModelPlacement placement;
    placement.type_vertex = type.first_vertex;
    placement.record = first;
    placement.vertex_count = static_cast<uint32_t>(count);
    placement.first_vertex = static_cast<uint32_t>(cards.placed_vertices);
    placement.low = {low[0] / fixed_scale, low[1] / fixed_scale, -(high[2] / fixed_scale)};
    placement.high = {high[0] / fixed_scale, high[1] / fixed_scale, -(low[2] / fixed_scale)};
    const auto index = static_cast<uint32_t>(cards.placements.size());
    cards.placements.push_back(placement);
    cards.placed_vertices += count;
    if (empty != cards.placement_slots.size())
        cards.placement_slots[empty] = {digest, index, cards.placement_epoch};
    return index;
}

} // namespace

int64_t card_placement(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    const sim::model_runtime::Instance& instance
) {
    return place_on_card(cards, type_index, type, instance, nullptr, nullptr, nullptr);
}

int64_t card_pose_placement(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    const sim::model_runtime::Instance& instance,
    sim::model_runtime::RotationWords root_rotation,
    model::PosePlacer& placer,
    const std::array<std::array<int32_t, 3>, 2>* known_box
) {
    return place_on_card(cards, type_index, type, instance, &placer, &root_rotation, known_box);
}

int64_t card_root_prefix(
    ModelCards& cards, uint32_t type_index, const CardType& type, const RootPrefixRecipe& recipe
) {
    const auto& geometry = recipe.geometry;
    if (!geometry || type.objects.size() != geometry->objects.size() ||
        type.piece_vertices.size() != geometry->piece_vertices.size() ||
        type.piece_vertices.empty() || type.piece_vertices.front() != 0 ||
        geometry->piece_vertices.empty() || geometry->piece_vertices.front() != 0 ||
        geometry->piece_vertices.back() != geometry->points.size() ||
        cards.root_prefix_poses.size() != cards.root_prefix_recipes.size() ||
        cards.root_prefix_poses.size() >= gpu::largest_model_instance_count)
        return -1;
    const auto count = type.piece_vertices.back();
    if (count == 0 ||
        (type.body_detail && (type.source_vertices.size() != count ||
                              type.source_vertex_counts.size() != geometry->objects.size())))
        return -1;
    uint32_t first_point{};
    bool found = false;
    if (cards.root_prefix_slots.empty())
        cards.root_prefix_slots.resize(pose_lookup_slots);
    constexpr unsigned digest_half_bits = 32;
    uint64_t digest =
        (pose_digest_start ^ static_cast<uint64_t>(reinterpret_cast<uintptr_t>(geometry.get()))) *
        pose_digest_factor;
    digest ^= digest >> digest_half_bits;
    digest = (digest ^ type_index) * pose_digest_factor;
    digest ^= digest >> digest_half_bits;
    std::size_t vacant = cards.root_prefix_slots.size();
    for (std::size_t probe = 0; probe < pose_lookup_probes; ++probe) {
        const auto slot = (digest + probe) & (cards.root_prefix_slots.size() - 1);
        const auto named = cards.root_prefix_slots[slot];
        if (named == 0 || named > cards.root_prefix_ranges.size()) {
            if (vacant == cards.root_prefix_slots.size())
                vacant = slot;
            if (named == 0)
                break;
            continue;
        }
        const auto& range = cards.root_prefix_ranges[named - 1];
        if (range.type == type_index && range.geometry.get() == geometry.get() &&
            !range.geometry.owner_before(geometry) && !geometry.owner_before(range.geometry)) {
            if (range.point_count != count)
                return -1;
            first_point = range.first_point;
            found = true;
            break;
        }
    }
    const bool memoize = vacant != cards.root_prefix_slots.size() &&
                         cards.root_prefix_ranges.size() < shared_pose_count;
    if (!found) {
        for (std::size_t piece = 0; piece < geometry->objects.size(); ++piece) {
            const auto source_first = geometry->piece_vertices[piece];
            const auto source_last = geometry->piece_vertices[piece + 1];
            const auto first = type.piece_vertices[piece], last = type.piece_vertices[piece + 1];
            if (type.objects[piece] != geometry->objects[piece] || source_first > source_last ||
                source_last > geometry->points.size() || first > last || last > count ||
                (type.body_detail ? type.source_vertex_counts[piece] != source_last - source_first
                                  : last - first != source_last - source_first))
                return -1;
            if (type.body_detail)
                for (auto point = first; point < last; ++point)
                    if (type.source_vertices[point] >= source_last - source_first)
                        return -1;
        }
        if (count > gpu::largest_vertex_count ||
            cards.root_prefix_points.size() > gpu::largest_vertex_count - count)
            return -1;
        first_point = static_cast<uint32_t>(cards.root_prefix_points.size());
        cards.root_prefix_points.reserve(cards.root_prefix_points.size() + count);
        if (memoize)
            cards.root_prefix_ranges.reserve(cards.root_prefix_ranges.size() + 1);
    }
    cards.root_prefix_poses.reserve(cards.root_prefix_poses.size() + 1);
    cards.root_prefix_recipes.reserve(cards.root_prefix_recipes.size() + 1);
    if (!found) {
        for (std::size_t piece = 0; piece < geometry->objects.size(); ++piece) {
            const auto source_first = geometry->piece_vertices[piece];
            for (auto point = type.piece_vertices[piece]; point < type.piece_vertices[piece + 1];
                 ++point) {
                const auto source = type.body_detail ? type.source_vertices[point]
                                                     : point - type.piece_vertices[piece];
                cards.root_prefix_points.push_back(geometry->points[source_first + source]);
            }
        }
        if (memoize) {
            cards.root_prefix_ranges.push_back({geometry, type_index, first_point, count});
            cards.root_prefix_slots[vacant] =
                static_cast<uint32_t>(cards.root_prefix_ranges.size());
        }
    }
    const auto index = static_cast<int64_t>(cards.root_prefix_poses.size());
    cards.root_prefix_poses.push_back(
        {first_point,
         count,
         recipe.rotation.sine,
         recipe.rotation.cosine,
         {recipe.placement.x, recipe.placement.y, recipe.placement.z}}
    );
    cards.root_prefix_recipes.push_back(recipe);
    return index;
}

void group_card_listings(ModelCards& cards, std::size_t vertex_base) {
    cards.listed.resize(cards.listings.size());
    cards.groups.clear();
    uint32_t type_count = 0;
    for (const auto& listing : cards.listings)
        type_count = std::max(type_count, listing.type + 1);
    constexpr uint32_t none = std::numeric_limits<uint32_t>::max();
    std::vector<uint32_t> group_of(type_count, none);
    std::vector<uint32_t> filled;
    for (std::size_t first = 0; first < cards.listings.size();) {
        const std::size_t vertex = cards.listings[first].vertex;
        const std::size_t first_group = cards.groups.size();
        std::size_t last = first;
        for (; last < cards.listings.size() && cards.listings[last].vertex == vertex; ++last) {
            const auto& listing = cards.listings[last];
            uint32_t& group = group_of[listing.type];
            if (group == none) {
                group = static_cast<uint32_t>(cards.groups.size());
                cards.groups.push_back(
                    {vertex + vertex_base, 0, 0, cards.instances[listing.instance].corner_count}
                );
            }
            ++cards.groups[group].listed_count;
        }
        auto listed = static_cast<uint32_t>(first);
        for (std::size_t group = first_group; group < cards.groups.size(); ++group) {
            cards.groups[group].first_listed = listed;
            listed += cards.groups[group].listed_count;
        }
        filled.assign(cards.groups.size() - first_group, 0);
        for (std::size_t at = first; at < last; ++at) {
            const auto& listing = cards.listings[at];
            const uint32_t group = group_of[listing.type];
            cards.listed[cards.groups[group].first_listed + filled[group - first_group]++] =
                listing.instance;
        }
        for (std::size_t at = first; at < last; ++at)
            group_of[cards.listings[at].type] = none;
        first = last;
    }
}

void group_card_casts(ModelCards& cards) {
    cards.cast_listed.resize(cards.casts.size());
    cards.cast_groups.clear();
    uint32_t type_count = 0;
    for (const uint32_t type : cards.cast_types)
        type_count = std::max(type_count, type + 1);
    constexpr uint32_t none = std::numeric_limits<uint32_t>::max();
    std::vector<uint32_t> group_of(type_count, none);
    for (std::size_t cast = 0; cast < cards.casts.size(); ++cast) {
        uint32_t& group = group_of[cards.cast_types[cast]];
        if (group == none) {
            group = static_cast<uint32_t>(cards.cast_groups.size());
            cards.cast_groups.push_back(
                {0, 0, cards.instances[cards.casts[cast].instance].corner_count}
            );
        }
        ++cards.cast_groups[group].listed_count;
    }
    // Each group's casts in their order, after the groups before it.
    uint32_t listed = 0;
    for (auto& group : cards.cast_groups) {
        group.first_listed = listed;
        listed += group.listed_count;
        group.listed_count = 0;
    }
    for (std::size_t cast = 0; cast < cards.casts.size(); ++cast) {
        auto& group = cards.cast_groups[group_of[cards.cast_types[cast]]];
        cards.cast_listed[group.first_listed + group.listed_count++] = static_cast<uint32_t>(cast);
    }
}

void card_unit_corners(
    const CardTypes& types,
    const ModelCards& cards,
    const CardUnit& unit,
    std::vector<uint32_t>& corners
) {
    corners.clear();
    const auto& instance = cards.instances[unit.instance];
    const auto& type = types.types[unit.type];
    for (uint32_t piece = 0; piece < instance.piece_count && piece + 1 < type.piece_polygons.size();
         ++piece) {
        const uint32_t word = cards.piece_frames[instance.pieces + piece];
        if ((word & gpu::model_piece_drawn) == 0)
            continue;
        const bool first = (word & gpu::model_piece_first_frame) != 0;
        const bool picture = (word & gpu::model_piece_picture) != 0;
        for (uint32_t at = type.piece_polygons[piece]; at < type.piece_polygons[piece + 1]; ++at) {
            const auto& polygon = type.polygons[at];
            if (picture && polygon.colored && polygon.color == model::image_key)
                continue;
            const std::size_t slot = std::size_t{instance.textures} +
                                     (first ? polygon.first_slot : polygon.running_slot);
            if (cards.slot_states[slot] != 1)
                continue;
            for (uint32_t corner = 0; corner < (polygon.corners - 2) * 3; ++corner)
                corners.push_back(polygon.record + corner);
        }
    }
}

std::array<float, 3> card_instance_point(
    const CardTypes& types, const ModelCards& cards, uint32_t instance, uint32_t point
) {
    const auto& made = cards.instances[instance];
    if (made.root_prefix != 0) {
        const auto& prefix = cards.root_prefix_poses[made.root_prefix - 1];
        const auto placed = place_root_prefix_point(
            cards.root_prefix_points[prefix.first_point + point],
            {prefix.sine, prefix.cosine},
            {prefix.placement[0], prefix.placement[1], prefix.placement[2]}
        );
        return {placed.x / fixed_scale, placed.y / fixed_scale, -(placed.z / fixed_scale)};
    }
    if (made.placement != 0) {
        // The card placed it from the frame's records, exactly as the model
        // runtime placed the vertex.
        const auto& placement = cards.placements[made.placement - 1];
        const std::size_t at =
            (std::size_t{placement.type_vertex} + point) * card::card_type_vertex_words;
        const auto placed = placed_point(
            cards.piece_records,
            placement.record + types.vertices[at],
            {std::bit_cast<int32_t>(types.vertices[at + 1]),
             std::bit_cast<int32_t>(types.vertices[at + 2]),
             std::bit_cast<int32_t>(types.vertices[at + 3])}
        );
        return {placed.x / fixed_scale, placed.y / fixed_scale, -(placed.z / fixed_scale)};
    }
    const std::size_t vertex = (std::size_t{made.positions} + point) * 3;
    return {cards.positions[vertex], cards.positions[vertex + 1], cards.positions[vertex + 2]};
}

CardCorner card_corner(
    const CardTypes& types, const ModelCards& cards, const CardUnit& unit, uint32_t index
) noexcept {
    if (unit.marker) {
        const auto& point = cards.markers[unit.instance].corners[index];
        return {point[0], point[1], point[2], cards.marker_uv[0], cards.marker_uv[1]};
    }
    const auto& instance = cards.instances[unit.instance];
    const std::size_t record = (std::size_t{instance.corners} + (index & corner_mask)) * 2;
    const uint32_t place = types.records[record];
    const uint32_t drawn = types.records[record + 1];
    const std::size_t point_index = place & vertex_mask;
    const bool first = (cards.piece_frames[instance.pieces + (place >> gpu::model_piece_shift)] &
                        gpu::model_piece_first_frame) != 0;
    const uint32_t slot =
        first ? drawn & slot_mask : (drawn >> gpu::model_texture_bits) & slot_mask;
    const std::size_t texture = (std::size_t{instance.textures} + slot) * 4;
    const uint32_t corner = (drawn >> gpu::model_polygon_corner_shift) & polygon_corner_mask;
    // Corners 1 and 2 take the second place across, 2 and 3 the second down.
    const auto local =
        card_instance_point(types, cards, unit.instance, static_cast<uint32_t>(point_index));
    return {
        instance.origin[0] + local[0],
        instance.origin[1] + local[1],
        instance.origin[2] + local[2],
        cards.textures[texture + (corner == 1 || corner == 2 ? 2 : 0)],
        cards.textures[texture + (corner >= 2 ? 3 : 1)]
    };
}

renderer_live_gpu::Vertex card_vertex(
    const CardTypes& types, const ModelCards& cards, const CardUnit& unit, uint32_t index
) noexcept {
    const auto corner = card_corner(types, cards, unit, index);
    gpu::Vertex vertex{};
    vertex.x = corner.x;
    vertex.height = corner.height;
    vertex.z = corner.z;
    vertex.u = corner.u;
    vertex.v = corner.v;
    if (unit.marker) {
        const auto& marker = cards.markers[unit.instance];
        vertex.brightness = marker.brightness;
        vertex.red = marker.color[0];
        vertex.green = marker.color[1];
        vertex.blue = marker.color[2];
    } else
        vertex.brightness = cards.instances[unit.instance].brightness;
    return vertex;
}

renderer_live_gpu::ModelDraws card_draws(const CardTypes& types, const ModelCards& cards) noexcept {
    gpu::ModelDraws draws;
    draws.corners = types.records;
    draws.corners_revision = types.revision;
    draws.instances = cards.instances;
    draws.positions = cards.positions;
    draws.root_prefix_points = cards.root_prefix_points;
    draws.root_prefix_poses = cards.root_prefix_poses;
    draws.piece_frames = cards.piece_frames;
    draws.textures = cards.textures;
    draws.indices = cards.indices;
    draws.runs = cards.runs;
    draws.type_vertices = types.vertices;
    draws.type_vertices_revision = types.revision;
    draws.piece_records = cards.piece_records;
    draws.placements = cards.placements;
    draws.listed = cards.listed;
    draws.groups = cards.groups;
    draws.casts = cards.casts;
    draws.cast_listed = cards.cast_listed;
    draws.cast_groups = cards.cast_groups;
    draws.shadow_map = cards.shadow_map;
    draws.shadow_vertex = cards.shadow_vertex;
    draws.shadow_ground = cards.shadow_ground;
    draws.markers = cards.markers;
    draws.marker_runs = cards.marker_runs;
    draws.marker_uv = cards.marker_uv;
    return draws;
}

} // namespace oa::app::renderer_live_scene
