// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Answer the main menu's questions for the two example shader packages.
#include "mod_install_state.hpp"

#include "oa/app/package_install/inbox.hpp"
#include "oa/ui/oa_layer.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <string_view>

namespace oa::app {

void Runtime::check_shader_install() {
    if (!options_.preferences_file || !options_.user_folder || user_folder_.empty())
        throw std::runtime_error("The shader check needs a preferences file and a player folder.");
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
