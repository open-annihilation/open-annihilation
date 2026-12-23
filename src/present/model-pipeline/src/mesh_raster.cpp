// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The processor's drawing of a posed model's faces into an index plane and
// a depth plane, what a posed model covers, and a graphics pack's picture as
// palette indices.
#include "oa/present/model_pipeline/mesh_raster.hpp"

#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/drawing/span_sample.hpp"
#include "oa/present/model_pipeline.hpp"

#include <algorithm>
#include <bit>
#include <vector>

namespace oa::present::model_pipeline {
namespace {

constexpr std::size_t palette_colours = 256;
constexpr std::size_t palette_entry_bytes = 4;
constexpr std::size_t texel_bytes = 4;
/// Indices in one row of a shade table.
constexpr std::size_t shade_row_indices = 256;
// The extremes a face's bounds start from.
constexpr int32_t no_vertex_low = 999999;
constexpr int32_t no_vertex_high = -999999;
/// Corners of a face a picture is stretched over.
constexpr std::size_t stretched_corners = 4;

/// A projected corner as the edge walk reads it.
struct Corner {
    int32_t x{};
    int32_t y{};
    int32_t depth{};
    int32_t shade{};
};

/// Where a corner lies on its picture, in 16.16 texels.
struct TexturePlace {
    uint32_t u{};
    uint32_t v{};
};

/// A direction a face or a corner faces.
struct Normal {
    float x{};
    float y{};
    float z{};
};

/// The calling thread's working buffers, which grow to the largest piece
/// drawn and are then used again.
struct Scratch {
    std::vector<drawing::DepthVertex> projected{};
    std::vector<Corner> corners{};
    std::vector<TexturePlace> places{};
    std::vector<Normal> sums{};
    std::vector<int32_t> uses{};
    std::vector<drawing::PolygonSpanRow> rows{};
};

Scratch& scratch() {
    thread_local Scratch held;
    return held;
}

/// Twice the signed area of a face's first three corners on the planes,
/// negative for a face turned away.
int64_t winding(std::span<const Corner> corners) noexcept {
    int64_t sum = 0;
    for (std::size_t i = 0; i < 3; ++i) {
        const Corner& a = corners[i];
        const Corner& b = corners[(i + 1) % 3];
        sum += int64_t{a.x} * b.y - int64_t{b.x} * a.y;
    }
    return sum;
}

/// How the spans of one face find and store their indices.
struct FaceSpans {
    bool skip_key{};    ///< leave out a texel equal to `key`
    uint8_t key{};      ///< the index a picture leaves out
    bool shaded{};      ///< step the shade across each span
    bool yield_equal{}; ///< leave a pixel whose height the plane already has
};

/// The rows one convex face crosses, as its edges bound them.
struct FaceRows {
    int32_t top{};    ///< the first row
    int32_t bottom{}; ///< the row after the last; `top` where it crosses none
};

/// Walks one convex face's edges, and keeps where they cross each row.
///
/// @param corners the face's corners on the planes, in order
/// @param places where each corner lies on the picture; null for a face of one colour
/// @param last_column a face wholly to the right of it crosses no row
/// @param end_row the row after the last one kept
/// @param[in,out] table takes the crossings, from the first row on
/// @return the rows
FaceRows walk_face(
    std::span<const Corner> corners,
    const TexturePlace* places,
    int32_t last_column,
    int32_t end_row,
    std::vector<drawing::PolygonSpanRow>& table
) {
    const auto count = static_cast<int32_t>(corners.size());
    const auto bounds = drawing::polygon_bounds(
        corners.data(), count, {no_vertex_low, no_vertex_high, no_vertex_low, no_vertex_high}
    );
    if (bounds.max_x < 0 || bounds.min_x > last_column || bounds.max_y < 0 ||
        bounds.min_y > end_row)
        return {};
    const FaceRows crossed{std::max(bounds.min_y, int32_t{0}), std::min(bounds.max_y, end_row)};
    if (crossed.bottom <= crossed.top)
        return {};
    // An edge walk may write past the rows read for a twisted face.
    const auto rows = static_cast<std::size_t>(crossed.bottom - crossed.top);
    const std::size_t needed = rows * corners.size() + corners.size();
    if (table.size() < needed)
        table.resize(needed);
    std::fill(
        table.begin(),
        table.begin() + static_cast<std::ptrdiff_t>(rows) + 1,
        drawing::PolygonSpanRow{}
    );
    const std::span<drawing::PolygonSpanRow> into(table);
    if (places != nullptr)
        drawing::scan_polygon(
            into,
            corners.data(),
            count,
            bounds,
            crossed.top,
            crossed.bottom,
            drawing::divide_steps,
            [places](int32_t corner) noexcept { return places[corner]; }
        );
    else
        drawing::scan_polygon(
            into, corners.data(), count, bounds, crossed.top, crossed.bottom, drawing::divide_steps
        );
    return crossed;
}

/// Fills one convex face's spans.
///
/// @param planes the planes
/// @param corners the face's projected corners, in order
/// @param places where each corner lies on the picture; null for a face of one colour
/// @param address gives the index at a 16.16 place on the picture
/// @param shade gives the index to store for an index and a 16.16 shade row
/// @param spans how the spans are drawn
/// @param[in,out] table the thread's span rows
template <class Address, class Shade>
void fill_face(
    const MeshPlanes& planes,
    std::span<const Corner> corners,
    const TexturePlace* places,
    Address address,
    Shade shade,
    const FaceSpans& spans,
    std::vector<drawing::PolygonSpanRow>& table
) {
    // The last column and the last row stay as they are.
    const int32_t clip_right = planes.width - 1;
    const FaceRows crossed = walk_face(corners, places, clip_right, planes.height - 1, table);
    const drawing::TexturedSpanSource<uint8_t, Address, Shade> source{
        address, shade, spans.key, spans.skip_key, spans.shaded, spans.yield_equal
    };
    std::size_t cursor = 0;
    for (int32_t y = crossed.top; y < crossed.bottom; ++y, ++cursor) {
        drawing::PolygonSpanRow& row = table[cursor];
        if (static_cast<int32_t>(uint32_t(row.right) - uint32_t(row.left)) <= 0)
            continue;
        const std::size_t offset =
            static_cast<std::size_t>(y) * static_cast<std::size_t>(planes.width);
        drawing::sample_textured_span(
            row,
            planes.indices + offset,
            planes.depth != nullptr ? planes.depth + offset : nullptr,
            0,
            clip_right,
            true,
            source,
            drawing::divide_steps
        );
    }
}

/// Works out the mean of the face normals at each of a piece's points, as a
/// game that shades by its corners lights them.
///
/// @param source the piece's object
/// @param object its faces
/// @param points the piece's posed points
/// @param[in,out] held the thread's buffers; `sums` takes the means
void corner_normals(
    const oa::formats::objects3d::Object& source,
    const scene::MeshObject& object,
    std::span<const scene::FixedPoint> points,
    Scratch& held
) {
    held.uses.assign(points.size(), 0);
    held.sums.assign(points.size(), Normal{0.0F, 0.0F, 0.0F});
    for (std::size_t i = object.skips_first ? 1 : 0; i < object.faces.size(); ++i) {
        const scene::MeshFace& face = object.faces[i];
        if (face.primitive >= source.primitives.size())
            continue;
        const auto& indices = source.primitives[face.primitive].vertex_indices;
        // Fewer than three corners, a repeated corner, or a corner past the
        // points keeps the straight-up normal.
        Normal normal{0.0F, 1.0F, 0.0F};
        if (indices.size() >= 3 && indices[0] != indices[1] && indices[1] != indices[2] &&
            indices[2] != indices[0] && indices[0] < points.size() && indices[1] < points.size() &&
            indices[2] < points.size()) {
            const scene::FixedPoint& a = points[indices[0]];
            const scene::FixedPoint& b = points[indices[1]];
            const scene::FixedPoint& c = points[indices[2]];
            const auto unit = face_normal(a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z);
            normal = {unit.x, unit.y, unit.z};
        }
        // How many of a face's corners are its own: a pack's face names its
        // last corner twice.
        const std::size_t count =
            face.corners.empty() ? indices.size() : std::min(indices.size(), face.corners.size());
        for (std::size_t corner = 0; corner < count; ++corner) {
            const uint16_t index = indices[corner];
            if (index >= points.size())
                continue;
            ++held.uses[index];
            held.sums[index].x += normal.x;
            held.sums[index].y += normal.y;
            held.sums[index].z += normal.z;
        }
    }
    for (std::size_t point = 0; point < points.size(); ++point) {
        if (held.uses[point] == 0)
            continue;
        const auto count = static_cast<float>(held.uses[point]);
        Normal& sum = held.sums[point];
        sum = {sum.x / count, sum.y / count, sum.z / count};
    }
}

/// Returns the picture a face with one shows in this draw.
///
/// @param face the face
/// @param look the draw's team and whether its running pictures stand still
/// @return the picture, or null for none that can be drawn
const scene::FacePicture* picture_of(const scene::MeshFace& face, const MeshLook& look) noexcept {
    const scene::FacePicture* picture = nullptr;
    if (!face.corners.empty() && face.indexed != nullptr) {
        picture = face.indexed;
    } else if ((face.flags & scene::face_animated) != 0) {
        std::size_t index = 0;
        if ((face.flags & scene::face_team) != 0)
            index = look.team;
        else if (!look.still && face.cursor != nullptr)
            index = face.cursor->frame_index;
        if (index < face.sequence.size())
            picture = &face.sequence[index];
    } else {
        picture = face.picture;
    }
    if (picture == nullptr || picture->indices == nullptr || picture->width <= 0 ||
        picture->height <= 0)
        return nullptr;
    return picture;
}

} // namespace

PaletteMatch::PaletteMatch(std::span<const uint8_t> palette, const ModelPolicy& policy)
    : texture_key_(policy.texture_key), image_key_(policy.image_key) {
    if (palette.size() >= palette_.size())
        std::copy_n(palette.begin(), palette_.size(), palette_.begin());
    const auto kept_out = [&](std::size_t index) {
        return index == texture_key_ || index == image_key_;
    };
    std::size_t first_free = 0;
    while (first_free + 1 < palette_colours && kept_out(first_free))
        ++first_free;
    first_free_ = static_cast<uint8_t>(first_free);
    // Each key takes the colour of the first index that is neither, so the
    // match never prefers a key to a colour as near, and a key it still
    // names stands for that index.
    for (std::size_t index = 0; index < palette_colours; ++index)
        if (kept_out(index))
            std::copy_n(
                palette_.begin() + first_free * palette_entry_bytes,
                palette_entry_bytes,
                palette_.begin() + index * palette_entry_bytes
            );
}

uint8_t PaletteMatch::nearest(uint8_t red, uint8_t green, uint8_t blue) {
    const uint32_t colour = uint32_t{red} << 16 | uint32_t{green} << 8 | blue;
    const auto [found, added] = found_.try_emplace(colour, uint8_t{});
    if (added) {
        const auto index =
            static_cast<std::size_t>(colour_vision::match_index(palette_, {red, green, blue}));
        found->second = static_cast<uint8_t>(
            index == texture_key_ || index == image_key_ ? first_free_ : index
        );
    }
    return found->second;
}

void index_picture(
    const scene::ColourPicture& picture,
    PaletteMatch& match,
    uint8_t texture_key,
    std::span<uint8_t> indices
) {
    if (picture.texels == nullptr || picture.width <= 0 || picture.height <= 0)
        return;
    const std::size_t count =
        static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height);
    if (indices.size() != count)
        return;
    const uint8_t* texel = picture.texels;
    for (std::size_t at = 0; at < count; ++at, texel += texel_bytes)
        indices[at] = picture.cut_out && texel[3] < scene::colour_cut_out_alpha
                          ? texture_key
                          : match.nearest(texel[0], texel[1], texel[2]);
}

void draw_mesh(
    const MeshPlanes& planes,
    const scene::MeshModel& model,
    std::span<const scene::MeshPiece> pieces,
    PiecePass pass,
    const MeshLook& look,
    ProjectPoint project,
    void* context
) {
    if (look.policy == nullptr || model.model == nullptr || project == nullptr ||
        planes.indices == nullptr || planes.width <= 1 || planes.height <= 1)
        return;
    const ModelPolicy& policy = *look.policy;
    const std::span<const uint8_t> table = look.shade;
    const std::size_t shade_rows = table.size() / shade_row_indices;
    const bool through_table = look.lit && shade_rows != 0;
    // A cover without texels covers nothing.
    const scene::FacePicture* cover = look.cover;
    if (cover != nullptr && (cover->indices == nullptr || cover->width <= 0 || cover->height <= 0))
        cover = nullptr;
    Scratch& held = scratch();
    for (std::size_t n = pieces.size(); n != 0; --n) {
        const scene::MeshPiece& piece = pieces[n - 1];
        if ((piece.flags & pass.mask) != pass.value || piece.object >= model.objects.size() ||
            piece.object >= model.model->objects.size())
            continue;
        const scene::MeshObject& object = model.objects[piece.object];
        const oa::formats::objects3d::Object& source = model.model->objects[piece.object];
        held.projected.clear();
        for (const scene::FixedPoint& point : piece.points)
            held.projected.push_back(project(context, point));
        const bool lit = through_table && (piece.flags & scene::piece_lit) != 0;
        const bool by_corner = lit && policy.shading == ModelShading::corner_wrapped;
        if (by_corner)
            corner_normals(source, object, piece.points, held);
        for (std::size_t f = object.skips_first ? 1 : 0; f < object.faces.size(); ++f) {
            const scene::MeshFace& face = object.faces[f];
            if (face.primitive >= source.primitives.size())
                continue;
            const auto& indices = source.primitives[face.primitive].vertex_indices;
            const bool packs = !face.corners.empty();
            // A cover lies over a face as a game's own picture does.
            const bool own = packs && cover == nullptr;
            const std::size_t count = packs ? face.corners.size() : indices.size();
            if (count < 3 || indices.size() < count)
                continue;
            int32_t face_row = unlit_shade_row;
            if (lit && !by_corner && indices[0] < piece.points.size() &&
                indices[1] < piece.points.size() && indices[2] < piece.points.size()) {
                const scene::FixedPoint& a = piece.points[indices[0]];
                const scene::FixedPoint& b = piece.points[indices[1]];
                const scene::FixedPoint& c = piece.points[indices[2]];
                const auto unit = face_normal(a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z);
                face_row = shade_row(policy, unit.x, unit.y, unit.z);
            }
            held.corners.clear();
            bool valid = true;
            for (std::size_t corner = 0; corner < count; ++corner) {
                const uint16_t index = indices[corner];
                if (index >= held.projected.size()) {
                    valid = false;
                    break;
                }
                int32_t row = face_row;
                if (by_corner) {
                    const Normal& normal = held.sums[index];
                    row = shade_row(policy, normal.x, normal.y, normal.z);
                }
                const drawing::DepthVertex& placed = held.projected[index];
                held.corners.push_back({placed.x, placed.y, placed.depth, row});
            }
            if (!valid)
                continue;
            // The edge walk fills a face whose corners run down its right
            // side, and leaves out one turned away.
            if (policy.faced_by_first_corners && winding(held.corners) < 0)
                continue;
            // An index as the draw stores it: through the shade table's row
            // where the mesh is lit. A pack's picture never leaves a hole:
            // an index the shade makes the image's key takes the row above,
            // or the row below at the last, or stays unshaded.
            const auto shaded = [&](uint8_t index, uint32_t shade, bool no_hole) noexcept {
                if (!through_table)
                    return index;
                const auto row = static_cast<uint32_t>(static_cast<int32_t>(shade) >> 16);
                const auto at = [&](uint32_t of) {
                    return table[(index + std::size_t{of} * shade_row_indices) % table.size()];
                };
                uint8_t stored = at(row);
                if (no_hole && stored == policy.image_key) {
                    stored = at(row + 1 < shade_rows ? row + 1 : row - 1);
                    if (stored == policy.image_key)
                        stored = index;
                }
                return stored;
            };
            if (cover == nullptr && (face.flags & scene::face_colored) != 0) {
                const uint8_t colour = face.color;
                fill_face(
                    planes,
                    held.corners,
                    nullptr,
                    [colour](uint32_t, uint32_t) noexcept { return colour; },
                    [&](uint8_t index, uint32_t shade) noexcept {
                        return shaded(index, shade, false);
                    },
                    {false, 0, through_table, false},
                    held.rows
                );
                continue;
            }
            const scene::FacePicture* const picture =
                cover != nullptr ? cover : picture_of(face, look);
            if (picture == nullptr)
                continue;
            const int32_t width = picture->width;
            const int32_t height = picture->height;
            held.places.clear();
            if (own) {
                for (std::size_t corner = 0; corner < count; ++corner)
                    held.places.push_back(
                        {static_cast<uint32_t>(scene::texel_place(face.corners[corner].u, width)),
                         static_cast<uint32_t>(scene::texel_place(face.corners[corner].v, height))}
                    );
            } else {
                if (count != stretched_corners &&
                    !((policy.textured_triangles || packs) && count == 3))
                    continue;
                const uint32_t right = drawing::polygon::fixed(width - policy.texture_inset);
                const uint32_t bottom = drawing::polygon::fixed(height - policy.texture_inset);
                const std::array<TexturePlace, stretched_corners> stretched{
                    {{0, 0}, {right, 0}, {right, bottom}, {0, bottom}}
                };
                held.places.assign(stretched.begin(), stretched.begin() + count);
            }
            const uint8_t* const texels = picture->indices;
            const bool yields = policy.unlit_texture_tie == TextureTie::first && !look.lit &&
                                std::has_single_bit(static_cast<uint32_t>(width));
            fill_face(
                planes,
                held.corners,
                held.places.data(),
                [texels, width, height](uint32_t u, uint32_t v) noexcept {
                    const int32_t column =
                        std::clamp(static_cast<int32_t>(u) >> 16, int32_t{0}, width - 1);
                    const int32_t row =
                        std::clamp(static_cast<int32_t>(v) >> 16, int32_t{0}, height - 1);
                    return texels
                        [static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                         static_cast<std::size_t>(column)];
                },
                [&, own](uint8_t index, uint32_t shade) noexcept {
                    return shaded(index, shade, own);
                },
                {own, policy.texture_key, through_table, yields},
                held.rows
            );
        }
    }
}

ModelCover cover_model(
    const scene::MeshModel& model,
    std::span<const scene::MeshPiece> pieces,
    bool shadow,
    int32_t max_side
) {
    ModelCover cover;
    if (model.model == nullptr)
        return cover;
    // Every face's corners on the screen, one face after another.
    std::vector<Corner> corners;
    std::vector<std::size_t> counts;
    Bounds bounds(true);
    for (const scene::MeshPiece& piece : pieces) {
        if ((piece.flags & scene::piece_visible) == 0 ||
            piece.object >= model.model->objects.size())
            continue;
        for (const auto& face : model.model->objects[piece.object].primitives) {
            const auto& indices = face.vertex_indices;
            if (indices.size() < 3 ||
                std::any_of(indices.begin(), indices.end(), [&](uint16_t index) {
                    return index >= piece.points.size();
                }))
                continue;
            for (const uint16_t index : indices) {
                const auto& point = piece.points[index];
                const auto at = project_fixed(point.x, point.y, point.z, 1, shadow, false);
                bounds.extend(at.x, at.y);
                corners.push_back({at.x, at.y, at.depth, 0});
            }
            counts.push_back(indices.size());
        }
    }
    if (counts.empty() || bounds.max_x <= bounds.min_x || bounds.max_y <= bounds.min_y)
        return cover;
    const int64_t width = int64_t{bounds.max_x} - bounds.min_x;
    const int64_t height = int64_t{bounds.max_y} - bounds.min_y;
    if (width > max_side || height > max_side)
        return cover;
    cover.width = static_cast<int32_t>(width);
    cover.height = static_cast<int32_t>(height);
    cover.origin_x = -bounds.min_x;
    cover.origin_y = -bounds.min_y;
    cover.pixels.assign(static_cast<std::size_t>(width * height), 0);
    for (Corner& corner : corners) {
        corner.x -= bounds.min_x;
        corner.y -= bounds.min_y;
    }
    auto& table = scratch().rows;
    std::span<const Corner> rest(corners);
    for (const std::size_t count : counts) {
        const FaceRows crossed =
            walk_face(rest.first(count), nullptr, cover.width, cover.height, table);
        rest = rest.subspan(count);
        for (int32_t y = crossed.top; y < crossed.bottom; ++y) {
            // A face turned away runs its sides the other way round.
            const auto& row = table[static_cast<std::size_t>(y - crossed.top)];
            const int32_t low = std::clamp(std::min(row.left, row.right), 0, cover.width);
            const int32_t high = std::clamp(std::max(row.left, row.right), 0, cover.width);
            std::fill_n(
                cover.pixels.begin() + static_cast<std::ptrdiff_t>(y) * cover.width + low,
                high - low,
                uint8_t{1}
            );
        }
    }
    return cover;
}

} // namespace oa::present::model_pipeline
