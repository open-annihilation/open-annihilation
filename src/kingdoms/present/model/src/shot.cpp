// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/shot.hpp"
#include "oa/kingdoms/present/model.hpp"

#include "oa/present/model_pipeline.hpp"

#include <algorithm>
#include <bit>

namespace oa::kingdoms::present::model {

void render_project_shot(
    const KingdomsGame& game,
    KingdomsPoint point,
    LoadedGeometry& geometry,
    sim::core::battle::AxisAngles angles,
    oa_ref32 palette,
    ShotPicture& picture,
    const ShotDisplay& display
) {
    namespace battle = sim::core::battle;
    const auto& draw = display.draw;
    if (!draw.holder || !draw.acquire || !draw.set_state || !draw.leave || !draw.blit_sprite ||
        !display.clear || !display.changed || !display.palette)
        not_implemented("projectile display");
    auto* owner = draw.context;
    auto* context = display.context;
    const auto device = draw.acquire(owner, draw.holder(owner));
    const auto pieces = geometry.pieces();
    const auto& node = pieces.node(pieces.context, geometry.root);
    const auto* vertices = pieces.vertices(pieces.context, node.vertices);
    const auto count = static_cast<size_t>(node.vertex_count);
    picture.rotated.resize(count);
    picture.projected.resize(count);
    const uint32_t x = uint32_t(point.x) - (uint32_t(game.view_x) << 16);
    const uint32_t z = uint32_t(point.z) - (uint32_t(game.view_y) << 16);
    oa::present::model_pipeline::Bounds bounds(true);
    for (size_t i = 0; i < count; ++i) {
        auto& p = picture.rotated[i];
        battle::sim_rotate_vector_three_axes(
            std::bit_cast<battle::AxisVector>(vertices[i]), p, angles
        );
        const KingdomsPoint relative{
            int32_t(x + p.x), int32_t(uint32_t(point.y) + p.y), int32_t(uint32_t(p.z) - z)
        };
        const auto at = project_model_vertex(relative, 1, false, false);
        picture.projected[i] = {at.x, at.y};
        bounds.extend(at.x, at.y);
    }
    const int32_t left = bounds.min_x, top = bounds.min_y;
    const int32_t right = bounds.max_x, bottom = bounds.max_y;
    for (auto& p : picture.projected) {
        p.x -= left;
        p.y -= top;
    }
    constexpr int32_t side = 256;
    auto& target = picture.surface;
    target.width = target.height = target.pitch = side;
    display.clear(context, target, model_image_key);
    auto faces = geometry.faces(node);
    if (node.selection_face != -1 && !faces.empty())
        faces = faces.subspan(1);
    std::vector<core::PicturePoint> outline;
    for (const auto& face : faces) {
        outline.resize(static_cast<size_t>(face.index_count));
        for (size_t i = 0; i < outline.size(); ++i)
            outline[i] = picture.projected.at(geometry.index(face, i));
        if (face.flags & 1) {
            if (!display.solid)
                not_implemented("solid projectile face");
            display.solid(context, target, outline, static_cast<uint8_t>(face.colour_index));
        } else {
            if (!display.textured || ((face.flags & 2) && !display.current))
                not_implemented("textured projectile face");
            const auto frame = (face.flags & 2) ? display.current(context, face.texture.animation)
                                                : face.texture.source.name_or_picture;
            display.textured(context, target, outline, frame);
        }
    }
    draw.set_state(owner, device, 4);
    draw.set_state(owner, device, 8);
    display.palette(context, picture.texture, palette);
    display.changed(context, picture.texture);
    const auto quad = core::picture_quad(
        float(left),
        float(top),
        float(right),
        float(bottom),
        0xffffffffu,
        float(uint32_t(right) - uint32_t(left)) / side,
        float(uint32_t(bottom) - uint32_t(top)) / side
    );
    core::submit_picture_quad(draw, device, picture.texture, quad, false);
    target.width = target.height = target.pitch = side * 2;
    draw.leave(owner, draw.holder(owner));
}

} // namespace oa::kingdoms::present::model
