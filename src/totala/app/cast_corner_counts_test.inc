// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

namespace {

/// Counts a piece's triangle corners from its polygons: all of them, or
/// those of the polygons not of the image key.
uint32_t polygon_cast_corners(
    const oa::app::renderer_live_scene::CardType& type, std::size_t piece, bool walls
) {
    uint32_t result{};
    for (uint32_t at = type.piece_polygons[piece]; at < type.piece_polygons[piece + 1]; ++at) {
        const auto& polygon = type.polygons[at];
        if (walls || !polygon.colored || polygon.color != oa::present::model::image_key)
            result += (polygon.corners - 2) * 3;
    }
    return result;
}

/// Checks a type's counts of the corners each piece casts against its polygons.
void check_cast_corners(const oa::app::renderer_live_scene::CardType& type) {
    OA_CHECK(type.piece_picture_corners.size() == type.objects.size());
    OA_CHECK(type.piece_silhouette_corners.size() == type.objects.size());
    if (type.piece_picture_corners.size() != type.objects.size() ||
        type.piece_silhouette_corners.size() != type.objects.size())
        return;
    for (std::size_t piece = 0; piece < type.objects.size(); ++piece) {
        OA_CHECK(type.piece_picture_corners[piece] == polygon_cast_corners(type, piece, false));
        OA_CHECK(type.piece_silhouette_corners[piece] == polygon_cast_corners(type, piece, true));
    }
}

/// Full and coarse types count the corners each piece casts: in a picture's
/// shadow, without the polygons of the image key; in a silhouette, all.
/// Full and coarse types retain exact ordered shadow corners and clear-key gaps.
void cast_corner_counts_tests() {
    namespace cards = oa::app::renderer_live_scene;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr uint8_t opaque_color = 2;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(3);
    source->objects[0].first_child = 1;
    source->objects[1].parent = source->objects[2].parent = 0;
    source->objects[1].next_sibling = 2;
    for (auto& object : source->objects)
        object.vertices = {{0, 0, 0}, {fixed, 0, 0}, {fixed, fixed, 0}, {0, fixed, 0}};
    const std::vector<std::vector<uint16_t>> faces{
        {0, 1, 2}, {0, 1, 2, 3}, {0, 2, 3}, {0, 1, 2, 3}, {0, 1, 3}, {0, 1, 2, 3}
    };
    for (const auto& corners : faces) {
        auto& polygon = source->objects[0].primitives.emplace_back();
        polygon.vertex_indices = corners;
        polygon.is_colored = 1;
    }
    source->objects[0].primitives[3].is_colored = 0;
    source->objects[0].primitives[3].texture_name = "body";
    auto& final_face = source->objects[2].primitives.emplace_back();
    final_face.vertex_indices = {0, 1, 2};
    final_face.is_colored = 1;
    drawing::PreparedModel prepared;
    prepared.objects.resize(source->objects.size());
    for (std::size_t piece = 0; piece < source->objects.size(); ++piece)
        for (uint32_t face = 0; face < source->objects[piece].primitives.size(); ++face) {
            auto& polygon = prepared.objects[piece].primitives.emplace_back();
            polygon.source_index = face;
            polygon.flags = drawing::primitive_colored;
            polygon.color = opaque_color;
            if (piece == 0 && (face == 2 || face == 5))
                polygon.color = drawing::image_key;
            if (piece == 0 && face == 3) {
                polygon.flags = 0;
                // A textured primitive is retained even if this unused colour equals the key.
                polygon.color = drawing::image_key;
            }
        }
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    cards::CardTypes types;
    for (const auto detail :
         {std::optional<oa::app::body_lod::Quality>{},
          std::optional{oa::app::body_lod::Quality::low},
          std::optional{oa::app::body_lod::Quality::medium}}) {
        const auto index = cards::card_type(types, instance, prepared, detail);
        OA_CHECK(index >= 0);
        if (index < 0)
            continue;
        const auto& type = types.types[index];
        OA_CHECK(type.record_count == 30);
        check_cast_corners(type);
        OA_CHECK(type.piece_picture_corners == (std::vector<uint32_t>{18, 0, 3}));
        OA_CHECK(type.piece_silhouette_corners == (std::vector<uint32_t>{27, 0, 3}));
    }

    // Real reduced tetrahedral and medium hulls count every corner they cast.
    auto dense_source = std::make_shared<models::Model>();
    dense_source->objects.push_back(coarse_cube());
    drawing::PreparedModel dense_prepared;
    dense_prepared.objects.resize(1);
    for (uint32_t face = 0; face < dense_source->objects[0].primitives.size(); ++face) {
        auto& polygon = dense_prepared.objects[0].primitives.emplace_back();
        polygon.source_index = face;
        polygon.flags = drawing::primitive_colored;
        polygon.color = opaque_color;
    }
    auto dense_instance = runtime::make_instance(dense_source);
    dense_instance.rebuild_transforms({});
    cards::CardTypes dense_types;
    const auto dense_full = cards::card_type(dense_types, dense_instance, dense_prepared);
    const auto dense_low = cards::card_type(
        dense_types, dense_instance, dense_prepared, oa::app::body_lod::Quality::low
    );
    const auto dense_medium = cards::card_type(
        dense_types, dense_instance, dense_prepared, oa::app::body_lod::Quality::medium
    );
    OA_CHECK(dense_full >= 0 && dense_low >= 0 && dense_medium >= 0);
    if (dense_full >= 0 && dense_low >= 0 && dense_medium >= 0) {
        const auto full_corners = dense_types.types[dense_full].record_count;
        OA_CHECK(dense_types.types[dense_low].record_count < full_corners);
        OA_CHECK(dense_types.types[dense_medium].record_count < full_corners);
        for (const auto index : {dense_full, dense_low, dense_medium}) {
            const auto& type = dense_types.types[index];
            check_cast_corners(type);
            OA_CHECK(type.piece_picture_corners == (std::vector<uint32_t>{type.record_count}));
            OA_CHECK(type.piece_silhouette_corners == (std::vector<uint32_t>{type.record_count}));
        }
    }
}

} // namespace
