// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The card's piece transforms on a real graphics card against the model
// runtime's: every vertex of synthetic piece chains in random poses placed
// by the compute pass and compared, bit for bit, with rebuild_transforms;
// with --data, every 3DO model of the installed game in random poses, and
// the time the card and the processor take to place as many vertices as a
// 10,000-unit and a 40,000-unit battle draw. No device skips.

#include "card_transform_gpu.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/present/gpu_world/card_rotation.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace {

namespace gpu = oa::present::gpu_world;
using oa::app::CardTransformPass;
using oa::formats::objects3d::FixedVector3;
using oa::formats::objects3d::Model;
using oa::formats::objects3d::Object;
using oa::sim::model_runtime::Instance;
using oa::sim::model_runtime::RotationWords;

constexpr int skipped = 77;

/// A batch of instances as one frame would hand them to the card: their
/// pieces' records, their vertices and where rebuild_transforms placed them.
struct Batch {
    std::vector<uint32_t> records;
    std::vector<uint32_t> vertices;
    std::vector<FixedVector3> expected;
};

int32_t random_coordinate(std::mt19937_64& random) {
    const auto length = static_cast<uint32_t>(random() % 33);
    uint32_t value = static_cast<uint32_t>(random());
    value = length == 0 ? 0U : (length == 32 ? value : value & ((1U << length) - 1));
    return std::bit_cast<int32_t>((random() & 1U) != 0 ? 0U - value : value);
}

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

/// Adds an instance in its current pose to a batch.
void add_instance(Instance& instance, RotationWords root, bool checked, Batch& batch) {
    instance.rebuild_transforms(root, checked);
    const auto first = static_cast<uint32_t>(batch.records.size() / gpu::card_piece_words);
    gpu::card_piece_records(instance, root, first, batch.records);
    const auto& model = instance.model_handle();
    for (uint32_t index = 0; index < instance.pieces().size(); ++index) {
        const auto& piece = instance.pieces()[index];
        const auto& object = model->objects[piece.object_index];
        for (std::size_t vertex = 0; vertex < object.vertices.size(); ++vertex) {
            const auto& loaded = object.vertices[vertex];
            batch.vertices.push_back(first + index);
            batch.vertices.push_back(0U - std::bit_cast<uint32_t>(loaded.x));
            batch.vertices.push_back(std::bit_cast<uint32_t>(loaded.y));
            batch.vertices.push_back(0U - std::bit_cast<uint32_t>(loaded.z));
            batch.expected.push_back(piece.transformed_vertices[vertex]);
        }
    }
}

std::size_t differences(const Batch& batch, const std::vector<FixedVector3>& placed) {
    if (placed.size() != batch.expected.size())
        return batch.expected.size();
    std::size_t wrong = 0;
    for (std::size_t index = 0; index < placed.size(); ++index) {
        const FixedVector3& card = placed[index];
        const FixedVector3& processor = batch.expected[index];
        if (card.x == processor.x && card.y == processor.y && card.z == processor.z)
            continue;
        if (wrong++ < 10)
            std::fprintf(
                stderr,
                "vertex %zu: card (%d, %d, %d), processor (%d, %d, %d)\n",
                index,
                card.x,
                card.y,
                card.z,
                processor.x,
                processor.y,
                processor.z
            );
    }
    return wrong;
}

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

void synthetic_chains(CardTransformPass& pass) {
    std::mt19937_64 random(0xca4d9403ULL);
    Batch batch;
    for (int trial = 0; trial < 500; ++trial) {
        Instance instance = oa::sim::model_runtime::make_instance(chain_model(random));
        OA_CHECK(!instance.pieces().empty());
        if (instance.pieces().empty())
            return;
        for (int pose = 0; pose < 4; ++pose) {
            const RotationWords root = random_pose(instance, random);
            add_instance(instance, root, (pose & 1) != 0, batch);
        }
    }
    std::vector<FixedVector3> placed;
    std::string error;
    const bool ok = pass.place(batch.records, batch.vertices, placed, nullptr, 1, error);
    if (!ok)
        std::fprintf(stderr, "%s\n", error.c_str());
    OA_CHECK(ok);
    const std::size_t wrong = differences(batch, placed);
    std::printf(
        "card transform: %zu synthetic vertices on the card, %zu differ\n", placed.size(), wrong
    );
    OA_CHECK(!placed.empty() && wrong == 0);
}

/// Every 3DO model of the installed game, each at rest and in six random
/// poses.
std::vector<Instance> installed_instances(oa::AssetStore& assets, Batch& batch) {
    std::mt19937_64 random(0x3d0c0deULL);
    std::vector<Instance> instances;
    for (const std::string& path : assets.list_effective_in_mount_order("objects3d", ".3do")) {
        const auto bytes = assets.load_file_contents(path);
        if (!bytes || bytes->empty())
            continue;
        auto loaded = oa::formats::objects3d::load_3do(std::as_bytes(std::span(*bytes)));
        if (!loaded.ok())
            continue;
        auto model = std::make_shared<const Model>(std::move(*loaded.value));
        Instance instance = oa::sim::model_runtime::make_instance(model);
        if (instance.pieces().empty())
            continue;
        add_instance(instance, {}, false, batch);
        for (int pose = 0; pose < 6; ++pose) {
            const RotationWords root = random_pose(instance, random);
            add_instance(instance, root, (pose & 1) != 0, batch);
        }
        instances.push_back(std::move(instance));
    }
    return instances;
}

/// Repeats a batch, its records whole, to exactly `count` vertices.
Batch grown(const Batch& batch, std::size_t count) {
    Batch big;
    const auto pieces = static_cast<uint32_t>(batch.records.size() / gpu::card_piece_words);
    for (uint32_t copy = 0; big.expected.size() < count; ++copy) {
        const uint32_t shift = copy * pieces;
        for (std::size_t at = 0; at < batch.records.size(); at += gpu::card_piece_words) {
            big.records.insert(
                big.records.end(),
                batch.records.begin() + at,
                batch.records.begin() + at + gpu::card_piece_words
            );
            uint32_t& parent = big.records[big.records.size() - gpu::card_piece_words];
            if (parent != gpu::card_no_piece)
                parent += shift;
        }
        for (std::size_t at = 0; at < batch.vertices.size(); at += oa::app::card_vertex_words) {
            big.vertices.push_back(batch.vertices[at] + shift);
            big.vertices.insert(
                big.vertices.end(),
                batch.vertices.begin() + at + 1,
                batch.vertices.begin() + at + oa::app::card_vertex_words
            );
        }
        big.expected.insert(big.expected.end(), batch.expected.begin(), batch.expected.end());
    }
    // The last copy's records stay whole; its vertices stop at the count.
    big.vertices.resize(count * oa::app::card_vertex_words);
    big.expected.resize(count);
    return big;
}

double milliseconds_since(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
        .count();
}

/// The card's time a pass over a battle's worth of vertices, against the
/// processor's twin of the same arithmetic on one thread.
void time_battle(CardTransformPass& pass, const Batch& batch, std::size_t count, const char* name) {
    const Batch big = grown(batch, count);
    std::vector<FixedVector3> placed;
    std::string error;
    oa::app::CardTransformTimes once;
    oa::app::CardTransformTimes many;
    constexpr uint32_t repeats = 11;
    // The first placement makes the buffers; the timed ones reuse them.
    bool ok = pass.place(big.records, big.vertices, placed, nullptr, 1, error) &&
              pass.place(big.records, big.vertices, placed, &once, 1, error) &&
              pass.place(big.records, big.vertices, placed, &many, repeats, error);
    if (!ok)
        std::fprintf(stderr, "%s\n", error.c_str());
    OA_CHECK(ok);
    const std::size_t wrong = differences(big, placed);
    OA_CHECK(wrong == 0);
    const double pass_ms = (many.card_ms - once.card_ms) / (repeats - 1);

    const std::vector<uint32_t> table = gpu::card_angle_table();
    std::size_t twin_wrong = 0;
    const auto started = std::chrono::steady_clock::now();
    for (std::size_t index = 0; index < big.expected.size(); ++index) {
        const uint32_t* item = &big.vertices[index * oa::app::card_vertex_words];
        const FixedVector3 point = gpu::card_place_point(
            table,
            big.records,
            item[0],
            {std::bit_cast<int32_t>(item[1]),
             std::bit_cast<int32_t>(item[2]),
             std::bit_cast<int32_t>(item[3])}
        );
        const FixedVector3& processor = big.expected[index];
        twin_wrong +=
            point.x == processor.x && point.y == processor.y && point.z == processor.z ? 0 : 1;
    }
    const double twin_ms = milliseconds_since(started);
    OA_CHECK(twin_wrong == 0);
    std::printf(
        "card transform: %s: %zu vertices, %zu pieces, %zu differ; card pass %.2f ms (upload "
        "%.2f ms, one pass with copies and read-back %.2f ms, read-out %.2f ms); "
        "processor's twin on one thread %.1f ms\n",
        name,
        big.expected.size(),
        big.records.size() / gpu::card_piece_words,
        wrong,
        pass_ms,
        once.upload_ms,
        once.card_ms,
        once.readback_ms,
        twin_ms
    );
}

void installed_models(CardTransformPass& pass, oa::AssetStore& assets) {
    Batch batch;
    std::vector<Instance> instances = installed_instances(assets, batch);
    std::vector<FixedVector3> placed;
    std::string error;
    const bool ok = pass.place(batch.records, batch.vertices, placed, nullptr, 1, error);
    if (!ok)
        std::fprintf(stderr, "%s\n", error.c_str());
    OA_CHECK(ok);
    const std::size_t wrong = differences(batch, placed);
    std::printf(
        "card transform: %zu models, %zu vertices on the card, %zu differ\n",
        instances.size(),
        placed.size(),
        wrong
    );
    OA_CHECK(instances.size() > 100 && wrong == 0);

    // What the processor's rebuild_transforms takes over the same models in
    // a turned pose, the work the card is to take over.
    std::mt19937_64 random(0x71e5ULL);
    std::vector<RotationWords> roots;
    for (Instance& instance : instances)
        roots.push_back(random_pose(instance, random));
    std::size_t vertices = 0;
    const auto started = std::chrono::steady_clock::now();
    for (std::size_t index = 0; index < instances.size(); ++index) {
        instances[index].rebuild_transforms(roots[index], true);
        for (const auto& piece : instances[index].pieces())
            vertices += piece.transformed_vertices.size();
    }
    const double rebuild_ms = milliseconds_since(started);
    std::printf(
        "card transform: rebuild_transforms on one thread: %zu vertices in %.1f ms, %.1f ns a "
        "vertex\n",
        vertices,
        rebuild_ms,
        vertices == 0 ? 0.0 : rebuild_ms * 1e6 / static_cast<double>(vertices)
    );

    // 830,000 vertices is what the 10,000-unit battle draws a frame at about
    // 6,690 units in view; four times as many stands for a 40,000-unit one.
    time_battle(pass, batch, 830'000, "10,000-unit battle");
    time_battle(pass, batch, 3'320'000, "40,000-unit battle");
}

} // namespace

int main(int argc, char** argv) {
    const bool data = oa::test::game_data_requested(argc, argv);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("SKIP: card transform video initialization: %s\n", SDL_GetError());
        return skipped;
    }
    SDL_GPUDevice* device =
        SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
    if (device == nullptr) {
        std::printf("SKIP: card transform: no graphics device: %s\n", SDL_GetError());
        SDL_Quit();
        return skipped;
    }
    std::printf("card transform: device %s\n", SDL_GetGPUDeviceDriver(device));
    {
        CardTransformPass pass;
        std::string error;
        const bool opened = pass.open(device, error);
        if (!opened)
            std::fprintf(stderr, "%s\n", error.c_str());
        OA_CHECK(opened);
        if (opened) {
            if (data) {
                oa::AssetStore assets = oa::test::require_game_assets("the installed 3DO models");
                installed_models(pass, assets);
            } else {
                synthetic_chains(pass);
            }
        }
    }
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
    return oa::test::check_exit_status();
}
