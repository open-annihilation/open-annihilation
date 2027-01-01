// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "card_transform_gpu.hpp"

#include "oa/base/card_copies.hpp"
#include "oa/present/gpu_world/card_rotation.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <limits>

namespace oa::app {
namespace {

#include "card_transform_shaders.inc"

using Clock = std::chrono::steady_clock;

double milliseconds_since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

/// The largest buffer the pass asks for: under 4 GiB, which SDL's sizes hold.
constexpr std::size_t largest_buffer_bytes = std::size_t{0xffff'ffffU} & ~std::size_t{15};
/// The least a buffer the pass binds holds, so that an empty frame still
/// binds one.
constexpr std::size_t least_buffer_bytes = 64;

SDL_GPUTransferBuffer*
create_transfer(SDL_GPUDevice* device, SDL_GPUTransferBufferUsage usage, std::size_t bytes) {
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = usage;
    info.size = static_cast<Uint32>(bytes);
    return SDL_CreateGPUTransferBuffer(device, &info);
}

/// Submits a command buffer and waits for the card to finish it.
bool submit_and_wait(SDL_GPUDevice* device, SDL_GPUCommandBuffer* command, std::string& error) {
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(command);
    if (fence == nullptr) {
        error = std::string("card transform: submit failed: ") + SDL_GetError();
        return false;
    }
    const bool waited = SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    if (!waited)
        error = std::string("card transform: wait failed: ") + SDL_GetError();
    return waited;
}

/// Grows a transfer buffer to hold `bytes`, by half again.
bool grow_transfer(
    SDL_GPUDevice* device,
    SDL_GPUTransferBuffer*& buffer,
    std::size_t& capacity,
    std::size_t bytes,
    SDL_GPUTransferBufferUsage usage,
    std::string& error
) {
    if (bytes <= capacity && buffer != nullptr)
        return true;
    if (buffer != nullptr)
        SDL_ReleaseGPUTransferBuffer(device, buffer);
    capacity = std::min(std::max(bytes + bytes / 2, least_buffer_bytes), largest_buffer_bytes);
    buffer = bytes <= largest_buffer_bytes ? create_transfer(device, usage, capacity) : nullptr;
    if (buffer == nullptr) {
        capacity = 0;
        error = std::string("card transform: no transfer buffer: ") + SDL_GetError();
        return false;
    }
    return true;
}

} // namespace

CardTransformPass::~CardTransformPass() {
    if (device_ == nullptr)
        return;
    for (SDL_GPUBuffer* buffer : {angles_, type_vertices_, records_, placements_, own_output_})
        if (buffer != nullptr)
            SDL_ReleaseGPUBuffer(device_, buffer);
    for (SDL_GPUTransferBuffer* buffer : {upload_, download_})
        if (buffer != nullptr)
            SDL_ReleaseGPUTransferBuffer(device_, buffer);
    if (pipeline_ != nullptr)
        SDL_ReleaseGPUComputePipeline(device_, pipeline_);
}

bool CardTransformPass::grow(
    SDL_GPUBuffer*& buffer, std::size_t& capacity, std::size_t bytes, std::string& error
) {
    if (bytes <= capacity && buffer != nullptr)
        return true;
    if (buffer != nullptr)
        SDL_ReleaseGPUBuffer(device_, buffer);
    if (bytes > largest_buffer_bytes) {
        buffer = nullptr;
        capacity = 0;
        error = "card transform: too many vertices for one pass";
        return false;
    }
    capacity = std::min(std::max(bytes + bytes / 2, least_buffer_bytes), largest_buffer_bytes);
    SDL_GPUBufferCreateInfo info{};
    // The pass writes only its own output; it reads every other buffer.
    info.usage = &buffer == &own_output_ ? SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE
                                         : SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ;
    info.size = static_cast<Uint32>(capacity);
    buffer = SDL_CreateGPUBuffer(device_, &info);
    if (buffer == nullptr) {
        capacity = 0;
        error = std::string("card transform: no buffer: ") + SDL_GetError();
        return false;
    }
    return true;
}

bool CardTransformPass::open(SDL_GPUDevice* device, std::string& error) {
    if (device_ != nullptr) {
        error = "card transform: already open";
        return false;
    }
    device_ = device;
    SDL_GPUComputePipelineCreateInfo info{};
    if ((SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_MSL) != 0) {
        info.code = reinterpret_cast<const Uint8*>(card_transform_compute_msl);
        info.code_size = sizeof(card_transform_compute_msl) - 1;
        info.entrypoint = "main0";
        info.format = SDL_GPU_SHADERFORMAT_MSL;
    } else if ((SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_SPIRV) != 0) {
        info.code = card_transform_compute_spirv;
        info.code_size = sizeof(card_transform_compute_spirv);
        info.entrypoint = "main";
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    } else {
        error = "card transform: the device takes neither SPIR-V nor MSL";
        return false;
    }
    info.num_readonly_storage_buffers = 4;
    info.num_readwrite_storage_buffers = 1;
    info.threadcount_x = card_transform_group;
    info.threadcount_y = 1;
    info.threadcount_z = 1;
    pipeline_ = SDL_CreateGPUComputePipeline(device, &info);
    if (pipeline_ == nullptr) {
        error = std::string("card transform: no compute pipeline: ") + SDL_GetError();
        return false;
    }

    const std::vector<uint32_t> table = present::gpu_world::card_angle_table();
    const std::size_t bytes = table.size() * sizeof(uint32_t);
    std::size_t angle_capacity = 0;
    if (!grow(angles_, angle_capacity, bytes, error) ||
        !grow_transfer(
            device_, upload_, upload_capacity_, bytes, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, error
        ))
        return false;
    void* mapped = SDL_MapGPUTransferBuffer(device, upload_, false);
    if (mapped == nullptr) {
        error = std::string("card transform: no upload: ") + SDL_GetError();
        return false;
    }
    std::memcpy(mapped, table.data(), bytes);
    SDL_UnmapGPUTransferBuffer(device, upload_);
    SDL_GPUCommandBuffer* command = SDL_AcquireGPUCommandBuffer(device);
    if (command == nullptr) {
        error = std::string("card transform: no command buffer: ") + SDL_GetError();
        return false;
    }
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(command);
    const SDL_GPUTransferBufferLocation from{upload_, 0};
    const SDL_GPUBufferRegion to{angles_, 0, static_cast<Uint32>(bytes)};
    SDL_UploadToGPUBuffer(copy, &from, &to, false);
    SDL_EndGPUCopyPass(copy);
    ready_ = submit_and_wait(device, command, error);
    return ready_;
}

bool CardTransformPass::prepare(
    std::span<const uint32_t> type_vertices,
    uint64_t revision,
    std::span<const uint32_t> records,
    std::span<const CardPlacement> placements,
    bool floats,
    std::string& error
) {
    type_bytes_ = record_bytes_ = placement_bytes_ = 0;
    vertex_count_ = 0;
    types_ = false;
    if (pipeline_ == nullptr) {
        error = "card transform: not open";
        return false;
    }
    if (records.size() % present::gpu_world::card_piece_words != 0 ||
        type_vertices.size() % present::gpu_world::card_type_vertex_words != 0) {
        error = "card transform: a partial record or vertex";
        return false;
    }
    uint64_t vertices = 0;
    for (const CardPlacement& placement : placements)
        vertices += placement.vertex_count;
    if (vertices > std::numeric_limits<uint32_t>::max() / 3) {
        error = "card transform: too many vertices for one pass";
        return false;
    }
    // Vertices added after those the card holds of the same revision go up
    // alone, where its buffer holds them all; any others go up whole.
    const bool kept = revision == revision_ && type_vertices_ != nullptr &&
                      type_words_ <= type_vertices.size() &&
                      type_vertices.size_bytes() <= type_capacity_;
    const std::size_t type_from = kept ? type_words_ * sizeof(uint32_t) : 0;
    const bool types = type_vertices.size_bytes() != type_from || !kept;
    const std::size_t type_bytes = type_vertices.size_bytes() - type_from;
    // Until this frame's go up, the card is not known to hold any.
    if (!kept) {
        revision_ = 0;
        type_words_ = 0;
    }
    const std::size_t record_bytes = records.size_bytes();
    const std::size_t placement_bytes =
        (card_placement_header_words + placements.size() * card_placement_words) * sizeof(uint32_t);
    if ((!kept && !grow(type_vertices_, type_capacity_, type_vertices.size_bytes(), error)) ||
        !grow(records_, record_capacity_, record_bytes, error) ||
        !grow(placements_, placement_capacity_, placement_bytes, error) ||
        !grow_transfer(
            device_,
            upload_,
            upload_capacity_,
            type_bytes + record_bytes + placement_bytes,
            SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
            error
        ))
        return false;
    auto* mapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(device_, upload_, true));
    if (mapped == nullptr) {
        error = std::string("card transform: no upload: ") + SDL_GetError();
        return false;
    }
    if (type_bytes != 0)
        std::memcpy(
            mapped, reinterpret_cast<const uint8_t*>(type_vertices.data()) + type_from, type_bytes
        );
    if (record_bytes != 0)
        std::memcpy(mapped + type_bytes, records.data(), record_bytes);
    auto* words = reinterpret_cast<uint32_t*>(mapped + type_bytes + record_bytes);
    *words++ = static_cast<uint32_t>(placements.size());
    *words++ = static_cast<uint32_t>(vertices);
    *words++ = static_cast<uint32_t>(records.size() / present::gpu_world::card_piece_words);
    *words++ = floats ? 1U : 0U;
    uint32_t first = 0;
    for (const CardPlacement& placement : placements) {
        *words++ = placement.type_vertex;
        *words++ = placement.record;
        *words++ = first;
        *words++ = placement.output_word;
        first += placement.vertex_count;
    }
    SDL_UnmapGPUTransferBuffer(device_, upload_);
    type_from_ = static_cast<uint32_t>(type_from);
    type_bytes_ = static_cast<uint32_t>(type_bytes);
    record_bytes_ = static_cast<uint32_t>(record_bytes);
    placement_bytes_ = static_cast<uint32_t>(placement_bytes);
    vertex_count_ = static_cast<uint32_t>(vertices);
    // The card holds them once upload() has copied them.
    types_ = types;
    next_revision_ = revision;
    next_type_words_ = type_vertices.size();
    return true;
}

void CardTransformPass::upload(SDL_GPUCopyPass* copy) {
    if (placement_bytes_ == 0)
        return;
    oa::base::card_copies::sent(std::size_t{type_bytes_} + record_bytes_ + placement_bytes_);
    if (types_) {
        revision_ = next_revision_;
        type_words_ = next_type_words_;
        types_ = false;
    }
    // The types' vertices stay, and those added go after them; written
    // whole, they are cycled. The records and placements are written whole,
    // cycled, since a frame left on the card may still be reading the frame
    // before's.
    if (type_bytes_ != 0) {
        const SDL_GPUTransferBufferLocation source{upload_, 0};
        const SDL_GPUBufferRegion destination{type_vertices_, type_from_, type_bytes_};
        SDL_UploadToGPUBuffer(copy, &source, &destination, type_from_ == 0);
    }
    if (record_bytes_ != 0) {
        const SDL_GPUTransferBufferLocation source{upload_, type_bytes_};
        const SDL_GPUBufferRegion destination{records_, 0, record_bytes_};
        SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    }
    const SDL_GPUTransferBufferLocation source{upload_, type_bytes_ + record_bytes_};
    const SDL_GPUBufferRegion destination{placements_, 0, placement_bytes_};
    SDL_UploadToGPUBuffer(copy, &source, &destination, true);
}

void CardTransformPass::dispatch(SDL_GPUCommandBuffer* command, SDL_GPUBuffer* output) {
    if (vertex_count_ == 0)
        return;
    SDL_GPUStorageBufferReadWriteBinding written{};
    written.buffer = output;
    written.cycle = false;
    SDL_GPUComputePass* pass = SDL_BeginGPUComputePass(command, nullptr, 0, &written, 1);
    SDL_BindGPUComputePipeline(pass, pipeline_);
    SDL_GPUBuffer* read[4] = {angles_, type_vertices_, records_, placements_};
    SDL_BindGPUComputeStorageBuffers(pass, 0, read, 4);
    SDL_DispatchGPUCompute(
        pass, (vertex_count_ + card_transform_group - 1) / card_transform_group, 1, 1
    );
    SDL_EndGPUComputePass(pass);
}

bool CardTransformPass::place(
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
) {
    output.clear();
    CardTransformTimes measured;
    auto started = Clock::now();
    const std::size_t output_bytes = output_words * sizeof(uint32_t);
    if (!prepare(type_vertices, revision, records, placements, floats, error) ||
        !grow(own_output_, own_output_capacity_, output_bytes, error) ||
        !grow_transfer(
            device_,
            download_,
            download_capacity_,
            output_bytes,
            SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
            error
        ))
        return false;
    measured.upload_ms = milliseconds_since(started);

    started = Clock::now();
    SDL_GPUCommandBuffer* command = SDL_AcquireGPUCommandBuffer(device_);
    if (command == nullptr) {
        error = std::string("card transform: no command buffer: ") + SDL_GetError();
        return false;
    }
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(command);
    upload(copy);
    SDL_EndGPUCopyPass(copy);
    for (uint32_t repeat = 0; repeat < std::max<uint32_t>(repeats, 1); ++repeat)
        dispatch(command, own_output_);
    if (output_bytes != 0) {
        copy = SDL_BeginGPUCopyPass(command);
        const SDL_GPUBufferRegion source{own_output_, 0, static_cast<Uint32>(output_bytes)};
        const SDL_GPUTransferBufferLocation destination{download_, 0};
        SDL_DownloadFromGPUBuffer(copy, &source, &destination);
        oa::base::card_copies::taken(output_bytes);
        SDL_EndGPUCopyPass(copy);
    }
    if (!submit_and_wait(device_, command, error))
        return false;
    measured.card_ms = milliseconds_since(started);

    started = Clock::now();
    if (output_bytes != 0) {
        const auto* read_back =
            static_cast<const uint32_t*>(SDL_MapGPUTransferBuffer(device_, download_, false));
        if (read_back == nullptr) {
            error = std::string("card transform: no read-back: ") + SDL_GetError();
            return false;
        }
        output.assign(read_back, read_back + output_words);
        SDL_UnmapGPUTransferBuffer(device_, download_);
    }
    measured.readback_ms = milliseconds_since(started);
    if (times != nullptr)
        *times = measured;
    return true;
}

} // namespace oa::app
