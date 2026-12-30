// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bounds and values of the glTF binary reader.

#include "oa/formats/gltf.hpp"

#include "oa/test/check.hpp"
#include "oa/test/glb.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using oa::base::bytes::DecodeCode;
using oa::formats::gltf::Detail;
using oa::formats::gltf::load_binary;
using oa::formats::gltf::max_json_values;
using oa::formats::gltf::no_material;
using oa::formats::gltf::no_parent;
using oa::formats::gltf::unit;
using oa::test::append_f32;
using oa::test::append_u32;
using oa::test::glb;
using oa::test::painted_triangle_glb;
using oa::test::PaintedTriangle;

uint32_t fourcc(char a, char b, char c, char d) {
    return static_cast<uint32_t>(static_cast<uint8_t>(a)) |
           (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 8U) |
           (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 16U) |
           (static_cast<uint32_t>(static_cast<uint8_t>(d)) << 24U);
}

void set_u32(std::vector<uint8_t>& out, std::size_t offset, uint32_t value) {
    out[offset] = static_cast<uint8_t>(value);
    out[offset + 1] = static_cast<uint8_t>(value >> 8U);
    out[offset + 2] = static_cast<uint8_t>(value >> 16U);
    out[offset + 3] = static_cast<uint8_t>(value >> 24U);
}

void expect_code(const std::vector<uint8_t>& bytes, DecodeCode code) {
    const auto decoded = load_binary(bytes);
    OA_CHECK(!decoded.ok());
    OA_CHECK(decoded.error.code == code);
}

void expect_message(const std::vector<uint8_t>& bytes, DecodeCode code, std::string_view message) {
    const auto decoded = load_binary(bytes);
    OA_CHECK(!decoded.ok());
    if (decoded.ok())
        return;
    OA_CHECK(decoded.error.code == code);
    OA_CHECK(decoded.error.message != nullptr);
    OA_CHECK(std::string_view(decoded.error.message) == message);
}

void rejects_a_short_or_wrong_container() {
    expect_code({}, DecodeCode::truncated);
    expect_code(std::vector<uint8_t>(8, 0), DecodeCode::truncated);

    auto bad_magic = glb(R"({"asset":{"version":"2.0"}})");
    set_u32(bad_magic, 0, fourcc('x', 'x', 'x', 'x'));
    expect_code(bad_magic, DecodeCode::bad_signature);

    auto bad_version = glb(R"({"asset":{"version":"2.0"}})");
    set_u32(bad_version, 4, 1);
    expect_code(bad_version, DecodeCode::unsupported_version);

    auto too_long = glb(R"({"asset":{"version":"2.0"}})");
    set_u32(too_long, 8, static_cast<uint32_t>(too_long.size()) + 4U);
    expect_code(too_long, DecodeCode::truncated);

    auto too_short = glb(R"({"asset":{"version":"2.0"}})");
    set_u32(too_short, 8, 12);
    expect_code(too_short, DecodeCode::malformed);

    std::vector<uint8_t> odd_chunk;
    append_u32(odd_chunk, fourcc('g', 'l', 'T', 'F'));
    append_u32(odd_chunk, 2);
    append_u32(odd_chunk, 21);
    append_u32(odd_chunk, 1);
    append_u32(odd_chunk, fourcc('J', 'S', 'O', 'N'));
    odd_chunk.push_back('{');
    expect_code(odd_chunk, DecodeCode::malformed);

    std::vector<uint8_t> past_end;
    append_u32(past_end, fourcc('g', 'l', 'T', 'F'));
    append_u32(past_end, 2);
    append_u32(past_end, 24);
    append_u32(past_end, 8);
    append_u32(past_end, fourcc('J', 'S', 'O', 'N'));
    past_end.insert(past_end.end(), 4, ' ');
    expect_code(past_end, DecodeCode::truncated);

    std::vector<uint8_t> bin_first;
    append_u32(bin_first, fourcc('g', 'l', 'T', 'F'));
    append_u32(bin_first, 2);
    append_u32(bin_first, 28);
    append_u32(bin_first, 4);
    append_u32(bin_first, fourcc('B', 'I', 'N', '\0'));
    bin_first.insert(bin_first.end(), 4, 0);
    append_u32(bin_first, 4);
    append_u32(bin_first, fourcc('J', 'S', 'O', 'N'));
    bin_first.insert(bin_first.end(), 4, ' ');
    set_u32(bin_first, 8, static_cast<uint32_t>(bin_first.size()));
    expect_code(bin_first, DecodeCode::malformed);

    expect_code(glb("{"), DecodeCode::malformed);
    expect_code(glb(R"({"asset":{"version":"1.0"}})"), DecodeCode::unsupported_version);
    expect_code(glb("[]"), DecodeCode::malformed);
}

void rejects_fields_that_do_not_fit() {
    expect_code(
        glb(R"({"asset":{"version":"2.0","minVersion":"2.1"}})"), DecodeCode::unsupported_version
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"extensionsRequired":["other"]})"),
        DecodeCode::unsupported_version
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"buffers":[{"uri":"mesh.bin","byteLength":0}]})"),
        DecodeCode::malformed
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"accessors":[{"sparse":{"count":1}}]})"),
        DecodeCode::malformed
    );

    std::string nodes = R"({"asset":{"version":"2.0"},"nodes":[)";
    for (int index = 0; index < 4097; ++index) {
        if (index != 0)
            nodes += ',';
        nodes += "{}";
    }
    nodes += "]}";
    expect_code(glb(nodes), DecodeCode::limit_exceeded);

    expect_code(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{"name":")" + std::string(257, 'n') + "\"}]}"),
        DecodeCode::limit_exceeded
    );
    expect_code(
        glb(
            R"({"asset":{"version":"2.0"},"nodes":[{"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1],"translation":[0,0,0]}]})"
        ),
        DecodeCode::malformed
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{"children":[0]}]})"), DecodeCode::cycle
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{"children":[1]},{"children":[0]}]})"),
        DecodeCode::cycle
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{"children":[2]},{"children":[2]},{}]})"),
        DecodeCode::malformed
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{"children":[3]}]})"), DecodeCode::out_of_range
    );
    expect_code(
        glb(
            R"({"asset":{"version":"2.0"},"nodes":[{},{"children":[0]}],"scenes":[{"nodes":[0]}],"scene":0})"
        ),
        DecodeCode::malformed
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{}],"scenes":[{"nodes":[0,0]}],"scene":0})"),
        DecodeCode::malformed
    );

    std::vector<uint8_t> padded(36, 0);
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":32}],"bufferViews":[{"buffer":0,"byteLength":36}]})",
            padded),
        DecodeCode::out_of_range
    );

    std::vector<uint8_t> huge(786444, 0);
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":786444}],"bufferViews":[{"buffer":0,"byteLength":786444}],"accessors":[{"bufferView":0,"componentType":5126,"count":65537,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]})",
            huge),
        DecodeCode::limit_exceeded
    );

    std::vector<uint8_t> bad_index;
    append_f32(bad_index, 0);
    append_f32(bad_index, 0);
    append_f32(bad_index, 0);
    append_f32(bad_index, 1);
    append_f32(bad_index, 0);
    append_f32(bad_index, 0);
    append_f32(bad_index, 0);
    append_f32(bad_index, 1);
    append_f32(bad_index, 0);
    bad_index.push_back(0);
    bad_index.push_back(1);
    bad_index.push_back(5);
    while (bad_index.size() % 4U != 0U)
        bad_index.push_back(0);
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":40}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":3}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5121,"count":3,"type":"SCALAR"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}]})",
            bad_index),
        DecodeCode::out_of_range
    );

    std::vector<uint8_t> infinite;
    append_u32(infinite, 0x7f800000U);
    for (int index = 0; index < 8; ++index)
        append_f32(infinite, 0);
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"mode":4}]}]})",
            infinite),
        DecodeCode::out_of_range
    );
    expect_code(
        glb(R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"mode":1}]}]})",
            std::vector<uint8_t>(36, 0)),
        DecodeCode::malformed
    );

    auto two_bins = glb(R"({"asset":{"version":"2.0"}})", std::vector<uint8_t>(4, 0));
    append_u32(two_bins, 4);
    append_u32(two_bins, fourcc('B', 'I', 'N', '\0'));
    two_bins.insert(two_bins.end(), 4, 0);
    set_u32(two_bins, 8, static_cast<uint32_t>(two_bins.size()));
    expect_code(two_bins, DecodeCode::malformed);
}

void reads_positions_and_the_scene() {
    std::vector<uint8_t> bin;
    append_f32(bin, 1.0F);
    append_f32(bin, 0.5F);
    append_f32(bin, -0.25F);
    append_f32(bin, 0.375F);
    append_f32(bin, 0.125F);
    append_f32(bin, 0.25F);
    append_f32(bin, 0.0F);
    append_f32(bin, 0.0F);
    append_f32(bin, 0.0F);
    const auto bytes = glb(
        R"({"asset":{"version":"2.0","minVersion":"2.0"},"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"name":"base","mesh":0,"translation":[0.5,0.25,-0.125],"children":[1]},{"name":"turret"}],"scenes":[{"nodes":[0]}],"scene":0})",
        bin
    );
    auto with_extra = bytes;
    append_u32(with_extra, 4);
    append_u32(with_extra, fourcc('X', 'X', 'X', 'X'));
    with_extra.insert(with_extra.end(), 4, 0);
    set_u32(with_extra, 8, static_cast<uint32_t>(with_extra.size()));

    const auto decoded = load_binary(with_extra);
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    const auto& document = *decoded.value;
    OA_CHECK(document.nodes.size() == 2);
    OA_CHECK(document.meshes.size() == 1);
    OA_CHECK(document.scene_roots.size() == 1);
    OA_CHECK(document.scene_roots[0] == 0);
    OA_CHECK(document.nodes[0].parent == no_parent);
    OA_CHECK(document.nodes[1].parent == 0);
    OA_CHECK(document.nodes[0].children.size() == 1);
    OA_CHECK(document.nodes[0].children[0] == 1);
    OA_CHECK(document.nodes[0].translation[0] == 32768);
    OA_CHECK(document.nodes[0].translation[1] == 16384);
    OA_CHECK(document.nodes[0].translation[2] == -8192);
    OA_CHECK(document.nodes[0].rotation[0] == 0);
    OA_CHECK(document.nodes[0].rotation[1] == 0);
    OA_CHECK(document.nodes[0].rotation[2] == 0);
    OA_CHECK(document.nodes[0].rotation[3] == unit);
    OA_CHECK(document.nodes[0].scale[0] == unit);
    OA_CHECK(document.meshes[0].primitives.size() == 1);
    const auto& positions = document.meshes[0].primitives[0].positions;
    OA_CHECK(positions.size() == 9);
    OA_CHECK(positions[0] == 65536);
    OA_CHECK(positions[1] == 32768);
    OA_CHECK(positions[2] == -16384);
    OA_CHECK(positions[3] == 24576);
    OA_CHECK(positions[4] == 8192);
    OA_CHECK(positions[5] == 16384);
    OA_CHECK(positions[6] == 0);
    OA_CHECK(positions[7] == 0);
    OA_CHECK(positions[8] == 0);
    OA_CHECK(document.meshes[0].primitives[0].indices.empty());
}

void reads_coordinates_as_exporters_write_them() {
    const auto exported = glb(
        R"({"asset":{"version":"2.0"},"nodes":[{"translation":[0.30000001192092896,1.2000000476837158,-0.10000000149011612],"rotation":[0,0.7071067690849304,0,0.7071068286895752]}]})"
    );
    const auto decoded = load_binary(exported);
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    const auto& node = decoded.value->nodes.at(0);
    OA_CHECK(node.translation[0] == 19661);
    OA_CHECK(node.translation[1] == 78643);
    OA_CHECK(node.translation[2] == -6554);
    OA_CHECK(node.rotation[0] == 0);
    OA_CHECK(node.rotation[1] == 46341);
    OA_CHECK(node.rotation[2] == 0);
    OA_CHECK(node.rotation[3] == 46341);

    const auto wide = glb(
        R"({"asset":{"version":"2.0"},"nodes":[{"translation":[0.123456789012345678901234567890,1e-7,32767.99999]}]})"
    );
    const auto wide_decoded = load_binary(wide);
    OA_CHECK(wide_decoded.ok());
    if (!wide_decoded.ok())
        return;
    const auto& wide_node = wide_decoded.value->nodes.at(0);
    OA_CHECK(wide_node.translation[0] == 8091);
    OA_CHECK(wide_node.translation[1] == 0);
    OA_CHECK(wide_node.translation[2] == 2147483647);

    // 1.5/65536 is an exact tie and 1 is odd, so it rounds to 2. 0.5/65536
    // ties on 0, which is even, and stays 0.
    const auto ties = glb(
        R"({"asset":{"version":"2.0"},"nodes":[{"translation":[0.00002288818359375,0.00000762939453125,0]}]})"
    );
    const auto tie_decoded = load_binary(ties);
    OA_CHECK(tie_decoded.ok());
    if (!tie_decoded.ok())
        return;
    const auto& tie_node = tie_decoded.value->nodes.at(0);
    OA_CHECK(tie_node.translation[0] == 2);
    OA_CHECK(tie_node.translation[1] == 0);
    OA_CHECK(tie_node.translation[2] == 0);

    expect_message(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{"translation":[32768,0,0]}]})"),
        DecodeCode::out_of_range,
        "a coordinate does not fit"
    );
}

void rejects_a_json_chunk_past_the_memory_bound() {
    constexpr std::size_t chunk_bytes = 8388580;
    const std::string head = R"({"asset":{"version":"2.0"},"x":[)";
    const std::string tail = "]}";
    std::string json;
    json.reserve(chunk_bytes + 8);
    json += head;
    json += '0';
    while (json.size() + tail.size() < chunk_bytes)
        json += ",0";
    json += tail;
    OA_CHECK(json.size() >= chunk_bytes);
    expect_message(glb(json), DecodeCode::limit_exceeded, "the JSON chunk is over the limit");

    std::string dense = head;
    dense.reserve(head.size() + max_json_values * 2 + tail.size());
    dense += '0';
    for (std::size_t index = 1; index < max_json_values; ++index)
        dense += ",0";
    dense += tail;
    expect_message(glb(dense), DecodeCode::limit_exceeded, "the JSON chunk has too many values");
}

void refuses_a_skin_and_morph_targets() {
    const auto pictured = glb(
        R"({"asset":{"version":"2.0"},"images":[{"uri":"secret.png"}],"textures":[{"source":0}],"materials":[{"name":"paint"}],"cameras":[{"type":"perspective"}],"animations":[{"name":"walk"}],"nodes":[{"name":"base"}]})"
    );
    const auto decoded = load_binary(pictured);
    OA_CHECK(decoded.ok());
    if (decoded.ok()) {
        OA_CHECK(decoded.value->nodes.size() == 1);
        OA_CHECK(decoded.value->nodes[0].name == "base");
    }
    expect_message(
        glb(R"({"asset":{"version":"2.0"},"nodes":[{"name":"base","skin":0}]})"),
        DecodeCode::malformed,
        "a node names a skin"
    );
    expect_message(
        glb(
            R"({"asset":{"version":"2.0"},"meshes":[{"primitives":[{"attributes":{"POSITION":0},"targets":[{}]}]}]})"
        ),
        DecodeCode::malformed,
        "a primitive names morph targets"
    );
}

/// A file is refused when its surfaces are read, and reads as before when
/// only its shape is.
void refused_surface(const PaintedTriangle& parts, DecodeCode code, std::string_view message) {
    const std::vector<uint8_t> file = painted_triangle_glb(parts);
    const auto surfaces = load_binary(file, Detail::surfaces);
    OA_CHECK(!surfaces.ok());
    if (!surfaces.ok()) {
        OA_CHECK(surfaces.error.code == code);
        OA_CHECK(std::string_view(surfaces.error.message) == message);
    }
    const auto shape = load_binary(file);
    OA_CHECK(shape.ok());
    if (shape.ok()) {
        OA_CHECK(shape.value->materials.empty());
        OA_CHECK(shape.value->meshes[0].primitives[0].positions.size() == 9);
        OA_CHECK(shape.value->meshes[0].primitives[0].coordinates.empty());
        OA_CHECK(shape.value->meshes[0].primitives[0].material == no_material);
    }
}

/// The coordinates of a file's one triangle, or none when it is refused.
std::vector<int32_t> coordinates_of(const PaintedTriangle& parts) {
    const auto decoded = load_binary(painted_triangle_glb(parts), Detail::surfaces);
    OA_CHECK(decoded.ok());
    return decoded.ok() ? decoded.value->meshes[0].primitives[0].coordinates
                        : std::vector<int32_t>{};
}

void reads_materials_and_picture_coordinates() {
    PaintedTriangle parts;
    parts.materials =
        R"([{"name":"Plain","alphaMode":"OPAQUE"},{"name":"Leaf","alphaMode":"MASK","alphaCutoff":0.9,"doubleSided":true},{}])";
    parts.primitive = R"(,"material":1)";
    const auto decoded = load_binary(painted_triangle_glb(parts), Detail::surfaces);
    OA_CHECK(decoded.ok());
    if (decoded.ok()) {
        const auto& materials = decoded.value->materials;
        OA_CHECK(materials.size() == 3);
        OA_CHECK(materials[0].name == "Plain" && !materials[0].cut_out);
        OA_CHECK(materials[1].name == "Leaf" && materials[1].cut_out);
        OA_CHECK(materials[2].name.empty() && !materials[2].cut_out);
        OA_CHECK(decoded.value->meshes[0].primitives[0].material == 1);
    }
    OA_CHECK(coordinates_of({}) == (std::vector<int32_t>{0, 0, 65536, 0, 16384, 32768}));

    // Outside the picture, either side, is kept for the draw to hold at the edge.
    parts = {};
    for (const float value : {-1.5F, 2.0F, 0.0F, 0.0F, 0.0F, 0.0F})
        append_f32(parts.coordinates, value);
    OA_CHECK(coordinates_of(parts) == (std::vector<int32_t>{-98304, 131072, 0, 0, 0, 0}));

    // 1/255 of 65536 is 257.004 and 128/255 is 32896.502.
    parts = {};
    parts.accessor = R"("componentType":5121,"normalized":true,"count":3,"type":"VEC2")";
    parts.coordinates = {0, 255, 1, 128, 254, 51};
    OA_CHECK(coordinates_of(parts) == (std::vector<int32_t>{0, 65536, 257, 32897, 65279, 13107}));

    // 65535 is the whole edge and 32768/65535 of it is 32768.5000076. The
    // view's stride steps over two bytes between the pairs.
    parts.accessor = R"("componentType":5123,"normalized":true,"count":3,"type":"VEC2")";
    parts.stride = R"(,"byteStride":6)";
    parts.coordinates = {0xff, 0xff, 0, 0, 9, 9, 0, 0x80, 1, 0, 9, 9, 0, 1, 0xff, 0x7f};
    OA_CHECK(coordinates_of(parts) == (std::vector<int32_t>{65536, 0, 32769, 1, 256, 32767}));

    // Neither is required of a file: the caller decides what it needs.
    parts = {};
    parts.materials = "[]";
    parts.primitive.clear();
    parts.attributes = R"("POSITION":0)";
    const auto bare = load_binary(painted_triangle_glb(parts), Detail::surfaces);
    OA_CHECK(bare.ok());
    if (bare.ok()) {
        OA_CHECK(bare.value->meshes[0].primitives[0].coordinates.empty());
        OA_CHECK(bare.value->meshes[0].primitives[0].material == no_material);
    }
}

void refuses_hostile_materials() {
    const auto with_materials = [](std::string materials) {
        PaintedTriangle parts;
        parts.materials = std::move(materials);
        return parts;
    };
    refused_surface(with_materials("{}"), DecodeCode::malformed, "materials is not an array");
    refused_surface(with_materials("[7]"), DecodeCode::malformed, "a material is not an object");
    refused_surface(
        with_materials(R"([{"name":7}])"), DecodeCode::malformed, "a material name is not text"
    );
    refused_surface(
        with_materials(R"([{"name":")" + std::string(257, 'm') + "\"}]"),
        DecodeCode::limit_exceeded,
        "a material name is too long"
    );
    constexpr std::string_view bad_mode = "a material's alphaMode is not OPAQUE or MASK";
    for (const char* mode : {R"("BLEND")", R"("mask")", "1", "null"})
        refused_surface(
            with_materials(std::string(R"([{"name":"body","alphaMode":)") + mode + "}]"),
            DecodeCode::malformed,
            bad_mode
        );
    std::string many = "[{}";
    for (int index = 1; index < 257; ++index)
        many += ",{}";
    refused_surface(
        with_materials(many + "]"), DecodeCode::limit_exceeded, "a file has too many materials"
    );

    PaintedTriangle parts;
    parts.primitive = R"(,"material":1)";
    refused_surface(parts, DecodeCode::out_of_range, "a primitive names a missing material");
    parts.primitive = R"(,"material":4294967295)";
    refused_surface(parts, DecodeCode::out_of_range, "a primitive names a missing material");
    for (const char* index : {"-1", "0.5", R"("body")"}) {
        parts.primitive = std::string(R"(,"material":)") + index;
        refused_surface(parts, DecodeCode::malformed, "a field is not a whole number");
    }
}

void refuses_hostile_picture_coordinates() {
    PaintedTriangle parts;
    parts.attributes = R"("POSITION":0,"TEXCOORD_0":2)";
    refused_surface(parts, DecodeCode::out_of_range, "a primitive names a missing accessor");
    parts.attributes = R"("POSITION":0,"TEXCOORD_0":"uv")";
    refused_surface(parts, DecodeCode::malformed, "a field is not a whole number");

    constexpr std::string_view wrong_type =
        "a picture coordinate is not a pair of floats or of normalised whole numbers";
    parts = {};
    for (const char* accessor : {
             R"("componentType":5126,"count":2,"type":"VEC3")",
             R"("componentType":5126,"count":3,"type":"SCALAR")",
             R"("componentType":5125,"normalized":true,"count":3,"type":"VEC2")",
             R"("componentType":5122,"normalized":true,"count":3,"type":"VEC2")",
             R"("componentType":5121,"count":3,"type":"VEC2")",
             R"("componentType":5123,"normalized":false,"count":3,"type":"VEC2")",
             R"("componentType":5123,"normalized":1,"count":3,"type":"VEC2")",
         }) {
        parts.accessor = accessor;
        refused_surface(parts, DecodeCode::malformed, wrong_type);
    }
    parts = {};
    parts.view.clear();
    refused_surface(parts, DecodeCode::malformed, "a picture coordinate has no buffer view");
    parts = {};
    parts.accessor = R"("componentType":5126,"count":2,"type":"VEC2")";
    refused_surface(
        parts, DecodeCode::malformed, "the picture coordinates do not match the positions"
    );
    parts.accessor = R"("componentType":5126,"count":0,"type":"VEC2")";
    refused_surface(
        parts, DecodeCode::malformed, "the picture coordinates do not match the positions"
    );
    // Not a number, both infinities, and a number past 16.16.
    for (const uint32_t bits : {0x7fc00000U, 0x7f800000U, 0xff800000U, 0x47000000U}) {
        parts = {};
        for (int index = 0; index < 5; ++index)
            append_f32(parts.coordinates, 0.0F);
        append_u32(parts.coordinates, bits);
        refused_surface(
            parts, DecodeCode::out_of_range, "a picture coordinate is not a finite number that fits"
        );
    }

    // An accessor past its view, or out of step with its type, is refused
    // whatever is read, as every accessor is.
    parts = {};
    parts.accessor = R"("componentType":5126,"count":4,"type":"VEC2")";
    expect_message(
        painted_triangle_glb(parts),
        DecodeCode::out_of_range,
        "an accessor runs past its buffer view"
    );
    parts.accessor = R"("componentType":5126,"byteOffset":2,"count":2,"type":"VEC2")";
    expect_message(
        painted_triangle_glb(parts), DecodeCode::malformed, "an accessor is not aligned"
    );
}

/// Every cut and every damaged byte of a good file is read or refused, and
/// never read past its end.
void survives_a_damaged_file() {
    const std::vector<uint8_t> good = painted_triangle_glb();
    OA_CHECK(load_binary(good, Detail::surfaces).ok());
    for (std::size_t length = 0; length < good.size(); ++length) {
        const std::vector<uint8_t> cut(
            good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length)
        );
        OA_CHECK(!load_binary(cut, Detail::surfaces).ok());
    }
    for (std::size_t at = 0; at < good.size(); ++at) {
        for (const int value : {0x00, 0x2d, 0x39, 0x5d, 0x7f, 0xff}) {
            std::vector<uint8_t> damaged = good;
            damaged[at] = static_cast<uint8_t>(value);
            const auto decoded = load_binary(damaged, Detail::surfaces);
            if (!decoded.ok())
                OA_CHECK(decoded.error.message != nullptr);
            else
                for (const auto& mesh : decoded.value->meshes)
                    for (const auto& primitive : mesh.primitives)
                        OA_CHECK(
                            primitive.coordinates.empty() ||
                            primitive.coordinates.size() / 2 == primitive.positions.size() / 3
                        );
        }
    }
}

} // namespace

int main() {
    rejects_a_short_or_wrong_container();
    rejects_fields_that_do_not_fit();
    reads_positions_and_the_scene();
    reads_coordinates_as_exporters_write_them();
    rejects_a_json_chunk_past_the_memory_bound();
    refuses_a_skin_and_morph_targets();
    reads_materials_and_picture_coordinates();
    refuses_hostile_materials();
    refuses_hostile_picture_coordinates();
    survives_a_damaged_file();
    return oa::test::check_exit_status();
}
