// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The campaign dialog's row templates, expansion availability and profile controls.
#include "oa/kingdoms/ui/screens_campaign/choice.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <span>
#include <limits>
#include <utility>

namespace {
using oa::formats::gui::Widget;
using oa::formats::gui::Kind;
using oa::kingdoms::KingdomsListBox;
using oa::kingdoms::KingdomsSlider;
using oa::kingdoms::KingdomsSButton;
using namespace oa::kingdoms::ui::screens_campaign;

// Reference cases, generated: set kgkrphxzsm, 1 case. Do not edit by hand.
enum ChoiceDialogBuffer : int8_t {
    choice_dialog_dialog,
    choice_dialog_player,
    choice_dialog_book,
    choice_dialog_players,
    choice_dialog_campaigns
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChoiceDialogRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChoiceDialogCase {
    const char* name{};
    ChoiceDialogRef dialog_arg{};
    ChoiceDialogRef player_arg{};
    ChoiceDialogRef book_arg{};
    ChoiceDialogRef result{};
    /// Index into choice_dialog_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choice_dialog_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChoiceDialogCase choice_dialog_cases[] = {
    {"both lists",
     {choice_dialog_dialog, 0},
     {choice_dialog_player, 0},
     {choice_dialog_book, 0},
     {choice_dialog_dialog, 0},
     0,
     2,
     0,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChoiceDialogChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChoiceDialogChange choice_dialog_changes[] = {
    {choice_dialog_players, 23, 0x01},
    {choice_dialog_campaigns, 23, 0x01},
};

enum ChoiceDialogCalled : uint8_t {
    choice_dialog_calls_build,
    choice_dialog_calls_stream,
    choice_dialog_calls_find,
    choice_dialog_calls_cast,
    choice_dialog_calls_save,
    choice_dialog_calls_names,
    choice_dialog_calls_titles
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChoiceDialogCall {
    ChoiceDialogCalled called{};
    uint8_t argument_count{};
    ChoiceDialogRef arguments[5]{};
    ChoiceDialogRef result{};
};

inline constexpr ChoiceDialogCall choice_dialog_calls[] = {
    {choice_dialog_calls_build,
     5,
     {{choice_dialog_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {choice_dialog_calls_stream, 2, {{choice_dialog_dialog, 161}, {-1, 0}}, {-1, 0}},
    {choice_dialog_calls_stream, 2, {{choice_dialog_dialog, 305}, {-1, 0}}, {-1, 0}},
    {choice_dialog_calls_find,
     3,
     {{choice_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {choice_dialog_players, 0}},
    {choice_dialog_calls_cast,
     5,
     {{choice_dialog_players, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {choice_dialog_players, 0}},
    {choice_dialog_calls_save,
     2,
     {{choice_dialog_dialog, 169}, {choice_dialog_players, 0}},
     {-1, 0}},
    {choice_dialog_calls_names, 2, {{choice_dialog_dialog, 0}, {choice_dialog_player, 0}}, {-1, 0}},
    {choice_dialog_calls_find,
     3,
     {{choice_dialog_dialog, 0}, {-3, 0}, {-3, 0}},
     {choice_dialog_campaigns, 0}},
    {choice_dialog_calls_cast,
     5,
     {{choice_dialog_campaigns, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {choice_dialog_campaigns, 0}},
    {choice_dialog_calls_save,
     2,
     {{choice_dialog_dialog, 313}, {choice_dialog_campaigns, 0}},
     {-1, 0}},
    {choice_dialog_calls_titles, 2, {{choice_dialog_dialog, 0}, {choice_dialog_book, 0}}, {-1, 0}},
};
// End of reference cases kgkrphxzsm.

// Reference cases, generated: set pgvzstnrzp, 16 cases. Do not edit by hand.
enum ListDragBuffer : int8_t {
    list_drag_box,
    list_drag_list,
    list_drag_thumb,
    list_drag_inc,
    list_drag_dec,
    list_drag_names,
    list_drag_msg,
    list_drag_desk
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListDragRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ListDragCase {
    const char* name{};
    ListDragRef self{};
    ListDragRef message{};
    int32_t box_maximum{};
    int32_t msg_data[5]{};
    ListDragRef desktop{};
    uint8_t result{};
    /// Index into list_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ListDragCase list_drag_cases[] = {
    {"players 210",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 210, 1},
     {list_drag_desk, 0},
     1u,
     0,
     1},
    {"players 235",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 235, 1},
     {list_drag_desk, 0},
     1u,
     1,
     0},
    {"players 245",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 245, 1},
     {list_drag_desk, 0},
     1u,
     1,
     0},
    {"players 246",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 246, 1},
     {list_drag_desk, 0},
     1u,
     1,
     2},
    {"players 261",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 261, 1},
     {list_drag_desk, 0},
     1u,
     3,
     3},
    {"players 287",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 287, 1},
     {list_drag_desk, 0},
     1u,
     6,
     4},
    {"players 288",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 288, 1},
     {list_drag_desk, 0},
     1u,
     10,
     4},
    {"players 300",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     5,
     {512, 0, 302, 300, 1},
     {list_drag_desk, 0},
     1u,
     14,
     4},
    {"books 235",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     1,
     {512, 0, 494, 235, 1},
     {list_drag_desk, 0},
     1u,
     18,
     0},
    {"books 287",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     1,
     {512, 0, 494, 287, 1},
     {list_drag_desk, 0},
     1u,
     18,
     1},
    {"books 288",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     1,
     {512, 0, 494, 288, 1},
     {list_drag_desk, 0},
     1u,
     19,
     4},
    {"orders 114",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     4,
     {512, 0, 377, 114, 1},
     {list_drag_desk, 0},
     1u,
     23,
     0},
    {"orders 128",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     4,
     {512, 0, 377, 128, 1},
     {list_drag_desk, 0},
     1u,
     23,
     1},
    {"orders 129",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     4,
     {512, 0, 377, 129, 1},
     {list_drag_desk, 0},
     1u,
     24,
     3},
    {"orders 171",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     4,
     {512, 0, 377, 171, 1},
     {list_drag_desk, 0},
     1u,
     27,
     3},
    {"orders 194",
     {list_drag_thumb, 0},
     {list_drag_msg, 0},
     4,
     {512, 0, 377, 194, 1},
     {list_drag_desk, 0},
     1u,
     30,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListDragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ListDragChange list_drag_changes[] = {
    {list_drag_thumb, 60, 0x02}, {list_drag_box, 125, 0x04},  {list_drag_thumb, 8, 0xea},
    {list_drag_box, 125, 0x03},  {list_drag_thumb, 8, 0xf5},  {list_drag_thumb, 60, 0x02},
    {list_drag_box, 125, 0x01},  {list_drag_thumb, 8, 0x0a},  {list_drag_thumb, 9, 0x01},
    {list_drag_thumb, 60, 0x02}, {list_drag_box, 125, 0x00},  {list_drag_thumb, 8, 0x15},
    {list_drag_thumb, 9, 0x01},  {list_drag_thumb, 60, 0x02}, {list_drag_box, 125, 0x00},
    {list_drag_thumb, 8, 0x15},  {list_drag_thumb, 9, 0x01},  {list_drag_thumb, 60, 0x02},
    {list_drag_thumb, 60, 0x02}, {list_drag_box, 125, 0x00},  {list_drag_thumb, 8, 0x15},
    {list_drag_thumb, 9, 0x01},  {list_drag_thumb, 60, 0x02}, {list_drag_thumb, 60, 0x02},
    {list_drag_box, 125, 0x03},  {list_drag_thumb, 8, 0x75},  {list_drag_thumb, 60, 0x02},
    {list_drag_box, 125, 0x00},  {list_drag_thumb, 8, 0xa0},  {list_drag_thumb, 60, 0x02},
    {list_drag_box, 125, 0x00},  {list_drag_thumb, 8, 0xa0},  {list_drag_thumb, 60, 0x02},
};
// End of reference cases pgvzstnrzp.

// Reference cases, generated: set mxwjqsmvvp, 9 cases. Do not edit by hand.
enum ListPageBuffer : int8_t {
    list_page_box,
    list_page_list,
    list_page_thumb,
    list_page_inc,
    list_page_dec,
    list_page_names,
    list_page_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListPageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ListPageCase {
    const char* name{};
    ListPageRef self{};
    ListPageRef message{};
    int32_t box_maximum{};
    int32_t msg_data[5]{};
    uint8_t result{};
    /// Index into list_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ListPageCase list_page_cases[] = {
    {"players 246", {list_page_box, 0}, {list_page_msg, 0}, 5, {513, 0, 290, 246, 1}, 1u, 0, 4},
    {"players 247", {list_page_box, 0}, {list_page_msg, 0}, 5, {513, 0, 290, 247, 1}, 1u, 4, 6},
    {"players 271", {list_page_box, 0}, {list_page_msg, 0}, 5, {513, 0, 290, 271, 1}, 1u, 10, 7},
    {"books 246", {list_page_box, 0}, {list_page_msg, 0}, 1, {513, 0, 482, 246, 1}, 1u, 17, 4},
    {"books 247", {list_page_box, 0}, {list_page_msg, 0}, 1, {513, 0, 482, 247, 1}, 1u, 21, 7},
    {"books 287", {list_page_box, 0}, {list_page_msg, 0}, 1, {513, 0, 482, 287, 1}, 1u, 28, 8},
    {"orders 125", {list_page_box, 0}, {list_page_msg, 0}, 4, {513, 0, 365, 125, 1}, 1u, 36, 4},
    {"orders 126", {list_page_box, 0}, {list_page_msg, 0}, 4, {513, 0, 365, 126, 1}, 1u, 40, 6},
    {"orders 170", {list_page_box, 0}, {list_page_msg, 0}, 4, {513, 0, 365, 170, 1}, 1u, 46, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ListPageChange list_page_changes[] = {
    {list_page_box, 60, 0x01},  {list_page_box, 133, 0x22}, {list_page_box, 134, 0x01},
    {list_page_box, 137, 0xf6}, {list_page_box, 60, 0x01},  {list_page_box, 125, 0x04},
    {list_page_box, 133, 0x22}, {list_page_box, 134, 0x01}, {list_page_box, 137, 0xf7},
    {list_page_thumb, 8, 0xea}, {list_page_box, 60, 0x01},  {list_page_box, 125, 0x04},
    {list_page_box, 133, 0x22}, {list_page_box, 134, 0x01}, {list_page_box, 137, 0x0f},
    {list_page_box, 138, 0x01}, {list_page_thumb, 8, 0xea}, {list_page_box, 60, 0x01},
    {list_page_box, 133, 0xe2}, {list_page_box, 134, 0x01}, {list_page_box, 137, 0xf6},
    {list_page_box, 60, 0x01},  {list_page_box, 125, 0x00}, {list_page_box, 133, 0xe2},
    {list_page_box, 134, 0x01}, {list_page_box, 137, 0xf7}, {list_page_thumb, 8, 0x15},
    {list_page_thumb, 9, 0x01}, {list_page_box, 60, 0x01},  {list_page_box, 125, 0x00},
    {list_page_box, 133, 0xe2}, {list_page_box, 134, 0x01}, {list_page_box, 137, 0x1f},
    {list_page_box, 138, 0x01}, {list_page_thumb, 8, 0x15}, {list_page_thumb, 9, 0x01},
    {list_page_box, 60, 0x01},  {list_page_box, 133, 0x6d}, {list_page_box, 134, 0x01},
    {list_page_box, 137, 0x7d}, {list_page_box, 60, 0x01},  {list_page_box, 125, 0x03},
    {list_page_box, 133, 0x6d}, {list_page_box, 134, 0x01}, {list_page_box, 137, 0x7e},
    {list_page_thumb, 8, 0x75}, {list_page_box, 60, 0x01},  {list_page_box, 125, 0x03},
    {list_page_box, 133, 0x6d}, {list_page_box, 134, 0x01}, {list_page_box, 137, 0xaa},
    {list_page_thumb, 8, 0x75},
};
// End of reference cases mxwjqsmvvp.

/// Locates a drawn control and diagnoses a missing row.
const Widget& find(const Widget& root, std::string_view name) {
    const auto it =
        std::find_if(root.children.begin(), root.children.end(), [name](const Widget& w) {
            return w.name.text == name;
        });
    OA_CHECK(it != root.children.end());
    static const Widget absent{};
    return it == root.children.end() ? absent : *it;
}

std::string_view caption(const Widget& root, std::string_view name) {
    const auto& w = find(root, name);
    OA_CHECK(w.state == 1);
    OA_CHECK(w.texts.size() > 1);
    return w.texts.size() > 1 ? std::string_view(w.texts[1].text.text) : std::string_view{};
}

void check_templates(Widget root) {
    for (const auto& recorded : choice_dialog_cases) {
        Choice choice;
        choice.open(root, true, "Ada", true);
        const auto changes =
            std::span{choice_dialog_changes}.subspan(recorded.first_change, recorded.change_count);
        for (const auto& change : changes) {
            const auto* group = change.buffer == choice_dialog_players ? "ListNameTemplate"
                                                                       : "ListCampaignTemplate";
            const auto& list =
                find(root, change.buffer == choice_dialog_players ? "PlayerList" : "CampaignList");
            OA_CHECK(find(list, group).close_byte == change.value);
            OA_CHECK(find(list, group).hittable == 0);
        }
        for (const auto& call :
             std::span{choice_dialog_calls}.subspan(recorded.first_call, recorded.call_count)) {
            if (call.called == choice_dialog_calls_names) {
                OA_CHECK(find(root, "PlayerList").item_count == 1);
                OA_CHECK(caption(root, "PlayerName0") == "Ada");
                OA_CHECK(find(root, "PlayerName0").x == 136);
                OA_CHECK(find(root, "PlayerName0").y == 203);
            } else if (call.called == choice_dialog_calls_titles) {
                OA_CHECK(find(root, "CampaignList").item_count == 2);
                OA_CHECK(find(root, "CampaignList").selection == 1);
                OA_CHECK(caption(root, "BookOfDarien") == "Book of Darien");
                OA_CHECK(caption(root, "IronPlague") == "The Iron Plague");
                OA_CHECK(find(root, "IronPlague").x == 333);
                OA_CHECK(find(root, "IronPlague").y == 225);
                OA_CHECK(find(root, "IronPlague").enabled == 1);
                OA_CHECK(find(root, "IronPlague").selection == 1);
            }
        }
        OA_CHECK(choice.click(root, "BookOfDarien", false) == ChoiceResult::stay);
        OA_CHECK(!choice.iron);
        OA_CHECK(choice.click(root, "IronPlague", true) == ChoiceResult::accept);
        OA_CHECK(choice.iron);
    }
}

void check_absent(Widget root) {
    Choice choice;
    choice.open(root, false, "Ada", true);
    OA_CHECK(std::count_if(root.children.begin(), root.children.end(), [](const Widget& item) {
                 return item.name.text == "CampaignList";
             }) == 1);
    OA_CHECK(!choice.iron);
    const auto& missing = find(root, "IronPlague");
    OA_CHECK(missing.enabled == 0);
    OA_CHECK(missing.hittable == 1);
    OA_CHECK(missing.selection == 0);
    OA_CHECK(missing.active == 1);
    OA_CHECK(missing.help.text.text == "The Iron Plague is not installed.");
    OA_CHECK(missing.height == 44);
    OA_CHECK(missing.texts.size() > 1 && (missing.texts[1].alignment & 16) == 16);
    OA_CHECK(missing.name.length == 10);
    OA_CHECK(missing.texts.size() > 1 && missing.texts[1].text.length == 31);
    OA_CHECK(caption(root, "IronPlague") == "The Iron Plague (not installed)");
    OA_CHECK(choice.click(root, "IronPlague", false) == ChoiceResult::stay);
    OA_CHECK(choice.click(root, "IronPlague", true) == ChoiceResult::stay);
    choice.key(root, 0x40000051);
    OA_CHECK(!choice.iron);
    OA_CHECK(find(root, "BookOfDarien").selection == 1);
    OA_CHECK(find(root, "CampaignList").selection == 0);
    OA_CHECK(choice.click(root, "OK", false) == ChoiceResult::accept);
    OA_CHECK(!choice.iron);
    OA_CHECK(choice.profiles.size() == 1);
}

void check_names(Widget root) {
    Choice choice;
    choice.open(root, true, "", false);
    OA_CHECK(find(root, "OK").state == 0);
    OA_CHECK(find(root, "Delete").state == 2);
    OA_CHECK(choice.click(root, "PlayerList", true) == ChoiceResult::stay);
    OA_CHECK(choice.player.empty());
    OA_CHECK(choice.click(root, "OK", false) == ChoiceResult::stay);
    OA_CHECK(choice.click(root, "Delete", false) == ChoiceResult::stay);
    OA_CHECK(choice.confirmation.empty());
    choice.key(root, 'A');
    choice.key(root, ' ');
    choice.key(root, '~');
    choice.key(root, 127);
    choice.key(root, 31);
    OA_CHECK(choice.player == "A ~");
    choice.key(root, 8);
    choice.key(root, 8);
    OA_CHECK(choice.player == "A");
    choice.key(root, 0x40000051);
    OA_CHECK(!choice.iron);

    // Both books fit. The grey arrow gives the list focus without scrolling or choosing a row.
    ListPointer pointer;
    KingdomsListBox rows{};
    OA_CHECK(!find(find(root, "CampaignList"), "slider").enabled);
    OA_CHECK(pointer.handle(root, choice, rows, ListPointer::Action::press, 494, 214));
    OA_CHECK(pointer.row.empty() && find(root, "CampaignList").first_row == 0);
    OA_CHECK(!pointer.handle(root, choice, rows, ListPointer::Action::release, 494, 214));
    OA_CHECK(!choice.iron);
    choice.key(root, 0x40000051);
    OA_CHECK(choice.iron && choice.player == "A");
    choice.key(root, 0x40000052);
    OA_CHECK(!choice.iron);

    // A press below the last row moves focus without picking a book.
    choice.click(root, "PlayerEditName", false);
    OA_CHECK(pointer.handle(root, choice, rows, ListPointer::Action::press, 399, 292));
    OA_CHECK(pointer.row.empty() && !choice.iron);
    OA_CHECK(!pointer.handle(root, choice, rows, ListPointer::Action::release, 399, 292));
    choice.key(root, 0x40000051);
    OA_CHECK(choice.iron && choice.player == "A");

    // A press on a row picks the book. The arrows and letters still belong to the name.
    choice.click(root, "PlayerEditName", false);
    OA_CHECK(pointer.handle(root, choice, rows, ListPointer::Action::press, 368, 215));
    OA_CHECK(pointer.row == "BookOfDarien");
    choice.click(root, pointer.row, false);
    OA_CHECK(!choice.iron);
    choice.key(root, 0x40000051);
    OA_CHECK(!choice.iron);
    choice.key(root, 0x4000004d);
    choice.key(root, 'b');
    OA_CHECK(choice.player == "Ab");
    choice.key(root, 8);
    OA_CHECK(choice.player == "A");

    // Tab passes the keyboard to the campaigns, the players and back to the name.
    constexpr int32_t tab = 9;
    choice.key(root, tab);
    choice.key(root, 0x40000051);
    OA_CHECK(choice.iron);
    choice.key(root, ' ');
    OA_CHECK(choice.player == "A");
    choice.key(root, tab);
    choice.key(root, 0x40000052);
    choice.key(root, 'c');
    OA_CHECK(choice.iron && choice.player == "A");
    choice.key(root, tab);
    choice.key(root, 'c');
    OA_CHECK(choice.player == "Ac");
    choice.key(root, 8);
    // Shift turns the round: the players, then the campaigns.
    choice.key(root, tab, {.shift = true});
    choice.key(root, 'c');
    OA_CHECK(choice.player == "A");
    choice.key(root, tab, {.shift = true});
    choice.key(root, 0x40000052);
    OA_CHECK(!choice.iron);
    choice.key(root, 0x4000004e);
    OA_CHECK(choice.iron);
    choice.key(root, 0x4000004b);
    OA_CHECK(!choice.iron);
    choice.click(root, "PlayerEditName", false);
    choice.key(root, 0x4000004d);
    const std::string letters = "Abcdefghijklmnopqrstuvwxyz";
    for (char c : letters.substr(1))
        choice.key(root, c);
    OA_CHECK(choice.player == letters);
    OA_CHECK(find(root, "PlayerEditName").edit_text.text == letters);
    OA_CHECK(find(root, "OK").state == 2);
    OA_CHECK(choice.click(root, "CampaignList", true) == ChoiceResult::accept);
    OA_CHECK(choice.profiles == std::vector<std::string>{letters});
}

void check_selection(Widget root) {
    Choice choice;
    choice.profiles = {"Ada", "Kim"};
    choice.open(root, true, "Kim", false);
    // Only the list's first player leaves the field empty.
    OA_CHECK(choice.player == "Kim" && find(root, "PlayerEditName").caret == 3);
    for (int i = 0; i < 3; ++i)
        choice.key(root, 8);
    OA_CHECK(choice.player.empty() && find(root, "PlayerList").selection == 1);
    OA_CHECK(find(root, "OK").state == 2);
    OA_CHECK(choice.click(root, "OK", false) == ChoiceResult::accept);
    OA_CHECK(choice.accepted == "Kim" && choice.player.empty());
    OA_CHECK(find(root, "PlayerName1").name.length == 11);
    OA_CHECK(find(root, "PlayerName1").texts.at(1).text.length == 3);
    OA_CHECK(choice.profiles.size() == 2);
}

/// The name takes every key of a keyboard, and Home and End move its caret.
void name_keys(const Widget& page) {
    namespace gui = oa::kingdoms::ui::gui;
    constexpr int32_t home = 0x4000004a, end = 0x4000004d, left = 0x40000050;
    Widget root = page;
    Choice choice;
    choice.profiles = {"Ada", "Kim"};
    choice.open(root, true, "Ada", false);
    for (const char letter : std::string_view("Ada"))
        choice.key(root, letter);
    const auto line = [&]() -> const Widget& { return find(root, "PlayerEditName"); };
    choice.key(root, home);
    OA_CHECK(line().caret == 0 && line().selection_start == line().selection_end);
    choice.key(root, 'O');
    OA_CHECK(choice.player == "OAda" && line().caret == 1);
    choice.key(root, end);
    OA_CHECK(line().caret == 4);
    choice.key(root, 'm');
    choice.key(root, home, {.shift = true});
    OA_CHECK(line().selection_start == 0 && line().selection_end == 5 && line().caret == 0);
    choice.key(root, 'K');
    OA_CHECK(choice.player == "K");
    for (const char letter : std::string_view("im II"))
        choice.key(root, letter);
    choice.key(root, left, {.control = true});
    OA_CHECK(choice.player == "Kim II" && line().caret == 4);
    // Control with a letter is a command, not a letter of the name.
    choice.key(root, 'a', {.control = true});
    OA_CHECK(choice.player == "Kim II" && line().caret == 4);
    // Delete takes the letter after the caret away.
    choice.key(root, 0x7f);
    OA_CHECK(choice.player == "Kim I" && line().caret == 4);

    // A key's code is its letter, or its place on the keyboard past the letters.
    std::vector<int32_t> pressed;
    for (int32_t code = 0; code <= 0xff; ++code)
        pressed.push_back(code);
    for (int32_t place = 0x39; place <= 0x120; ++place)
        pressed.push_back(0x40000000 + place);
    // The original game's own box held these twenty letters and took no more.
    constexpr std::string_view longest = "Walabcdefghijklmnopr";
    const oa::kingdoms::ui::gui::panel::TextMeasure even = [&](const Widget& field,
                                                               const std::string& text) {
        return static_cast<int32_t>(text.size()) * (field.width - 2 * field.inset) /
               static_cast<int32_t>(longest.size());
    };
    Widget entry = page;
    Choice full;
    full.text_width = even;
    full.open(entry, true, "", false);
    for (const char letter : longest)
        full.key(entry, letter);
    OA_CHECK(full.player == longest);
    full.key(entry, 's');
    OA_CHECK(full.player == longest);
    OA_CHECK(find(entry, "PlayerEditName").edit_text.text == longest);
    for (const std::string_view name : {std::string_view{}, longest})
        for (const gui::LineModifiers held :
             {gui::LineModifiers{},
              gui::LineModifiers{.shift = true},
              gui::LineModifiers{.control = true}})
            for (const auto code : pressed) {
                Widget dialog = page;
                Choice typed;
                typed.text_width = even;
                typed.open(dialog, true, {}, false);
                typed.player = name;
                typed.key(dialog, home);
                typed.key(dialog, end, {.shift = true});
                typed.key(dialog, code, held);
                OA_CHECK(typed.player.size() <= longest.size());
                typed.key(dialog, home);
                typed.key(dialog, code, held);
                OA_CHECK(find(dialog, "PlayerEditName").edit_text.text == typed.player);
            }
}

/// A truncated row must not replace the edit or spill into a neighbouring row.
void short_rows(Widget root) {
    for (auto& item : root.children) {
        if (item.name.text == "PlayerEditName")
            item.texts.resize(1);
        if (item.name.text == "PlayerList")
            item.children.clear();
    }
    Choice choice;
    choice.profiles = {"Aaron"};
    choice.open(root, true, "Ada", false);
    OA_CHECK(caption(root, "PlayerEditName") == "Ada");
    OA_CHECK(find(root, "PlayerEditName").edit_text.length == 3);
    OA_CHECK(find(root, "PlayerEditName").texts.size() == 2);
    OA_CHECK(find(root, "PlayerList").children.empty());
    OA_CHECK(choice.click(root, "PlayerName0", true) == ChoiceResult::stay);
    OA_CHECK(choice.player == "Ada");
}

/// Two complete book rows require one pixel below the second caption.
void book_rows(Widget root) {
    for (auto& list : root.children)
        if (list.name.text == "CampaignList")
            list.height = 45;
    Choice choice;
    choice.open(root, true, "Ada", false);
    OA_CHECK(find(root, "CampaignList").last_row == 1);
    OA_CHECK(caption(root, "BookOfDarien") == "Book of Darien");
    OA_CHECK(!caption(root, "IronPlague").empty());
}

/// A book list without a usable caption template cannot display either title.
void missing_book_label(Widget root, bool remove) {
    for (auto& list : root.children)
        for (auto& group : list.children)
            if (group.name.text == "ListCampaignTemplate") {
                for (auto& text : group.children)
                    if (text.name.text == "CampaignName")
                        text.height = 0;
                if (remove)
                    std::erase_if(group.children, [](const Widget& text) {
                        return text.name.text == "CampaignName";
                    });
            }
    Choice choice;
    choice.open(root, true, "Ada", false);
    OA_CHECK(std::none_of(root.children.begin(), root.children.end(), [](const Widget& item) {
        return item.name.text == "BookOfDarien" || item.name.text == "IronPlague";
    }));
}

/// Row positions outside the coordinate range are never drawn.
void row_limits(Widget root) {
    for (auto& list : root.children)
        for (auto& group : list.children)
            for (auto& text : group.children)
                if (text.name.text == "CampaignName") {
                    text.y = std::numeric_limits<int32_t>::max();
                    text.height = 1;
                }
    Choice choice;
    choice.open(root, false, "Ada", false);
    OA_CHECK(std::none_of(root.children.begin(), root.children.end(), [](const Widget& item) {
        return item.name.text == "IronPlague";
    }));
    OA_CHECK(caption(root, "BookOfDarien") == "Book of Darien");
}

/// Uses an in-memory profile list and the installed wording for each confirmation.
void check_delete(
    Widget root, const oa::AssetStore& store, const char* language, std::string_view prompt
) {
    namespace languages = oa::kingdoms::data::languages;
    languages::TranslationTable words{};
    OA_CHECK(languages::load_translation_table(&words, store, language));
    Choice choice;
    choice.profiles = {"Ada", "Eva", "John", "Kim", "Lin", "Max"};
    choice.open(root, true, "Eva", false, &words);
    OA_CHECK(find(root, "PlayerList").selection == 1);
    OA_CHECK(find(root, "PlayerName1").selection == 1);
    OA_CHECK(find(root, "Delete").state == 2);
    OA_CHECK(find(root, "PlayerList").first_row == 1);
    OA_CHECK(find(find(find(root, "PlayerList"), "slider"), "sbutton").y == 277);
    OA_CHECK(find(root, "PlayerName5").y == 291);
    ListPointer pointer;
    KingdomsListBox rows{};
    OA_CHECK(pointer.handle(root, choice, rows, ListPointer::Action::press, 300, 210));
    OA_CHECK(pointer.handle(root, choice, rows, ListPointer::Action::release, 300, 210));
    OA_CHECK(find(root, "PlayerList").first_row == 0);
    OA_CHECK(choice.click(root, "PlayerName99", false) == ChoiceResult::stay);
    for (auto& item : root.children)
        if (item.name.text == "PlayerName0")
            item.texts.resize(1);
    OA_CHECK(choice.click(root, "PlayerName0", true) == ChoiceResult::stay);
    OA_CHECK(choice.player == "Eva");
    OA_CHECK(choice.click(root, "PlayerEditName", false) == ChoiceResult::stay);
    choice.key(root, 'J');
    OA_CHECK(choice.player == "EvaJ");
    // The player already selected does not write over what was typed.
    OA_CHECK(choice.click(root, "PlayerName1", false) == ChoiceResult::stay);
    OA_CHECK(choice.player == "EvaJ");
    OA_CHECK(choice.click(root, "PlayerName0", false) == ChoiceResult::stay);
    OA_CHECK(choice.player == "Ada");
    OA_CHECK(choice.click(root, "Delete", false) == ChoiceResult::stay);
    OA_CHECK(choice.confirmation == prompt);
    // The question stands in a box of its own, and the help line stays empty.
    OA_CHECK(caption(root, "HelpText").empty());
    OA_CHECK(choice.selected() == "Ada");
    choice.key(root, 'a');
    OA_CHECK(choice.player == "Ada");
    OA_CHECK(choice.click(root, "IronPlague", true) == ChoiceResult::stay);
    OA_CHECK(choice.click(root, "OK", false) == ChoiceResult::stay);
    OA_CHECK(choice.confirmation == prompt && choice.profiles.size() == 6);
    choice.answer(root, false);
    OA_CHECK(choice.confirmation.empty());
    OA_CHECK(choice.profiles.size() == 6);
    OA_CHECK(choice.player == "Ada" && caption(root, "PlayerName0") == "Ada");
    OA_CHECK(choice.click(root, "Delete", false) == ChoiceResult::stay);
    OA_CHECK(choice.confirmation == prompt);
    choice.answer(root, true);
    OA_CHECK(choice.confirmation.empty());
    OA_CHECK(choice.player.empty());
    OA_CHECK(choice.profiles.size() == 5);
    OA_CHECK(caption(root, "PlayerName0") == "Eva");
    OA_CHECK(choice.click(root, "PlayerName0", true) == ChoiceResult::accept);
    OA_CHECK(choice.accepted == "Eva");
    // A name typed in small letters goes to its place in the alphabet, as the list shows names.
    choice.click(root, "PlayerEditName", false);
    choice.key(root, 0x4000004a, {.shift = true});
    for (const char letter : std::string_view("kai"))
        choice.key(root, letter);
    OA_CHECK(choice.click(root, "OK", false) == ChoiceResult::accept);
    const std::vector<std::string> sorted{"Eva", "John", "Kai", "Kim", "Lin", "Max"};
    OA_CHECK(choice.profiles == sorted);
    choice.open(root, true, "kai", false, &words);
    OA_CHECK(choice.profiles == sorted && choice.selected() == "Kai");
    languages::translation_table_free(&words);
}

/// Loads a fresh installed tree for a pointer sequence.
Widget installed(const oa::AssetStore& store, const char* file) {
    const auto bytes = store.read(file);
    auto parsed = oa::formats::gui::parse(std::string(bytes.bytes.begin(), bytes.bytes.end()));
    OA_CHECK(parsed.ok() && parsed.value->roots.size() == 1);
    return parsed.ok() && !parsed.value->roots.empty() ? std::move(parsed.value->roots.front())
                                                       : Widget{};
}

using Action = ListPointer::Action;

/// Both campaign lists normally fit on screen. Use a single complete row for the
/// book list in overflow tests while keeping the installed slider and its children.
void overflow(Widget& root, Choice& choice) {
    for (auto& control : root.children)
        if (control.name.text == "CampaignList")
            control.height = 44;
    choice.profiles = {"Ada", "Eva", "John", "Kim", "Lin", "Max", "Nina", "Olga", "Pat", "Quin"};
    choice.open(root, true, "Ada", false);
}

/// A missing name template must not create a row with an empty hit area.
void missing_label(Widget root) {
    for (auto& list : root.children)
        for (auto& group : list.children)
            if (group.name.text == "ListNameTemplate")
                std::erase_if(group.children, [](const Widget& item) {
                    return item.name.text == "PlayerName";
                });
    Choice choice;
    choice.open(root, true, "Ada", false);
    OA_CHECK(caption(root, "PlayerEditName").empty());
    OA_CHECK(std::none_of(root.children.begin(), root.children.end(), [](const Widget& item) {
        return item.name.text == "PlayerName0";
    }));
}

/// The two sliders have independent tracks even if one loses its lower arrow.
void missing_arrow(Widget root) {
    Choice choice;
    overflow(root, choice);
    for (auto& list : root.children) {
        if (list.name.text != "PlayerList")
            continue;
        for (auto& slider : list.children)
            if (slider.name.text == "slider")
                std::erase_if(slider.children, [](const Widget& item) {
                    return item.name.text == "decbutton";
                });
        layout_list_slider(list);
    }
    const auto& damaged = find(find(root, "PlayerList"), "slider");
    OA_CHECK(!damaged.enabled && !damaged.hittable);
    OA_CHECK(find(damaged, "sbutton").y == 0);
    OA_CHECK(find(find(find(root, "CampaignList"), "slider"), "sbutton").y == 224);
}

/// Overlapping arrows leave no travel for the player list thumb.
void collapsed_track(Widget root) {
    Choice choice;
    overflow(root, choice);
    for (auto& list : root.children) {
        if (list.name.text != "PlayerList")
            continue;
        for (auto& slider : list.children)
            if (slider.name.text == "slider")
                for (auto& button : slider.children)
                    if (button.name.text == "decbutton")
                        button.y = 224;
        layout_list_slider(list);
    }
    const auto& damaged = find(find(root, "PlayerList"), "slider");
    OA_CHECK(!damaged.enabled && !damaged.hittable);
    OA_CHECK(find(damaged, "sbutton").y == 0);
    OA_CHECK(find(find(find(root, "CampaignList"), "slider"), "sbutton").y == 224);
}

void list_controls(Widget root) {
    Choice choice;
    overflow(root, choice);
    ListPointer pointer;
    KingdomsListBox rows{};
    auto event = [&](Action action, int x, int y) {
        OA_CHECK(pointer.handle(root, choice, rows, action, x, y));
    };
    for (const auto name : {"PlayerList", "CampaignList"}) {
        const bool players = std::string_view(name) == "PlayerList";
        const int x = players ? 302 : 494;
        auto list = [&]() -> const Widget& { return find(root, name); };
        auto slider = [&]() -> const Widget& { return find(list(), "slider"); };
        OA_CHECK(list().hittable == 1 && list().enabled == 1);
        OA_CHECK(list().first_row == 0 && list().last_row == (players ? 4 : 0));
        OA_CHECK(slider().enabled == 1 && slider().hittable == 1);
        OA_CHECK(slider().step == 1 && slider().maximum == (players ? 5 : 1));
        OA_CHECK(find(slider(), "incbutton").state == 2);
        OA_CHECK(find(slider(), "decbutton").state == 2);
        OA_CHECK(find(slider(), "sbutton").y == 224);
        event(Action::press, x, 299);
        OA_CHECK(list().first_row == 1);
        OA_CHECK(find(slider(), "decbutton").state == 1);
        OA_CHECK(find(slider(), "sbutton").y == (players ? 234 : 277));
        event(Action::move, 640, 320);
        OA_CHECK(list().first_row == 1);
        event(Action::release, x, 299);
        OA_CHECK(find(slider(), "decbutton").state == 2);
        event(Action::press, x, 223);
        OA_CHECK(list().first_row == 0);
        OA_CHECK(find(slider(), "incbutton").state == 1);
        event(Action::release, x, 223);
        OA_CHECK(find(slider(), "incbutton").state == 2);
        event(Action::press, x, 224);
        OA_CHECK(find(slider(), "sbutton").state == 1);
        event(Action::move, 640, 320);
        OA_CHECK(list().first_row == (players ? 5 : 1));
        OA_CHECK(find(slider(), "sbutton").y == 277);
        event(Action::release, 640, 320);
        OA_CHECK(find(slider(), "sbutton").state == 2);
        OA_CHECK(!pointer.handle(root, choice, rows, Action::move, x, 203));
        OA_CHECK(list().first_row == (players ? 5 : 1));
        event(Action::press, players ? 130 : 327, 203);
        OA_CHECK(pointer.row == (players ? "PlayerName5" : "IronPlague"));
        OA_CHECK(choice.click(root, pointer.row, false) == ChoiceResult::stay);
        OA_CHECK(list().selection == (players ? 5 : 1));
        OA_CHECK(choice.player == "Max");
        OA_CHECK(choice.iron != players);
        event(Action::press, x, 250);
        OA_CHECK(list().first_row == (players ? 4 : 0));
        event(Action::release, x, 250);
        OA_CHECK(slider().state == 2);
    }
    choice.key(root, 0x40000052);
    OA_CHECK(!choice.iron && find(root, "CampaignList").selection == 0);
    choice.key(root, 0x40000051);
    OA_CHECK(choice.iron && find(root, "CampaignList").first_row == 1);
    OA_CHECK(caption(root, "IronPlague") == "The Iron Plague");
    OA_CHECK(std::none_of(root.children.begin(), root.children.end(), [](const Widget& item) {
        return item.name.text == "BookOfDarien";
    }));
    OA_CHECK(find(root, "PlayerList").first_row == 4);
    event(Action::press, 297, 311);
    event(Action::release, 297, 311);
    OA_CHECK(choice.player == "Max");
    choice.key(root, 0x40000052);
    OA_CHECK(choice.player == "Lin" && choice.iron);
    OA_CHECK(find(root, "PlayerList").first_row == 4);
    event(Action::press, 136, 203);
    OA_CHECK(pointer.row == "PlayerName4");
    OA_CHECK(choice.click(root, pointer.row, false) == ChoiceResult::stay);
    // The bar gave the names the keyboard, and the row's press leaves it there.
    choice.key(root, 0x40000052);
    OA_CHECK(choice.player == "Kim" && find(root, "PlayerList").first_row == 3);
    for (int i = 0; i < 5; ++i)
        choice.key(root, 0x40000051);
    OA_CHECK(choice.player == "Pat" && find(root, "PlayerList").first_row == 4);
    OA_CHECK(find(root, "PlayerList").last_row == 8);
    OA_CHECK(find(root, "PlayerEditName").edit_text.text == "Pat");
    OA_CHECK(choice.iron);
    OA_CHECK(choice.click(root, "PlayerEditName", false) == ChoiceResult::stay);
    OA_CHECK(choice.player == "Pat" && find(root, "PlayerEditName").selection_end == 3);
    OA_CHECK(find(root, "PlayerEditName").selection_start == 3);
    choice.key(root, 0x4000004a, {.shift = true});
    choice.key(root, 'A');
    choice.key(root, 'b');
    choice.key(root, 0x40000050);
    OA_CHECK(find(root, "PlayerEditName").caret == 1);
    choice.key(root, 'x');
    choice.key(root, 0x4000004f);
    choice.key(root, 8);
    OA_CHECK(choice.player == "Ax" && find(root, "PlayerEditName").caret == 2);
    OA_CHECK(choice.click(root, "PlayerEditName", false) == ChoiceResult::stay);
    choice.key(root, 'T');
    OA_CHECK(choice.player == "AxT");
    OA_CHECK(choice.click(root, "Cancel", false) == ChoiceResult::cancel);
    OA_CHECK(!choice.to_menu);
}

/// Checks the recorded drag or track press against the selected list only.
template <class Case, class Change>
void recorded_pointer(
    const Case& test,
    std::span<const Change> changes,
    bool drag,
    Widget chooser,
    Widget parent,
    Widget page
) {
    const bool orders = std::string_view(test.name).starts_with("orders");
    const bool names = std::string_view(test.name).starts_with("players");
    auto& root = orders ? parent : chooser;
    Choice choice;
    KingdomsListBox rows{};
    if (orders) {
        // Align the guide with the recorded page origin in the centred dialog.
        for (auto& child : parent.children)
            if (child.name.text == "PanelPlacementGuide") {
                child.x = 112;
                child.y = 86;
            }
        OA_CHECK(fill_game_info(
            parent,
            std::move(page),
            rows,
            "A\nB\nC\nD\nE\nF\nG\nH\nI\nJ",
            {640, 480},
            [](void*, const Widget&, std::string&) {},
            nullptr
        ));
        OA_CHECK(info_list(parent) && info_list(parent)->x == 75 && info_list(parent)->y == 82);
    } else {
        overflow(root, choice);
    }
    auto target = [&]() -> const Widget& {
        return orders ? *info_list(parent) : find(root, names ? "PlayerList" : "CampaignList");
    };
    const auto& initial = find(target(), "slider");
    OA_CHECK(initial.maximum == test.box_maximum);
    OA_CHECK(initial.value == test.box_maximum);
    const int x = test.msg_data[2];
    const int y = test.msg_data[3];
    KingdomsSlider expected{};
    expected.window.state_index = 2;
    expected.value = test.box_maximum;
    KingdomsSButton thumb{};
    thumb.top = orders ? 103 : 224;
    thumb.state_index = drag ? 1 : 2;
    ListPointer pointer;
    if (drag)
        OA_CHECK(pointer.handle(root, choice, rows, Action::press, x, orders ? 114 : 235));
    const auto action = drag ? Action::move : Action::press;
    const bool handled = pointer.handle(root, choice, rows, action, x, y);
    OA_CHECK(static_cast<uint8_t>(handled) == test.result);
    for (const auto& change : changes.subspan(test.first_change, test.change_count)) {
        if (change.buffer == list_drag_thumb && change.offset < sizeof thumb)
            reinterpret_cast<uint8_t*>(&thumb)[change.offset] = change.value;
        else if (change.buffer == list_drag_box && change.offset < sizeof expected)
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    const auto& slider = find(target(), "slider");
    OA_CHECK(slider.maximum == test.box_maximum && slider.value == expected.value);
    OA_CHECK(slider.state == expected.window.state_index);
    OA_CHECK(slider.track_start == expected.track_start && slider.track_end == expected.track_end);
    OA_CHECK(target().first_row == test.box_maximum - expected.value);
    OA_CHECK(find(slider, "sbutton").y == thumb.top);
    OA_CHECK(find(slider, "sbutton").state == thumb.state_index);
    OA_CHECK(pointer.handle(root, choice, rows, Action::release, x, y));

    // Reopening at the same row must recover the recorded thumb position
    // from the viewport, even when the slider still holds its old value.
    auto reopened = target();
    for (auto& bar : reopened.children) {
        if (bar.kind != Kind::slider)
            continue;
        bar.maximum = 0;
        bar.value = 0;
        for (auto& button : bar.children)
            if (button.name.text == "sbutton")
                button.y = 0;
    }
    layout_list_slider(reopened);
    const auto& refreshed = find(reopened, "slider");
    OA_CHECK(refreshed.maximum == test.box_maximum && refreshed.value == expected.value);
    OA_CHECK(find(refreshed, "sbutton").y == thumb.top);
    if (orders) {
        OA_CHECK(rows.first_visible == test.box_maximum - expected.value);
        OA_CHECK(rows.last_visible == rows.first_visible + 5);
    } else {
        OA_CHECK(find(root, names ? "CampaignList" : "PlayerList").first_row == 0);
    }
}

/// Both kinds of hold repeat after the delay, and stop outside the control.
void held_slider(Widget root, bool arrow) {
    Choice choice;
    overflow(root, choice);
    ListPointer pointer;
    KingdomsListBox rows{};
    auto event = [&](Action action, int x, int y) {
        OA_CHECK(pointer.handle(root, choice, rows, action, x, y));
    };
    auto first = [&]() { return find(root, "PlayerList").first_row; };
    const int y = arrow ? 299 : 275;
    event(Action::press, 302, y);
    OA_CHECK(first() == 1);
    for (int i = 0; i < (arrow ? 30 : 31); ++i)
        event(Action::pulse, 302, y);
    OA_CHECK(first() == 1);
    event(Action::pulse, 302, y);
    OA_CHECK(first() == 2);
    event(Action::move, 640, 320);
    event(Action::pulse, 640, 320);
    OA_CHECK(first() == 2);
    event(Action::release, 640, 320);
    OA_CHECK(!pointer.handle(root, choice, rows, Action::pulse, 302, y));
    OA_CHECK(first() == 2);
    const auto& slider = find(find(root, "PlayerList"), "slider");
    OA_CHECK(slider.state == 2 && find(slider, "decbutton").state == 2);
    // An arrow clears the count when let go. A track held past the delay leaves it
    // due, so either way the next press on an arrow moves the list at once.
    const auto press = [&]() {
        event(Action::press, 302, 299);
        event(Action::release, 302, 299);
        return first();
    };
    OA_CHECK(press() == 3);
    // After a short press on the track the arrow's first press is a repeat that is
    // not due. It moves nothing and clears the count.
    overflow(root, choice);
    const auto tap = [&]() {
        event(Action::press, 302, 275);
        event(Action::pulse, 302, 275);
        event(Action::release, 302, 275);
    };
    tap();
    OA_CHECK(first() == 1);
    OA_CHECK(press() == 1);
    OA_CHECK(press() == 2);
    // The other list's bar has a count of its own, and a new box starts afresh.
    tap();
    event(Action::press, 494, 299);
    event(Action::release, 494, 299);
    OA_CHECK(find(root, "CampaignList").first_row == 1);
    overflow(root, choice);
    OA_CHECK(first() == 0 && press() == 1);
    // Recorded from the original, with the track and then the arrow held equally long:
    // the arrow moves the list at 0.6 seconds but not at 0.5, the track pages again at 1.2 but not at 1.
    oa::kingdoms::ui::gui::panel::HeldPulses pulses;
    for (const uint32_t frames : {30U, 60U, 90U, 120U}) {
        for (const uint32_t held : {300U, 500U, 600U, 1000U, 1200U}) {
            const auto hold = [&](int at) {
                (void)pulses.due(7000);
                event(Action::press, 302, at);
                for (uint32_t frame = 1; frame * 1000 <= held * frames; ++frame) {
                    const uint32_t now = 7000 + frame * 1000 / frames;
                    for (auto due = pulses.due(now); due != 0; --due)
                        event(Action::pulse, 302, at);
                }
                event(Action::release, 302, at);
                return first();
            };
            overflow(root, choice);
            const auto paged = hold(275);
            OA_CHECK((paged > 1) == (held >= 1200));
            OA_CHECK((hold(299) > paged) == (held >= 600));
        }
    }
    OA_CHECK(pulses.due(60000) == 2);
}

/// The ordinary guide moves the entire slider, including all three repeated child names.
void information_controls(Widget parent, Widget page) {
    Choice choice;
    ListPointer pointer;
    KingdomsListBox rows{};
    OA_CHECK(fill_game_info(
        parent,
        std::move(page),
        rows,
        "A\nB\nC\nD\nE\nF\nG\nH\nI\nJ",
        {640, 480},
        [](void*, const Widget&, std::string&) {},
        nullptr
    ));
    auto event = [&](Action action, int x, int y) {
        OA_CHECK(pointer.handle(parent, choice, rows, action, x, y));
    };
    const auto* list = info_list(parent);
    OA_CHECK(list && list->x == 101 && list->y == 168);
    if (!list)
        return;
    const auto& slider = find(*list, "slider");
    OA_CHECK(slider.x == 391 && slider.y == 168 && slider.value == 4);
    OA_CHECK(find(slider, "sbutton").y == 189);
    event(Action::press, 397, 268);
    OA_CHECK(list->first_row == 1 && rows.first_visible == 1);
    OA_CHECK(find(slider, "decbutton").state == 1);
    event(Action::release, 397, 268);
    OA_CHECK(find(slider, "decbutton").state == 2);
    event(Action::press, 397, 168);
    OA_CHECK(list->first_row == 0 && rows.first_visible == 0);
    OA_CHECK(find(slider, "incbutton").state == 1);
    event(Action::release, 397, 168);
    OA_CHECK(find(slider, "incbutton").state == 2);
    event(Action::press, 101, 188);
    OA_CHECK(rows.selection == 1 && list->selection == 1 && rows.hide_selection == 1);
    event(Action::press, 397, 200);
    event(Action::move, 0, 330);
    OA_CHECK(find(slider, "sbutton").y == 246);
    OA_CHECK(rows.first_visible == 4 && rows.last_visible == 9);
    event(Action::release, 0, 330);
    OA_CHECK(!pointer.handle(parent, choice, rows, Action::move, 397, 180));
}

/// For an odd-height thumb the bottom row must stay put across a refresh.
void odd_thumb(Widget root) {
    Choice choice;
    overflow(root, choice);
    for (auto& list : root.children)
        if (list.name.text == "PlayerList")
            for (auto& bar : list.children)
                for (auto& button : bar.children)
                    if (button.name.text == "sbutton")
                        button.height = 23;
    OA_CHECK(find(find(find(root, "PlayerList"), "slider"), "sbutton").height == 23);
    ListPointer pointer;
    KingdomsListBox rows{};
    OA_CHECK(pointer.handle(root, choice, rows, Action::press, 302, 235));
    OA_CHECK(pointer.handle(root, choice, rows, Action::move, 640, 320));
    OA_CHECK(pointer.handle(root, choice, rows, Action::release, 640, 320));
    const auto top = [&]() { return find(find(find(root, "PlayerList"), "slider"), "sbutton").y; };
    const auto dragged = top();
    OA_CHECK(find(root, "PlayerList").first_row == 5);
    OA_CHECK(choice.click(root, "PlayerName5", false) == ChoiceResult::stay);
    OA_CHECK(find(root, "PlayerList").first_row == 5 && top() == dragged);
}

/// The installation without the second dialog still lists the missing campaign.
void base_only(Widget root) {
    Choice choice;
    choice.open(root, false, "", false);
    OA_CHECK(find(root, "PlayerList").width == 180);
    OA_CHECK(find(root, "CampaignList").x == 327 && find(root, "CampaignList").width == 180);
    OA_CHECK(find(find(root, "PlayerList"), "slider").x == 290);
    OA_CHECK(find(find(root, "CampaignList"), "slider").x == 482);
    OA_CHECK(find(find(root, "CampaignList"), "slider").enabled == 0);
    OA_CHECK(find(root, "IronPlague").x == 333 && find(root, "IronPlague").width == 150);
    OA_CHECK(caption(root, "IronPlague") == "The Iron Plague (not installed)");
    OA_CHECK(find(root, "IronPlague").enabled == 0);
    choice.key(root, 'T');
    KingdomsListBox rows{};
    ListPointer pointer;
    OA_CHECK(pointer.handle(root, choice, rows, Action::press, 494, 275));
    OA_CHECK(!pointer.handle(root, choice, rows, Action::pulse, 494, 275));
    OA_CHECK(find(root, "CampaignList").first_row == 0);
    OA_CHECK(pointer.handle(root, choice, rows, Action::press, 333, 225));
    OA_CHECK(pointer.row.empty());
    OA_CHECK(!choice.iron && choice.player == "T");
    // With one book Tab goes between the name and the players, either way round.
    choice.profiles = {"Ada", "Bob"};
    choice.click(root, "PlayerEditName", false);
    for (const bool back : {false, true}) {
        const auto before = choice.player;
        choice.key(root, 9, {.shift = back});
        choice.key(root, back ? 0x40000052 : 0x40000051);
        OA_CHECK(choice.player != before && choice.player == (back ? "Ada" : "Bob"));
        choice.key(root, 9, {.shift = back});
        choice.key(root, 'c');
        OA_CHECK(choice.player == (back ? "Adac" : "Bobc"));
    }
    OA_CHECK(choice.click(root, "Cancel", false) == ChoiceResult::cancel);
    OA_CHECK(choice.to_menu);
}

} // namespace

int main() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("the campaign dialog"));
    store.discover(oa::kingdoms_discovery_plan());
    const auto bytes = store.read("guis/playercampaigndialogue.gui");
    const auto decoded =
        oa::formats::gui::parse(std::string(bytes.bytes.begin(), bytes.bytes.end()));
    OA_CHECK(decoded.ok() && decoded.value->roots.size() == 1);
    if (decoded.ok() && !decoded.value->roots.empty()) {
        const auto& root = decoded.value->roots.front();
        check_templates(root);
        check_absent(root);
        check_names(root);
        check_selection(root);
        name_keys(root);
        check_delete(root, store, "english", "Are you sure you want to delete the player 'Ada'?");
        check_delete(
            root, store, "french", "D\xe9sirez-vous vraiment supprimer le h\xe9ros 'Ada' ?"
        );
        short_rows(root);
        row_limits(root);
        book_rows(root);
        missing_book_label(root, true);
        missing_book_label(root, false);
        missing_label(root);
        missing_arrow(root);
        collapsed_track(root);
        list_controls(root);
        odd_thumb(root);
        held_slider(root, false);
        held_slider(root, true);
        base_only(installed(store, "guis/playerdialogue.gui"));
        const auto parent = installed(store, "guis/gameinformation.gui");
        const auto page = installed(store, "guis/gameinfobriefing.gui");
        information_controls(parent, page);
        for (const auto& test : list_drag_cases)
            recorded_pointer(
                test, std::span<const ListDragChange>(list_drag_changes), true, root, parent, page
            );
        for (const auto& test : list_page_cases)
            recorded_pointer(
                test, std::span<const ListPageChange>(list_page_changes), false, root, parent, page
            );
    }
    return oa::test::check_exit_status();
}
