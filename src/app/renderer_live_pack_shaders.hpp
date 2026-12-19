// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// The live renderer's graphics pack shaders (renderer_live_gpu.cpp): each
// installed unit shader compiled for the device, its pipeline beside the
// scene's, and the picture behind the units they draw.

#include "oa/present/shader_packs/unit_shading.hpp"

#include <SDL3/SDL_gpu.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace oa::app::renderer_live_gpu {

/// The text of the scene's fragment stage (shaders/live_scene_fragment.glsl),
/// which a unit shader is compiled inside, so that its `standard` is the
/// colour the scene draws.
///
/// @return the GLSL text
[[nodiscard]] std::string_view standard_unit_stage() noexcept;

/// The scene pipeline's description, kept with the arrays it points at, so
/// that a shader's pipeline can be made from it on a later frame.
struct ScenePipelineDescription {
    SDL_GPUGraphicsPipelineCreateInfo info{};
    std::array<SDL_GPUVertexAttribute, 8> attributes{};
    SDL_GPUVertexBufferDescription vertex{};
    SDL_GPUColorTargetDescription colour{};
};

/// The device's pack shaders.
struct PackShaderResources {
    SDL_GPUDevice* device{};
    /// The set the shaders below were made for; another set makes them again.
    const present::shader_packs::UnitShading* shading{};
    std::vector<SDL_GPUShader*> shaders{};             ///< by shader; null for none
    std::vector<SDL_GPUGraphicsPipeline*> pipelines{}; ///< by shader; null until made
    bool described{};                                  ///< `scene` holds the pipeline's
    ScenePipelineDescription scene{};
    /// A copy of the picture drawn before the shaded units, for `oa_scene`,
    /// one sample a pixel, the colour's size.
    SDL_GPUTexture* behind{};
    uint32_t behind_width{};
    uint32_t behind_height{};

    PackShaderResources() = default;
    PackShaderResources(const PackShaderResources&) = delete;
    PackShaderResources& operator=(const PackShaderResources&) = delete;
    /// Releases the pipelines, shaders and picture before the device.
    ~PackShaderResources();

    /// Releases the pipelines, which the scene's next description makes again.
    void release_pipelines() noexcept;
};

/// Keeps the scene pipeline's description, releasing the shaders' pipelines
/// made from an earlier one.
///
/// @param[in,out] pack the device's pack shaders
/// @param device the device
/// @param scene the scene pipeline's description, whose arrays are copied
void describe_scene_pipeline(
    PackShaderResources& pack, SDL_GPUDevice* device, const SDL_GPUGraphicsPipelineCreateInfo& scene
);

/// Compiles every untried shader of a set for the device, marking each
/// ready or failed. A shader that fails is noted once in the log,
/// `graphics pack PACK: SHADER: WHY`, and its units keep their own look.
///
/// @param[in,out] pack the device's pack shaders
/// @param device the device
/// @param[in,out] shading the bound set
void prepare_pack_shaders(
    PackShaderResources& pack, SDL_GPUDevice* device, present::shader_packs::UnitShading& shading
);

/// The pipeline a ready shader draws with, made from the scene's on first
/// use.
///
/// @param[in,out] pack the device's pack shaders
/// @param shader the shader's index
/// @return the pipeline, or null where it cannot be made
[[nodiscard]] SDL_GPUGraphicsPipeline* pack_pipeline(PackShaderResources& pack, std::size_t shader);

/// Makes the picture behind the shaded units at a size, keeping one already
/// that size.
///
/// @param[in,out] pack the device's pack shaders
/// @param width the colour's width
/// @param height the colour's height
/// @return the picture, or null where it cannot be made
[[nodiscard]] SDL_GPUTexture*
behind_picture(PackShaderResources& pack, uint32_t width, uint32_t height);

} // namespace oa::app::renderer_live_gpu
