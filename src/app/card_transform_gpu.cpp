// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "card_transform_gpu.hpp"

#include "oa/present/gpu_world/card_rotation.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace oa::app {
namespace {

#include "card_transform_shaders.inc"

using Clock = std::chrono::steady_clock;

double milliseconds_since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

/// The largest buffer the pass asks for: under 4 GiB, which SDL's sizes hold.
constexpr std::size_t largest_buffer_bytes = std::size_t{0xffff'ffffU} & ~std::size_t{15};

SDL_GPUBuffer*
create_buffer(SDL_GPUDevice* device, SDL_GPUBufferUsageFlags usage, std::size_t bytes) {
    SDL_GPUBufferCreateInfo info{};
    info.usage = usage;
    info.size = static_cast<Uint32>(bytes);
    return SDL_CreateGPUBuffer(device, &info);
}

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

} // namespace

CardTransformPass::~CardTransformPass() {
    if (device_ == nullptr)
        return;
    release_buffers();
    if (angles_ != nullptr)
        SDL_ReleaseGPUBuffer(device_, angles_);
    if (pipeline_ != nullptr)
        SDL_ReleaseGPUComputePipeline(device_, pipeline_);
}

void CardTransformPass::release_buffers() {
    for (SDL_GPUBuffer** buffer : {&pieces_, &vertices_, &placed_}) {
        if (*buffer != nullptr)
            SDL_ReleaseGPUBuffer(device_, *buffer);
        *buffer = nullptr;
    }
    for (SDL_GPUTransferBuffer** buffer : {&upload_, &download_}) {
        if (*buffer != nullptr)
            SDL_ReleaseGPUTransferBuffer(device_, *buffer);
        *buffer = nullptr;
    }
    record_capacity_ = 0;
    vertex_capacity_ = 0;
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
    info.num_readonly_storage_buffers = 3;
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
    angles_ = create_buffer(device, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, bytes);
    SDL_GPUTransferBuffer* upload =
        create_transfer(device, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes);
    bool ready = angles_ != nullptr && upload != nullptr;
    if (ready) {
        void* mapped = SDL_MapGPUTransferBuffer(device, upload, false);
        ready = mapped != nullptr;
        if (ready) {
            std::memcpy(mapped, table.data(), bytes);
            SDL_UnmapGPUTransferBuffer(device, upload);
        }
    }
    SDL_GPUCommandBuffer* command = ready ? SDL_AcquireGPUCommandBuffer(device) : nullptr;
    if (command != nullptr) {
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(command);
        const SDL_GPUTransferBufferLocation from{upload, 0};
        const SDL_GPUBufferRegion to{angles_, 0, static_cast<Uint32>(bytes)};
        SDL_UploadToGPUBuffer(copy, &from, &to, false);
        SDL_EndGPUCopyPass(copy);
        ready = submit_and_wait(device, command, error);
    } else if (ready) {
        ready = false;
    }
    if (upload != nullptr)
        SDL_ReleaseGPUTransferBuffer(device, upload);
    if (!ready && error.empty())
        error = std::string("card transform: the angle table did not reach the card: ") +
                SDL_GetError();
    return ready;
}

bool CardTransformPass::reserve(
    std::size_t record_words, std::size_t vertex_words, std::string& error
) {
    if (record_words <= record_capacity_ && vertex_words <= vertex_capacity_)
        return true;
    release_buffers();
    // Grown by half again, so that a slowly growing frame does not make
    // every buffer again each time.
    record_capacity_ = std::max<std::size_t>(record_words + record_words / 2, 64);
    vertex_capacity_ = std::max<std::size_t>(vertex_words + vertex_words / 2, 64);
    const std::size_t record_bytes = record_capacity_ * sizeof(uint32_t);
    const std::size_t vertex_bytes =
        (card_vertex_header_words + vertex_capacity_) * sizeof(uint32_t);
    const std::size_t placed_bytes = vertex_capacity_ * sizeof(uint32_t);
    if (record_bytes + vertex_bytes > largest_buffer_bytes || placed_bytes > largest_buffer_bytes) {
        error = "card transform: too many vertices for one pass";
        record_capacity_ = vertex_capacity_ = 0;
        return false;
    }
    pieces_ = create_buffer(device_, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, record_bytes);
    vertices_ = create_buffer(device_, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, vertex_bytes);
    placed_ = create_buffer(device_, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, placed_bytes);
    upload_ =
        create_transfer(device_, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, record_bytes + vertex_bytes);
    download_ = create_transfer(device_, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, placed_bytes);
    if (pieces_ == nullptr || vertices_ == nullptr || placed_ == nullptr || upload_ == nullptr ||
        download_ == nullptr) {
        error = std::string("card transform: no buffers: ") + SDL_GetError();
        release_buffers();
        return false;
    }
    return true;
}

bool CardTransformPass::place(
    std::span<const uint32_t> records,
    std::span<const uint32_t> vertices,
    std::vector<formats::objects3d::FixedVector3>& placed,
    CardTransformTimes* times,
    uint32_t repeats,
    std::string& error
) {
    placed.clear();
    if (pipeline_ == nullptr) {
        error = "card transform: not open";
        return false;
    }
    if (records.size() % present::gpu_world::card_piece_words != 0 ||
        vertices.size() % card_vertex_words != 0) {
        error = "card transform: a partial record or vertex";
        return false;
    }
    const std::size_t count = vertices.size() / card_vertex_words;
    if (count == 0)
        return true;
    // An empty record buffer is still bound: one record's worth of words.
    const std::size_t record_words =
        std::max<std::size_t>(records.size(), present::gpu_world::card_piece_words);
    if (!reserve(record_words, vertices.size(), error))
        return false;
    CardTransformTimes measured;

    auto started = Clock::now();
    auto* mapped = static_cast<uint32_t*>(SDL_MapGPUTransferBuffer(device_, upload_, true));
    if (mapped == nullptr) {
        error = std::string("card transform: no upload: ") + SDL_GetError();
        return false;
    }
    std::fill_n(mapped, record_words, 0U);
    std::copy(records.begin(), records.end(), mapped);
    uint32_t* header = mapped + record_words;
    header[0] = static_cast<uint32_t>(count);
    header[1] = static_cast<uint32_t>(records.size() / present::gpu_world::card_piece_words);
    header[2] = 0;
    header[3] = 0;
    std::copy(vertices.begin(), vertices.end(), header + card_vertex_header_words);
    SDL_UnmapGPUTransferBuffer(device_, upload_);
    measured.upload_ms = milliseconds_since(started);

    started = Clock::now();
    SDL_GPUCommandBuffer* command = SDL_AcquireGPUCommandBuffer(device_);
    if (command == nullptr) {
        error = std::string("card transform: no command buffer: ") + SDL_GetError();
        return false;
    }
    const auto record_bytes = static_cast<Uint32>(record_words * sizeof(uint32_t));
    const auto vertex_bytes =
        static_cast<Uint32>((card_vertex_header_words + vertices.size()) * sizeof(uint32_t));
    const auto placed_bytes = static_cast<Uint32>(vertices.size() * sizeof(uint32_t));
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(command);
    const SDL_GPUTransferBufferLocation record_source{upload_, 0};
    const SDL_GPUBufferRegion record_target{pieces_, 0, record_bytes};
    SDL_UploadToGPUBuffer(copy, &record_source, &record_target, true);
    const SDL_GPUTransferBufferLocation vertex_source{upload_, record_bytes};
    const SDL_GPUBufferRegion vertex_target{vertices_, 0, vertex_bytes};
    SDL_UploadToGPUBuffer(copy, &vertex_source, &vertex_target, true);
    SDL_EndGPUCopyPass(copy);
    const auto groups =
        static_cast<Uint32>((count + card_transform_group - 1) / card_transform_group);
    for (uint32_t repeat = 0; repeat < std::max<uint32_t>(repeats, 1); ++repeat) {
        SDL_GPUStorageBufferReadWriteBinding written{};
        written.buffer = placed_;
        written.cycle = false;
        SDL_GPUComputePass* pass = SDL_BeginGPUComputePass(command, nullptr, 0, &written, 1);
        SDL_BindGPUComputePipeline(pass, pipeline_);
        SDL_GPUBuffer* read[3] = {angles_, pieces_, vertices_};
        SDL_BindGPUComputeStorageBuffers(pass, 0, read, 3);
        SDL_DispatchGPUCompute(pass, groups, 1, 1);
        SDL_EndGPUComputePass(pass);
    }
    copy = SDL_BeginGPUCopyPass(command);
    const SDL_GPUBufferRegion placed_source{placed_, 0, placed_bytes};
    const SDL_GPUTransferBufferLocation placed_target{download_, 0};
    SDL_DownloadFromGPUBuffer(copy, &placed_source, &placed_target);
    SDL_EndGPUCopyPass(copy);
    if (!submit_and_wait(device_, command, error))
        return false;
    measured.card_ms = milliseconds_since(started);

    started = Clock::now();
    const auto* read_back =
        static_cast<const uint32_t*>(SDL_MapGPUTransferBuffer(device_, download_, false));
    if (read_back == nullptr) {
        error = std::string("card transform: no read-back: ") + SDL_GetError();
        return false;
    }
    placed.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        const uint32_t* point = read_back + index * card_vertex_words;
        std::memcpy(&placed[index].x, &point[0], sizeof(uint32_t));
        std::memcpy(&placed[index].y, &point[1], sizeof(uint32_t));
        std::memcpy(&placed[index].z, &point[2], sizeof(uint32_t));
    }
    SDL_UnmapGPUTransferBuffer(device_, download_);
    measured.readback_ms = milliseconds_since(started);
    if (times != nullptr)
        *times = measured;
    return true;
}

} // namespace oa::app
