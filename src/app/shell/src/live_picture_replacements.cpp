// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Binds installed face pictures, and the mod's own packs, before the live
// frame is built.
#include "oa/app/shell/live_picture_replacements.hpp"

#include "oa/app/package_install/oagfx.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

oa::present::renderer::Capabilities claims_of_full_picture(void*) {
    return oa::ui::engine_settings::renderer_info(oa::ui::engine_settings::Renderer::full_3d).can;
}

oa::present::renderer::Capabilities claims_of_legacy_picture(void*) {
    return oa::ui::engine_settings::renderer_info(oa::ui::engine_settings::Renderer::legacy_3d).can;
}

} // namespace

namespace oa::app {
namespace {

struct Held {
    bool resolved{false};
    std::filesystem::path user{};
    std::string playing_id{};
    oa::ui::engine_settings::Renderer renderer{};
    /// The mod's packs the lookup was read with.
    std::vector<std::filesystem::path> carried{};
    std::unique_ptr<oa::present::materials::Lookup> lookup{};
};

Held& held_replacements() {
    static Held held;
    return held;
}

/// Says what a lookup just read holds of each part of the installed packs.
///
/// @param renderer the renderer it was read for
/// @param lookup the lookup; null holds nothing
void say_held_parts(
    oa::ui::engine_settings::Renderer renderer, const oa::present::materials::Lookup* lookup
) {
    const oa::present::materials::Lookup::HeldParts held =
        lookup != nullptr ? lookup->held_parts() : oa::present::materials::Lookup::HeldParts{};
    std::cerr << "open-annihilation: graphics packs for "
              << oa::ui::engine_settings::renderer_info(renderer).word << ": "
              << (lookup != nullptr ? lookup->model_count() : 0) << " models of "
              << held.model_bytes << " bytes, pictures of " << held.picture_bytes
              << " bytes, materials of " << held.material_bytes << " bytes, " << held.suns
              << " suns, " << held.effects << " effect lists, " << held.shaders
              << " shader sources\n";
}

} // namespace

void forget_live_picture_replacements() {
    // The next bind reads the folder again. The lookup stays until that read
    // replaces it, so a caller cannot use the pointer after it was freed.
    held_replacements().resolved = false;
}

void bind_live_picture_replacements(
    oa::ui::engine_settings::Renderer renderer,
    const std::filesystem::path& user,
    std::string_view played_map,
    std::span<const std::filesystem::path> carried,
    std::string_view game
) {
    namespace gpu = oa::present::gpu_world;
    using oa::ui::engine_settings::Renderer;
    const oa::present::renderer::Capabilities can =
        oa::ui::engine_settings::renderer_info(renderer).can;
    Held& held = held_replacements();
    const auto playing_id = game.empty() ? oa::platform::game_in_play().id : game;
    // Whether the folders were read for this renderer, player, game and mod.
    const auto read_already = [&]() {
        return held.resolved && held.renderer == renderer && held.user == user &&
               held.playing_id == playing_id &&
               std::equal(held.carried.begin(), held.carried.end(), carried.begin(), carried.end());
    };
    const auto note_read = [&](const std::vector<std::string>& notes) {
        // Each pack or part passed over is said once a read, so a player can
        // tell why a picture shows the game's own.
        for (const std::string& note : notes)
            std::cerr << "open-annihilation: " << note << '\n';
        if (held.lookup != nullptr)
            say_held_parts(renderer, held.lookup.get());
        held.user = user;
        held.playing_id = std::string(playing_id);
        held.renderer = renderer;
        held.carried.assign(carried.begin(), carried.end());
        held.resolved = true;
    };
    if (!can.draws_on_card) {
        // The processor draws the battlefield: of a pack it draws the models.
        if (!gpu::models_apply(can)) {
            gpu::bind_model_replacements(nullptr);
            return;
        }
        if (!read_already()) {
            std::vector<std::string> notes;
            held.lookup = gpu::load_installed_replacements(
                can,
                user / std::filesystem::path(oa::app::package_install::oagfx::graphics_folder_name),
                playing_id,
                &notes,
                carried,
                {}
            );
            note_read(notes);
        }
        gpu::bind_model_replacements(held.lookup.get());
        return;
    }
    const bool legacy_picture = renderer == Renderer::legacy_3d;
    const auto which = legacy_picture ? Renderer::legacy_3d : Renderer::full_3d;
    note_engine_picture(which);
    // The renderer still decides after the note. Noting the same renderer again
    // leaves claims a caller set in between, and Legacy 3D must not keep them.
    // A classic frame clears the live picture without forgetting the note, so
    // the renderer's claims are registered again before the lookup is bound.
    auto& session = oa::present::renderer::engine_session();
    if (!session.registered(oa::present::renderer::Path::live)) {
        oa::present::renderer::Hooks hooks;
        hooks.capabilities =
            which == Renderer::full_3d ? claims_of_full_picture : claims_of_legacy_picture;
        session.add(oa::present::renderer::Path::live, hooks);
    }
    const bool materials =
        gpu::replacements_apply(session.claims(oa::present::renderer::Path::live));
    gpu::sun_shadow_note_faces(!legacy_picture);
    if (!legacy_picture && !materials) {
        gpu::bind_drawing_replacements(nullptr, played_map);
        return;
    }

    if (!read_already()) {
        std::filesystem::path shaders;
        if (!legacy_picture) {
            const auto* kind = package_install::find_kind("oashader");
            if (kind)
                shaders = user / kind->root_folder;
        }
        std::vector<std::string> notes;
        held.lookup = gpu::load_installed_replacements(
            user / std::filesystem::path(oa::app::package_install::oagfx::graphics_folder_name),
            playing_id,
            &notes,
            carried,
            shaders
        );
        note_read(notes);
    }
    gpu::bind_drawing_replacements(held.lookup.get(), played_map);
}

} // namespace oa::app
