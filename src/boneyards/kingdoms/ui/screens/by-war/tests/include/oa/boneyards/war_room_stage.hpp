// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's multiplayer screens over the War Room, worked by pointer and
// keys, and the session a Rover replay answers: what the War Room's own
// console and the Crusades' console tests share.
#pragma once

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::boneyards::war_room_stage {

using kingdoms_warroom::SessionConfig;
using kingdoms_warroom::WarRoomSession;
using formats::gui::Widget;
namespace mp = oa::kingdoms::ui::screens_multiplayer;
using Rows = std::vector<std::string>;

inline constexpr int32_t kEnter = 13, kEscape = 27;

struct Point {
    int32_t x{};
    int32_t y{};
};

/// The game's screens over a dialogue, worked by pointer and keys.
struct Stage {
    mp::WarRoomDialogue& dialogue;
    /// Runs what feeds the dialogue for one frame.
    std::function<void(uint32_t)> feed;
    std::vector<std::string> sounds{};
    uint32_t clock{};
    bool changed{}; ///< the last frame is to be drawn
    /// Returns the dialogue in front now; empty when it is always `dialogue`.
    std::function<mp::WarRoomDialogue*()> live_dialogue{};
    mutable oa::kingdoms::app::fixture::CutWords reader;
    mp::Screens screens;

    /// Opens the multiplayer screens and presses their way into the Boneyards.
    ///
    /// @param files the installed game files
    /// @param shown the dialogue over the War Room
    /// @param frame runs what feeds the dialogue for one frame
    /// @param live returns the dialogue in front now; null when it is always `shown`
    Stage(
        oa::AssetStore& files,
        mp::WarRoomDialogue& shown,
        std::function<void(uint32_t)> frame,
        std::function<mp::WarRoomDialogue*()> live = nullptr
    )
        : dialogue(shown), feed(std::move(frame)), live_dialogue(std::move(live)), reader(files),
          screens(files, settings(files)) {
        (void)screens.activate(place("Boneyards"));
        OA_CHECK(screens.current() == "byupdateconsole");
    }

    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

    /// Returns the session the screens ask.
    ///
    /// @param files the installed game files
    mp::Session settings(oa::AssetStore& files) {
        mp::Session result;
        result.context = this;
        result.connected = [](void*) { return true; };
        result.war_room_dialogue = [](void* context) {
            auto* stage = static_cast<Stage*>(context);
            return stage->live_dialogue ? stage->live_dialogue() : &stage->dialogue;
        };
        result.sound = [](void* context, std::string_view file) {
            static_cast<Stage*>(context)->sounds.emplace_back(file);
        };
        oa::kingdoms::app::fixture::bind_chat_font(result, files);
        oa::kingdoms::app::fixture::bind_measures(result, files);
        return result;
    }

    /// Runs as many frames as the game would.
    void step(int frames = 4) {
        for (int frame = 0; frame < frames; ++frame) {
            feed(clock += 33);
            changed = screens.update();
        }
    }

    /// Tells whether a screen is the one in front, and prints both when not.
    /// All of the screen's words must be there to read.
    ///
    /// @param screen the screen's name
    [[nodiscard]] bool on(std::string_view screen) const {
        if (screens.current() != screen)
            std::fprintf(
                stderr,
                "on %s, not %s\n",
                std::string(screens.current()).c_str(),
                std::string(screen).c_str()
            );
        const auto unread = cut();
        if (!unread.empty())
            std::fprintf(stderr, "on %s: %s\n", std::string(screen).c_str(), unread.c_str());
        OA_CHECK(unread.empty());
        return screens.current() == screen;
    }

    /// Returns the first words on the screen that are cut or missing; empty when all can be read.
    [[nodiscard]] std::string cut() const {
        for (const Widget& panel : screens.panels())
            if (auto unread = reader.find(panel); !unread.empty())
                return unread;
        return {};
    }

    /// Finds a control of the panels on the screen, the front one first.
    [[nodiscard]] const Widget* find(std::string_view control) const {
        const auto panels = screens.panels();
        for (std::size_t i = panels.size(); i-- > 0;)
            for (const Widget& w : panels[i].children)
                if (w.name.text == control)
                    return &w;
        return nullptr;
    }

    /// Finds a control that must be on the screen; an empty one, and a failed check, when it is not.
    ///
    /// @param control the control's name
    [[nodiscard]] const Widget& at(std::string_view control) const {
        static const Widget none{};
        const Widget* w = find(control);
        if (w == nullptr)
            std::fprintf(stderr, "no control %s\n", std::string(control).c_str());
        OA_CHECK(w != nullptr);
        return w != nullptr ? *w : none;
    }

    /// Returns a control's place among those of the screen in front.
    ///
    /// @param control the control's name
    [[nodiscard]] std::size_t place(std::string_view control) const {
        const auto all = screens.controls();
        const auto found =
            std::ranges::find_if(all, [&](const Widget& w) { return w.name.text == control; });
        OA_CHECK(found != all.end());
        return static_cast<std::size_t>(found - all.begin());
    }

    /// Returns the middle of a control.
    ///
    /// @param control the control's name
    [[nodiscard]] Point centre(std::string_view control) const {
        const Widget& w = at(control);
        return {w.x + w.width / 2, w.y + w.height / 2};
    }

    /// Presses the primary button.
    ///
    /// @param where the pointer's place
    void press(Point where) { (void)screens.pointer(where.x, where.y, true); }

    /// Lets the primary button go and runs a frame.
    ///
    /// @param where the pointer's place
    void release(Point where) {
        (void)screens.pointer(where.x, where.y, false);
        step(1);
    }

    /// Presses and lets go a button and runs a frame.
    ///
    /// @param where the pointer's place
    /// @param secondary true for the secondary button
    void click(Point where, bool secondary = false) {
        (void)screens.pointer(where.x, where.y, true, secondary);
        (void)screens.pointer(where.x, where.y, false, secondary);
        step(1);
    }

    /// Clicks the middle of a control.
    ///
    /// @param control the control's name
    void click(std::string_view control) { click(centre(control)); }

    /// Presses a key and runs a frame.
    ///
    /// @param code the key's code
    void key(int32_t code) {
        (void)screens.key(code);
        step(1);
    }

    /// Types words and presses Enter.
    ///
    /// @param text the words
    void say(std::string_view text) {
        screens.type(text);
        key(kEnter);
    }

    /// The words in view in a list's rows.
    [[nodiscard]] Rows rows(std::string_view list) const {
        Rows found;
        for (const Widget& cell : at(list).children)
            if (cell.enabled != 0 && !cell.texts.empty() && !cell.texts.front().text.text.empty())
                found.push_back(cell.texts.front().text.text);
        return found;
    }

    /// The words of the menu in front.
    [[nodiscard]] Rows menu() const {
        Rows found;
        for (const Widget& line : screens.controls())
            if (line.kind == formats::gui::Kind::static_widget && !line.texts.empty())
                found.push_back(line.texts.front().text.text);
        return found;
    }

    /// The last line of the chat, its rows joined again. A further row of a line is set in.
    [[nodiscard]] std::string chat() const {
        std::string all;
        for (const auto& row : rows("ChatResults"))
            all += (all.empty() ? "" : " ") +
                   row.substr(std::min(row.find_first_not_of(' '), row.size()));
        return all;
    }

    /// The point of a list's row, counted from the first in view.
    [[nodiscard]] Point row(std::string_view list, int32_t index) const {
        const Widget& w = at(list);
        return {w.x + 40, w.y + 17 * index + 8};
    }

    /// Returns the words a control shows in its present state.
    ///
    /// @param control the control's name
    [[nodiscard]] std::string text(std::string_view control) const {
        const Widget& w = at(control);
        const auto state = static_cast<std::size_t>(w.state);
        return state < w.texts.size() ? w.texts[state].text.text : std::string{};
    }

    /// What is typed in an entry.
    [[nodiscard]] std::string typed(std::string_view entry) const {
        return at(entry).edit_text.text;
    }
};

/// A profile's answer made of fields written here.
struct Answer {
    const std::vector<std::pair<std::string, std::string>>& texts;

    /// Returns the fields as the service hands them over. They read this answer.
    [[nodiscard]] screens::ProfileFields fields() {
        screens::ProfileFields made{};
        made.user = this;
        made.get_string = [](void* user, const char* key, char* out, std::size_t capacity) {
            for (const auto& [name, value] : static_cast<Answer*>(user)->texts)
                if (name == key) {
                    std::snprintf(out, capacity, "%s", value.c_str());
                    return true;
                }
            return false;
        };
        made.get_int = [](void*, const char*, int32_t*) { return false; };
        made.get_uint = [](void* user, const char* key, uint32_t* out) {
            for (const auto& [name, value] : static_cast<Answer*>(user)->texts)
                if (name == key) {
                    *out = static_cast<uint32_t>(std::stoul(value));
                    return true;
                }
            return false;
        };
        return made;
    }
};

// Where the War Room keeps the Boneyards' settings in the player's folder,
// and the one that says the player has been told of the Crusades.
inline constexpr const char* kSettingsFile = "warroom.conf";
inline constexpr std::string_view kSettingPrefix = "open-annihilation.kingdoms.boneyards.";
inline constexpr std::string_view kToldOfCrusades = "BYGoPlayTheMetaGame";

/// Writes one of the Boneyards' settings, keeping the others.
///
/// @param folder the player's folder
/// @param name the setting
/// @param value what it is set to
inline void
keep(const std::filesystem::path& folder, std::string_view name, std::string_view value) {
    auto kept = oa::platform::preferences::load(folder / kSettingsFile);
    kept[std::string(kSettingPrefix) + std::string(name)] = value;
    oa::platform::preferences::save(folder / kSettingsFile, kept);
}

/// The session a replay answers, which feeds its console as the game does.
struct Replayed {
    std::filesystem::path home{oa::test::make_scratch_directory("oa-kingdoms-war-room")};
    WarRoomSession session{};

    /// @param replay the replay's file
    /// @param install the installed game's folder; null for a session without one
    /// @param prepare writes what the player's folder holds beforehand; it
    ///     holds that the player has been told of the Crusades
    explicit Replayed(
        const char* replay,
        const char* install = nullptr,
        const std::function<void(const std::filesystem::path&)>& prepare = {}
    ) {
        keep(home, kToldOfCrusades, "1");
        if (prepare)
            prepare(home);
        SessionConfig config;
        config.player_folder = oa::platform::path_to_utf8(home);
        config.replay_file = replay;
        if (install != nullptr)
            config.install_dir = install;
        OA_CHECK(session.configure(config));
        OA_CHECK(session.open());
        // The login the player makes on the login console.
        OA_CHECK(session.login({"oa_check", "", false, nullptr}) == ServiceResult::pending);
    }

    /// Ends the session and removes the player's folder.
    ~Replayed() {
        session.shutdown();
        std::error_code ignored;
        std::filesystem::remove_all(home, ignored);
    }

    Replayed(const Replayed&) = delete;
    Replayed& operator=(const Replayed&) = delete;
};

} // namespace oa::boneyards::war_room_stage
