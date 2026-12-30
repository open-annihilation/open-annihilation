// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/app/visitor_fixture.hpp"

#include "lan.hpp"
#include "loopback_address.hpp"
#include "menu_play.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"

#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/test/check.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace oa::kingdoms::app::fixture {

using Kind = MenuEvent::Kind;

/// Drives the installed connection boxes and keeps the receiving room's chat
/// from the start of its connection.
struct Visitor::State : MenuPlay {
    Launch launch{};

    bool start_at_games(int address) {
        ::setenv("OA_KINGDOMS_BIND_ADDRESS", tests::loopback_address(address).c_str(), 1);
        launch.headless = launch.skip_intro = launch.mute = true;
        run.launch = &launch;
        bind_lan(run);
        // No box on the way to the room may send on the connection screens' chat.
        run.session.chat = [](void*, std::string_view) { OA_CHECK(false); };
        if (!hooks.create(&run))
            return false;
        bind_chat_font(run.session, *run.store);
        bind_measures(run.session, *run.store);
        click(518, 300);
        return on("selectgame");
    }

    bool on(std::string_view screen) const {
        return run.opponents && run.opponents->current() == screen;
    }

    void frame() { OA_CHECK(hooks.receive_input(&run)); }

    bool wait_for(std::string_view screen) {
        for (int i = 0; i < 90 && !on(screen); ++i)
            frame();
        if (!on(screen))
            std::cerr << "Expected " << screen << ", found " << run.oa_screens->screen_id() << ' '
                      << run.problem << '\n';
        return on(screen);
    }

    void press(int code) {
        run.cinema.input.push_back({Kind::key, 0, 0, code});
        run.cinema.input.push_back({Kind::key_up, 0, 0, code});
        frame();
    }

    void type(std::string_view text) {
        run.cinema.input.push_back({.kind = Kind::text, .text = std::string(text)});
        frame();
    }

    const oa::formats::gui::Widget* control(std::string_view name) const {
        if (run.opponents)
            for (const auto& entry : run.opponents->controls())
                if (entry.name.text == name)
                    return &entry;
        return nullptr;
    }

    void select(std::string_view name) {
        const auto* entry = control(name);
        if (!entry)
            std::cerr << "Missing " << name << " on " << run.oa_screens->screen_id() << '\n';
        OA_CHECK(entry != nullptr);
        if (entry)
            click(entry->x + entry->width / 2, entry->y + entry->height / 2);
    }

    void fill(std::string_view name, std::string_view text, bool whole = false) {
        select(name);
        if (!whole) {
            press(text.front());
            type(text.substr(1));
        } else
            type(text);
        const auto* entry = control(name);
        OA_CHECK(entry && entry->edit_text.text == text);
    }

    bool entered() {
        for (int i = 0; i < 60 && !run.room_open(); ++i)
            frame();
        if (!run.room_open()) {
            std::cerr << "No room on " << run.oa_screens->screen_id() << ' ' << run.problem << '\n';
            return false;
        }
        OA_CHECK(run.menu->chatting());
        OA_CHECK(run.menu->edit_text().empty());
        OA_CHECK(run.room_lines.empty());
        return true;
    }
};

Visitor::Visitor() : state(std::make_unique<State>()) {
}

Visitor::~Visitor() = default;

const std::filesystem::path& Visitor::folder() const {
    return state->run.folder;
}

WarRoomHooks& Visitor::war_room() {
    return state->run.war_room;
}

bool Visitor::start_at_games(int address) {
    return state->start_at_games(address);
}

bool Visitor::on(std::string_view screen) const {
    return state->on(screen);
}

bool Visitor::wait_for(std::string_view screen) {
    return state->wait_for(screen);
}

void Visitor::frame() {
    state->frame();
}

void Visitor::click(int x, int y) {
    state->click(x, y);
}

void Visitor::press(int code) {
    state->press(code);
}

void Visitor::select(std::string_view name) {
    state->select(name);
}

void Visitor::fill(std::string_view name, std::string_view text, bool whole) {
    state->fill(name, text, whole);
}

void Visitor::leave_online() {
    runtime_calls::leave_online(state->run);
}

/// Joins the password-protected room through the list. Keep both rooms' entire
/// histories, including anything said before the other player sat down.
void Visitor::meet_guest(int address, std::string_view password) {
    State& host = *state;
    if (!host.entered()) {
        OA_CHECK(false);
        return;
    }
    State guest;
    ::setenv("OA_KINGDOMS_JOIN_ADDRESS", tests::loopback_address(address).c_str(), 1);
    OA_CHECK(guest.start_at_games(address + 1));
    {
        std::jthread serving([&](std::stop_token stop) {
            while (!stop.stop_requested() && host.run.lan->poll(true).empty())
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
        });
        guest.click(212, 389);
        guest.frame();
        guest.fill("Name", "guest");
        guest.click(558, 430);
        if (!guest.wait_for("entergamepassword")) {
            OA_CHECK(false);
            return;
        }
        guest.fill("Password", password);
        guest.press(menu_keys::enter);
        if (!guest.entered()) {
            OA_CHECK(false);
            return;
        }
    }
    ::unsetenv("OA_KINGDOMS_JOIN_ADDRESS");
    // The runtime is still windowless. Poll one turn at a time so that each
    // copy serves the other's packets while neither has pressed Ready.
    host.run.headless = guest.run.headless = false;
    const auto until = [&](auto ready) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (!ready() && std::chrono::steady_clock::now() < deadline) {
            host.frame();
            guest.frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return ready();
    };
    OA_CHECK(until([&] {
        return host.run.lan->stage() >= LanStage::seated &&
               guest.run.lan->stage() >= LanStage::seated;
    }));
    for (State* player : {&host, &guest}) {
        OA_CHECK(player->run.menu->edit_text().empty());
        player->press(menu_keys::enter);
        OA_CHECK(player->run.menu->edit_text().empty());
        OA_CHECK(player->run.room_lines.empty());
        OA_CHECK(player->run.lan->chat_lines().empty());
    }
    host.type("hello");
    host.press(menu_keys::enter);
    guest.type("welcome");
    guest.press(menu_keys::enter);
    OA_CHECK(until([&] {
        return !host.run.lan->chat_lines().empty() && !guest.run.lan->chat_lines().empty();
    }));
    const auto received = [](State& player, std::string_view greeting) {
        const auto lines = player.run.lan->chat_lines();
        OA_CHECK(lines.size() == 1 && lines.front().text == greeting);
        OA_CHECK(player.run.room_lines.size() == 2);
    };
    received(guest, "hello");
    received(host, "welcome");
}

} // namespace oa::kingdoms::app::fixture
