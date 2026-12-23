// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Binds installed face pictures, and the mod's own packs, before the live
// frame is built.
#include "oa/app/shell/live_picture_replacements.hpp"

#include "oa/app/package_install/oagfx.hpp"
#include "oa/app/shell/graphics_packs.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <span>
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
    /// The last bind bound the lookup for a card's picture, and did not
    /// leave the installed pictures off.
    bool bound{false};
    std::filesystem::path user{};
    std::string playing_id{};
    oa::ui::engine_settings::Renderer renderer{};
    /// The mod's packs the lookup was read with.
    std::vector<std::filesystem::path> carried{};
    /// The packs that were off when the lookup was read.
    std::vector<std::string> off{};
    /// The map the lookup was last bound for.
    std::string map{};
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

/// Tells whether the lookup was read with the packs that are off now.
///
/// @param held what the lookup was read with
/// @return true when no pack was turned off or on since
bool switches_as_read(const Held& held) {
    const std::span<const std::string> off = graphics_packs_off();
    return std::equal(held.off.begin(), held.off.end(), off.begin(), off.end());
}

/// Reads the folders `held` names into its lookup, without the packs that
/// are off now. A renderer that leaves the battlefield to the processor
/// reads the models alone, and Full 3D the standalone shaders besides.
///
/// @param[in,out] held what the folders are read with, and the lookup made
void read_installed(Held& held) {
    namespace gpu = oa::present::gpu_world;
    using oa::ui::engine_settings::Renderer;
    const oa::present::renderer::Capabilities can =
        oa::ui::engine_settings::renderer_info(held.renderer).can;
    const std::filesystem::path graphics =
        held.user / std::filesystem::path(package_install::oagfx::graphics_folder_name);
    const std::span<const std::string> off = graphics_packs_off();
    held.resolved = false;
    held.off.assign(off.begin(), off.end());
    std::vector<std::string> notes;
    std::filesystem::path shaders;
    if (can.draws_on_card && held.renderer != Renderer::legacy_3d) {
        const auto* kind = package_install::find_kind("oashader");
        if (kind)
            shaders = held.user / kind->root_folder;
    }
    // What the renderer claims, and not what the live picture does: a rebind
    // may come while nothing is registered there.
    held.lookup = gpu::load_installed_replacements(
        can, graphics, held.playing_id, &notes, held.carried, shaders, held.off
    );
    // Each pack or part passed over is said once a read, so a player can
    // tell why a picture shows the game's own.
    for (const std::string& note : notes)
        std::cerr << "open-annihilation: " << note << '\n';
    if (held.lookup != nullptr)
        say_held_parts(held.renderer, held.lookup.get());
    held.resolved = true;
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
    // Reads the folders, unless they were read for this renderer, player,
    // game and mod with the same packs off.
    const auto read = [&]() {
        if (held.resolved && held.renderer == renderer && held.user == user &&
            held.playing_id == playing_id && switches_as_read(held) &&
            std::equal(held.carried.begin(), held.carried.end(), carried.begin(), carried.end()))
            return;
        held.user = user;
        held.playing_id = std::string(playing_id);
        held.renderer = renderer;
        held.carried.assign(carried.begin(), carried.end());
        read_installed(held);
    };
    if (!can.draws_on_card) {
        // The processor draws the battlefield: of a pack it draws the models.
        held.bound = false;
        if (!gpu::models_apply(can)) {
            gpu::bind_model_replacements(nullptr);
            return;
        }
        read();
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
        held.bound = false;
        gpu::bind_drawing_replacements(nullptr, played_map);
        return;
    }

    read();
    held.map.assign(played_map);
    held.bound = true;
    gpu::bind_drawing_replacements(held.lookup.get(), played_map);
}

void rebind_live_picture_replacements() {
    Held& held = held_replacements();
    // Nothing is bound before the first frame, and a forgotten read is made
    // by the next bind.
    if (!held.resolved || !held.bound || switches_as_read(held))
        return;
    namespace gpu = oa::present::gpu_world;
    const bool legacy_picture = held.renderer == oa::ui::engine_settings::Renderer::legacy_3d;
    if (!oa::present::renderer::engine_session().registered(oa::present::renderer::Path::live)) {
        // The processor drew the last frame of a card's renderer, as it does
        // far out, and binds nothing before the next one. Such a frame takes
        // the models alone; Legacy 3D's takes none.
        if (legacy_picture)
            return;
        read_installed(held);
        gpu::bind_model_replacements(held.lookup.get());
        return;
    }
    read_installed(held);
    gpu::sun_shadow_note_faces(!legacy_picture);
    gpu::bind_drawing_replacements(held.lookup.get(), held.map);
}

} // namespace oa::app
