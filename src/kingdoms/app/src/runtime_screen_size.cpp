// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The size the game shows at: the battle's own frame, a Screen size the
// player chooses, and what Settings says of the window and the renderer.

#include "runtime_calls.hpp"

#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

namespace runtime_calls {

namespace {

namespace graphics = oa::ui::engine_settings;

/// Returns a size of the window as the Screen size setting keeps one.
///
/// @param size the size, in display units
/// @return the size, each side held to the longest the setting keeps
graphics::ScreenSize setting_size(options::Size size) {
    const auto side = [](int32_t length) {
        return static_cast<uint16_t>(std::clamp<int32_t>(length, 0, graphics::longest_screen_side));
    };
    return {side(size.width), side(size.height)};
}

/// Tells Settings which renderer draws, and why not the one asked for.
///
/// @param runtime the running session, with its window open
void update_acceleration(Runtime& runtime) {
    runtime.overlay.acceleration = runtime.window->acceleration(
        runtime.ground.renderer().value_or(graphics::Renderer::software)
    );
}

} // namespace

void update_battle_size(Runtime& runtime) {
    const auto choice = oa::app::shell::window_choice();
    options::Size size{choice.resolution.x, choice.resolution.y};
    if (size == options::Size{})
        size = runtime.window ? runtime.window->size()
                              : options::Size{choice.stored.width, choice.stored.height};
    // The battle is as large as the window where the renderer's textures are,
    // whichever renderer draws it, so changing that leaves its size alone.
    const auto edge = runtime.window ? static_cast<int32_t>(runtime.window->texture_limit()) : 0;
    const int32_t longest = std::max(size.width, size.height);
    const int32_t limit = edge == 0 ? longest : std::min(edge, longest);
    const int32_t extent = std::max(longest, 1);
    std::pair battle{
        std::max(runtime.screen.width, size.width * limit / extent),
        std::max(runtime.screen.height, size.height * limit / extent)
    };
    // A phone battle is shorter than the menu, so it takes the size the
    // launch carried.
    if (runtime.launch != nullptr &&
        phone_battle_size(runtime.launch->match_width, runtime.launch->match_height))
        battle = {runtime.launch->match_width, runtime.launch->match_height};
    // A battle at the menu's own size is what the game does by itself.
    const std::pair menu{runtime.screen.width, runtime.screen.height};
    const bool changed = runtime.ground.viewport.value_or(menu) != battle;
    runtime.ground.viewport = battle;
    if (!changed)
        return;
    runtime.pending.push_back(
        "Battle frame: " + std::to_string(battle.first) + "x" + std::to_string(battle.second)
    );
}

void follow_window(Runtime& runtime) {
    if (!runtime.window)
        return;
    if (const auto size = runtime.window->size(); size != runtime.window_size) {
        runtime.window_size = size;
        update_battle_size(runtime);
    }
    // An open dialog keeps what it opened with.
    if (runtime.overlay.modal())
        return;
    auto& shown = runtime.overlay.window;
    shown.offered = runtime.window->offered_sizes();
    shown.size.reset();
    if (!runtime.window->full_screen())
        shown.size = setting_size(runtime.window_size);
    update_acceleration(runtime);
}

void take_screen_choice(Runtime& runtime, graphics::ScreenSize size) {
    oa::app::shell::choose_screen_size(size);
    apply_screen_choice(&runtime, size);
}

void apply_screen_choice(void* context, graphics::ScreenSize size) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    if (runtime.window)
        runtime.window->resize(size);
    update_battle_size(runtime);
}

void apply_render_tier(
    void* context, graphics::Renderer /*renderer*/, graphics::HardwareAcceleration /*acceleration*/
) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    if (runtime.window)
        runtime.window->forget_drawn();
}

options::ScreenSizes offered_sizes(const Runtime& runtime) {
    options::ScreenSizes sizes;
    const auto add = [&](graphics::ScreenSize size) {
        if (size != graphics::desktop_screen_size)
            sizes.offered.push_back({size.width, size.height});
    };
    const auto stored = oa::app::shell::window_choice().stored;
    sizes.shown = {stored.width, stored.height};
    if (!runtime.window) {
        std::ranges::for_each(graphics::screen_sizes, add);
        return sizes;
    }
    std::ranges::for_each(runtime.window->offered_sizes(), add);
    // A window at a size of its own shows that, as Settings does.
    const options::Size asked = stored == graphics::desktop_screen_size
                                    ? options::Size{runtime.screen.width, runtime.screen.height}
                                    : sizes.shown;
    if (!runtime.window->full_screen() && runtime.window->size() != asked)
        sizes.shown = runtime.window->size();
    return sizes;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
