// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The paused mission briefing and the scrolling game information page.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"

#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_campaign {

#pragma pack(push, 1)

/// The paused dialog advances one line for each label it fills.
struct BriefingDialog {
    frontend::screens::HelpDialog dialog{};
    uint32_t line{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(BriefingDialog, 0xa5);
OA_ASSERT_OFFSET(BriefingDialog, dialog, 0);
OA_ASSERT_OFFSET(BriefingDialog, line, 0xa1);

/// Fills a numbered label. A missing label leaves the line number unchanged.
///
/// @param[in,out] dialog counter for this briefing
/// @param[in,out] root controls of this briefing
/// @param text single line
/// @param heading whether to centre the line
/// @return whether the named label was present
bool briefing_line(
    BriefingDialog& dialog, oa::formats::gui::Widget& root, std::string_view text, bool heading
);

/// Wraps a mutable copy of the orders using the supplied label's width and font.
using WrapOrders = void (*)(void*, const oa::formats::gui::Widget&, std::string&);

/// Pauses play, fills the numbered labels and centres the briefing in the play area.
///
/// @param[in,out] root parsed briefing screen
/// @param[in,out] game running match
/// @param[out] held set while the briefing holds the pause
/// @param mission_kind active mission kind, with a chapter for campaign missions
/// @param page zero-based mission number
/// @param chapter chapter heading in the current language, without a number
/// @param title mission title in the current language
/// @param orders mission text, a null view for missing text
/// @param display dimensions of the active game view in pixels
/// @param wrap wraps the text to Line2
/// @param context drawing services
void fill_briefing(
    oa::formats::gui::Widget& root,
    KingdomsGame& game,
    uint8_t& held,
    int32_t mission_kind,
    int32_t page,
    std::string_view chapter,
    std::string_view title,
    std::string_view orders,
    frontend::profiles::ViewSize display,
    WrapOrders wrap,
    void* context
);

/// Sets the pause bit without disturbing the other match flags.
///
/// @param[in,out] game running match
/// @param[out] held set while the briefing owns a pause
void pause_briefing(KingdomsGame& game, uint8_t& held);

/// Releases the pause held by the briefing.
///
/// @param[in,out] game running match
/// @param[in,out] held whether the briefing owns a pause
void dismiss_briefing(KingdomsGame& game, uint8_t& held);

/// Attaches the briefing to the parent guide, fills the list and selects the first row.
///
/// @param[in,out] parent game information dialog
/// @param page new briefing page with its list and row template
/// @param[out] rows list state, retained by the dialog
/// @param orders mission text, a null view for missing text
/// @param display dimensions of the active game view in pixels
/// @param wrap wraps the text to BriefingText
/// @param context drawing services
/// @return false for a missing guide or incomplete page
[[nodiscard]] bool fill_game_info(
    oa::formats::gui::Widget& parent,
    oa::formats::gui::Widget page,
    KingdomsListBox& rows,
    std::string_view orders,
    frontend::profiles::ViewSize display,
    WrapOrders wrap,
    void* context
);

/// Finds the briefing list inside the active information page.
///
/// @param[in,out] parent game information dialog
/// @return the list, or null when the current page has none
[[nodiscard]] oa::formats::gui::Widget* info_list(oa::formats::gui::Widget& parent);

/// Shows full lines starting at the requested row, stopping at the last page.
///
/// @param[in,out] parent game information dialog
/// @param first_row requested top line, counted from zero
/// @param[in,out] rows list state for this page
void scroll_game_info(oa::formats::gui::Widget& parent, int32_t first_row, KingdomsListBox& rows);

} // namespace oa::kingdoms::ui::screens_campaign
