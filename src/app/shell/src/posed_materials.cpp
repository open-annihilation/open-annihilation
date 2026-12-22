// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/posed_materials.hpp"

#include "oa/app/shell/structure_ground.hpp"
#include "oa/present/drawing/polygon.hpp"
#include "oa/present/model_pipeline.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace oa::app {
namespace {

namespace scene = oa::present::scene;
namespace pipeline = oa::present::model_pipeline;

constexpr int32_t fixed_bits = 16;
constexpr float fixed_one = 65536.0F;
constexpr std::size_t texture_corners = 4;
constexpr std::size_t shade_row_bytes = 256;
/// The shade row that leaves a face unlit.
constexpr uint8_t plain_row = 15;

/// Where a model stands in the window, in map pixels.
struct Standing {
    int32_t x{};
    int32_t z{};
    int32_t height{};

    /// @return the row of the classic picture its position lies on
    [[nodiscard]] int32_t row() const noexcept { return z - (height >> 1); }
};

Standing standing_of(const scene::Frame& frame, const scene::MeshDraw& mesh) noexcept {
    return {
        (mesh.position.x >> fixed_bits) - frame.view.camera_x,
        (mesh.position.z >> fixed_bits) - frame.view.camera_y,
        mesh.position.y >> fixed_bits
    };
}

/// Finds the picture a face shows now, or null for a face of one colour.
const scene::FacePicture*
shown_picture(const scene::MeshDraw& mesh, const scene::MeshFace& face, bool cached) {
    if (mesh.cover)
        return mesh.cover;
    if (face.flags & scene::face_colored)
        return nullptr;
    const scene::FacePicture* picture = face.picture;
    if (face.flags & scene::face_animated) {
        std::size_t index = 0;
        if (face.flags & scene::face_team)
            index = mesh.team;
        else if (face.cursor && !(cached && mesh.piece_still))
            index = face.cursor->frame_index;
        picture = index < face.sequence.size() ? &face.sequence[index] : nullptr;
    }
    if (!picture)
        throw std::runtime_error("Missing model texture.");
    return picture;
}

/// Takes a face's shade row from its first three corners. One that names a
/// corner twice keeps the straight-up normal.
uint8_t shade_row(
    const oa::present::ModelPolicy& policy,
    std::span<const scene::FixedPoint> points,
    std::span<const uint16_t> corners
) {
    base::geometry::Vec3f normal{0, 1, 0};
    if (corners[0] != corners[1] && corners[1] != corners[2] && corners[2] != corners[0]) {
        const auto& a = points[corners[0]];
        const auto& b = points[corners[1]];
        const auto& c = points[corners[2]];
        normal = pipeline::face_normal(a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z);
    }
    return static_cast<uint8_t>(pipeline::shade_row(policy, normal.x, normal.y, normal.z));
}

/// Builds the materials of one layer, in the order its faces first use them.
class LayerMaterials {
  public:

    /// @param colours the mesh's palette and shade table
    /// @param key the index a texture leaves out
    /// @param[in,out] materials takes the layer's materials after its own
    LayerMaterials(
        const oa::present::ColourTables& colours,
        uint8_t key,
        std::vector<GroundMaterial>& materials
    )
        : colours_(colours), key_(key), materials_(materials) {}

    /// Adds a face's triangles, which fan from its first corner.
    void add(const PosedFace& face) {
        auto& triangles = materials_[material_of(face)].triangles;
        for (std::size_t i = 2; i < face.corners.size(); ++i)
            triangles.insert(
                triangles.end(), {face.corners[0], face.corners[i - 1], face.corners[i]}
            );
    }

  private:

    std::size_t material_of(const PosedFace& face) {
        const auto* indices = face.picture ? face.picture->indices : nullptr;
        const auto [entry, fresh] =
            places_.try_emplace({indices, face.colour, face.row}, materials_.size());
        if (fresh) {
            auto& material = materials_.emplace_back();
            const std::span<const uint8_t> texels =
                face.picture ? std::span(indices, texel_count(*face.picture))
                             : std::span(&face.colour, 1);
            material.width = face.picture ? static_cast<uint32_t>(face.picture->width) : 1;
            material.height = face.picture ? static_cast<uint32_t>(face.picture->height) : 1;
            material.pixels.reserve(texels.size());
            for (const auto index : texels)
                material.pixels.push_back(
                    face.picture && index == key_ ? 0 : shaded(index, face.row)
                );
        }
        return entry->second;
    }

    static std::size_t texel_count(const scene::FacePicture& picture) {
        if (!picture.indices)
            throw std::runtime_error("A model texture cannot be drawn.");
        return static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height);
    }

    /// @return the colour of an index in a shade row, opaque
    [[nodiscard]] uint32_t shaded(uint8_t index, uint8_t row) const {
        const std::size_t place = row * shade_row_bytes + index;
        const std::size_t shown = place < colours_.shade.size() ? colours_.shade[place] : index;
        const auto* colour = colours_.palette.data() + shown * 4;
        return 0xff000000U | uint32_t{colour[0]} << 16 | uint32_t{colour[1]} << 8 | colour[2];
    }

    const oa::present::ColourTables& colours_;
    uint8_t key_{};
    std::vector<GroundMaterial>& materials_;
    std::map<std::tuple<const uint8_t*, uint8_t, uint8_t>, std::size_t> places_{};
};

} // namespace

void visit_posed_layer(
    const scene::Frame& frame,
    const oa::present::GameRenderProfile& profile,
    const PosedLayer& layer,
    const std::function<void(const PosedFace&)>& visit
) {
    const auto& mesh = frame.meshes.at(layer.mesh);
    if (!mesh.model || !mesh.model->model)
        return;
    const auto at = standing_of(frame, mesh);
    const auto pieces = scene::pieces_of(frame, mesh);
    std::vector<GroundVertex> corners;
    for (std::size_t n = pieces.size(); n > 0; --n) {
        const auto& piece = pieces[n - 1];
        if (!(piece.flags & scene::piece_visible) ||
            ((piece.flags & scene::piece_cached) != 0) != layer.cached || piece.points.empty())
            continue;
        const auto& object = mesh.model->model->objects.at(piece.object);
        const auto& prepared = mesh.model->objects[piece.object];
        for (const auto& face : prepared.faces.subspan(prepared.skips_first ? 1 : 0)) {
            const std::span<const uint16_t> indices =
                object.primitives.at(face.primitive).vertex_indices;
            if (indices.size() < 3)
                continue;
            PosedFace posed{};
            posed.picture = shown_picture(mesh, face, layer.cached);
            posed.colour = posed.picture ? uint8_t{} : face.color;
            posed.row = mesh.lit && (piece.flags & scene::piece_lit)
                            ? shade_row(profile.model, piece.points, indices)
                            : plain_row;
            if (posed.picture && indices.size() > texture_corners)
                throw std::runtime_error("A model texture on more than four corners.");
            // The corners of the texture, the last texel's far edge left out.
            std::array<float, texture_corners> u{0.5F, 0.5F, 0.5F, 0.5F};
            auto v = u;
            if (posed.picture) {
                namespace polygon = oa::present::drawing::polygon;
                const auto right =
                    static_cast<float>(polygon::fixed(posed.picture->width) - 1) / fixed_one;
                const auto bottom =
                    static_cast<float>(polygon::fixed(posed.picture->height) - 1) / fixed_one;
                u = {0, right, right, 0};
                v = {0, 0, bottom, bottom};
            }
            pipeline::Bounds bounds(true);
            corners.clear();
            for (std::size_t i = 0; i < indices.size(); ++i) {
                const auto& point = piece.points[indices[i]];
                const auto shown =
                    pipeline::project_fixed(point.x, point.y, point.z, 1, false, false);
                bounds.extend(shown.x, shown.y);
                corners.push_back(
                    {static_cast<float>(at.x) + static_cast<float>(point.x) / fixed_one,
                     static_cast<float>(at.height) + static_cast<float>(point.y) / fixed_one,
                     static_cast<float>(at.z) - static_cast<float>(point.z) / fixed_one,
                     posed.picture ? u[i] : 0.5F,
                     posed.picture ? v[i] : 0.5F}
                );
            }
            posed.corners = corners;
            posed.box = {
                at.x + bounds.min_x,
                at.row() + bounds.min_y,
                at.x + bounds.max_x,
                at.row() + bounds.max_y
            };
            visit(posed);
        }
    }
}

std::optional<GroundPlot> posed_footprint(
    const scene::Frame& frame,
    const oa::present::GameRenderProfile& profile,
    const PosedLayer& layer
) {
    const auto& mesh = frame.meshes.at(layer.mesh);
    if (!mesh.structure)
        return std::nullopt;
    const auto height = static_cast<float>(standing_of(frame, mesh).height);
    structure_ground::BasePiece base;
    visit_posed_layer(frame, profile, layer, [&](const PosedFace& face) {
        for (const auto& corner : face.corners)
            structure_ground::note_base_corner(base, height - corner.elevation, corner.x, corner.z);
    });
    if (base.left > base.right || base.top > base.bottom)
        return std::nullopt;
    return GroundPlot{base.left, base.right, base.top, base.bottom, height - base.depth};
}

PosedModels posed_materials(
    const scene::Frame& frame,
    const oa::present::GameRenderProfile& profile,
    std::span<const PosedLayer> layers
) {
    PosedModels models;
    for (const auto& layer : layers) {
        const auto& mesh = frame.meshes.at(layer.mesh);
        auto colours =
            profile.colours(profile.context, oa::present::PictureUse::unit, mesh.colour_set);
        if (!mesh.lit)
            colours.shade = {};
        LayerMaterials materials(colours, profile.model.texture_key, models.materials);
        visit_posed_layer(frame, profile, layer, [&](const PosedFace& face) {
            materials.add(face);
        });
        if (const auto plot = posed_footprint(frame, profile, layer))
            models.foundations.push_back(*plot);
    }
    return models;
}

} // namespace oa::app
