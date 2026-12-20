// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The page a player's profile is shown on: the installed markup with the
// server's fields in it and the player's rank pictures.
#pragma once

#include "oa/boneyards/html.hpp"
#include "oa/boneyards/html_fonts.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace oa::platform {
struct FontLibrary;
}

namespace oa::boneyards::kingdoms_ui_screens_by_profile {

/// The text of each field a page names, by key.
using PageFields = std::map<std::string, std::string, std::less<>>;

/// Names the fields of a ladder standing as the profile page does.
///
/// Standings 1 and 2 of ladder 5 fill one set of war statistics. Ladders
/// below 5 fill their score, and their wins and losses as 0 when a scored
/// standing leaves them out. Every other standing fills nothing.
///
/// @param ladder_id the ladder
/// @param ladder_subid its division
/// @param field reads one of the standing's fields; false when it has none
/// @param context passed to `field`
/// @param[in,out] page receives the fields
void add_ladder_fields(
    int32_t ladder_id,
    int32_t ladder_subid,
    bool (*field)(void* context, const char* key, std::string& text),
    void* context,
    PageFields& page
);

/// Chooses a rank picture from its list.
///
/// `rank` is one number, the picture's place. `metarank` is the Crusades side
/// and rank, whose second side's pictures follow the first side's ten. A place
/// past the list's end takes its last picture.
///
/// @param kind the page's picture kind, in any case
/// @param param the page's numbers
/// @param count pictures in the kind's list
/// @return the picture's place, from 0; -1 for a rank of 0 or less and for
///         any other kind
[[nodiscard]] int32_t rank_picture(const char* kind, const char* param, int32_t count);

/// Draws a rank picture the page asks for.
///
/// A rank with no picture, or one whose file is not installed, leaves every
/// sample clear. Any other kind of picture leaves the samples as they were.
///
/// @param files the installed game files
/// @param kind the page's picture kind
/// @param param the page's numbers
/// @param[in,out] samples `width` by `height` samples, top row first
/// @param width columns
/// @param height rows
void draw_rank(
    const oa::AssetStore& files,
    const char* kind,
    const char* param,
    uint16_t* samples,
    int32_t width,
    int32_t height
);

/// The page's markup, pictures and place under its slider.
class ProfilePage {
  public:

    ProfilePage() = default;
    /// Closes the page's fonts.
    ~ProfilePage();
    ProfilePage(const ProfilePage&) = delete;
    ProfilePage& operator=(const ProfilePage&) = delete;

    /// Names the folder of the page's fonts, opened with the first page.
    /// @param folder UTF-8 path
    void set_font_folder(std::string folder) { font_folder_ = std::move(folder); }

    /// Reads the installed page, puts the fields in it and shows its top.
    /// @param files the installed game files
    /// @param fields the player's fields
    void load(const oa::AssetStore& files, const PageFields& fields);
    /// Moves the page.
    /// @param position steps below the top, cut to the page's range
    void scroll_to(int32_t position);
    /// Returns the steps between the page's top and bottom; 0 when it fits.
    [[nodiscard]] int32_t last() const noexcept;

    /// Returns the steps below the top.
    [[nodiscard]] int32_t position() const noexcept { return position_; }

    /// Returns the two pictures the visible part of the page is split over.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const noexcept {
        return pictures_;
    }

  private:

    /// Opens the page's fonts from the named folder, once.
    void open_fonts();
    /// Copies the rows in view into the two pictures.
    void copy_visible();

    std::string font_folder_{};
    bool fonts_tried_{};
    oa::platform::FontLibrary* library_{};
    oa::boneyards::html::ServiceFonts fonts_{};
    oa::boneyards::html::Document document_{};
    int32_t hidden_rows_{}; ///< rows of the page outside the view
    int32_t position_{};
    std::vector<uint16_t> left_{}, right_{};
    std::array<oa::kingdoms::ui::screens_multiplayer::DialoguePicture, 2> pictures_{};
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_profile
