// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the help lines of the installed screens say. The pictures are the original game's own
// after the same steps.
#include "lan.hpp"
#include "menu_controls.hpp"
#include "network_box.hpp"
#include "own_names_play.hpp"
#include "runtime_calls.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

using namespace oa::kingdoms::app;
using oa::formats::gui::Widget;
using Kind = MenuEvent::Kind;

constexpr int32_t screen_width = 640, screen_height = 480;

/// Any installed screen as a box over a battle, with nothing behind its buttons.
class AnyBox final : public NetworkBox {
  public:

    AnyBox(const oa::AssetStore& store, const char* file) : NetworkBox("Box", {}) {
        problem =
            load(store, file, screen_width, screen_height, sizeof(oa::kingdoms::KingdomsWindow));
    }

    /// The words of the help line, as the battle's log has them.
    [[nodiscard]] std::string help() const {
        const auto line = describe();
        const auto from = line.find(mark);
        return from == std::string::npos
                   ? std::string{}
                   : line.substr(from + mark.size(), line.size() - from - mark.size() - 1);
    }

    std::string problem;
    int runs{};

  protected:

    void run_button(oa::kingdoms::oa_ref32) override { ++runs; }

    void check_players() override {}

  private:

    static constexpr std::string_view mark = " help \"";
};

/// Whether words name a key, as the help text of a whole screen does.
bool names_a_key(std::string_view words) {
    return words.find('#') != std::string_view::npos;
}

/// The middle of every control of a screen that has help of its own.
void helped(const Widget& root, std::vector<std::array<int32_t, 2>>& found) {
    for (const auto& child : root.children) {
        if (!child.help.text.text.empty())
            found.push_back({child.x + child.width / 2, child.y + child.height / 2});
        helped(child, found);
    }
}

/// Every installed screen, by each of the ways a help line finds its words: over the whole of the
/// screen the line never says the names of the keys that the screen keeps as its own help.
void no_screen_names_its_keys() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("the help lines"));
    (void)store.discover(oa::kingdoms_discovery_plan());
    oa::kingdoms::ui::language::bind_files(&store);
    int screens = 0, with_keys = 0, menus = 0, boxes = 0;
    size_t shown_by_boxes = 0;
    for (const std::string& name : store.list_effective("guis", ".gui")) {
        const auto data = store.read(name);
        const auto parsed = oa::formats::gui::parse(
            {reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size()}
        );
        if (!parsed.ok() || parsed.value->roots.empty())
            continue;
        const auto& root = parsed.value->roots.front();
        ++screens;
        with_keys += names_a_key(root.help.text.text) ? 1 : 0;
        std::vector<std::array<int32_t, 2>> places;
        helped(root, places);
        constexpr int32_t step = 16;
        for (int32_t y = 1; y < screen_height; y += step)
            for (int32_t x = 1; x < screen_width; x += step)
                places.push_back({x, y});

        MenuInput menu(root);
        ++menus;
        const auto stem = std::filesystem::path(name).stem().string();
        AnyBox box(store, stem.c_str());
        boxes += box.problem.empty() ? 1 : 0;
        const int32_t across = box.root().x - root.x, down = box.root().y - root.y;
        std::set<std::string> by_menu, by_controls, by_box;
        for (const auto& [x, y] : places) {
            (void)menu.handle({Kind::move, x, y});
            by_menu.insert(menu.help_text());
            by_controls.insert(
                std::string(oa::kingdoms::ui::gui::panel::help_at(root.children, x, y))
            );
            if (box.problem.empty()) {
                (void)box.take({Kind::move, x + across, y + down});
                by_box.insert(box.help());
            }
        }
        shown_by_boxes += by_box.size();
        for (const auto* words : {&by_menu, &by_controls, &by_box})
            for (const auto& line : *words) {
                if (names_a_key(line))
                    std::cerr << name << " says " << line << '\n';
                OA_CHECK(!names_a_key(line));
            }
    }
    std::cout << screens << " screens, " << with_keys << " with keys, " << boxes << " as boxes, "
              << shown_by_boxes << " different lines\n";
    OA_CHECK(screens == 111 && menus == screens && with_keys > 20);
    // Every screen opens as a box, and the boxes do say something beside nothing.
    OA_CHECK(boxes == screens && shown_by_boxes > static_cast<size_t>(boxes) * 2);
    oa::kingdoms::ui::language::bind_files(nullptr);
}

/// Checks a part of a picture against the digest of the original's.
void looks(
    std::string_view what,
    const oa::kingdoms::present::surface::Frame& frame,
    const std::array<int32_t, 4>& part,
    uint64_t expected
) {
    const auto digest = part_digest(frame, part);
    if (digest != expected)
        std::cerr << what << " differs: " << std::hex << digest << std::dec << '\n';
    OA_CHECK(digest == expected);
}

/// Diplomacy says what is under the pointer and nothing off its controls, and takes Enter for Ok.
void diplomacy_has_a_help_line() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("the help lines"));
    (void)store.discover(oa::kingdoms_discovery_plan());
    oa::kingdoms::ui::language::bind_files(&store);
    constexpr std::array<int32_t, 4> line{140, 354, 372, 384};
    constexpr uint64_t empty = 0xe54111012366f434, ok = 0x245e4070514db0d8,
                       cancel = 0x0ced62736ff28e77;
    AnyBox box(store, "diplomacy");
    OA_CHECK(box.problem.empty());
    PictureCache cache;
    const auto after = [&](std::string_view what, int32_t x, int32_t y, uint64_t expected) {
        OA_CHECK(box.take({Kind::move, x, y}).empty());
        oa::kingdoms::present::surface::Frame frame(screen_width, screen_height);
        OA_CHECK(box.draw(store, frame, cache, [] {}).empty());
        looks(what, frame, line, expected);
    };
    after("The ground of Diplomacy", 320, 250, empty);
    after("Ok of Diplomacy", 437, 350, ok);
    after("The ground of Diplomacy after Ok", 320, 250, empty);
    after("Cancel of Diplomacy", 76, 350, cancel);
    after("Beside Diplomacy", 2, 2, empty);
    OA_CHECK(box.take({Kind::key, 0, 0, menu_keys::enter}) == "Ok" && box.runs == 1);
    MenuEvent held{Kind::key, 0, 0, menu_keys::enter};
    held.repeat = true;
    OA_CHECK(box.take(held).empty() && box.runs == 1);
    OA_CHECK(box.take({Kind::key, 0, 0, menu_keys::escape}) == "Cancel" && box.runs == 2);
    oa::kingdoms::ui::language::bind_files(nullptr);
}

/// One step through the menus and what a help line looks like after it.
struct Step {
    enum class What : uint8_t { move, press, escape };
    What what{};
    int32_t x{}, y{};
    std::array<int32_t, 4> part{};
    uint64_t line{}; ///< the digest in the original's picture, zero for a step not looked at
};

/// The menus with the steps of a play and their pictures.
struct Menus : OwnNamesPlay {
    std::ostringstream log{};

    explicit Menus(bool room = false) : OwnNamesPlay("oa-help-lines", room) {}

    void play(std::string_view where, std::span<const Step> steps) {
        int number = 0;
        for (const auto& [what, x, y, part, line] : steps) {
            ++number;
            if (what == Step::What::escape)
                key(menu_keys::escape);
            else
                send({Kind::move, x, y});
            if (what == Step::What::press) {
                send({Kind::press, x, y});
                send({Kind::release, x, y});
            }
            if (line != 0)
                looks(
                    std::string(where) + ", step " + std::to_string(number),
                    *run.composed,
                    part,
                    line
                );
        }
    }
};

using enum Step::What;

/// The help line of a full screen, of the wide boxes and of the box to host a game.
constexpr std::array<int32_t, 4> foot{172, 434, 468, 480}, wide{208, 378, 432, 410},
    choice{205, 382, 435, 412}, hosting{238, 364, 312, 382};

/// Off a box's controls the line is empty. A box that goes shows the help of what is under a
/// pointer beside it.
void boxes_over_the_skirmish_room() {
    constexpr uint64_t empty = 0x21ae51f562d6dcf9, ok = 0x229ce4a22f69dc9f,
                       cancel = 0xe198dbf20ea875c3;
    constexpr std::array steps{
        Step{press, 114, 286},
        Step{press, 500, 434},
        Step{move, 501, 374, wide, ok},
        Step{move, 2, 2, wide, empty},
        Step{move, 140, 374, wide, cancel},
        Step{move, 320, 420, wide, empty},
        Step{escape},
        Step{press, 500, 434},
        Step{move, 75, 435, wide, empty},
        Step{escape, 0, 0, foot, 0x6f69e06f5862aeeb},
        Step{move, 300, 400, foot, 0x107fda33822f8d21},
        Step{press, 500, 434},
        Step{move, 501, 374, wide, ok},
        Step{escape, 0, 0, foot, 0x17c087c117b60e18},
    };
    Menus menus;
    menus.play("Options over the room", steps);
}

void boxes_over_the_list_of_games() {
    constexpr uint64_t ok = 0xacb44ad3dbbd909b, previous = 0x1307ac66612d3475,
                       empty = 0xe04d1d9d9811d07b;
    constexpr std::array steps{
        Step{press, 499, 257},
        Step{press, 495, 434},
        Step{move, 400, 340, hosting, ok},
        Step{move, 75, 432},
        Step{escape, 0, 0, foot, previous},
        Step{move, 310, 150, foot, empty},
        Step{press, 141, 434},
        Step{move, 75, 432},
        Step{escape, 0, 0, foot, previous},
    };
    Menus menus;
    menus.play("The list of games", steps);
}

/// The scroll bars and arrows of the lists of names and campaigns have no help, and their empty
/// parts have. The question whether to delete a name leaves the line as the other boxes do.
void the_choice_of_a_campaign() {
    constexpr uint64_t empty = 0x3da7988dc229e712, ok = 0x9a68c27635f9df2e,
                       names = 0xd062d8ba094612cd, campaigns = 0x3da81288105bb6ea,
                       erase = 0xc449bd915ecdf854;
    Menus menus;
    constexpr std::array first{
        Step{press, 316, 298},
        Step{move, 501, 374, choice, ok},
        Step{move, 2, 2, choice, empty},
        Step{move, 501, 374, choice, ok},
        Step{move, 320, 390, choice, empty},
    };
    menus.play("The first choice", first);
    menus.key('a');
    constexpr std::array book{Step{press, 501, 374}, Step{move, 142, 434}};
    menus.play("The book", book);
    OA_CHECK(!menus.run.menu->help_text().empty());
    menus.send({Kind::move, 2, 2});
    OA_CHECK(menus.run.menu->help_text().empty());
    constexpr std::array second{
        Step{press, 142, 434},
        Step{move, 202, 286, choice, names},
        Step{move, 291, 300, choice, empty},
        Step{move, 202, 286, choice, names},
        Step{move, 291, 238, choice, empty},
        Step{move, 291, 348, choice, empty},
        Step{move, 399, 286, choice, campaigns},
        Step{move, 494, 280, choice, empty},
        Step{move, 494, 311, choice, empty},
        Step{press, 320, 338},
        Step{escape, 0, 0, choice, erase},
        Step{press, 320, 338},
        Step{move, 2, 2},
        Step{escape, 0, 0, choice, empty},
        Step{press, 320, 338},
        Step{move, 318, 225},
        Step{escape, 0, 0, choice, empty},
        Step{move, 320, 338, choice, erase},
        Step{press, 320, 338},
        Step{press, 141, 308, choice, empty},
    };
    menus.play("The next choice", second);
}

/// A room just joined says nothing under a pointer that rests, also after a rule has changed. A
/// pointer that has moved onto a button keeps its help through the next change.
void a_room_just_joined_says_nothing() {
    Menus menus(true);
    auto& run = menus.run;
    menus.click(518, 300);
    run.room_maps = oa::kingdoms::ui::screens_skirmish::map_names(*run.store, false, nullptr);
    run.lan = std::make_unique<LanRoom>(false, menus.log, quiet);
    LoadProbe::arm(*run.lan, 2, 1);
    for (uint8_t seat = 0; seat < 2; ++seat) {
        auto& info = LoadProbe::info(*run.lan, seat);
        info.host = seat != 0;
        info.side = info.colour = seat;
        oa::base::text::copy_terminated(info.map_name, "Abnar's Terrace");
    }
    menus.send({Kind::move, 500, 434});
    for (int change = 0; change < 3; ++change) {
        OA_CHECK(runtime_calls::open_room(run));
        OA_CHECK(run.oa_screens->screen_id() == "battlemenumulti");
        OA_CHECK(run.menu->help_text().empty());
    }
    menus.send({Kind::move, 501, 434});
    OA_CHECK(run.menu->help_text() == "Options");
    OA_CHECK(runtime_calls::open_room(run) && run.menu->help_text() == "Options");
}

} // namespace

int main() {
    no_screen_names_its_keys();
    diplomacy_has_a_help_line();
    boxes_over_the_skirmish_room();
    boxes_over_the_list_of_games();
    the_choice_of_a_campaign();
    a_room_just_joined_says_nothing();
    return oa::test::check_exit_status();
}
