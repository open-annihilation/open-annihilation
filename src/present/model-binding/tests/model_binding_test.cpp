// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit script poses a replacement model. Three stored frames, the missing
// piece names, the shipped bytes the match keeps using, and a drawn model
// refused for holding more than its file could. A match's replacements give
// a pack's model its own coordinates and pictures: in the picture's colours,
// or in the shades of each team's colour the game names, darkest first. A
// piece a pack keeps stays the game's own, whole, and a kept piece the game's
// model has not got refuses that model alone.

#include "oa/present/model_binding.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/model_pipeline/mesh_raster.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"
#include "oa/test/glb.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace binding = oa::present::model_binding;
namespace vm = oa::sim::script_vm;

namespace {

struct HeldWords {
    std::vector<uint32_t> code;
    std::vector<uint32_t> entry_points;
};

vm::Program owning_program(std::vector<uint32_t> code, std::size_t pieces) {
    const auto held = std::make_shared<HeldWords>();
    held->code = std::move(code);
    held->entry_points = {0};
    vm::Program program;
    program.code = held->code;
    program.entry_points = held->entry_points;
    program.static_count = 0;
    program.piece_count = pieces;
    program.owner = held;
    return program;
}

struct PieceHost final : vm::Host {
    int32_t position[3][3]{};
    uint32_t angle[3][3]{};
    uint32_t visible[3]{};

    int32_t piece_position(uint32_t piece, uint32_t axis) const override {
        return piece < 3 && axis < 3 ? position[piece][axis] : 0;
    }

    int32_t piece_angle(uint32_t piece, uint32_t axis) const override {
        return piece < 3 && axis < 3 ? static_cast<int32_t>(angle[piece][axis]) : 0;
    }

    uint32_t piece_visible(uint32_t piece) const override { return piece < 3 ? visible[piece] : 0; }

    uint32_t piece_cached(uint32_t) const override { return 0; }

    uint32_t piece_shaded(uint32_t) const override { return 0; }

    void set_piece_position(uint32_t piece, uint32_t axis, int32_t value) override {
        if (piece < 3 && axis < 3)
            position[piece][axis] = value;
    }

    void set_piece_angle(uint32_t piece, uint32_t axis, uint32_t value) override {
        if (piece < 3 && axis < 3)
            angle[piece][axis] = value & 0xffffU;
    }

    void set_piece_visible(uint32_t piece, uint32_t shown) override {
        if (piece < 3)
            visible[piece] = shown;
    }

    void set_piece_cached(uint32_t, uint32_t) override {}

    void set_piece_shaded(uint32_t, uint32_t) override {}

    void emit_sfx(uint32_t, int32_t) override {}

    void explode(uint32_t, int32_t) override {}

    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override { return 0; }

    void set_unit_value(int32_t, int32_t) override {}

    void attach_unit(int32_t, int32_t, int32_t) override {}

    void drop_unit(int32_t) override {}

    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override {}

    void dont_shadow(uint32_t) override {}

    uint32_t is_carrying_unit(uint32_t) override { return 0; }

    uint32_t carrier_unit_id() override { return 0; }

    uint32_t random_bounded(uint32_t) override { return 0; }
};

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

void append_f32(std::vector<uint8_t>& out, float value) {
    append_u32(out, std::bit_cast<uint32_t>(value));
}

std::vector<uint8_t> glb(std::string json, std::vector<uint8_t> bin) {
    while (json.size() % 4U != 0U)
        json.push_back(' ');
    while (bin.size() % 4U != 0U)
        bin.push_back(0);
    const uint32_t total =
        20U + static_cast<uint32_t>(json.size()) + 8U + static_cast<uint32_t>(bin.size());
    std::vector<uint8_t> out;
    append_u32(out, fourcc('g', 'l', 'T', 'F'));
    append_u32(out, 2);
    append_u32(out, total);
    append_u32(out, static_cast<uint32_t>(json.size()));
    append_u32(out, fourcc('J', 'S', 'O', 'N'));
    out.insert(out.end(), json.begin(), json.end());
    append_u32(out, static_cast<uint32_t>(bin.size()));
    append_u32(out, fourcc('B', 'I', 'N', '\0'));
    out.insert(out.end(), bin.begin(), bin.end());
    return out;
}

void append_vertex(std::vector<uint8_t>& bin, float x, float y, float z) {
    append_f32(bin, x);
    append_f32(bin, y);
    append_f32(bin, z);
}

std::vector<uint8_t> unit_model() {
    std::vector<uint8_t> bin;
    append_vertex(bin, -0.5F, -0.25F, 0);
    append_vertex(bin, 0.5F, -0.25F, 0);
    append_vertex(bin, 0, 0.25F, 0);
    append_vertex(bin, -0.25F, 0, 0);
    append_vertex(bin, 0.25F, 0, 0);
    append_vertex(bin, 0, 0.5F, 0);
    append_vertex(bin, 0, -0.125F, 0);
    append_vertex(bin, 0.5F, -0.125F, 0);
    append_vertex(bin, 0.5F, 0.125F, 0);
    append_vertex(bin, -0.125F, -0.125F, 0);
    append_vertex(bin, 0.125F, -0.125F, 0);
    append_vertex(bin, 0, 0.125F, 0);
    return glb(
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"name":"base","mesh":0,"children":[1]},{"name":"turret","mesh":1,"translation":[0,0.25,0],"children":[2]},{"name":"barrel","mesh":2,"translation":[0.25,0.125,0],"children":[3]},{"name":"rivet","mesh":3,"translation":[0,-0.5,0]}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]},{"primitives":[{"attributes":{"POSITION":1}}]},{"primitives":[{"attributes":{"POSITION":2}}]},{"primitives":[{"attributes":{"POSITION":3}}]}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":2,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":3,"componentType":5126,"count":3,"type":"VEC3"}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36},{"buffer":0,"byteOffset":72,"byteLength":36},{"buffer":0,"byteOffset":108,"byteLength":36}],"buffers":[{"byteLength":144}]})",
        bin
    );
}

std::vector<uint8_t> shifted_triangle(bool as_matrix) {
    std::vector<uint8_t> bin;
    append_vertex(bin, -0.25F, -0.25F, 0);
    append_vertex(bin, 0.25F, -0.25F, 0);
    append_vertex(bin, 0, 0.25F, 0);
    const char* node = as_matrix ? R"("matrix":[1,0,0,0,0,1,0,0,0,0,1,0,0.5,0,0,1])"
                                 : R"("translation":[0.5,0,0])";
    std::string json =
        std::string(
            R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"name":"base","mesh":0,)"
        ) +
        node + "}]}";
    return glb(json, bin);
}

std::vector<uint8_t> turned_triangle(bool flip) {
    std::vector<uint8_t> bin;
    append_vertex(bin, 0.5F, -0.25F, 0);
    append_vertex(bin, 1.0F, -0.25F, 0);
    append_vertex(bin, 0.75F, 0.25F, 0);
    const char* rotation = flip ? R"("rotation":[0,1,0,0])" : R"("translation":[0,0,0])";
    std::string json =
        std::string(
            R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"name":"base","mesh":0,)"
        ) +
        rotation + "}]}";
    return glb(json, bin);
}

uint64_t fnv(std::span<const uint8_t> bytes) {
    uint64_t hash = 14695981039346656037ULL;
    for (uint8_t byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

enum class Channel { red, green, blue, grey };

struct Blob {
    int count{};
    int64_t row_sum{};
    int64_t column_sum{};
    int min_column{100000};
    int max_column{-1};
    int min_row{100000};
    int max_row{-1};
};

bool channel_is(uint8_t red, uint8_t green, uint8_t blue, Channel channel) {
    if (channel == Channel::grey)
        return red == green && green == blue && red != 0;
    const uint8_t value[] = {red, green, blue};
    const int index = static_cast<int>(channel);
    return value[index] > value[(index + 1) % 3] && value[index] > value[(index + 2) % 3];
}

Blob measure(const binding::Frame& frame, Channel channel) {
    Blob blob;
    for (uint32_t row = 0; row < frame.height; ++row) {
        for (uint32_t column = 0; column < frame.width; ++column) {
            const std::size_t pixel = (static_cast<std::size_t>(row) * frame.width + column) * 4;
            if (!channel_is(
                    frame.pixels[pixel], frame.pixels[pixel + 1], frame.pixels[pixel + 2], channel
                ))
                continue;
            ++blob.count;
            blob.row_sum += row;
            blob.column_sum += column;
            if (static_cast<int>(column) < blob.min_column)
                blob.min_column = static_cast<int>(column);
            if (static_cast<int>(column) > blob.max_column)
                blob.max_column = static_cast<int>(column);
            if (static_cast<int>(row) < blob.min_row)
                blob.min_row = static_cast<int>(row);
            if (static_cast<int>(row) > blob.max_row)
                blob.max_row = static_cast<int>(row);
        }
    }
    return blob;
}

int span_of(int min_value, int max_value) {
    if (max_value < min_value)
        return 0;
    return max_value - min_value + 1;
}

binding::PiecePose pose_from(const PieceHost& host, int piece) {
    binding::PiecePose pose;
    pose.move_x = host.position[piece][0];
    pose.move_y = host.position[piece][1];
    pose.move_z = host.position[piece][2];
    pose.turn_x = static_cast<uint16_t>(host.angle[piece][0]);
    pose.turn_y = static_cast<uint16_t>(host.angle[piece][1]);
    pose.turn_z = static_cast<uint16_t>(host.angle[piece][2]);
    pose.shown = host.visible[piece] != 0;
    return pose;
}

void refuses_missing_pieces() {
    const auto decoded = oa::formats::gltf::load_binary(unit_model());
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    const std::string_view names[] = {"muzzle", "sight"};
    const binding::BindResult result = binding::bind(names, *decoded.value);
    OA_CHECK(!result.accepted);
    OA_CHECK(!result.model.bound());
    OA_CHECK(result.message == "the replacement is missing pieces: muzzle, sight");

    const std::string long_name(257, 'a');
    const std::string_view too_long[] = {long_name};
    const binding::BindResult over = binding::bind(too_long, *decoded.value);
    OA_CHECK(!over.accepted);
    OA_CHECK(over.message == "a piece name is too long");

    const std::string_view empty[] = {""};
    const binding::BindResult blank = binding::bind(empty, *decoded.value);
    OA_CHECK(!blank.accepted);
}

void same_shift_from_a_matrix_and_a_quaternion() {
    const auto translated = oa::formats::gltf::load_binary(shifted_triangle(false));
    const auto matrix = oa::formats::gltf::load_binary(shifted_triangle(true));
    OA_CHECK(translated.ok());
    OA_CHECK(matrix.ok());
    if (!translated.ok() || !matrix.ok())
        return;
    const std::string_view names[] = {"base"};
    const binding::BindResult left = binding::bind(names, *translated.value);
    const binding::BindResult right = binding::bind(names, *matrix.value);
    OA_CHECK(left.accepted);
    OA_CHECK(right.accepted);
    const binding::PiecePose pose;
    const binding::Drawn a = left.model.draw(std::span<const binding::PiecePose>(&pose, 1), 64, 64);
    const binding::Drawn b =
        right.model.draw(std::span<const binding::PiecePose>(&pose, 1), 64, 64);
    OA_CHECK(a.posed);
    OA_CHECK(b.posed);
    const Blob red_a = measure(a.frame, Channel::red);
    const Blob red_b = measure(b.frame, Channel::red);
    OA_CHECK(red_a.count > 0);
    OA_CHECK(red_a.count == red_b.count);
    OA_CHECK(red_a.column_sum == red_b.column_sum);
    OA_CHECK(red_a.row_sum == red_b.row_sum);

    const auto plain = oa::formats::gltf::load_binary(turned_triangle(false));
    const auto flipped = oa::formats::gltf::load_binary(turned_triangle(true));
    OA_CHECK(plain.ok());
    OA_CHECK(flipped.ok());
    if (!plain.ok() || !flipped.ok())
        return;
    const binding::BindResult open = binding::bind(names, *plain.value);
    const binding::BindResult shut = binding::bind(names, *flipped.value);
    const binding::Drawn before =
        open.model.draw(std::span<const binding::PiecePose>(&pose, 1), 64, 64);
    const binding::Drawn after =
        shut.model.draw(std::span<const binding::PiecePose>(&pose, 1), 64, 64);
    const Blob open_red = measure(before.frame, Channel::red);
    const Blob shut_red = measure(after.frame, Channel::red);
    OA_CHECK(open_red.count > 0);
    OA_CHECK(shut_red.count > 0);
    OA_CHECK(open_red.column_sum > static_cast<int64_t>(open_red.count) * 32);
    OA_CHECK(shut_red.column_sum < static_cast<int64_t>(shut_red.count) * 32);
}

void plays_a_script_against_three_frames() {
    const auto decoded = oa::formats::gltf::load_binary(unit_model());
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    const auto& document = *decoded.value;
    OA_CHECK(document.nodes.size() == 4);
    OA_CHECK(document.nodes[1].translation[1] == 16384);
    OA_CHECK(document.nodes[2].translation[0] == 16384);
    OA_CHECK(document.nodes[2].translation[1] == 8192);
    OA_CHECK(document.meshes[0].primitives[0].positions[0] == -32768);
    OA_CHECK(document.meshes[0].primitives[0].positions[1] == -16384);
    OA_CHECK(document.meshes[0].primitives[0].positions[2] == 0);
    OA_CHECK(document.nodes[0].parent == oa::formats::gltf::no_parent);
    OA_CHECK(document.nodes[1].parent == 0);
    OA_CHECK(document.nodes[2].parent == 1);
    OA_CHECK(document.scene_roots.size() == 1);
    OA_CHECK(document.scene_roots[0] == 0);

    const std::string_view names[] = {"BASE", "turret", "barrel"};
    const binding::BindResult bound = binding::bind(names, document);
    OA_CHECK(bound.accepted);
    OA_CHECK(bound.message.empty());
    OA_CHECK(bound.model.piece_count() == 3);
    OA_CHECK(bound.model.piece_node(0) == 0);
    OA_CHECK(bound.model.piece_node(1) == 1);
    OA_CHECK(bound.model.piece_node(2) == 2);
    OA_CHECK(bound.model.piece_name(0) == "BASE");

    const std::vector<uint32_t> code = {
        vm::opcode::show,
        0,
        vm::opcode::show,
        1,
        vm::opcode::show,
        2,
        vm::opcode::push_constant,
        1,
        vm::opcode::sleep,
        vm::opcode::push_constant,
        16384,
        vm::opcode::move_now,
        1,
        1,
        vm::opcode::push_constant,
        16384,
        vm::opcode::turn_now,
        2,
        2,
        vm::opcode::push_constant,
        1,
        vm::opcode::sleep,
        vm::opcode::hide,
        2,
        vm::opcode::return_,
    };
    PieceHost host;
    vm::Vm machine(owning_program(code, 3), host, 1000);
    OA_CHECK(machine.start(0).ok());
    OA_CHECK(machine.tick(0).ok());
    OA_CHECK(host.visible[0] != 0);
    OA_CHECK(host.visible[1] != 0);
    OA_CHECK(host.visible[2] != 0);
    OA_CHECK(host.position[1][1] == 0);
    OA_CHECK(host.angle[2][2] == 0);

    binding::PiecePose poses[3];
    auto capture = [&]() {
        for (int piece = 0; piece < 3; ++piece)
            poses[piece] = pose_from(host, piece);
        return bound.model.draw(poses, 64, 64);
    };
    const binding::Drawn moment0 = capture();
    OA_CHECK(machine.tick(1).ok());
    OA_CHECK(host.position[1][1] == 16384);
    OA_CHECK(host.angle[2][2] == 16384);
    OA_CHECK(host.visible[2] != 0);
    const binding::Drawn moment1 = capture();
    OA_CHECK(machine.tick(1).ok());
    OA_CHECK(host.visible[2] == 0);
    const binding::Drawn moment2 = capture();
    OA_CHECK(moment0.posed && moment1.posed && moment2.posed);

    const binding::Drawn mismatch =
        bound.model.draw(std::span<const binding::PiecePose>(poses, 2), 64, 64);
    OA_CHECK(!mismatch.posed);
    OA_CHECK(mismatch.frame.pixels.empty());
    const binding::Drawn huge = bound.model.draw(poses, 0, 64);
    OA_CHECK(!huge.posed);

    const Blob red0 = measure(moment0.frame, Channel::red);
    const Blob green0 = measure(moment0.frame, Channel::green);
    const Blob blue0 = measure(moment0.frame, Channel::blue);
    const Blob grey0 = measure(moment0.frame, Channel::grey);
    const Blob green1 = measure(moment1.frame, Channel::green);
    const Blob blue1 = measure(moment1.frame, Channel::blue);
    const Blob red2 = measure(moment2.frame, Channel::red);
    const Blob green2 = measure(moment2.frame, Channel::green);
    const Blob blue2 = measure(moment2.frame, Channel::blue);
    const Blob grey2 = measure(moment2.frame, Channel::grey);
    const int blue0_width = span_of(blue0.min_column, blue0.max_column);
    const int blue0_height = span_of(blue0.min_row, blue0.max_row);
    const int blue1_width = span_of(blue1.min_column, blue1.max_column);
    const int blue1_height = span_of(blue1.min_row, blue1.max_row);

    const uint64_t hashes[3] = {
        fnv(moment0.frame.pixels), fnv(moment1.frame.pixels), fnv(moment2.frame.pixels)
    };
    constexpr uint64_t stored[3] = {
        6258239224804791381ULL, 17677685017966450741ULL, 11718518152812104357ULL
    };
    const bool behaviour = red0.count > 0 && green0.count > 0 && blue0.count > 0 &&
                           grey0.count > 0 && hashes[0] != hashes[1] && green1.count > 0 &&
                           green1.row_sum * green0.count < green0.row_sum * green1.count &&
                           blue0_width > blue0_height && blue1_height > blue1_width &&
                           blue2.count == 0 && red2.count > 0 && green2.count > 0 &&
                           grey2.count == 0 && hashes[1] != hashes[2];
    if (!behaviour || hashes[0] != stored[0] || hashes[1] != stored[1] || hashes[2] != stored[2]) {
        std::fprintf(
            stderr,
            "frames %llu %llu %llu blue0 %d x %d blue1 %d x %d green rows %lld/%d %lld/%d\n",
            static_cast<unsigned long long>(hashes[0]),
            static_cast<unsigned long long>(hashes[1]),
            static_cast<unsigned long long>(hashes[2]),
            blue0_width,
            blue0_height,
            blue1_width,
            blue1_height,
            static_cast<long long>(green0.row_sum),
            green0.count,
            static_cast<long long>(green1.row_sum),
            green1.count
        );
    }
    OA_CHECK(behaviour);
    OA_CHECK(hashes[0] == stored[0]);
    OA_CHECK(hashes[1] == stored[1]);
    OA_CHECK(hashes[2] == stored[2]);
}

void keeps_the_shipped_bytes_for_the_match() {
    const uint8_t shipped[] = {1, 2, 3, 4, 5};
    const uint8_t replacement[] = {9, 8, 7};
    const uint8_t copy[] = {1, 2, 3, 4, 5};
    const std::span<const uint8_t> shipped_span(shipped);
    const std::span<const uint8_t> replacement_span(replacement);
    const auto simulation =
        binding::model_for(binding::Query::simulation, shipped_span, replacement_span);
    const auto hit = binding::model_for(binding::Query::hit_test, shipped_span, replacement_span);
    const auto selection =
        binding::model_for(binding::Query::selection, shipped_span, replacement_span);
    const auto drawn = binding::model_for(binding::Query::draw, shipped_span, replacement_span);
    const auto drawn_empty = binding::model_for(binding::Query::draw, shipped_span, {});
    OA_CHECK(simulation.data() == shipped);
    OA_CHECK(hit.data() == shipped);
    OA_CHECK(selection.data() == shipped);
    OA_CHECK(simulation.size() == sizeof shipped);
    OA_CHECK(drawn.data() == replacement);
    OA_CHECK(drawn_empty.data() == shipped);
    OA_CHECK(fnv(simulation) == fnv(shipped_span));
    OA_CHECK(fnv(hit) == fnv(shipped_span));
    OA_CHECK(fnv(selection) == fnv(shipped_span));
    for (std::size_t index = 0; index < sizeof shipped; ++index)
        OA_CHECK(shipped[index] == copy[index]);

    oa::formats::gltf::Document hostile;
    oa::formats::gltf::Node node;
    node.name = "base";
    node.mesh = 0;
    node.matrix_set = true;
    for (int32_t& value : node.matrix)
        value = std::numeric_limits<int32_t>::max();
    node.matrix[3] = 0;
    node.matrix[7] = 0;
    node.matrix[11] = 0;
    node.matrix[15] = oa::formats::gltf::unit;
    hostile.nodes.push_back(node);
    hostile.scene_roots.push_back(0);
    oa::formats::gltf::Primitive primitive;
    primitive.positions = {
        std::numeric_limits<int32_t>::max(),
        std::numeric_limits<int32_t>::min(),
        0,
        std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::max(),
        0,
        0,
        0,
        std::numeric_limits<int32_t>::max()
    };
    hostile.meshes.push_back({});
    hostile.meshes[0].primitives.push_back(std::move(primitive));
    const std::string_view names[] = {"base"};
    const binding::BindResult bound = binding::bind(names, hostile);
    OA_CHECK(bound.accepted);
    const binding::PiecePose pose;
    const binding::Drawn frame =
        bound.model.draw(std::span<const binding::PiecePose>(&pose, 1), 8, 8);
    OA_CHECK(frame.posed);
    OA_CHECK(frame.frame.pixels.size() == 8U * 8U * 4U);
    for (std::size_t index = 0; index < sizeof shipped; ++index)
        OA_CHECK(shipped[index] == copy[index]);
}

/// A file whose one small mesh many nodes name: 1,106 nodes of 256
/// triangles each, more triangles in all than one file may hold.
std::vector<uint8_t> repeated_mesh() {
    std::vector<uint8_t> bin;
    append_vertex(bin, 0, 0, 0);
    append_vertex(bin, 1, 0, 0);
    append_vertex(bin, 0, 1, 0);
    for (int corner = 0; corner < 256 * 3; ++corner) {
        bin.push_back(static_cast<uint8_t>(corner % 3));
        bin.push_back(0);
    }
    std::string nodes = R"({"name":"base","mesh":0,"children":[1,2,3,4,5]})";
    std::string groups;
    uint32_t next = 6;
    for (int group = 0; group < 5; ++group) {
        std::string children;
        for (int child = 0; child < 220; ++child)
            children += (child == 0 ? "" : ",") + std::to_string(next + child);
        nodes += R"(,{"mesh":0,"children":[)" + children + "]}";
        for (int child = 0; child < 220; ++child)
            groups += R"(,{"mesh":0})";
        next += 220;
    }
    nodes += groups;
    const std::string json =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"buffers":[{"byteLength":1572}],"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":1536}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5123,"count":768,"type":"SCALAR"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],"nodes":[)" +
        nodes + "]}";
    return glb(json, bin);
}

void refuses_a_drawn_model_larger_than_its_file() {
    const auto decoded = oa::formats::gltf::load_binary(repeated_mesh());
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    oa::formats::objects3d::Model shipped;
    shipped.objects.emplace_back();
    shipped.objects[0].name = "base";
    oa::formats::objects3d::Primitive face;
    face.is_colored = 1;
    face.vertex_indices = {0, 1, 2};
    shipped.objects[0].primitives.push_back(face);
    const binding::DrawnModel drawn = binding::drawn_model(shipped, *decoded.value, {});
    OA_CHECK(drawn.model == nullptr);
    OA_CHECK(drawn.message == "the model has more than 262144 triangles");
}

namespace materials = oa::present::materials;
namespace scene = oa::present::scene;

/// The game's own model of one piece, `base`, with one coloured face.
oa::formats::objects3d::Model one_piece() {
    oa::formats::objects3d::Model shipped;
    shipped.objects.emplace_back();
    shipped.objects[0].name = "base";
    oa::formats::objects3d::Primitive face;
    face.is_colored = 1;
    face.vertex_indices = {0, 1, 2};
    shipped.objects[0].primitives.push_back(face);
    return shipped;
}

/// A game's rules for the cases: a grey palette whose index is its level,
/// and each team's shades in each of two colour sets.
struct Rules {
    std::array<uint8_t, 1024> palette{};
    std::array<std::array<std::vector<uint8_t>, 10>, 2> ramps{};
    oa::present::GameRenderProfile profile{};

    Rules() {
        for (std::size_t index = 0; index < 256; ++index)
            for (std::size_t channel = 0; channel < 3; ++channel)
                palette[index * 4 + channel] = static_cast<uint8_t>(index);
        // Teams 0 to 8 have three shades; team 9 has none.
        for (std::size_t set = 0; set < ramps.size(); ++set)
            for (std::size_t team = 0; team + 1 < ramps[set].size(); ++team)
                ramps[set][team] = {
                    static_cast<uint8_t>(10 + team + 100 * set),
                    static_cast<uint8_t>(40 + team + 100 * set),
                    static_cast<uint8_t>(70 + team + 100 * set)
                };
        profile.context = this;
        profile.colours = [](void* context, oa::present::PictureUse, uint8_t) {
            oa::present::ColourTables colours;
            colours.palette = static_cast<const Rules*>(context)->palette;
            return colours;
        };
        profile.team_ramp = [](void* context, uint8_t set, uint8_t team) {
            const auto& ramps = static_cast<const Rules*>(context)->ramps;
            return set < ramps.size() && team < ramps[set].size()
                       ? std::span<const uint8_t>(ramps[set][team])
                       : std::span<const uint8_t>{};
        };
        profile.model.texture_key = 0;
        profile.model.image_key = 255;
    }

    Rules(const Rules&) = delete;
    Rules& operator=(const Rules&) = delete;
};

/// Black, white, the grey of level 128 and a clear white, a row of two over
/// another.
const std::vector<uint8_t> four_texels{
    0, 0, 0, 255, 255, 255, 255, 255, 128, 128, 128, 255, 255, 255, 255, 0
};

/// Installs a pack's one model, `objects3d/thing.3do`, and its picture.
///
/// @param[in,out] lookup the lookup
/// @param file the model's file
/// @param surfaces the model's surfaces
/// @param texels the picture `thing/body`, 2 by 2; empty installs none
void install_thing(
    materials::Lookup& lookup,
    const std::vector<uint8_t>& file,
    const std::vector<materials::ModelSurface>& surfaces,
    const std::vector<uint8_t>& texels
) {
    if (!texels.empty()) {
        materials::TextureAsset picture;
        picture.name = "thing/body";
        picture.picture = {2, 2, texels, materials::PixelFormat::rgba8};
        OA_CHECK(
            lookup.install(picture, {"pack", 1}).status == materials::InstallStatus::installed
        );
    }
    materials::ModelAsset model;
    model.name = "objects3d/thing.3do";
    model.bytes = file;
    model.surfaces = surfaces;
    OA_CHECK(lookup.install(model, {"pack", 1}).status == materials::InstallStatus::installed);
}

/// A drawn model as a game readies it for the shared backends: its one
/// object's one face, coloured as the game's own piece is.
struct Readied {
    std::vector<scene::MeshFace> faces = std::vector<scene::MeshFace>(1);
    scene::MeshModel mesh{};

    explicit Readied(const std::shared_ptr<const oa::formats::objects3d::Model>& model) {
        faces[0].primitive = 0;
        faces[0].flags = scene::face_colored;
        faces[0].color = 7;
        mesh.model = model.get();
        mesh.owner = model;
    }
};

/// The three corners the painted triangle's file gives: (0, 0), (1, 0) and
/// (0.25, 0.5) of the picture, each part 65536 for the picture's far edge.
bool holds_the_file_corners(std::span<const scene::PicturePoint> corners) {
    return corners.size() == 3 && corners[0].u == 0 && corners[0].v == 0 && corners[1].u == 65536 &&
           corners[1].v == 0 && corners[2].u == 16384 && corners[2].v == 32768;
}

void gives_each_triangle_its_material_and_coordinates() {
    const oa::formats::objects3d::Model shipped = one_piece();
    const std::vector<uint8_t> file = oa::test::painted_triangle_glb();
    const auto surfaced = oa::formats::gltf::load_binary(file, oa::formats::gltf::Detail::surfaces);
    OA_CHECK(surfaced.ok());
    if (!surfaced.ok())
        return;
    const binding::DrawnModel drawn = binding::drawn_model(shipped, *surfaced.value, {});
    OA_CHECK(drawn.model != nullptr);
    OA_CHECK(drawn.faces.size() == 1 && drawn.faces[0].size() == 1);
    if (drawn.faces.size() == 1 && drawn.faces[0].size() == 1) {
        OA_CHECK(drawn.faces[0][0].material == 0);
        OA_CHECK(holds_the_file_corners(drawn.faces[0][0].corners));
    }
    // Read for its shape alone, the file says nothing of its faces.
    const auto shape = oa::formats::gltf::load_binary(file);
    OA_CHECK(shape.ok());
    if (shape.ok())
        OA_CHECK(binding::drawn_model(shipped, *shape.value, {}).faces.empty());
}

void dresses_a_face_in_the_packs_colours() {
    const oa::formats::objects3d::Model shipped = one_piece();
    Rules rules;
    materials::Lookup lookup;
    install_thing(
        lookup, oa::test::painted_triangle_glb(), {{"body", "thing/body", false}}, four_texels
    );
    binding::Replacements replacements;
    const auto drawn = replacements.find(&lookup, "OBJECTS3D/Thing.3DO", shipped, rules.profile);
    OA_CHECK(drawn != nullptr);
    if (drawn == nullptr)
        return;
    // The same lookup gives the model it made.
    OA_CHECK(replacements.find(&lookup, "objects3d/thing.3do", shipped, rules.profile) == drawn);
    Readied readied(drawn);
    OA_CHECK(replacements.dress(readied.mesh, 0, readied.faces, 0));
    OA_CHECK(readied.mesh.from_pack);
    const scene::MeshFace& face = readied.faces[0];
    OA_CHECK(holds_the_file_corners(face.corners));
    OA_CHECK((face.flags & (scene::face_colored | scene::face_team | scene::face_animated)) == 0);
    OA_CHECK(face.picture == nullptr && face.sequence.empty() && face.cursor == nullptr);
    OA_CHECK(face.colours != nullptr);
    if (face.colours != nullptr) {
        OA_CHECK(face.colours->name == "thing/body");
        OA_CHECK(face.colours->width == 2 && face.colours->height == 2 && !face.colours->cut_out);
        OA_CHECK(
            face.colours->texels != nullptr &&
            std::equal(four_texels.begin(), four_texels.end(), face.colours->texels)
        );
    }
    // The game's own model is no pack's: its faces stay as the game made them.
    const auto own = std::make_shared<const oa::formats::objects3d::Model>(shipped);
    Readied untouched(own);
    OA_CHECK(!replacements.dress(untouched.mesh, 0, untouched.faces, 0));
    OA_CHECK(!untouched.mesh.from_pack);
    OA_CHECK(untouched.faces[0].flags == scene::face_colored && untouched.faces[0].color == 7);
    OA_CHECK(untouched.faces[0].corners.empty() && untouched.faces[0].colours == nullptr);
}

void marks_a_model_without_surfaces_and_leaves_its_faces() {
    const oa::formats::objects3d::Model shipped = one_piece();
    Rules rules;
    materials::Lookup lookup;
    install_thing(lookup, oa::test::painted_triangle_glb(), {}, {});
    binding::Replacements replacements;
    const auto drawn = replacements.find(&lookup, "objects3d/thing.3do", shipped, rules.profile);
    OA_CHECK(drawn != nullptr);
    if (drawn == nullptr)
        return;
    Readied readied(drawn);
    OA_CHECK(replacements.dress(readied.mesh, 0, readied.faces, 0));
    OA_CHECK(readied.mesh.from_pack);
    OA_CHECK(readied.faces[0].flags == scene::face_colored && readied.faces[0].color == 7);
    OA_CHECK(readied.faces[0].corners.empty() && readied.faces[0].colours == nullptr);
}

void refuses_a_model_whose_surfaces_do_not_fit() {
    const oa::formats::objects3d::Model shipped = one_piece();
    Rules rules;
    binding::Replacements replacements;
    // The pack holds no picture under the surface's name.
    materials::Lookup no_picture;
    install_thing(
        no_picture, oa::test::painted_triangle_glb(), {{"body", "thing/body", false}}, {}
    );
    OA_CHECK(
        replacements.find(&no_picture, "objects3d/thing.3do", shipped, rules.profile) == nullptr
    );
    // The surfaces name a material the file has not got.
    materials::Lookup no_material;
    install_thing(
        no_material, oa::test::painted_triangle_glb(), {{"hull", "thing/body", false}}, four_texels
    );
    OA_CHECK(
        replacements.find(&no_material, "objects3d/thing.3do", shipped, rules.profile) == nullptr
    );
    // A picture of 2044 pixels on an edge is the longest a model may show;
    // one more refuses the model, across or down.
    const auto found_with = [&](uint32_t width, uint32_t height) {
        materials::Lookup sized;
        materials::TextureAsset picture;
        const std::vector<uint8_t> texels(std::size_t{width} * height * 4, 200);
        picture.name = "thing/body";
        picture.picture = {width, height, texels, materials::PixelFormat::rgba8};
        OA_CHECK(sized.install(picture, {"pack", 1}).status == materials::InstallStatus::installed);
        install_thing(sized, oa::test::painted_triangle_glb(), {{"body", "thing/body", false}}, {});
        binding::Replacements fresh;
        return fresh.find(&sized, "objects3d/thing.3do", shipped, rules.profile) != nullptr;
    };
    OA_CHECK(found_with(2044, 1));
    OA_CHECK(found_with(1, 2044));
    OA_CHECK(!found_with(2045, 1));
    OA_CHECK(!found_with(1, 2045));
    // No lookup, and a lookup with no model, find nothing.
    materials::Lookup empty;
    OA_CHECK(replacements.find(nullptr, "objects3d/thing.3do", shipped, rules.profile) == nullptr);
    OA_CHECK(replacements.find(&empty, "objects3d/thing.3do", shipped, rules.profile) == nullptr);
}

void writes_ten_team_pictures_from_the_teams_shades() {
    const oa::formats::objects3d::Model shipped = one_piece();
    Rules rules;
    materials::Lookup lookup;
    oa::test::PaintedTriangle parts;
    parts.materials = R"([{"name":"body","alphaMode":"MASK"}])";
    install_thing(
        lookup, oa::test::painted_triangle_glb(parts), {{"body", "thing/body", true}}, four_texels
    );
    binding::Replacements replacements;
    const auto drawn = replacements.find(&lookup, "objects3d/thing.3do", shipped, rules.profile);
    OA_CHECK(drawn != nullptr);
    if (drawn == nullptr)
        return;
    Readied readied(drawn);
    OA_CHECK(replacements.dress(readied.mesh, 0, readied.faces, 0));
    const scene::MeshFace& face = readied.faces[0];
    OA_CHECK(holds_the_file_corners(face.corners));
    OA_CHECK((face.flags & scene::face_colored) == 0);
    OA_CHECK((face.flags & scene::face_team) != 0 && (face.flags & scene::face_animated) != 0);
    OA_CHECK(face.colours == nullptr && face.picture == nullptr && face.cursor == nullptr);
    OA_CHECK(face.sequence.size() == 10);
    if (face.sequence.size() != 10)
        return;
    // Black is brightness 0, white 255 and the grey 128: of three shades, the
    // first, the last and the middle one. The clear texel takes the texture
    // key, 0.
    for (uint8_t team = 0; team < 9; ++team) {
        const scene::FacePicture& picture = face.sequence[team];
        OA_CHECK(picture.width == 2 && picture.height == 2 && picture.indices != nullptr);
        if (picture.indices == nullptr)
            continue;
        OA_CHECK(picture.indices[0] == 10 + team);
        OA_CHECK(picture.indices[1] == 70 + team);
        OA_CHECK(picture.indices[2] == 40 + team);
        OA_CHECK(picture.indices[3] == 0);
    }
    // Team 9 has no shades: each texel takes the palette index nearest its
    // colour that is neither key. Black's own index, 0, is the texture key
    // and white's, 255, the image key, so they take 1 and 254.
    const scene::FacePicture& bare = face.sequence[9];
    OA_CHECK(bare.indices != nullptr);
    if (bare.indices != nullptr) {
        OA_CHECK(bare.indices[0] == 1);
        OA_CHECK(bare.indices[1] == 254);
        OA_CHECK(bare.indices[2] == 128);
        OA_CHECK(bare.indices[3] == 0);
    }

    // Another colour set is written from that set's shades, and the first
    // set's pictures stay.
    Readied second(drawn);
    OA_CHECK(replacements.dress(second.mesh, 0, second.faces, 1));
    OA_CHECK(second.faces[0].sequence.size() == 10);
    if (second.faces[0].sequence.size() == 10 && second.faces[0].sequence[3].indices != nullptr) {
        OA_CHECK(second.faces[0].sequence[3].indices[0] == 113);
        OA_CHECK(second.faces[0].sequence[3].indices[1] == 173);
    }
    OA_CHECK(face.sequence[3].indices[0] == 13);
    // A model readied again in a set takes the pictures already written.
    Readied again(drawn);
    OA_CHECK(replacements.dress(again.mesh, 0, again.faces, 0));
    OA_CHECK(again.faces[0].sequence.data() == face.sequence.data());

    // The game's team colours change: the same pictures hold the new shades.
    const uint8_t* const before = face.sequence[0].indices;
    rules.ramps[0][0] = {201, 202, 203, 204};
    replacements.recolour(rules.profile);
    OA_CHECK(face.sequence[0].indices == before);
    OA_CHECK(face.sequence[0].indices[0] == 201);
    OA_CHECK(face.sequence[0].indices[1] == 204);
    // 128 of 256 through four shades is the third.
    OA_CHECK(face.sequence[0].indices[2] == 203);
    OA_CHECK(face.sequence[0].indices[3] == 0);
    OA_CHECK(face.sequence[1].indices[0] == 11);
}

void indexes_a_picture_in_each_colour_set_it_is_drawn_in() {
    // Two sets of colours: in the first an index is its grey level, in the
    // second 255 less it.
    struct TwoSets {
        std::array<std::array<uint8_t, 1024>, 2> palettes{};
        oa::present::GameRenderProfile profile{};
    } sets;

    for (std::size_t index = 0; index < 256; ++index)
        for (std::size_t channel = 0; channel < 3; ++channel) {
            sets.palettes[0][index * 4 + channel] = static_cast<uint8_t>(index);
            sets.palettes[1][index * 4 + channel] = static_cast<uint8_t>(255 - index);
        }
    sets.profile.context = &sets;
    sets.profile.colours = [](void* context, oa::present::PictureUse, uint8_t set) {
        oa::present::ColourTables colours;
        colours.palette = static_cast<const TwoSets*>(context)->palettes[set % 2];
        return colours;
    };
    sets.profile.model.texture_key = 0;
    sets.profile.model.image_key = 255;
    const oa::formats::objects3d::Model shipped = one_piece();
    materials::Lookup lookup;
    install_thing(
        lookup, oa::test::painted_triangle_glb(), {{"body", "thing/body", false}}, four_texels
    );
    binding::Replacements replacements;
    const auto drawn = replacements.find(&lookup, "objects3d/thing.3do", shipped, sets.profile);
    OA_CHECK(drawn != nullptr);
    if (drawn == nullptr)
        return;
    Readied first(drawn);
    Readied second(drawn);
    OA_CHECK(replacements.dress(first.mesh, 0, first.faces, 0));
    OA_CHECK(replacements.dress(second.mesh, 0, second.faces, 1));
    const scene::FacePicture* const light = first.faces[0].indexed;
    const scene::FacePicture* const dark = second.faces[0].indexed;
    OA_CHECK(light != nullptr && dark != nullptr && light != dark);
    if (light == nullptr || dark == nullptr || light->indices == nullptr ||
        dark->indices == nullptr)
        return;
    // Black, white, the grey of level 128 and a white that is clear but not
    // cut out. In the first set black's own index, 0, is the texture key and
    // white's, 255, the image key; in the second it is the other way about.
    OA_CHECK(light->width == 2 && light->height == 2 && dark->width == 2 && dark->height == 2);
    OA_CHECK(light->indices[0] == 1 && light->indices[1] == 254);
    OA_CHECK(light->indices[2] == 128 && light->indices[3] == 254);
    OA_CHECK(dark->indices[0] == 254 && dark->indices[1] == 1);
    OA_CHECK(dark->indices[2] == 127 && dark->indices[3] == 1);
    // The picture's own colours stay beside its indices, the same for both.
    OA_CHECK(first.faces[0].colours != nullptr);
    OA_CHECK(first.faces[0].colours == second.faces[0].colours);
    // A model readied again in a set takes the indices already written.
    Readied again(drawn);
    OA_CHECK(replacements.dress(again.mesh, 0, again.faces, 0));
    OA_CHECK(again.faces[0].indexed == light);

    // The one model drawn under each set shows that set's index at the same
    // point: the triangle's corner at the picture's top left, which is
    // black. Each file unit is drawn eight pixels wide here.
    const auto shown = [&](Readied& readied) {
        const std::vector<scene::MeshObject> objects{{readied.faces, false}};
        readied.mesh.objects = objects;
        const std::vector<scene::MeshPiece> pieces{
            {0, scene::piece_visible, drawn->objects[0].vertices}
        };
        std::array<uint8_t, 16 * 16> indices{};
        std::array<uint8_t, 16 * 16> depth{};
        indices.fill(77);
        oa::present::model_pipeline::MeshLook look;
        look.policy = &sets.profile.model;
        // The file's y is the height: the triangle is laid out by x and y.
        oa::present::model_pipeline::draw_mesh(
            {indices.data(), depth.data(), 16, 16},
            readied.mesh,
            pieces,
            {},
            look,
            [](void*, const scene::FixedPoint& point) {
                return oa::present::drawing::DepthVertex{point.x >> 13, point.y >> 13, 0};
            },
            nullptr
        );
        readied.mesh.objects = {};
        return indices[1 * 16 + 2];
    };
    OA_CHECK(shown(first) == 1);
    OA_CHECK(shown(second) == 254);

    // The game's palette changes: the same pictures hold the new indices.
    for (std::size_t channel = 0; channel < 3; ++channel)
        sets.palettes[0][128 * 4 + channel] = 0;
    replacements.recolour(sets.profile);
    OA_CHECK(first.faces[0].indexed == light);
    OA_CHECK(light->indices[2] == 127);
}

void finds_every_model_again_for_another_lookup() {
    const oa::formats::objects3d::Model shipped = one_piece();
    Rules rules;
    materials::Lookup first;
    install_thing(
        first, oa::test::painted_triangle_glb(), {{"body", "thing/body", false}}, four_texels
    );
    std::vector<uint8_t> other_texels = four_texels;
    other_texels[0] = 9;
    materials::Lookup second;
    install_thing(
        second, oa::test::painted_triangle_glb(), {{"body", "thing/body", false}}, other_texels
    );
    binding::Replacements replacements;
    const auto old_model = replacements.find(&first, "objects3d/thing.3do", shipped, rules.profile);
    OA_CHECK(old_model != nullptr);
    if (old_model == nullptr)
        return;
    Readied old_readied(old_model);
    OA_CHECK(replacements.dress(old_readied.mesh, 0, old_readied.faces, 0));
    const auto new_model =
        replacements.find(&second, "objects3d/thing.3do", shipped, rules.profile);
    OA_CHECK(new_model != nullptr && new_model != old_model);
    if (new_model == nullptr)
        return;
    Readied new_readied(new_model);
    OA_CHECK(replacements.dress(new_readied.mesh, 0, new_readied.faces, 0));
    const scene::ColourPicture* const old_picture = old_readied.faces[0].colours;
    const scene::ColourPicture* const new_picture = new_readied.faces[0].colours;
    OA_CHECK(old_picture != nullptr && new_picture != nullptr && old_picture != new_picture);
    if (old_picture == nullptr || new_picture == nullptr)
        return;
    // A face readied before the change still reads the picture it was given.
    OA_CHECK(old_picture->texels[0] == 0);
    OA_CHECK(new_picture->texels[0] == 9);
    // The model made for the first lookup is still dressed as its own.
    Readied late(old_model);
    OA_CHECK(replacements.dress(late.mesh, 0, late.faces, 0));
    OA_CHECK(late.faces[0].colours == old_picture);

    // A lookup made at the address of one that is gone is another lookup:
    // its model, here one with surfaces after one without, is found afresh.
    std::optional<materials::Lookup> slot;
    slot.emplace();
    install_thing(*slot, oa::test::painted_triangle_glb(), {}, {});
    binding::Replacements at_one_address;
    const auto bare = at_one_address.find(&*slot, "objects3d/thing.3do", shipped, rules.profile);
    OA_CHECK(bare != nullptr);
    slot.reset();
    slot.emplace();
    install_thing(
        *slot, oa::test::painted_triangle_glb(), {{"body", "thing/body", false}}, four_texels
    );
    const auto surfaced =
        at_one_address.find(&*slot, "objects3d/thing.3do", shipped, rules.profile);
    OA_CHECK(surfaced != nullptr && surfaced != bare);
    if (surfaced == nullptr)
        return;
    Readied surfaced_readied(surfaced);
    OA_CHECK(at_one_address.dress(surfaced_readied.mesh, 0, surfaced_readied.faces, 0));
    OA_CHECK(surfaced_readied.faces[0].colours != nullptr);
}

/// A pack taken out and another put in: the second pack's lookup lies where
/// the first's did, and an empty one was read between them.
void finds_every_model_again_at_a_freed_lookups_address() {
    const oa::formats::objects3d::Model shipped = one_piece();
    Rules rules;
    binding::Replacements replacements;
    std::optional<materials::Lookup> place;
    const materials::Lookup* const first = &place.emplace();
    install_thing(*place, {1, 2, 3}, {}, {});
    OA_CHECK(replacements.find(&*place, "objects3d/thing.3do", shipped, rules.profile) == nullptr);
    const materials::Lookup empty;
    OA_CHECK(replacements.find(&empty, "objects3d/thing.3do", shipped, rules.profile) == nullptr);
    place.emplace();
    OA_CHECK(&*place == first);
    install_thing(*place, oa::test::painted_triangle_glb(), {}, {});
    OA_CHECK(replacements.find(&*place, "objects3d/thing.3do", shipped, rules.profile) != nullptr);
}

/// The game's own model of three pieces, each under the one before: a base,
/// a turret and a barrel, as unit_model() names its nodes. The turret stands
/// off the base and has four points, a face of four corners in a texture, a
/// face in a team's texture, a face in a colour and a selection face. The
/// barrel has one point and no face.
oa::formats::objects3d::Model three_pieces() {
    using oa::formats::objects3d::kNoObject;
    oa::formats::objects3d::Model shipped;
    shipped.objects.resize(3);
    auto& base = shipped.objects[0];
    base.name = "base";
    base.first_child = 1;
    base.vertices = {{0, 0, 0}, {65536, 0, 0}, {0, 0, 65536}};
    oa::formats::objects3d::Primitive plate;
    plate.texture_name = "Plate";
    plate.vertex_indices = {0, 1, 2};
    base.primitives.push_back(plate);

    auto& turret = shipped.objects[1];
    turret.name = "turret";
    turret.version_signature = 1;
    turret.parent = 0;
    turret.first_child = 2;
    turret.selection_primitive = 3;
    turret.offset_from_parent = {3 * 65536, 5 * 65536, -7 * 65536};
    turret.vertices = {
        {-131072, 0, -131072}, {131072, 0, -131072}, {131072, 4096, 131072}, {-131072, 0, 131072}
    };
    oa::formats::objects3d::Primitive panel;
    panel.texture_name = "Panel";
    panel.vertex_indices = {0, 1, 2, 3};
    panel.word_after_texture_name = 11;
    panel.word_before_is_colored = 13;
    oa::formats::objects3d::Primitive crest;
    crest.texture_name = "Crest00";
    crest.vertex_indices = {2, 1, 0};
    oa::formats::objects3d::Primitive painted;
    painted.is_colored = 1;
    painted.color_index = 83;
    painted.vertex_indices = {0, 2, 3};
    oa::formats::objects3d::Primitive ground;
    ground.vertex_indices = {3, 2, 1, 0};
    turret.primitives = {panel, crest, painted, ground};

    auto& barrel = shipped.objects[2];
    barrel.name = "barrel";
    barrel.parent = 1;
    barrel.offset_from_parent = {0, 65536, 2 * 65536};
    barrel.vertices = {{0, 0, 4 * 65536}};
    return shipped;
}

/// Tells whether a piece is another whole: its place under its parent, its
/// links, its points, and each face's corners, texture, colour and words.
bool same_piece(
    const oa::formats::objects3d::Object& piece, const oa::formats::objects3d::Object& other
) {
    const auto same_point = [](const auto& left, const auto& right) {
        return left.x == right.x && left.y == right.y && left.z == right.z;
    };
    const auto same_face = [](const auto& left, const auto& right) {
        return left.color_index == right.color_index &&
               left.vertex_indices == right.vertex_indices &&
               left.texture_name == right.texture_name &&
               left.word_after_texture_name == right.word_after_texture_name &&
               left.word_before_is_colored == right.word_before_is_colored &&
               left.is_colored == right.is_colored;
    };
    return piece.name == other.name && piece.version_signature == other.version_signature &&
           piece.selection_primitive == other.selection_primitive &&
           same_point(piece.offset_from_parent, other.offset_from_parent) &&
           piece.parent == other.parent && piece.first_child == other.first_child &&
           piece.next_sibling == other.next_sibling &&
           std::equal(
               piece.vertices.begin(),
               piece.vertices.end(),
               other.vertices.begin(),
               other.vertices.end(),
               same_point
           ) &&
           std::equal(
               piece.primitives.begin(),
               piece.primitives.end(),
               other.primitives.begin(),
               other.primitives.end(),
               same_face
           );
}

void keeps_a_piece_of_the_games_own_model() {
    const oa::formats::objects3d::Model shipped = three_pieces();
    const auto decoded = oa::formats::gltf::load_binary(unit_model());
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    // With no piece kept, the turret is its node's one triangle, in the
    // turret's most common face, and it has no selection face.
    const binding::DrawnModel replaced = binding::drawn_model(shipped, *decoded.value, {});
    OA_CHECK(replaced.model != nullptr && replaced.model->objects.size() == 3);
    if (replaced.model == nullptr || replaced.model->objects.size() != 3)
        return;
    OA_CHECK(replaced.model->objects[1].vertices.size() == 3);
    OA_CHECK(replaced.model->objects[1].primitives.size() == 1);
    OA_CHECK(replaced.model->objects[1].selection_primitive == -1);
    OA_CHECK(!same_piece(replaced.model->objects[1], shipped.objects[1]));

    // The turret kept, under a name that differs by its case: the drawn
    // turret is the game's own, and turns about the same point under the same
    // parent. The others are their nodes' meshes, the barrel's with the rivet
    // under it.
    const std::vector<std::string> turret{"TURRET"};
    const binding::DrawnModel kept = binding::drawn_model(shipped, *decoded.value, turret);
    OA_CHECK(kept.message.empty());
    OA_CHECK(kept.model != nullptr && kept.model->objects.size() == 3);
    if (kept.model == nullptr || kept.model->objects.size() != 3)
        return;
    const auto& drawn = kept.model->objects[1];
    OA_CHECK(same_piece(drawn, shipped.objects[1]));
    OA_CHECK(drawn.vertices.size() == 4 && drawn.vertices[2].y == 4096);
    OA_CHECK(drawn.primitives.size() == 4);
    if (drawn.primitives.size() == 4) {
        OA_CHECK(drawn.primitives[0].texture_name == "Panel");
        OA_CHECK((drawn.primitives[0].vertex_indices == std::vector<uint16_t>{0, 1, 2, 3}));
        OA_CHECK(drawn.primitives[1].texture_name == "Crest00");
        OA_CHECK(drawn.primitives[2].is_colored == 1 && drawn.primitives[2].color_index == 83);
        OA_CHECK(!drawn.primitives[3].source_visible());
    }
    OA_CHECK(drawn.selection_primitive == 3);
    OA_CHECK(
        drawn.offset_from_parent.x == 3 * 65536 && drawn.offset_from_parent.y == 5 * 65536 &&
        drawn.offset_from_parent.z == -7 * 65536
    );
    OA_CHECK(drawn.parent == 0 && drawn.first_child == 2);
    const auto& base = kept.model->objects[0];
    OA_CHECK(base.vertices.size() == 3 && base.vertices[0].x == -32768);
    OA_CHECK(base.primitives.size() == 1 && base.primitives[0].texture_name == "Plate");
    OA_CHECK(same_piece(base, replaced.model->objects[0]));
    OA_CHECK(kept.model->objects[2].vertices.size() == 6);
    OA_CHECK(same_piece(kept.model->objects[2], replaced.model->objects[2]));

    // The barrel kept: neither its node's mesh nor the rivet's is used.
    const std::vector<std::string> barrel{"barrel"};
    const binding::DrawnModel short_barrel = binding::drawn_model(shipped, *decoded.value, barrel);
    OA_CHECK(short_barrel.model != nullptr && short_barrel.model->objects.size() == 3);
    if (short_barrel.model != nullptr && short_barrel.model->objects.size() == 3) {
        OA_CHECK(same_piece(short_barrel.model->objects[2], shipped.objects[2]));
        OA_CHECK(short_barrel.model->objects[2].vertices.size() == 1);
        OA_CHECK(short_barrel.model->objects[2].primitives.empty());
        OA_CHECK(same_piece(short_barrel.model->objects[1], replaced.model->objects[1]));
    }

    // A kept piece still needs its node.
    oa::formats::objects3d::Model wider = shipped;
    wider.objects.emplace_back();
    wider.objects[3].name = "sight";
    const std::vector<std::string> sight{"sight"};
    const binding::DrawnModel no_node = binding::drawn_model(wider, *decoded.value, sight);
    OA_CHECK(no_node.model == nullptr);
    OA_CHECK(no_node.message == "the replacement is missing pieces: sight");

    // A kept name that is no piece of the game's model refuses the model.
    const std::vector<std::string> rivet{"turret", "rivet"};
    const binding::DrawnModel refused = binding::drawn_model(shipped, *decoded.value, rivet);
    OA_CHECK(refused.model == nullptr && refused.faces.empty());
    OA_CHECK(refused.message == "the kept piece rivet is not a piece of the game's own model");
}

void leaves_a_kept_pieces_faces_as_the_game_made_them() {
    const oa::formats::objects3d::Model shipped = one_piece();
    Rules rules;
    const std::vector<uint8_t> file = oa::test::painted_triangle_glb();
    const std::vector<materials::ModelSurface> surfaces{{"body", "thing/body", false}};
    const std::vector<std::string> kept{"Base"};
    materials::Lookup lookup;
    materials::TextureAsset picture;
    picture.name = "thing/body";
    picture.picture = {2, 2, four_texels, materials::PixelFormat::rgba8};
    OA_CHECK(lookup.install(picture, {"pack", 1}).status == materials::InstallStatus::installed);
    materials::ModelAsset model;
    model.name = "objects3d/thing.3do";
    model.bytes = file;
    model.surfaces = surfaces;
    model.kept_pieces = kept;
    OA_CHECK(lookup.install(model, {"pack", 1}).status == materials::InstallStatus::installed);
    binding::Replacements replacements;
    const auto drawn = replacements.find(&lookup, "objects3d/thing.3do", shipped, rules.profile);
    OA_CHECK(drawn != nullptr);
    if (drawn == nullptr)
        return;
    // The one piece is the game's own, which has a face and no point of its
    // own, not the file's triangle and its three points.
    OA_CHECK(drawn.get() != &shipped);
    OA_CHECK(drawn->objects.size() == 1 && same_piece(drawn->objects[0], shipped.objects[0]));
    // The model is still a pack's, and the kept piece's face takes neither
    // the file's coordinates nor the pack's picture.
    Readied readied(drawn);
    OA_CHECK(replacements.dress(readied.mesh, 0, readied.faces, 0));
    OA_CHECK(readied.mesh.from_pack);
    OA_CHECK(readied.faces[0].flags == scene::face_colored && readied.faces[0].color == 7);
    OA_CHECK(readied.faces[0].corners.empty() && readied.faces[0].colours == nullptr);
}

void refuses_a_kept_piece_the_games_model_lacks_and_that_model_alone() {
    const oa::formats::objects3d::Model shipped = one_piece();
    const oa::formats::objects3d::Model other = one_piece();
    Rules rules;
    const std::vector<uint8_t> file = oa::test::painted_triangle_glb();
    const std::vector<std::string> kept{"base", "spinner"};
    materials::Lookup lookup;
    materials::ModelAsset keeps;
    keeps.name = "objects3d/thing.3do";
    keeps.bytes = file;
    keeps.kept_pieces = kept;
    OA_CHECK(lookup.install(keeps, {"pack", 1}).status == materials::InstallStatus::installed);
    materials::ModelAsset whole;
    whole.name = "objects3d/other.3do";
    whole.bytes = file;
    OA_CHECK(lookup.install(whole, {"pack", 1}).status == materials::InstallStatus::installed);

    std::ostringstream said;
    std::streambuf* const log = std::cerr.rdbuf(said.rdbuf());
    binding::Replacements replacements;
    const auto refused = replacements.find(&lookup, "objects3d/thing.3do", shipped, rules.profile);
    const auto again = replacements.find(&lookup, "objects3d/thing.3do", shipped, rules.profile);
    const std::string refusal = said.str();
    const auto found = replacements.find(&lookup, "objects3d/other.3do", other, rules.profile);
    std::cerr.rdbuf(log);
    // The game's own model is drawn, and one line names the piece, however
    // often the model is asked for.
    OA_CHECK(refused == nullptr && again == nullptr);
    OA_CHECK(
        refusal == "open-annihilation: graphics pack pack: objects3d/thing.3do: the kept piece "
                   "spinner is not a piece of the game's own model; the game's own model is "
                   "drawn\n"
    );
    // The pack's other model is drawn from the pack.
    OA_CHECK(found != nullptr);
    OA_CHECK(
        said.str() == refusal + "open-annihilation: graphics pack pack: objects3d/other.3do: "
                                "drawn from the pack's model, 3 points\n"
    );
}

void orders_a_teams_shades_by_brightness_without_the_keys() {
    namespace model = oa::present::model;
    // Ten frames of four indices. 200 is in every frame, so it is no team's
    // shade; 9 is each frame's transparency.
    const std::array<std::array<uint8_t, 4>, 10> frames{{
        {5, 3, 4, 200},      // three shades, brightest lowest in index
        {20, 250, 251, 200}, // one shade and the two keys
        {200, 200, 9, 9},    // no shade of its own
        {31, 30, 31, 200},   // two shades as bright as each other
        {64, 200, 9, 9},
        {65, 200, 9, 9},
        {66, 200, 9, 9},
        {67, 200, 9, 9},
        {68, 200, 9, 9},
        {69, 200, 9, 9},
    }};
    oa::formats::gaf::Sequence logo;
    logo.name = "logo";
    for (const auto& indices : frames) {
        oa::formats::gaf::Frame& frame = logo.frames.emplace_back();
        frame.width = 2;
        frame.height = 2;
        frame.transparency_index = 9;
        frame.pixels.assign(indices.begin(), indices.end());
    }
    model::TextureLibrary library;
    model::TextureSequence& entry = library.sequences["logo"];
    entry.sequence = &logo;
    entry.frames.resize(logo.frames.size());
    entry.team_archive = true;
    // Index 3 is the brightest of the first team's and 4 the darkest; 30 and
    // 31 are the same grey.
    std::array<uint8_t, 1024> palette{};
    const auto grey = [&](std::size_t index, uint8_t level) {
        palette[index * 4] = palette[index * 4 + 1] = palette[index * 4 + 2] = level;
    };
    grey(3, 200);
    grey(4, 10);
    grey(5, 100);
    grey(30, 50);
    grey(31, 50);
    oa::present::ModelPolicy policy{};
    policy.texture_key = 250;
    policy.image_key = 251;
    const auto ramps = model::team_ramps(library, palette, policy);
    OA_CHECK(ramps[0] == (std::vector<uint8_t>{4, 5, 3}));
    OA_CHECK(ramps[1] == (std::vector<uint8_t>{20}));
    OA_CHECK(ramps[2].empty());
    OA_CHECK(ramps[3] == (std::vector<uint8_t>{30, 31}));
    OA_CHECK(ramps[9] == (std::vector<uint8_t>{69}));
    // A sequence that is not a team's gives no shades.
    entry.team_archive = false;
    OA_CHECK(model::team_ramps(library, palette, policy)[0].empty());
}

} // namespace

int main() {
    gives_each_triangle_its_material_and_coordinates();
    dresses_a_face_in_the_packs_colours();
    marks_a_model_without_surfaces_and_leaves_its_faces();
    refuses_a_model_whose_surfaces_do_not_fit();
    writes_ten_team_pictures_from_the_teams_shades();
    indexes_a_picture_in_each_colour_set_it_is_drawn_in();
    finds_every_model_again_for_another_lookup();
    finds_every_model_again_at_a_freed_lookups_address();
    keeps_a_piece_of_the_games_own_model();
    leaves_a_kept_pieces_faces_as_the_game_made_them();
    refuses_a_kept_piece_the_games_model_lacks_and_that_model_alone();
    orders_a_teams_shades_by_brightness_without_the_keys();
    refuses_missing_pieces();
    same_shift_from_a_matrix_and_a_quaternion();
    plays_a_script_against_three_frames();
    keeps_the_shipped_bytes_for_the_match();
    refuses_a_drawn_model_larger_than_its_file();
    return oa::test::check_exit_status();
}
