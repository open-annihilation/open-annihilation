// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A glTF 2.0 binary model (the single-file form). Positions, and picture
// coordinates when they are asked for, are signed 16.16 fixed point: 65536 is
// one unit of the file. The reader takes a byte span and does not open files.
// A field that does not fit in the span, or a count over a named limit, is
// refused before it is used.
#pragma once

#include "oa/base/bytes.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace oa::formats::gltf {

/// One unit of a glTF position, translation, rotation or scale, in 16.16 fixed point.
inline constexpr int32_t unit = 65536;

/// A node that has no parent, and a missing parent index.
inline constexpr uint32_t no_parent = 0xffffffffu;

/// A primitive that names no material, or whose material was not read.
inline constexpr uint32_t no_material = 0xffffffffu;

/// Longest node or material name the reader accepts, in bytes.
inline constexpr std::size_t max_name_bytes = 256;

/// Most nodes, meshes, primitives, accessors and buffer views a file may hold.
inline constexpr std::size_t max_nodes = 4096;
inline constexpr std::size_t max_meshes = 4096;
inline constexpr std::size_t max_primitives = 8192;
inline constexpr std::size_t max_accessors = 8192;
inline constexpr std::size_t max_buffer_views = 8192;

/// Most materials a file may hold when its materials are read.
inline constexpr std::size_t max_materials = 256;

/// Most children one node may name.
inline constexpr std::size_t max_children = 256;

/// Most vertices one primitive may hold, and most vertices a file may hold.
inline constexpr std::size_t max_vertices = 65536;
inline constexpr std::size_t max_vertices_total = 262144;

/// Most index values a file may hold. A triangle uses three.
inline constexpr std::size_t max_indices_total = 786432;

/// Most elements any accessor may name, used before a size is multiplied.
inline constexpr uint64_t max_accessor_count = 1u << 20;

/// Largest JSON chunk the reader parses, in bytes.
inline constexpr std::size_t max_json_bytes = 4u * 1024u * 1024u;

/// Most JSON values one chunk may hold.
///
/// Objects, arrays, numbers, strings and literals count. Object names do
/// not. A tree of this many values peaks near 40 MB, which is the most
/// memory one file can make the reader use.
inline constexpr std::size_t max_json_values = 262144;

/// glTF component types, the values a file stores.
inline constexpr uint32_t component_byte = 5120;
inline constexpr uint32_t component_unsigned_byte = 5121;
inline constexpr uint32_t component_short = 5122;
inline constexpr uint32_t component_unsigned_short = 5123;
inline constexpr uint32_t component_unsigned_int = 5125;
inline constexpr uint32_t component_float = 5126;

/// How many numbers one element holds.
enum class ElementKind : uint8_t {
    scalar, ///< 1
    vec2,   ///< 2
    vec3,   ///< 3
    vec4,   ///< 4
    mat2,   ///< 4
    mat3,   ///< 9
    mat4,   ///< 16
};

/// One node of the model.
///
/// `translation`, `rotation` and `scale` are 16.16. `rotation` is a
/// quaternion in x, y, z, w order; the default is no turn. When `matrix_set`
/// is set, `matrix` is the node's column-major transform and the three
/// separate fields are not used. `mesh` is -1 when the node has no mesh.
struct Node {
    std::string name{};
    std::vector<uint32_t> children{};
    uint32_t parent{no_parent};
    int32_t translation[3]{};
    int32_t rotation[4]{0, 0, 0, unit};
    int32_t scale[3]{unit, unit, unit};
    bool matrix_set{};
    int32_t matrix[16]{};
    int32_t mesh{-1};
};

/// One material: the name the file gives it, and whether its picture's clear
/// texels are cut out.
struct Material {
    std::string name{}; ///< the name as written; empty when the file gives none
    bool cut_out{};     ///< true for `alphaMode` `MASK`
};

/// One triangle list.
///
/// `positions` holds x, y, z triples in 16.16. An empty `indices` list means
/// the vertices are already in triangle order, three per triangle.
/// `coordinates` and `material` are read only under Detail::surfaces.
struct Primitive {
    std::vector<int32_t> positions{};
    std::vector<uint32_t> indices{};
    /// One u, v pair in 16.16 for each position, 0 to `unit` across the
    /// picture and down it; empty when the file gives none.
    std::vector<int32_t> coordinates{};
    /// The index in Document::materials, or no_material.
    uint32_t material{no_material};
};

/// The triangle lists of one mesh.
struct Mesh {
    std::vector<Primitive> primitives{};
};

/// A model read from a glTF 2.0 binary file.
///
/// `scene_roots` are the nodes the file shows, in its order. Every other
/// node is reached from those through `children`.
struct Document {
    std::vector<Node> nodes{};
    std::vector<Mesh> meshes{};
    std::vector<uint32_t> scene_roots{};
    /// The file's materials, in its order; empty under Detail::shape.
    std::vector<Material> materials{};
};

/// How much of a file is read.
enum class Detail : uint8_t {
    shape,    ///< nodes and triangle positions; what a file says of its surfaces is not looked at
    surfaces, ///< the shape, and each triangle list's material and picture coordinates
};

/// Reads a glTF 2.0 binary file from a byte span.
///
/// The span is the whole file. The length word must equal the span's size.
/// Every chunk length is checked against the bytes that remain, and every
/// accessor the file names is checked against its buffer before a vertex is
/// copied. The binary chunk is the only buffer; a buffer named by a URI is
/// refused. Triangle lists are copied. Any other primitive mode, a sparse
/// accessor, a required extension, or a node that is its own ancestor is
/// refused. Node positions that are not finite, or that do not fit in 16.16,
/// are refused. A JSON number is rounded to the nearest step, ties to even,
/// however many digits it was written with.
///
/// A node that names a skin, and a primitive that names morph targets, are
/// refused. Animations, cameras, textures and images are ignored, and an image
/// URI is never followed. Under Detail::shape materials and picture
/// coordinates are ignored too, whatever they hold.
///
/// Detail::surfaces also reads each material's name and `alphaMode`, `OPAQUE`
/// or `MASK`, each primitive's material, and its `TEXCOORD_0`. Refused are a
/// file with more than max_materials materials, a `BLEND` or unknown
/// `alphaMode`, a material index that names nothing, and coordinates that are
/// not finite, do not fit in 16.16, are not one pair for each position, or are
/// not pairs of floats or of normalised unsigned 8 or 16 bit numbers. A
/// primitive may still have no material or no coordinates: whether it needs
/// them is the caller's rule. A colour for each vertex (`COLOR_0`), an alpha
/// cut-off, a sampler and `doubleSided` are not read.
///
/// The JSON chunk is refused when it is longer than max_json_bytes or holds
/// more than max_json_values values, and that check runs before the text is
/// parsed.
///
/// The file's JSON text is parsed as one value. A node may name a mesh, a
/// translation, a rotation, a scale, or a matrix, and the matrix excludes
/// the other three. Only the scene's nodes are listed as roots; with no
/// scene, the roots are the nodes that no node names as a child.
///
/// @param bytes the whole file
/// @param detail whether materials and picture coordinates are read
/// @return the nodes, meshes and scene roots, or the first error and its
///         byte offset: a short file, a wrong marker or version, a count
///         over a limit, an index that names nothing, a cycle, or a field
///         the reader does not accept
[[nodiscard]] base::bytes::Decoded<Document>
load_binary(std::span<const uint8_t> bytes, Detail detail = Detail::shape);

} // namespace oa::formats::gltf
