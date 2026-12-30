// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The page a War Room dialogue shows, such as a player's profile: installed
// markup with the server's fields in it and the players' rank pictures.
#pragma once

#include "oa/boneyards/html.hpp"
#include "oa/boneyards/html_fonts.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::platform {
struct FontLibrary;
}

namespace oa::boneyards::kingdoms_ui_screens_by_profile {

/// The text of each field a page names, by key.
using PageFields = std::map<std::string, std::string, std::less<>>;

/// Reads a field of a profile as a page prints it: a text as it is and a number in decimal.
///
/// @param context the screens::ProfileFields a profile's answer carries
/// @param key the field
/// @param[out] text its text
/// @return false when the answer has no such field
bool read_profile_field(void* context, const char* key, std::string& text);

/// Adds the fields of a profile's answer that the profile pages name.
///
/// @param reply the answer's fields
/// @param[in,out] page receives them
void add_profile_fields(const screens::ProfileFields& reply, PageFields& page);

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

/// Draws one picture of a list of them, each a file beside the list.
///
/// A picture the list does not have, or one whose file is not installed,
/// leaves every sample clear.
///
/// @param files the installed game files
/// @param list the list's file, in the `anims` folder
/// @param sequence the sequence in the list
/// @param index the picture's place, from 0
/// @param[out] samples `width` by `height` samples, top row first
/// @param width columns
/// @param height rows
void draw_listed_picture(
    const oa::AssetStore& files,
    std::string_view list,
    std::string_view sequence,
    int32_t index,
    uint16_t* samples,
    int32_t width,
    int32_t height
);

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

/// Draws the game pictures a page names. A null one draws players' ranks.
using GamePictureDraw = void (*)(
    const oa::AssetStore& files,
    const char* kind,
    const char* param,
    uint16_t* samples,
    int32_t width,
    int32_t height
);

/// The files and the supplier a document's game pictures are drawn from.
/// Kept for as long as that document: the drawer may ask again after loading.
struct GamePictureSource {
    const oa::AssetStore* files{};
    GamePictureDraw draw{};
};

/// Returns what the markup drawer needs to draw a War Room page.
///
/// Pictures are read by their file's extension, up to 4096 pixels a side, and
/// drawn in 16-bit colour; a GIF shows its first picture. A picture of a kind
/// no reader exists for is named on the error stream and stays a placeholder.
/// A game picture is a player's rank unless `source` names another supplier.
///
/// @param source the files and the supplier, kept by reference for the document
/// @param fonts the page's open fonts, kept by reference; null for a page without words
[[nodiscard]] oa::boneyards::html::Environment
page_environment(GamePictureSource& source, oa::boneyards::html::ServiceFonts* fonts);

/// The installed page of a player's profile.
inline constexpr std::string_view kProfilePage = "boneyards/Profile/Personal_NoName.htm";

/// The controls a page is shown over, and how much of it they show.
struct PageView {
    std::string_view left{"HTML_Left"};   ///< control under the first 256 columns
    std::string_view right{"HTML_Right"}; ///< control under the other 64
    int32_t columns{270};                 ///< columns the markup is laid out in
    int32_t rows{170};                    ///< rows in view
};

/// The page's markup, pictures and place under its slider.
class ProfilePage {
  public:

    /// Creates an empty page.
    /// @param file the installed page
    /// @param view the controls it is shown over, whose names it keeps
    explicit ProfilePage(std::string_view file = kProfilePage, const PageView& view = {})
        : file_(file), view_(view) {}

    /// Closes the page's fonts.
    ~ProfilePage();
    ProfilePage(const ProfilePage&) = delete;
    ProfilePage& operator=(const ProfilePage&) = delete;

    /// Names the folder of the page's fonts, opened with the first page.
    /// @param folder UTF-8 path
    void set_font_folder(std::string folder) { font_folder_ = std::move(folder); }

    /// Names another installed page, shown from the next load on.
    /// @param file the page
    void set_file(std::string_view file) {
        file_ = file;
        text_.reset();
    }

    /// Gives the page markup that is not installed, shown from the next load
    /// on until set_file() names a page.
    /// @param markup the page's text, fields and all
    void set_text(std::string markup) { text_ = std::move(markup); }

    /// Names what draws the page's game pictures, from the next load on.
    /// A null one draws players' ranks. A page starts with ranks.
    /// @param draw the supplier, or null
    void set_pictures(GamePictureDraw draw) { picture_draw_ = draw; }

    /// Reads the installed page, puts the fields in it and shows its top.
    /// @param files the installed game files
    /// @param fields the page's fields
    /// @param fallback markup for a missing file, empty for the waiting message
    void
    load(const oa::AssetStore& files, const PageFields& fields, std::string_view fallback = {});

    /// Returns the address of the link under a point of the view.
    /// @param x columns from the left control's edge; the right control goes on from its last
    /// @param y rows from the view's top
    /// @return the address as the page gives it; empty where there is no link
    [[nodiscard]] std::string link_at(int32_t x, int32_t y);

    /// Returns the pictures the page names and does not show, by their names there.
    [[nodiscard]] std::vector<std::string> missing_pictures() const;

    /// Shows a picture that was fetched for the page, which stays where it is.
    ///
    /// The picture's own name tells its kind.
    ///
    /// @param name a name missing_pictures() returned
    /// @param path UTF-8 path of the file it was saved to
    void take_picture(const std::string& name, const std::string& path);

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
    /// Lays the page out, draws it and finds how much of it is out of view.
    /// @return false when it could not be drawn
    bool draw();
    /// Copies the rows in view into the two pictures.
    void copy_visible();
    /// Returns the rows between the page's bottom and the view's.
    [[nodiscard]] int32_t rows_below() const noexcept;

    std::string file_;
    std::optional<std::string> text_{}; ///< markup in place of the file's
    PageView view_;
    std::string font_folder_{};
    GamePictureDraw picture_draw_{};
    GamePictureSource source_{};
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
