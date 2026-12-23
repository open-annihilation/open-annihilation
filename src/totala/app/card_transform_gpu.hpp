// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The card's piece transforms as a compute pass on SDL's GPU interface: the
// card places each vertex through its pieces up to the root as the model
// runtime's rebuild_transforms does, bit for bit
// (oa/present/gpu_world/card_rotation.hpp holds the tables and arithmetic,
// shaders/card_transform_compute.glsl the pass).
//
// The card keeps the angle table from the pass's creation and the types'
// vertices (card_type_vertices) until their revision changes, taking only
// those added to a revision it holds. Each frame hands it the instances'
// piece records (card_built_piece_records) and one placement an instance;
// the pass writes each instance's vertices, placed, into a buffer of the
// caller's from the placement's output word: as signed 16.16 words, or as
// the turned view's floats, each the 16.16 value over 65536 with z negated,
// which is what the turned view's processor writes.

#include <SDL3/SDL_gpu.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace oa::app {

/// One instance the pass places.
struct CardPlacement {
    uint32_t type_vertex{};  ///< its type's first vertex in the types' vertices
    uint32_t record{};       ///< its first piece record
    uint32_t vertex_count{}; ///< its type's vertices
    uint32_t output_word{};  ///< where in the output its first vertex's x goes
};

/// Words before the placements: their count, the vertices placed in all,
/// the records' count and the output's form.
inline constexpr std::size_t card_placement_header_words = 4;
/// Words of one placement as the card reads it.
inline constexpr std::size_t card_placement_words = 4;
/// Threads in one of the pass's work groups.
inline constexpr uint32_t card_transform_group = 64;

/// What one placement took, in milliseconds of the processor's clock.
struct CardTransformTimes {
    double upload_ms{};   ///< writing the records and placements for the card
    double card_ms{};     ///< the copies, the passes and the read-back, submitted and waited for
    double readback_ms{}; ///< reading the placed vertices out
};

/// The compute pass on one device.
class CardTransformPass {
  public:

    CardTransformPass() = default;
    CardTransformPass(const CardTransformPass&) = delete;
    CardTransformPass& operator=(const CardTransformPass&) = delete;
    /// Releases the pass's pipeline, buffers and transfer buffers.
    ~CardTransformPass();

    /// Creates the pass's pipeline and uploads the angle table.
    ///
    /// @param device a device that takes SPIR-V or MSL compute stages
    /// @param[out] error what failed, when it returns false
    /// @return true when the pass is ready
    bool open(SDL_GPUDevice* device, std::string& error);

    /// Writes a frame's records and placements, and the types' vertices
    /// where their revision is not the one the card holds, or those added
    /// after the ones it holds of the same revision, for upload().
    ///
    /// @param type_vertices every type's vertices (card_type_vertices)
    /// @param revision changes whenever type_vertices already given may
    ///     have changed, but not when vertices are only added after them;
    ///     never zero
    /// @param records the instances' piece records
    /// @param placements the instances, each one's vertices after the one
    ///     before's
    /// @param floats true for the turned view's floats, false for 16.16 words
    /// @param[out] error what failed, when it returns false
    /// @return true when the frame is ready to upload
    bool prepare(
        std::span<const uint32_t> type_vertices,
        uint64_t revision,
        std::span<const uint32_t> records,
        std::span<const CardPlacement> placements,
        bool floats,
        std::string& error
    );

    /// Copies what prepare() wrote, in the frame's copy pass.
    void upload(SDL_GPUCopyPass* copy);

    /// Places the frame's vertices into `output`, in a compute pass of its
    /// own; nothing when the frame places none.
    ///
    /// @param command the frame's command buffer, after the copy pass
    /// @param output a buffer made with SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
    ///     long enough for every placement's output
    void dispatch(SDL_GPUCommandBuffer* command, SDL_GPUBuffer* output);

    /// The vertices the prepared frame places.
    [[nodiscard]] uint32_t vertex_count() const noexcept { return vertex_count_; }

    /// Whether open() made the pipeline and the angle table is on the card.
    [[nodiscard]] bool ready() const noexcept { return ready_; }

    /// The bytes the prepared frame uploads: its types' vertices, records
    /// and placements.
    [[nodiscard]] std::size_t upload_bytes() const noexcept {
        return std::size_t{type_bytes_} + record_bytes_ + placement_bytes_;
    }

    /// Places a frame into a buffer of the pass's own and reads it back:
    /// what the card-transform test holds to the processor.
    ///
    /// @param type_vertices every type's vertices
    /// @param revision their revision
    /// @param records the instances' piece records
    /// @param placements the instances
    /// @param floats the output's form
    /// @param output_words the output's length in words
    /// @param[out] output the output read back
    /// @param[out] times what it took, or null
    /// @param repeats how many times the card runs the pass, for timing;
    ///     at least 1
    /// @param[out] error what failed, when it returns false
    /// @return true when the output was read back
    bool place(
        std::span<const uint32_t> type_vertices,
        uint64_t revision,
        std::span<const uint32_t> records,
        std::span<const CardPlacement> placements,
        bool floats,
        std::size_t output_words,
        std::vector<uint32_t>& output,
        CardTransformTimes* times,
        uint32_t repeats,
        std::string& error
    );

  private:

    /// Makes a buffer at least `bytes` long, half again what it asks so that
    /// a slowly growing frame does not make it every time: the pass's own
    /// output for writing, any other for reading.
    ///
    /// @param[in,out] buffer the buffer, released and made again when short
    /// @param[in,out] capacity its bytes
    /// @param bytes the bytes it must hold
    /// @param[out] error what failed, when it returns false
    /// @return true when the buffer holds `bytes`
    bool grow(SDL_GPUBuffer*& buffer, std::size_t& capacity, std::size_t bytes, std::string& error);

    SDL_GPUDevice* device_{};
    SDL_GPUComputePipeline* pipeline_{};
    SDL_GPUBuffer* angles_{};
    SDL_GPUBuffer* type_vertices_{};
    SDL_GPUBuffer* records_{};
    SDL_GPUBuffer* placements_{};
    SDL_GPUBuffer* own_output_{};
    SDL_GPUTransferBuffer* upload_{};
    SDL_GPUTransferBuffer* download_{};
    std::size_t type_capacity_{};
    std::size_t record_capacity_{};
    std::size_t placement_capacity_{};
    std::size_t own_output_capacity_{};
    std::size_t upload_capacity_{};
    std::size_t download_capacity_{};
    uint64_t revision_{};      ///< the types' vertices the card holds
    std::size_t type_words_{}; ///< their words
    /// The revision and words the card holds once upload() copies this
    /// frame's types' vertices, where it changes them.
    bool types_{};
    uint64_t next_revision_{};
    std::size_t next_type_words_{};
    uint32_t type_from_{};       ///< the first byte of them this frame uploads
    uint32_t type_bytes_{};      ///< this frame's types' vertices to upload, or none
    uint32_t record_bytes_{};    ///< this frame's records
    uint32_t placement_bytes_{}; ///< this frame's placements with their header
    uint32_t vertex_count_{};    ///< this frame's vertices placed
    bool ready_{};               ///< open() succeeded
};

} // namespace oa::app
