// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Compiles the installed unit shaders for the live renderer's device and
// makes their pipelines from the scene's.

#include "renderer_live_pack_shaders.hpp"

#include "oa/present/shader_packs/compile.hpp"

#include <algorithm>
#include <iostream>
#include <string>

namespace oa::app::renderer_live_gpu {
namespace {

namespace shaders = present::shader_packs;

/// Releases one shader's handles at an index.
void release_shader(PackShaderResources& pack, std::size_t index) noexcept {
    if (index < pack.pipelines.size() && pack.pipelines[index]) {
        SDL_ReleaseGPUGraphicsPipeline(pack.device, pack.pipelines[index]);
        pack.pipelines[index] = nullptr;
    }
    if (index < pack.shaders.size() && pack.shaders[index]) {
        SDL_ReleaseGPUShader(pack.device, pack.shaders[index]);
        pack.shaders[index] = nullptr;
    }
}

/// Releases every shader's handles.
void release_shaders(PackShaderResources& pack) noexcept {
    for (std::size_t index = 0; index < pack.shaders.size(); ++index)
        release_shader(pack, index);
    pack.shaders.clear();
    pack.pipelines.clear();
}

} // namespace

PackShaderResources::~PackShaderResources() {
    if (!device)
        return;
    release_shaders(*this);
    if (behind)
        SDL_ReleaseGPUTexture(device, behind);
}

void PackShaderResources::release_pipelines() noexcept {
    for (auto& pipeline : pipelines) {
        if (pipeline)
            SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
        pipeline = nullptr;
    }
}

void describe_scene_pipeline(
    PackShaderResources& pack, SDL_GPUDevice* device, const SDL_GPUGraphicsPipelineCreateInfo& scene
) {
    pack.device = device;
    pack.release_pipelines();
    auto& kept = pack.scene;
    kept.info = scene;
    const uint32_t attributes = std::min<uint32_t>(
        scene.vertex_input_state.num_vertex_attributes,
        static_cast<uint32_t>(kept.attributes.size())
    );
    for (uint32_t index = 0; index < attributes; ++index)
        kept.attributes[index] = scene.vertex_input_state.vertex_attributes[index];
    kept.info.vertex_input_state.num_vertex_attributes = attributes;
    kept.info.vertex_input_state.vertex_attributes = kept.attributes.data();
    kept.vertex = *scene.vertex_input_state.vertex_buffer_descriptions;
    kept.info.vertex_input_state.vertex_buffer_descriptions = &kept.vertex;
    kept.info.vertex_input_state.num_vertex_buffers = 1;
    kept.colour = *scene.target_info.color_target_descriptions;
    kept.info.target_info.color_target_descriptions = &kept.colour;
    kept.info.target_info.num_color_targets = 1;
    pack.described = true;
}

void prepare_pack_shaders(
    PackShaderResources& pack, SDL_GPUDevice* device, shaders::UnitShading& shading
) {
    const auto installed = shading.shaders();
    if (pack.device != device || pack.shading != &shading ||
        pack.shaders.size() != installed.size()) {
        if (pack.device == device)
            release_shaders(pack);
        pack.device = device;
        pack.shading = &shading;
        pack.shaders.assign(installed.size(), nullptr);
        pack.pipelines.assign(installed.size(), nullptr);
        // A set made for another device or context is compiled again here.
        for (std::size_t index = 0; index < installed.size(); ++index)
            if (shading.state(index) == shaders::ShaderState::ready)
                shading.set_state(index, shaders::ShaderState::untried);
    }
    const bool metal = (SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_MSL) != 0;
    for (std::size_t index = 0; index < installed.size(); ++index) {
        if (shading.state(index) != shaders::ShaderState::untried)
            continue;
        release_shader(pack, index);
        const shaders::InstalledShader& entry = installed[index];
        shaders::Compiled compiled;
        std::string error;
        if (shaders::compile_unit_shader(entry.shader, standard_unit_stage(), compiled, error)) {
            SDL_GPUShaderCreateInfo info{};
            if (metal) {
                info.code = reinterpret_cast<const Uint8*>(compiled.msl.data());
                info.code_size = compiled.msl.size();
                info.entrypoint = "main0";
                info.format = SDL_GPU_SHADERFORMAT_MSL;
            } else {
                info.code = reinterpret_cast<const Uint8*>(compiled.spirv.data());
                info.code_size = compiled.spirv.size() * sizeof(uint32_t);
                info.entrypoint = "main";
                info.format = SDL_GPU_SHADERFORMAT_SPIRV;
            }
            info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
            info.num_samplers = shaders::stage_samplers;
            info.num_uniform_buffers = shaders::stage_uniform_blocks;
            pack.shaders[index] = SDL_CreateGPUShader(device, &info);
            if (!pack.shaders[index])
                error = entry.shader.manifest.source +
                        ": the graphics card refused it: " + SDL_GetError();
        }
        if (pack.shaders[index]) {
            shading.set_state(index, shaders::ShaderState::ready);
            std::cerr << "open-annihilation: graphics pack " << entry.pack_id << ": "
                      << entry.shader.manifest.id << ": ready for " << (metal ? "Metal" : "Vulkan")
                      << '\n';
            continue;
        }
        shading.set_state(index, shaders::ShaderState::failed);
        std::cerr << "open-annihilation: graphics pack " << entry.pack_id << ": "
                  << entry.shader.manifest.id << ": " << error
                  << "; the shader is passed over and its units keep their own look\n";
    }
}

SDL_GPUGraphicsPipeline* pack_pipeline(PackShaderResources& pack, std::size_t shader) {
    if (!pack.described || shader >= pack.shaders.size() || !pack.shaders[shader])
        return nullptr;
    if (!pack.pipelines[shader]) {
        auto info = pack.scene.info;
        info.fragment_shader = pack.shaders[shader];
        pack.pipelines[shader] = SDL_CreateGPUGraphicsPipeline(pack.device, &info);
    }
    return pack.pipelines[shader];
}

SDL_GPUTexture* behind_picture(PackShaderResources& pack, uint32_t width, uint32_t height) {
    if (pack.behind && pack.behind_width == width && pack.behind_height == height)
        return pack.behind;
    if (pack.behind)
        SDL_ReleaseGPUTexture(pack.device, pack.behind);
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    info.width = width;
    info.height = height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    pack.behind = SDL_CreateGPUTexture(pack.device, &info);
    pack.behind_width = pack.behind ? width : 0;
    pack.behind_height = pack.behind ? height : 0;
    return pack.behind;
}

} // namespace oa::app::renderer_live_gpu
