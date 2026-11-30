// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model/pose_placer.hpp"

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

/// The pose placer places every vertex where rebuild_transforms leaves it,
/// without changing the instance, and the extreme points it gives hold the
/// least and greatest of every value that lies within a direction's slack of
/// its sum, over the chosen pieces, in random poses of a model four levels
/// deep with a root-level sibling, boxes whose corners tie, and pieces moved
/// far enough that their sums could wrap.
void check_pose_placer() {
    using oa::present::model::PoseDirection;
    using oa::present::model::PosePlacer;
    constexpr int32_t pixel = 65536;
    PlacerRandom random;
    auto model = std::make_shared<oa::formats::objects3d::Model>();
    // 0 base > 1 turret > 2 sleeve > 3 barrel, 0 > 4 box, and 5 a sibling of the base.
    model->objects.resize(6);
    model->objects[0].first_child = 1;
    model->objects[0].next_sibling = 5;
    model->objects[1].parent = 0;
    model->objects[1].first_child = 2;
    model->objects[1].next_sibling = 4;
    model->objects[2].parent = 1;
    model->objects[2].first_child = 3;
    model->objects[3].parent = 2;
    model->objects[4].parent = 0;
    for (std::size_t object = 0; object < model->objects.size(); ++object) {
        auto& source = model->objects[object];
        source.offset_from_parent = {
            random.between(-8 * pixel, 8 * pixel),
            random.between(-8 * pixel, 8 * pixel),
            random.between(-8 * pixel, 8 * pixel)
        };
        if (object == 4) {
            // A box: its corners tie on every axis in an unturned pose.
            for (const int32_t x : {-3 * pixel, 3 * pixel})
                for (const int32_t y : {0, 5 * pixel})
                    for (const int32_t z : {-2 * pixel, 2 * pixel})
                        source.vertices.push_back({x, y, z});
            continue;
        }
        const int count = object == 0 ? 120 : 30;
        for (int vertex = 0; vertex < count; ++vertex)
            source.vertices.push_back(
                {random.between(-20 * pixel, 20 * pixel),
                 random.between(-20 * pixel, 20 * pixel),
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
        const RotationWords root{turn(), turn(), turn()};
        auto reference = instance;
        reference.rebuild_transforms(root, trial % 2 == 0);
        const auto before = instance.pieces()[1].transformed_vertices;
        placer.reset(instance, root);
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
        // is rounded down to steps of its slack; the classic picture's row.
        const double grid = (random.next() % 5) * 0.5;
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
            PoseDirection{0, -1.0 / 131072, -1.0 / 65536, 1.5}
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
            default:
                return double((scalar_negate(point.z) >> 16) - ((point.y >> 16) >> 1));
            }
        };
        std::vector<uint8_t> chosen(instance.pieces().size());
        for (auto& choice : chosen)
            choice = random.next() % 3 != 0 ? 1 : 0;
        if (trial % 7 == 0)
            chosen.resize(3);
        const auto kinds = 1 + trial % directions.size();
        const auto asked = std::span{directions}.first(kinds);
        const bool near = placer.extreme_points(chosen, asked, points);
        require(far || near, "the placer found a near pose far");
        given += points.size();
        for (std::size_t kind = 0; kind < kinds; ++kind) {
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
            if (kind == 0)
                chosen_vertices += vertices;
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
    }
    // Most vertices are never placed exactly.
    require(given * 3 < chosen_vertices, "the placer placed most vertices exactly");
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
