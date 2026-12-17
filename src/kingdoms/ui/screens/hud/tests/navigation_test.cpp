// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The playback menu, and the battle destinations for x_ingame.
// Destinations are the from/to pairs in
// kingdoms/flow/specs/navigation.json. The button mark is the
// layers of oa_f2menu_replay in kingdoms/flow/design/design.json.
// Triggers and evidence stay in those files. Panel places come from the
// installed gui files when --data is passed.
#include "oa/kingdoms/ui/screens_hud.hpp"
#include "oa/kingdoms/ui/screens_ingame_menus.hpp"

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/json.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace {
namespace hud = oa::kingdoms::ui::screens_hud;
namespace menus = oa::kingdoms::ui::screens_ingame_menus;
using oa::formats::gui::Widget;
using oa::formats::json::Json;

// kingdoms/flow/specs/navigation.json, transitions from x_ingame.
constexpr std::string_view kDestinations = R"([
  {"from":"x_ingame","to":"f2menusingleplayer"},
  {"from":"x_ingame","to":"f2menuskirmish"},
  {"from":"x_ingame","to":"f2menumultiplayer"},
  {"from":"x_ingame","to":"defeat"},
  {"from":"x_ingame","to":"victoryara"}
])";

// kingdoms/flow/design/design.json, oa_f2menu_replay layers and art.
constexpr std::string_view kPlayback = R"({
  "art":"f2menumultiplayer",
  "name":"oa_f2menu_replay",
  "exit":"Stop watching",
  "marks":[
    {"x":404,"y":214,"w":24,"h":24,"rgb":[20,16,10],"filled":true},
    {"x":404,"y":214,"w":24,"h":24,"rgb":[214,172,66],"filled":false},
    {"x":406,"y":216,"w":20,"h":20,"rgb":[150,112,40],"filled":false}
  ]
})";

const Json* member(const Json& object, std::string_view name) {
    const Json* value = object.find(name);
    OA_CHECK(value != nullptr);
    return value;
}

std::string text_of(const Json& object, std::string_view name) {
    const Json* value = member(object, name);
    if (value == nullptr || value->string() == nullptr) {
        OA_CHECK(value != nullptr && value->string() != nullptr);
        return {};
    }
    return *value->string();
}

int whole(const Json& object, std::string_view name) {
    const Json* value = member(object, name);
    if (value == nullptr || !value->integer()) {
        OA_CHECK(value != nullptr && value->integer().has_value());
        return 0;
    }
    return static_cast<int>(*value->integer());
}

Json parse(std::string_view text) {
    oa::formats::json::JsonError error;
    auto parsed = oa::formats::json::parse_json(text, error);
    OA_CHECK(parsed.has_value());
    if (!parsed)
        return {};
    return std::move(*parsed);
}

void check_destinations() {
    const Json spec = parse(kDestinations);
    OA_CHECK(spec.elements().size() == 5);
    if (spec.elements().size() != 5)
        return;
    const char* pause[] = {
        menus::resource(menus::SaveMode::campaign, menus::Destination::pause),
        menus::resource(menus::SaveMode::skirmish, menus::Destination::pause),
        menus::resource(menus::SaveMode::multiplayer, menus::Destination::pause),
    };
    for (int index = 0; index < 3; ++index) {
        const Json& edge = spec.elements()[static_cast<size_t>(index)];
        OA_CHECK(text_of(edge, "from") == "x_ingame");
        OA_CHECK(text_of(edge, "to") == pause[index]);
    }
    OA_CHECK(text_of(spec.elements()[3], "to") == "defeat");
    OA_CHECK(text_of(spec.elements()[4], "to") == "victoryara");
    OA_CHECK(menus::resource(menus::SaveMode::campaign, menus::Destination::pause) != nullptr);
}

struct Place {
    std::string name;
    int x{};
    int y{};
    int width{};
    int height{};
};

void collect(const Widget& widget, std::vector<Place>& places) {
    if (!widget.name.text.empty())
        places.push_back({widget.name.text, widget.x, widget.y, widget.width, widget.height});
    for (const auto& child : widget.children)
        collect(child, places);
}

const Place* find_place(const std::vector<Place>& places, std::string_view name) {
    for (const auto& place : places)
        if (place.name == name)
            return &place;
    return nullptr;
}

Widget* find_widget(Widget& widget, std::string_view name) {
    if (widget.name.text == name)
        return &widget;
    for (auto& child : widget.children)
        if (auto* found = find_widget(child, name))
            return found;
    return nullptr;
}

Widget button(const char* name) {
    Widget widget;
    widget.kind = oa::formats::gui::Kind::button;
    widget.name.text = name;
    widget.name.length = static_cast<int32_t>(widget.name.text.size());
    widget.enabled = 1;
    widget.hittable = 1;
    widget.texts.resize(1);
    widget.texts[0].text.text = name;
    widget.texts[0].text.length = widget.name.length;
    return widget;
}

void check_marks(const Json& spec) {
    const auto* marks = member(spec, "marks");
    OA_CHECK(marks != nullptr && marks->elements().size() == hud::replay_marks().size());
    if (marks == nullptr)
        return;
    const auto drawn = hud::replay_marks();
    OA_CHECK(marks->elements().size() == drawn.size());
    if (marks->elements().size() != drawn.size())
        return;
    for (size_t index = 0; index < drawn.size(); ++index) {
        const Json& mark = marks->elements()[index];
        const auto& got = drawn[index];
        OA_CHECK(got.x == whole(mark, "x"));
        OA_CHECK(got.y == whole(mark, "y"));
        OA_CHECK(got.width == whole(mark, "w"));
        OA_CHECK(got.height == whole(mark, "h"));
        const auto* rgb = member(mark, "rgb");
        OA_CHECK(rgb != nullptr && rgb->elements().size() == 3);
        if (rgb == nullptr || rgb->elements().size() != 3)
            continue;
        OA_CHECK(rgb->elements()[0].integer() == static_cast<int64_t>(got.red));
        OA_CHECK(rgb->elements()[1].integer() == static_cast<int64_t>(got.green));
        OA_CHECK(rgb->elements()[2].integer() == static_cast<int64_t>(got.blue));
        const auto* filled = member(mark, "filled");
        OA_CHECK(filled != nullptr && filled->boolean() == got.filled);
    }
}

void check_prepared(Widget& panel, const Json& spec) {
    const std::vector<Place> before = [&] {
        std::vector<Place> places;
        collect(panel, places);
        return places;
    }();
    OA_CHECK(hud::prepare_replay(panel));
    std::vector<Place> after;
    collect(panel, after);
    for (const auto& place : before) {
        const Place* kept = find_place(after, place.name);
        OA_CHECK(kept != nullptr);
        if (kept == nullptr)
            continue;
        OA_CHECK(kept->x == place.x);
        OA_CHECK(kept->y == place.y);
        OA_CHECK(kept->width == place.width);
        OA_CHECK(kept->height == place.height);
    }
    const Widget* exit = find_widget(panel, "Exit");
    OA_CHECK(exit != nullptr && !exit->texts.empty());
    if (exit != nullptr) {
        OA_CHECK(exit->help.text.text == text_of(spec, "exit"));
        OA_CHECK(exit->help.text.length == static_cast<int32_t>(exit->help.text.text.size()));
        for (const auto& caption : exit->texts) {
            OA_CHECK(caption.text.text == text_of(spec, "exit"));
            OA_CHECK(caption.text.length == static_cast<int32_t>(caption.text.text.size()));
        }
    }
    for (const char* name : {"Diplomacy", "Control"}) {
        const Widget* blocked = find_widget(panel, name);
        OA_CHECK(
            blocked != nullptr && blocked->enabled == 0 && blocked->hittable == 0 &&
            blocked->state == 0
        );
    }
    const Widget* settings = find_widget(panel, "OAButton");
    const auto* marks = member(spec, "marks");
    OA_CHECK(settings != nullptr && marks != nullptr && !marks->elements().empty());
    if (settings == nullptr || marks == nullptr || marks->elements().empty())
        return;
    const Json& spot = marks->elements().front();
    OA_CHECK(settings->x == whole(spot, "x"));
    OA_CHECK(settings->y == whole(spot, "y"));
    OA_CHECK(settings->width == whole(spot, "w"));
    OA_CHECK(settings->height == whole(spot, "h"));
    OA_CHECK(settings->enabled == 1 && settings->hittable == 1 && settings->state == 2);
    for (const auto& caption : settings->texts)
        OA_CHECK(caption.text.length == static_cast<int32_t>(caption.text.text.size()));
}

void check_playback() {
    const Json spec = parse(kPlayback);
    OA_CHECK(std::string_view(hud::playback_art()) == text_of(spec, "art"));
    OA_CHECK(std::string_view(hud::playback_name()) == text_of(spec, "name"));
    check_marks(spec);
    Widget panel;
    panel.name.text = "F2Menu";
    panel.name.length = static_cast<int32_t>(panel.name.text.size());
    panel.children.push_back(button("Exit"));
    panel.children.push_back(button("Diplomacy"));
    panel.children.push_back(button("Control"));
    panel.children[0].x = 11;
    panel.children[0].y = 12;
    panel.children[0].width = 13;
    panel.children[0].height = 14;
    check_prepared(panel, spec);
    Widget missing;
    missing.children.push_back(button("Exit"));
    OA_CHECK(!hud::prepare_replay(missing));
    Widget no_exit;
    no_exit.children.push_back(button("Diplomacy"));
    no_exit.children.push_back(button("Control"));
    OA_CHECK(!hud::prepare_replay(no_exit));
    Widget no_diplomacy;
    no_diplomacy.children.push_back(button("Exit"));
    no_diplomacy.children.push_back(button("Control"));
    OA_CHECK(!hud::prepare_replay(no_diplomacy));
    Widget no_control;
    no_control.children.push_back(button("Exit"));
    no_control.children.push_back(button("Diplomacy"));
    OA_CHECK(!hud::prepare_replay(no_control));
}

Widget load_gui(oa::AssetStore& store, std::string_view stem) {
    const auto bytes = store.read(std::string("guis/") + std::string(stem) + ".gui");
    const auto decoded =
        oa::formats::gui::parse(std::string(bytes.bytes.begin(), bytes.bytes.end()));
    OA_CHECK(decoded.ok() && decoded.value && !decoded.value->roots.empty());
    if (!decoded.ok() || !decoded.value || decoded.value->roots.empty()) {
        Widget empty;
        return empty;
    }
    return decoded.value->roots.front();
}

void check_installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("the playback menu"));
    store.discover(oa::kingdoms_discovery_plan());
    const Json spec = parse(kPlayback);
    Widget replay = load_gui(store, hud::playback_art());
    OA_CHECK(!replay.name.text.empty());
    check_prepared(replay, spec);

    const Json destinations = parse(kDestinations);
    for (const Json& edge : destinations.elements()) {
        const std::string stem = text_of(edge, "to");
        if (stem.rfind("f2menu", 0) == 0)
            continue;
        const Widget screen = load_gui(store, stem);
        OA_CHECK(!screen.name.text.empty());
    }
}

} // namespace

int main(int argc, char** argv) {
    check_destinations();
    check_playback();
    if (oa::test::game_data_requested(argc, argv))
        check_installed();
    return oa::test::check_exit_status();
}
