// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/placement_tools/move_formation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace oa::ui::move_formation {
namespace {

double squared_distance(const Place& a, const Place& b) noexcept {
    const double dx = a.x - b.x;
    const double dz = a.z - b.z;
    return dx * dx + dz * dz;
}

/// Ranks the places by how far along a direction each lies; equal ones keep
/// their order.
std::vector<std::size_t> rank_along(std::span<const Place> places, double along_x, double along_z) {
    std::vector<std::size_t> order(places.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(order, {}, [&](std::size_t index) {
        return places[index].x * along_x + places[index].z * along_z;
    });
    return order;
}

/// Matches units to places for the least total cost, by the shortest
/// augmenting path from each unit in turn (the Hungarian method).
std::vector<std::size_t>
match_least_walk(std::span<const Place> units, std::span<const Place> places) {
    constexpr double unreached = std::numeric_limits<double>::infinity();
    const std::size_t count = units.size();
    // Row and column 0 are the method's own start; units and places count from 1.
    std::vector<double> unit_price(count + 1);
    std::vector<double> place_price(count + 1);
    std::vector<std::size_t> taken_by(count + 1);
    std::vector<std::size_t> came_from(count + 1);
    for (std::size_t unit = 1; unit <= count; ++unit) {
        taken_by[0] = unit;
        std::size_t place = 0;
        std::vector<double> least(count + 1, unreached);
        std::vector<bool> visited(count + 1);
        do {
            visited[place] = true;
            const std::size_t holder = taken_by[place];
            double step = unreached;
            std::size_t next = 0;
            for (std::size_t other = 1; other <= count; ++other) {
                if (visited[other])
                    continue;
                const double cost = squared_distance(units[holder - 1], places[other - 1]) -
                                    unit_price[holder] - place_price[other];
                if (cost < least[other]) {
                    least[other] = cost;
                    came_from[other] = place;
                }
                if (least[other] < step) {
                    step = least[other];
                    next = other;
                }
            }
            for (std::size_t other = 0; other <= count; ++other) {
                if (visited[other]) {
                    unit_price[taken_by[other]] += step;
                    place_price[other] -= step;
                } else {
                    least[other] -= step;
                }
            }
            place = next;
        } while (taken_by[place] != 0);
        while (place != 0) {
            const std::size_t previous = came_from[place];
            taken_by[place] = taken_by[previous];
            place = previous;
        }
    }
    std::vector<std::size_t> result(count);
    for (std::size_t place = 1; place <= count; ++place)
        result[taken_by[place] - 1] = place - 1;
    return result;
}

} // namespace

std::vector<Place> spread_along(std::span<const Place> line, std::size_t count) {
    std::vector<Place> places;
    if (line.empty() || count == 0)
        return places;
    places.reserve(count);
    double length = 0;
    for (std::size_t i = 1; i < line.size(); ++i)
        length += std::sqrt(squared_distance(line[i - 1], line[i]));
    const double step = count > 1 ? length / static_cast<double>(count - 1) : 0;
    std::size_t segment = 1;
    double passed = 0; // length of the segments before this one
    for (std::size_t i = 0; i + 1 < count; ++i) {
        const double wanted = step * static_cast<double>(i);
        double span = 0;
        while (segment < line.size()) {
            span = std::sqrt(squared_distance(line[segment - 1], line[segment]));
            if (passed + span >= wanted && span > 0)
                break;
            passed += span;
            ++segment;
        }
        if (segment >= line.size()) {
            places.push_back(line.back());
            continue;
        }
        const double share = (wanted - passed) / span;
        const Place& from = line[segment - 1];
        const Place& to = line[segment];
        places.push_back({from.x + (to.x - from.x) * share, from.z + (to.z - from.z) * share});
    }
    places.push_back(count > 1 ? line.back() : line.front());
    return places;
}

std::vector<std::size_t> share_places(std::span<const Place> units, std::span<const Place> places) {
    if (units.size() != places.size() || units.empty())
        return {};
    if (units.size() <= matched_units_limit)
        return match_least_walk(units, places);
    const double along_x = places.back().x - places.front().x;
    const double along_z = places.back().z - places.front().z;
    const auto standing = rank_along(units, along_x, along_z);
    const auto wanted = rank_along(places, along_x, along_z);
    std::vector<std::size_t> result(units.size());
    for (std::size_t rank = 0; rank < standing.size(); ++rank)
        result[standing[rank]] = wanted[rank];
    return result;
}

} // namespace oa::ui::move_formation
