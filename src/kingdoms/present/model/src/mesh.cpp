// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"
#include "oa/kingdoms/present/core/render_core_14.hpp"
#include "oa/kingdoms/present/core/render_core_20.hpp"

#include "oa/present/drawing/planes.hpp"

#include <algorithm>

namespace oa::kingdoms::present::model {

core::DepthVertex project_model_vertex(
    const KingdomsPoint& p, int32_t detail, bool shadow, bool double_size
) noexcept {
    const int32_t scale = double_size ? 2 : 1;
    const auto height = p.y >> 16;
    const auto rise = shadow ? height >> 2 : (height * scale) >> 1;
    auto x = (p.x >> 16) * scale + (shadow ? rise : 0);
    auto y = (static_cast<int32_t>(0u - static_cast<uint32_t>(p.z)) >> 16) * scale - rise;
    if (detail > 1) {
        x /= detail;
        y /= detail;
    }
    return {x, y, height};
}

namespace {

/// Tests the first triangle with the winding convention of the projected model.
bool front(std::span<const core::DepthVertex> face) {
    const auto a = face[0], b = face[1], c = face[2];
    const auto area = static_cast<uint32_t>(a.y - b.y) * static_cast<uint32_t>(c.x - b.x) -
                      static_cast<uint32_t>(c.y - b.y) * static_cast<uint32_t>(a.x - b.x);
    return static_cast<int32_t>(area) >= 0;
}

/// Computes the normal in model space, before screen projection or detail reduction.
base::geometry::Vec3f
normal(const KingdomsPoint& a, const KingdomsPoint& b, const KingdomsPoint& c) {
    if (&a == &b || &b == &c || &c == &a)
        return {0, 1, 0};
    const auto ab = base::geometry::vec3f_int_delta(b.x, b.y, b.z, a.x, a.y, a.z);
    const auto cb = base::geometry::vec3f_int_delta(b.x, b.y, b.z, c.x, c.y, c.z);
    const auto v = base::geometry::vec3f_cross(ab, cb);
    const auto length = core::render_float3_length(v);
    return {
        static_cast<float>(v.x / length),
        static_cast<float>(v.y / length),
        static_cast<float>(v.z / length)
    };
}

/// Selects a row of the owning side's shade table.
uint8_t shade(ModelLight light, base::geometry::Vec3f n) {
    const auto d = light.direction;
    const auto dot = double(n.z) * d.z + double(n.x) * d.x + double(n.y) * d.y;
    const auto diffuse = static_cast<int32_t>((dot > 0 ? 0 : -dot) * light.diffuse);
    return static_cast<uint8_t>(
        static_cast<uint32_t>(light.ambient) + static_cast<uint32_t>(diffuse)
    );
}

/// Looks up material overrides before the face's own animation or team picture.
core::Picture material(const ModelMesh& model, const KingdomsModelFace& face, bool cached) {
    const auto& object = model.state.object;
    if (!model.texture)
        not_implemented("model texture");
    if (object.is_frozen && object.frozen)
        return model.texture(model.context, object.frozen, 0);
    if (object.is_stone && object.stone)
        return model.texture(model.context, object.stone, 0);
    if (!(face.flags & 2))
        return model.texture(model.context, face.texture.source.name_or_picture, 0);
    const auto cursor = face.texture.animation;
    const uint16_t frame = (face.flags & 4) ? model.team : cached ? 0 : cursor.frame;
    return model.texture(model.context, cursor.sequence, frame);
}

/// Both cameras use the same piece walk, material overrides and side lighting.
template <class Piece, class Accept, class Draw>
void walk_faces(
    const ModelMesh& model,
    bool lighting,
    bool cached,
    bool shadow,
    Piece begin,
    Accept accept,
    Draw draw
) {
    const auto& state = model.state;
    const auto& object = state.object;
    const auto hooks = model.geometry.pieces();
    for (auto i = object.piece_count; i > 0;) {
        const auto& piece = state.piece_at(static_cast<size_t>(--i));
        if (!(piece.flags & 1) || bool(piece.flags & 2) != cached || (shadow && !(piece.flags & 8)))
            continue;
        const auto& node = hooks.node(hooks.context, piece.model);
        if (node.vertex_count <= 0)
            continue;
        const auto count = static_cast<size_t>(node.vertex_count);
        const auto* points = state.vertices(piece.vertices, count);
        begin(points, count);
        auto faces = model.geometry.faces(node);
        if (node.selection_face != no_selection_face && !faces.empty())
            faces = faces.subspan(1);
        for (const auto& face : faces) {
            if (face.index_count < 3)
                continue;
            if (!accept(face))
                continue;
            uint8_t level = 15;
            if (lighting && (piece.flags & 4)) {
                level = shade(
                    model.light,
                    normal(
                        points[model.geometry.index(face, 0)],
                        points[model.geometry.index(face, 1)],
                        points[model.geometry.index(face, 2)]
                    )
                );
            }
            if ((face.flags & 1) && (shadow || (!object.is_stone && !object.is_frozen)))
                draw(nullptr, static_cast<uint8_t>(face.colour_index), level);
            else {
                const auto image = material(model, face, cached);
                draw(&image, 0, level);
            }
        }
    }
}

void draw_faces(
    core::Picture& picture, const ModelMesh& model, bool lighting, bool cached, bool shadow
) {
    const auto& object = model.state.object;
    const int32_t detail =
        shadow ? object.shadow.detail_divisor : object.first_surface.detail_divisor;
    const int32_t bias = shadow ? 25 : (model.traits & OA_KINGDOMS_TRAIT_DIGGER) ? 125 : 50;
    std::vector<core::PolygonSpanRow> rows(picture.height);
    core::FaceTarget target{picture, model.pixels, rows, {}, 15, !shadow, true};
    if (lighting) {
        if (model.shades.empty())
            not_implemented("model shade table");
        target.shades = model.shades;
    }
    std::vector<core::DepthVertex> projected, outline;
    const auto begin = [&](const KingdomsPoint* points, size_t count) {
        projected.resize(count);
        for (size_t j = 0; j < count; ++j) {
            auto vertex = project_model_vertex(
                points[j], detail, shadow, model.double_size && cached && !shadow
            );
            vertex.x += picture.origin_x;
            vertex.y += picture.origin_y;
            vertex.depth += bias;
            projected[j] = vertex;
        }
    };
    const auto accept = [&](const KingdomsModelFace& face) {
        outline.resize(static_cast<size_t>(face.index_count));
        for (size_t j = 0; j < outline.size(); ++j)
            outline[j] = projected.at(model.geometry.index(face, j));
        return front(outline);
    };
    walk_faces(
        model,
        lighting,
        cached,
        shadow,
        begin,
        accept,
        [&](const core::Picture* image, uint8_t colour, uint8_t level) {
            target.level = level;
            if (image)
                core::ui_hud_build_overlay_span(target, *image, outline, {}, model.key);
            else
                core::ui_hud_project_overlay_span(target, outline, colour);
        }
    );
}
} // namespace

void visit_posed_faces(
    const ModelMesh& model, bool lighting, bool cached, const PosedFaces& destination
) {
    std::span<const KingdomsPoint> points;
    std::vector<KingdomsPoint> outline;
    const auto begin = [&](const KingdomsPoint* vertices, size_t count) {
        points = {vertices, count};
    };
    const auto accept = [&](const KingdomsModelFace& face) {
        outline.resize(static_cast<size_t>(face.index_count));
        for (size_t j = 0; j < outline.size(); ++j) {
            const auto index = model.geometry.index(face, j);
            if (index >= points.size())
                not_implemented("posed face index");
            outline[j] = points[index];
        }
        return true;
    };
    walk_faces(
        model,
        lighting,
        cached,
        false,
        begin,
        accept,
        [&](const core::Picture* image, uint8_t colour, uint8_t level) {
            destination.face(destination.context, outline, image, colour, level);
        }
    );
}

void render_copy_sparse_depth(
    const core::Picture& source, const core::Picture& target, const core::PictureAccess& access
) {
    if (!target.aux || !target.width || !target.height)
        return;
    if (!access.resolve || !source.aux)
        not_implemented("model depth reduction");
    oa::present::drawing::copy_sparse_depth(
        access.resolve(access.context, source.aux),
        source.width,
        access.resolve(access.context, target.aux),
        target.width,
        target.height
    );
}

void ui_hud_build_overlay_mesh(
    core::Picture& picture, const ModelMesh& model, bool lighting, bool cached
) {
    if (!cached || !model.double_size) {
        draw_faces(picture, model, lighting, cached, false);
        return;
    }
    const auto count = size_t(picture.width) * picture.height * 4;
    const auto& pixels = model.pixels;
    if (!pixels.refer || !model.composite || count > model.workspace.size() / 2)
        not_implemented("double size model picture");
    auto& header = *model.composite;
    header.width = static_cast<uint16_t>(picture.width * 2);
    header.height = static_cast<uint16_t>(picture.height * 2);
    header.origin_x = static_cast<int16_t>(picture.origin_x * 2);
    header.origin_y = static_cast<int16_t>(picture.origin_y * 2);
    header.key = 9;
    header.encoding = 0;
    header.after_child_draw_mode = 0;
    auto image = header;
    auto* colour = model.workspace.data();
    auto* depth = colour + model.workspace.size() / 2;
    image.data = pixels.refer(pixels.context, colour);
    image.aux = pixels.refer(pixels.context, depth);
    std::fill_n(colour, count, image.key);
    std::fill_n(depth, count, uint8_t{});
    draw_faces(image, model, lighting, true, false);
    core::render_halve_picture(image, picture, pixels, model.alpha);
    render_copy_sparse_depth(image, picture, pixels);
}

void ui_hud_project_overlay_point(core::Picture& picture, const ModelMesh& model) {
    draw_faces(picture, model, false, true, true);
    core::render_clear_nonkey_pixels(picture, model.pixels);
}

} // namespace oa::kingdoms::present::model
