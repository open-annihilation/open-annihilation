// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Answer the main menu's questions for the two example shader packages.
// On a snapshot run draw the same commander with the current installation.
#include "mod_install_state.hpp"

#include "oa/app/package_install/inbox.hpp"
#include "oa/present/shader_packs/compile.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"
#include "oa/ui/oa_layer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace oa::app {

void Runtime::check_shader_install() {
    if (!options_.preferences_file || !options_.user_folder || user_folder_.empty())
        throw std::runtime_error("The shader check needs a preferences file and a player folder.");
    if (!options_.snapshot.empty()) {
        using oa::ui::engine_settings::Renderer;
        namespace shaders = oa::present::shader_packs;
        load(Screen::main_menu);
        start_benchmark_skirmish();
        if (!match_)
            throw std::runtime_error("The shader check could not start a skirmish.");
        select_local_commander();
        const auto commander = selected_match_unit_;
        if (!commander)
            throw std::runtime_error("The shader check needs a commander.");
        clear_local_selection();
        center_camera_on_unit(commander);
        auto& unit = match_->world().record.units[commander];
        const auto solid = unit.state_flags;
        unit.state_flags = static_cast<uint8_t>(solid | OA_UNIT_STATE_CLOAKED);
        auto settings = engine_settings();
        settings.allow_full_3d = true;
        const auto picture = [&](const char* file) {
            render_match_surface();
            if (match_world_cpu_.rgb.empty() || live_renderer_failed())
                throw std::runtime_error(std::string("Could not draw ") + file);
            write_ppm(options_.snapshot / file, match_world_cpu_);
        };
        // Exercise the accelerated tier on SDL's software renderer as well.
        options_.force_capable = true;
        settings.set_renderer(Renderer::software);
        apply_engine_settings(settings);
        picture("software.ppm");
        settings.set_renderer(Renderer::hardware_2d);
        apply_engine_settings(settings);
        if (active_renderer() != Renderer::hardware_2d)
            throw std::runtime_error("The shader check could not select Hardware 2D.");
        picture("hardware.ppm");
        // The turned frames draw off screen, independently of the window's tier.
        options_.headless_check = true;
        settings.set_renderer(Renderer::full_3d);
        apply_engine_settings(settings);
        set_live_renderer_legacy(false);
        constexpr float yaw = 20, pitch = -53;
        if (!turn_live_camera(yaw, pitch))
            throw std::runtime_error("The shader check could not turn the camera.");
        // The first frame opens the device and compiles the installed shaders.
        render_match_surface();
        if (const auto* shading = shaders::bound_unit_shading())
            for (const auto& entry : shading->shaders())
                std::cout << "Bound unit shader: " << entry.shader.manifest.id << '\n';
        if (live_renderer_unavailable() || !shaders::compiler_built()) {
            std::cout << "Shader check: no device or shader compiler\n";
            return;
        }
        if (!live_renderer_active() || live_renderer_failed())
            throw std::runtime_error("The shader check could not draw in Full 3D.");
#if SDL_VERSION_ATLEAST(3, 4, 0)
        std::cout << "Shader check: "
                  << SDL_GetStringProperty(
                         SDL_GetGPUDeviceProperties(turned_view_device()),
                         SDL_PROP_GPU_DEVICE_NAME_STRING,
                         "unknown device"
                     )
                  << '\n';
#endif
        picture("cloaked.ppm");
        unit.state_flags = solid;
        picture("solid.ppm");
        unit.damage_countdown = shaders::damage_countdown_ticks;
        picture("damaged.ppm");
        unit.damage_countdown = 0;
        unit.state_flags = static_cast<uint8_t>(solid | OA_UNIT_STATE_CLOAKED);
        set_live_renderer_legacy(true);
        if (!turn_live_camera(yaw, pitch))
            throw std::runtime_error("The shader check could not turn the Legacy 3D camera.");
        picture("legacy.ppm");
        return;
    }
    auto& state = mod_install_state();
    state.check_shows_prompts = true;
    load(Screen::main_menu);
    const auto answer = [&](std::string_view title, package_install::Answer choice) {
        constexpr int most_frames = 400;
        for (int frame = 0; frame < most_frames; ++frame) {
            tell_mod_installs();
            if (!state.prompt || state.stage == ModInstallState::Stage::unpacking)
                continue;
            const auto& question = state.prompt->question();
            if (question.title != title) {
                std::string reason = question.title;
                for (const auto& line : question.paragraphs)
                    reason += "\n" + line.text;
                throw std::runtime_error(reason);
            }
            const auto button = std::ranges::find(state.answers, choice);
            if (button == state.answers.end())
                throw std::runtime_error("Missing shader install button.");
            answer_mod_install_prompt(static_cast<int32_t>(button - state.answers.begin()));
            return;
        }
        throw std::runtime_error("No shader prompt: " + std::string(title));
    };
    for (const auto* name : {"cloak.oashader", "flash.oashader"}) {
        const auto file = user_folder_ / name;
        if (!package_install::opens_file(file))
            throw std::runtime_error("The game does not recognise the shader package.");
        package_install::post_opened_file(file);
        answer("INSTALL SHADER", package_install::Answer::alongside);
        answer("SHADER INSTALLED", package_install::Answer::ok);
    }
}

} // namespace oa::app
