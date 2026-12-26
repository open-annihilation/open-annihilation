// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture bind reads the player's Graphics folder and the mod's own
// packs once, leaves out a pack the player turned off, and Software and
// Hardware 2D bind a pack's models alone and cost nothing where no pack gives
// one.
#include "oa/app/shell/live_picture_replacements.hpp"

#include "oa/app/shell/enhancement_budgets.hpp"
#include "oa/app/shell/graphics_packs.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/renderer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <string_view>
#include <vector>

namespace {

/// How many blocks this program has asked the heap for.
std::atomic<std::size_t> heap_blocks{0};

} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif

void* operator new(std::size_t size) {
    heap_blocks.fetch_add(1, std::memory_order_relaxed);
    if (void* const block = std::malloc(size == 0 ? 1 : size))
        return block;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete(void* block) noexcept {
    std::free(block);
}

void operator delete[](void* block) noexcept {
    std::free(block);
}

void operator delete(void* block, std::size_t) noexcept {
    std::free(block);
}

void operator delete[](void* block, std::size_t) noexcept {
    std::free(block);
}

// A stable sort asks for its room with these, and frees it with those above.
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return ::operator new(size, std::nothrow);
}

void operator delete(void* block, const std::nothrow_t&) noexcept {
    std::free(block);
}

void operator delete[](void* block, const std::nothrow_t&) noexcept {
    std::free(block);
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace {

using oa::ui::engine_settings::Renderer;

constexpr std::string_view kManifest = R"(oagfx: 1
id: one-face
name: One face
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
assets:
  - original: panel
    file: panel.rgba
    role: texture
    format: rgba8
    width: 1
    height: 1
)";

void write_bytes(const std::filesystem::path& path, std::string_view bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    OA_CHECK(static_cast<bool>(out));
}

void install_panel(const std::filesystem::path& user) {
    const std::filesystem::path pack = user / "Graphics" / "only";
    write_bytes(pack / "oagfx.yaml", kManifest);
    write_bytes(pack / "panel.rgba", std::string_view("\x0b\x16\x21\xff", 4));
}

bool panel_bound() {
    namespace gpu = oa::present::gpu_world;
    const gpu::FacePicture picture = gpu::card_face_picture("panel", false, 0);
    const std::vector<uint8_t> texel{11, 22, 33, 255};
    return picture.truecolour && picture.width == 1 && picture.height == 1 &&
           picture.pixels.size() == texel.size() &&
           std::equal(texel.begin(), texel.end(), picture.pixels.begin());
}

/// Full 3D binds the installed picture and keeps it for the same folder. A
/// second folder is read again. A live picture registered with other claims
/// takes Full 3D's own again.
void check_the_bind() {
    namespace fs = std::filesystem;
    oa::app::clear_engine_live_picture();
    const fs::path scratch = oa::test::make_scratch_directory("oa-live-picture-bind-");

    struct ScratchGuard {
        fs::path path;

        ~ScratchGuard() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
            oa::present::gpu_world::bind_drawing_replacements(nullptr);
            oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
        }
    } guard{scratch};

    const fs::path first = scratch / "player";
    const fs::path second = scratch / "other";
    install_panel(first);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());
    // The bind registers Full 3D on the live picture. The seam names that
    // picture once it is the one drawing.
    auto& session = oa::present::renderer::engine_session();
    OA_CHECK(
        session.admit(oa::present::renderer::Path::live, oa::present::renderer::Setting::none)
    );
    OA_CHECK(oa::app::engine_picture_name() == "Full 3D");

    // A classic frame clears the live picture. Full 3D binds the installed
    // picture again; the folder is not read a second time.
    oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());

    // The pack turned off is left out of the next bind, with no forget, and
    // turned on it is bound again. A name that is no installed pack's, off,
    // leaves the pack bound.
    const std::vector<std::string> pack_off{"one-face"};
    oa::app::set_graphics_packs_off(pack_off);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(!panel_bound());
    const std::vector<std::string> another_off{"another"};
    oa::app::set_graphics_packs_off(another_off);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());
    oa::app::set_graphics_packs_off(pack_off);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(!panel_bound());
    oa::app::set_graphics_packs_off({});
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());

    // A rebind takes the pack out and puts it back at once, before any
    // frame binds, and does nothing while the switches are as they were
    // read: the folder is not read again.
    oa::app::set_graphics_packs_off(pack_off);
    OA_CHECK(panel_bound());
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(!panel_bound());
    oa::app::set_graphics_packs_off({});
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(panel_bound());
    // After a forget the next bind makes the read, not the rebind.
    oa::app::set_graphics_packs_off(pack_off);
    oa::app::forget_live_picture_replacements();
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(panel_bound());
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(!panel_bound());
    oa::app::set_graphics_packs_off({});
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(panel_bound());

    // With no renderer on the live picture, as after a frame the processor
    // draws far out, the next bind puts the face pictures back or leaves
    // them out.
    oa::app::set_graphics_packs_off(pack_off);
    session.remove(oa::present::renderer::Path::live);
    oa::app::rebind_live_picture_replacements();
    oa::app::set_graphics_packs_off({});
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());
    oa::app::set_graphics_packs_off(pack_off);
    session.remove(oa::present::renderer::Path::live);
    oa::app::rebind_live_picture_replacements();
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(!panel_bound());
    oa::app::set_graphics_packs_off({});
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(panel_bound());

    fs::remove_all(first / "Graphics");
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(panel_bound());
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());

    oa::app::bind_live_picture_replacements(Renderer::full_3d, second);
    OA_CHECK(!panel_bound());

    install_panel(first);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());

    // A mod's own pack, in a sub-folder of the mod, binds with an empty
    // Graphics folder; the list of another mod, or none, reads again.
    const fs::path mod_pack = scratch / "mod" / "graphics" / "faces";
    write_bytes(mod_pack / "oagfx.yaml", kManifest);
    write_bytes(mod_pack / "panel.rgba", std::string_view("\x0b\x16\x21\xff", 4));
    const std::vector<fs::path> carried{mod_pack};
    oa::app::bind_live_picture_replacements(Renderer::full_3d, second, {}, carried);
    OA_CHECK(panel_bound());
    // A pack the mod carries has no switch: its id named off changes nothing.
    oa::app::set_graphics_packs_off(pack_off);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, second, {}, carried);
    OA_CHECK(panel_bound());
    oa::app::set_graphics_packs_off({});
    oa::app::bind_live_picture_replacements(Renderer::full_3d, second);
    OA_CHECK(!panel_bound());

    // A live picture registered with other claims takes Full 3D's own at the
    // next bind.
    oa::present::renderer::Hooks hooks;
    hooks.capabilities = [](void*) {
        oa::present::renderer::Capabilities claims;
        claims.uses_card = true;
        claims.draws_on_card = true;
        return claims;
    };
    oa::present::renderer::engine_session().add(oa::present::renderer::Path::live, hooks);
    install_panel(first);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, first);
    OA_CHECK(panel_bound());
    OA_CHECK(
        oa::present::renderer::engine_session()
            .claims(oa::present::renderer::Path::live)
            .programmable_materials
    );
    OA_CHECK(
        oa::present::renderer::engine_session()
            .claims(oa::present::renderer::Path::live)
            .turned_on_card
    );
}

/// A pack with a face picture, a material, a sun, and a model whose one
/// surface names a picture of its own.
constexpr std::string_view kModelManifest = R"(oagfx: 1
id: one-model
name: One model
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
assets:
  - original: panel
    file: panel.rgba
    role: texture
    format: rgba8
    width: 1
    height: 1
  - original: objects3d/thing.3do
    file: thing.glb
    role: model
    surfaces:
      - material: body
        texture: one-model/body
  - original: one-model/body
    file: body.rgba
    role: texture
    format: rgba8
    width: 1
    height: 2
materials:
  - original: panel
    base: panel
    format: rgba8
    frames: 1
suns:
  - map: "maps/some map.tnt"
    direction: [192, 224, 160]
)";

/// Software and Hardware 2D read a pack's models and the pictures their
/// surfaces name, and nothing else of it; with no model they bind nothing.
void check_the_models_of_a_processor_drawn_picture() {
    namespace fs = std::filesystem;
    namespace gpu = oa::present::gpu_world;
    oa::app::clear_engine_live_picture();
    const fs::path scratch = oa::test::make_scratch_directory("oa-live-picture-models-");

    struct ScratchGuard {
        fs::path path;

        ~ScratchGuard() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
            oa::present::gpu_world::bind_model_replacements(nullptr);
            oa::present::gpu_world::bind_drawing_replacements(nullptr);
            oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
        }
    } guard{scratch};

    // A pack of one face picture gives these renderers nothing.
    const fs::path faces = scratch / "faces";
    install_panel(faces);
    for (const Renderer renderer : {Renderer::software, Renderer::hardware_2d}) {
        oa::app::bind_live_picture_replacements(renderer, faces);
        OA_CHECK(gpu::bound_model_replacements() == nullptr);
        OA_CHECK(gpu::bound_drawing_replacements() == nullptr && !panel_bound());
    }

    const fs::path player = scratch / "player";
    const fs::path pack = player / "Graphics" / "only";
    write_bytes(pack / "oagfx.yaml", kModelManifest);
    write_bytes(pack / "panel.rgba", std::string_view("\x0b\x16\x21\xff", 4));
    write_bytes(pack / "thing.glb", "a model's twelve bytes plus");
    write_bytes(pack / "body.rgba", std::string_view("\x01\x02\x03\xff\x04\x05\x06\xff", 8));
    for (const Renderer renderer : {Renderer::software, Renderer::hardware_2d}) {
        oa::app::bind_live_picture_replacements(renderer, player);
        const oa::present::materials::Lookup* models = gpu::bound_model_replacements();
        OA_CHECK(models != nullptr);
        if (models == nullptr)
            continue;
        // The model and its surface's picture, and neither the face picture
        // nor the material's copy of it, nor the sun.
        const auto held = models->held_parts();
        OA_CHECK(models->model_count() == 1 && models->texture_count() == 1);
        OA_CHECK(held.model_bytes == 27 && held.picture_bytes == 8);
        OA_CHECK(held.material_bytes == 0 && held.suns == 0 && held.effects == 0);
        OA_CHECK(held.shaders == 0);
        OA_CHECK(models->model("objects3d/thing.3do", {}).enhanced);
        OA_CHECK(models->texture("one-model/body", {}).enhanced);
        OA_CHECK(!models->texture("panel", {}).enhanced);
        // The card's lookup and the face pictures stay unbound.
        OA_CHECK(gpu::bound_drawing_replacements() == nullptr && !panel_bound());
        // The session's live picture was not registered for it.
        OA_CHECK(
            !oa::present::renderer::engine_session().registered(oa::present::renderer::Path::live)
        );
        // The pack turned off gives no model at the next bind, and turned on
        // it does again. The rebind leaves both reads to that bind.
        oa::app::set_graphics_packs_off(std::vector<std::string>{"one-model"});
        oa::app::rebind_live_picture_replacements();
        OA_CHECK(gpu::bound_model_replacements() == models);
        oa::app::bind_live_picture_replacements(renderer, player);
        OA_CHECK(gpu::bound_model_replacements() == nullptr);
        oa::app::set_graphics_packs_off({});
        oa::app::bind_live_picture_replacements(renderer, player);
        OA_CHECK(gpu::bound_model_replacements() != nullptr);
    }

    // Full 3D reads the same folder whole, and finds its models in what it
    // binds; a processor-drawn frame after it unbinds the faces again.
    oa::app::bind_live_picture_replacements(Renderer::full_3d, player);
    OA_CHECK(panel_bound());
    OA_CHECK(gpu::bound_model_replacements() == gpu::bound_drawing_replacements());
    const oa::present::materials::Lookup* whole = gpu::bound_drawing_replacements();
    OA_CHECK(whole != nullptr);
    if (whole != nullptr) {
        const auto held = whole->held_parts();
        OA_CHECK(whole->texture_count() == 2 && held.picture_bytes == 12);
        OA_CHECK(held.material_bytes == 4 && held.suns == 1);
    }
    // After a frame the processor draws for Full 3D, which clears the live
    // picture, a rebind takes the pack's models out and puts them back at
    // once, and the faces wait for the card's next bind.
    oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
    oa::app::set_graphics_packs_off(std::vector<std::string>{"one-model"});
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(gpu::bound_model_replacements() == nullptr);
    oa::app::set_graphics_packs_off({});
    oa::app::rebind_live_picture_replacements();
    OA_CHECK(gpu::bound_model_replacements() != nullptr);
    OA_CHECK(gpu::bound_drawing_replacements() == nullptr);
    oa::app::bind_live_picture_replacements(Renderer::full_3d, player);
    OA_CHECK(panel_bound());
    oa::app::bind_live_picture_replacements(Renderer::software, player);
    OA_CHECK(gpu::bound_drawing_replacements() == nullptr && !panel_bound());
    OA_CHECK(gpu::bound_model_replacements() != nullptr);
    if (gpu::bound_model_replacements() != nullptr)
        OA_CHECK(gpu::bound_model_replacements()->texture_count() == 1);

    // Full 3D binds the map's sun with the faces; a processor-drawn frame
    // after it takes the sun away too.
    oa::app::bind_live_picture_replacements(Renderer::full_3d, player, "maps/some map.tnt");
    OA_CHECK(oa::present::materials::draw_light().enabled);
    oa::app::bind_live_picture_replacements(Renderer::software, player, "maps/some map.tnt");
    OA_CHECK(!oa::present::materials::draw_light().enabled);
}

/// Full 3D reads the player's shader packages while their switch is on, and
/// opens none while it is off; the pack beside them stays either way.
void check_the_shader_packages_switch() {
    namespace fs = std::filesystem;
    namespace gpu = oa::present::gpu_world;
    oa::app::forget_live_picture_replacements();
    const fs::path player = oa::test::make_scratch_directory("oa-live-picture-shaders-");
    install_panel(player);
    fs::create_directories(player / "Shaders");
    fs::copy(
        fs::path(OA_GRAPHICS_PACK_EXAMPLES) / "shaders" / "damage-flash",
        player / "Shaders" / "damage-flash"
    );
    const auto shaders = [&] {
        oa::app::bind_live_picture_replacements(Renderer::full_3d, player);
        OA_CHECK(panel_bound());
        const oa::present::materials::Lookup* bound = gpu::bound_drawing_replacements();
        return bound == nullptr ? std::size_t{99} : bound->installed_shaders().size();
    };
    OA_CHECK(oa::app::shader_packages_on());
    OA_CHECK(shaders() == 1);
    oa::app::set_shader_packages(false);
    OA_CHECK(shaders() == 0);
    oa::app::set_shader_packages(true);
    OA_CHECK(shaders() == 1);
    // A rebind takes them out before any frame binds.
    oa::app::set_shader_packages(false);
    oa::app::rebind_live_picture_replacements();
    const oa::present::materials::Lookup* bound = gpu::bound_drawing_replacements();
    OA_CHECK(bound != nullptr && bound->installed_shaders().empty());
    oa::app::set_shader_packages(true);
    oa::app::forget_live_picture_replacements();
    gpu::bind_drawing_replacements(nullptr);
    oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
    std::error_code ignored;
    fs::remove_all(player, ignored);
}

/// The packs' memory: an eighth of the machine's, up to 512 MiB, and that
/// where the machine does not say how much it has.
void check_the_graphics_pack_budget() {
    OA_CHECK(oa::app::graphics_pack_budget(268435456) == 33554432);
    OA_CHECK(oa::app::graphics_pack_budget(1073741824) == 134217728);
    OA_CHECK(oa::app::graphics_pack_budget(4294967296) == 536870912);
    OA_CHECK(oa::app::graphics_pack_budget(68719476736) == 536870912);
    OA_CHECK(oa::app::graphics_pack_budget(0) == 536870912);
}

/// With no pack, a bind for a processor-drawn picture reads the folders once:
/// each later one, as every frame makes, opens no file and allocates nothing.
void check_a_bind_without_a_pack_costs_nothing() {
    namespace gpu = oa::present::gpu_world;
    const std::filesystem::path player = oa::test::make_scratch_directory("oa-live-picture-none-");
    for (const Renderer renderer : {Renderer::software, Renderer::hardware_2d}) {
        oa::app::forget_live_picture_replacements();
        oa::app::bind_live_picture_replacements(renderer, player);
        OA_CHECK(gpu::bound_model_replacements() == nullptr);
        // A pack put there now is not seen: the folder is not opened again.
        const std::filesystem::path pack = player / "Graphics" / "only";
        write_bytes(pack / "oagfx.yaml", kModelManifest);
        write_bytes(pack / "thing.glb", "a model's twelve bytes plus");
        write_bytes(pack / "body.rgba", std::string_view("\x01\x02\x03\xff\x04\x05\x06\xff", 8));
        const std::size_t before = heap_blocks.load(std::memory_order_relaxed);
        for (int frame = 0; frame < 8; ++frame)
            oa::app::bind_live_picture_replacements(renderer, player);
        OA_CHECK(heap_blocks.load(std::memory_order_relaxed) == before);
        OA_CHECK(gpu::bound_model_replacements() == nullptr);
        // Read again, the same folder does give the model.
        oa::app::forget_live_picture_replacements();
        oa::app::bind_live_picture_replacements(renderer, player);
        OA_CHECK(gpu::bound_model_replacements() != nullptr);
        oa::app::forget_live_picture_replacements();
        gpu::bind_model_replacements(nullptr);
        std::filesystem::remove_all(player / "Graphics");
    }
    std::error_code ignored;
    std::filesystem::remove_all(player, ignored);
}

} // namespace

int main() {
    check_a_bind_without_a_pack_costs_nothing();
    check_the_bind();
    check_the_models_of_a_processor_drawn_picture();
    check_the_shader_packages_switch();
    check_the_graphics_pack_budget();
    return oa::test::check_exit_status();
}
