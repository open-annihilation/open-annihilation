// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Binds the frame's sun shadow for the ground pass. A frame that draws one
// keeps a colour target the card fills with depth. A frame that does not
// binds one white texel, so the scene's three samplers stay legal.

#include "oa/present/gpu_world/sun_shadows.hpp"

#include <SDL3/SDL_gpu.h>

#include <cstdint>
#include <cstring>

namespace oa::app {

/// Drops a mask texture and the size it was made at.
inline void release_sun_shadow_texture(
    SDL_GPUDevice* device, SDL_GPUTexture*& texture, uint32_t& width, uint32_t& height
) {
    if (texture != nullptr) {
        SDL_ReleaseGPUTexture(device, texture);
        texture = nullptr;
    }
    width = 0;
    height = 0;
}

/// Grows the mask upload until it holds `bytes`. A buffer that already does
/// is left as it is. A create that fails leaves the upload empty.
template <typename Resources>
void grow_sun_shadow_upload(Resources& resources, uint32_t bytes) {
    if (resources.sun_upload_bytes >= bytes)
        return;
    if (resources.sun_upload != nullptr) {
        SDL_ReleaseGPUTransferBuffer(resources.device, resources.sun_upload);
        resources.sun_upload = nullptr;
    }
    resources.sun_upload_bytes = 0;
    const SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
    resources.sun_upload = SDL_CreateGPUTransferBuffer(resources.device, &info);
    if (resources.sun_upload != nullptr)
        resources.sun_upload_bytes = bytes;
}

/// Copies one picture into a texture through the frame's upload.
template <typename Resources>
bool send_sun_shadow_texels(
    Resources& resources,
    SDL_GPUCopyPass* copy,
    SDL_GPUTexture* texture,
    const uint8_t* texels,
    uint32_t width,
    uint32_t height
) {
    if (texture == nullptr || texels == nullptr || copy == nullptr)
        return false;
    const uint32_t bytes = oa::present::gpu_world::sun_shadow_texel_bytes(width, height);
    if (resources.sun_upload_bytes < bytes)
        grow_sun_shadow_upload(resources, bytes);
    if (resources.sun_upload == nullptr || resources.sun_upload_bytes < bytes)
        return false;
    void* mapped = SDL_MapGPUTransferBuffer(resources.device, resources.sun_upload, false);
    if (mapped == nullptr)
        return false;
    std::memcpy(mapped, texels, bytes);
    SDL_UnmapGPUTransferBuffer(resources.device, resources.sun_upload);
    const SDL_GPUTextureTransferInfo source{resources.sun_upload, 0, width, height};
    const SDL_GPUTextureRegion destination{texture, 0, 0, 0, 0, 0, width, height, 1};
    SDL_UploadToGPUTexture(copy, &source, &destination, false);
    return true;
}

/// Makes the white texel once, recreates the shadow map when its size
/// changes, and chooses which of them the ground pass samples. The map is
/// a colour target the sun pass clears and draws. It is not uploaded.
template <typename Resources, typename MakeTexture>
void upload_sun_shadow_mask(Resources& resources, SDL_GPUCopyPass* copy, MakeTexture make) {
    namespace gpu = oa::present::gpu_world;
    const gpu::SunShadowView view = gpu::sun_shadow_view();
    const uint32_t edge = view.draw ? static_cast<uint32_t>(view.resolution) : 0u;
    if (resources.sun_white == nullptr)
        resources.sun_white = make(
            resources.device,
            1,
            1,
            SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
            SDL_GPU_TEXTUREUSAGE_SAMPLER
        );
    if (!resources.sun_white_ready && resources.sun_white != nullptr &&
        send_sun_shadow_texels(
            resources, copy, resources.sun_white, gpu::sun_shadow_white_texels(), 1, 1
        ))
        resources.sun_white_ready = true;
    const bool size_changed = resources.sun_mask_width != edge || resources.sun_mask_height != edge;
    if (!view.draw || size_changed) {
        release_sun_shadow_texture(
            resources.device,
            resources.sun_mask,
            resources.sun_mask_width,
            resources.sun_mask_height
        );
        if (resources.sun_depth != nullptr) {
            SDL_ReleaseGPUTexture(resources.device, resources.sun_depth);
            resources.sun_depth = nullptr;
        }
    }
    if (view.draw && resources.sun_mask == nullptr) {
        resources.sun_mask = make(
            resources.device,
            edge,
            edge,
            SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
            SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER
        );
        resources.sun_depth = make(
            resources.device,
            edge,
            edge,
            SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
            SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET
        );
        if (resources.sun_mask != nullptr && resources.sun_depth != nullptr) {
            resources.sun_mask_width = edge;
            resources.sun_mask_height = edge;
        } else {
            release_sun_shadow_texture(
                resources.device,
                resources.sun_mask,
                resources.sun_mask_width,
                resources.sun_mask_height
            );
            if (resources.sun_depth != nullptr) {
                SDL_ReleaseGPUTexture(resources.device, resources.sun_depth);
                resources.sun_depth = nullptr;
            }
        }
    }
    if (!view.draw || resources.sun_mask == nullptr)
        resources.sun_bound = resources.sun_white;
    else
        resources.sun_bound = resources.sun_mask;
}

} // namespace oa::app
