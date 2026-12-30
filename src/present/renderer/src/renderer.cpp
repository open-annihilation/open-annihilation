// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The session that admits one registered picture to draw. This module
// registers nothing of its own: a game registers the pictures it draws.

#include "oa/present/renderer.hpp"

namespace oa::present::renderer {
namespace {

/// Reports whether two views are the same size.
///
/// @param left one view
/// @param right the other view
/// @return true when both edges match
bool same_view(View left, View right) noexcept {
    return left.width == right.width && left.height == right.height;
}

/// Reports whether `view` names a size the session may take.
///
/// @param view the view
/// @return true when both edges are non-zero
bool sized(View view) noexcept {
    return view.width != 0 && view.height != 0;
}

} // namespace

bool supports(const Capabilities& capabilities, Setting setting) noexcept {
    switch (setting) {
    case Setting::none:
        return true;
    case Setting::uses_card:
        return capabilities.uses_card;
    case Setting::draws_on_card:
        return capabilities.draws_on_card;
    case Setting::turned_view:
        return capabilities.turned_view;
    case Setting::turned_on_card:
        return capabilities.turned_on_card;
    case Setting::depth_buffers:
        return capabilities.depth_buffers;
    case Setting::programmable_materials:
        return capabilities.programmable_materials;
    case Setting::heat_distortion:
        return capabilities.heat_distortion;
    case Setting::effects:
        return capabilities.effects;
    case Setting::replacement_models:
        return capabilities.replacement_models;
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
    case Setting::draws_on_card:
        return "draws on the card";
    case Setting::turned_view:
        return "turned view";
    case Setting::turned_on_card:
        return "turned on the card";
    case Setting::depth_buffers:
        return "depth";
    case Setting::programmable_materials:
        return "programmable materials";
    case Setting::heat_distortion:
        return "heat distortion";
    case Setting::effects:
        return "effects";
    case Setting::replacement_models:
        return "replacement models";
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

void Session::remove(Path path) {
    Slot* held = slot(path);
    if (held == nullptr || !held->registered)
        return;
    const bool was_drawing = drawing_ == path && held->up;
    if (held->up) {
        if (held->hooks.teardown != nullptr)
            held->hooks.teardown(held->hooks.context);
        held->up = false;
    }
    held->hooks = {};
    held->registered = false;
    if (was_drawing && path != Path::classic)
        restore_classic();
    else if (drawing_ == path)
        drawing_ = Path::classic;
}

bool Session::registered(Path path) const {
    const Slot* held = slot(path);
    return held != nullptr && held->registered;
}

Capabilities Session::claims(Path path) const {
    const Slot* held = slot(path);
    if (held == nullptr || !held->registered || held->hooks.capabilities == nullptr)
        return {};
    return held->hooks.capabilities(held->hooks.context);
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

bool engine_admit(Path path, Setting setting) {
    Session& session = engine_session();
    if (!session.is_open()) {
        if (!session.registered(Path::classic))
            return false;
        if (!session.open(View{1, 1}))
            return false;
    }
    return session.admit(path, setting);
}

Path engine_drawing() {
    return engine_session().drawing();
}

Refusal engine_refusal() {
    return engine_session().refusal();
}

bool present(Path path, View view, const void* prepared) {
    Session& session = engine_session();
    if (!session.is_open()) {
        if (!session.open(sized(view) ? view : View{1, 1}))
            return false;
    } else if (sized(view) && !session.resize(view)) {
        return false;
    }
    if (!session.admit(path, Setting::none))
        return false;
    Scene scene;
    scene.path = path;
    scene.view = session.view();
    scene.prepared = prepared;
    session.draw(scene);
    return true;
}

} // namespace oa::present::renderer
