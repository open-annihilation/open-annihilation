// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The card's piece transforms as a compute pass on SDL's GPU interface: the
// card places each vertex through its pieces up to the root as the model
// runtime's rebuild_transforms does, bit for bit
// (oa/present/gpu_world/card_rotation.hpp holds the tables and arithmetic,
// shaders/card_transform_compute.glsl the pass). The pass keeps the angle
// table on the card from its creation; each call uploads the pieces' records
// and the vertices, places them and reads the placed vertices back. Nothing
// draws from it yet: it is the transform the GPU renderer's frame is to run,
// and the card-transform test holds it to the processor's.

#include "oa/formats/objects3d.hpp"

#include <SDL3/SDL_gpu.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace oa::app {

/// Words of one vertex the pass places: its piece's record and its x, y and
/// z in its loaded orientation (x and z negated), as signed 16.16 words.
inline constexpr std::size_t card_vertex_words = 4;
/// Words before the vertices: their count, the records' count and two unused.
inline constexpr std::size_t card_vertex_header_words = 4;
/// Threads in one of the pass's work groups.
inline constexpr uint32_t card_transform_group = 64;

/// What one placement took, in milliseconds of the processor's clock.
struct CardTransformTimes {
    double upload_ms{};   ///< writing the records and vertices for the card
    double card_ms{};     ///< the copy, the pass and the read-back, submitted and waited for
    double readback_ms{}; ///< reading the placed vertices out
};

/// The compute pass on one device.
class CardTransformPass {
  public:

    CardTransformPass() = default;
    CardTransformPass(const CardTransformPass&) = delete;
    CardTransformPass& operator=(const CardTransformPass&) = delete;
    ~CardTransformPass();

    /// Creates the pass's pipeline and uploads the angle table.
    ///
    /// @param device a device that takes SPIR-V or MSL compute stages
    /// @param[out] error what failed, when it returns false
    /// @return true when the pass is ready
    bool open(SDL_GPUDevice* device, std::string& error);

    /// Places vertices on the card.
    ///
    /// @param records the pieces' records (card_piece_records)
    /// @param vertices card_vertex_words words a vertex
    /// @param[out] placed each vertex placed, in signed 16.16
    /// @param[out] times what the placement took, or null
    /// @param repeats how many times the card runs the pass over the same
    ///     vertices before the read-back, for timing; at least 1
    /// @param[out] error what failed, when it returns false
    /// @return true when every vertex was placed and read back
    bool place(
        std::span<const uint32_t> records,
        std::span<const uint32_t> vertices,
        std::vector<formats::objects3d::FixedVector3>& placed,
        CardTransformTimes* times,
        uint32_t repeats,
        std::string& error
    );

  private:

    bool reserve(std::size_t record_words, std::size_t vertex_words, std::string& error);
    void release_buffers();

    SDL_GPUDevice* device_{};
    SDL_GPUComputePipeline* pipeline_{};
    SDL_GPUBuffer* angles_{};
    SDL_GPUBuffer* pieces_{};
    SDL_GPUBuffer* vertices_{};
    SDL_GPUBuffer* placed_{};
    SDL_GPUTransferBuffer* upload_{};
    SDL_GPUTransferBuffer* download_{};
    std::size_t record_capacity_{};
    std::size_t vertex_capacity_{};
};

} // namespace oa::app
