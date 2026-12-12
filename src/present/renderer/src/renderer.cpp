// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Registrations of the classic and live pictures, and the session that
// admits one of them to draw.

#include "oa/present/renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace oa::present::renderer {
namespace {

/// The picture a registered draw belongs to.
struct EngineRecord {
    Path path{Path::classic};
};

/// Draws of each picture since the process started.
std::array<uint64_t, 2> draw_counts{};

/// Whether the engine's two pictures have been registered.
bool hooks_bound = false;

/// The classic picture's record. Its address is the draw hook's context.
EngineRecord classic_record{Path::classic};

/// The live picture's record. Its address is the draw hook's context.
EngineRecord live_record{Path::live};

/// Reports whether two views are the same size.
///
/// @param left one view
/// @param right the other view
/// @return true when both edges match
bool same_view(View left, View right) noexcept {
    return left.width == right.width && left.height == right.height;
}

/// The index of `path` in `draw_counts`.
///
/// @param path the picture
/// @return the index, or the count of pictures when `path` is neither
std::size_t count_index(Path path) noexcept {
    if (path == Path::classic)
        return 0;
    if (path == Path::live)
        return 1;
    return draw_counts.size();
}

/// Claims of the classic picture: the processor view, with nothing extra.
///
/// @return no capabilities
Capabilities classic_capabilities(void*) {
    return {};
}

/// Claims of the live picture. Programmable materials are not among them.
///
/// @return the card, the battlefield, the turned view, depth, heat and effects
Capabilities live_capabilities(void*) {
    Capabilities capabilities;
    capabilities.uses_card = true;
    capabilities.draws_battlefield = true;
    capabilities.turned_view = true;
    capabilities.depth_buffers = true;
    capabilities.heat_distortion = true;
    capabilities.effects = true;
    return capabilities;
}

/// Runs the prepared frame and counts the draw against the picture in `context`.
///
/// @param context an `EngineRecord`
/// @param scene the prepared frame
void engine_draw(void* context, const Scene& scene) {
    const auto* record = static_cast<const EngineRecord*>(context);
    const std::size_t index = count_index(record->path);
    if (index < draw_counts.size())
        ++draw_counts[index];
    if (scene.run != nullptr)
        scene.run(scene.prepared);
}

/// Registers the classic and live pictures on the engine session, once.
void bind_engine_hooks() {
    if (hooks_bound)
        return;
    Hooks classic;
    classic.context = &classic_record;
    classic.capabilities = classic_capabilities;
    classic.draw = engine_draw;
    Hooks live;
    live.context = &live_record;
    live.capabilities = live_capabilities;
    live.draw = engine_draw;
    Session& session = engine_session();
    session.add(Path::classic, classic);
    session.add(Path::live, live);
    hooks_bound = true;
}

} // namespace

bool supports(const Capabilities& capabilities, Setting setting) noexcept {
    switch (setting) {
    case Setting::none:
        return true;
    case Setting::uses_card:
        return capabilities.uses_card;
    case Setting::battlefield_on_card:
        return capabilities.draws_battlefield;
    case Setting::turned_view:
        return capabilities.turned_view;
    case Setting::depth_buffers:
        return capabilities.depth_buffers;
    case Setting::programmable_materials:
        return capabilities.programmable_materials;
    case Setting::heat_distortion:
        return capabilities.heat_distortion;
    case Setting::effects:
        return capabilities.effects;
    }
    return false;
}

std::string_view describe(Path path) noexcept {
    switch (path) {
    case Path::classic:
        return "classic";
    case Path::live:
        return "live";
    }
    return "classic";
}

std::string_view describe(Setting setting) noexcept {
    switch (setting) {
    case Setting::none:
        return "drawing";
    case Setting::uses_card:
        return "uses the card";
    case Setting::battlefield_on_card:
        return "battlefield on the card";
    case Setting::turned_view:
        return "turned view";
    case Setting::depth_buffers:
        return "depth";
    case Setting::programmable_materials:
        return "programmable materials";
    case Setting::heat_distortion:
        return "heat distortion";
    case Setting::effects:
        return "effects";
    }
    return "drawing";
}

void Session::add(Path path, Hooks hooks) {
    Slot* held = slot(path);
    if (held == nullptr)
        return;
    if (held->up) {
        if (held->hooks.teardown != nullptr)
            held->hooks.teardown(held->hooks.context);
        held->up = false;
    }
    held->hooks = hooks;
    held->registered = true;
}

bool Session::open(View view) {
    view_ = view;
    if (!bring_up(classic_))
        return false;
    if (drawing_ != Path::classic)
        release(drawing_);
    drawing_ = Path::classic;
    opened_ = true;
    refusal_ = {};
    return true;
}

bool Session::resize(View view) {
    if (!opened_)
        return false;
    if (same_view(view_, view))
        return true;
    view_ = view;
    Slot* held = slot(drawing_);
    if (held == nullptr || !held->up)
        return true;
    if (held->hooks.resize != nullptr)
        return held->hooks.resize(held->hooks.context, view_);
    if (held->hooks.create_resources != nullptr) {
        release(drawing_);
        return bring_up(*held);
    }
    return true;
}

void Session::close() noexcept {
    release(Path::classic);
    release(Path::live);
    opened_ = false;
    drawing_ = Path::classic;
}

bool Session::admit(Path path, Setting setting) {
    Slot* next = slot(path);
    if (next == nullptr || !next->registered) {
        note_refusal(path, setting);
        restore_classic();
        return false;
    }
    const Capabilities claimed = next->hooks.capabilities != nullptr
                                     ? next->hooks.capabilities(next->hooks.context)
                                     : Capabilities{};
    if (!supports(claimed, setting)) {
        note_refusal(path, setting);
        restore_classic();
        return false;
    }
    if (drawing_ == path && next->up) {
        refusal_ = {};
        return true;
    }
    // The picture already drawing stays up until the new one has its resources.
    if (!bring_up(*next)) {
        note_refusal(path, setting);
        restore_classic();
        return false;
    }
    if (drawing_ != path)
        release(drawing_);
    drawing_ = path;
    refusal_ = {};
    return true;
}

void Session::draw(const Scene& scene) {
    Slot* held = slot(drawing_);
    if (held == nullptr || !held->up || held->hooks.draw == nullptr)
        return;
    held->hooks.draw(held->hooks.context, scene);
}

Path Session::drawing() const {
    return drawing_;
}

Capabilities Session::capabilities() const {
    const Slot* held = slot(drawing_);
    if (held == nullptr || !held->up || held->hooks.capabilities == nullptr)
        return {};
    return held->hooks.capabilities(held->hooks.context);
}

View Session::view() const {
    return view_;
}

bool Session::is_open() const {
    return opened_;
}

Refusal Session::refusal() const {
    return refusal_;
}

Session::Slot* Session::slot(Path path) {
    if (path == Path::classic)
        return &classic_;
    if (path == Path::live)
        return &live_;
    return nullptr;
}

const Session::Slot* Session::slot(Path path) const {
    if (path == Path::classic)
        return &classic_;
    if (path == Path::live)
        return &live_;
    return nullptr;
}

bool Session::bring_up(Slot& held) {
    if (!held.registered)
        return false;
    if (held.up)
        return true;
    if (held.hooks.create_resources != nullptr &&
        !held.hooks.create_resources(held.hooks.context, view_))
        return false;
    held.up = true;
    return true;
}

void Session::release(Path path) noexcept {
    Slot* held = slot(path);
    if (held == nullptr || !held->up)
        return;
    if (held->hooks.teardown != nullptr)
        held->hooks.teardown(held->hooks.context);
    held->up = false;
}

void Session::restore_classic() {
    if (drawing_ != Path::classic)
        release(drawing_);
    bring_up(classic_);
    drawing_ = Path::classic;
}

void Session::note_refusal(Path path, Setting setting) {
    refusal_.refused = true;
    refusal_.path = path;
    refusal_.setting = setting;
}

Session& engine_session() {
    static Session session;
    return session;
}

uint64_t engine_draw_count(Path path) {
    const std::size_t index = count_index(path);
    if (index >= draw_counts.size())
        return 0;
    return draw_counts[index];
}

bool engine_admit(Path path, Setting setting) {
    bind_engine_hooks();
    Session& session = engine_session();
    if (!session.is_open() && !session.open(View{1, 1}))
        return false;
    return session.admit(path, setting);
}

Path engine_drawing() {
    bind_engine_hooks();
    return engine_session().drawing();
}

Refusal engine_refusal() {
    bind_engine_hooks();
    return engine_session().refusal();
}

void release_engine_for_tests() {
    engine_session().close();
}

bool prepare_engine(Path path, View view) {
    bind_engine_hooks();
    Session& session = engine_session();
    if (!session.is_open()) {
        if (!session.open(view))
            return false;
    } else if (!session.resize(view)) {
        return false;
    }
    return session.admit(path, Setting::none);
}

void draw_engine(const Scene& scene) {
    engine_session().draw(scene);
}

} // namespace oa::present::renderer
