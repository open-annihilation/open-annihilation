// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu clips on a side button, the side movie after a mission is chosen, and
// the colour tables released when the display shuts down.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::media::video {

/// How many clip slots a menu button holds.
inline constexpr int menu_clip_slots = 8;

/// Bytes of one clip slot: a movie player through its spare word.
inline constexpr std::size_t menu_clip_bytes = 0x18;

/// Bytes of the menu button that holds the clips.
inline constexpr std::size_t menu_clip_button_bytes = 0x14e;

/// Bytes carried after the last clip. Opening the clips does not read them.
inline constexpr std::size_t menu_clip_tail_bytes =
    menu_clip_button_bytes - OA_KINGDOMS_WINDOW_BYTES - menu_clip_slots * menu_clip_bytes;

/// Bit of DisplayTables::colour_flags that releases the blend table.
inline constexpr uint32_t colour_table_alpha = 1u;

/// Bit of DisplayTables::colour_flags that releases the darkening table.
inline constexpr uint32_t colour_table_shade = 2u;

/// Bit of DisplayTables::colour_flags that releases the brightening table.
inline constexpr uint32_t colour_table_light = 4u;

/// Bit of DisplayTables::colour_flags that releases the gray table.
inline constexpr uint32_t colour_table_gray = 8u;

/// Bit of DisplayTables::colour_flags that releases the underwater table.
inline constexpr uint32_t colour_table_blue = 16u;

#pragma pack(push, 1)

/// One menu clip occupies the first 0x18 bytes of KingdomsMoviePlayer.
///
/// The open stores the button's left in locked and its top in lock_arg.
/// There is no result word: the next clip begins immediately after spare.
struct MenuClip {
    oa_ref32 bink{};    ///< opened movie, or 0 when none is open
    oa_ref32 pixels{};  ///< frame buffer, or 0
    int32_t surface{};  ///< renderer surface, or 0
    oa_ref32 locked{};  ///< clip origin x, stored from the button's left
    int32_t lock_arg{}; ///< clip origin y, stored from the button's top
    int32_t spare{};    ///< stored -1 by the open
};

/// A menu button that holds eight movie clips.
///
/// The window comes first. The eight clips follow it. Opening a side's clips
/// fills indexes 4 through 7. The bytes after the eighth clip are carried
/// with the button; opening the clips does not read them.
struct MenuClipButton {
    KingdomsWindow window{};
    MenuClip clips[menu_clip_slots]{};
    /// Carried with the button. Opening the clips does not read it.
    uint8_t block_after_clips[menu_clip_tail_bytes]{};
};

/// The end-of-mission button through the number used to start the side movie.
struct SideMovieButton {
    KingdomsWindow window{};
    /// Carried with the button. Mission selection leaves these bytes alone.
    uint8_t block_after_window[0x20]{};
    int32_t mission_number{}; ///< first mission to select
};

#pragma pack(pop)

OA_ASSERT_SIZE(MenuClip, menu_clip_bytes);
OA_ASSERT_OFFSET(MenuClip, bink, 0x0);
OA_ASSERT_OFFSET(MenuClip, pixels, 0x4);
OA_ASSERT_OFFSET(MenuClip, surface, 0x8);
OA_ASSERT_OFFSET(MenuClip, locked, 0xc);
OA_ASSERT_OFFSET(MenuClip, lock_arg, 0x10);
OA_ASSERT_OFFSET(MenuClip, spare, 0x14);
OA_ASSERT_SIZE(MenuClipButton, menu_clip_button_bytes);
OA_ASSERT_OFFSET(MenuClipButton, window, 0x0);
OA_ASSERT_OFFSET(MenuClipButton, clips, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_OFFSET(MenuClipButton, block_after_clips, 0x139);

OA_ASSERT_SIZE(SideMovieButton, 0x9d);
OA_ASSERT_OFFSET(SideMovieButton, window, 0x0);
OA_ASSERT_OFFSET(SideMovieButton, block_after_window, 0x79);
OA_ASSERT_OFFSET(SideMovieButton, mission_number, 0x99);

#pragma pack(push, 1)

/// Display fields through the file search. Each reference belongs to its
/// owning store. Shutdown leaves the table references and flags in place.
/// The intervening blocks are carried unchanged.
struct DisplayTables {
    uint32_t startup_words[3]{};
    uint8_t reserved_before_alpha[0x18]{};
    oa_ref32 alpha{}; ///< blend table, 65536 bytes
    oa_ref32 shade{}; ///< darkening table, 8192 bytes
    oa_ref32 light{}; ///< brightening table, 8192 bytes
    oa_ref32 gray{};  ///< gray table, 256 bytes
    oa_ref32 blue{};  ///< underwater table, 256 bytes
    uint32_t width{};
    uint32_t height{};
    uint32_t surface_ready{};
    uint32_t reserved_before_scale{};
    uint32_t time_scale{};
    uint32_t mouse_trails{};
    uint32_t colour_flags{}; ///< colour_table_alpha through colour_table_blue
    uint32_t key_capacity{};
    uint8_t key_ring[0x78]{};
    uint32_t key_read{};
    uint32_t key_write{};
    uint32_t mouse_capacity{};
    oa_ref32 mouse_events{};
    uint32_t mouse_read{};
    uint32_t mouse_write{};
    present::core::CursorSample mouse{};
    uint32_t hide_count{};
    oa_ref32 cursor{};
    int32_t cursor_x{};
    int32_t cursor_y{};
    oa_ref32 saved_cursor[3]{};
    uint32_t cursor_thread{};
    uint32_t cursor_started{};
    uint32_t cursor_enabled{};
    uint32_t stop_cursor{};
    uint32_t elapsed_ms{};
    uint32_t last_ms{};
    uint32_t frames{};
    uint32_t frame_rate{};
    int32_t clip_left{};
    int32_t clip_top{};
    int32_t clip_right{};
    int32_t clip_bottom{};
    uint32_t view_width{};
    uint32_t view_height{};
    uint16_t view_flags{};
    uint8_t reserved_before_caption[0x10]{};
    char caption[128]{};
    uint32_t palette[256]{};
    float palette_scale{};
    oa_ref32 mounted_files{}; ///< file search cleared by the file service
};

#pragma pack(pop)

OA_ASSERT_SIZE(DisplayTables, 0x5ee);
OA_ASSERT_OFFSET(DisplayTables, startup_words, 0x0);
OA_ASSERT_OFFSET(DisplayTables, reserved_before_alpha, 0xc);
OA_ASSERT_OFFSET(DisplayTables, alpha, 0x24);
OA_ASSERT_OFFSET(DisplayTables, shade, 0x28);
OA_ASSERT_OFFSET(DisplayTables, light, 0x2c);
OA_ASSERT_OFFSET(DisplayTables, gray, 0x30);
OA_ASSERT_OFFSET(DisplayTables, blue, 0x34);
OA_ASSERT_OFFSET(DisplayTables, width, 0x38);
OA_ASSERT_OFFSET(DisplayTables, height, 0x3c);
OA_ASSERT_OFFSET(DisplayTables, surface_ready, 0x40);
OA_ASSERT_OFFSET(DisplayTables, reserved_before_scale, 0x44);
OA_ASSERT_OFFSET(DisplayTables, time_scale, 0x48);
OA_ASSERT_OFFSET(DisplayTables, mouse_trails, 0x4c);
OA_ASSERT_OFFSET(DisplayTables, colour_flags, 0x50);
OA_ASSERT_OFFSET(DisplayTables, key_capacity, 0x54);
OA_ASSERT_OFFSET(DisplayTables, key_ring, 0x58);
OA_ASSERT_OFFSET(DisplayTables, key_read, 0xd0);
OA_ASSERT_OFFSET(DisplayTables, key_write, 0xd4);
OA_ASSERT_OFFSET(DisplayTables, mouse_capacity, 0xd8);
OA_ASSERT_OFFSET(DisplayTables, mouse_events, 0xdc);
OA_ASSERT_OFFSET(DisplayTables, mouse_read, 0xe0);
OA_ASSERT_OFFSET(DisplayTables, mouse_write, 0xe4);
OA_ASSERT_OFFSET(DisplayTables, mouse, 0xe8);
OA_ASSERT_OFFSET(DisplayTables, hide_count, 0x100);
OA_ASSERT_OFFSET(DisplayTables, cursor, 0x104);
OA_ASSERT_OFFSET(DisplayTables, cursor_x, 0x108);
OA_ASSERT_OFFSET(DisplayTables, cursor_y, 0x10c);
OA_ASSERT_OFFSET(DisplayTables, saved_cursor, 0x110);
OA_ASSERT_OFFSET(DisplayTables, cursor_thread, 0x11c);
OA_ASSERT_OFFSET(DisplayTables, cursor_started, 0x120);
OA_ASSERT_OFFSET(DisplayTables, cursor_enabled, 0x124);
OA_ASSERT_OFFSET(DisplayTables, stop_cursor, 0x128);
OA_ASSERT_OFFSET(DisplayTables, elapsed_ms, 0x12c);
OA_ASSERT_OFFSET(DisplayTables, last_ms, 0x130);
OA_ASSERT_OFFSET(DisplayTables, frames, 0x134);
OA_ASSERT_OFFSET(DisplayTables, frame_rate, 0x138);
OA_ASSERT_OFFSET(DisplayTables, clip_left, 0x13c);
OA_ASSERT_OFFSET(DisplayTables, clip_top, 0x140);
OA_ASSERT_OFFSET(DisplayTables, clip_right, 0x144);
OA_ASSERT_OFFSET(DisplayTables, clip_bottom, 0x148);
OA_ASSERT_OFFSET(DisplayTables, view_width, 0x14c);
OA_ASSERT_OFFSET(DisplayTables, view_height, 0x150);
OA_ASSERT_OFFSET(DisplayTables, view_flags, 0x154);
OA_ASSERT_OFFSET(DisplayTables, reserved_before_caption, 0x156);
OA_ASSERT_OFFSET(DisplayTables, caption, 0x166);
OA_ASSERT_OFFSET(DisplayTables, palette, 0x1e6);
OA_ASSERT_OFFSET(DisplayTables, palette_scale, 0x5e6);
OA_ASSERT_OFFSET(DisplayTables, mounted_files, 0x5ea);

struct MovieStorage;
struct ClipMovieHooks;
struct CampaignMovieHooks;

/// The button owner keeps a picture and decoder position for each clip.
/// Both storage and services must be present before the first open.
struct MenuClipHooks {
    std::array<MovieStorage, menu_clip_slots>* storage{};
    const ClipMovieHooks* services{};
};

/// Loads a mission and plays the side movie. An unset call ends the program
/// and names the call.
///
/// It does not skip. The result of a set call is ignored.
struct SideMovieHooks {
    void* context{};

    /// Stores `number` as the mission to load, clears the word after it, and
    /// loads that mission with no path.
    ///
    /// `mission` is KingdomsGame::mission. The load may replace the stored
    /// number. The result is ignored.
    void (*select_mission)(void* context, oa_ref32 mission, int32_t number){};

    /// Mission number the load left.
    ///
    /// The whole register. It need not equal the number just stored. The next
    /// select stores this value, plus one when the advance argument's low
    /// byte is not zero.
    int32_t (*mission_number)(void* context, oa_ref32 mission){};

    /// Inputs for phase one, read after the second mission selection.
    const CampaignMovieHooks* campaign{};
};

struct DisplayOwner;

/// Releases the display around the colour tables. An unset call ends the
/// program and names the call.
///
/// It does not skip. The result of a set call is ignored.
struct ShutdownHooks {
    void* context{};

    /// Active display and its worker resources, required during shutdown.
    const DisplayOwner* owner{};

    /// Frees the file search on the display and clears mounted_files.
    ///
    /// A null search is cleared as well. The result is ignored.
    void (*release_search)(void* context, DisplayTables& display){};

    /// Releases a table in its owning store. A zero reference is passed
    /// through and frees nothing. The store leaves the display slot intact.
    void (*release_table)(void* context, oa_ref32 table){};

    /// Restores the mouse-trail count.
    ///
    /// `action` is 93, the set-trails action. `count` is the saved trail
    /// count. `extra` is null. `update_profile` is 1, which writes the user
    /// profile and does not notify running programs. The result is ignored.
    void (*restore_mouse_trails)(
        void* context, uint32_t action, uint32_t count, void* extra, int update_profile
    ){};
};

/// Opens clips 4 through 7 on a menu button.
///
/// Each path is the prefix, the decimal index, and `.bik`. The prefix is
/// copied at the start of each clip; the previous path is not kept. The clip
/// is opened at the button's left and top. Indexes 0 through 3 are left alone.
///
/// @param[in,out] button button whose clips 4 through 7 are opened
/// @param prefix NUL-terminated path prefix, such as the C string `"Movies\\gui\\girl"`
/// @param hooks per-slot storage and required decoder and display services
void video_open_bink_slots(MenuClipButton& button, const char* prefix, const MenuClipHooks& hooks);

/// Selects a mission twice, then plays the side movie.
///
/// The first select stores `button.mission_number`. The number is then read
/// back, because the load may replace it. When the low byte of `advance` is
/// not zero, one is added to that loaded number. The second select stores the
/// result. The phase movie is then played with argument 1, whatever `advance`
/// was. KingdomsGame::mission is read again for each of the three mission calls.
///
/// @param[in,out] game match whose mission slot is selected
/// @param button end-of-mission button holding the first mission number
/// @param advance low byte nonzero adds one to the loaded mission number
/// @param hooks mission selection, number lookup and required campaign services
void video_start_side_movie(
    KingdomsGame& game, const SideMovieButton& button, uint32_t advance, const SideMovieHooks& hooks
);

/// Called at the start of display shutdown. It changes nothing.
void video_shutdown_preamble() noexcept;

/// Releases the display, file search and tables, then restores mouse trails.
///
/// The preamble runs first. The active display is released next. The
/// file search is freed next. Then shade, alpha, light, gray and blue are
/// released, in that order, when their bits in colour_flags are set. A null
/// reference still reaches the owning store. Table references and flags stay
/// in place. The final call restores mouse trails with
/// action 93, `trail_count`, a null extra pointer, and profile flag 1.
///
/// @param[in,out] display whose file search is cleared
/// @param trail_count saved mouse-trail count
/// @param hooks required display, search, table and mouse-trail services
void video_shutdown_display(
    DisplayTables& display, uint32_t trail_count, const ShutdownHooks& hooks
);

} // namespace oa::kingdoms::media::video
