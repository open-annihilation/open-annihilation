// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model/pose_placer.hpp"

#include <algorithm>
#include <bit>
#include <cfenv>
#include <cfloat>
#include <cmath>
#include <limits>

namespace oa::present::model {

namespace {
// How far a turn that rounds can move a rough placement from the exact one,
// in 16.16 words: each of the two coordinates it turns rounds to an integer
// at most one away, whatever the rounding mode, and the turns after it keep
// that distance.
constexpr double turn_rounding_reach = 1.5;
// Room for the rough placement's own double roundings, in 16.16 words.
constexpr double rough_rounding_reach = 0.25;
// A distance from the origin, in 16.16 words, inside which no sum or turn of
// a placement keeps only its low 32 bits.
constexpr double unwrapped_reach = 1073741824.0;
// No exact points for a piece (PosePlacer::exact_from_).
constexpr uint32_t no_exact_points = 0xffff'ffffU;

/// Multiplies two 3 by 3 matrices kept row by row.
std::array<double, 9> multiply(const std::array<double, 9>& a, const std::array<double, 9>& b) {
    std::array<double, 9> product{};
    for (std::size_t row = 0; row < 3; ++row)
        for (std::size_t column = 0; column < 3; ++column)
            product[row * 3 + column] = a[row * 3] * b[column] + a[row * 3 + 1] * b[3 + column] +
                                        a[row * 3 + 2] * b[6 + column];
    return product;
}

/// Returns the matrix of a piece's turns, xy, yz, then xz, as rotate_pair
/// turns a pair without rounding: first * cos - second * sin and
/// first * sin + second * cos.
std::array<double, 9>
turn_matrix(const std::array<base::game_math::PreparedIntegerRotation, 3>& turns) {
    const double c_xy = turns[0].cosine, s_xy = turns[0].sine;
    const double c_yz = turns[1].cosine, s_yz = turns[1].sine;
    const double c_xz = turns[2].cosine, s_xz = turns[2].sine;
    const std::array<double, 9> xy{c_xy, -s_xy, 0, s_xy, c_xy, 0, 0, 0, 1};
    const std::array<double, 9> yz{1, 0, 0, 0, c_yz, -s_yz, 0, s_yz, c_yz};
    const std::array<double, 9> xz{c_xz, 0, -s_xz, 0, 1, 0, s_xz, 0, c_xz};
    return multiply(xz, multiply(yz, xy));
}

// A coordinate outside 32 bits keeps its low 32 bits.
int32_t low32(int64_t value) noexcept {
    return std::bit_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(value)));
}

// The negation wraps: -2^31 stays -2^31.
int32_t negate(int32_t value) noexcept {
    return std::bit_cast<int32_t>(0U - std::bit_cast<uint32_t>(value));
}

/// Turns a pair by a prepared angle as rebuild_transforms does: unchanged
/// for a zero angle or a zero pair, else rounded and kept to 32 bits.
void rotate_pair(int32_t& a, int32_t& b, const base::game_math::PreparedIntegerRotation& rotation) {
    if (rotation.angle == 0 || (a == 0 && b == 0))
        return;
    const auto rotated = base::game_math::rotate_pair_rounded(a, b, rotation);
    a = low32(rotated.first);
    b = low32(rotated.second);
}

/// Turns a point by a piece's prepared turns, xy, yz then xz, and moves it
/// by the piece's offset from its parent and script translation, into the
/// parent's space, as rebuild_transforms does.
void place_in_parent(
    formats::objects3d::FixedVector3& point,
    const std::array<base::game_math::PreparedIntegerRotation, 3>& turns,
    const formats::objects3d::Object& source,
    const sim::model_runtime::PieceState& state
) {
    rotate_pair(point.x, point.y, turns[0]);
    rotate_pair(point.y, point.z, turns[1]);
    rotate_pair(point.x, point.z, turns[2]);
    point.x = low32(
        static_cast<int64_t>(point.x) + negate(source.offset_from_parent.x) + state.translation.x
    );
    point.y =
        low32(static_cast<int64_t>(point.y) + source.offset_from_parent.y + state.translation.y);
    point.z = low32(
        static_cast<int64_t>(point.z) + negate(source.offset_from_parent.z) + state.translation.z
    );
}

/// Returns the words a piece turns its points by: its rotation, plus the
/// root rotation at the top of the hierarchy.
sim::model_runtime::RotationWords turning_words(
    const sim::model_runtime::Instance& instance,
    uint32_t piece,
    sim::model_runtime::RotationWords root_rotation
) {
    const auto& state = instance.pieces()[piece];
    auto rotation = state.rotation;
    if (state.parent == sim::model_runtime::kNoPiece) {
        rotation.xy = static_cast<int16_t>(rotation.xy + root_rotation.xy);
        rotation.xz = static_cast<int16_t>(rotation.xz + root_rotation.xz);
        rotation.yz = static_cast<int16_t>(rotation.yz + root_rotation.yz);
    }
    return rotation;
}

/// Tells whether a piece hangs under the instance root, which the transforms
/// walk; a root-level sibling does not.
bool under_root(const sim::model_runtime::Instance& instance, uint32_t piece) {
    const auto pieces = instance.pieces();
    auto top = piece;
    while (pieces[top].parent != sim::model_runtime::kNoPiece)
        top = pieces[top].parent;
    return top == instance.root_piece();
}
} // namespace

namespace {
/// The sine and cosine prepare_integer_rotation gives every angle word, by
/// the word as unsigned, made the first time a placer needs them.
const std::vector<std::array<double, 2>>& prepared_coefficients() {
    static const std::vector<std::array<double, 2>> table = [] {
        constexpr std::size_t words = 65536;
        std::vector<std::array<double, 2>> made(words);
        for (std::size_t word = 0; word < words; ++word) {
            const auto prepared =
                base::game_math::prepare_integer_rotation(static_cast<int16_t>(word));
            made[word] = {prepared.sine, prepared.cosine};
        }
        return made;
    }();
    return table;
}
} // namespace

void PosePlacer::reset(
    const sim::model_runtime::Instance& instance, sim::model_runtime::RotationWords root_rotation
) {
    instance_ = &instance;
    root_ = root_rotation;
    if (pieces_.size() < instance.pieces().size())
        pieces_.resize(instance.pieces().size());
    if (++round_ == 0) {
        for (auto& piece : pieces_)
            piece.turns_round = piece.rough_round = 0;
        round_ = 1;
    }
    // As prepare_integer_rotation decides it.
    estimates_allowed_ = FLT_EVAL_METHOD == 0 && std::fegetround() == FE_TONEAREST;
}

const PosePlacer::Piece& PosePlacer::turns_of(uint32_t piece) {
    auto& kept = pieces_[piece];
    if (kept.turns_round != round_) {
        const auto words = turning_words(*instance_, piece, root_);
        const auto& coefficients = prepared_coefficients();
        const auto prepare = [&](int16_t angle) {
            if (angle == 0)
                return base::game_math::PreparedIntegerRotation{};
            const auto& made = coefficients[static_cast<uint16_t>(angle)];
            return base::game_math::PreparedIntegerRotation{
                angle, made[0], made[1], estimates_allowed_
            };
        };
        kept.turns = {prepare(words.xy), prepare(words.yz), prepare(words.xz)};
        kept.placed = under_root(*instance_, piece);
        kept.turns_round = round_;
    }
    return kept;
}

const PosePlacer::Piece& PosePlacer::rough_of(uint32_t piece) {
    turns_of(piece);
    auto& kept = pieces_[piece];
    if (kept.rough_round == round_)
        return kept;
    kept.matrix = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    kept.offset = {};
    kept.error = 0;
    kept.reach = 0;
    if (kept.placed) {
        const auto& state = instance_->pieces()[piece];
        const auto& source = instance_->model().objects[state.object_index];
        const std::array<double, 3> moved{
            static_cast<double>(negate(source.offset_from_parent.x)) + state.translation.x,
            static_cast<double>(source.offset_from_parent.y) + state.translation.y,
            static_cast<double>(negate(source.offset_from_parent.z)) + state.translation.z
        };
        double rounding = 0;
        for (const auto& turn : kept.turns)
            rounding += turn.angle != 0 ? turn_rounding_reach : 0;
        const bool turned = rounding != 0;
        const double step = std::abs(moved[0]) + std::abs(moved[1]) + std::abs(moved[2]);
        if (state.parent == sim::model_runtime::kNoPiece) {
            if (turned)
                kept.matrix = turn_matrix(kept.turns);
            kept.offset = moved;
            kept.error = rounding + rough_rounding_reach;
            kept.reach = step + rounding;
        } else {
            const Piece& parent = rough_of(state.parent);
            kept.matrix = turned ? multiply(parent.matrix, turn_matrix(kept.turns)) : parent.matrix;
            for (std::size_t row = 0; row < 3; ++row)
                kept.offset[row] = parent.matrix[row * 3] * moved[0] +
                                   parent.matrix[row * 3 + 1] * moved[1] +
                                   parent.matrix[row * 3 + 2] * moved[2] + parent.offset[row];
            kept.error = parent.error + rounding;
            kept.reach = parent.reach + step + rounding;
        }
    }
    kept.rough_round = round_;
    return kept;
}

formats::objects3d::FixedVector3 PosePlacer::point(uint32_t piece, uint32_t vertex) {
    const auto& pieces = instance_->pieces();
    const auto& objects = instance_->model().objects;
    const auto& loaded = objects[pieces[piece].object_index].vertices[vertex];
    formats::objects3d::FixedVector3 placed{negate(loaded.x), loaded.y, negate(loaded.z)};
    if (!turns_of(piece).placed)
        return placed;
    for (auto current = piece; current != sim::model_runtime::kNoPiece;
         current = pieces[current].parent) {
        const auto& state = pieces[current];
        place_in_parent(placed, turns_of(current).turns, objects[state.object_index], state);
    }
    return placed;
}

void PosePlacer::piece_points(
    uint32_t piece, std::vector<formats::objects3d::FixedVector3>& points
) {
    const auto count =
        instance_->model().objects[instance_->pieces()[piece].object_index].vertices.size();
    points.resize(count);
    for (std::size_t vertex = 0; vertex < count; ++vertex)
        points[vertex] = point(piece, static_cast<uint32_t>(vertex));
}

bool PosePlacer::extreme_points(
    std::span<const uint8_t> chosen,
    std::span<const PoseDirection> directions,
    std::vector<formats::objects3d::FixedVector3>& points
) {
    switch (directions.size()) {
    case 1:
        return extremes<1>(chosen, directions, points);
    case 2:
        return extremes<2>(chosen, directions, points);
    case 3:
        return extremes<3>(chosen, directions, points);
    case 4:
        return extremes<4>(chosen, directions, points);
    default:
        points.clear();
        bool near = true;
        // More than four at a time: in fours, each set's points added.
        std::vector<formats::objects3d::FixedVector3> part;
        for (std::size_t first = 0; first < directions.size(); first += 4) {
            const auto count = std::min<std::size_t>(4, directions.size() - first);
            near &= extreme_points(chosen, directions.subspan(first, count), part);
            points.insert(points.end(), part.begin(), part.end());
        }
        return near;
    }
}

template <std::size_t kinds>
bool PosePlacer::extremes(
    std::span<const uint8_t> chosen,
    std::span<const PoseDirection> directions,
    std::vector<formats::objects3d::FixedVector3>& points
) {
    points.clear();
    exact_.clear();
    const auto count = std::min(chosen.size(), instance_->pieces().size());
    exact_from_.assign(count, no_exact_points);
    // A piece's rough sums' least and greatest, a direction each, and what
    // its rough sums may stray from the exact ones' by.
    values_.assign(count * kinds * 3, 0);
    bool near = true;
    std::array<double, kinds> lengths{};
    // A vertex can hold the least value only if its least possible value
    // is no greater than every vertex's greatest possible one, and so on.
    std::array<double, kinds> least{};
    std::array<double, kinds> greatest{};
    for (std::size_t kind = 0; kind < kinds; ++kind) {
        const auto& direction = directions[kind];
        lengths[kind] = std::sqrt(
            direction.x * direction.x + direction.y * direction.y + direction.z * direction.z
        );
        least[kind] = std::numeric_limits<double>::infinity();
        greatest[kind] = -std::numeric_limits<double>::infinity();
    }
    const auto& objects = instance_->model().objects;
    // The model's space is within a coordinate of 2^30 of a vertex whose
    // largest loaded coordinate is under this, before the pieces move it.
    constexpr double diagonal = 1.7320508075688772;
    // A piece's weights and constants turn a loaded vertex into its rough
    // sums, taken in floats four directions at a time: each strays from its
    // real value by at most eight units in the last place of the largest its
    // terms can be (float_reach).
    constexpr std::size_t lanes = 4;
    static_assert(kinds <= lanes);
    using Lanes = std::array<float, lanes>;

    struct Weights {
        Lanes x{}, y{}, z{}, constant{};
        std::array<double, kinds> magnitude{}; ///< the weights' magnitudes, summed
        std::array<double, kinds> constant_magnitude{};
    };

    const auto weigh = [&](const Piece& rough, Weights& weights) {
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            const auto& direction = directions[kind];
            std::array<double, 3> column_weight{};
            // The loaded orientation negates x and z.
            for (std::size_t column = 0; column < 3; ++column)
                column_weight[column] =
                    (column == 1 ? 1.0 : -1.0) *
                    (direction.x * rough.matrix[column] + direction.y * rough.matrix[3 + column] +
                     direction.z * rough.matrix[6 + column]);
            const double constant = direction.x * rough.offset[0] + direction.y * rough.offset[1] +
                                    direction.z * rough.offset[2];
            weights.x[kind] = static_cast<float>(column_weight[0]);
            weights.y[kind] = static_cast<float>(column_weight[1]);
            weights.z[kind] = static_cast<float>(column_weight[2]);
            weights.constant[kind] = static_cast<float>(constant);
            weights.magnitude[kind] = std::abs(column_weight[0]) + std::abs(column_weight[1]) +
                                      std::abs(column_weight[2]);
            weights.constant_magnitude[kind] = std::abs(constant);
        }
    };
    const auto rough_sums = [](const Weights& weights,
                               const formats::objects3d::FixedVector3& vertex) {
        const float x = static_cast<float>(vertex.x);
        const float y = static_cast<float>(vertex.y);
        const float z = static_cast<float>(vertex.z);
        Lanes sums{};
        for (std::size_t lane = 0; lane < lanes; ++lane)
            sums[lane] = weights.x[lane] * x + weights.y[lane] * y + weights.z[lane] * z +
                         weights.constant[lane];
        return sums;
    };
    // How far a float sum may stray from its real value, for a piece whose
    // loaded coordinates are at most `farthest`.
    constexpr double float_place = 0x1p-24;
    const auto float_reach = [&](const Weights& weights, std::size_t kind, double farthest) {
        return 8 * float_place *
               (farthest * weights.magnitude[kind] + weights.constant_magnitude[kind]);
    };
    for (uint32_t piece = 0; piece < count; ++piece) {
        if (chosen[piece] == 0)
            continue;
        const auto& vertices = objects[instance_->pieces()[piece].object_index].vertices;
        if (vertices.empty())
            continue;
        const Piece& rough = rough_of(piece);
        Weights weights;
        weigh(rough, weights);
        Lanes low{};
        Lanes high{};
        low.fill(std::numeric_limits<float>::infinity());
        high.fill(-std::numeric_limits<float>::infinity());
        float farthest_float = 0;
        for (const auto& vertex : vertices) {
            farthest_float = std::max(
                farthest_float,
                std::max(
                    std::abs(static_cast<float>(vertex.x)),
                    std::max(
                        std::abs(static_cast<float>(vertex.y)),
                        std::abs(static_cast<float>(vertex.z))
                    )
                )
            );
            const auto sums = rough_sums(weights, vertex);
            for (std::size_t lane = 0; lane < lanes; ++lane) {
                low[lane] = std::min(low[lane], sums[lane]);
                high[lane] = std::max(high[lane], sums[lane]);
            }
        }
        // A float keeps a coordinate to within one part in 2^24.
        const double farthest = static_cast<double>(farthest_float) * (1 + 2 * float_place);
        double* kept = values_.data() + std::size_t{piece} * kinds * 3;
        if (farthest * diagonal + 1 + rough.reach >= unwrapped_reach) {
            // A coordinate could keep its low 32 bits: every vertex exactly.
            near = false;
            exact_from_[piece] = static_cast<uint32_t>(exact_.size());
            std::array<double, kinds> exact_low{};
            std::array<double, kinds> exact_high{};
            exact_low.fill(std::numeric_limits<double>::infinity());
            exact_high.fill(-std::numeric_limits<double>::infinity());
            for (uint32_t vertex = 0; vertex < vertices.size(); ++vertex) {
                const auto placed = point(piece, vertex);
                exact_.push_back(placed);
                for (std::size_t kind = 0; kind < kinds; ++kind) {
                    const auto& direction = directions[kind];
                    const double sum =
                        direction.x * placed.x + direction.y * placed.y + direction.z * placed.z;
                    exact_low[kind] = std::min(exact_low[kind], sum);
                    exact_high[kind] = std::max(exact_high[kind], sum);
                }
            }
            for (std::size_t kind = 0; kind < kinds; ++kind) {
                kept[kind * 3] = exact_low[kind];
                kept[kind * 3 + 1] = exact_high[kind];
                kept[kind * 3 + 2] = directions[kind].slack;
            }
        } else
            for (std::size_t kind = 0; kind < kinds; ++kind) {
                kept[kind * 3] = low[kind];
                kept[kind * 3 + 1] = high[kind];
                kept[kind * 3 + 2] = lengths[kind] * rough.error +
                                     float_reach(weights, kind, farthest) + directions[kind].slack;
            }
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            least[kind] = std::min(least[kind], kept[kind * 3] + kept[kind * 3 + 2]);
            greatest[kind] = std::max(greatest[kind], kept[kind * 3 + 1] - kept[kind * 3 + 2]);
        }
    }
    // Every vertex whose value could reach an extreme, placed exactly; a
    // piece none of whose rough sums can reach one holds none.
    for (uint32_t piece = 0; piece < count; ++piece) {
        if (chosen[piece] == 0)
            continue;
        const auto& vertices = objects[instance_->pieces()[piece].object_index].vertices;
        if (vertices.empty())
            continue;
        const double* kept = values_.data() + std::size_t{piece} * kinds * 3;
        std::array<double, kinds> below{};
        std::array<double, kinds> above{};
        bool holds = false;
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            below[kind] = least[kind] + kept[kind * 3 + 2];
            above[kind] = greatest[kind] - kept[kind * 3 + 2];
            holds |= kept[kind * 3] <= below[kind] || kept[kind * 3 + 1] >= above[kind];
        }
        if (!holds)
            continue;
        const bool exact = exact_from_[piece] != no_exact_points;
        Weights weights;
        if (!exact)
            weigh(pieces_[piece], weights);
        for (uint32_t vertex = 0; vertex < vertices.size(); ++vertex) {
            bool candidate = false;
            if (exact) {
                const auto& placed = exact_[exact_from_[piece] + vertex];
                for (std::size_t kind = 0; kind < kinds; ++kind) {
                    const auto& direction = directions[kind];
                    const double sum =
                        direction.x * placed.x + direction.y * placed.y + direction.z * placed.z;
                    candidate |= sum <= below[kind] || sum >= above[kind];
                }
            } else {
                const auto sums = rough_sums(weights, vertices[vertex]);
                for (std::size_t kind = 0; kind < kinds; ++kind)
                    candidate |= sums[kind] <= below[kind] || sums[kind] >= above[kind];
            }
            if (candidate)
                points.push_back(
                    exact ? exact_[exact_from_[piece] + vertex] : point(piece, vertex)
                );
        }
    }
    return near;
}

} // namespace oa::present::model
