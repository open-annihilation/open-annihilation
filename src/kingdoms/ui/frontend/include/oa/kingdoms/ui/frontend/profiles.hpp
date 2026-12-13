// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map chooser, player profiles, and the campaign book.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/data/tdf/reader.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"

#include <span>
#include <sstream>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::frontend::profiles {

namespace reader = data::tdf::reader;

#pragma pack(push, 1)

/// A click notification and, for a dialog, the word that carries its choice.
struct Click {
    messages::ControlClick control{};
    oa_ref32 choice{};
};

struct PlayerCampaign {
    oa_ref32 player{};
    oa_ref32 campaign{};
};

/// Links are slots in the campaign owner's table, including the sentinel.
struct PageLinks {
    oa_ref32 next{};
    oa_ref32 previous{};
};

/// A named list. A profile selects a book, and a book selects a mission.
struct PageCursor {
    KingdomsStringObject name{};
    uint8_t list_header[4]{};
    oa_ref32 sentinel{};
    uint32_t count{};
    oa_ref32 current{};
};

using PlayerProfile = PageCursor;

struct BookNode {
    PageLinks links{};
    PageCursor book{};
};

struct MissionNode {
    PageLinks links{};
    KingdomsStringObject name{};
};

/// The chooser's two lists grow together as maps are added.
struct MapList {
    uint8_t lead{};
    uint8_t padding[3]{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 capacity{};
};

struct MapChooser {
    KingdomsDialog dialog{};
    uint8_t dialog_fields[0x28]{};
    uint8_t template_stream[0x90]{}; ///< stream contents live in MapStorage
    oa_ref32 selected{};
    oa_ref32 original{};
    uint8_t view_only{};
    MapList names{};
    MapList files{};
};

struct ViewSize {
    int32_t width{};
    int32_t height{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(Click, 12);
OA_ASSERT_OFFSET(Click, control, 0);
OA_ASSERT_OFFSET(Click, choice, 8);
OA_ASSERT_SIZE(PlayerCampaign, 8);
OA_ASSERT_OFFSET(PlayerCampaign, player, 0);
OA_ASSERT_OFFSET(PlayerCampaign, campaign, 4);
OA_ASSERT_SIZE(PageLinks, 8);
OA_ASSERT_OFFSET(PageLinks, next, 0);
OA_ASSERT_OFFSET(PageLinks, previous, 4);
OA_ASSERT_SIZE(PageCursor, 0x20);
OA_ASSERT_OFFSET(PageCursor, name, 0);
OA_ASSERT_OFFSET(PageCursor, list_header, 0x10);
OA_ASSERT_OFFSET(PageCursor, sentinel, 0x14);
OA_ASSERT_OFFSET(PageCursor, count, 0x18);
OA_ASSERT_OFFSET(PageCursor, current, 0x1c);
OA_ASSERT_SIZE(BookNode, 0x28);
OA_ASSERT_OFFSET(BookNode, links, 0);
OA_ASSERT_OFFSET(BookNode, book, 8);
OA_ASSERT_SIZE(MissionNode, 0x18);
OA_ASSERT_OFFSET(MissionNode, links, 0);
OA_ASSERT_OFFSET(MissionNode, name, 8);
OA_ASSERT_SIZE(MapList, 0x10);
OA_ASSERT_OFFSET(MapList, lead, 0);
OA_ASSERT_OFFSET(MapList, padding, 1);
OA_ASSERT_OFFSET(MapList, begin, 4);
OA_ASSERT_OFFSET(MapList, end, 8);
OA_ASSERT_OFFSET(MapList, capacity, 12);
OA_ASSERT_SIZE(MapChooser, 0x15a);
OA_ASSERT_OFFSET(MapChooser, dialog, 0);
OA_ASSERT_OFFSET(MapChooser, dialog_fields, 0x79);
OA_ASSERT_OFFSET(MapChooser, template_stream, 0xa1);
OA_ASSERT_OFFSET(MapChooser, selected, 0x131);
OA_ASSERT_OFFSET(MapChooser, original, 0x135);
OA_ASSERT_OFFSET(MapChooser, view_only, 0x139);
OA_ASSERT_OFFSET(MapChooser, names, 0x13a);
OA_ASSERT_OFFSET(MapChooser, files, 0x14a);
OA_ASSERT_SIZE(ViewSize, 8);
OA_ASSERT_OFFSET(ViewSize, width, 0);
OA_ASSERT_OFFSET(ViewSize, height, 4);

/// The profile owner supplies the two node tables, including their sentinels.
struct ProfileNodes {
    std::span<BookNode> books{};
    std::span<const MissionNode> missions{};
};

/// Storage bound to two distinct string slots by the screen owner.
struct MapStorage {
    oa_ref32 selected_slot{};
    oa_ref32 initial_map_slot{};
    std::string selected{};
    std::string original{};
    std::stringstream lines{};
};

/// Widget services. Each call is required on the path that uses it.
struct WindowHooks {
    void* context{};
    /// Resolves a live sender slot to its window.
    KingdomsWindow& (*window)(void*, oa_ref32){};
    /// Tests the sender's exact name.
    bool (*named)(void*, const KingdomsWindow&, const char*){};
    /// Searches children in order, with an optional class filter. May return null.
    KingdomsWindow* (*find)(void*, KingdomsWindow&, const char*, const char*){};
    /// Tests the actual widget type before using its larger record.
    bool (*is_type)(void*, const KingdomsWindow&, int32_t){};
    /// Moves the window and its children, clamping to the parent.
    void (*move)(void*, KingdomsWindow&, int32_t, int32_t){};
    /// Resolves characters for a nonzero string slot.
    const char* (*characters)(void*, oa_ref32){};
    /// Finds a top-level panel, or null when absent.
    KingdomsWindow* (*panel)(void*, const char*, const char*){};
    /// Creates the main panel, loads its file and shows its initial page.
    void (*main_menu)(void*, const char*, int32_t){};
};

/// Map controls. An unset call ends the program when reached.
struct MapHooks {
    void* context{};
    /// Builds the base dialog with its three option bytes.
    void (*construct)(void*, MapChooser&, uint8_t, uint8_t, uint8_t){};
    /// Loads the dialog's controls from its file.
    void (*load)(void*, MapChooser&, const char*){};
    /// Adds a map image to the static control.
    void (*wrap)(void*, KingdomsWindow&){};
    /// Writes the row template to the chooser's stream.
    void (*write_template)(void*, std::ostream&, KingdomsGroupBox&){};
    /// Clears all information rows while keeping the slider.
    void (*clear)(void*, KingdomsListBox&){};
    /// Populates the map list after the row template has closed.
    void (*fill)(void*, MapChooser&, MapStorage&){};
};

/// A nested acquisition returns the same interface until the last release.
struct InterfaceHooks {
    void* context{};
    /// Acquires the interface for this thread. Required.
    KingdomsUi& (*acquire)(void*){};
    /// Releases one acquisition. Required.
    void (*release)(void*){};
};

enum class DeleteAction { player, player_campaign };

/// Player controls and account actions. All calls are required when reached.
struct PlayerHooks {
    void* context{};
    /// Finds the selected child row by index, or null when missing.
    KingdomsWindow* (*item)(void*, KingdomsListBox&, int32_t){};
    /// Copies the label's ordinary text while the interface is held.
    std::string (*label)(void*, KingdomsUi&, oa_ref32, int32_t){};
    /// Replaces the edit text and updates selection, caret and visible range.
    void (*set_text)(void*, KingdomsSingleEdit&, const char*){};
    /// Sets a state only if the button has it.
    void (*set_state)(void*, KingdomsButton&, int32_t){};
    /// Delivers the sender and player name to the book panel synchronously.
    void (*notify)(void*, KingdomsWindow&, KingdomsWindow&, const char*){};
    /// Submits both names. The result byte decides whether the dialog closes.
    uint8_t (*submit)(void*, KingdomsWindow&, const char*, const char*){};
    /// Detaches the panel before destruction.
    void (*detach)(void*, KingdomsWindow&){};
    /// Destroys the detached panel and releases it when requested.
    void (*destroy)(void*, KingdomsWindow&, int32_t){};
    /// Returns the translated text for a key.
    const char* (*message)(void*, const char*){};
    /// Opens the confirmation box with the dialog's delete callback.
    void (*confirm)(void*, const char*, int32_t, DeleteAction){};
    WindowHooks windows{};
    InterfaceHooks interface{};
};

/// Campaign state and calls. An unset call ends the program when reached.
struct BookHooks {
    void* context{};
    /// Resolves both names in a campaign dialog notification.
    PlayerCampaign (*choice)(void*, oa_ref32){};
    /// Reports whether player selection also offers a campaign.
    bool (*multiple)(void*, const PlayerProfile&){};
    /// Opens the player-only dialog.
    void (*choose_player)(void*){};
    /// Opens the combined dialog at the given player and campaign.
    void (*choose_campaign)(void*, const char*, const char*){};
    /// Opens saved games in campaign mode.
    void (*saved_games)(void*, int32_t){};
    /// The profile owner supplies writable storage for a nonempty account, detaching it if shared.
    char* (*writable_characters)(void*, KingdomsStringObject&){};
    /// Tests whether the requested key is held.
    bool (*key_down)(void*, int32_t){};
    /// Restores the menu display before preparing a new session.
    void (*restore_display)(void*){};
    /// Applies the campaign name to the armed session.
    void (*set_campaign)(void*, reader::SessionMarker*, const char*){};
    /// Applies the mission name to the same session.
    void (*set_mission)(void*, reader::SessionMarker*, const char*){};
    /// Finishes setting up the mission with the given option.
    void (*setup)(void*, reader::SessionMarker*, int32_t){};
    /// Starts the session. Only the returned byte decides success.
    uint8_t (*start)(void*, reader::SessionMarker*){};
    /// Switches to the playing phase.
    void (*phase)(void*, int32_t){};
    WindowHooks windows{};
    reader::BookLoadHooks load{};
};

/// Cursor and drawing services. An unset call ends the program when reached.
struct CursorHooks {
    void* context{};
    /// Acquires the active drawing backend.
    KingdomsDrawPrefix& (*acquire)(void*){};
    /// Returns the backend's current drawing flag.
    uint8_t (*drawing)(void*, KingdomsDrawPrefix&){};
    /// Begins a frame on an idle backend.
    void (*begin)(void*, KingdomsDrawPrefix&){};
    /// Saves the current drawing mode.
    void (*push)(void*, KingdomsDrawPrefix&){};
    /// Selects the menu mode.
    void (*mode)(void*, KingdomsDrawPrefix&, int32_t){};
    /// Reads the full active cursor index.
    int32_t (*cursor)(void*, KingdomsUi&){};
    /// Shows the selected cursor.
    void (*select)(void*, oa_ref32){};
    /// Saves the open panel count before drawing.
    void (*snapshot)(void*){};
    /// Draws the interface if it has panels.
    void (*paint)(void*, KingdomsUi&){};
    /// Restores the drawing mode.
    void (*pop)(void*, KingdomsDrawPrefix&){};
    /// Ends the frame started here.
    void (*end)(void*, KingdomsDrawPrefix&){};
    /// Releases the backend.
    void (*release)(void*){};
    InterfaceHooks interface{};
};

/// Opens the chooser or viewer and saves a separate map name for cancellation.
///
/// @param[out] chooser screen to initialise
/// @param[in,out] storage map names and row template owned by this screen
/// @param map_name current mission name
/// @param mode low byte selects the viewer when nonzero
/// @param windows widget services
/// @param hooks map services
/// @return the initialised chooser
MapChooser& ui_open_map_chooser(
    MapChooser& chooser,
    MapStorage& storage,
    std::string_view map_name,
    uint32_t mode,
    const WindowHooks& windows,
    const MapHooks& hooks
);

/// Advances one page, stopping on the last when the sentinel is reached.
///
/// @param[in,out] cursor selected page
/// @param pages missions indexed by page slot
/// @return true when a new page was selected
bool ui_next_campaign_page(PageCursor& cursor, std::span<const MissionNode> pages);

/// Steps back unless the first page is already selected.
///
/// @param[in,out] cursor selected page
/// @param pages missions indexed by page slot
/// @return true when a preceding page was selected
bool ui_previous_campaign_page(PageCursor& cursor, std::span<const MissionNode> pages);

/// Forwards a player choice to the open book, if any.
///
/// @param[in,out] dialog sending player dialog
/// @param name selected player
/// @param hooks player services
void ui_notify_player_choice(KingdomsWindow& dialog, const char* name, const PlayerHooks& hooks);

/// Handles player selection, cancellation and delete requests.
///
/// @param[in,out] dialog player dialog
/// @param click sender and click kind
/// @param profile current player and selected book
/// @param hooks player services
void ui_confirm_delete_profile(
    KingdomsWindow& dialog,
    const Click& click,
    const PlayerProfile& profile,
    const PlayerHooks& hooks
);

/// Enables OK for a nonempty edit or a nonempty player list.
///
/// @param[in,out] dialog player dialog containing the three controls
/// @param hooks player services
void ui_rename_player(KingdomsWindow& dialog, const PlayerHooks& hooks);

/// Submits a player and campaign on OK or a double click on either list.
///
/// @param[in,out] dialog combined dialog
/// @param click sender and click kind
/// @param profile current player and selected book
/// @param hooks player services
void ui_handle_player_profile_clicks(
    KingdomsWindow& dialog,
    const Click& click,
    const PlayerProfile& profile,
    const PlayerHooks& hooks
);

/// Changes players, turns pages or launches the selected mission.
///
/// @param[in,out] screen campaign book panel
/// @param[in,out] window book load and chapter display receiver
/// @param[in,out] profile selected book and player name, cleared on Previous
/// @param game current match phase
/// @param click sender and optional dialog selection
/// @param nodes books and missions indexed by their slots
/// @param hooks campaign services
/// @quirk Holding Shift on takx25_dh starts the alternate chapter.
void ui_handle_campaign_book_clicks(
    KingdomsWindow& screen,
    reader::BookWindow& window,
    PlayerProfile& profile,
    const KingdomsGame& game,
    const Click& click,
    ProfileNodes nodes,
    const BookHooks& hooks
);

/// Centres a widget in a rectangle, rounding half pixels towards zero.
///
/// @param[in,out] widget window to move
/// @param left left edge in pixels
/// @param top top edge in pixels
/// @param right right edge in pixels
/// @param bottom bottom edge in pixels
/// @param hooks window services
void ui_center_widget(
    KingdomsWindow& widget,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    const WindowHooks& hooks
);

/// Centres a widget on the full game view.
///
/// @param[in,out] widget window to move
/// @param view game view dimensions in pixels
/// @param hooks window services
void ui_center_in_view(KingdomsWindow& widget, ViewSize view, const WindowHooks& hooks);

/// Centres a widget in the remaining area after reserving the side and bottom bars.
///
/// @param[in,out] widget window to move
/// @param display display dimensions in pixels
/// @param hooks window services
void ui_center_in_play_area(KingdomsWindow& widget, ViewSize display, const WindowHooks& hooks);

/// Saves the cursor and shows another, drawing a frame only when idle.
///
/// @param[out] cursor saved cursor index
/// @param cursors the game's cursors
/// @param index cursor slot
/// @param hooks interface, drawing and cursor services
/// @return the saved cursor
int32_t& ui_hold_cursor(
    int32_t& cursor, std::span<const oa_ref32> cursors, uint32_t index, const CursorHooks& hooks
);

/// Lists the remaining profile routines.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::frontend::profiles
