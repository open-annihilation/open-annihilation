// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model/pose_placer.hpp"

#include "oa/present/model/model_library.hpp"

#include <algorithm>
#include <bit>
#include <cfenv>
#include <cfloat>
#include <cmath>
#include <cstdlib>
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

/// Turns a matrix kept row by row by a piece's turns, as multiplying it on
/// the right by their matrix does: a point is turned xy, yz, then xz, as
/// rotate_pair turns a pair without rounding, first * cos - second * sin and
/// first * sin + second * cos. A turn of no angle leaves it as it is.
void turn_columns(
    std::array<double, 9>& matrix,
    const std::array<base::game_math::PreparedIntegerRotation, 3>& turns
) {
    const auto turn = [&matrix](
                          std::size_t first,
                          std::size_t second,
                          const base::game_math::PreparedIntegerRotation& rotation
                      ) {
        if (rotation.angle == 0)
            return;
        for (std::size_t row = 0; row < 3; ++row) {
            const double a = matrix[row * 3 + first];
            const double b = matrix[row * 3 + second];
            matrix[row * 3 + first] = a * rotation.cosine + b * rotation.sine;
            matrix[row * 3 + second] = b * rotation.cosine - a * rotation.sine;
        }
    };
    turn(0, 2, turns[2]);
    turn(1, 2, turns[1]);
    turn(0, 1, turns[0]);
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
/// The whole part of a 16.16 word counted in samples, rounded down.
int64_t whole_samples(int64_t word, uint32_t samples) noexcept {
    return (word * samples) >> 16;
}

/// Returns a placed vertex's image row at `samples` a pixel, as an image's
/// frame measures it (PoseDirection::image_row).
int64_t image_row_of(const formats::objects3d::FixedVector3& point, uint32_t samples) noexcept {
    return whole_samples(negate(point.z), samples) - (whole_samples(point.y, samples) >> 1);
}

/// Four directions' weights of a piece's loaded coordinates, lane by lane,
/// and their constants, in floats (PosePlacer::extreme_points' rough sums).
struct RoughLanes {
    std::array<float, 4> x{}, y{}, z{}, constant{};
};

/// Returns a loaded vertex's rough sums, four directions at a time.
std::array<float, 4>
rough_sums(const RoughLanes& weights, const formats::objects3d::FixedVector3& vertex) noexcept {
    const float x = static_cast<float>(vertex.x);
    const float y = static_cast<float>(vertex.y);
    const float z = static_cast<float>(vertex.z);
    std::array<float, 4> sums{};
    for (std::size_t lane = 0; lane < sums.size(); ++lane)
        sums[lane] = weights.x[lane] * x + weights.y[lane] * y + weights.z[lane] * z +
                     weights.constant[lane];
    return sums;
}

/// Returns a bit a lane whose rough sum of a loaded vertex is at most its
/// lane of `below` or at least its lane of `above`.
uint32_t reached_lanes(
    const RoughLanes& weights,
    const formats::objects3d::FixedVector3& vertex,
    const std::array<float, 4>& below,
    const std::array<float, 4>& above
) noexcept {
    const auto sums = rough_sums(weights, vertex);
    uint32_t reached = 0;
    for (std::size_t lane = 0; lane < sums.size(); ++lane)
        reached |= sums[lane] <= below[lane] || sums[lane] >= above[lane] ? 1U << lane : 0U;
    return reached;
}

/// Returns the greatest float no greater than a double.
float float_below(double value) noexcept {
    const float near = static_cast<float>(value);
    return static_cast<double>(near) > value
               ? std::nextafter(near, -std::numeric_limits<float>::infinity())
               : near;
}

/// Returns the least float no less than a double.
float float_above(double value) noexcept {
    const float near = static_cast<float>(value);
    return static_cast<double>(near) < value
               ? std::nextafter(near, std::numeric_limits<float>::infinity())
               : near;
}

/// Takes the least and greatest rough sums of a piece's loaded vertices, and
/// the largest magnitude of their coordinates made floats.
///
/// @param vertices the loaded vertices
/// @param weights the piece's weights
/// @param[out] low the least sum, a lane each
/// @param[out] high the greatest sum, a lane each
/// @return the largest magnitude of a coordinate made a float
float rough_range(
    std::span<const formats::objects3d::FixedVector3> vertices,
    const RoughLanes& weights,
    std::array<float, 4>& low,
    std::array<float, 4>& high
) noexcept {
    std::array<float, 4> least{};
    std::array<float, 4> greatest{};
    least.fill(std::numeric_limits<float>::infinity());
    greatest.fill(-std::numeric_limits<float>::infinity());
    float farthest = 0;
    for (const auto& vertex : vertices) {
        farthest = std::max(
            farthest,
            std::max(
                std::abs(static_cast<float>(vertex.x)),
                std::max(
                    std::abs(static_cast<float>(vertex.y)), std::abs(static_cast<float>(vertex.z))
                )
            )
        );
        const auto sums = rough_sums(weights, vertex);
        for (std::size_t lane = 0; lane < sums.size(); ++lane) {
            least[lane] = std::min(least[lane], sums[lane]);
            greatest[lane] = std::max(greatest[lane], sums[lane]);
        }
    }
    low = least;
    high = greatest;
    return farthest;
}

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
    const sim::model_runtime::Instance& instance,
    sim::model_runtime::RotationWords root_rotation,
    const PreparedModel* prepared
) {
    instance_ = &instance;
    // Boxes only from the entry prepared for this very model.
    prepared_ = prepared != nullptr && prepared->model == &instance.model() &&
                        prepared->objects.size() == instance.model().objects.size()
                    ? prepared
                    : nullptr;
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
        const double step = std::abs(moved[0]) + std::abs(moved[1]) + std::abs(moved[2]);
        if (state.parent == sim::model_runtime::kNoPiece) {
            turn_columns(kept.matrix, kept.turns);
            kept.offset = moved;
            kept.error = rounding + rough_rounding_reach;
            kept.reach = step + rounding;
        } else {
            const Piece& parent = rough_of(state.parent);
            kept.matrix = parent.matrix;
            turn_columns(kept.matrix, kept.turns);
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
    visited_vertices_ = 0;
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
        std::size_t visits = 0;
        for (std::size_t first = 0; first < directions.size(); first += 4) {
            const auto count = std::min<std::size_t>(4, directions.size() - first);
            near &= extreme_points(chosen, directions.subspan(first, count), part);
            points.insert(points.end(), part.begin(), part.end());
            visits += visited_vertices_;
        }
        visited_vertices_ = visits;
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
    row_candidates_.clear();
    const auto count = std::min(chosen.size(), instance_->pieces().size());
    exact_from_.assign(count, no_exact_points);
    // What extremes knows of a piece's vertices (visited_).
    constexpr uint8_t left_out = 0; // not chosen, or none
    constexpr uint8_t boxed = 1;    // bounded by its box alone
    constexpr uint8_t visited = 2;  // its rough sums taken
    visited_.assign(count, left_out);
    // A piece's least and greatest rough sums, a direction each, and what
    // the caller's values may stray from them by; while it is bounded by its
    // box alone, the least and greatest its rough sums can be.
    values_.assign(count * kinds * 3, 0);
    bool near = true;
    std::array<double, kinds> lengths{};
    // A vertex can hold the least value only if its least possible value
    // is no greater than some visited vertex's greatest possible one, and so
    // on.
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
    // A piece's weights, made once a call (weighed).
    weights_.resize(std::max(weights_.size(), count));

    const auto weigh = [&](const Piece& rough, Weights& weights) {
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            const auto& direction = directions[kind];
            auto& column_weight = weights.column[kind];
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
            weights.offset[kind] = constant;
            weights.magnitude[kind] = std::abs(column_weight[0]) + std::abs(column_weight[1]) +
                                      std::abs(column_weight[2]);
            weights.constant_magnitude[kind] = std::abs(constant);
        }
    };
    // How far a float sum may stray from its real value, for a piece whose
    // loaded coordinates are at most `farthest`.
    constexpr double float_place = 0x1p-24;
    const auto float_reach = [&](const Weights& weights, std::size_t kind, double farthest) {
        return 8 * float_place *
               (farthest * weights.magnitude[kind] + weights.constant_magnitude[kind]);
    };
    // Whether a piece whose loaded coordinates are at most `farthest` could
    // reach 2^30 on a coordinate.
    const auto may_wrap = [](const Piece& rough, double farthest) {
        return farthest * diagonal + 1 + rough.reach >= unwrapped_reach;
    };
    // A piece's vertex box, when reset was given one.
    const auto box_of = [&](uint32_t piece) -> const VertexBox* {
        if (prepared_ == nullptr)
            return nullptr;
        const auto& box = prepared_->objects[instance_->pieces()[piece].object_index].vertex_box;
        return box.measured ? &box : nullptr;
    };
    // The largest a loaded coordinate in a box can be, made a float.
    const auto box_farthest = [](const VertexBox& box) {
        int64_t largest = 0;
        for (std::size_t axis = 0; axis < 3; ++axis)
            largest = std::max(
                largest,
                std::max(std::abs(int64_t{box.least[axis]}), std::abs(int64_t{box.greatest[axis]}))
            );
        return static_cast<double>(largest) * (1 + 2 * float_place);
    };
    // Takes a piece's rough sums' least and greatest, or, where a coordinate
    // could keep its low 32 bits, places its every vertex exactly; `farthest`
    // bounds its loaded coordinates, or is negative to be measured.
    const auto visit = [&](uint32_t piece, double farthest) {
        const auto& vertices = objects[instance_->pieces()[piece].object_index].vertices;
        const Piece& rough = rough_of(piece);
        double* kept = values_.data() + std::size_t{piece} * kinds * 3;
        bool wraps = farthest >= 0 && may_wrap(rough, farthest);
        if (!wraps) {
            const auto& weights = weights_[piece];
            Lanes low{};
            Lanes high{};
            const bool measure = farthest < 0;
            const float farthest_float = rough_range(
                vertices, RoughLanes{weights.x, weights.y, weights.z, weights.constant}, low, high
            );
            if (measure) {
                // A float keeps a coordinate to within one part in 2^24.
                farthest = static_cast<double>(farthest_float) * (1 + 2 * float_place);
                wraps = may_wrap(rough, farthest);
            }
            if (!wraps)
                for (std::size_t kind = 0; kind < kinds; ++kind) {
                    kept[kind * 3] = low[kind];
                    kept[kind * 3 + 1] = high[kind];
                    kept[kind * 3 + 2] = lengths[kind] * rough.error +
                                         float_reach(weights, kind, farthest) +
                                         directions[kind].slack;
                }
        }
        if (wraps) {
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
        }
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            least[kind] = std::min(least[kind], kept[kind * 3] + kept[kind * 3 + 2]);
            greatest[kind] = std::max(greatest[kind], kept[kind * 3 + 1] - kept[kind * 3 + 2]);
        }
        visited_[piece] = visited;
        visited_vertices_ += vertices.size();
    };
    // A piece with a box is bounded by it first: its weights turn the box's
    // corners into the least and greatest real sums any of its vertices can
    // have, and its float sums lie within float_reach of the real ones, as
    // these sums' doubles do of theirs.
    constexpr uint32_t no_piece = 0xffff'ffffU;
    constexpr std::size_t few_vertices = 8;
    std::array<uint32_t, kinds> deepest{};
    std::array<uint32_t, kinds> highest{};
    std::array<double, kinds> deepest_reach{};
    std::array<double, kinds> highest_reach{};
    deepest.fill(no_piece);
    highest.fill(no_piece);
    deepest_reach.fill(std::numeric_limits<double>::infinity());
    highest_reach.fill(-std::numeric_limits<double>::infinity());
    for (uint32_t piece = 0; piece < count; ++piece) {
        if (chosen[piece] == 0)
            continue;
        const auto& vertices = objects[instance_->pieces()[piece].object_index].vertices;
        if (vertices.empty())
            continue;
        const Piece& rough = rough_of(piece);
        weigh(rough, weights_[piece]);
        // A piece of a few vertices costs less to visit than to bound.
        const VertexBox* box = vertices.size() > few_vertices ? box_of(piece) : nullptr;
        if (box == nullptr) {
            visit(piece, -1);
            continue;
        }
        const double farthest = box_farthest(*box);
        if (may_wrap(rough, farthest)) {
            visit(piece, farthest);
            continue;
        }
        const Weights& weights = weights_[piece];
        double* kept = values_.data() + std::size_t{piece} * kinds * 3;
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            double low = weights.offset[kind];
            double high = low;
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const double weight = weights.column[kind][axis];
                const double least_word = box->least[axis];
                const double greatest_word = box->greatest[axis];
                low += weight * (weight < 0 ? greatest_word : least_word);
                high += weight * (weight < 0 ? least_word : greatest_word);
            }
            const double reach = float_reach(weights, kind, farthest);
            kept[kind * 3] = low - 2 * reach;
            kept[kind * 3 + 1] = high + 2 * reach;
            kept[kind * 3 + 2] = lengths[kind] * rough.error + reach + directions[kind].slack;
            if (kept[kind * 3] - kept[kind * 3 + 2] < deepest_reach[kind]) {
                deepest_reach[kind] = kept[kind * 3] - kept[kind * 3 + 2];
                deepest[kind] = piece;
            }
            if (kept[kind * 3 + 1] + kept[kind * 3 + 2] > highest_reach[kind]) {
                highest_reach[kind] = kept[kind * 3 + 1] + kept[kind * 3 + 2];
                highest[kind] = piece;
            }
        }
        visited_[piece] = boxed;
    }
    // The pieces whose boxes reach farthest along each direction are visited
    // first, as the likeliest to hold its extremes; then every other piece
    // whose box can still reach one. The extremes only widen as pieces are
    // visited, so a piece passed over could not reach them at the end.
    const auto visit_boxed = [&](uint32_t piece) {
        if (piece != no_piece && visited_[piece] == boxed)
            visit(piece, box_farthest(*box_of(piece)));
    };
    for (std::size_t kind = 0; kind < kinds; ++kind) {
        visit_boxed(deepest[kind]);
        visit_boxed(highest[kind]);
    }
    for (uint32_t piece = 0; piece < count; ++piece) {
        if (visited_[piece] != boxed)
            continue;
        const double* kept = values_.data() + std::size_t{piece} * kinds * 3;
        bool reaches = false;
        for (std::size_t kind = 0; kind < kinds; ++kind)
            reaches |= kept[kind * 3] - kept[kind * 3 + 2] <= least[kind] ||
                       kept[kind * 3 + 1] + kept[kind * 3 + 2] >= greatest[kind];
        if (reaches)
            visit_boxed(piece);
    }
    // An image row's least and greatest from a vertex's rough point: each
    // coordinate lies within the piece's distance of its rough place, so it
    // is a whole word between the nearest ones at that distance, and the row
    // falls as either word rises.
    constexpr double double_room = 0x1p-36; // of the terms, far more than doubles stray
    const auto settle_rows = [&](const Piece& rough,
                                 const formats::objects3d::FixedVector3& vertex,
                                 RowCandidate& candidate) {
        const std::array<double, 3> loaded{
            -static_cast<double>(vertex.x),
            static_cast<double>(vertex.y),
            -static_cast<double>(vertex.z)
        };
        std::array<int64_t, 3> low{};
        std::array<int64_t, 3> high{};
        for (std::size_t row = 1; row < 3; ++row) {
            double sum = rough.offset[row];
            double size = std::abs(sum);
            for (std::size_t column = 0; column < 3; ++column) {
                const double term = rough.matrix[row * 3 + column] * loaded[column];
                sum += term;
                size += std::abs(term);
            }
            const double reach = rough.error + double_room * size;
            low[row] = static_cast<int64_t>(std::ceil(sum - reach));
            high[row] = static_cast<int64_t>(std::floor(sum + reach));
        }
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            const auto samples = directions[kind].image_row;
            if (samples == 0)
                continue;
            candidate.least[kind] =
                whole_samples(-high[2], samples) - (whole_samples(high[1], samples) >> 1);
            candidate.greatest[kind] =
                whole_samples(-low[2], samples) - (whole_samples(low[1], samples) >> 1);
        }
    };
    // Every vertex whose value could reach an extreme, placed exactly; a
    // piece none of whose rough sums can reach one holds none. A vertex that
    // only an image row's slack lets reach one waits for its row settled.
    uint32_t row_kinds = 0;
    for (std::size_t kind = 0; kind < kinds; ++kind)
        row_kinds |= directions[kind].image_row != 0 ? 1U << kind : 0U;
    for (uint32_t piece = 0; piece < count; ++piece) {
        if (visited_[piece] != visited)
            continue;
        const auto& vertices = objects[instance_->pieces()[piece].object_index].vertices;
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
        const Piece& rough = pieces_[piece];
        const RoughLanes weights{
            weights_[piece].x, weights_[piece].y, weights_[piece].z, weights_[piece].constant
        };
        // A float sum is at most a double exactly when it is at most the
        // greatest float no greater; lanes past the directions reach nothing.
        std::array<float, 4> float_least{};
        std::array<float, 4> float_greatest{};
        float_least.fill(-std::numeric_limits<float>::infinity());
        float_greatest.fill(std::numeric_limits<float>::infinity());
        for (std::size_t kind = 0; kind < kinds; ++kind) {
            float_least[kind] = float_below(below[kind]);
            float_greatest[kind] = float_above(above[kind]);
        }
        for (uint32_t vertex = 0; vertex < vertices.size(); ++vertex) {
            bool candidate = false;
            uint32_t rows = 0;
            if (exact) {
                const auto& placed = exact_[exact_from_[piece] + vertex];
                for (std::size_t kind = 0; kind < kinds; ++kind) {
                    const auto& direction = directions[kind];
                    const double sum =
                        direction.x * placed.x + direction.y * placed.y + direction.z * placed.z;
                    candidate |= sum <= below[kind] || sum >= above[kind];
                }
            } else {
                const uint32_t reached =
                    reached_lanes(weights, vertices[vertex], float_least, float_greatest);
                candidate = (reached & ~row_kinds) != 0;
                rows = reached;
            }
            if (candidate)
                points.push_back(
                    exact ? exact_[exact_from_[piece] + vertex] : point(piece, vertex)
                );
            else if (rows != 0) {
                auto& waiting = row_candidates_.emplace_back();
                waiting.piece = piece;
                waiting.vertex = vertex;
                waiting.rows = rows;
                settle_rows(rough, vertices[vertex], waiting);
            }
        }
    }
    if (row_candidates_.empty())
        return near;
    // A waiting vertex can hold a row's least only if the least row it can
    // have is no greater than the greatest row some vertex given or waiting
    // can have, and so on; the vertices given have theirs exactly.
    std::array<int64_t, kinds> least_row{};
    std::array<int64_t, kinds> greatest_row{};
    least_row.fill(std::numeric_limits<int64_t>::max());
    greatest_row.fill(std::numeric_limits<int64_t>::min());
    for (std::size_t kind = 0; kind < kinds; ++kind) {
        const auto samples = directions[kind].image_row;
        if (samples == 0)
            continue;
        for (const auto& given : points) {
            const int64_t row = image_row_of(given, samples);
            least_row[kind] = std::min(least_row[kind], row);
            greatest_row[kind] = std::max(greatest_row[kind], row);
        }
        for (const auto& waiting : row_candidates_) {
            least_row[kind] = std::min(least_row[kind], waiting.greatest[kind]);
            greatest_row[kind] = std::max(greatest_row[kind], waiting.least[kind]);
        }
    }
    for (const auto& waiting : row_candidates_) {
        bool holds = false;
        for (std::size_t kind = 0; kind < kinds; ++kind)
            holds |=
                (waiting.rows >> kind & 1U) != 0 && (waiting.least[kind] <= least_row[kind] ||
                                                     waiting.greatest[kind] >= greatest_row[kind]);
        if (holds)
            points.push_back(point(waiting.piece, waiting.vertex));
    }
    return near;
}

} // namespace oa::present::model
