// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A card frame as the classic picture of the renderer seam.
#include "oa/app/shell/card_picture.hpp"

#include "oa/app/shell/renderer_picture.hpp"
#include "oa/present/renderer.hpp"

#include <cstdint>

namespace oa::app {

namespace {

/// The classic picture's frame while the card draws the battlefield: the
/// arguments of Executor::execute. The registered context is the executor.
struct ExecutorFrame {
    const card::CardFrame* frame{};
    SDL_Texture* target{};
    bool* ran{};
};

/// The card picture's own draw.
void draw_executor(void* context, const oa::present::renderer::Scene& scene) {
    auto* executor = static_cast<card::Executor*>(context);
    const auto* prepared = static_cast<const ExecutorFrame*>(scene.prepared);
    if (executor == nullptr || prepared == nullptr || prepared->frame == nullptr ||
        prepared->ran == nullptr)
        return;
    *prepared->ran = executor->execute(*prepared->frame, prepared->target);
}

/// The target's size, or no size when there is no target. No size does not
/// resize the session.
oa::present::renderer::View target_view(SDL_Texture* target) {
    if (target == nullptr)
        return {};
    float width = 0.0F;
    float height = 0.0F;
    if (!SDL_GetTextureSize(target, &width, &height) || width <= 0.0F || height <= 0.0F)
        return {};
    return {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
}

} // namespace

bool present_card(
    oa::ui::engine_settings::Renderer renderer,
    card::Executor& executor,
    const card::CardFrame& frame,
    SDL_Texture* target
) {
    const oa::ui::engine_settings::Renderer claimed =
        picture_path(renderer) == oa::present::renderer::Path::live
            ? renderer
            : oa::ui::engine_settings::Renderer::full_3d;
    oa::present::renderer::Hooks hooks;
    hooks.context = &executor;
    hooks.create_resources = picture_resources;
    hooks.resize = picture_resize;
    hooks.draw = draw_executor;
    hooks.teardown = picture_teardown;
    bind_engine_path(oa::present::renderer::Path::classic, claimed, hooks);
    bool ran = false;
    const ExecutorFrame prepared{&frame, target, &ran};
    if (!oa::present::renderer::present(
            oa::present::renderer::Path::classic, target_view(target), &prepared
        ))
        return false;
    return ran;
}

} // namespace oa::app
