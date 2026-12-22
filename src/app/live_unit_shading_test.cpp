// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Full 3D keeps the compiled shaders until the installed set changes.
#include "live_unit_shading.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <new>
#include <string>

namespace materials = oa::present::materials;
namespace shaders = oa::present::shader_packs;

namespace {

/// Checks that the renderer has a fresh copy of the example shader.
void check_bound(const shaders::Shader& expected) {
    const auto* shading = shaders::bound_unit_shading();
    OA_CHECK(shading != nullptr);
    if (shading == nullptr)
        return;
    OA_CHECK(shading->shaders().size() == 1);
    if (!shading->shaders().empty()) {
        OA_CHECK(shading->shaders().front().shader.manifest.id == expected.manifest.id);
        OA_CHECK(shading->shaders().front().shader.source == expected.source);
    }
    OA_CHECK(shading->state(0) == shaders::ShaderState::untried);
}

} // namespace

int main() {
    const std::filesystem::path folder = OA_EXAMPLE_SHADERS;
    shaders::Shader cloak;
    shaders::Shader flash;
    std::string error;
    OA_CHECK(shaders::load_shader_folder(folder / "predator-cloak", cloak, error));
    OA_CHECK(shaders::load_shader_folder(folder / "damage-flash", flash, error));
    const materials::AssetSource pack{"example-units", 10};
    const auto world = std::make_unique<oa::World>();
    alignas(materials::Lookup) std::byte storage[sizeof(materials::Lookup)];
    auto* lookup = new (storage) materials::Lookup;
    const auto bind = [&] { return oa::app::bind_live_unit_shading(lookup, *world, {}, {}); };

    OA_CHECK(lookup->install_shaders({cloak}, pack).status == materials::InstallStatus::installed);
    OA_CHECK(bind() != nullptr);
    std::destroy_at(lookup);
    check_bound(cloak);

    lookup = new (storage) materials::Lookup;
    OA_CHECK(lookup->install_shaders({flash}, pack).status == materials::InstallStatus::installed);
    auto* shading = bind();
    check_bound(flash);
    OA_CHECK(shading == shaders::bound_unit_shading());
    if (shading != nullptr) {
        // Reading the shaders again would reset the compiled state to untried.
        shading->set_state(0, shaders::ShaderState::ready);
        OA_CHECK(bind() == shading);
        OA_CHECK(shading->state(0) == shaders::ShaderState::ready);
    }

    OA_CHECK(lookup->install_shaders({cloak}, pack).status == materials::InstallStatus::replaced);
    OA_CHECK(bind() != nullptr);
    check_bound(cloak);
    OA_CHECK(lookup->remove_pack(pack.pack_id));
    OA_CHECK(bind() == nullptr);
    OA_CHECK(shaders::bound_unit_shading() == nullptr);
    OA_CHECK(lookup->install_shaders({flash}, pack).status == materials::InstallStatus::installed);
    OA_CHECK(bind() != nullptr);
    lookup->clear();
    OA_CHECK(bind() == nullptr);
    OA_CHECK(shaders::bound_unit_shading() == nullptr);
    std::destroy_at(lookup);
    return oa::test::check_exit_status();
}
