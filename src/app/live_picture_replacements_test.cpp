// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture bind reads the player's Graphics folder and the mod's own
// packs once, and Legacy 3D binds none.
#include "live_picture_replacements.hpp"

#include "oa/app/shell/renderer_picture.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/renderer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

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
/// second folder is read again. Legacy 3D binds none, including when the
/// live picture already claims programmable materials.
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
    oa::app::bind_live_picture_replacements(false, first);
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
    oa::app::bind_live_picture_replacements(false, first);
    OA_CHECK(panel_bound());

    fs::remove_all(first / "Graphics");
    oa::app::bind_live_picture_replacements(false, first);
    OA_CHECK(panel_bound());

    oa::app::bind_live_picture_replacements(false, second);
    OA_CHECK(!panel_bound());

    install_panel(first);
    oa::app::bind_live_picture_replacements(false, first);
    OA_CHECK(panel_bound());
    oa::app::bind_live_picture_replacements(true, first);
    OA_CHECK(!panel_bound());

    // A mod's own pack, in a sub-folder of the mod, binds with an empty
    // Graphics folder; the list of another mod, or none, reads again.
    const fs::path mod_pack = scratch / "mod" / "graphics" / "faces";
    write_bytes(mod_pack / "oagfx.yaml", kManifest);
    write_bytes(mod_pack / "panel.rgba", std::string_view("\x0b\x16\x21\xff", 4));
    const std::vector<fs::path> carried{mod_pack};
    oa::app::bind_live_picture_replacements(false, second, {}, carried);
    OA_CHECK(panel_bound());
    oa::app::bind_live_picture_replacements(false, second);
    OA_CHECK(!panel_bound());

    // Legacy 3D binds nothing even when the live picture already claims
    // programmable materials.
    oa::present::renderer::Hooks hooks;
    hooks.capabilities = [](void*) {
        oa::present::renderer::Capabilities claims;
        claims.programmable_materials = true;
        claims.uses_card = true;
        claims.draws_on_card = true;
        return claims;
    };
    oa::present::renderer::engine_session().add(oa::present::renderer::Path::live, hooks);
    install_panel(first);
    oa::app::bind_live_picture_replacements(true, first);
    OA_CHECK(!panel_bound());
}

} // namespace

int main() {
    check_the_bind();
    return oa::test::check_exit_status();
}
