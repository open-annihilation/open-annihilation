// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every message box of Kingdoms shows its longest sentence whole, in English, German and
// French on the 640x480 picture, at interface sizes 100% and 200%: the installed boxes over
// the menus, the network screens and a battle, and Open Annihilation's own notices. Enter and
// Escape answer each box as the installed game's do.
//
// The command line names the catalogue file of the engine's own words.
#include "campaign.hpp"
#include "game_sound.hpp"
#include "menu_controls.hpp"
#include "menu_play.hpp"
#include "oa_screens_probe.hpp"
#include "runtime_calls.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_ingame_menus.hpp"
#include "oa/kingdoms/ui/screens_loadsave.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/text/captions.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/settings/profile.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using oa::formats::gui::Widget;
using WidgetKind = oa::formats::gui::Kind;
namespace interface = oa::data::languages;
namespace multiplayer = oa::kingdoms::ui::screens_multiplayer;
namespace prefs = oa::platform::preferences;

struct Language {
    const char* word{}; ///< the installed files' name for it
    const char* tag{};
};

constexpr Language shown_languages[]{{"english", "en"}, {"german", "de"}, {"french", "fr"}};
constexpr int32_t interface_sizes[]{100, 200};

/// The installed game's picture, and one with room for twice the size.
struct Picture {
    int32_t width{}, height{};
};

constexpr Picture pictures[]{{640, 480}, {1280, 960}};

/// The answers of the installed boxes' buttons.
constexpr int32_t ok = 1, cancel = 2, yes = 4, no = 8;

struct Box {
    const char* name{};
    int32_t enter{}, escape{};
};

constexpr Box boxes[]{{"ok", ok, ok}, {"okcancel", ok, cancel}, {"yesno", yes, no}};

/// The most letters a player's name takes, in the widest letter.
const std::string longest_name(20, 'W');

/// The settings of a run at one interface size.
struct InterfaceSize {
    oa::ui::settings::ProfileSettings read;

    explicit InterfaceSize(int32_t percent)
        : read(
              oa::ui::settings::read_profile_settings(
                  prefs::Values{
                      {std::string(oa::ui::engine_settings::key::interface_size),
                       std::to_string(percent)}
                  },
                  {}
              )
          ) {
        give(quiet);
    }

    /// Puts them in effect for the runs of a shell.
    void give(oa::ui::game_switch::GameServices& services) {
        services.request.playing = oa::platform::GameId::kingdoms;
        services.settings = &read;
    }

    InterfaceSize(const InterfaceSize&) = delete;
    InterfaceSize& operator=(const InterfaceSize&) = delete;

    ~InterfaceSize() { quiet.settings = nullptr; }
};

/// The installed game in one language, with the sentences of its catalogue.
struct Play : MenuPlay {
    const Language& language;
    data::languages::TranslationTable table{};
    PictureCache measures{};
    bool open{};

    Play(const Language& chosen, InterfaceSize& size) : language(chosen) {
        size.give(quiet);
        run.interface_language = chosen.word;
        open = hooks.create(&run);
        OA_CHECK(open);
        if (!open)
            return;
        show_interface_language(run);
        OA_CHECK(data::languages::load_translation_table(&table, *run.store, chosen.word));
        OA_CHECK(table.count > 0);
    }

    ~Play() { data::languages::translation_table_free(&table); }

    [[nodiscard]] std::string wording(const char* id) const {
        return data::languages::translate(&table, id);
    }

    /// Returns the sentence that stands highest in a box's space, with the longest name in the
    /// place of a name.
    std::string longest(const Widget& message) {
        present::surface::Frame frame(1, 1);
        std::string found;
        int32_t height = 0;
        for (const auto& entry : std::span(table.entries, table.count)) {
            std::string words = entry.translation;
            if (const auto at = words.find("%s"); at != std::string::npos)
                words.replace(at, 2, longest_name);
            const auto needed = measures.text_height(
                *run.store, frame, message.font.name.text, words, message.width
            );
            if (std::pair(needed, words.size()) > std::pair(height, found.size())) {
                height = needed;
                found = std::move(words);
            }
        }
        return found;
    }

    /// Checks that a box's sentence is the one asked for and that all of it is drawn.
    void reads(const char* place, Widget box, const std::string& words) {
        std::erase_if(box.children, [](const Widget& w) { return w.name.text != "Message"; });
        OA_CHECK(box.children.size() == 1);
        if (box.children.empty())
            return;
        const auto& message = box.children.front();
        const auto state = static_cast<std::size_t>(message.state);
        OA_CHECK(state < message.texts.size() && message.texts[state].text.text == words);
        // A reader keeps what it found whole, so each box has a new one.
        const auto problem = fixture::CutWords(*run.store).find(box);
        if (!problem.empty())
            std::cerr << place << " in " << language.word << ": " << problem << '\n';
        OA_CHECK(problem.empty());
    }
};

const Widget* message_of(Widget& box) {
    return ui::gui::panel::find(box, "Message");
}

/// The installed boxes over a menu, a battle or a room. Every notice and question that the
/// game opens over them comes this way.
void installed_boxes(Play& play) {
    for (const auto& box : boxes) {
        const auto shows = [&](std::string words) {
            return runtime_calls::show_message(
                       play.run, {box.name, std::move(words), play.run.options.language()}
                   ) &&
                   play.run.requester;
        };
        OA_CHECK(shows("Hi"));
        const auto* message = message_of(play.run.message_box.root);
        OA_CHECK(message != nullptr);
        if (!message)
            return;
        const auto words = play.longest(*message);
        play.key(menu_keys::enter);
        for (const auto& [key, answer] :
             {std::pair(menu_keys::enter, box.enter), std::pair(menu_keys::escape, box.escape)}) {
            OA_CHECK(shows(words));
            play.reads(box.name, play.run.message_box.root, words);
            play.key(key);
            OA_CHECK(!play.run.requester && play.run.message_box.choice == answer);
        }
    }
}

/// The question after a change of the pointer. A player who does not see the new pointer must
/// not keep it by accident, so Enter leaves the question open. Escape takes the change back,
/// and the first letter of OK keeps it.
void pointer_question(Play& play) {
    const auto lamp = [&] {
        const auto page = runtime_calls::shown_options(play.run);
        const auto found = std::ranges::find_if(page.children, [](const Widget& w) {
            return w.name.text == "HardwareCursor" && w.kind == WidgetKind::check_box;
        });
        OA_CHECK(found != page.children.end());
        return found == page.children.end() ? Widget{} : *found;
    };
    const auto press = [&](std::string_view name) {
        const auto page = runtime_calls::shown_options(play.run);
        const auto found = std::ranges::find_if(page.children, [&](const Widget& w) {
            return w.name.text == name && w.kind != WidgetKind::static_widget;
        });
        OA_CHECK(found != page.children.end());
        if (found != page.children.end())
            play.click(found->x + found->width / 2, found->y + found->height / 2);
    };
    const auto page = [&] { return play.run.options_dialog->page(); };
    runtime_calls::open_installed_options(play.run);
    press("Visual");
    const int32_t dark = lamp().state;
    press("HardwareCursor");
    OA_CHECK(page() == "okcancel");
    play.reads(
        "The pointer's question",
        runtime_calls::shown_options(play.run),
        play.wording("CONFIRM_HARDWARE_CURSOR")
    );
    play.key(menu_keys::enter);
    OA_CHECK(page() == "okcancel");
    play.key(menu_keys::escape);
    OA_CHECK(page() == "visualoptions" && lamp().state == dark);
    press("HardwareCursor");
    play.key(std::tolower(static_cast<unsigned char>(play.wording("MESG_BOX_OK").front())));
    OA_CHECK(page() == "visualoptions" && lamp().state != dark);
    play.key(menu_keys::escape);
    OA_CHECK(!play.run.options_dialog);
}

/// The War Room's box for its own notices and for a page from another player.
constexpr std::string_view page_box = "bypagemessagedialogue";
/// The most letters a page has.
constexpr std::size_t page_letters = 255;

/// A dialogue of the network screens that has one sentence to tell.
struct Teller : multiplayer::WarRoomDialogue {
    multiplayer::DialogueNotice notice{};
    std::string page{}; ///< what the War Room's own box tells, while it is open
    int agreed{};

    std::string_view screen() const override { return page.empty() ? "" : page_box; }

    void opened(Widget& panel, const oa::AssetStore&) override {
        constexpr int32_t wrapped = 0x10;
        auto* message = ui::gui::panel::find(panel, "Message");
        OA_CHECK(message != nullptr);
        if (message)
            ui::gui::panel::caption(*message, page, wrapped);
    }

    bool refresh(Widget&, const oa::AssetStore&) override { return false; }

    void press(Widget&, std::string_view) override { page.clear(); }

    void dismiss() override { page.clear(); }

    multiplayer::DialogueNotice take_notice() override { return std::exchange(notice, {}); }

    void agree() override { ++agreed; }

    std::size_t text_limit(std::string_view) const override { return 0; }

    bool masked(std::string_view) const override { return false; }

    std::span<const multiplayer::DialoguePicture> pictures() const override { return {}; }

    multiplayer::DialogueScroll scroll() const override { return {}; }

    void scroll_to(int32_t) override {}

    void slid(Widget&, std::string_view, int32_t) override {}

    void choose(Widget&, std::string_view, int32_t) override {}
};

/// The network screens open the same installed boxes themselves. The War Room has one more.
void network_boxes(Play& play) {
    Teller teller;
    multiplayer::Session session;
    session.launch = {1, "Ari", "Isles", "Cloud"};
    session.expansion = true;
    session.connected = [](void*) { return true; };
    session.context = &teller;
    session.war_room_dialogue = [](void* context) -> multiplayer::WarRoomDialogue* {
        return static_cast<Teller*>(context);
    };
    fixture::bind_measures(session, *play.run.store);
    multiplayer::Screens screens(*play.run.store, session);
    const auto controls = screens.controls();
    const auto boneyards =
        std::ranges::find_if(controls, [](const Widget& w) { return w.name.text == "Boneyards"; });
    OA_CHECK(boneyards != controls.end());
    if (boneyards == controls.end())
        return;
    (void)screens.activate(static_cast<std::size_t>(boneyards - controls.begin()), false);
    OA_CHECK(screens.in_war_room());
    const auto shown = [&] {
        Widget panel;
        const auto now = screens.controls();
        panel.children.assign(now.begin(), now.end());
        return panel;
    };
    for (const bool asks : {false, true}) {
        const std::string_view name = asks ? "okcancel" : "ok";
        const auto tell = [&](const std::string& words) {
            teller.notice = {words, asks};
            OA_CHECK(screens.update() && screens.current() == name);
        };
        tell("Hi");
        auto box = shown();
        const auto* message = message_of(box);
        OA_CHECK(message != nullptr);
        if (!message)
            return;
        const auto words = play.longest(*message);
        (void)screens.key(menu_keys::escape);
        teller.agreed = 0;
        tell(words);
        play.reads("A network box", shown(), words);
        (void)screens.key(menu_keys::enter);
        OA_CHECK(screens.current() != name && teller.agreed == (asks ? 1 : 0));
        tell(words);
        (void)screens.key(menu_keys::escape);
        OA_CHECK(screens.current() != name && teller.agreed == (asks ? 1 : 0));
        if (asks)
            continue;
        // A page is as long as its sender can type it, after the sender's name.
        std::string page = words;
        while (page.size() < page_letters)
            page += ' ' + words;
        page.resize(page_letters);
        for (const auto& told : {words, "<Page from " + longest_name + "> " + page}) {
            teller.page = told;
            OA_CHECK(screens.update() && screens.current() == page_box);
            play.reads("The War Room's box", shown(), told);
            (void)screens.key(menu_keys::escape);
            (void)screens.update();
            OA_CHECK(teller.page.empty() && screens.current() != page_box);
        }
    }
}

/// Save's name: it takes the letters its line has room for, as many as the original does. Save
/// without a name, or with one no file can have, says so in a box over the dialog, which goes
/// on and takes letters once the box is answered.
void save_name(Play& play) {
    auto& run = play.run;
    OA_CHECK(run.chooser != nullptr);
    if (!run.chooser)
        return;
    const auto name = [&] {
        auto shown = run.chooser->panel();
        const auto* line = ui::gui::panel::find(shown, "GameName");
        return line ? line->edit_text.text : std::string("no line");
    };
    const auto type = [&](std::string_view letters) {
        for (const char letter : letters)
            play.key(letter);
    };
    // What the original's line held after the same letters.
    const std::pair<std::string, std::string> typed[]{
        {std::string(45, 'a'), std::string(31, 'a')},
        {std::string(80, 'i'), std::string(47, 'i')},
        {std::string(40, 'w'), std::string(18, 'w')},
        {"abcdefghijklmnopqrstuvwxyzabcdefghijkl", "abcdefghijklmnopqrstuvwxyzabi"},
    };
    for (const auto& [letters, held] : typed) {
        type(letters);
        if (name() != held)
            std::cerr << letters << " became " << name() << '\n';
        OA_CHECK(name() == held);
        type(std::string(letters.size(), '\b'));
        OA_CHECK(name().empty());
    }
    const auto refused = [&](const char* sentence, int answer) {
        play.key(menu_keys::enter);
        play.steps(2);
        OA_CHECK(run.requester != nullptr && run.chooser != nullptr);
        if (!run.requester)
            return;
        play.reads("The save box's refusal", run.message_box.root, play.wording(sentence));
        play.key(answer);
        play.steps(2);
        OA_CHECK(!run.requester && run.showing_battle && run.chooser != nullptr);
    };
    refused("YOU_MUST_ENTER_A_GAME_NAME", menu_keys::enter);
    // The pointer stays where the box's own button was pressed.
    play.key(menu_keys::enter);
    if (run.requester) {
        const auto* button = ui::gui::panel::find(run.message_box.root, "Ok");
        OA_CHECK(button != nullptr);
        if (button) {
            const int x = button->x + button->width / 2, y = button->y + button->height / 2;
            play.click(x, y);
            play.steps(2);
            OA_CHECK(!run.requester && run.showing_battle && run.chooser != nullptr);
            OA_CHECK(run.battle_x == x && run.battle_y == y);
        }
    }
    type("fleet");
    OA_CHECK(name() == "fleet");
    type("?");
    refused("ENTER_VALID_FILENAME", menu_keys::escape);
    type("x");
    OA_CHECK(name() == "fleet?x");
    play.key(menu_keys::escape);
    play.steps(2);
    OA_CHECK(!run.chooser && run.showing_battle);
}

/// A battle's own boxes: a notice over the battlefield, the pointer's question in the battle's
/// options, and the question before the game ends.
void battle_boxes(Play& play) {
    namespace menus = oa::kingdoms::ui::screens_ingame_menus;
    auto& run = play.run;
    const auto folder = oa::test::make_scratch_directory("message-boxes");
    ui::screens_loadsave::SaveSession saves;
    saves.folder = folder;
    saves.accept = [](const auto&) {};
    run.saves = &saves;
    // Play the Machine, then the room's Play.
    play.click(121, 298);
    OA_CHECK(run.in_setup && play.begin());
    if (!run.showing_battle)
        return;
    play.steps(2);
    const auto let_go = [&](int code) {
        run.cinema.input.push_back({MenuEvent::Kind::key_up, 0, 0, code});
        OA_CHECK(play.hooks.receive_input(&run));
    };
    play.key(menu_keys::left_ctrl);
    play.key('l');
    play.steps(2);
    let_go('l');
    let_go(menu_keys::left_ctrl);
    OA_CHECK(run.requester != nullptr);
    if (run.requester)
        play.reads("A battle's notice", run.message_box.root, play.wording("NO_SAVED_GAMES"));
    play.key(menu_keys::enter);
    play.steps(2);
    OA_CHECK(!run.requester && run.showing_battle);
    pointer_question(play);
    play.steps(2);

    const auto press = [&](menus::Destination panel, const char* button) {
        Widget root;
        const auto file = menus::resource(ui::screens_loadsave::SaveMode::skirmish, panel);
        OA_CHECK(read_panel(*run.store, file, root).empty());
        const auto* control = ui::gui::panel::find(root, button);
        OA_CHECK(control != nullptr);
        if (!control)
            return;
        const auto [dx, dy] = battle_menu_shift(*run.battle);
        play.click(control->x + control->width / 2 + dx, control->y + control->height / 2 + dy);
        play.steps(2);
    };
    play.key(menu_keys::f1);
    let_go(menu_keys::f1);
    play.steps(2);
    press(menus::Destination::pause, "SaveGame");
    save_name(play);
    if (!battle_menu_open(*run.battle)) {
        play.key(menu_keys::f1);
        let_go(menu_keys::f1);
        play.steps(2);
    }
    press(menus::Destination::pause, "Exit");
    press(menus::Destination::exit, "ExitToWindows");
    OA_CHECK(run.dialog == Destination::confirm_exit);
    play.reads(
        "The question before the game ends",
        run.panel_root,
        ui::text::cross_platform_caption(play.wording("SURRENDER_BATTLE_TO_WINDOWS"))
    );
    run.saves = nullptr;
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
}

/// Leaves out the spaces and the line ends, which a broken line loses, and the case of the
/// letters, which a title does not keep.
std::string letters_of(std::string_view words) {
    std::string kept;
    for (const char letter : words)
        if (!std::isspace(static_cast<unsigned char>(letter)))
            kept += static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
    return kept;
}

/// Open Annihilation's own notices stand on the picture with every word in view. They are
/// drawn at the chosen size where the picture has the room, and at 100% on 640x480.
void engine_notices(const Language& language, int32_t size, const Picture& picture) {
    Runtime run(quiet);
    run.headless = true;
    run.screen.width = picture.width;
    run.screen.height = picture.height;
    run.sound = std::make_unique<GameSound>();
    auto& screens = *run.oa_screens;
    screens.open_menu("mainmenu1");
    const OaScreensProbe probe{screens};
    const auto whole = [&](const char* name, std::string_view title, std::string_view body) {
        OA_CHECK(screens.screen_id() == name);
        const auto placed = probe.place();
        const auto& shown = placed.shown;
        OA_CHECK(placed.scale_percent == (picture.width == 640 ? 100 : size));
        bool inside = shown.width > 0 && shown.x >= 0 && shown.y >= 0 &&
                      shown.x + shown.width <= run.screen.width &&
                      shown.y + shown.height <= run.screen.height;
        std::string drawn;
        for (const auto& item : probe.list().items) {
            drawn += item.text;
            if (item.text.empty())
                continue;
            const auto& at = item.rect;
            inside = inside && at.x >= 0 && at.y >= 0 && at.x + at.width <= placed.points_width &&
                     at.y + at.height <= placed.points_height;
        }
        drawn = letters_of(drawn);
        const bool read = drawn.find(letters_of(body)) != std::string::npos && probe.shows(title);
        if (!inside || !read)
            std::cerr << name << " in " << language.word << " at " << size
                      << "%: " << (inside ? "" : "outside the picture ") << shown.x << ','
                      << shown.y << ' ' << shown.width << 'x' << shown.height << ", drawn " << drawn
                      << '\n';
        OA_CHECK(inside && read);
        OA_CHECK(probe.key(menu_keys::enter) && !screens.modal());
    };
    screens.show_iron_plague_notice();
    whole(
        "oa_box_iron_plague_missing",
        interface::interface_text("Iron Plague"),
        interface::interface_text(
            "The Iron Plague is not installed in this TA: Kingdoms folder. Creon, the "
            "Iron Plague campaign and its maps are not available, and games that allow "
            "Creon cannot be joined."
        )
    );
    // A long folder, as a Steam library on another drive has.
    const std::string folder = "/media/player/Games and recordings/SteamLibrary/steamapps/common/"
                               "Total Annihilation Kingdoms with The Iron Plague";
    const auto found =
        oa::platform::game_installs::found_install_notice(oa::platform::kingdoms(), "GOG", folder);
    screens.notice("oa_box_found_install", "Game folder found", found, true);
    whole("oa_box_found_install", "Game folder found", found);
    // The answer to a press opens a box of its own kind over the menu.
    const std::string pages =
        "Steam's Game Mode has no browser for these pages. They are in " + folder + ".";
    screens.notice_now("oa_box_atlas", "Atlas of Darien", pages);
    whole("oa_box_atlas", "Atlas of Darien", pages);
}

} // namespace

int main(int argc, char** argv) {
    OA_CHECK(argc == 2);
    if (argc != 2)
        return oa::test::check_exit_status();
    std::ifstream file(argv[1], std::ios::binary);
    const std::string words{std::istreambuf_iterator<char>(file), {}};
    static interface::InterfaceText catalogue;
    OA_CHECK(catalogue.add(words));
    for (const int32_t size : interface_sizes) {
        InterfaceSize chosen(size);
        for (const auto& language : shown_languages) {
            {
                Play play(language, chosen);
                if (!play.open)
                    continue;
                installed_boxes(play);
                pointer_question(play);
                network_boxes(play);
                battle_boxes(play);
            }
            interface::set_interface_language(
                &catalogue, interface::chosen_language(language.tag, interface::english())
            );
            for (const auto& picture : pictures)
                engine_notices(language, size, picture);
            interface::set_interface_language(nullptr, interface::english());
        }
    }
    return oa::test::check_exit_status();
}
