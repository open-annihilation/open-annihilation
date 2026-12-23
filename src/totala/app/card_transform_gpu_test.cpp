// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The card's piece transforms on a real graphics card against the model
// runtime's: every vertex of synthetic piece chains in random poses placed
// by the compute pass from their built poses, after the pose has moved on,
// and compared, bit for bit, with rebuild_transforms, as 16.16 words and as
// the turned view's floats, types added to those the card keeps included;
// with --data, every 3DO model of the installed game in random poses, and
// the time the card and the processor take to place as many vertices as a
// 10,000-unit and a 40,000-unit battle draw. No device skips.

#include "card_transform_gpu.hpp"
#include "full_3d_check.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/present/gpu_world/card_rotation.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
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

/// A batch of instances as one frame would hand them to the card: the
/// types' vertices, the instances' records and placements, and where
/// rebuild_transforms placed each vertex, in output order.
struct Batch {
    std::vector<uint32_t> type_vertices;
    std::vector<uint32_t> records;
    std::vector<oa::app::CardPlacement> placements;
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

/// Adds a type's vertices to a batch; returns its first vertex.
uint32_t add_type(const Instance& instance, Batch& batch) {
    const auto first =
        static_cast<uint32_t>(batch.type_vertices.size() / gpu::card_type_vertex_words);
    gpu::card_type_vertices(instance, batch.type_vertices);
    return first;
}

/// Adds an instance, whose transforms are built, to a batch, placed from its
/// built pose.
void add_instance(const Instance& instance, uint32_t type_vertex, Batch& batch) {
    const auto first = static_cast<uint32_t>(batch.records.size() / gpu::card_piece_words);
    const bool built = gpu::card_built_piece_records(instance, first, batch.records);
    OA_CHECK(built);
    uint32_t count = 0;
    for (const auto& piece : instance.pieces()) {
        batch.expected.insert(
            batch.expected.end(),
            piece.transformed_vertices.begin(),
            piece.transformed_vertices.end()
        );
        count += static_cast<uint32_t>(piece.transformed_vertices.size());
    }
    const uint32_t output = batch.placements.empty() ? 0
                                                     : batch.placements.back().output_word +
                                                           batch.placements.back().vertex_count * 3;
    batch.placements.push_back({type_vertex, first, count, output});
}

/// The output words a batch fills.
std::size_t output_words(const Batch& batch) {
    return batch.expected.size() * 3;
}

/// The turned view's float of a 16.16 coordinate, as its processor makes it.
uint32_t turned_float(int32_t coordinate) {
    return std::bit_cast<uint32_t>(static_cast<float>(coordinate) / 65536.0F);
}

std::size_t differences(const Batch& batch, const std::vector<uint32_t>& output, bool floats) {
    if (output.size() != output_words(batch))
        return batch.expected.size();
    std::size_t wrong = 0;
    for (std::size_t index = 0; index < batch.expected.size(); ++index) {
        const FixedVector3& processor = batch.expected[index];
        const std::array<uint32_t, 3> wanted =
            floats ? std::array<uint32_t, 3>{turned_float(processor.x),
                                             turned_float(processor.y),
                                             std::bit_cast<uint32_t>(
                                                 -(static_cast<float>(processor.z) / 65536.0F)
                                             )}
                   : std::array<uint32_t, 3>{std::bit_cast<uint32_t>(processor.x),
                                             std::bit_cast<uint32_t>(processor.y),
                                             std::bit_cast<uint32_t>(processor.z)};
        const uint32_t* card = &output[index * 3];
        if (card[0] == wanted[0] && card[1] == wanted[1] && card[2] == wanted[2])
            continue;
        if (wrong++ < 10)
            std::fprintf(
                stderr,
                "vertex %zu: card %08x %08x %08x, processor %08x %08x %08x\n",
                index,
                card[0],
                card[1],
                card[2],
                wanted[0],
                wanted[1],
                wanted[2]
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
        const uint32_t type_vertex = add_type(instance, batch);
        for (int pose = 0; pose < 4; ++pose) {
            const RotationWords root = random_pose(instance, random);
            instance.rebuild_transforms(root, (pose & 1) != 0);
            // The pose moves on without a rebuild: the card places what the
            // transforms were built from.
            random_pose(instance, random);
            add_instance(instance, type_vertex, batch);
        }
    }
    for (const bool floats : {false, true}) {
        std::vector<uint32_t> output;
        std::string error;
        const bool ok = pass.place(
            batch.type_vertices,
            1,
            batch.records,
            batch.placements,
            floats,
            output_words(batch),
            output,
            nullptr,
            1,
            error
        );
        if (!ok)
            std::fprintf(stderr, "%s\n", error.c_str());
        OA_CHECK(ok);
        const std::size_t wrong = differences(batch, output, floats);
        std::printf(
            "card transform: %zu synthetic vertices on the card as %s, %zu differ\n",
            batch.expected.size(),
            floats ? "the turned view's floats" : "16.16 words",
            wrong
        );
        OA_CHECK(!batch.expected.empty() && wrong == 0);
    }
}

/// Types added to a revision the card holds go up alone and place as
/// exactly as those it held: a batch, then the batch with more types and
/// their instances under the same revision, then a shorter list under a new
/// one, which goes up whole.
void added_types(CardTransformPass& pass) {
    std::mt19937_64 random(0x7a9e5ULL);
    Batch batch;
    const auto add = [&](int types) {
        for (int trial = 0; trial < types; ++trial) {
            Instance instance = oa::sim::model_runtime::make_instance(chain_model(random));
            const uint32_t type_vertex = add_type(instance, batch);
            for (int pose = 0; pose < 3; ++pose) {
                instance.rebuild_transforms(random_pose(instance, random));
                add_instance(instance, type_vertex, batch);
            }
        }
    };
    const auto placed = [&](uint64_t revision, const char* what) {
        std::vector<uint32_t> output;
        std::string error;
        const bool ok = pass.place(
            batch.type_vertices,
            revision,
            batch.records,
            batch.placements,
            true,
            output_words(batch),
            output,
            nullptr,
            1,
            error
        );
        if (!ok)
            std::fprintf(stderr, "%s\n", error.c_str());
        OA_CHECK(ok);
        const std::size_t wrong = differences(batch, output, true);
        std::printf(
            "card transform: %zu vertices %s, %zu differ\n", batch.expected.size(), what, wrong
        );
        OA_CHECK(!batch.expected.empty() && wrong == 0);
        return pass.upload_bytes();
    };
    OA_CHECK(pass.ready());
    add(20);
    const std::size_t whole = placed(7, "of types sent whole");
    const std::size_t first_types = batch.type_vertices.size();
    add(20);
    const std::size_t added = placed(7, "with types added to those kept");
    // Only the added types' vertices went up with the records and placements.
    const std::size_t records_and_placements =
        batch.records.size() * sizeof(uint32_t) +
        (oa::app::card_placement_header_words +
         batch.placements.size() * oa::app::card_placement_words) *
            sizeof(uint32_t);
    OA_CHECK(
        added ==
        records_and_placements + (batch.type_vertices.size() - first_types) * sizeof(uint32_t)
    );
    OA_CHECK(whole > 0);
    batch = {};
    add(5);
    placed(8, "of a new revision's types");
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
        const uint32_t type_vertex = add_type(instance, batch);
        instance.rebuild_transforms();
        add_instance(instance, type_vertex, batch);
        for (int pose = 0; pose < 6; ++pose) {
            const RotationWords root = random_pose(instance, random);
            instance.rebuild_transforms(root, (pose & 1) != 0);
            add_instance(instance, type_vertex, batch);
        }
        instances.push_back(std::move(instance));
    }
    return instances;
}

/// Repeats a batch's instances, sharing its types, to exactly `count`
/// vertices; the last copy's records stay whole.
Batch grown(const Batch& batch, std::size_t count) {
    Batch big;
    big.type_vertices = batch.type_vertices;
    const auto pieces = static_cast<uint32_t>(batch.records.size() / gpu::card_piece_words);
    for (uint32_t copy = 0; big.expected.size() < count; ++copy) {
        const uint32_t shift = copy * pieces;
        for (std::size_t at = 0; at < batch.records.size(); at += gpu::card_piece_words) {
            big.records.insert(
                big.records.end(),
                batch.records.begin() + static_cast<std::ptrdiff_t>(at),
                batch.records.begin() + static_cast<std::ptrdiff_t>(at + gpu::card_piece_words)
            );
            uint32_t& parent = big.records[big.records.size() - gpu::card_piece_words];
            if (parent != gpu::card_no_piece)
                parent += shift;
        }
        std::size_t expected_at = 0;
        for (const auto& placement : batch.placements) {
            if (big.expected.size() >= count)
                break;
            const uint32_t output =
                big.placements.empty()
                    ? 0
                    : big.placements.back().output_word + big.placements.back().vertex_count * 3;
            const uint32_t kept = static_cast<uint32_t>(
                std::min<std::size_t>(placement.vertex_count, count - big.expected.size())
            );
            big.placements.push_back(
                {placement.type_vertex, placement.record + shift, kept, output}
            );
            big.expected.insert(
                big.expected.end(),
                batch.expected.begin() + static_cast<std::ptrdiff_t>(expected_at),
                batch.expected.begin() + static_cast<std::ptrdiff_t>(expected_at + kept)
            );
            expected_at += placement.vertex_count;
        }
    }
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
    std::vector<uint32_t> output;
    std::string error;
    oa::app::CardTransformTimes once;
    oa::app::CardTransformTimes many;
    constexpr uint32_t repeats = 11;
    const auto place = [&](oa::app::CardTransformTimes* times, uint32_t passes) {
        return pass.place(
            big.type_vertices,
            1,
            big.records,
            big.placements,
            true,
            output_words(big),
            output,
            times,
            passes,
            error
        );
    };
    // The first placement makes the buffers; the timed ones reuse them.
    const bool ok = place(nullptr, 1) && place(&once, 1) && place(&many, repeats);
    if (!ok)
        std::fprintf(stderr, "%s\n", error.c_str());
    OA_CHECK(ok);
    const std::size_t wrong = differences(big, output, true);
    OA_CHECK(wrong == 0);
    const double pass_ms = (many.card_ms - once.card_ms) / (repeats - 1);

    const std::vector<uint32_t> table = gpu::card_angle_table();
    std::size_t twin_wrong = 0;
    std::size_t at = 0;
    const auto started = std::chrono::steady_clock::now();
    for (const auto& placement : big.placements)
        for (uint32_t local = 0; local < placement.vertex_count; ++local, ++at) {
            const uint32_t* vertex =
                &big.type_vertices[(placement.type_vertex + local) * gpu::card_type_vertex_words];
            const FixedVector3 point = gpu::card_place_point(
                table,
                big.records,
                placement.record + vertex[0],
                {std::bit_cast<int32_t>(vertex[1]),
                 std::bit_cast<int32_t>(vertex[2]),
                 std::bit_cast<int32_t>(vertex[3])}
            );
            const FixedVector3& processor = big.expected[at];
            twin_wrong +=
                point.x == processor.x && point.y == processor.y && point.z == processor.z ? 0 : 1;
        }
    const double twin_ms = milliseconds_since(started);
    OA_CHECK(twin_wrong == 0);
    std::printf(
        "card transform: %s: %zu vertices, %zu instances, %zu pieces, %zu differ; card pass "
        "%.2f ms (records and placements %.2f ms to write, one pass with copies and read-back "
        "%.2f ms, read-out %.2f ms); processor's twin on one thread %.1f ms\n",
        name,
        big.expected.size(),
        big.placements.size(),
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
    for (const bool floats : {false, true}) {
        std::vector<uint32_t> output;
        std::string error;
        const bool ok = pass.place(
            batch.type_vertices,
            1,
            batch.records,
            batch.placements,
            floats,
            output_words(batch),
            output,
            nullptr,
            1,
            error
        );
        if (!ok)
            std::fprintf(stderr, "%s\n", error.c_str());
        OA_CHECK(ok);
        const std::size_t wrong = differences(batch, output, floats);
        std::printf(
            "card transform: %zu models, %zu vertices on the card as %s, %zu differ\n",
            instances.size(),
            batch.expected.size(),
            floats ? "the turned view's floats" : "16.16 words",
            wrong
        );
        OA_CHECK(instances.size() > 100 && wrong == 0);
    }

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

/// Full 3D's self-check passes on the card, quickly, and fails when a
/// vertex is placed otherwise.
void full_3d_self_check(SDL_GPUDevice* device) {
    const oa::app::Full3dCheck passed = oa::app::run_full_3d_check(device, false);
    std::printf(
        "full 3d self-check: %zu vertices in %.1f ms: %s\n",
        passed.vertices,
        passed.milliseconds,
        passed.passed ? "passed" : passed.failure.c_str()
    );
    OA_CHECK(passed.passed && passed.failure.empty() && passed.vertices > 0);
    const oa::app::Full3dCheck forced = oa::app::run_full_3d_check(device, true);
    std::printf("full 3d self-check forced to fail: %s\n", forced.failure.c_str());
    OA_CHECK(!forced.passed && !forced.failure.empty());
    OA_CHECK(!oa::app::run_full_3d_check(nullptr, false).passed);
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
                added_types(pass);
                full_3d_self_check(device);
            }
        }
    }
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
    return oa::test::check_exit_status();
}
