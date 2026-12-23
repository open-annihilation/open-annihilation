// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 3DO models as card-ready meshes: triangles, textures, piece hierarchy,
// the vertex normals and the projection.
#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/base/game_math/wrap.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/geometry.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace oa::present::gpu_world {
namespace {

using formats::objects3d::FixedVector3;
using formats::objects3d::kNoObject;

constexpr std::size_t quad_corners = 4;
constexpr uint8_t opaque = 255;
constexpr uint8_t white = 255;
constexpr uint32_t fan_from_first_corner = 0;
constexpr uint32_t fan_from_second_corner = 1;
/// A picture's far edge in a face's own coordinates (scene::PicturePoint).
constexpr float picture_coordinate_unit = 65536.0F;

/// Folds ASCII upper case to lower case, as the texture library keys its sequences.
///
/// @param text sequence name
/// @return the folded name
std::string folded(std::string_view text) {
    std::string out(text);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return out;
}

using oa::base::game_math::wrap_neg;

/// Converts a 16.16 coordinate to world units, counting a value a float cannot hold.
///
/// @param value 16.16 coordinate
/// @param[in,out] inexact count of coordinates rounded by the conversion
/// @return the coordinate in world units
float to_world(int32_t value, uint32_t& inexact) noexcept {
    const auto as_float = static_cast<float>(value);
    if (static_cast<double>(as_float) != static_cast<double>(value))
        ++inexact;
    return as_float / fixed_units_per_world_unit;
}

/// Floors a projected coordinate to a whole pixel.
///
/// @param value coordinate in pixels
/// @return the pixel
int32_t floor_pixel(float value) noexcept {
    return static_cast<int32_t>(std::floor(value));
}

using oa::base::game_math::signed_high_word;

/// The frame corner each corner of a textured primitive maps to, 0 to 1 along each axis.
///
/// @param corner corner index, 0 to 3
/// @return u, then v
std::pair<float, float> texture_corner(std::size_t corner) noexcept {
    switch (corner) {
    case 0:
        return {0.0F, 0.0F};
    case 1:
        return {1.0F, 0.0F};
    case 2:
        return {1.0F, 1.0F};
    default:
        return {0.0F, 1.0F};
    }
}

/// A quad corner as today's whole walk sees it at rest: its pixel, and the
/// weights of the frame corner it carries.
struct WalkCorner {
    double x{};
    double y{};
    double u{};
    double v{};
};

/// What a chain of today's whole walk gives at a row: the edge's column and
/// its weights there.
struct WalkSide {
    double x{};
    double u{};
    double v{};
    bool found{};
};

/// Interpolates the corner weights at a point as today's whole walk does:
/// down the left and right chains of edges from the topmost corner to the
/// point's row, then along the row.
///
/// @param corners the quad's corners in order
/// @param x point, in pixels
/// @param y point
/// @param[out] u the weights at the point
/// @param[out] v
/// @return false when a chain turns back up (the quad is not convex at
///     rest) or the point's row has no span
bool whole_walk_at(
    const std::array<WalkCorner, quad_corners>& corners, double x, double y, double& u, double& v
) noexcept {
    std::size_t top = 0;
    std::size_t bottom = 0;
    for (std::size_t i = 1; i < quad_corners; ++i) {
        if (corners[i].y < corners[top].y)
            top = i;
        if (corners[bottom].y < corners[i].y)
            bottom = i;
    }
    const auto chain = [&](bool right, WalkSide& side) {
        side = {};
        for (std::size_t i = top; i != bottom;) {
            const std::size_t j =
                right ? (i + 1) % quad_corners : (i + quad_corners - 1) % quad_corners;
            const WalkCorner& a = corners[i];
            const WalkCorner& b = corners[j];
            if (a.y > b.y)
                return false;
            if (!side.found && a.y <= y && y < b.y) {
                const double t = (y - a.y) / (b.y - a.y);
                side = {a.x + t * (b.x - a.x), a.u + t * (b.u - a.u), a.v + t * (b.v - a.v), true};
            }
            i = j;
        }
        return side.found;
    };
    WalkSide left;
    WalkSide right;
    if (!chain(false, left) || !chain(true, right))
        return false;
    const double span = right.x - left.x;
    if (span <= 0.0)
        return false;
    const double s = (x - left.x) / span;
    u = left.u + s * (right.u - left.u);
    v = left.v + s * (right.v - left.v);
    return true;
}

/// Chooses the corner a quad's triangles fan from: the diagonal whose
/// midpoint today's whole walk interpolates nearer the mean of its corners.
///
/// @param corners the quad's corners at rest, in order
/// @return fan_from_first_corner to join corners 0 and 2,
///     fan_from_second_corner to join 1 and 3
uint32_t fan_corner(const std::array<WalkCorner, quad_corners>& corners) noexcept {
    double deviation[2] = {};
    bool walked[2] = {};
    for (std::size_t d = 0; d < 2; ++d) {
        const WalkCorner& a = corners[d];
        const WalkCorner& b = corners[d + 2];
        double u = 0.0;
        double v = 0.0;
        walked[d] = whole_walk_at(corners, (a.x + b.x) / 2, (a.y + b.y) / 2, u, v);
        deviation[d] = std::max(std::fabs(u - (a.u + b.u) / 2), std::fabs(v - (a.v + b.v) / 2));
    }
    if (!walked[1])
        return fan_from_first_corner;
    if (!walked[0])
        return fan_from_second_corner;
    return deviation[1] < deviation[0] ? fan_from_second_corner : fan_from_first_corner;
}

/// A piece's origin at rest in model space, and whether the processor's
/// transforms place the piece at all.
struct RestOrigin {
    float x{};
    float y{};
    float z{};
    bool under_root{};
};

/// What a build keeps while it walks a model.
struct Builder {
    const formats::objects3d::Model& model;
    const scene::MeshModel& prepared;
    const Palette& palette;
    float gamma{};
    ModelMesh& mesh;
    bool textured_triangles{}; ///< ModelPolicy::textured_triangles
    std::unordered_map<std::string, uint32_t> texture_index;
    std::vector<FixedVector3> points;
    std::vector<VertexNormal> normals;
    std::vector<RestOrigin> rest;

    /// Refuses the model with a message.
    static MeshBuildError refuse(const char* message, uint32_t object, uint32_t primitive) {
        return {message, object, primitive};
    }

    /// Checks a model's hierarchy as the model runtime checks it before instancing.
    ///
    /// @return the fault, or null
    const char* hierarchy_fault() const {
        // A non-owning handle: the check only reads the model.
        const std::shared_ptr<const formats::objects3d::Model> borrowed(
            std::shared_ptr<const formats::objects3d::Model>{}, &model
        );
        return sim::model_runtime::model_hierarchy_error(borrowed);
    }

    /// Checks every primitive of an object the mesh will walk.
    ///
    /// @param oi object index
    /// @return a null message, or why the object was refused
    MeshBuildError check_object(uint32_t oi) const {
        const auto& object = model.objects[oi];
        const auto& prep = prepared.objects[oi];
        if (object.vertices.size() > max_object_vertices)
            return refuse("3DO object has too many vertices", oi, 0);
        if (object.primitives.size() > max_object_primitives)
            return refuse("3DO object has too many primitives", oi, 0);
        if (prep.faces.size() != object.primitives.size())
            return refuse("prepared object does not match the model's", oi, 0);
        for (std::size_t pi = first_primitive(prep); pi < prep.faces.size(); ++pi) {
            const uint32_t drawn = prep.faces[pi].primitive;
            if (drawn >= object.primitives.size())
                return refuse(
                    "prepared primitive names no primitive of the object",
                    oi,
                    static_cast<uint32_t>(pi)
                );
            const auto& source = object.primitives[drawn];
            if (source.vertex_indices.size() > max_primitive_corners)
                return refuse("3DO primitive has too many corners", oi, drawn);
            for (const uint16_t index : source.vertex_indices)
                if (index >= object.vertices.size())
                    return refuse("3DO primitive names a vertex past the object's", oi, drawn);
        }
        return {};
    }

    /// Returns the first primitive drawn: the selection primitive, when there is one, is skipped.
    static std::size_t first_primitive(const scene::MeshObject& prep) noexcept {
        return prep.skips_first ? 1 : 0;
    }

    /// Resets the object's vertices to the loaded orientation.
    void load_points(const formats::objects3d::Object& object) {
        points.clear();
        points.reserve(object.vertices.size());
        for (const FixedVector3& vertex : object.vertices)
            points.push_back({wrap_neg(vertex.x), vertex.y, wrap_neg(vertex.z)});
    }

    /// Places a piece's origin at rest: its parent's origin plus its offset,
    /// as the processor's transforms add them with no turn; a piece outside
    /// the root's subtree, which they leave where it is, stays at the origin.
    void place_at_rest(uint32_t oi, const MeshPiece& piece) {
        RestOrigin origin;
        origin.under_root = oi == 0 || (piece.parent != no_piece && rest[piece.parent].under_root);
        if (origin.under_root) {
            const RestOrigin parent = piece.parent == no_piece ? RestOrigin{} : rest[piece.parent];
            origin.x = parent.x + piece.offset_x;
            origin.y = parent.y + piece.offset_y;
            origin.z = parent.z + piece.offset_z;
        }
        rest[oi] = origin;
    }

    /// Names the picture of a face of a pack's model: pack_texture_mark and
    /// the address of its picture, or of the first of its pictures.
    ///
    /// @param face a face with corners of its own
    /// @return the name
    static std::string pack_texture_name(const scene::MeshFace& face) {
        const void* picture = face.colours;
        if (picture == nullptr)
            picture = face.picture != nullptr ? face.picture : face.sequence.data();
        return pack_texture_mark + std::to_string(reinterpret_cast<uintptr_t>(picture));
    }

    /// Finds or adds the mesh's entry for a face's texture.
    ///
    /// @param face prepared face with a texture
    /// @param source the 3DO primitive, whose texture name tells the textures apart
    /// @return the entry's index
    uint32_t texture_of(const scene::MeshFace& face, const formats::objects3d::Primitive& source) {
        // A pack's face is told apart by its picture: every face of a piece
        // names the one sequence the game's own piece showed.
        std::string key =
            face.corners.empty() ? folded(source.texture_name) : pack_texture_name(face);
        if (const auto found = texture_index.find(key); found != texture_index.end())
            return found->second;
        MeshTexture texture;
        texture.name = key;
        if (face.colours != nullptr) {
            texture.colours = face.colours;
            texture.width = static_cast<uint16_t>(face.colours->width);
            texture.height = static_cast<uint16_t>(face.colours->height);
            texture.readable = face.colours->texels != nullptr;
            const auto index = static_cast<uint32_t>(mesh.textures.size());
            mesh.textures.push_back(std::move(texture));
            texture_index.emplace(std::move(key), index);
            return index;
        }
        texture.frames =
            face.picture != nullptr ? std::span(face.picture, std::size_t{1}) : face.sequence;
        texture.frame_count = static_cast<uint16_t>(texture.frames.size());
        const scene::FacePicture& first = texture.frames.front();
        texture.width = static_cast<uint16_t>(first.width);
        texture.height = static_cast<uint16_t>(first.height);
        texture.readable = first.indices != nullptr;
        for (const scene::FacePicture& frame : texture.frames)
            if (frame.width != first.width || frame.height != first.height)
                texture.frame_sizes_vary = true;
        // A face with one picture shows it whatever the side: only a sequence
        // holds a picture for each team.
        if (face.picture != nullptr)
            texture.kind = TextureKind::fixed;
        else if ((face.flags & scene::face_team) != 0)
            texture.kind = TextureKind::team;
        else if ((face.flags & scene::face_animated) != 0)
            texture.kind = TextureKind::animated;
        else
            texture.kind = TextureKind::fixed;
        const auto index = static_cast<uint32_t>(mesh.textures.size());
        mesh.textures.push_back(std::move(texture));
        texture_index.emplace(std::move(key), index);
        return index;
    }

    /// Chooses the corner a four-cornered primitive's triangles fan from,
    /// from the quad as today's whole walk sees it at rest.
    ///
    /// @param oi object index
    /// @param base the primitive's first corner in the mesh
    /// @return the corner, 0 or 1
    uint32_t quad_fan_corner(uint32_t oi, uint32_t base) const {
        std::array<WalkCorner, quad_corners> corners{};
        for (std::size_t k = 0; k < quad_corners; ++k) {
            const MeshVertex& vertex = mesh.vertices[base + k];
            const PixelPoint pixel = pixel_of_model_point(
                vertex.x + rest[oi].x, vertex.y + rest[oi].y, vertex.z + rest[oi].z, 0
            );
            const auto [u, v] = texture_corner(k);
            corners[k] = {static_cast<double>(pixel.x), static_cast<double>(pixel.y), u, v};
        }
        return fan_corner(corners);
    }

    /// Adds one object's piece, corners and triangles.
    ///
    /// @param oi object index
    /// @return a null message, or why the object was refused
    MeshBuildError add_object(uint32_t oi) {
        const auto& object = model.objects[oi];
        const auto& prep = prepared.objects[oi];
        MeshPiece piece;
        piece.object_index = oi;
        piece.parent = object.parent == kNoObject ? no_piece : object.parent;
        piece.offset_x = to_world(wrap_neg(object.offset_from_parent.x), mesh.inexact_positions);
        piece.offset_y = to_world(object.offset_from_parent.y, mesh.inexact_positions);
        piece.offset_z = to_world(wrap_neg(object.offset_from_parent.z), mesh.inexact_positions);
        piece.first_vertex = static_cast<uint32_t>(mesh.vertices.size());
        piece.first_primitive = static_cast<uint32_t>(mesh.primitives.size());
        place_at_rest(oi, piece);
        load_points(object);
        vertex_normals(object, prep, points, normals);
        for (std::size_t pi = first_primitive(prep); pi < prep.faces.size(); ++pi) {
            const scene::MeshFace& face = prep.faces[pi];
            const formats::objects3d::Primitive& source = object.primitives[face.primitive];
            // A pack's face is the corners it has coordinates for.
            const bool own = !face.corners.empty();
            const std::size_t count =
                own ? std::min(face.corners.size(), source.vertex_indices.size())
                    : source.vertex_indices.size();
            MeshPrimitive run;
            run.source_index = face.primitive;
            run.prepared_index = static_cast<uint32_t>(pi);
            if ((face.flags & scene::face_colored) != 0) {
                run.palette_index = face.color;
                if (count < 3) {
                    ++mesh.dropped_short_primitives;
                    continue;
                }
            } else {
                if ((!own && source.texture_name.empty()) ||
                    (face.picture == nullptr && face.sequence.empty() && face.colours == nullptr)) {
                    ++mesh.dropped_invisible_primitives;
                    continue;
                }
                if (own ? count < 3
                        : count != quad_corners && !(textured_triangles && count == 3)) {
                    ++mesh.dropped_textured_primitives;
                    continue;
                }
                run.texture = texture_of(face, source);
                run.flags = primitive_flag_textured;
                if (own)
                    run.flags |= primitive_flag_own_corners;
                if ((face.flags & scene::face_team) != 0)
                    run.flags |= primitive_flag_team;
                else if ((face.flags & scene::face_animated) != 0)
                    run.flags |= primitive_flag_animated;
            }
            if (mesh.vertices.size() + count > max_mesh_vertices)
                return refuse("mesh has too many vertices", oi, face.primitive);
            const auto base = static_cast<uint32_t>(mesh.vertices.size());
            run.first_vertex = base;
            run.corner_count = static_cast<uint16_t>(count);
            const PaletteEntry& colour = palette.entries[run.palette_index];
            for (std::size_t k = 0; k < count; ++k) {
                const uint16_t index = source.vertex_indices[k];
                const FixedVector3& point = points[index];
                MeshVertex vertex;
                vertex.x = to_world(point.x, mesh.inexact_positions);
                vertex.y = to_world(point.y, mesh.inexact_positions);
                vertex.z = to_world(point.z, mesh.inexact_positions);
                vertex.normal_x = normals[index].x;
                vertex.normal_y = normals[index].y;
                vertex.normal_z = normals[index].z;
                vertex.piece = static_cast<uint16_t>(oi);
                vertex.flags = run.flags;
                vertex.alpha = opaque;
                if ((run.flags & primitive_flag_textured) != 0) {
                    const auto [u, v] =
                        own ? std::pair{
                                  static_cast<float>(face.corners[k].u) / picture_coordinate_unit,
                                  static_cast<float>(face.corners[k].v) / picture_coordinate_unit
                              }
                            : texture_corner(k);
                    vertex.u = u;
                    vertex.v = v;
                    vertex.red = white;
                    vertex.green = white;
                    vertex.blue = white;
                } else {
                    vertex.palette_index = run.palette_index;
                    vertex.red = gamma_channel(colour.r, gamma);
                    vertex.green = gamma_channel(colour.g, gamma);
                    vertex.blue = gamma_channel(colour.b, gamma);
                }
                mesh.vertices.push_back(vertex);
                mesh.source_vertex.push_back(index);
            }
            const uint32_t apex =
                count == quad_corners ? quad_fan_corner(oi, base) : fan_from_first_corner;
            run.first_index = static_cast<uint32_t>(mesh.indices.size());
            for (uint32_t k = 1; k + 1 < count; ++k) {
                mesh.indices.push_back(base + apex);
                mesh.indices.push_back(base + (apex + k) % static_cast<uint32_t>(count));
                mesh.indices.push_back(base + (apex + k + 1) % static_cast<uint32_t>(count));
            }
            run.index_count = static_cast<uint32_t>(mesh.indices.size()) - run.first_index;
            mesh.primitives.push_back(run);
        }
        piece.vertex_count = static_cast<uint32_t>(mesh.vertices.size()) - piece.first_vertex;
        piece.primitive_count =
            static_cast<uint32_t>(mesh.primitives.size()) - piece.first_primitive;
        mesh.pieces.push_back(piece);
        return {};
    }
};

/// Averages the normals of an object's drawn primitives into its vertices (vertex_normals).
///
/// @param object 3DO object
/// @param drawn a record of each primitive, in draw order
/// @param skips_first the first is the selection primitive
/// @param primitive_of gives the index of a record's 3DO primitive
/// @param points the object's vertices
/// @param[out] normals one per point
template <class Record, class PrimitiveOf>
void average_normals(
    const formats::objects3d::Object& object,
    std::span<const Record> drawn,
    bool skips_first,
    const PrimitiveOf& primitive_of,
    std::span<const FixedVector3> points,
    std::vector<VertexNormal>& normals
) {
    // Kept from call to call, so that a frame's lit pieces take no memory.
    thread_local std::vector<int32_t> uses;
    thread_local std::vector<VertexNormal> faces;
    const std::size_t first = skips_first ? 1 : 0;
    uses.assign(points.size(), 0);
    faces.assign(drawn.size(), VertexNormal{0.0F, 1.0F, 0.0F});
    normals.assign(points.size(), VertexNormal{0.0F, 0.0F, 0.0F});
    for (std::size_t i = first; i < drawn.size(); ++i) {
        const uint32_t source = primitive_of(drawn[i]);
        if (source >= object.primitives.size())
            continue;
        const auto& indices = object.primitives[source].vertex_indices;
        if (indices.size() < 3 || indices[0] == indices[1] || indices[1] == indices[2] ||
            indices[2] == indices[0] || indices[0] >= points.size() ||
            indices[1] >= points.size() || indices[2] >= points.size())
            continue;
        const FixedVector3& v0 = points[indices[0]];
        const FixedVector3& v1 = points[indices[1]];
        const FixedVector3& v2 = points[indices[2]];
        const auto unit =
            model_pipeline::face_normal(v0.x, v0.y, v0.z, v1.x, v1.y, v1.z, v2.x, v2.y, v2.z);
        faces[i] = {unit.x, unit.y, unit.z};
    }
    for (std::size_t i = first; i < drawn.size(); ++i) {
        const uint32_t source = primitive_of(drawn[i]);
        if (source >= object.primitives.size())
            continue;
        for (const uint16_t index : object.primitives[source].vertex_indices) {
            if (index >= points.size())
                continue;
            ++uses[index];
            normals[index].x += faces[i].x;
            normals[index].y += faces[i].y;
            normals[index].z += faces[i].z;
        }
    }
    for (std::size_t v = 0; v < points.size(); ++v) {
        if (uses[v] == 0)
            continue;
        const auto count = static_cast<float>(uses[v]);
        normals[v] = {normals[v].x / count, normals[v].y / count, normals[v].z / count};
    }
}

} // namespace

PixelPoint pixel_of_model_point(float x, float y, float z, int32_t depth_base) noexcept {
    const int32_t height = floor_pixel(y);
    PixelPoint pixel;
    pixel.x = floor_pixel(x);
    pixel.y = floor_pixel(-z) - (height >> 1);
    // The depth keeps the height's low 16 bits, as today's raster reads them.
    pixel.depth = depth_base + static_cast<int16_t>(static_cast<uint16_t>(height));
    return pixel;
}

PixelPoint pixel_of_model_point(const FixedVector3& point, int32_t depth_base) noexcept {
    const auto projected = model_pipeline::project_screen(
        signed_high_word(point.x),
        signed_high_word(point.y),
        signed_high_word(wrap_neg(point.z)),
        false
    );
    PixelPoint pixel;
    pixel.x = projected.x;
    pixel.y = projected.y;
    // The depth keeps the height's low 16 bits, as today's raster reads them.
    pixel.depth = depth_base + static_cast<int16_t>(static_cast<uint16_t>(projected.depth));
    return pixel;
}

MeshBuildError build_model_mesh(
    const formats::objects3d::Model& model,
    const scene::MeshModel& prepared,
    const Palette& palette,
    float gamma,
    ModelMesh& mesh,
    const ModelPolicy& policy
) {
    mesh = {};
    if (model.objects.empty())
        return Builder::refuse("3DO model has no objects", 0, 0);
    if (model.objects.size() > max_mesh_pieces)
        return Builder::refuse("3DO model has too many objects", 0, 0);
    if (prepared.model != &model)
        return Builder::refuse("prepared model was prepared for another model", 0, 0);
    if (prepared.owner.expired())
        return Builder::refuse("prepared model's model has been freed", 0, 0);
    if (prepared.objects.size() != model.objects.size())
        return Builder::refuse("prepared model does not match the model", 0, 0);
    Builder builder{
        model, prepared, palette, gamma, mesh, policy.textured_triangles, {}, {}, {}, {}
    };
    if (const char* fault = builder.hierarchy_fault(); fault != nullptr)
        return Builder::refuse(fault, 0, 0);
    for (uint32_t oi = 0; oi < model.objects.size(); ++oi) {
        if (const MeshBuildError error = builder.check_object(oi); error.message != nullptr) {
            mesh = {};
            return error;
        }
    }
    mesh.pieces.reserve(model.objects.size());
    builder.rest.resize(model.objects.size());
    for (uint32_t oi = 0; oi < model.objects.size(); ++oi) {
        if (const MeshBuildError error = builder.add_object(oi); error.message != nullptr) {
            mesh = {};
            return error;
        }
    }
    return {};
}

std::size_t mesh_bytes(const ModelMesh& mesh) noexcept {
    std::size_t bytes =
        mesh.vertices.size() * sizeof(MeshVertex) + mesh.source_vertex.size() * sizeof(uint16_t) +
        mesh.indices.size() * sizeof(uint32_t) + mesh.primitives.size() * sizeof(MeshPrimitive) +
        mesh.pieces.size() * sizeof(MeshPiece);
    for (const MeshTexture& texture : mesh.textures)
        bytes += sizeof(MeshTexture) + texture.name.size();
    return bytes;
}

void vertex_normals(
    const formats::objects3d::Object& object,
    const scene::MeshObject& prepared,
    std::span<const FixedVector3> points,
    std::vector<VertexNormal>& normals
) {
    average_normals(
        object,
        prepared.faces,
        prepared.skips_first,
        [](const scene::MeshFace& face) { return face.primitive; },
        points,
        normals
    );
}

void vertex_normals(
    const formats::objects3d::Object& object,
    const model::PreparedObject& prepared,
    std::span<const FixedVector3> points,
    std::vector<VertexNormal>& normals
) {
    average_normals(
        object,
        std::span<const model::PreparedPrimitive>(prepared.primitives),
        prepared.skips_first,
        [](const model::PreparedPrimitive& primitive) { return primitive.source_index; },
        points,
        normals
    );
}

int32_t shade_row(
    float normal_x, float normal_y, float normal_z, const present::ModelPolicy& policy
) noexcept {
    return model_pipeline::shade_row(policy, normal_x, normal_y, normal_z);
}

std::optional<int32_t> face_shade_row(
    std::span<const formats::objects3d::FixedVector3> points,
    const std::array<uint16_t, 3>& corners,
    const present::ModelPolicy& policy
) noexcept {
    const auto [first, second, third] = corners;
    if (std::max({first, second, third}) >= points.size())
        return std::nullopt;
    if (first == second || second == third || third == first)
        return shade_row(0.0F, 1.0F, 0.0F, policy);
    const auto& a = points[first];
    const auto& b = points[second];
    const auto& c = points[third];
    const auto normal = model_pipeline::face_normal(a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z);
    return shade_row(normal.x, normal.y, normal.z, policy);
}

} // namespace oa::present::gpu_world
