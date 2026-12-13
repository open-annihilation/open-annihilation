// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bounds and values of the glTF binary reader.

#include "oa/formats/gltf.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::base::bytes::DecodeCode;
using oa::formats::gltf::load_binary;
using oa::formats::gltf::max_json_values;
using oa::formats::gltf::no_parent;
using oa::formats::gltf::unit;

void append_u32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>(value));
    out.push_back(static_cast<uint8_t>(value >> 8U));
    out.push_back(static_cast<uint8_t>(value >> 16U));
    out.push_back(static_cast<uint8_t>(value >> 24U));
}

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

std::vector<uint8_t> glb(std::string json, std::vector<uint8_t> bin = {}) {
    while (json.size() % 4U != 0U)
        json.push_back(' ');
    while (!bin.empty() && bin.size() % 4U != 0U)
        bin.push_back(0);
    uint32_t total = 12U + 8U + static_cast<uint32_t>(json.size());
    if (!bin.empty())
        total += 8U + static_cast<uint32_t>(bin.size());
    std::vector<uint8_t> out;
    append_u32(out, fourcc('g', 'l', 'T', 'F'));
    append_u32(out, 2);
    append_u32(out, total);
    append_u32(out, static_cast<uint32_t>(json.size()));
    append_u32(out, fourcc('J', 'S', 'O', 'N'));
    out.insert(out.end(), json.begin(), json.end());
    if (!bin.empty()) {
        append_u32(out, static_cast<uint32_t>(bin.size()));
        append_u32(out, fourcc('B', 'I', 'N', '\0'));
        out.insert(out.end(), bin.begin(), bin.end());
    }
    return out;
}

void append_f32(std::vector<uint8_t>& out, float value) {
    append_u32(out, std::bit_cast<uint32_t>(value));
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

} // namespace

int main() {
    rejects_a_short_or_wrong_container();
    rejects_fields_that_do_not_fit();
    reads_positions_and_the_scene();
    reads_coordinates_as_exporters_write_them();
    rejects_a_json_chunk_past_the_memory_bound();
    refuses_a_skin_and_morph_targets();
    return oa::test::check_exit_status();
}
