// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "full_3d_check.hpp"

#include "card_transform_gpu.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/present/gpu_world/card_rotation.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace gpu = oa::present::gpu_world;
using oa::formats::objects3d::FixedVector3;
using oa::formats::objects3d::Model;
using oa::formats::objects3d::Object;
using oa::sim::model_runtime::Instance;
using oa::sim::model_runtime::RotationWords;

/// The test scene's model types, and the poses each is placed in.
constexpr int kTypes = 6;
constexpr int kPoses = 4;
/// Vertices of each of a type's pieces.
constexpr int kPieceVertices = 6;
/// The scene's seed: the same scene on every device and every run.
constexpr uint64_t kSeed = 0xf3dc4ecdULL;

/// The scene as the card is handed it: the types' vertices, the instances'
/// records and placements, and where rebuild_transforms placed each vertex.
struct Scene {
    std::vector<uint32_t> type_vertices;
    std::vector<uint32_t> records;
    std::vector<CardPlacement> placements;
    std::vector<FixedVector3> expected;
};

/// A coordinate of any length of bits up to 32, either sign.
int32_t scene_coordinate(std::mt19937_64& random) {
    const auto length = static_cast<uint32_t>(random() % 33);
    uint32_t value = static_cast<uint32_t>(random());
    value = length == 0 ? 0U : (length == 32 ? value : value & ((1U << length) - 1));
    return std::bit_cast<int32_t>((random() & 1U) != 0 ? 0U - value : value);
}

/// Poses every piece of an instance and returns a root rotation, a quarter
/// of each word left at zero.
RotationWords scene_pose(Instance& instance, std::mt19937_64& random) {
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

/// A chain of pieces five deep, a branch beside its first link and a piece
/// beside the root: the hierarchy the placement walks.
std::shared_ptr<const Model> scene_model(std::mt19937_64& random) {
    auto model = std::make_shared<Model>();
    const auto point = [&random]() {
        return FixedVector3{
            scene_coordinate(random) >> 6,
            scene_coordinate(random) >> 6,
            scene_coordinate(random) >> 6
        };
    };
    const auto object = [&](const char* name, uint32_t parent) {
        Object piece;
        piece.name = name;
        piece.offset_from_parent = point();
        piece.parent = parent;
        for (int vertex = 0; vertex < kPieceVertices; ++vertex)
            piece.vertices.push_back(point());
        model->objects.push_back(piece);
        return static_cast<uint32_t>(model->objects.size() - 1);
    };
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

/// Builds the scene: each type in its poses, each placed from the pose its
/// transforms were built from, the pose then moved on without a rebuild.
///
/// @return false where an instance's records could not be built
bool build_scene(Scene& scene) {
    std::mt19937_64 random(kSeed);
    for (int type = 0; type < kTypes; ++type) {
        Instance instance = oa::sim::model_runtime::make_instance(scene_model(random));
        if (instance.pieces().empty())
            return false;
        const auto type_vertex =
            static_cast<uint32_t>(scene.type_vertices.size() / gpu::card_type_vertex_words);
        gpu::card_type_vertices(instance, scene.type_vertices);
        for (int pose = 0; pose < kPoses; ++pose) {
            const RotationWords root = scene_pose(instance, random);
            instance.rebuild_transforms(root, (pose & 1) != 0);
            scene_pose(instance, random);
            const auto first = static_cast<uint32_t>(scene.records.size() / gpu::card_piece_words);
            if (!gpu::card_built_piece_records(instance, first, scene.records))
                return false;
            uint32_t count = 0;
            for (const auto& piece : instance.pieces()) {
                scene.expected.insert(
                    scene.expected.end(),
                    piece.transformed_vertices.begin(),
                    piece.transformed_vertices.end()
                );
                count += static_cast<uint32_t>(piece.transformed_vertices.size());
            }
            const uint32_t output = scene.placements.empty()
                                        ? 0
                                        : scene.placements.back().output_word +
                                              scene.placements.back().vertex_count * 3;
            scene.placements.push_back({type_vertex, first, count, output});
        }
    }
    return !scene.expected.empty();
}

/// The words the card should write for a vertex the processor placed.
std::array<uint32_t, 3> wanted_words(const FixedVector3& placed, bool floats) {
    if (!floats)
        return {
            std::bit_cast<uint32_t>(placed.x),
            std::bit_cast<uint32_t>(placed.y),
            std::bit_cast<uint32_t>(placed.z)
        };
    // The turned view's floats, as its processor makes them.
    return {
        std::bit_cast<uint32_t>(static_cast<float>(placed.x) / 65536.0F),
        std::bit_cast<uint32_t>(static_cast<float>(placed.y) / 65536.0F),
        std::bit_cast<uint32_t>(-(static_cast<float>(placed.z) / 65536.0F))
    };
}

/// Returns the first vertex the card placed otherwise, or none.
///
/// @return the vertex's number; the scene's vertex count when all agree
std::size_t
first_difference(const Scene& scene, std::span<const uint32_t> output, bool floats) noexcept {
    for (std::size_t index = 0; index < scene.expected.size(); ++index) {
        const auto wanted = wanted_words(scene.expected[index], floats);
        if (output[index * 3] != wanted[0] || output[index * 3 + 1] != wanted[1] ||
            output[index * 3 + 2] != wanted[2])
            return index;
    }
    return scene.expected.size();
}

} // namespace

Full3dCheck run_full_3d_check(SDL_GPUDevice* device, bool forced_failure) {
    const auto start = std::chrono::steady_clock::now();
    Full3dCheck result{};
    const auto finish = [&](std::string failure) {
        result.passed = failure.empty();
        result.failure = std::move(failure);
        result.milliseconds =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                .count();
        return result;
    };
    if (device == nullptr)
        return finish("no graphics device");
    Scene scene;
    if (!build_scene(scene))
        return finish("the test scene could not be built");
    result.vertices = scene.expected.size();
    CardTransformPass pass;
    std::string error;
    if (!pass.open(device, error))
        return finish("the placement could not be made: " + error);
    for (const bool floats : {false, true}) {
        std::vector<uint32_t> output;
        const std::size_t words = scene.expected.size() * 3;
        if (!pass.place(
                scene.type_vertices,
                1,
                scene.records,
                scene.placements,
                floats,
                words,
                output,
                nullptr,
                1,
                error
            ))
            return finish("the card did not place the test scene: " + error);
        if (output.size() != words)
            return finish(
                "the card placed " + std::to_string(output.size() / 3) + " of " +
                std::to_string(scene.expected.size()) + " vertices"
            );
        // A forced failure stands for a card that places one vertex
        // otherwise: the last coordinate's lowest bit.
        if (forced_failure && floats)
            output.back() ^= 1U;
        const std::size_t differing = first_difference(scene, output, floats);
        if (differing != scene.expected.size())
            return finish(
                "vertex " + std::to_string(differing) + " of " +
                std::to_string(scene.expected.size()) + " was placed otherwise than " +
                "the processor placed it, as " + (floats ? "floats" : "16.16 words")
            );
    }
    return finish({});
}

} // namespace oa::app
