// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace oa::present::model {

struct PreparedModel;

/// A weighted sum of a placed vertex's signed 16.16 coordinates, near which
/// a caller's value of the vertex lies (PosePlacer::extreme_points).
struct PoseDirection {
    double x{};     ///< weight of the placed x word
    double y{};     ///< weight of the placed y word
    double z{};     ///< weight of the placed z word
    double slack{}; ///< the farthest the caller's value lies from the sum, in its own units
    /// Nonzero when the caller's value is a vertex's image row at this many
    /// samples a pixel: the whole part of its -z in samples, less half the
    /// whole part of its y, rounded down, as an image's frame is measured.
    /// The sum and slack must still hold the row.
    uint32_t image_row{};
};

/// Places an instance's vertices where rebuild_transforms would place them
/// under a root rotation, from the pieces' translations and rotations alone,
/// without building them or changing the instance: a vertex at a time, a
/// piece at a time, or only the vertices that can hold the least and the
/// greatest values along some directions.
///
/// It reads the instance as it places; the instance's pieces and pose must
/// stay as they were at reset until the placer is reset again. Each placed
/// vertex is the one rebuild_transforms gives, bit for bit, under the same
/// rounding mode.
class PosePlacer {
  public:

    /// Starts placing an instance's vertices, keeping the storage the placer
    /// already holds.
    ///
    /// @param instance the instance, which must outlive the placing
    /// @param root_rotation angle words added to the root piece's rotation
    /// @param prepared the entry prepared for the instance's model, whose
    ///        objects' vertex boxes let extreme_points pass over pieces that
    ///        cannot reach an extreme without visiting their vertices; null,
    ///        or an entry for another model, to visit every chosen vertex.
    ///        It must outlive the placing.
    void reset(
        const sim::model_runtime::Instance& instance,
        sim::model_runtime::RotationWords root_rotation,
        const PreparedModel* prepared = nullptr
    );

    /// Places one vertex.
    ///
    /// @param piece the vertex's piece, below the instance's piece count
    /// @param vertex the vertex, below its piece's object's vertex count
    /// @return the vertex as rebuild_transforms would leave it
    [[nodiscard]] formats::objects3d::FixedVector3 point(uint32_t piece, uint32_t vertex);

    /// Places every vertex of a piece, in its object's order.
    ///
    /// @param piece the piece, below the instance's piece count
    /// @param[out] points emptied, then the piece's vertices as
    ///        rebuild_transforms would leave them
    void piece_points(uint32_t piece, std::vector<formats::objects3d::FixedVector3>& points);

    /// Places, among the chosen pieces' vertices, those that can hold the
    /// least or the greatest of a value that lies within a direction's slack
    /// of its sum, or of the image row a direction names: the least and
    /// greatest such value over the vertices given are its least and
    /// greatest over every chosen vertex.
    ///
    /// Each vertex is first placed roughly, its turns taken without rounding,
    /// which keeps it within a distance that grows by 1.5/65536 of a pixel a
    /// turn; a vertex whose rough sum lies farther from the rough extreme
    /// than that distance and the slack allow cannot hold the extreme, and
    /// only the others are placed exactly. A piece whose vertex box (reset's
    /// prepared model), turned roughly, lies that far beyond the extremes of
    /// pieces already visited has no vertex visited. An image row's whole
    /// parts are settled from the rough point where that distance cannot
    /// carry a coordinate past a whole sample, so only a vertex whose row
    /// can still be the least or greatest is placed exactly. A piece that
    /// could reach 2^30 on a coordinate, where a sum could keep its low 32
    /// bits, has every vertex placed exactly first.
    ///
    /// @param chosen a byte a piece, nonzero to take its vertices; pieces past
    ///        its end are left out
    /// @param directions the directions, each with its slack
    /// @param[out] points emptied, then each vertex that can hold an extreme,
    ///        once, as rebuild_transforms would leave it; empty when no chosen
    ///        piece has a vertex
    /// @return true when no chosen vertex can reach 2^30 on a coordinate
    bool extreme_points(
        std::span<const uint8_t> chosen,
        std::span<const PoseDirection> directions,
        std::vector<formats::objects3d::FixedVector3>& points
    );

    /// Returns how many vertices the last extreme_points visited, roughly or
    /// exactly: those of the chosen pieces it did not pass over by their boxes.
    ///
    /// @return the vertices visited
    [[nodiscard]] std::size_t visited_vertices() const noexcept { return visited_vertices_; }

  private:

    /// What the placer has worked out for one piece.
    struct Piece {
        /// The piece's three turns, prepared, while turns_round is the
        /// placer's round.
        std::array<base::game_math::PreparedIntegerRotation, 3> turns{};
        /// Its rough placement into the model's space while rough_round is
        /// the placer's round: a point p goes to matrix * p + offset, row by
        /// row.
        std::array<double, 9> matrix{};
        std::array<double, 3> offset{};
        /// How far, in 16.16 words, the rough placement may lie from the
        /// exact one.
        double error{};
        /// How far its translations and turns can move a point from where it
        /// started, in 16.16 words, piece and ancestors together.
        double reach{};
        uint32_t turns_round{};
        uint32_t rough_round{};
        bool placed{}; ///< hangs under the instance root, so its vertices are turned
    };

    /// Readies a piece's prepared turns, made once a round.
    ///
    /// @param piece the piece
    /// @return what the placer keeps for it
    const Piece& turns_of(uint32_t piece);
    /// Readies a piece's rough placement, and its ancestors', made once a
    /// round.
    ///
    /// @param piece the piece
    /// @return what the placer keeps for it
    const Piece& rough_of(uint32_t piece);
    /// Places the extreme points as extreme_points does, for a number of
    /// directions known when built.
    ///
    /// @tparam kinds the number of directions, at most four
    /// @param chosen a byte a piece, nonzero to take its vertices
    /// @param directions the directions, kinds of them
    /// @param[out] points the extreme points
    /// @return true when no chosen vertex can reach 2^30 on a coordinate
    template <std::size_t kinds>
    bool extremes(
        std::span<const uint8_t> chosen,
        std::span<const PoseDirection> directions,
        std::vector<formats::objects3d::FixedVector3>& points
    );

    /// A piece's weights for one call's directions, a lane each: they turn
    /// its loaded vertices into their rough sums.
    struct Weights {
        std::array<float, 4> x{}, y{}, z{}, constant{};
        std::array<std::array<double, 3>, 4> column{}; ///< the weights before floats
        std::array<double, 4> offset{};                ///< the constant before floats
        std::array<double, 4> magnitude{};             ///< the weights' magnitudes, summed
        std::array<double, 4> constant_magnitude{};
    };

    /// A vertex that may hold an image row's least or greatest, with the
    /// rows its rough point allows, a direction each.
    struct RowCandidate {
        uint32_t piece{};
        uint32_t vertex{};
        uint32_t rows{}; ///< a bit a direction whose slack let it hold an extreme
        std::array<int64_t, 4> least{};
        std::array<int64_t, 4> greatest{};
    };

    const sim::model_runtime::Instance* instance_{};
    const PreparedModel* prepared_{}; ///< the instance's model's entry, or null
    sim::model_runtime::RotationWords root_{};
    uint32_t round_{};         ///< counts resets; a piece's work is the round's it was done in
    bool estimates_allowed_{}; ///< the rounding mode lets prepared turns use estimates
    std::vector<Piece> pieces_;
    std::vector<double>
        values_; ///< a piece's least and greatest rough sum and their reach, a direction each
    std::vector<uint32_t> exact_from_; ///< where a piece's exact points start, or none
    std::vector<formats::objects3d::FixedVector3> exact_; ///< exactly placed vertices
    std::vector<uint8_t> visited_; ///< a piece's vertices were visited, a byte a piece
    std::vector<RowCandidate> row_candidates_;
    std::vector<Weights> weights_;   ///< a chosen piece's, for the call's directions
    std::size_t visited_vertices_{}; ///< vertices the last extreme_points visited
};

} // namespace oa::present::model
