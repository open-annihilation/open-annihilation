// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A renderer that lacks a capability refuses the setting that needs it,
// and the classic view is what draws. The engine session registers nothing
// of its own, so a turned view asked of it before a picture is registered
// is refused.

#include "oa/present/renderer.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <string>

namespace renderer = oa::present::renderer;

namespace {

/// Counts one stand-in renderer's operations and the picture it drew.
struct Probe {
    char mark{'?'};
    int creates{};
    int resizes{};
    int teardowns{};
    int draws{};
    bool fail_create{};
    renderer::Capabilities capabilities{};
    std::string* picture{};
};

/// @return the probe's claims
renderer::Capabilities probe_capabilities(void* context) {
    return static_cast<Probe*>(context)->capabilities;
}

/// @return false when the probe is set to fail
bool probe_create(void* context, renderer::View) {
    auto* probe = static_cast<Probe*>(context);
    ++probe->creates;
    return !probe->fail_create;
}

/// @return true
bool probe_resize(void* context, renderer::View) {
    ++static_cast<Probe*>(context)->resizes;
    return true;
}

/// Counts a teardown.
void probe_teardown(void* context) {
    ++static_cast<Probe*>(context)->teardowns;
}

/// Records which picture drew. Does not run the prepared frame.
void probe_draw(void* context, const renderer::Scene&) {
    auto* probe = static_cast<Probe*>(context);
    ++probe->draws;
    if (probe->picture != nullptr)
        probe->picture->push_back(probe->mark);
}

/// @return hooks that count on `probe`
renderer::Hooks probe_hooks(Probe& probe) {
    renderer::Hooks hooks;
    hooks.context = &probe;
    hooks.capabilities = probe_capabilities;
    hooks.create_resources = probe_create;
    hooks.resize = probe_resize;
    hooks.draw = probe_draw;
    hooks.teardown = probe_teardown;
    return hooks;
}

/// The classic view is used when the live picture lacks a capability.
void test_refusal_uses_the_classic_view() {
    renderer::Session session;
    std::string picture;
    Probe classic;
    classic.mark = 'C';
    classic.picture = &picture;
    Probe live;
    live.mark = 'L';
    live.picture = &picture;
    live.capabilities.uses_card = true;
    live.capabilities.draws_on_card = true;
    live.capabilities.turned_view = true;
    live.capabilities.depth_buffers = true;
    live.capabilities.effects = true;

    session.add(renderer::Path::classic, probe_hooks(classic));
    session.add(renderer::Path::live, probe_hooks(live));
    OA_CHECK(session.open(renderer::View{640, 480}));
    OA_CHECK(classic.creates == 1);
    OA_CHECK(live.creates == 0);
    OA_CHECK(session.drawing() == renderer::Path::classic);

    renderer::Scene scene;
    session.draw(scene);
    OA_CHECK(classic.draws == 1);
    OA_CHECK(picture == "C");

    OA_CHECK(session.admit(renderer::Path::live, renderer::Setting::turned_view));
    OA_CHECK(live.creates == 1);
    OA_CHECK(classic.teardowns == 1);
    OA_CHECK(session.drawing() == renderer::Path::live);
    session.draw(scene);
    OA_CHECK(live.draws == 1);
    OA_CHECK(classic.draws == 1);
    OA_CHECK(picture == "CL");

    OA_CHECK(session.resize(renderer::View{800, 600}));
    OA_CHECK(live.resizes == 1);
    OA_CHECK(classic.resizes == 0);
    OA_CHECK(session.view().width == 800);
    OA_CHECK(session.view().height == 600);

    OA_CHECK(!session.admit(renderer::Path::live, renderer::Setting::programmable_materials));
    OA_CHECK(session.refusal().refused);
    OA_CHECK(session.refusal().setting == renderer::Setting::programmable_materials);
    OA_CHECK(session.refusal().path == renderer::Path::live);
    OA_CHECK(session.drawing() == renderer::Path::classic);
    OA_CHECK(live.teardowns == 1);
    OA_CHECK(classic.creates == 2);
    session.draw(scene);
    OA_CHECK(classic.draws == 2);
    OA_CHECK(live.draws == 1);
    OA_CHECK(picture == "CLC");

    session.draw(scene);
    OA_CHECK(classic.draws == 3);

    session.close();
    OA_CHECK(classic.teardowns == 2);
    OA_CHECK(!session.is_open());
}

/// A live picture whose resources cannot be made leaves the classic view up.
void test_create_failure_keeps_classic() {
    renderer::Session session;
    Probe classic;
    Probe live;
    live.fail_create = true;
    live.capabilities.turned_view = true;
    session.add(renderer::Path::classic, probe_hooks(classic));
    session.add(renderer::Path::live, probe_hooks(live));
    OA_CHECK(session.open(renderer::View{32, 32}));
    OA_CHECK(!session.admit(renderer::Path::live, renderer::Setting::turned_view));
    OA_CHECK(session.drawing() == renderer::Path::classic);
    OA_CHECK(classic.creates == 1);
    OA_CHECK(classic.teardowns == 0);
    OA_CHECK(live.creates == 1);
    OA_CHECK(session.refusal().refused);
    renderer::Scene scene;
    session.draw(scene);
    OA_CHECK(classic.draws == 1);
    OA_CHECK(live.draws == 0);
}

/// A picture that was never registered cannot take the view.
void test_missing_picture_keeps_classic() {
    renderer::Session session;
    Probe classic;
    session.add(renderer::Path::classic, probe_hooks(classic));
    OA_CHECK(session.open(renderer::View{8, 8}));
    OA_CHECK(!session.admit(renderer::Path::live, renderer::Setting::turned_view));
    OA_CHECK(session.drawing() == renderer::Path::classic);
    renderer::Scene scene;
    session.draw(scene);
    OA_CHECK(classic.draws == 1);
}

/// Empty hooks open, draw and close without resources of their own.
void test_null_hooks() {
    renderer::Session session;
    session.add(renderer::Path::classic, {});
    OA_CHECK(session.open(renderer::View{1, 1}));
    OA_CHECK(session.drawing() == renderer::Path::classic);
    renderer::Scene scene;
    session.draw(scene);
    session.close();
    OA_CHECK(!session.is_open());
}

/// Heat asked of a picture that does not claim it is refused.
void test_heat_without_the_capability_is_refused() {
    renderer::Session session;
    Probe classic;
    Probe live;
    live.capabilities.turned_view = true;
    session.add(renderer::Path::classic, probe_hooks(classic));
    session.add(renderer::Path::live, probe_hooks(live));
    OA_CHECK(session.open(renderer::View{4, 4}));
    OA_CHECK(!session.admit(renderer::Path::live, renderer::Setting::heat_distortion));
    OA_CHECK(session.drawing() == renderer::Path::classic);
    OA_CHECK(live.creates == 0);
    OA_CHECK(classic.creates == 1);
}

/// The classic picture declines a setting it does not claim.
void test_classic_declines_an_extra_setting() {
    renderer::Session session;
    Probe classic;
    session.add(renderer::Path::classic, probe_hooks(classic));
    OA_CHECK(session.open(renderer::View{8, 8}));
    OA_CHECK(!session.admit(renderer::Path::classic, renderer::Setting::depth_buffers));
    OA_CHECK(session.drawing() == renderer::Path::classic);
    OA_CHECK(classic.creates == 1);
    OA_CHECK(classic.teardowns == 0);
}

/// The session does not run the prepared frame. The registered draw does.
void test_the_session_does_not_run_the_frame() {
    renderer::Session session;
    Probe classic;
    session.add(renderer::Path::classic, probe_hooks(classic));
    OA_CHECK(session.open(renderer::View{2, 2}));
    int ran = 0;
    renderer::Scene scene;
    scene.prepared = &ran;
    scene.run = [](const void* prepared) { ++*static_cast<int*>(const_cast<void*>(prepared)); };
    session.draw(scene);
    OA_CHECK(ran == 0);
    OA_CHECK(classic.draws == 1);
}

/// Words and capability checks used by a refusal.
void test_supports_and_words() {
    renderer::Capabilities empty;
    OA_CHECK(renderer::supports(empty, renderer::Setting::none));
    OA_CHECK(!renderer::supports(empty, renderer::Setting::turned_view));
    OA_CHECK(!renderer::supports(empty, renderer::Setting::programmable_materials));
    renderer::Capabilities live;
    live.turned_view = true;
    live.heat_distortion = true;
    OA_CHECK(renderer::supports(live, renderer::Setting::turned_view));
    OA_CHECK(renderer::supports(live, renderer::Setting::heat_distortion));
    OA_CHECK(!renderer::supports(live, renderer::Setting::programmable_materials));
    OA_CHECK(renderer::describe(renderer::Path::classic) == "classic");
    OA_CHECK(renderer::describe(renderer::Path::live) == "live");
    OA_CHECK(
        renderer::describe(renderer::Setting::programmable_materials) == "programmable materials"
    );
    OA_CHECK(renderer::describe(renderer::Setting::heat_distortion) == "heat distortion");
    OA_CHECK(renderer::describe(renderer::Setting::draws_on_card) == "draws on the card");
    OA_CHECK(renderer::describe(renderer::Setting::turned_on_card) == "turned on the card");
    renderer::Capabilities card;
    card.draws_on_card = true;
    card.turned_on_card = true;
    OA_CHECK(renderer::supports(card, renderer::Setting::draws_on_card));
    OA_CHECK(renderer::supports(card, renderer::Setting::turned_on_card));
    OA_CHECK(!renderer::supports(empty, renderer::Setting::turned_on_card));
}

/// An engine session with nothing registered does not invent a turned view.
void test_unbound_engine_refuses_the_turned_view() {
    renderer::Session& session = renderer::engine_session();
    session.close();
    session.remove(renderer::Path::classic);
    session.remove(renderer::Path::live);
    OA_CHECK(!renderer::engine_admit(renderer::Path::live, renderer::Setting::turned_view));
    OA_CHECK(renderer::engine_drawing() == renderer::Path::classic);
    OA_CHECK(!session.is_open());
    OA_CHECK(!session.capabilities().turned_view);
    OA_CHECK(!session.capabilities().programmable_materials);
}

/// A frame of no size does not resize the session, and the seam does not run it.
void test_present_leaves_a_zero_view() {
    renderer::Session& session = renderer::engine_session();
    session.close();
    session.remove(renderer::Path::classic);
    session.remove(renderer::Path::live);
    Probe classic;
    session.add(renderer::Path::classic, probe_hooks(classic));
    int ran = 0;
    OA_CHECK(renderer::present(renderer::Path::classic, renderer::View{8, 8}, &ran));
    OA_CHECK(classic.creates == 1);
    OA_CHECK(classic.draws == 1);
    OA_CHECK(ran == 0);
    OA_CHECK(session.view().width == 8);
    OA_CHECK(session.view().height == 8);
    OA_CHECK(renderer::present(renderer::Path::classic, renderer::View{}, &ran));
    OA_CHECK(classic.resizes == 0);
    OA_CHECK(classic.draws == 2);
    OA_CHECK(ran == 0);
    OA_CHECK(session.view().width == 8);
    OA_CHECK(session.view().height == 8);
    session.close();
    session.remove(renderer::Path::classic);
}

} // namespace

int main() {
    test_refusal_uses_the_classic_view();
    test_create_failure_keeps_classic();
    test_missing_picture_keeps_classic();
    test_null_hooks();
    test_heat_without_the_capability_is_refused();
    test_classic_declines_an_extra_setting();
    test_the_session_does_not_run_the_frame();
    test_supports_and_words();
    test_unbound_engine_refuses_the_turned_view();
    test_present_leaves_a_zero_view();
    return oa::test::check_exit_status();
}
