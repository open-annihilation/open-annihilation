// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Registration of the built-in renderers on the seam. The capability claims
// are the rows of renderer_table. The draw, and the device it uses, belong
// to the picture.

#include "oa/app/shell/renderer_picture.hpp"

namespace oa::app {
namespace {

namespace settings = oa::ui::engine_settings;
namespace renderer = oa::present::renderer;

using settings::Renderer;

/// The last registration put on one slot of the engine session.
struct Bound {
    Renderer renderer{Renderer::software};
    void* context{};
    bool (*create_resources)(void*, renderer::View){};
    bool (*resize)(void*, renderer::View){};
    void (*draw)(void*, const renderer::Scene&){};
    void (*teardown)(void*){};
    /// The turned view's other module registered it (bind_engine_live_path).
    bool other_module{};
    bool set{};
};

/// Classic at 0, live at 1.
Bound engine_bound[2]{};

/// @return the index of `path` in `engine_bound`
int bound_index(renderer::Path path) noexcept {
    return path == renderer::Path::live ? 1 : 0;
}

/// @return the row of `renderer`
renderer::Capabilities software_capabilities(void*) {
    return settings::renderer_info(Renderer::software).can;
}

/// @return the row of `renderer`
renderer::Capabilities hardware_capabilities(void*) {
    return settings::renderer_info(Renderer::hardware_2d).can;
}

/// @return the row of `renderer`
renderer::Capabilities full_capabilities(void*) {
    return settings::renderer_info(Renderer::full_3d).can;
}

/// @return what the turned view's other module draws
renderer::Capabilities other_module_capabilities(void*) {
    return other_turned_module_claims();
}

using CapabilityHook = renderer::Capabilities (*)(void*);

/// @return the capabilities hook for `renderer`'s row
CapabilityHook capabilities_of(Renderer renderer) {
    switch (renderer) {
    case Renderer::software:
        return software_capabilities;
    case Renderer::hardware_2d:
        return hardware_capabilities;
    case Renderer::full_3d:
        return full_capabilities;
    }
    return software_capabilities;
}

/// The name of the picture the engine session is drawing.
std::string_view drawing_picture_name() noexcept {
    const renderer::Path path = renderer::engine_drawing();
    const Bound& bound = engine_bound[bound_index(path)];
    if (path == renderer::Path::classic) {
        if (bound.set && picture_path(bound.renderer) == renderer::Path::classic)
            return settings::renderer_info(bound.renderer).caption;
        return renderer::describe(renderer::Path::classic);
    }
    if (bound.set)
        return settings::renderer_info(bound.renderer).caption;
    return renderer::describe(renderer::Path::live);
}

} // namespace

renderer::Path picture_path(Renderer renderer) noexcept {
    switch (renderer) {
    case Renderer::full_3d:
        return renderer::Path::live;
    case Renderer::software:
    case Renderer::hardware_2d:
        return renderer::Path::classic;
    }
    return renderer::Path::classic;
}

void bind_picture(renderer::Session& session, Renderer renderer, renderer::Hooks hooks) {
    hooks.capabilities = capabilities_of(renderer);
    session.add(picture_path(renderer), hooks);
}

renderer::Capabilities other_turned_module_claims() noexcept {
    renderer::Capabilities claims = settings::renderer_info(Renderer::full_3d).can;
    claims.programmable_materials = false;
    claims.turned_on_card = false;
    claims.replacement_models = false;
    return claims;
}

namespace {

/// Registers `hooks` on `path`, unless the same registration already stands.
void bind_engine_slot(
    renderer::Path path, Renderer renderer, renderer::Hooks hooks, bool other_module
) {
    hooks.capabilities = other_module ? other_module_capabilities : capabilities_of(renderer);
    Bound& bound = engine_bound[bound_index(path)];
    renderer::Session& session = renderer::engine_session();
    if (bound.set && bound.renderer == renderer && bound.other_module == other_module &&
        bound.context == hooks.context && bound.create_resources == hooks.create_resources &&
        bound.resize == hooks.resize && bound.draw == hooks.draw &&
        bound.teardown == hooks.teardown && session.registered(path))
        return;
    session.add(path, hooks);
    bound.renderer = renderer;
    bound.context = hooks.context;
    bound.create_resources = hooks.create_resources;
    bound.resize = hooks.resize;
    bound.draw = hooks.draw;
    bound.teardown = hooks.teardown;
    bound.other_module = other_module;
    bound.set = true;
}

} // namespace

void bind_engine_path(renderer::Path path, Renderer renderer, renderer::Hooks hooks) {
    bind_engine_slot(path, renderer, hooks, false);
}

void bind_engine_live_path(renderer::Hooks hooks, bool other_module) {
    bind_engine_slot(renderer::Path::live, Renderer::full_3d, hooks, other_module);
}

void note_engine_picture(Renderer renderer) {
    static Renderer noted{Renderer::software};
    static bool have = false;
    if (have && noted == renderer)
        return;
    have = true;
    noted = renderer;
    renderer::Hooks hooks;
    hooks.create_resources = picture_resources;
    hooks.resize = picture_resize;
    hooks.teardown = picture_teardown;
    bind_engine_path(picture_path(renderer), renderer, hooks);
    if (picture_path(renderer) == renderer::Path::classic)
        clear_engine_live_picture();
}

void clear_engine_live_picture() {
    renderer::engine_session().remove(renderer::Path::live);
    engine_bound[bound_index(renderer::Path::live)] = {};
}

bool engine_picture_supports(Renderer renderer, renderer::Setting setting) noexcept {
    const renderer::Path path = picture_path(renderer);
    const Bound& bound = engine_bound[bound_index(path)];
    const renderer::Session& session = renderer::engine_session();
    if (bound.set && bound.renderer == renderer && session.registered(path))
        return renderer::supports(session.claims(path), setting);
    return renderer::supports(settings::renderer_info(renderer).can, setting);
}

bool picture_resources(void*, renderer::View) {
    return true;
}

bool picture_resize(void*, renderer::View) {
    return true;
}

void picture_teardown(void*) {
}

std::string_view engine_picture_name() noexcept {
    return drawing_picture_name();
}

} // namespace oa::app
