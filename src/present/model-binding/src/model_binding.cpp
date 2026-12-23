// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece binding, the drawn model the game draws a unit from, and a software
// frame of a posed replacement, which a check compares.

#include "oa/present/model_binding.hpp"

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::model_binding {
namespace {

using oa::formats::gltf::Document;
using oa::formats::gltf::Node;
using oa::formats::gltf::no_parent;
using oa::formats::gltf::unit;

constexpr int64_t screen_limit = static_cast<int64_t>(4096) << 16;
constexpr char missing_prefix[] = "the replacement is missing pieces: ";
constexpr char name_too_long[] = "a piece name is too long";
constexpr char kept_prefix[] = "the kept piece ";
constexpr char kept_suffix[] = " is not a piece of the game's own model";

/// Clamps a signed value to the int32 range.
///
/// @param value the value
/// @return `value` limited to int32
int32_t sat32(int64_t value) noexcept {
    if (value > std::numeric_limits<int32_t>::max())
        return std::numeric_limits<int32_t>::max();
    if (value < std::numeric_limits<int32_t>::min())
        return std::numeric_limits<int32_t>::min();
    return static_cast<int32_t>(value);
}

/// Adds two int32 values and saturates.
///
/// @param first left operand
/// @param second right operand
/// @return the sum, limited to int32
int32_t sat_add(int32_t first, int32_t second) noexcept {
    return sat32(static_cast<int64_t>(first) + second);
}

/// Subtracts two int32 values and saturates.
///
/// @param first left operand
/// @param second right operand
/// @return the difference, limited to int32
int32_t sat_sub(int32_t first, int32_t second) noexcept {
    return sat32(static_cast<int64_t>(first) - second);
}

/// Multiplies two 16.16 values, rounding to nearest, ties away from zero.
///
/// The product is saturated to int32. A product of two int32 values never
/// overflows the 64-bit intermediate.
///
/// @param first left factor, 16.16
/// @param second right factor, 16.16
/// @return the rounded product, 16.16
int32_t mul_fixed(int32_t first, int32_t second) noexcept {
    const int64_t product = static_cast<int64_t>(first) * static_cast<int64_t>(second);
    const bool negative = product < 0;
    uint64_t magnitude =
        negative ? static_cast<uint64_t>(-product) : static_cast<uint64_t>(product);
    magnitude = (magnitude + 32768U) >> 16U;
    if (magnitude > static_cast<uint64_t>(std::numeric_limits<int32_t>::max()))
        return negative ? std::numeric_limits<int32_t>::min() : std::numeric_limits<int32_t>::max();
    const auto positive = static_cast<int32_t>(magnitude);
    return negative ? static_cast<int32_t>(-positive) : positive;
}

/// Rounds a coordinate to int32, saturating outside that range.
///
/// @param value the coordinate
/// @return the rounded value
int32_t round_sat(double value) noexcept {
    if (value >= static_cast<double>(std::numeric_limits<int32_t>::max()))
        return std::numeric_limits<int32_t>::max();
    if (value <= static_cast<double>(std::numeric_limits<int32_t>::min()))
        return std::numeric_limits<int32_t>::min();
    return static_cast<int32_t>(std::llrint(value));
}

/// Turns one coordinate pair the way the simulation turns a piece.
///
/// Angle 0 and a zero vector are left as they are. The result saturates
/// instead of keeping only the low 32 bits, because this is a picture.
///
/// @param[in,out] first first coordinate of the pair
/// @param[in,out] second second coordinate of the pair
/// @param angle angle word, 65536 per turn
void rotate_sat(int32_t& first, int32_t& second, int16_t angle) noexcept {
    if (angle == 0 || (first == 0 && second == 0))
        return;
    const oa::base::game_math::RotatedPair turned =
        oa::base::game_math::rotate_pair(first, second, angle);
    first = round_sat(turned.first);
    second = round_sat(turned.second);
}

/// A 3 by 3 linear map and a translation, both 16.16. The matrix is column-major.
struct Placed {
    int32_t linear[9]{unit, 0, 0, 0, unit, 0, 0, 0, unit};
    int32_t translation[3]{};
};

/// Applies a column-major 3 by 3 to a vector. Each product is rounded, then summed.
///
/// @param linear the matrix, column-major
/// @param value the vector
/// @param[out] out the mapped vector
void map_vector(const int32_t linear[9], const int32_t value[3], int32_t out[3]) noexcept {
    for (int row = 0; row < 3; ++row) {
        const int64_t sum = static_cast<int64_t>(mul_fixed(linear[row], value[0])) +
                            static_cast<int64_t>(mul_fixed(linear[3 + row], value[1])) +
                            static_cast<int64_t>(mul_fixed(linear[6 + row], value[2]));
        out[row] = sat32(sum);
    }
}

/// Composes two placements. `parent` is applied after `local`.
///
/// @param parent the parent's placement
/// @param local the node's own placement
/// @return the placement in the parent's parent's space
Placed compose(const Placed& parent, const Placed& local) noexcept {
    Placed out;
    for (int column = 0; column < 3; ++column) {
        const int32_t value[3] = {
            local.linear[column * 3], local.linear[column * 3 + 1], local.linear[column * 3 + 2]
        };
        int32_t mapped[3];
        map_vector(parent.linear, value, mapped);
        out.linear[column * 3] = mapped[0];
        out.linear[column * 3 + 1] = mapped[1];
        out.linear[column * 3 + 2] = mapped[2];
    }
    int32_t moved[3];
    map_vector(parent.linear, local.translation, moved);
    out.translation[0] = sat_add(moved[0], parent.translation[0]);
    out.translation[1] = sat_add(moved[1], parent.translation[1]);
    out.translation[2] = sat_add(moved[2], parent.translation[2]);
    return out;
}

/// Writes the 3 by 3 of a quaternion into `linear`, column-major.
///
/// The identity quaternion (0, 0, 0, 1) stays the identity. (0, 1, 0, 0)
/// maps (x, y, z) to (-x, y, -z).
///
/// @param rotation x, y, z, w in 16.16
/// @param[out] linear nine column-major coefficients
void quaternion_linear(const int32_t rotation[4], int32_t linear[9]) noexcept {
    const int32_t x = rotation[0];
    const int32_t y = rotation[1];
    const int32_t z = rotation[2];
    const int32_t w = rotation[3];
    const int32_t xx = mul_fixed(x, x);
    const int32_t yy = mul_fixed(y, y);
    const int32_t zz = mul_fixed(z, z);
    const int32_t xy = mul_fixed(x, y);
    const int32_t xz = mul_fixed(x, z);
    const int32_t yz = mul_fixed(y, z);
    const int32_t wx = mul_fixed(w, x);
    const int32_t wy = mul_fixed(w, y);
    const int32_t wz = mul_fixed(w, z);
    auto twice = [](int32_t value) noexcept { return sat32(static_cast<int64_t>(value) << 1); };
    linear[0] = sat_sub(unit, twice(sat_add(yy, zz)));
    linear[4] = sat_sub(unit, twice(sat_add(xx, zz)));
    linear[8] = sat_sub(unit, twice(sat_add(xx, yy)));
    linear[3] = twice(sat_sub(xy, wz));
    linear[6] = twice(sat_add(xz, wy));
    linear[1] = twice(sat_add(xy, wz));
    linear[7] = twice(sat_sub(yz, wx));
    linear[2] = twice(sat_sub(xz, wy));
    linear[5] = twice(sat_add(yz, wx));
}

/// Scales the columns of a linear map.
///
/// @param[in,out] linear column-major matrix
/// @param scale x, y, z scales in 16.16
void scale_columns(int32_t linear[9], const int32_t scale[3]) noexcept {
    for (int column = 0; column < 3; ++column) {
        for (int row = 0; row < 3; ++row)
            linear[column * 3 + row] = mul_fixed(linear[column * 3 + row], scale[column]);
    }
}

/// Applies a script turn to each column: xy, then yz, then xz.
///
/// @param[in,out] linear column-major matrix
/// @param pose the piece pose; null is no turn
void script_turn(int32_t linear[9], const PiecePose* pose) noexcept {
    if (pose == nullptr || (pose->turn_x == 0 && pose->turn_y == 0 && pose->turn_z == 0))
        return;
    const auto xy = static_cast<int16_t>(pose->turn_z);
    const auto yz = static_cast<int16_t>(pose->turn_x);
    const auto xz = static_cast<int16_t>(pose->turn_y);
    for (int column = 0; column < 3; ++column) {
        int32_t& x = linear[column * 3];
        int32_t& y = linear[column * 3 + 1];
        int32_t& z = linear[column * 3 + 2];
        rotate_sat(x, y, xy);
        rotate_sat(y, z, yz);
        rotate_sat(x, z, xz);
    }
}

/// The node's own placement, before its parent is applied.
///
/// @param node the glTF node
/// @param pose the bound piece, or null when the node is unbound
/// @return scale, rest rotation, script rotation, then translation
Placed local_placement(const Node& node, const PiecePose* pose) noexcept {
    Placed placed;
    if (node.matrix_set) {
        placed.linear[0] = node.matrix[0];
        placed.linear[1] = node.matrix[1];
        placed.linear[2] = node.matrix[2];
        placed.linear[3] = node.matrix[4];
        placed.linear[4] = node.matrix[5];
        placed.linear[5] = node.matrix[6];
        placed.linear[6] = node.matrix[8];
        placed.linear[7] = node.matrix[9];
        placed.linear[8] = node.matrix[10];
        placed.translation[0] = node.matrix[12];
        placed.translation[1] = node.matrix[13];
        placed.translation[2] = node.matrix[14];
    } else {
        quaternion_linear(node.rotation, placed.linear);
        scale_columns(placed.linear, node.scale);
        placed.translation[0] = node.translation[0];
        placed.translation[1] = node.translation[1];
        placed.translation[2] = node.translation[2];
    }
    script_turn(placed.linear, pose);
    if (pose != nullptr) {
        placed.translation[0] = sat_add(placed.translation[0], pose->move_x);
        placed.translation[1] = sat_add(placed.translation[1], pose->move_y);
        placed.translation[2] = sat_add(placed.translation[2], pose->move_z);
    }
    return placed;
}

/// Reports whether two names match, ignoring ASCII case. Empty matches nothing.
///
/// @param left one name
/// @param right the other name
/// @return true when both are non-empty and equal aside from ASCII case
bool same_piece_name(std::string_view left, std::string_view right) noexcept {
    if (left.empty() || left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        unsigned char a = static_cast<unsigned char>(left[index]);
        unsigned char b = static_cast<unsigned char>(right[index]);
        if (a >= 'A' && a <= 'Z')
            a = static_cast<unsigned char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = static_cast<unsigned char>(b - 'A' + 'a');
        if (a != b)
            return false;
    }
    return true;
}

/// A vertex in the image, in 16.16 pixels, plus the file-space z used for depth.
struct ScreenPoint {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// Projects one file-space point into the image.
///
/// Y points up. z/4 is added to x and z/8 to y, both toward zero, so a
/// turn out of the plane moves the picture. The offset from the centre is
/// clamped to 4096 pixels so later edge products fit in 64 bits.
///
/// @param placed the node's placement
/// @param position x, y, z in the node's space, 16.16
/// @param width image width in pixels
/// @param height image height in pixels
/// @return the point in image space
ScreenPoint
project(const Placed& placed, const int32_t position[3], uint32_t width, uint32_t height) noexcept {
    int32_t world[3];
    map_vector(placed.linear, position, world);
    world[0] = sat_add(world[0], placed.translation[0]);
    world[1] = sat_add(world[1], placed.translation[1]);
    world[2] = sat_add(world[2], placed.translation[2]);
    const int32_t sheared_x = sat_add(world[0], world[2] / 4);
    const int32_t sheared_y = sat_add(world[1], world[2] / 8);
    auto clamp_offset = [](int32_t value) noexcept {
        int64_t pixels = static_cast<int64_t>(value) * frame_pixels_per_unit;
        if (pixels > screen_limit)
            pixels = screen_limit;
        if (pixels < -screen_limit)
            pixels = -screen_limit;
        return pixels;
    };
    const int64_t centre_x = static_cast<int64_t>(width) << 15;
    const int64_t centre_y = static_cast<int64_t>(height) << 15;
    ScreenPoint point;
    point.x = sat32(centre_x + clamp_offset(sheared_x));
    point.y = sat32(centre_y - clamp_offset(sheared_y));
    point.z = world[2];
    return point;
}

/// The edge function of the directed segment ab at p. Zero means p is on the line.
///
/// @param ax start x
/// @param ay start y
/// @param bx end x
/// @param by end y
/// @param px point x
/// @param py point y
/// @return the cross product
int64_t edge(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t px, int32_t py) noexcept {
    const int64_t dx = static_cast<int64_t>(bx) - ax;
    const int64_t dy = static_cast<int64_t>(by) - ay;
    const int64_t px_rel = static_cast<int64_t>(px) - ax;
    const int64_t py_rel = static_cast<int64_t>(py) - ay;
    return dx * py_rel - dy * px_rel;
}

/// Floor of a 16.16 pixel coordinate, toward -infinity.
///
/// @param coordinate the coordinate
/// @return the pixel index
int pixel_floor(int32_t coordinate) noexcept {
    return static_cast<int>(coordinate >> 16);
}

/// Writes one triangle into the frame when it faces either way and has area.
///
/// A pixel whose centre is on the same side of every edge, including on an
/// edge, is inside. Depth is the average of the three vertex z values.
/// A later triangle wins a tie.
///
/// @param a first vertex
/// @param b second vertex
/// @param c third vertex
/// @param colour red, green, blue, alpha
/// @param[in,out] pixels the image, row-major
/// @param[in,out] depth the depth of each pixel
/// @param width image width
/// @param height image height
void paint_triangle(
    ScreenPoint a,
    ScreenPoint b,
    ScreenPoint c,
    const uint8_t colour[4],
    std::vector<uint8_t>& pixels,
    std::vector<int32_t>& depth,
    uint32_t width,
    uint32_t height
) noexcept {
    const int64_t area = edge(a.x, a.y, b.x, b.y, c.x, c.y);
    if (area == 0)
        return;
    const int min_x = std::min(a.x, std::min(b.x, c.x));
    const int max_x = std::max(a.x, std::max(b.x, c.x));
    const int min_y = std::min(a.y, std::min(b.y, c.y));
    const int max_y = std::max(a.y, std::max(b.y, c.y));
    const int x_begin = std::max(0, pixel_floor(min_x));
    const int y_begin = std::max(0, pixel_floor(min_y));
    const int x_end = std::min(static_cast<int>(width) - 1, pixel_floor(max_x));
    const int y_end = std::min(static_cast<int>(height) - 1, pixel_floor(max_y));
    const int32_t triangle_depth = sat32((static_cast<int64_t>(a.z) + b.z + c.z) / 3);
    for (int y = y_begin; y <= y_end; ++y) {
        const int32_t centre_y = static_cast<int32_t>((static_cast<int64_t>(y) << 16) + 32768);
        for (int x = x_begin; x <= x_end; ++x) {
            const int32_t centre_x = static_cast<int32_t>((static_cast<int64_t>(x) << 16) + 32768);
            const int64_t ab = edge(a.x, a.y, b.x, b.y, centre_x, centre_y);
            const int64_t bc = edge(b.x, b.y, c.x, c.y, centre_x, centre_y);
            const int64_t ca = edge(c.x, c.y, a.x, a.y, centre_x, centre_y);
            const bool inside =
                area > 0 ? (ab >= 0 && bc >= 0 && ca >= 0) : (ab <= 0 && bc <= 0 && ca <= 0);
            if (!inside)
                continue;
            const std::size_t index =
                static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
            if (triangle_depth < depth[index])
                continue;
            depth[index] = triangle_depth;
            const std::size_t pixel = index * 4;
            pixels[pixel] = colour[0];
            pixels[pixel + 1] = colour[1];
            pixels[pixel + 2] = colour[2];
            pixels[pixel + 3] = colour[3];
        }
    }
}

/// The colour of one piece, or grey when the node is not a piece.
///
/// @param piece piece index, or -1
/// @param[out] colour red, green, blue, alpha
void piece_colour(int32_t piece, uint8_t colour[4]) noexcept {
    static constexpr uint8_t palette[][4] = {
        {200, 32, 32, 255},
        {32, 200, 48, 255},
        {32, 48, 200, 255},
        {200, 200, 32, 255},
        {200, 32, 200, 255},
        {32, 200, 200, 255},
        {200, 120, 32, 255},
        {120, 32, 200, 255},
    };
    if (piece < 0) {
        colour[0] = 160;
        colour[1] = 160;
        colour[2] = 160;
        colour[3] = 255;
        return;
    }
    const uint8_t* chosen = palette[static_cast<std::size_t>(piece) % 8];
    colour[0] = chosen[0];
    colour[1] = chosen[1];
    colour[2] = chosen[2];
    colour[3] = chosen[3];
}

/// Reports whether a node's mesh is shown.
///
/// A bound node uses its own piece. An unbound node uses the nearest bound
/// ancestor. A node with none is shown.
///
/// @param document the model
/// @param node_piece piece index per node, -1 when unbound
/// @param poses one pose per piece
/// @param index the node
/// @return true when the mesh is drawn
bool node_shown(
    const Document& document,
    const std::vector<int32_t>& node_piece,
    std::span<const PiecePose> poses,
    uint32_t index
) noexcept {
    uint32_t at = index;
    for (std::size_t guard = 0; guard < document.nodes.size() && at != no_parent; ++guard) {
        if (at >= document.nodes.size())
            return true;
        const int32_t piece = node_piece[at];
        if (piece >= 0 && static_cast<std::size_t>(piece) < poses.size())
            return poses[static_cast<std::size_t>(piece)].shown;
        at = document.nodes[at].parent;
    }
    return true;
}

/// Draws one node's mesh, then its children. Children are visited either way.
///
/// @param document the model
/// @param node_piece piece index per node, -1 when unbound
/// @param poses one pose per piece
/// @param index the node
/// @param placed the node's placement in image space
/// @param width image width
/// @param height image height
/// @param[in,out] pixels the image
/// @param[in,out] depth the depth of each pixel
void draw_node(
    const Document& document,
    const std::vector<int32_t>& node_piece,
    std::span<const PiecePose> poses,
    uint32_t index,
    const Placed& placed,
    uint32_t width,
    uint32_t height,
    std::vector<uint8_t>& pixels,
    std::vector<int32_t>& depth
) {
    if (index >= document.nodes.size())
        return;
    const Node& node = document.nodes[index];
    if (node_shown(document, node_piece, poses, index) && node.mesh >= 0 &&
        static_cast<std::size_t>(node.mesh) < document.meshes.size()) {
        uint8_t colour[4];
        piece_colour(node_piece[index], colour);
        const auto& mesh = document.meshes[static_cast<std::size_t>(node.mesh)];
        for (const auto& primitive : mesh.primitives) {
            const std::size_t vertices = primitive.positions.size() / 3;
            const bool indexed = !primitive.indices.empty();
            const std::size_t triangles = (indexed ? primitive.indices.size() : vertices) / 3;
            for (std::size_t triangle = 0; triangle < triangles; ++triangle) {
                uint32_t corner[3];
                bool fits = true;
                for (int vertex = 0; vertex < 3; ++vertex) {
                    const std::size_t slot = triangle * 3 + static_cast<std::size_t>(vertex);
                    const uint32_t index_value =
                        indexed ? primitive.indices[slot] : static_cast<uint32_t>(slot);
                    if (static_cast<std::size_t>(index_value) >= vertices) {
                        fits = false;
                        break;
                    }
                    corner[vertex] = index_value;
                }
                if (!fits)
                    continue;
                const int32_t* pa =
                    primitive.positions.data() + static_cast<std::size_t>(corner[0]) * 3;
                const int32_t* pb =
                    primitive.positions.data() + static_cast<std::size_t>(corner[1]) * 3;
                const int32_t* pc =
                    primitive.positions.data() + static_cast<std::size_t>(corner[2]) * 3;
                paint_triangle(
                    project(placed, pa, width, height),
                    project(placed, pb, width, height),
                    project(placed, pc, width, height),
                    colour,
                    pixels,
                    depth,
                    width,
                    height
                );
            }
        }
    }
    for (uint32_t child : node.children) {
        if (child >= document.nodes.size())
            continue;
        const int32_t piece = node_piece[child];
        const PiecePose* pose = piece >= 0 && static_cast<std::size_t>(piece) < poses.size()
                                    ? &poses[static_cast<std::size_t>(piece)]
                                    : nullptr;
        const Placed child_placed = compose(placed, local_placement(document.nodes[child], pose));
        draw_node(document, node_piece, poses, child, child_placed, width, height, pixels, depth);
    }
}

/// Returns the most common visible face of an object, by texture name and
/// then by colour; the first of equals. Null when the object has none.
///
/// @param object the shipped piece
/// @return the face, or null
const oa::formats::objects3d::Primitive* common_face(const oa::formats::objects3d::Object& object) {
    std::map<std::pair<std::string, int32_t>, std::size_t> counts;
    const oa::formats::objects3d::Primitive* best = nullptr;
    std::size_t best_count = 0;
    for (const auto& face : object.primitives) {
        if (!face.source_visible() || face.vertex_indices.size() < 3)
            continue;
        const int32_t colour = face.texture_name.empty() ? face.color_index : 0;
        const std::size_t count = ++counts[{face.texture_name, colour}];
        if (count > best_count) {
            best = &face;
            best_count = count;
        }
    }
    return best;
}

/// What a drawn model may still hold, and which limit stopped it.
struct DrawnRoom {
    std::size_t points{max_drawn_model_points};
    std::size_t triangles{max_drawn_model_triangles};
    /// The refusal when a limit stopped the model; empty otherwise.
    std::string refusal{};
};

/// Adds one node's mesh, and the meshes of its unbound descendants, to a
/// drawn piece.
///
/// @param document the replacement
/// @param node_piece the piece each node is bound to, or -1
/// @param node the node
/// @param placed the node's placement in the piece's space
/// @param pattern the face each triangle copies
/// @param[in,out] piece the drawn piece
/// @param[in,out] faces what each face of the piece is covered with in the
///     file, an entry added for each triangle; null keeps none
/// @param[in,out] room what the whole model may still hold
/// @return false when the piece passes max_drawn_piece_points or the model
///         its room; `room.refusal` says which
bool add_node_mesh(
    const Document& document,
    std::span<const int32_t> node_piece,
    uint32_t node,
    const Placed& placed,
    const oa::formats::objects3d::Primitive& pattern,
    oa::formats::objects3d::Object& piece,
    std::vector<DrawnFace>* faces,
    DrawnRoom& room
) {
    const Node& source = document.nodes[node];
    if (source.mesh >= 0 && static_cast<std::size_t>(source.mesh) < document.meshes.size()) {
        for (const auto& primitive :
             document.meshes[static_cast<std::size_t>(source.mesh)].primitives) {
            const std::size_t points = primitive.positions.size() / 3;
            if (points > max_drawn_piece_points - piece.vertices.size()) {
                room.refusal = "the piece " + piece.name + " has more than " +
                               std::to_string(max_drawn_piece_points) + " points";
                return false;
            }
            if (points > room.points) {
                room.refusal =
                    "the model has more than " + std::to_string(max_drawn_model_points) + " points";
                return false;
            }
            room.points -= points;
            const auto first = static_cast<uint32_t>(piece.vertices.size());
            for (std::size_t point = 0; point < points; ++point) {
                const int32_t position[3] = {
                    primitive.positions[point * 3],
                    primitive.positions[point * 3 + 1],
                    primitive.positions[point * 3 + 2]
                };
                int32_t mapped[3];
                map_vector(placed.linear, position, mapped);
                piece.vertices.push_back(
                    {sat_add(mapped[0], placed.translation[0]),
                     sat_add(mapped[1], placed.translation[1]),
                     sat_add(mapped[2], placed.translation[2])}
                );
            }
            const std::size_t corners =
                primitive.indices.empty() ? points : primitive.indices.size();
            for (std::size_t corner = 0; corner + 2 < corners; corner += 3) {
                std::array<uint32_t, 3> at{};
                bool inside = true;
                for (std::size_t k = 0; k < 3; ++k) {
                    at[k] = primitive.indices.empty() ? static_cast<uint32_t>(corner + k)
                                                      : primitive.indices[corner + k];
                    inside = inside && at[k] < points;
                }
                if (!inside)
                    continue;
                if (room.triangles == 0) {
                    room.refusal = "the model has more than " +
                                   std::to_string(max_drawn_model_triangles) + " triangles";
                    return false;
                }
                --room.triangles;
                oa::formats::objects3d::Primitive face;
                face.color_index = pattern.color_index;
                face.texture_name = pattern.texture_name;
                face.word_after_texture_name = pattern.word_after_texture_name;
                face.word_before_is_colored = pattern.word_before_is_colored;
                face.is_colored = pattern.is_colored;
                for (const uint32_t index : at)
                    face.vertex_indices.push_back(static_cast<uint16_t>(first + index));
                // A textured face is drawn with four corners: the last repeats the third.
                if (!pattern.texture_name.empty())
                    face.vertex_indices.push_back(face.vertex_indices.back());
                piece.primitives.push_back(std::move(face));
                if (faces != nullptr) {
                    DrawnFace covered;
                    covered.material = primitive.material;
                    for (std::size_t k = 0; k < 3; ++k)
                        if (std::size_t{at[k]} * 2 + 1 < primitive.coordinates.size())
                            covered.corners[k] = {
                                primitive.coordinates[std::size_t{at[k]} * 2],
                                primitive.coordinates[std::size_t{at[k]} * 2 + 1]
                            };
                    faces->push_back(covered);
                }
            }
        }
    }
    for (const uint32_t child : source.children) {
        if (child >= document.nodes.size() || node_piece[child] >= 0)
            continue;
        const Placed child_placed =
            compose(placed, local_placement(document.nodes[child], nullptr));
        if (!add_node_mesh(document, node_piece, child, child_placed, pattern, piece, faces, room))
            return false;
    }
    return true;
}

} // namespace

DrawnModel drawn_model(
    const oa::formats::objects3d::Model& shipped,
    const Document& document,
    std::span<const std::string> kept_pieces
) {
    DrawnModel result;
    // Which pieces stay the game's own: every piece of a kept name.
    std::vector<uint8_t> kept(shipped.objects.size(), 0);
    for (const std::string& name : kept_pieces) {
        bool held = false;
        for (std::size_t piece = 0; piece < shipped.objects.size(); ++piece)
            if (same_piece_name(shipped.objects[piece].name, name)) {
                kept[piece] = 1;
                held = true;
            }
        if (!held) {
            result.message = std::string(kept_prefix) + name + kept_suffix;
            return result;
        }
    }
    std::vector<std::string_view> names;
    names.reserve(shipped.objects.size());
    for (const auto& object : shipped.objects)
        names.emplace_back(object.name);
    const BindResult bound = oa::present::model_binding::bind(names, document);
    if (!bound.accepted) {
        result.message = bound.message;
        return result;
    }
    std::vector<int32_t> node_piece(document.nodes.size(), -1);
    for (std::size_t piece = 0; piece < shipped.objects.size(); ++piece) {
        const uint32_t node = bound.model.piece_node(piece);
        if (node < node_piece.size())
            node_piece[node] = static_cast<int32_t>(piece);
    }
    const oa::formats::objects3d::Primitive* model_face = nullptr;
    {
        std::size_t most = 0;
        for (const auto& object : shipped.objects) {
            const auto* face = common_face(object);
            if (face == nullptr)
                continue;
            std::size_t count = 0;
            for (const auto& other : object.primitives)
                if (other.texture_name == face->texture_name &&
                    (!face->texture_name.empty() || other.color_index == face->color_index))
                    ++count;
            if (count > most) {
                most = count;
                model_face = face;
            }
        }
    }
    oa::formats::objects3d::Primitive plain;
    plain.is_colored = 1;
    auto drawn = std::make_shared<oa::formats::objects3d::Model>();
    drawn->objects.reserve(shipped.objects.size());
    DrawnRoom room;
    const bool covered = !document.materials.empty();
    if (covered)
        result.faces.resize(shipped.objects.size());
    for (std::size_t piece = 0; piece < shipped.objects.size(); ++piece) {
        const auto& object = shipped.objects[piece];
        // A kept piece is the game's own, whole: its points, its faces and
        // its selection face. Its node gives the picture nothing.
        if (kept[piece] != 0) {
            drawn->objects.push_back(object);
            continue;
        }
        oa::formats::objects3d::Object out;
        out.version_signature = object.version_signature;
        out.selection_primitive = -1;
        out.offset_from_parent = object.offset_from_parent;
        out.name = object.name;
        out.parent = object.parent;
        out.first_child = object.first_child;
        out.next_sibling = object.next_sibling;
        const auto* face = common_face(object);
        const auto& pattern = face != nullptr ? *face : model_face != nullptr ? *model_face : plain;
        const uint32_t node = bound.model.piece_node(piece);
        // Only the node's rest scale and rotation place its mesh: the piece's
        // origin is the shipped piece's.
        Placed placed = local_placement(document.nodes[node], nullptr);
        placed.translation[0] = placed.translation[1] = placed.translation[2] = 0;
        std::vector<DrawnFace>* const faces = covered ? &result.faces[piece] : nullptr;
        if (!add_node_mesh(document, node_piece, node, placed, pattern, out, faces, room)) {
            result.message = std::move(room.refusal);
            result.faces.clear();
            return result;
        }
        drawn->objects.push_back(std::move(out));
    }
    result.model = std::move(drawn);
    return result;
}

Drawn BoundModel::draw(std::span<const PiecePose> poses, uint32_t width, uint32_t height) const {
    if (!bound_ || poses.size() != names_.size() || width == 0 || height == 0 ||
        width > max_frame_edge || height > max_frame_edge)
        return {};
    Drawn drawn;
    drawn.posed = true;
    drawn.frame.width = width;
    drawn.frame.height = height;
    const std::size_t pixels = static_cast<std::size_t>(width) * height;
    drawn.frame.pixels.assign(pixels * 4, 0);
    for (std::size_t index = 0; index < pixels; ++index)
        drawn.frame.pixels[index * 4 + 3] = 255;
    std::vector<int32_t> depth(pixels, std::numeric_limits<int32_t>::min());
    for (uint32_t root : document_.scene_roots) {
        if (root >= document_.nodes.size())
            continue;
        const int32_t piece = root < node_piece_.size() ? node_piece_[root] : -1;
        const PiecePose* pose = piece >= 0 ? &poses[static_cast<std::size_t>(piece)] : nullptr;
        draw_node(
            document_,
            node_piece_,
            poses,
            root,
            local_placement(document_.nodes[root], pose),
            width,
            height,
            drawn.frame.pixels,
            depth
        );
    }
    return drawn;
}

BindResult
bind(std::span<const std::string_view> piece_names, const oa::formats::gltf::Document& document) {
    BoundModel model;
    bool too_long = false;
    std::vector<std::string_view> missing;
    std::vector<uint8_t> used(document.nodes.size(), 0);
    model.piece_node_.assign(piece_names.size(), no_parent);
    model.node_piece_.assign(document.nodes.size(), -1);
    model.names_.reserve(piece_names.size());
    for (std::size_t piece = 0; piece < piece_names.size(); ++piece) {
        const std::string_view name = piece_names[piece];
        model.names_.emplace_back(name);
        if (name.size() > oa::formats::gltf::max_name_bytes) {
            too_long = true;
            continue;
        }
        bool found = false;
        if (!name.empty()) {
            for (std::size_t node = 0; node < document.nodes.size(); ++node) {
                if (used[node] != 0)
                    continue;
                if (!same_piece_name(document.nodes[node].name, name))
                    continue;
                used[node] = 1;
                model.piece_node_[piece] = static_cast<uint32_t>(node);
                model.node_piece_[node] = static_cast<int32_t>(piece);
                found = true;
                break;
            }
        }
        if (!found)
            missing.push_back(name);
    }
    BindResult result;
    if (too_long) {
        result.message = name_too_long;
        return result;
    }
    if (!missing.empty()) {
        result.message = missing_prefix;
        for (std::size_t index = 0; index < missing.size(); ++index) {
            if (index != 0)
                result.message += ", ";
            result.message.append(missing[index]);
        }
        return result;
    }
    model.document_ = document;
    model.bound_ = true;
    result.accepted = true;
    result.model = std::move(model);
    return result;
}

std::span<const uint8_t> model_for(
    Query query, std::span<const uint8_t> shipped, std::span<const uint8_t> replacement
) noexcept {
    if (query == Query::draw && !replacement.empty())
        return replacement;
    return shipped;
}

} // namespace oa::present::model_binding
