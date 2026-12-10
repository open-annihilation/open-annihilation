// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/frontend/single_player_menu.hpp"
#include "test_support.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::frontend::test {
namespace {

// The full game's SINGLE.GUI, with the offers of one base game applied.
// A missing layout counts as a failed check and returns null.
const Control* prepared(const char* name, SinglePlayerOffers offers) {
    const auto layout = load_gui("single.gui");
    if (!layout)
        return nullptr;
    static Panel panel;
    panel_load_layout(panel, *layout);
    apply_single_player_offers(panel, offers);
    return panel_control(panel, name);
}

// Whether SINGLE.GUI itself shows the control, before any offers.
bool laid_out_active(const char* name) {
    const auto layout = load_gui("single.gui");
    if (!layout)
        return false;
    static Panel panel;
    panel_load_layout(panel, *layout);
    const Control* control = panel_control(panel, name);
    return control != nullptr && control->active != 0;
}

/// One record of a made-up single-player layout.
struct Record {
    const char* name{};
    int x{};
    int y{};
    int width{};
    int height{};
    int active{};
};

/// The full game's single-player buttons, as places only: New Campaign,
/// Skirmish, Options and Load Game down one column with Previous Menu under
/// them, and Any Mission's square in the gap above Previous Menu.
constexpr Record kColumn[] = {
    {"NewCamp", 447, 136, 118, 18, 1},
    {"LoadGame", 447, 262, 118, 18, 1},
    {"Skirmish", 447, 178, 118, 18, 1},
    {"PrevMenu", 447, 346, 118, 18, 1},
    {"AnyMsn", 483, 292, 47, 42, 0},
    {"Options", 447, 220, 118, 18, 1},
};

/// Writes a made-up layout of the records under a 640 by 480 root.
///
/// @param records the records, in order
/// @return the layout's text
std::string layout_text(std::span<const Record> records) {
    std::string text = "[GADGET0]{[COMMON]{id=0;assoc=0;name=Single;xpos=0;ypos=0;width=640;"
                       "height=480;attribs=0;colorf=0;colorb=0;texturenumber=0;fontnumber=0;"
                       "active=1;commonattribs=0;}totalgadgets=" +
                       std::to_string(records.size()) + ";}";
    int index = 1;
    for (const Record& record : records) {
        text += "[GADGET" + std::to_string(index) + "]{[COMMON]{id=1;assoc=0;name=" + record.name +
                ";xpos=" + std::to_string(record.x) + ";ypos=" + std::to_string(record.y) +
                ";width=" + std::to_string(record.width) +
                ";height=" + std::to_string(record.height) +
                ";attribs=2;colorf=0;colorb=0;texturenumber=0;fontnumber=0;active=" +
                std::to_string(record.active) + ";commonattribs=0;}status=0;text=" + record.name +
                ";quickkey=0;grayedout=0;}";
        ++index;
    }
    return text;
}

/// Loads a made-up layout into a panel. A layout that does not parse
/// counts as a failed check and leaves the panel empty.
///
/// @param[out] panel the panel
/// @param records the records
void load_records(Panel& panel, std::span<const Record> records) {
    const std::string text = layout_text(records);
    const auto parsed = ui::gui_layout::parse(
        std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size())
    );
    OA_CHECK(parsed.ok());
    panel = Panel{};
    if (parsed.ok())
        panel_load_layout(panel, *parsed.layout);
}

/// Tells whether Any Mission's picture, a pixel or two larger than its
/// record, shares a pixel with another shown record.
///
/// @param panel the panel
/// @return true when it does
bool any_mission_meets_a_record(const Panel& panel) {
    const Control* any = panel_control(panel, kAnyMissionControl);
    if (any == nullptr)
        return false;
    // The full game's picture is 48 by 44 over a 47 by 42 record.
    const int left = any->x;
    const int top = any->y;
    const int right = left + any->width + 1;
    const int bottom = top + any->height + 2;
    for (int index = 1; index <= panel.count; ++index) {
        const Control& other = panel.controls[static_cast<std::size_t>(index)];
        if (&other == any || other.active == 0)
            continue;
        if (left < other.x + other.width && other.x < right && top < other.y + other.height &&
            other.y < bottom)
            return true;
    }
    return false;
}

/// Tells whether Any Mission's picture shares a pixel with the frame painted
/// round another shown record: the record widened by kButtonFrameReach.
///
/// @param panel the panel
/// @return true when it does
bool any_mission_meets_a_frame(const Panel& panel) {
    const Control* any = panel_control(panel, kAnyMissionControl);
    if (any == nullptr)
        return false;
    const int left = any->x;
    const int top = any->y;
    const int right = left + any->width + 1;
    const int bottom = top + any->height + 2;
    for (int index = 1; index <= panel.count; ++index) {
        const Control& other = panel.controls[static_cast<std::size_t>(index)];
        if (&other == any || other.active == 0)
            continue;
        const int frame_left = other.x - kButtonFrameReach.left;
        const int frame_top = other.y - kButtonFrameReach.top;
        const int frame_right = other.x + other.width + kButtonFrameReach.right;
        const int frame_bottom = other.y + other.height + kButtonFrameReach.bottom;
        if (left < frame_right && frame_left < right && top < frame_bottom && frame_top < bottom)
            return true;
    }
    return false;
}

} // namespace

// Any Mission keeps the full game's place: between Load Game and Previous
// Menu, clear of both and of their frames.
OA_TEST(single_player_menu_keeps_any_mission_in_the_gap) {
    static Panel panel;
    load_records(panel, kColumn);
    SinglePlayerOffers full;
    apply_single_player_offers(panel, full);
    const Control* any = panel_control(panel, kAnyMissionControl);
    OA_CHECK(any != nullptr);
    if (any == nullptr)
        return;
    OA_CHECK(any->x == 483 && any->y == 292);
    OA_CHECK(!any_mission_meets_a_record(panel));
    OA_CHECK(!any_mission_meets_a_frame(panel));
    OA_CHECK(keep_any_mission_clear(panel));
    OA_CHECK(any->x == 483 && any->y == 292);
}

// A layout that moves Previous Menu up over Any Mission's square, as a mod's
// menu with the bone left hidden may: the gap over Previous Menu is too
// small, so the bone moves to the nearest place clear of every shown
// button's frame, under Previous Menu's, and keeps its size.
OA_TEST(single_player_menu_moves_any_mission_off_previous_menu) {
    Record crowded[std::size(kColumn)];
    std::copy(std::begin(kColumn), std::end(kColumn), crowded);
    crowded[3].y = 304;
    static Panel panel;
    load_records(panel, crowded);
    OA_CHECK(any_mission_meets_a_record(panel));
    SinglePlayerOffers full;
    apply_single_player_offers(panel, full);
    const Control* any = panel_control(panel, kAnyMissionControl);
    OA_CHECK(any != nullptr);
    if (any == nullptr)
        return;
    OA_CHECK(!any_mission_meets_a_record(panel));
    OA_CHECK(!any_mission_meets_a_frame(panel));
    OA_CHECK(any->x == 483 && any->y == 304 + 18 + kButtonFrameReach.bottom + kAnyMissionGap);
    OA_CHECK(any->width == 47 && any->height == 42);
    // Its own active flag is left as the layout and the setup have it.
    OA_CHECK(any->active == 0);
}

// A mod's layout with no New Campaign, its other buttons moved up and
// Previous Menu over the bone's square, the record left hidden where the
// full game has it: the bone moves up into the gap over Previous Menu,
// clear of Previous Menu's frame, centred between Load Game's frame and
// Previous Menu's.
OA_TEST(single_player_menu_moves_any_mission_above_a_raised_previous_menu) {
    const Record raised[] = {
        {"LoadGame", 447, 224, 118, 18, 1},
        {"Skirmish", 447, 140, 118, 18, 1},
        {"PrevMenu", 447, 329, 118, 18, 1},
        {"AnyMsn", 483, 292, 47, 42, 0},
        {"Options", 447, 182, 118, 18, 1},
    };
    static Panel panel;
    load_records(panel, raised);
    OA_CHECK(any_mission_meets_a_record(panel));
    SinglePlayerOffers full;
    apply_single_player_offers(panel, full);
    const Control* any = panel_control(panel, kAnyMissionControl);
    OA_CHECK(any != nullptr);
    if (any == nullptr)
        return;
    OA_CHECK(!any_mission_meets_a_record(panel));
    OA_CHECK(!any_mission_meets_a_frame(panel));
    // Load Game's frame ends at 224 + 18 + 9, Previous Menu's starts at 329 - 8.
    const int above = 224 + 18 + kButtonFrameReach.bottom;
    const int below = 329 - kButtonFrameReach.top;
    OA_CHECK(any->x == 483 && any->y == above + (below - above - 42) / 2);
    OA_CHECK(any->y - above >= kAnyMissionGap && below - (any->y + 42) >= kAnyMissionGap);
}

// A hidden record is no obstacle: Any Mission stays over a button that does
// not show.
OA_TEST(single_player_menu_passes_over_hidden_records) {
    Record crowded[std::size(kColumn)];
    std::copy(std::begin(kColumn), std::end(kColumn), crowded);
    crowded[3].y = 304;
    crowded[3].active = 0;
    static Panel panel;
    load_records(panel, crowded);
    OA_CHECK(keep_any_mission_clear(panel));
    const Control* any = panel_control(panel, kAnyMissionControl);
    OA_CHECK(any != nullptr && any->x == 483 && any->y == 292);
}

// A panel with no room left for the square hides Any Mission.
OA_TEST(single_player_menu_hides_any_mission_with_no_room) {
    const Record full_panel[] = {
        {"Wall", 0, 0, 640, 480, 1},
        {"AnyMsn", 483, 292, 47, 42, 1},
    };
    static Panel panel;
    load_records(panel, full_panel);
    OA_CHECK(!keep_any_mission_clear(panel));
    const Control* any = panel_control(panel, kAnyMissionControl);
    OA_CHECK(any != nullptr && any->active == 0);
}

// The installed game's SINGLE.GUI keeps Any Mission where it is, clear of
// every button.
OA_GAME_DATA_TEST(single_player_menu_keeps_the_installed_any_mission) {
    const auto layout = load_gui("single.gui");
    if (!layout)
        return;
    static Panel panel;
    panel_load_layout(panel, *layout);
    const Control* before = panel_control(panel, kAnyMissionControl);
    OA_CHECK(before != nullptr);
    if (before == nullptr)
        return;
    const int x = before->x;
    const int y = before->y;
    // Shown, as Show Play Any Game shows it.
    panel_set_active(panel, kAnyMissionControl, 1);
    OA_CHECK(keep_any_mission_clear(panel));
    const Control* any = panel_control(panel, kAnyMissionControl);
    OA_CHECK(any->x == x && any->y == y);
    OA_CHECK(!any_mission_meets_a_record(panel));
    OA_CHECK(!any_mission_meets_a_frame(panel));
}

// The full game's SINGLEBG paints each Single Player button's frame no
// farther above and under its record than kButtonFrameReach: the bright
// metal of the frame, over the record's columns, past the dark rim round
// the record.
OA_GAME_DATA_TEST(single_player_menu_frame_reach_holds_the_painted_frames) {
    const auto layout = load_gui("single.gui");
    const oa::AssetStore* assets = game_assets();
    if (!layout || assets == nullptr)
        return;
    const auto bytes = oa::test::read_game_file(*assets, "bitmaps/singlebg.pcx");
    auto decoded = oa::decode_pcx(bytes);
    OA_CHECK(decoded.ok() && decoded.value.has_value());
    if (!decoded.ok() || !decoded.value.has_value())
        return;
    const oa::Image& art = *decoded.value;
    // Whether any of a row's pixels over the record's columns is the
    // frame's bright metal.
    const auto metal_row = [&art](int row, int left, int right) {
        if (row < 0 || row >= static_cast<int>(art.height))
            return false;
        for (int column = left; column < right; ++column) {
            const uint8_t* pixel =
                art.rgb.data() +
                (static_cast<std::size_t>(row) * art.width + static_cast<std::size_t>(column)) * 3U;
            if ((pixel[0] + pixel[1] + pixel[2]) / 3 >= 56)
                return true;
        }
        return false;
    };
    int measured = 0;
    for (const auto& gadget : layout->gadgets) {
        const auto& common = gadget.common;
        if (common.type != ui::gui_layout::GadgetType::button || common.active == 0 ||
            common.name == kAnyMissionControl)
            continue;
        const int left = common.x + 5;
        const int right = common.x + common.width - 5;
        // Past the rim, up to 4 dark rows, then the frame while it is metal.
        int above = 0;
        int row = common.y - 1;
        while (row > common.y - 5 && !metal_row(row, left, right))
            --row;
        for (; metal_row(row, left, right); --row)
            above = common.y - row;
        int under = 0;
        const int last = common.y + common.height - 1;
        row = last + 1;
        while (row < last + 5 && !metal_row(row, left, right))
            ++row;
        for (; metal_row(row, left, right); ++row)
            under = row - last;
        OA_CHECK(above > 0 && above <= kButtonFrameReach.top);
        OA_CHECK(under > 0 && under <= kButtonFrameReach.bottom);
        ++measured;
    }
    OA_CHECK(measured == 5);
}

// The full game offers every entry of Single Player.
OA_GAME_DATA_TEST(single_player_menu_offers_skirmish_for_the_full_game) {
    SinglePlayerOffers full;
    const Control* skirmish = prepared("Skirmish", full);
    if (skirmish == nullptr)
        return;
    OA_CHECK(skirmish->grayed == 0);
    OA_CHECK(skirmish->active != 0);
    OA_CHECK(prepared("LoadGame", full)->grayed == 0);
    // Any Mission stays as SINGLE.GUI has it: the full game's offers do not
    // change it.
    OA_CHECK((prepared("AnyMsn", full)->active != 0) == laid_out_active("AnyMsn"));
    OA_CHECK(prepared("NewCamp", full)->grayed == 0);
    OA_CHECK(prepared("Options", full)->grayed == 0);
    OA_CHECK(prepared("PrevMenu", full)->grayed == 0);
}

// The demo offers New Campaign, Options and Previous Menu. Skirmish and
// Load Game are greyed, and Any Mission is hidden.
OA_GAME_DATA_TEST(single_player_menu_hides_what_the_demo_cannot_play) {
    const SinglePlayerOffers demo{.saved_games = false, .any_mission = false, .skirmish = false};
    const Control* skirmish = prepared("Skirmish", demo);
    if (skirmish == nullptr)
        return;
    OA_CHECK(skirmish->grayed == 1);
    OA_CHECK(skirmish->active != 0);
    OA_CHECK(skirmish->quick_key != 0);
    OA_CHECK(prepared("LoadGame", demo)->grayed == 1);
    OA_CHECK(prepared("AnyMsn", demo)->active == 0);
    OA_CHECK(prepared("NewCamp", demo)->grayed == 0 && prepared("NewCamp", demo)->active != 0);
    OA_CHECK(prepared("Options", demo)->grayed == 0);
    OA_CHECK(prepared("PrevMenu", demo)->grayed == 0);
}

// Neither side has a campaign: New Campaign stays on the menu, greyed, and
// Any Mission is hidden. The other entries stay as the full game leaves them.
OA_GAME_DATA_TEST(single_player_menu_greys_new_campaign_without_campaigns) {
    const SinglePlayerOffers none{.campaigns = false};
    const Control* campaign = prepared("NewCamp", none);
    if (campaign == nullptr)
        return;
    OA_CHECK(campaign->grayed == 1);
    OA_CHECK(campaign->active != 0);
    OA_CHECK(campaign->quick_key != 0);
    OA_CHECK(prepared("AnyMsn", none)->active == 0);
    OA_CHECK(prepared("LoadGame", none)->grayed == 0);
    OA_CHECK(prepared("LoadGame", none)->active != 0);
    OA_CHECK(prepared("Skirmish", none)->grayed == 0);
    OA_CHECK(prepared("Skirmish", none)->active != 0);
    OA_CHECK(prepared("Options", none)->grayed == 0);
    OA_CHECK(prepared("Options", none)->active != 0);
    OA_CHECK(prepared("PrevMenu", none)->grayed == 0);
    OA_CHECK(prepared("PrevMenu", none)->active != 0);
}

} // namespace oa::ui::frontend::test
