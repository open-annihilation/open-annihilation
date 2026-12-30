// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms check must drive the folder route and refuse an incomplete screen.
#include "oa/app/game_files/kingdoms_check.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/test/check.hpp"

#include <iostream>
#include <sstream>

namespace {

namespace view = oa::ui::game_files;
using oa::app::KingdomsCheck;
using view::ControlKind;
using view::PartKind;
using view::Step;

/// Supplies real layouts to the check and records which control it tapped.
struct Screen {
    view::Model shown{};
    view::Layout drawn{};
    ControlKind tapped{};
    std::size_t held{};
    bool idle{};
    bool quit{};
    bool accepts_tap = true;

    const view::Model& model() const { return shown; }

    const view::Layout& layout() const { return drawn; }

    bool waits_for_events_only() const { return idle; }

    std::size_t held_sources() const { return held; }

    void request_quit() { quit = true; }

    bool tap(view::Control control) {
        tapped = control.kind;
        return accepts_tap;
    }

    void draw(Step step) {
        shown.step = step;
        drawn = view::lay_out(shown, {1194, 834}, {});
    }

    void pass(KingdomsCheck& check, ControlKind wanted) {
        tapped = ControlKind::none;
        KingdomsCheck::pass(&check, *this);
        OA_CHECK(tapped == wanted);
    }

    Screen() {
        view::hand_other_game_files(shown, oa::platform::kingdoms());
        shown.offers_pick_folder = true;
        shown.offers_copy_yourself = true;
        draw(Step::first_run);
    }

    void show_parts(KingdomsCheck& check) {
        pass(check, ControlKind::choose_folder);
        OA_CHECK(!quit);
        // The package is hashed away from the screen. That step waits, and does not fail the route.
        draw(Step::looking);
        pass(check, ControlKind::none);
        OA_CHECK(!quit);
        for (const auto kind :
             {PartKind::kingdoms_base,
              PartKind::kingdoms_iron_plague,
              PartKind::kingdoms_online,
              PartKind::kingdoms_movies,
              PartKind::kingdoms_music,
              PartKind::kingdoms_maps,
              PartKind::kingdoms_atlas}) {
            view::PartRow row{};
            row.kind = kind;
            row.has_switch =
                kind == PartKind::kingdoms_movies || kind == PartKind::kingdoms_iron_plague;
            shown.parts.push_back(row);
        }
        draw(Step::ready_to_copy);
    }

    void show_copy(KingdomsCheck& check) {
        show_parts(check);
        pass(check, ControlKind::copy);
        OA_CHECK(!quit);
        draw(Step::copying);
    }

    void show_play(KingdomsCheck& check) {
        show_copy(check);
        pass(check, ControlKind::none);
        OA_CHECK(!quit);
        shown.ready_summary = "Total Annihilation: Kingdoms with Iron Plague.";
        draw(Step::ready_to_play);
    }

    void refused(KingdomsCheck& check) {
        pass(check, ControlKind::none);
        OA_CHECK(quit);
        OA_CHECK(check.finish(0) == 1);
    }
};

/// Checks the source and capabilities the screen gets from the picker.
void picker() {
    using namespace oa::app;
    auto& check = kingdoms_check();
    const auto hooks = check.install("/Games/Kingdoms");
    OA_CHECK(hooks.context == &check);
    OA_CHECK(hooks.show_picker != nullptr);
    OA_CHECK(hooks.capabilities != nullptr);
    if (hooks.show_picker == nullptr || hooks.capabilities == nullptr || !hooks.context)
        return;
    const auto bits = hooks.capabilities(hooks.context);
    OA_CHECK(has_capability(bits, GameFilesCapability::pick_folder));
    OA_CHECK(has_capability(bits, GameFilesCapability::shared_documents));
    bool answered = false;
    hooks.show_picker(
        hooks.context,
        PickKind::game_folder,
        [](void* context, const std::vector<std::string>& paths, bool movable, const char* error) {
            *static_cast<bool*>(context) = true;
            OA_CHECK(paths == std::vector<std::string>{"/Games/Kingdoms"});
            OA_CHECK(!movable && !error);
        },
        &answered
    );
    OA_CHECK(answered);
    answered = false;
    hooks.show_picker(
        hooks.context,
        PickKind::demo_installer,
        [](void* context, const std::vector<std::string>& paths, bool movable, const char* error) {
            *static_cast<bool*>(context) = true;
            OA_CHECK(paths.empty() && !movable && error);
        },
        &answered
    );
    OA_CHECK(answered);
}

/// A fresh run needs every step and a successful start, even after a previous success.
void complete_route() {
    auto& check = oa::app::kingdoms_check();
    Screen screen;
    screen.show_play(check);
    OA_CHECK(check.finish(0) == 1);
    screen.pass(check, ControlKind::play);
    OA_CHECK(!screen.quit);
    OA_CHECK(check.finish(0) == 0);
    OA_CHECK(check.finish(1) == 1);

    const auto other = +[](const oa::app::StartOptions&, int status) { return status + 5; };
    oa::app::StartOptions start;
    start.game = "kingdoms";
    OA_CHECK(oa::app::finish_files_check(start, 0, other) == 0);
    OA_CHECK(oa::app::finish_files_check(start, 2, other) == 1);
    start.game = "totala";
    OA_CHECK(oa::app::finish_files_check(start, 2, other) == 7);
    static_cast<void>(check.install("another folder"));
    OA_CHECK(check.finish(0) == 1);
    screen = {};
    screen.show_play(check);
    screen.accepts_tap = false;
    screen.pass(check, ControlKind::play);
    OA_CHECK(screen.quit && check.finish(0) == 1);
}

/// A missing choice, an out-of-order screen or a lost part must stop the check.
void refused_routes() {
    const auto reject_first = [](auto change) {
        KingdomsCheck check;
        Screen screen;
        change(screen);
        screen.refused(check);
    };
    reject_first([](Screen& s) { s.shown.files.offers_other_game = false; });
    reject_first([](Screen& s) { s.drawn.focus_order.clear(); });
    reject_first([](Screen& s) { s.draw(Step::ready_to_copy); });
    reject_first([](Screen& s) { s.draw(Step::problem); });
    const auto reject_parts = [](auto change) {
        KingdomsCheck check;
        Screen screen;
        screen.show_parts(check);
        change(screen);
        screen.refused(check);
    };
    reject_parts([](Screen& s) { s.shown.parts.pop_back(); });
    reject_parts([](Screen& s) { s.shown.parts[0].kind = PartKind::music; });
    reject_parts([](Screen& s) { s.shown.parts[0].has_switch = true; });
    reject_parts([](Screen& s) { s.shown.parts[1].kind = PartKind::music; });
    reject_parts([](Screen& s) { s.shown.parts[1].has_switch = false; });
    reject_parts([](Screen& s) { s.shown.parts[1].on = false; });
    reject_parts([](Screen& s) { s.shown.parts[3].has_switch = false; });
    reject_parts([](Screen& s) { s.drawn.list.items.clear(); });
    const auto stopped = [](KingdomsCheck& check, Screen& screen, const char* reason) {
        screen.idle = true;
        screen.pass(check, ControlKind::none);
        OA_CHECK(screen.quit);
        std::ostringstream caught;
        auto* previous = std::cout.rdbuf(caught.rdbuf());
        const int status = check.finish(0);
        std::cout.rdbuf(previous);
        OA_CHECK(status == 1);
        OA_CHECK(caught.str().find(reason) != std::string::npos);
    };
    KingdomsCheck stalled;
    Screen copying;
    copying.show_copy(stalled);
    stopped(stalled, copying, "stopped polling the copy");
    KingdomsCheck paused;
    Screen looking;
    looking.draw(Step::looking);
    stopped(paused, looking, "stopped polling the package");
    KingdomsCheck lost;
    Screen base;
    base.show_play(lost);
    base.shown.ready_summary = "Total Annihilation: Kingdoms.";
    base.refused(lost);
    KingdomsCheck held;
    Screen waiting;
    waiting.show_play(held);
    waiting.held = 1;
    waiting.refused(held);
}

} // namespace

int main() {
    picker();
    complete_route();
    refused_routes();
    return oa::test::check_exit_status();
}
