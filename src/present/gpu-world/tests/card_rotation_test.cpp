// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The card's piece transforms against the processor's: the angle table
// against the game's sines and cosines, the pair turn against rotate_pair
// and llrint for every angle word and for random pairs of every magnitude,
// and the placement of every vertex against rebuild_transforms for synthetic
// chains of pieces in random poses; with --data, every 3DO model of the
// installed game in random poses. --long turns far more random pairs.

#include "oa/present/gpu_world/card_rotation.hpp"

#include "oa/base/game_math.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"

#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace {

namespace gpu = oa::present::gpu_world;
using oa::formats::objects3d::FixedVector3;
using oa::formats::objects3d::Model;
using oa::formats::objects3d::Object;
using oa::sim::model_runtime::Instance;
using oa::sim::model_runtime::RotationWords;

/// The model runtime's pair turn: unchanged for a zero word or pair, else
/// rotate_pair with llrint and the low 32 bits kept.
gpu::CardPair processor_pair(int32_t first, int32_t second, int16_t angle) {
    if (angle == 0 || (first == 0 && second == 0))
        return {first, second};
    const auto turned = oa::base::game_math::rotate_pair(first, second, angle);
    const auto low32 = [](double value) {
        return std::bit_cast<int32_t>(
            static_cast<uint32_t>(static_cast<uint64_t>(std::llrint(value)))
        );
    };
    return {low32(turned.first), low32(turned.second)};
}

/// A coordinate of a random bit length, so that small and large values are
/// as likely as each other, with either sign.
int32_t random_coordinate(std::mt19937_64& random) {
    const auto length = static_cast<uint32_t>(random() % 33);
    uint32_t value = static_cast<uint32_t>(random());
    value = length == 0 ? 0U : (length == 32 ? value : value & ((1U << length) - 1));
    return std::bit_cast<int32_t>((random() & 1U) != 0 ? 0U - value : value);
}

std::size_t mismatches_reported = 0;

bool same_pair(int32_t first, int32_t second, int16_t angle, std::span<const uint32_t> table) {
    const gpu::CardPair card = gpu::card_rotate_pair(table, first, second, angle);
    const gpu::CardPair processor = processor_pair(first, second, angle);
    if (card.first == processor.first && card.second == processor.second)
        return true;
    if (mismatches_reported++ < 10)
        std::fprintf(
            stderr,
            "pair (%d, %d) by %d: card (%d, %d), processor (%d, %d)\n",
            first,
            second,
            angle,
            card.first,
            card.second,
            processor.first,
            processor.second
        );
    return false;
}

void test_angle_table(std::span<const uint32_t> table) {
    OA_CHECK(table.size() == gpu::card_angle_entries * gpu::card_angle_words);
    std::size_t wrong = 0;
    for (int32_t word = 0; word <= 32768; ++word) {
        const auto angle = static_cast<int16_t>(word == 32768 ? -32768 : word);
        const auto values = oa::base::game_math::angle_word_sine_cosine(angle);
        const auto entry =
            table.subspan(std::size_t(word) * gpu::card_angle_words, gpu::card_angle_words);
        const uint64_t sine = entry[0] | (uint64_t{entry[1]} << 32);
        const uint64_t cosine = entry[2] | (uint64_t{entry[3]} << 32);
        const auto exponent = [](uint32_t packed) {
            return static_cast<int32_t>(packed & 0xffU) - gpu::card_angle_exponent_bias;
        };
        bool right = sine == values.sine.significand && cosine == values.cosine.significand &&
                     ((entry[4] >> 16) & 1U) == (values.cosine.negative ? 1U : 0U);
        // A coefficient's exponent must fit the byte it is kept in.
        if (values.sine.significand != 0)
            right = right && exponent(entry[4]) == values.sine.exponent &&
                    values.sine.exponent > -gpu::card_angle_exponent_bias &&
                    values.sine.exponent <= 0;
        if (values.cosine.significand != 0)
            right = right && exponent(entry[4] >> 8) == values.cosine.exponent &&
                    values.cosine.exponent > -gpu::card_angle_exponent_bias &&
                    values.cosine.exponent <= 0;
        wrong += right ? 0 : 1;
    }
    OA_CHECK(wrong == 0);
}

void test_every_angle_word(std::span<const uint32_t> table) {
    // Pairs at the edges of int32 and of 16.16 model coordinates, and some
    // ordinary ones.
    constexpr std::array<std::array<int32_t, 2>, 14> pairs{{
        {1, 0},
        {0, 1},
        {-1, -1},
        {3, 5},
        {65536, -65536},
        {65535, 32769},
        {12345678, -87654321},
        {0x7fffffff, 0},
        {0, -0x7fffffff - 1},
        {0x7fffffff, -0x7fffffff - 1},
        {-0x7fffffff - 1, -0x7fffffff - 1},
        {0x7fffffff, 0x7fffffff},
        {512 * 65536, -300 * 65536},
        {-7, 0x40000000},
    }};
    std::size_t wrong = 0;
    for (int32_t word = -32768; word <= 32767; ++word)
        for (const auto& pair : pairs)
            wrong += same_pair(pair[0], pair[1], static_cast<int16_t>(word), table) ? 0 : 1;
    OA_CHECK(wrong == 0);
}

void test_random_pairs(std::span<const uint32_t> table, std::size_t count) {
    std::mt19937_64 random(0x0a094c0deULL);
    std::size_t wrong = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const int32_t first = random_coordinate(random);
        const int32_t second = random_coordinate(random);
        const auto angle = static_cast<int16_t>(random());
        wrong += same_pair(first, second, angle, table) ? 0 : 1;
    }
    std::printf("card rotation: %zu random pairs, %zu differ\n", count, wrong);
    OA_CHECK(wrong == 0);
}

/// Poses every piece of an instance at random: turns of any word or none,
/// and translations of up to 64 pixels or none.
RotationWords random_pose(Instance& instance, std::mt19937_64& random) {
    const auto word = [&random]() {
        return (random() % 4) == 0 ? int16_t{0} : static_cast<int16_t>(random());
    };
    const auto shift = [&random]() {
        return (random() % 3) == 0 ? 0
                                   : static_cast<int32_t>(random() % (128 * 65536)) - 64 * 65536;
    };
    for (auto& piece : instance.pieces()) {
        piece.rotation = {word(), word(), word()};
        piece.translation = {shift(), shift(), shift()};
    }
    return {word(), word(), word()};
}

/// Places every vertex of an instance on the card and compares it with
/// rebuild_transforms; returns the vertices compared.
std::size_t compare_instance(
    Instance& instance,
    RotationWords root,
    std::span<const uint32_t> table,
    bool checked,
    std::size_t& wrong
) {
    instance.rebuild_transforms(root, checked);
    std::vector<uint32_t> records;
    gpu::card_piece_records(instance, root, 7, records);
    // Seven records of another instance come first, as in a frame's buffer.
    std::vector<uint32_t> buffer(7 * gpu::card_piece_words, 0xdeadbeefU);
    buffer.insert(buffer.end(), records.begin(), records.end());
    const auto& model = instance.model_handle();
    std::size_t vertices = 0;
    for (uint32_t index = 0; index < instance.pieces().size(); ++index) {
        const auto& piece = instance.pieces()[index];
        const auto& object = model->objects[piece.object_index];
        for (std::size_t vertex = 0; vertex < object.vertices.size(); ++vertex) {
            const FixedVector3 loaded{
                std::bit_cast<int32_t>(0U - std::bit_cast<uint32_t>(object.vertices[vertex].x)),
                object.vertices[vertex].y,
                std::bit_cast<int32_t>(0U - std::bit_cast<uint32_t>(object.vertices[vertex].z))
            };
            const FixedVector3 card = gpu::card_place_point(table, buffer, 7 + index, loaded);
            const FixedVector3 processor = piece.transformed_vertices[vertex];
            if (card.x != processor.x || card.y != processor.y || card.z != processor.z) {
                if (wrong++ < 10)
                    std::fprintf(
                        stderr,
                        "piece %u vertex %zu: card (%d, %d, %d), processor (%d, %d, %d)\n",
                        index,
                        vertex,
                        card.x,
                        card.y,
                        card.z,
                        processor.x,
                        processor.y,
                        processor.z
                    );
            }
            ++vertices;
        }
    }
    return vertices;
}

/// Moves an instance's pose on without rebuilding its transforms, then
/// places every vertex from the built pose's records and compares it with
/// the transforms; returns the vertices compared.
std::size_t compare_built(
    Instance& instance, std::mt19937_64& random, std::span<const uint32_t> table, std::size_t& wrong
) {
    random_pose(instance, random);
    std::vector<uint32_t> records;
    const bool built = gpu::card_built_piece_records(instance, 0, records);
    OA_CHECK(built);
    std::vector<uint32_t> vertices;
    gpu::card_type_vertices(instance, vertices);
    std::size_t at = 0;
    std::size_t compared = 0;
    for (const auto& piece : instance.pieces())
        for (const FixedVector3& processor : piece.transformed_vertices) {
            const uint32_t* vertex = &vertices[at * gpu::card_type_vertex_words];
            const FixedVector3 card = gpu::card_place_point(
                table,
                records,
                vertex[0],
                {std::bit_cast<int32_t>(vertex[1]),
                 std::bit_cast<int32_t>(vertex[2]),
                 std::bit_cast<int32_t>(vertex[3])}
            );
            wrong +=
                card.x == processor.x && card.y == processor.y && card.z == processor.z ? 0 : 1;
            ++at;
            ++compared;
        }
    OA_CHECK(at * gpu::card_type_vertex_words == vertices.size());
    return compared;
}

/// A chain of pieces five deep under the root, a second branch, and a
/// piece beside the root, outside the instance's transform walk.
std::shared_ptr<const Model> chain_model(std::mt19937_64& random) {
    auto model = std::make_shared<Model>();
    const auto point = [&random]() {
        return FixedVector3{
            random_coordinate(random) >> 6,
            random_coordinate(random) >> 6,
            random_coordinate(random) >> 6
        };
    };
    const auto object = [&](const char* name, uint32_t parent) {
        Object piece;
        piece.name = name;
        piece.offset_from_parent = point();
        piece.parent = parent;
        for (int vertex = 0; vertex < 6; ++vertex)
            piece.vertices.push_back(point());
        model->objects.push_back(piece);
        return static_cast<uint32_t>(model->objects.size() - 1);
    };
    // Preorder: base, the chain arm1..arm5, then the branch, then the
    // root-level sibling.
    const uint32_t base = object("base", oa::formats::objects3d::kNoObject);
    uint32_t parent = base;
    for (const char* name : {"arm1", "arm2", "arm3", "arm4", "arm5"}) {
        const uint32_t piece = object(name, parent);
        model->objects[parent].first_child = piece;
        parent = piece;
    }
    const uint32_t branch = object("branch", base);
    model->objects[1].next_sibling = branch;
    const uint32_t beside = object("beside", oa::formats::objects3d::kNoObject);
    model->objects[base].next_sibling = beside;
    return model;
}

void test_synthetic_chains(std::span<const uint32_t> table) {
    std::mt19937_64 random(0x5eed9403ULL);
    std::size_t wrong = 0;
    std::size_t vertices = 0;
    for (int trial = 0; trial < 400; ++trial) {
        Instance instance = oa::sim::model_runtime::make_instance(chain_model(random));
        OA_CHECK(!instance.pieces().empty());
        if (instance.pieces().empty())
            return;
        for (int pose = 0; pose < 4; ++pose) {
            const RotationWords root = random_pose(instance, random);
            vertices += compare_instance(instance, root, table, (pose & 1) != 0, wrong);
            vertices += compare_built(instance, random, table, wrong);
        }
    }
    std::printf("card rotation: %zu synthetic vertices, %zu differ\n", vertices, wrong);
    OA_CHECK(vertices > 0 && wrong == 0);
}

void test_installed_models(oa::AssetStore& assets, std::span<const uint32_t> table) {
    std::mt19937_64 random(0x3d0c0deULL);
    std::size_t models = 0;
    std::size_t refused = 0;
    std::size_t wrong = 0;
    std::size_t vertices = 0;
    for (const std::string& path : assets.list_effective_in_mount_order("objects3d", ".3do")) {
        const auto bytes = assets.load_file_contents(path);
        if (!bytes || bytes->empty())
            continue;
        auto loaded = oa::formats::objects3d::load_3do(std::as_bytes(std::span(*bytes)));
        if (!loaded.ok())
            continue;
        auto model = std::make_shared<const Model>(std::move(*loaded.value));
        Instance instance = oa::sim::model_runtime::make_instance(model);
        if (instance.pieces().empty()) {
            ++refused;
            continue;
        }
        ++models;
        vertices += compare_instance(instance, {}, table, false, wrong);
        for (int pose = 0; pose < 6; ++pose) {
            const RotationWords root = random_pose(instance, random);
            vertices += compare_instance(instance, root, table, (pose & 1) != 0, wrong);
        }
    }
    std::printf(
        "card rotation: %zu models (%zu refused), %zu vertices, %zu differ\n",
        models,
        refused,
        vertices,
        wrong
    );
    OA_CHECK(models > 100 && wrong == 0);
}

} // namespace

int main(int argc, char** argv) {
    OA_CHECK(std::fegetround() == FE_TONEAREST);
    const std::vector<uint32_t> table = gpu::card_angle_table();
    if (oa::test::game_data_requested(argc, argv)) {
        oa::AssetStore assets = oa::test::require_game_assets("the installed 3DO models");
        test_installed_models(assets, table);
        return oa::test::check_exit_status();
    }
    bool long_run = false;
    for (int index = 1; index < argc; ++index)
        long_run = long_run || std::strcmp(argv[index], "--long") == 0;
    test_angle_table(table);
    test_every_angle_word(table);
    test_random_pairs(table, long_run ? 400'000'000 : 2'000'000);
    test_synthetic_chains(table);
    return oa::test::check_exit_status();
}
