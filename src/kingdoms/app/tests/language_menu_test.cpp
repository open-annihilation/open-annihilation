// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// French screens: the navigation menus, one screen of each text path, the
// exit question from the shipped wording, and a caption that fits.
#include "input_script.hpp"
#include "loading.hpp"
#include "match_end.hpp"
#include "menu_controls.hpp"
#include "skirmish.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/kingdoms/ui/hud/messages.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"
#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"

#include "oa/data/languages.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

namespace language = oa::kingdoms::ui::language;
namespace prefs = oa::platform::preferences;
using oa::formats::gui::Widget;

const char* kScreens[] = {
    "battlemenumulti",
    "battlemenusingle",
    "bod",
    "bybattlemenumulti",
    "bymetawarconsole",
    "bynniconsole",
    "byupdateconsole",
    "bywarconsole",
    "choosemap",
    "defeat",
    "diplomacy",
    "entertcpipaddress",
    "f2menumultiplayer",
    "f2menusingleplayer",
    "f2menuskirmish",
    "gameinfobriefing",
    "gameinformation",
    "gamesettings",
    "hostgame",
    "interfaceoptions",
    "loadgame",
    "mainmenu",
    "mainmenu1",
    "multiplayercontrol",
    "multiplayerexitmenu",
    "musicoptions",
    "options",
    "playercampaigndialogue",
    "playerdialogue",
    "savegame",
    "selectgame",
    "singleplayerexitmenu",
    "soundoptions",
    "startup",
    "victoryara",
    "viewmap",
    "visualoptions1",
    "x_credits_movie",
    "x_ingame",
    "x_logo_movie",
    "x_mission_movie",
    "yesno",
};

bool tdf_name(std::string_view name) {
    if (name.size() < 4)
        return false;
    const char* tail = name.data() + name.size() - 4;
    return (tail[0] == '.') && (tail[1] == 't' || tail[1] == 'T') &&
           (tail[2] == 'd' || tail[2] == 'D') && (tail[3] == 'f' || tail[3] == 'F');
}

void read_french(
    const oa::AssetStore& store,
    const std::string& directory,
    std::map<std::string, std::string>& french
) {
    for (const auto& entry : store.find(directory + "\\*.*")) {
        if (entry.name == "." || entry.name == "..")
            continue;
        const std::string path = directory + "\\" + entry.name;
        if (entry.directory) {
            read_french(store, path, french);
            continue;
        }
        if (!tdf_name(entry.name))
            continue;
        const auto data = store.read_if_present(path);
        if (!data)
            continue;
        oa::formats::tdf::Document document;
        oa::formats::tdf::document_init(&document);
        const bool parsed = oa::formats::tdf::parse_text(
            &document,
            reinterpret_cast<const char*>(data->bytes.data()),
            static_cast<uint32_t>(data->bytes.size()),
            true,
            nullptr
        );
        if (parsed) {
            const uint32_t sections = oa::formats::tdf::child_count(document.root);
            for (uint32_t index = 0; index < sections; ++index) {
                const auto* section = oa::formats::tdf::child_at(document.root, index);
                if (section == nullptr || section->name == nullptr)
                    continue;
                const char* value = oa::formats::tdf::find_value(section, "french");
                if (value != nullptr && value[0] != '\0')
                    french[section->name] = value;
            }
        }
        oa::formats::tdf::document_free(&document);
    }
}

std::string shown_for(const std::string& id) {
    const char* wording = language::wording(nullptr, id.c_str());
    const std::string text = wording == nullptr ? id : wording;
    return oa::kingdoms::ui::text::cross_platform_caption(text);
}

bool high_byte(std::string_view text) {
    for (unsigned char byte : text) {
        if (byte >= 0x80)
            return true;
    }
    return false;
}

void walk(const Widget& widget, const auto& visit) {
    visit(widget);
    for (const Widget& child : widget.children)
        walk(child, visit);
}

void note_missing(
    const std::map<std::string, std::string>& french,
    const std::string& id,
    const std::string& shown,
    std::vector<std::string>& missing
) {
    const auto found = french.find(id);
    if (found == french.end() || found->second == id)
        return;
    if (shown == id) {
        std::fprintf(stderr, "missing french id: %s\n", id.c_str());
        missing.push_back(id);
    }
}

/// What a control shows in the state it is in.
std::string caption_of(std::span<const Widget> controls, std::string_view name) {
    for (const Widget& control : controls) {
        if (control.name.text != name || control.state < 0 ||
            static_cast<std::size_t>(control.state) >= control.texts.size())
            continue;
        return control.texts[static_cast<std::size_t>(control.state)].text.text;
    }
    return {};
}

/// The words the installation gives a text id, which must differ from the id.
std::string installed_words(const std::map<std::string, std::string>& french, const char* id) {
    const auto found = french.find(id);
    OA_CHECK(found != french.end() && found->second != id);
    return found == french.end() ? std::string{} : found->second;
}

/// The campaign choice and the book.
void campaign_words(oa::AssetStore& store, const std::map<std::string, std::string>& french) {
    namespace campaign = oa::kingdoms::ui::screens_campaign;
    const auto home = oa::test::make_scratch_directory("kingdoms-french-book");
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    campaign::Adventure story(store, *match);
    campaign::BookOptions options{};
    options.language = "french";
    story.open(home, options);
    OA_CHECK(story.screen == campaign::Screen::choice);
    bool prompt = false;
    for (const Widget& control : story.root.children)
        for (const auto& face : control.texts)
            prompt = prompt || face.text.text == installed_words(french, "Enter Your Name");
    OA_CHECK(prompt);
    OA_CHECK(caption_of(story.book.children, "BookOf") == installed_words(french, "Book of"));
}

/// The connection screen and the forms it opens, with their help lines.
void multiplayer_words(oa::AssetStore& store, const std::map<std::string, std::string>& french) {
    oa::kingdoms::ui::screens_multiplayer::Screens screens(store, {});
    OA_CHECK(caption_of(screens.controls(), "Static") == installed_words(french, "Name"));
    // The Update List button, then each form's own Cancel button.
    screens.hover(219, 389);
    OA_CHECK(caption_of(screens.controls(), "HelpText") == installed_words(french, "Update List"));
    OA_CHECK(screens.open("hostgame"));
    OA_CHECK(caption_of(screens.controls(), "Static1") == installed_words(french, "Player Name"));
    screens.hover(239, 340);
    OA_CHECK(caption_of(screens.controls(), "HelpText") == installed_words(french, "Cancel"));
    // An edit has a help text too, and bare parchment has none.
    screens.hover(300, 286);
    OA_CHECK(caption_of(screens.controls(), "HelpText") == installed_words(french, "Password"));
    screens.hover(200, 110);
    OA_CHECK(caption_of(screens.controls(), "HelpText").empty());
    OA_CHECK(screens.open("entertcpipaddress"));
    OA_CHECK(
        caption_of(screens.controls(), "EnterTCP/IPAddressOrLeaveBlankToSearch") ==
        installed_words(french, "Enter IP Address")
    );
    screens.hover(236, 267);
    OA_CHECK(caption_of(screens.controls(), "HelpText") == installed_words(french, "Cancel"));
}

/// Saving a game, with its help line.
void save_words(oa::AssetStore& store, const std::map<std::string, std::string>& french) {
    namespace saves = oa::kingdoms::ui::screens_loadsave;
    saves::SaveSession session;
    session.folder = oa::test::make_scratch_directory("kingdoms-french-saves");
    session.accept = [](const saves::SaveRequest&) {};
    saves::Chooser chooser(store, session, "SaveGame");
    OA_CHECK(
        caption_of(chooser.panel().children, "Static9") == installed_words(french, "Game Name:")
    );
    OA_CHECK(caption_of(chooser.panel().children, "HelpText").empty());
    // The panel is centred 71 columns and 42 rows from its place in the file.
    constexpr int32_t pointer_moved = 0x200;
    chooser.input({pointer_moved, 0, 156 + 71, 300 + 42, 0});
    OA_CHECK(
        caption_of(chooser.panel().children, "HelpText") ==
        installed_words(french, "Delete selected game")
    );
    chooser.input({pointer_moved, 0, 20 + 71, 200 + 42, 0});
    OA_CHECK(caption_of(chooser.panel().children, "HelpText").empty());
}

/// The defeat screen of a skirmish.
void defeat_words(oa::AssetStore& store, const std::map<std::string, std::string>& french) {
    namespace app = oa::kingdoms::app;
    app::SkirmishFinish position{};
    position.side = "Ara";
    position.enemy_units = 1;
    auto battle = std::make_unique<app::SkirmishMatch>();
    battle->resume(store, position);
    battle->game.finish_clock = 0;
    const app::MatchFinish finish{
        battle->game,
        battle->mission,
        battle->rules,
        battle.get(),
        [](void* context, oa::kingdoms::oa_ref32 seat) -> const oa::kingdoms::KingdomsPlayerInfo& {
            return static_cast<app::SkirmishMatch*>(context)->info[seat - 1];
        },
        app::open_battle_desktop(store, position.side),
        oa::kingdoms::present::surface::Frame(640, 480),
        position.map,
        false
    };
    std::vector<std::string> reports;
    app::MatchEnd end(finish, store, reports, nullptr, {}, [](const char*) { return 0; });
    const Widget shown = end.view();
    OA_CHECK(shown.name.text == "Defeat");
    OA_CHECK(caption_of(shown.children, "Static0") == installed_words(french, "Defeat"));
    OA_CHECK(caption_of(shown.children, "Static3") == installed_words(french, "Kills"));
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the Kingdoms screen language");
    oa::AssetStore store(folder);
    (void)store.discover(oa::kingdoms_discovery_plan());
    std::map<std::string, std::string> french;
    read_french(store, "translate", french);
    OA_CHECK(!french.empty());
    language::bind_word("french");
    language::bind_files(&store);

    campaign_words(store, french);
    multiplayer_words(store, french);
    save_words(store, french);
    defeat_words(store, french);
    oa::kingdoms::ui::screens_skirmish::Preview preview;
    preview.read(store, "Abnar's Terrace", nullptr);
    OA_CHECK(preview.description == installed_words(french, "9 x 7  4 Player  32MB"));

    const std::string machine = shown_for("Play the Machine");
    OA_CHECK(machine == french["Play the Machine"]);
    OA_CHECK(machine != "Play the Machine");
    // A column header keeps the installation's French word, though it is
    // wider than the English one.
    const auto units = french.find("_DIPUnits_");
    OA_CHECK(units != french.end() && units->second != "Units");
    if (units != french.end())
        OA_CHECK(shown_for("_DIPUnits_") == units->second);

    const std::string exit_file = french["Exit to Windows"];
    const std::string exit_shown = oa::kingdoms::ui::text::cross_platform_caption(exit_file);
    if (exit_shown.find("Windows") != std::string::npos) {
        std::fprintf(stderr, "exit bytes:");
        for (unsigned char byte : exit_file)
            std::fprintf(stderr, " %02x", byte);
        std::fprintf(stderr, "\n");
    }
    OA_CHECK(exit_shown.find("Windows") == std::string::npos);

    const std::string question = shown_for("SURRENDER_BATTLE_TO_WINDOWS");
    OA_CHECK(
        question ==
        oa::kingdoms::ui::text::cross_platform_caption(french["SURRENDER_BATTLE_TO_WINDOWS"])
    );
    OA_CHECK(question.find("Windows") == std::string::npos);

    bool accent = false;
    for (const auto& [id, value] : french) {
        if (!high_byte(value))
            continue;
        const std::string shown = shown_for(id);
        const bool utf8_egrave = shown.find("\xc3\xa8") != std::string::npos &&
                                 value.find("\xc3\xa8") == std::string::npos;
        if (utf8_egrave)
            continue;
        if (high_byte(shown)) {
            accent = true;
            break;
        }
    }
    OA_CHECK(accent);

    std::vector<std::string> missing;

    struct Widest {
        int32_t measured{0};
        int32_t width{0};
        std::string font{};
        std::string text{};
    } widest{};

    oa::kingdoms::app::PictureCache faces;
    oa::kingdoms::present::surface::Frame canvas(4, 4);
    std::map<std::string, int32_t> font_slots;
    const auto slot_for = [&](const std::string& name) -> int32_t {
        const auto found = font_slots.find(name);
        if (found != font_slots.end())
            return found->second;
        const int32_t slot = faces.load_face(store, canvas, name.c_str());
        font_slots.emplace(name, slot);
        if (slot < 0)
            std::fprintf(stderr, "font did not load: %s\n", name.c_str());
        return slot;
    };
    const auto run_width = [&](int32_t slot, const char* text) -> int32_t {
        int32_t width = 0;
        int32_t height = 0;
        oa::kingdoms::ui::text::fonts::gui_measure_font_text(
            faces.font_handler(), faces.font_store(), width, height, slot, text
        );
        return width;
    };
    const auto measure_caption =
        [&](const Widget& widget, const std::string& original, int32_t alignment) {
            if (widget.width <= 0 || original.empty() || widget.font.name.text.empty())
                return;
            const std::string shown = shown_for(original);
            // A caption already replaced with the exit question is measured as drawn.
            if (french.find(original) == french.end() && shown == original && original != question)
                return;
            const int32_t slot = slot_for(widget.font.name.text);
            if (slot < 0)
                return;
            constexpr int32_t wrap = 0x10;
            int32_t measured = 0;
            if ((alignment & wrap) != 0) {
                std::vector<char> bytes(shown.begin(), shown.end());
                bytes.push_back('\0');
                const int32_t lines = oa::kingdoms::ui::text::fonts::text_wrap_font_line(
                    faces.font_handler(), faces.font_store(), widget.width, bytes.data(), slot
                );
                if (lines <= 0) {
                    std::fprintf(
                        stderr,
                        "french caption does not wrap into its field: %d in %s: %s\n",
                        widget.width,
                        widget.font.name.text.c_str(),
                        shown.c_str()
                    );
                    OA_CHECK(lines > 0);
                    return;
                }
                const char* cursor = bytes.data();
                while (*cursor != '\0') {
                    const char* break_at = std::strchr(cursor, '\n');
                    const std::string line =
                        break_at == nullptr ? std::string(cursor) : std::string(cursor, break_at);
                    measured = std::max(measured, run_width(slot, line.c_str()));
                    if (break_at == nullptr)
                        break;
                    cursor = break_at + 1;
                }
            } else {
                measured = run_width(slot, shown.c_str());
            }
            // The installation's French units column header is 47 pixels in a
            // 44-pixel box, and the game shows it as shipped. Every other
            // French caption must fit.
            const auto shipped = french.find(original);
            const bool as_shipped = shipped != french.end() && shipped->second == shown &&
                                    (original == "_DIPUnits_" || original == "_MPUnits_");
            if (measured > widget.width) {
                std::printf(
                    "French caption wider than its field%s: %d > %d in %s: %s\n",
                    as_shipped ? " as shipped" : "",
                    measured,
                    widget.width,
                    widget.font.name.text.c_str(),
                    shown.c_str()
                );
            }
            OA_CHECK(as_shipped || measured <= widget.width);
            if (measured > widest.measured) {
                widest.measured = measured;
                widest.width = widget.width;
                widest.font = widget.font.name.text;
                widest.text = shown;
            }
        };
    bool drove_menu = false;
    for (const char* stem : kScreens) {
        const auto bytes = store.read_if_present(std::string("guis/") + stem + ".gui");
        if (!bytes)
            continue;
        const auto parsed =
            oa::formats::gui::parse(std::string(bytes->bytes.begin(), bytes->bytes.end()));
        if (!parsed.ok() || parsed.value->roots.empty())
            continue;
        Widget root = parsed.value->roots.front();
        if (std::strcmp(stem, "singleplayerexitmenu") == 0) {
            for (Widget& child : root.children) {
                if (child.name.text == "Message" && !child.texts.empty()) {
                    auto& caption = child.texts[static_cast<std::size_t>(child.state)];
                    caption.text.text = question;
                    caption.text.length = static_cast<int32_t>(question.size());
                }
            }
        }
        try {
            oa::kingdoms::app::MenuInput menu(root, &store);
            if (std::strcmp(stem, "mainmenu1") == 0) {
                menu.handle({oa::kingdoms::app::MenuEvent::Kind::move, 121, 298});
                OA_CHECK(menu.help_text() == machine);
                menu.handle({oa::kingdoms::app::MenuEvent::Kind::move, 87, 432});
                OA_CHECK(menu.help_text() == exit_shown);
                drove_menu = true;
            }
            const int32_t right = root.width > 0 ? root.width : 640;
            const int32_t bottom = root.height > 0 ? root.height : 480;
            for (int32_t y = 8; y < bottom && y < 960; y += 40) {
                for (int32_t x = 8; x < right && x < 1280; x += 40) {
                    menu.handle({oa::kingdoms::app::MenuEvent::Kind::move, x, y});
                    note_missing(french, menu.help_text(), menu.help_text(), missing);
                }
            }
        } catch (const std::exception& error) {
            std::fprintf(stderr, "%s: %s\n", stem, error.what());
        }
        walk(root, [&](const Widget& widget) {
            if (!widget.help.text.text.empty()) {
                const std::string shown = shown_for(widget.help.text.text);
                note_missing(french, widget.help.text.text, shown, missing);
            }
            for (const auto& caption : widget.texts) {
                if (caption.text.text.empty())
                    continue;
                const std::string shown = shown_for(caption.text.text);
                note_missing(french, caption.text.text, shown, missing);
                measure_caption(widget, caption.text.text, caption.alignment);
            }
        });
    }
    OA_CHECK(drove_menu);
    OA_CHECK(missing.empty());
    OA_CHECK(widest.measured > 0);
    std::printf(
        "Widest French caption: %d of %d in %s: %s\n",
        widest.measured,
        widest.width,
        widest.font.c_str(),
        widest.text.c_str()
    );

    oa::kingdoms::platform::Options options;
    options.set_text("InterfaceOptions", "Language", "french");
    bool options_french = false;
    try {
        oa::kingdoms::ui::screens_options::Screen screen(store, options);
        const Widget drawing = screen.drawing();
        walk(drawing, [&](const Widget& widget) {
            for (const auto& caption : widget.texts) {
                if (caption.text.text.empty() || caption.text.text == "Options")
                    continue;
                for (const auto& [id, value] : french) {
                    if (caption.text.text == value && value != id) {
                        options_french = true;
                        return;
                    }
                }
            }
        });
    } catch (const std::exception& error) {
        std::fprintf(stderr, "options: %s\n", error.what());
    }
    OA_CHECK(options_french);

    const auto briefing_body = store.read_if_present("missions/takmission01_mt.txt");
    OA_CHECK(briefing_body.has_value());
    OA_CHECK(store.file_size("missions/takmission01_mt_french.txt") == 0);
    bool localized_briefing = false;
    for (const auto& entry : store.find("missions\\*.txt")) {
        if (entry.name.find("_french") != std::string::npos ||
            entry.name.find("_French") != std::string::npos)
            localized_briefing = true;
    }
    OA_CHECK(!localized_briefing);
    std::string orders(briefing_body->bytes.begin(), briefing_body->bytes.end());
    std::erase(orders, '\r');
    const auto line_end = orders.find('\n');
    const std::string briefing_line =
        orders.substr(0, line_end == std::string::npos ? orders.size() : line_end);
    OA_CHECK(briefing_line.size() > 12);
    OA_CHECK(
        std::strcmp(language::wording(nullptr, briefing_line.c_str()), briefing_line.c_str()) == 0
    );
    bool drew_briefing = false;
    const auto briefing_file = store.read_if_present("guis/briefing.gui");
    OA_CHECK(briefing_file.has_value());
    if (briefing_file) {
        const auto parsed = oa::formats::gui::parse(
            std::string(briefing_file->bytes.begin(), briefing_file->bytes.end())
        );
        OA_CHECK(parsed.ok());
        if (parsed.ok() && !parsed.value->roots.empty()) {
            Widget root = parsed.value->roots.front();
            oa::kingdoms::ui::screens_campaign::BriefingDialog dialog{};
            OA_CHECK(
                oa::kingdoms::ui::screens_campaign::briefing_line(
                    dialog, root, briefing_line, false
                )
            );
            walk(root, [&](const Widget& widget) {
                for (const auto& caption : widget.texts) {
                    if (caption.text.text == briefing_line)
                        drew_briefing = true;
                }
            });
        }
    }
    OA_CHECK(drew_briefing);
    std::printf(
        "Briefing bodies have no language file. The screen draws the base text: %s\n",
        briefing_line.c_str()
    );

    const auto field =
        [](auto&& self, const oa::formats::tdf::Block* block, const char* key) -> const char* {
        if (block == nullptr)
            return nullptr;
        if (const char* value = oa::formats::tdf::find_value(block, key))
            return value;
        const uint32_t count = oa::formats::tdf::child_count(block);
        for (uint32_t index = 0; index < count; ++index) {
            if (const char* value = self(self, oa::formats::tdf::child_at(block, index), key))
                return value;
        }
        return nullptr;
    };
    bool unit_french = false;
    for (const auto& entry : store.find("units\\*.fbi")) {
        if (entry.directory)
            continue;
        const auto data = store.read_if_present(std::string("units\\") + entry.name);
        if (!data)
            continue;
        oa::formats::tdf::Document document;
        oa::formats::tdf::document_init(&document);
        const bool parsed = oa::formats::tdf::parse_text(
            &document,
            reinterpret_cast<const char*>(data->bytes.data()),
            static_cast<uint32_t>(data->bytes.size()),
            true,
            nullptr
        );
        if (parsed && document.root != nullptr) {
            for (const char* key : {"name", "description"}) {
                const char* id = field(field, document.root, key);
                if (id == nullptr || french.find(id) == french.end() || french[id] == id)
                    continue;
                OA_CHECK(
                    shown_for(id) == oa::kingdoms::ui::text::cross_platform_caption(french[id])
                );
                unit_french = true;
            }
        }
        oa::formats::tdf::document_free(&document);
        if (unit_french)
            break;
    }
    OA_CHECK(unit_french);

    // A battle posts its death notice from the labels it loads with the
    // interface word the run stores, which is the word resolve_run gives.
    const std::string battle_word = language::resolve_run("french", nullptr, nullptr);
    OA_CHECK(battle_word == "french");
    oa::kingdoms::app::InterfaceLabels battle_labels{};
    battle_labels.load(store, battle_word.c_str());

    oa::kingdoms::KingdomsPlayer player{};
    std::memcpy(player.name, "Ada", 4);
    player.index = 1;
    uint32_t random_state = 1;

    struct Posting {
        oa::kingdoms::app::InterfaceLabels* labels{};
        std::string line{};
    } posted_to{&battle_labels, {}};

    oa::kingdoms::ui::hud::DeathTextHooks death{};
    death.context = &posted_to;
    death.lookup = [](void* context, const char* key) {
        return oa::kingdoms::data::languages::translate(
            static_cast<Posting*>(context)->labels, key
        );
    };
    death.post = [](void* context, const char* line, uint8_t, uint16_t, uint8_t) {
        static_cast<Posting*>(context)->line = line;
    };
    oa::kingdoms::ui::hud::ui_hud_post_death_text(player, random_state, death);
    const std::string posted = posted_to.line;
    bool death_french = false;
    for (int index = 1; index <= 4; ++index) {
        const std::string key = "DEATH" + std::to_string(index);
        const auto found = french.find(key);
        if (found == french.end())
            continue;
        std::string pattern = found->second;
        const auto name = pattern.find("%s");
        if (name != std::string::npos)
            pattern.replace(name, 2, "Ada");
        const std::string shown = oa::kingdoms::ui::text::cross_platform_caption(pattern);
        if (posted == shown)
            death_french = true;
    }
    OA_CHECK(death_french);
    OA_CHECK(posted.find("DEATH") == std::string::npos);
    std::printf("French death notice: %s\n", posted.c_str());

    language::bind_files(nullptr);

    const auto scratch = oa::test::make_scratch_directory("kingdoms-language-switch");
    const auto preferences = scratch / "open-annihilation.preferences";
    prefs::save(preferences, prefs::Values{{"open-annihilation.language", "zh-Hans"}});
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    launch.headless = true;
    launch.mute = true;
    launch.skip_intro = true;
    launch.preferences_file = preferences;
    OA_CHECK(oa::kingdoms::app::run(launch, quiet) == 0);
    const auto kept = prefs::load(preferences);
    const auto stored = kept.find("open-annihilation.language");
    OA_CHECK(stored != kept.end() && stored->second == "zh-Hans");
    OA_CHECK(std::strcmp(language::resolve_run(nullptr, "zh-Hans", "french"), "french") == 0);
    const oa::data::languages::Language* chinese = oa::data::languages::find_by_tag("zh-Hans");
    OA_CHECK(chinese != nullptr && std::string(chinese->tag) == "zh-Hans");
    oa::data::languages::LanguageEntry installed;
    installed.tag = "zh-Hans";
    installed.endonym = "\347\256\200\344\275\223\344\270\255\346\226\207";
    installed.english_name = "Chinese (Simplified)";
    installed.word = "Chinese";
    installed.needs = oa::data::languages::TextNeeds::modern_fonts;
    oa::data::languages::set_pack_languages(
        std::array<oa::data::languages::LanguageEntry, 1>{installed}, {}
    );
    OA_CHECK(
        std::string(
            oa::data::languages::chosen_language("zh-Hans", oa::data::languages::english()).tag
        ) == "zh-Hans"
    );
    OA_CHECK(language::destination_keeps("zh-Hans", true));
    oa::data::languages::set_pack_languages({}, {});
    OA_CHECK(std::strcmp(language::resolve_run(nullptr, "de", "english"), "german") == 0);
    OA_CHECK(
        std::string(
            oa::data::languages::chosen_language("de", oa::data::languages::english()).tag
        ) == "de"
    );

    const auto home = oa::test::make_scratch_directory("kingdoms-language-french-run");
    oa::kingdoms::app::Launch french_run;
    french_run.folder = folder;
    french_run.profiles = home;
    french_run.preferences_file = home / "options";
    french_run.headless = true;
    french_run.mute = true;
    french_run.skip_intro = true;
    french_run.campaign_walk = true;
    french_run.campaign_open_only = true;
    french_run.frame_limit = 1;
    french_run.interface_language = "french";
    std::ostringstream captured;
    std::ostringstream errors;
    auto* previous_out = std::cout.rdbuf(captured.rdbuf());
    auto* previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int french_status = oa::kingdoms::app::run(french_run, quiet);
    std::cout.rdbuf(previous_out);
    std::cerr.rdbuf(previous_err);
    if (french_status != 0)
        std::fprintf(stderr, "%s\n", errors.str().c_str());
    OA_CHECK(french_status == 0);
    const std::string french_report = captured.str();
    const auto chapter_text = french.find("takmission01_mt");
    OA_CHECK(chapter_text != french.end());
    const std::string chapter = chapter_text == french.end() ? std::string{} : chapter_text->second;
    OA_CHECK(chapter != "takmission01_mt");
    OA_CHECK(french_report.find(chapter) != std::string::npos);
    OA_CHECK(french_report.find(briefing_line) != std::string::npos);
    std::printf("French run showed: %s\n", chapter.c_str());

    return oa::test::check_exit_status();
}
