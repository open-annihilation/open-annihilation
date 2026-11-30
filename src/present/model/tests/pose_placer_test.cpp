// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model/pose_placer.hpp"

#include "oa/present/model/model_library.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace {

using oa::formats::objects3d::FixedVector3;
using oa::sim::model_runtime::RotationWords;

/// Fails the test with a message when a check does not hold.
void require(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}

bool same_vector(const FixedVector3& a, const FixedVector3& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

int32_t scalar_negate(int32_t value) {
    return std::bit_cast<int32_t>(0U - std::bit_cast<uint32_t>(value));
}

/// A small linear congruential sequence for the placer's random poses.
struct PlacerRandom {
    uint64_t state{0x9e37'79b9'7f4a'7c15ULL};

    uint32_t next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<uint32_t>(state >> 32);
    }

    int32_t between(int32_t low, int32_t high) {
        return low + static_cast<int32_t>(next() % static_cast<uint32_t>(high - low + 1));
    }
};

/// The whole part of a 16.16 word counted in samples, rounded down, as an
/// image's frame takes it.
int64_t whole_samples(int32_t word, uint32_t samples) {
    return (static_cast<int64_t>(word) * samples) >> 16;
}

/// A placed vertex's image row at `samples` a pixel, as an image's frame
/// measures it.
int64_t image_row(const FixedVector3& point, uint32_t samples) {
    return whole_samples(scalar_negate(point.z), samples) - (whole_samples(point.y, samples) >> 1);
}

/// The pose placer places every vertex where rebuild_transforms leaves it,
/// without changing the instance, and the extreme points it gives hold the
/// least and greatest of every value that lies within a direction's slack of
/// its sum, and of an image row it names exactly, over the chosen pieces, in
/// random poses of a model four levels deep with a root-level sibling, boxes
/// whose corners tie, a piece with no vertex, one of a single vertex, one
/// flat, a copy of another that ties with it whole, and pieces moved far
/// enough that their sums could wrap; with the pieces' vertex boxes, without
/// them and with some missing, and with the extreme row's vertex moved onto a
/// whole sample, where the rows' rounding decides.
void check_pose_placer() {
    using oa::present::model::PoseDirection;
    using oa::present::model::PosePlacer;
    constexpr int32_t pixel = 65536;
    PlacerRandom random;
    auto model = std::make_shared<oa::formats::objects3d::Model>();
    // 0 base > 1 turret > 2 sleeve > 3 barrel, 0 > 4 box, and 5 a sibling of
    // the base; 6 empty under the turret, 7 a single vertex under the box, 8
    // flat under the barrel, 9 the box again under the box.
    model->objects.resize(10);
    model->objects[0].first_child = 1;
    model->objects[0].next_sibling = 5;
    model->objects[1].parent = 0;
    model->objects[1].first_child = 2;
    model->objects[1].next_sibling = 4;
    model->objects[2].parent = 1;
    model->objects[2].first_child = 3;
    model->objects[2].next_sibling = 6;
    model->objects[3].parent = 2;
    model->objects[3].first_child = 8;
    model->objects[4].parent = 0;
    model->objects[4].first_child = 7;
    model->objects[6].parent = 1;
    model->objects[7].parent = 4;
    model->objects[7].next_sibling = 9;
    model->objects[8].parent = 3;
    model->objects[9].parent = 4;
    for (std::size_t object = 0; object < model->objects.size(); ++object) {
        auto& source = model->objects[object];
        source.offset_from_parent = {
            random.between(-8 * pixel, 8 * pixel),
            random.between(-8 * pixel, 8 * pixel),
            random.between(-8 * pixel, 8 * pixel)
        };
        if (object == 4 || object == 9) {
            // A box: its corners and the middles of its edges and faces tie
            // on every axis in an unturned pose, and there are more of them
            // than the placer visits without a box.
            for (const int32_t x : {-3 * pixel, 0, 3 * pixel})
                for (const int32_t y : {0, 5 * pixel / 2, 5 * pixel})
                    for (const int32_t z : {-2 * pixel, 0, 2 * pixel})
                        if (x != 0 || y != 5 * pixel / 2 || z != 0)
                            source.vertices.push_back({x, y, z});
            if (object == 9)
                source.offset_from_parent = {};
            continue;
        }
        if (object == 6)
            continue;
        if (object == 7) {
            source.vertices.push_back({4 * pixel, 6 * pixel, -3 * pixel});
            continue;
        }
        const int count = object == 0 ? 120 : 30;
        for (int vertex = 0; vertex < count; ++vertex)
            source.vertices.push_back(
                {random.between(-20 * pixel, 20 * pixel),
                 object == 8 ? 2 * pixel : random.between(-20 * pixel, 20 * pixel),
                 random.between(-20 * pixel, 20 * pixel)}
            );
        // A cluster a few words wide beyond the rest, where turns' rounding
        // decides which point is farthest.
        for (int vertex = 0; vertex < 24; ++vertex)
            source.vertices.push_back(
                {30 * pixel + random.between(-3, 3),
                 -30 * pixel + random.between(-3, 3),
                 30 * pixel + random.between(-3, 3)}
            );
    }
    auto instance = oa::sim::model_runtime::make_instance(model);
    require(instance.root_piece() == 0, "the placer's model has its root first");
    oa::present::model::PreparedModel prepared;
    prepared.model = model.get();
    prepared.objects.resize(model->objects.size());
    for (std::size_t object = 0; object < model->objects.size(); ++object)
        prepared.objects[object].vertex_box =
            oa::present::model::measure_vertex_box(model->objects[object]);
    require(
        !prepared.objects[6].vertex_box.measured && prepared.objects[7].vertex_box.measured &&
            prepared.objects[7].vertex_box.least == prepared.objects[7].vertex_box.greatest,
        "an object's vertex box was measured wrongly"
    );
    // An entry prepared for another model, whose boxes the placer ignores.
    auto other_model = std::make_shared<oa::formats::objects3d::Model>(*model);
    oa::present::model::PreparedModel other = prepared;
    other.model = other_model.get();
    for (auto& object : other.objects)
        object.vertex_box = {{0, 0, 0}, {0, 0, 0}, true};
    const auto turn = [&random] {
        const auto pick = random.next() % 4;
        return pick == 0   ? int16_t{0}
               : pick == 1 ? static_cast<int16_t>(random.between(-4, 4) * 0x2000)
                           : static_cast<int16_t>(random.next());
    };
    PosePlacer placer;
    std::vector<FixedVector3> points;
    std::vector<FixedVector3> placed;
    std::size_t given = 0, chosen_vertices = 0;
    std::size_t boxed_visits = 0, boxed_vertices = 0;
    std::size_t on_whole_samples = 0;
    for (int trial = 0; trial < 3000; ++trial) {
        const bool far = trial % 10 == 9;
        for (auto& piece : instance.pieces()) {
            piece.rotation = {turn(), turn(), turn()};
            const int32_t reach = far ? 0x7fff'0000 : 30 * pixel;
            piece.translation = {
                random.between(-reach, reach),
                random.between(-reach, reach),
                random.between(-reach, reach)
            };
        }
        if (trial % 5 == 2 && !far) {
            // Quarter turns, under which the pieces' boxes are as tight as
            // their vertices along the axes.
            for (auto& piece : instance.pieces())
                piece.rotation = {
                    static_cast<int16_t>(random.next() % 4 * 0x4000),
                    static_cast<int16_t>(random.next() % 4 * 0x4000),
                    static_cast<int16_t>(random.next() % 4 * 0x4000)
                };
        }
        if (trial % 5 == 0) {
            // The box's copy lies on it: their vertices tie whole.
            instance.pieces()[9].rotation = {};
            instance.pieces()[9].translation = {};
        }
        const RotationWords root{turn(), turn(), turn()};
        std::vector<uint8_t> chosen(instance.pieces().size());
        for (auto& choice : chosen)
            choice = random.next() % 3 != 0 ? 1 : 0;
        if (trial % 7 == 0)
            chosen.resize(3);
        const uint32_t samples = 1 + random.next() % 4;
        auto reference = instance;
        reference.rebuild_transforms(root, trial % 2 == 0);
        if (!far && trial % 2 == 1) {
            // The vertex of the least or greatest row is moved, with the
            // whole model, to within a few words of a whole sample on both
            // of its coordinates.
            const bool least = trial % 4 == 1;
            const FixedVector3* extreme = nullptr;
            for (std::size_t piece = 0; piece < chosen.size(); ++piece)
                if (chosen[piece] != 0)
                    for (const auto& point : reference.pieces()[piece].transformed_vertices)
                        if (extreme == nullptr ||
                            (least ? image_row(point, samples) < image_row(*extreme, samples)
                                   : image_row(point, samples) > image_row(*extreme, samples)))
                            extreme = &point;
            if (extreme != nullptr) {
                const auto nearest = [](int32_t word, int32_t step) {
                    return static_cast<int32_t>(std::lround(double(word) / step)) * step;
                };
                auto& moved = instance.pieces()[instance.root_piece()].translation;
                moved.y += nearest(extreme->y, 2 * pixel) + random.between(-2, 2) - extreme->y;
                moved.z += nearest(extreme->z, pixel) + random.between(-2, 2) - extreme->z;
                reference = instance;
                reference.rebuild_transforms(root, trial % 2 == 0);
                ++on_whole_samples;
            }
        }
        const auto before = instance.pieces()[1].transformed_vertices;
        const bool boxes = trial % 4 != 3;
        if (trial % 8 == 5)
            prepared.objects[random.next() % prepared.objects.size()].vertex_box.measured = false;
        placer.reset(instance, root, boxes ? &prepared : trial % 8 == 3 ? &other : nullptr);
        for (uint32_t piece = 0; piece < instance.pieces().size(); ++piece) {
            placer.piece_points(piece, placed);
            const auto& want = reference.pieces()[piece].transformed_vertices;
            require(placed.size() == want.size(), "the placer placed another count of vertices");
            for (std::size_t vertex = 0; vertex < want.size(); ++vertex)
                require(
                    same_vector(placed[vertex], want[vertex]) &&
                        same_vector(
                            placer.point(piece, static_cast<uint32_t>(vertex)), want[vertex]
                        ),
                    "the placer placed a vertex elsewhere than rebuild_transforms"
                );
        }
        // Axes, as detail planning bounds a unit; a projection whose value
        // is rounded down to steps of its slack; the classic picture's row,
        // named or held by its slack alone; an axis whose value lies a whole
        // slack to either side of its sum, a side a vertex.
        const double grid = (random.next() % 5) * 0.5;
        const double aside = (1 + random.next() % 4) * pixel;
        const std::array directions{
            PoseDirection{1, 0, 0, 0},
            PoseDirection{0, 1, 0, 0},
            PoseDirection{0, 0, 1, 0},
            PoseDirection{
                (random.between(-1000, 1000)) / 65536.0,
                (random.between(-1000, 1000)) / 65536.0,
                (random.between(-1000, 1000)) / 65536.0,
                grid
            },
            PoseDirection{
                0,
                -1.0 * samples / 131072,
                -1.0 * samples / 65536,
                1.5,
                trial % 3 != 0 ? samples : 0
            },
            PoseDirection{1, 0, 0, aside}
        };
        const auto side = [](const FixedVector3& point) {
            const uint32_t mixed = std::bit_cast<uint32_t>(point.x) * 2654435761U ^
                                   std::bit_cast<uint32_t>(point.y) * 2246822519U ^
                                   std::bit_cast<uint32_t>(point.z) * 3266489917U;
            return (mixed >> 31) != 0 ? 1.0 : -1.0;
        };
        const auto value = [&](std::size_t kind, const FixedVector3& point) {
            const auto& direction = directions[kind];
            switch (kind) {
            case 0:
                return double(point.x);
            case 1:
                return double(point.y);
            case 2:
                return double(point.z);
            case 3: {
                const double sum =
                    direction.x * point.x + direction.y * point.y + direction.z * point.z;
                return grid == 0 ? sum : std::floor(sum / grid) * grid;
            }
            case 4:
                return double(image_row(point, samples));
            default:
                return point.x + aside * side(point);
            }
        };
        // The row first at times, so that it shares its four with others.
        auto ordered = directions;
        if (trial % 6 == 4)
            std::swap(ordered[0], ordered[4]);
        const auto kinds = 1 + trial % directions.size();
        const auto asked = std::span{ordered}.first(kinds);
        const bool near = placer.extreme_points(chosen, asked, points);
        require(far || near, "the placer found a near pose far");
        given += points.size();
        for (std::size_t asked_kind = 0; asked_kind < kinds; ++asked_kind) {
            const auto kind = trial % 6 == 4 && (asked_kind == 0 || asked_kind == 4)
                                  ? 4 - asked_kind
                                  : asked_kind;
            double least = std::numeric_limits<double>::infinity();
            double greatest = -least;
            std::size_t vertices = 0;
            for (std::size_t piece = 0; piece < chosen.size(); ++piece) {
                if (chosen[piece] == 0)
                    continue;
                for (const auto& point : reference.pieces()[piece].transformed_vertices) {
                    least = std::min(least, value(kind, point));
                    greatest = std::max(greatest, value(kind, point));
                    ++vertices;
                }
            }
            if (asked_kind == 0) {
                chosen_vertices += vertices;
                if (boxes && !far && kinds <= 4) {
                    boxed_visits += placer.visited_vertices();
                    boxed_vertices += vertices;
                }
            }
            double found_least = std::numeric_limits<double>::infinity();
            double found_greatest = -found_least;
            for (const auto& point : points) {
                found_least = std::min(found_least, value(kind, point));
                found_greatest = std::max(found_greatest, value(kind, point));
            }
            require(
                found_least == least && found_greatest == greatest &&
                    (vertices == 0) == points.empty(),
                "the placer's extreme points miss an extreme"
            );
        }
        for (const auto& point : points) {
            bool real = false;
            for (std::size_t piece = 0; piece < chosen.size() && !real; ++piece)
                for (const auto& vertex : reference.pieces()[piece].transformed_vertices)
                    real |= chosen[piece] != 0 && same_vector(vertex, point);
            require(real, "the placer gave a point that is no chosen vertex");
        }
        const auto& after = instance.pieces()[1].transformed_vertices;
        require(
            after.size() == before.size() &&
                std::equal(before.begin(), before.end(), after.begin(), same_vector),
            "the placer changed the instance"
        );
        for (std::size_t object = 0; object < model->objects.size(); ++object)
            prepared.objects[object].vertex_box.measured = !model->objects[object].vertices.empty();
    }
    std::cout << "pose placer: " << given << " of " << chosen_vertices << " vertices given, "
              << boxed_visits << " of " << boxed_vertices << " visited with boxes, "
              << on_whole_samples << " rows on whole samples\n";
    // Most vertices are never placed exactly, and the boxes pass over many.
    require(given * 3 < chosen_vertices, "the placer placed most vertices exactly");
    require(boxed_visits * 10 < boxed_vertices * 9, "the boxes passed over few vertices");
}

} // namespace

int main() {
    try {
        check_pose_placer();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "pose placer: ok\n";
    return 0;
}
