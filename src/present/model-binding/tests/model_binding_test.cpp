// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit script poses a replacement model. Three stored frames, the missing
// piece names, the shipped bytes the match keeps using, and a drawn model
// refused for holding more than its file could.

#include "oa/present/model_binding.hpp"

#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <span>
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
    const binding::DrawnModel drawn = binding::drawn_model(shipped, *decoded.value);
    OA_CHECK(drawn.model == nullptr);
    OA_CHECK(drawn.message == "the model has more than 262144 triangles");
}

} // namespace

int main() {
    refuses_missing_pieces();
    same_shift_from_a_matrix_and_a_quaternion();
    plays_a_script_against_three_frames();
    keeps_the_shipped_bytes_for_the_match();
    refuses_a_drawn_model_larger_than_its_file();
    return oa::test::check_exit_status();
}
