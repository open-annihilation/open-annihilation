// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_mainmenu.hpp"

#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <algorithm>
#include <utility>
#include <new>

namespace oa::kingdoms::ui::screens_mainmenu {
namespace {

/// The plain buttons of the main menu, skirmish setup and pause menus.
constexpr std::string_view kPlainButtons[] = {
    "Options",
    "GameInfo",
    "Exit",
    "ExitToWindows",
    "ExitToMainMenu",
    "Restart",
    "Resume",
    "Proceed",
    "Previous",
    "Play",
    "LoadSkirmish",
    "PlayerSide",
    "MainMenu",
    "HostGame",
    "Join",
    "EnterTCPIPAddress",
    "Update",
    "OK",
    "Cancel",
    "ChangeUser",
    "NextPage",
    "PreviousPage",
    "LoadGame",
    "SaveGame",
    "Map",
    "ViewMap"
};

struct MovieBox {
    std::string_view name;
    HitBox box;
};

/// The four movie buttons and the boxes inside them that take the pointer.
constexpr MovieBox kMovieBoxes[] = {
    {"PlayStory", {289, 217, 62, 168}},
    {"PlayPlayer", {487, 216, 63, 157}},
    {"PlayComputer", {71, 219, 101, 158}},
    {"Credits", {124, 42, 71, 130}},
};

} // namespace

bool same_name(std::string_view left, std::string_view right) noexcept {
    const auto lower = [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    };
    return std::equal(left.begin(), left.end(), right.begin(), right.end(), [&](char a, char b) {
        return lower(a) == lower(b);
    });
}

bool movie_hit_box(std::string_view name, HitBox& box) noexcept {
    for (const auto& button : kMovieBoxes)
        if (same_name(name, button.name)) {
            box = button.box;
            return true;
        }
    return false;
}

Role control_role(std::string_view name, HitBox& box) noexcept {
    for (const auto button : kPlainButtons)
        if (same_name(name, button))
            return Role::plain_button;
    return movie_hit_box(name, box) ? Role::movie_button : Role::other;
}

void* MenuSession::reserve(uint32_t bytes) {
    storage_.reset(new (std::nothrow) unsigned char[bytes]{});
    return storage_.get();
}

void MenuSession::open(Destination target, void*, int32_t mode, uint32_t service) {
    next_.destination = target;
    switch (target) {
    case Destination::book:
        next_.panel = "guis/bod.gui";
        break;
    case Destination::opponent:
        next_.panel = "guis/selectgame.gui";
        break;
    case Destination::machine:
        next_.panel = mode == 0                            ? "guis/battlemenusingle.gui"
                      : static_cast<uint8_t>(service) != 0 ? "guis/bybattlemenumulti.gui"
                                                           : "guis/battlemenumulti.gui";
        break;
    case Destination::options:
        next_.panel = "guis/options.gui";
        break;
    case Destination::none:
        break;
    }
}

void MenuSession::pause(int32_t value) {
    paused = value != 0;
}

bool MenuSession::play(std::string_view file) {
    next_.movie = file;
    return true;
}

void MenuSession::finish_movie() {
    if (!paused)
        return;
    pause(0);
    if (std::exchange(intro_, false))
        played = 1;
}

void MenuSession::start_movie(std::string_view file) {
    intro_ = file == media::video::intro_movie;
    pause(1);
    if (!play(file))
        finish_movie();
}

void MenuSession::exit_front() {
    next_.quit = true;
}

Selection MenuSession::take() {
    return std::exchange(next_, {});
}

void video_play_menu_movie(
    KingdomsWindow& panel,
    const KingdomsWindow& source,
    const gui::DesktopRecords& desktop,
    MenuSession& session
) {
    const gui::ToolkitAccess access(desktop.store, desktop.hooks, desktop.desktop);
    const auto named = [&](const char* name) {
        return gui::toolkit_ops::window_is_named(&source, name, access);
    };
    const auto create = [&](Destination target, uint32_t bytes) {
        if (void* storage = session.reserve(bytes))
            session.open(target, storage, 0, 0);
    };
    if (named("PlayStory")) {
        (void)session.campaign();
        session.story = 0;
        create(Destination::book, 158);
        panel.close = 1;
        if (!session.played)
            session.start_movie(media::video::intro_movie);
    } else if (named("PlayPlayer")) {
        create(Destination::opponent, 333);
        panel.close = 1;
    } else if (named("PlayComputer")) {
        create(Destination::machine, 436);
        panel.close = 1;
    } else if (named("Options")) {
        create(Destination::options, 193);
    } else if (named("Credits")) {
        session.start_movie(media::video::credits_movie);
    } else if (named("Exit")) {
        panel.close = 1;
        session.exit_front();
    }
}

} // namespace oa::kingdoms::ui::screens_mainmenu
