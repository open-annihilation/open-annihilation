// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/hpi.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/kit/artless.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::frontend_renderer {

// Runtime button conditions used by the type-1 gadget drawing path.
// `pressed` and `disabled` use the game's sunken bevel direction; the state
// machine supplies any GAF frame change explicitly. `hovered` draws as
// `normal`: a button under the pointer looks as it does without it.
enum class ButtonCondition : uint8_t {
    normal,
    hovered,
    pressed,
    disabled,
    hidden,
};

enum class SpriteArchive : uint8_t { screen, shared, global };

struct SpriteOverride {
    SpriteArchive archive = SpriteArchive::screen;
    std::string sequence;
};

struct ButtonPresentation {
    std::string name;
    ButtonCondition condition = ButtonCondition::normal;
    // Exact frame state (the button record's frame base, stage and status) is
    // maintained by the frontend state machine. The renderer accepts its
    // resolved index explicitly instead of guessing animation semantics from
    // the press.
    std::optional<std::size_t> gaf_frame;
    // Index into the authored pipe-delimited staged caption. The button
    // record's stage chooses this segment after the first panel draw replaces
    // separators.
    std::optional<std::size_t> text_stage;
    // Image pointers set at run time can replace the authored button binding
    // entirely (player colors, alliance icons, and dynamic SIDEx).
    std::optional<SpriteOverride> sprite;
    // The button record's quick key, whose first appearance in a centred
    // caption is underlined (quick_key_offset); 0 underlines nothing.
    char quick_key = 0;
    // The record holds the panel's keyboard focus: the focus marker's
    // outline (focus_rings) is lit round it, inside the panel's root.
    bool focused = false;
    // The caption is game text, such as a player's name, which the
    // Language settings may draw in the modern fonts.
    bool game_text = false;
    /// Draws the button's bevelled face and caption with no art, as a button
    /// without art is drawn, whatever art its record names.
    bool caption_only = false;
    /// The caption, of a button or a label, is a name that must not lose
    /// letters: one the game font has no room for is drawn by
    /// draw_whole_name instead, smaller or in two rows.
    bool whole_name = false;
};

// Runtime records bound to a type-2 gadget. List storage lives outside the
// parsed GUI record, so callers supply it explicitly.
struct ListPresentation {
    std::string name;
    std::span<const std::string> items;
    std::size_t first_visible = 0;
    std::optional<std::size_t> selected;
    // The items are game text, such as chat lines, which the Language
    // settings may draw in the modern fonts.
    bool game_text = false;
    // One byte per item: a non-zero byte greys that row. Empty greys none.
    // A greyed row is shaded before the selection light, so a chosen grey
    // row stays highlighted.
    std::span<const uint8_t> grey{};
    // The game's flags of the rows, one byte per item: a row flagged
    // list_row_shaded alone is shaded as the game shades it, and no selection
    // lights it. Empty flags none.
    std::span<const uint8_t> flags{};
};

// The flags of a list's row, as the game keeps them.
inline constexpr uint8_t list_row_shaded = 1;  // the row is shaded
inline constexpr uint8_t list_row_crossed = 2; // the row's picture is crossed out

struct ScreenResources {
    Image background;
    PaletteBytes gui_palette{};
    ui::gui_layout::Layout layout;
    formats::gaf::Archive sprites;
    formats::gaf::Archive shared_sprites;
    formats::gaf::Archive global_sprites;
    formats::fnt::Font font;
    // GUI font slot 1 (hattfont11), which the label drawing makes active
    // before it draws a label; empty when the screen was not loaded by load_screen.
    formats::fnt::Font label_font;
    // The game's 32x256 active-palette light lookup (PALETTE.LHT).
    std::vector<uint8_t> light_table;
    // The game's 32x256 shade lookup (PALETTE.SHD), which darkens grayed-out
    // buttons; empty when the screen was not loaded by load_screen.
    std::vector<uint8_t> shade_table;
    // The game palette (PALETTE.PAL) the shade table indexes, for screens
    // whose bitmap carries no palette; empty when the screen was not loaded by
    // load_screen.
    std::optional<PaletteBytes> game_palette;
    /// Buttons that keep their place and their press but draw nothing, by
    /// record name: a base-game picture a screen leaves off art of a mod's
    /// own. Empty, as every loader leaves it, draws every button.
    std::vector<std::string> undrawn_buttons;
};

using MainMenuResources = ScreenResources;

struct ScreenAssetNames {
    std::string layout;
    std::string background;
    std::string palette;
    std::string sprites;
    std::string shared_sprites;
};

/// Loads a screen's GUI resources by name.
///
/// Callers specify the names the game's screen setup chooses; this layer does
/// not guess naming conventions. The GUI font, label font, logo sprites and
/// light table are loaded as well.
///
/// @param assets Asset store searched loose files first, then archives.
/// @param names Layout, background, palette and sprite names; an empty
///        background, sprites or shared_sprites name loads nothing.
/// @return The loaded resources.
/// @throws std::runtime_error when a resource is missing or malformed.
[[nodiscard]] ScreenResources load_screen(AssetStore& assets, const ScreenAssetNames& names);

/// Loads a screen's GUI resources by name, all but its layout.
///
/// What load_screen() loads for the same names, with no layout: the art
/// several layouts are drawn with, such as the pages of the match's side
/// column, which load_screen_layout() lays each layout out over.
///
/// @param assets Asset store searched loose files first, then archives.
/// @param names Background, palette and sprite names, as load_screen() takes
///        them; the layout's is not read.
/// @return The loaded resources, their layout empty.
/// @throws std::runtime_error when a resource is missing or malformed.
[[nodiscard]] ScreenResources load_screen_art(AssetStore& assets, const ScreenAssetNames& names);

/// Lays a GUI layout out over a screen's art.
///
/// What load_screen() loads for the art's names and this layout, reading only
/// the layout's GUI file: the art is copied, the layout read in the game's
/// language and its buttons bound to the art as load_screen() binds them.
///
/// @param assets Asset store searched loose files first, then archives.
/// @param art Resources load_screen_art() loaded.
/// @param layout The layout's name.
/// @return The art with the layout.
/// @throws std::runtime_error when the layout is missing or malformed.
[[nodiscard]] ScreenResources
load_screen_layout(AssetStore& assets, const ScreenResources& art, const std::string& layout);

/// Reads a GUI layout, its texts in the game's language, as load_screen()
/// reads a screen's.
///
/// @param assets Asset store searched loose files first, then archives.
/// @param layout The layout's name.
/// @return The layout, its buttons not yet bound to any art.
/// @throws std::runtime_error when the layout is missing or malformed.
[[nodiscard]] ui::gui_layout::Layout
read_screen_layout(AssetStore& assets, const std::string& layout);

/// Lays a layout read_screen_layout() read out over a screen's art, taking
/// the art.
///
/// What load_screen_layout() gives, reading nothing, with the art moved into
/// the result rather than copied when the caller moves it in: the match's
/// side column hands its art from page to page so, and holds it once.
///
/// @param art Resources load_screen_art() loaded; its layout is replaced.
/// @param layout The layout; its buttons are bound to the art as load_screen()
///        binds them.
/// @return The art with the layout.
[[nodiscard]] ScreenResources lay_out_screen(ScreenResources art, ui::gui_layout::Layout layout);

/// Returns the file a screen's background is read from.
///
/// load_screen() and load_screen_art() read the background in the language's
/// folder when the game data has it there (bitmaps-German), as 3.1c looks
/// first, and the background named otherwise.
///
/// @param assets Asset store searched loose files first, then archives.
/// @param background The background's name.
/// @return The path read.
[[nodiscard]] std::string screen_background_path(AssetStore& assets, const std::string& background);

/// Which records bind_screen_buttons() gives their quick keys.
enum class QuickKeyScope : uint8_t {
    bound,       ///< the records it binds (ui::gui_input::assign_quick_keys)
    whole_panel, ///< all of them, afresh (ui::gui_input::assign_merged_quick_keys)
};

/// Binds a screen's buttons and labels as the first draw of their panel does.
///
/// Each button from `first` on loses its authored foreground and background
/// colours and each label its foreground colour; a button with stages takes
/// its caption to its left, whatever its file asks for; and each button, and
/// each label linked to a control, takes the quick key its caption gives it
/// (ui::gui_input::assign_quick_keys). Then the buttons are fitted to their GAF
/// frames (fit_buttons_to_frames()). load_screen() binds a loaded panel this
/// way, and a sub-panel merged into a loaded one (the Options pages') is bound
/// this way from its first record, as the merge draws the panel as a first
/// draw does.
///
/// @param[in,out] resources The screen's resources; its layout's buttons and labels change.
/// @param first First gadget bound.
/// @param quick_keys Which records take their quick keys.
void bind_screen_buttons(
    ScreenResources& resources, std::size_t first, QuickKeyScope quick_keys = QuickKeyScope::bound
);

/// Gives a screen's buttons the size of their GAF frames, keeping their colours.
///
/// Each button from `first` on but a scroll bar's step arrow (an attribute of
/// scroll_step_mask) takes the width and height of the frame its GAF sequence
/// shows, so that it is hit, and its focus marker drawn, where it is drawn.
/// A button with no frame to show keeps its own rectangle.
///
/// @param[in,out] resources The screen's resources; its layout's buttons change.
/// @param first First gadget fitted.
void fit_buttons_to_frames(ScreenResources& resources, std::size_t first);

/// The art a button is drawn from when its presentation names none.
struct ButtonSprite {
    /// The sequence the button's frames come from; null draws its bevelled face.
    const formats::gaf::Sequence* sequence = nullptr;
    /// The first frame of the group of four `sequence` gives a button of its
    /// size; 0 for a sequence named after the button.
    std::size_t base_frame = 0;
    /// The archive `sequence` was found in.
    SpriteArchive archive = SpriteArchive::screen;
};

/// Finds the art a button is drawn from, as its panel's first draw binds it.
///
/// A button takes the sequence named after it in the screen's own GAF, then
/// in the shared one. Without one, a scroll bar's step arrow (an attribute of
/// scroll_step_mask) is drawn as a bevel, and any other button takes the
/// shared art's group of four frames closest to its size: CHECKBOX with
/// attribute 0x80; for a staged button, stagebuttn1 with one stage, the
/// caption "Off|On" or attribute 0x4000, else the art of its stage count, the
/// four-stage art for more; otherwise BUTTONS0, a button that flips its status
/// on release (attribute 0x8) or holds (text_list) included. Shared art the
/// shared GAF lacks is looked for in the screen's own, which holds
/// commongui.gaf for an in-game panel. Every screen draws a button whose
/// presentation names no sprite this way, the multiplayer screens included.
///
/// @param resources the screen's resources
/// @param gadget the button
/// @return the art; no sequence when the button is drawn without art
[[nodiscard]] ButtonSprite
button_sprite(const ScreenResources& resources, const ui::gui_layout::Gadget& gadget);

// Which MAINMENU.GUI the main menu takes. An add-on archive may carry a
// MAINMENU.GUI, and no FrontendX, whose SINGLE/MULTI/INTRO/EXIT sit under
// the buttons of a main-menu overlay drawn over the menu, outside
// FrontendX's pipe frames. With an overlay drawn, the top copy applies; with
// none, such a copy is passed over for the next one down, so that a
// FrontendX drawn for the game's own layout, a mod's among them, keeps it.
enum class MainMenuLayout : uint8_t { with_overlay, base_game };

/// Loads the four resources of the main menu screen.
///
/// Loads MAINMENU.GUI, FrontendX, guipal, and the panel's MAINMENU.GAF
/// archive; AssetStore supplies the game's loose-file-before-archive lookup
/// policy.
///
/// @param assets Asset store.
/// @param layout with_overlay takes the top copy of MAINMENU.GUI; base_game
///        takes a loose copy first, then the first archived copy whose
///        archive also holds FrontendX or lies directly in the played mod's
///        folder, and the top copy when no archive qualifies. An expansion's
///        folder, which the store also layers over the game folder, is not a
///        mod's: its layout made for an overlay is passed over.
/// @param mod_folder The played mod's folder; empty when no mod is played.
/// @return The loaded resources.
/// @throws std::runtime_error when a resource is missing or malformed, or
///         FrontendX is not 640x480.
[[nodiscard]] MainMenuResources load_main_menu(
    AssetStore& assets, MainMenuLayout layout, const std::filesystem::path& mod_folder = {}
);

/// Draws the main menu screen.
///
/// Draws the background, type-1 gadget bevels, GAF-backed gadgets, and
/// captions through the GAF font path. No host font is substituted.
///
/// @param resources Resources from load_main_menu().
/// @param presentation Runtime button states by gadget name; empty for the authored state.
/// @return The 640x480 RGB image.
[[nodiscard]] Surface render_main_menu(
    const MainMenuResources& resources, std::span<const ButtonPresentation> presentation = {}
);

/// Returns the caption a button shows at a stage.
///
/// A caption with '|' separators holds one segment per stage; one without
/// shows whole at every stage.
///
/// @param text The button's caption.
/// @param stage The button's stage.
/// @return The segment for the stage; empty past the last segment.
[[nodiscard]] std::string_view staged_caption(std::string_view text, std::size_t stage) noexcept;

/// Translates the caption a button with stages shows at a stage.
///
/// The button's caption was translated whole as its GUI file was read; each
/// stage's caption is then translated on its own, as 3.1c translates them
/// on the panel's first draw, so that "Easy|Medium|Hard" shows each word as
/// gamedata\\translate.tdf gives it.
///
/// @param button the button's fields
/// @param stage the button's stage
/// @return the stage's caption in the language shown; nothing for a button
///     without stages, or a caption without a translation
[[nodiscard]] std::optional<std::string>
translated_stage_caption(const ui::gui_layout::ButtonFields& button, std::size_t stage);

/// Why a screen was drawn without a picture one of its records asks for.
enum class DrawFaultKind : uint8_t {
    /// A picture set at run time names a GAF sequence the screen's art lacks.
    missing_sequence,
    /// The frame asked for lies past the sequence's last.
    missing_frame,
    /// The frame is in the sequence but cannot be decoded.
    undecodable_frame,
};

/// A picture render_screen drew a record without.
///
/// A screen's art comes from its GUI file's GAFs, which a mod may make: a
/// button pressed whose sequence has one frame asks for a second that is not
/// there. 3.1c's frame lookup finds nothing past a sequence's last frame, and
/// the button is drawn without a picture, its caption alone. render_screen
/// draws such a record the same way and hands the fault back, for the caller
/// to log once.
struct DrawFault {
    DrawFaultKind kind = DrawFaultKind::missing_frame;
    std::string gadget;                            ///< the record's name
    SpriteArchive archive = SpriteArchive::screen; ///< the art the sequence was sought in
    /// The sequence's place in that archive's sequences; 0 for a missing one.
    std::size_t sequence_index = 0;
    std::string sequence;   ///< the sequence's name
    std::size_t frame = 0;  ///< the frame asked for, counted from 0
    std::size_t frames = 0; ///< the frames the sequence holds; 0 for a missing one
    std::string error;      ///< why an undecodable frame cannot be decoded
};

/// Says in one line what a screen was drawn without, for a log.
///
/// @param fault the fault
/// @param file the GAF file the sequence was read from, named after it;
///        empty names none
/// @return the line, such as "PICTURE asks for frame index 1 of GAF sequence
///         PICTURE in anims/UNIT1.GAF, which has 1 frame; drawn without it"
[[nodiscard]] std::string describe_draw_fault(const DrawFault& fault, std::string_view file = {});

/// Draws a screen: background, gadgets, list rows and captions.
///
/// A list whose items are more than 6 pixels taller than the font's line
/// height draws each item's text in lines, broken as a label's are at a
/// '\\r' and at the list's width, all of them within the item. A list with
/// the cycle_frames attribute takes no selection and lights no row.
///
/// A button given a quick key in its presentation underlines it, as a
/// centred caption does in 3.1c: the key's glyph is underlined on the row
/// below the text (its top plus the font's text height, less one) in the GUI
/// palette's entry 2, or entry 0 while the button is pressed, and not at all
/// while it is grayed. A label of one line underlines its quick key
/// (LabelFields::quick_key) the same way, measured from its left edge. Text
/// the modern fonts draw any part of underlines none. Last,
/// the focus marker's outline is lit round the
/// record whose presentation holds the focus, through the light table,
/// inside the panel's root (the layout's first record); a label, a list or a
/// text box holding the focus shows none.
///
/// A record whose picture cannot be drawn (DrawFault) is drawn without it: a
/// button shows its caption over what lies under it, and a picture set at run
/// time shows nothing.
///
/// @param resources Resources from load_screen().
/// @param presentation Runtime button states by gadget name; empty for the authored state.
/// @param lists Runtime rows of type-2 gadgets by name.
/// @param[out] faults when not null, a fault is added for each picture the
///        screen was drawn without, in the order of the records
/// @return The RGB image at the background's size.
/// @throws std::runtime_error when the background is inconsistent.
/// @quirk The focus outline is lit round the focused record even when the
///        record is not shown: a panel whose handler hides its first button
///        after the panel loaded rings the empty place, as 3.1c does.
[[nodiscard]] Surface render_screen(
    const ScreenResources& resources,
    std::span<const ButtonPresentation> presentation = {},
    std::span<const ListPresentation> lists = {},
    std::vector<DrawFault>* faults = nullptr
);

/// Draws a screen as render_screen draws it, into a surface whose memory is
/// kept: a surface drawn into again takes no new memory while the
/// background's size stays the same.
///
/// @param[out] target the surface; whatever it showed is replaced
/// @param resources Resources from load_screen().
/// @param presentation Runtime button states by gadget name; empty for the authored state.
/// @param lists Runtime rows of type-2 gadgets by name.
/// @param[out] faults when not null, a fault is added for each picture the
///        screen was drawn without, as render_screen adds them
/// @throws std::runtime_error as render_screen throws
void render_screen_into(
    Surface& target,
    const ScreenResources& resources,
    std::span<const ButtonPresentation> presentation = {},
    std::span<const ListPresentation> lists = {},
    std::vector<DrawFault>* faults = nullptr
);

/// Lights the focus marker's six outlines (focus_rings) round a record, inside the panel's root.
///
/// render_screen lights them round the record its presentations say has the
/// focus. A screen that draws more over render_screen's surface, such as the
/// battle room's colour squares, lights them itself once that is drawn.
///
/// @param[in,out] surface the drawn screen
/// @param resources Resources from load_screen(), whose layout's first record is the root
/// @param record the record
void light_focus_marker(
    Surface& surface, const ScreenResources& resources, const ui::gui_layout::Gadget& record
);

// 100 sparks. They walk 8-bit FrontendX pixels whose low nibble is >= 0xD
// and stamp index 0xAA.
inline constexpr std::size_t menu_spark_count = 100;
inline constexpr int menu_spark_width = 640;
inline constexpr int menu_spark_height = 480;
inline constexpr int menu_spark_spawn_height = 0xdc;
inline constexpr uint8_t menu_spark_pixel = 0xaa;

struct MenuSpark {
    int16_t x = 0;
    int16_t y = 0;
    uint8_t active = 0;
    int8_t dx = 0;
    int8_t dy = 0;
    uint8_t life = 0;
    uint8_t turn = 0;
    int32_t offset = 0;
};

struct MenuSparks {
    std::array<MenuSpark, menu_spark_count> sparks{};
    std::vector<uint8_t> dest;
    uint32_t rand_seed = 1;
};

/// Clears every spark and restarts the random seed at 1.
///
/// @param[out] state Spark state; its destination copies the background's
///        8-bit pixels (zeroes when the image is smaller than 640x480).
/// @param background FrontendX image.
void reset_menu_sparks(MenuSparks& state, const Image& background);

/// Moves every spark one step along the circuit traces, respawning idle ones in the top 0xDC rows.
///
/// Main-menu panel tick.
///
/// @param[in,out] state Spark state.
/// @param[in,out] surface RGB screen image the sparks are stamped on.
/// @param background FrontendX image whose pixels mark the traces.
void step_menu_sparks(MenuSparks& state, Surface& surface, const Image& background);

/// Shade level the panel loader darkens the panel below a panel opened with
/// gui_input::panel_flag::shade_below with.
inline constexpr int32_t shade_below_level = -0x18;

/// Darkens a rectangle of an RGB image as the panel loader darkens the panel
/// below a panel opened with gui_input::panel_flag::shade_below.
///
/// Each pixel goes back to its palette entry (the lowest one holding its
/// colour, else the nearest by summed channel difference), the rectangle is
/// remapped as an 8-bit surface through the shade table at
/// shade_below_level (present::shade_rect_level, whose entries 0x80 to 0xFF
/// read the row before), and the entries come out through the palette
/// again. The rectangle is clipped to the image; an image whose pixels do
/// not fill its size, or a missing shade table, leaves the pixels as they
/// are.
///
/// @param[in,out] surface the image
/// @param x the rectangle's left column
/// @param y the rectangle's top row
/// @param width the rectangle's width; 0 or less darkens nothing
/// @param height the rectangle's height; 0 or less darkens nothing
/// @param palette palette the image's colours come from
/// @param shade_table the 32x256 shade table (PALETTE.SHD); null darkens nothing
/// @param keep colour, red, green and blue, whose pixels are left as they
///     are; null darkens every pixel
void shade_panel_below(
    Surface& surface,
    int x,
    int y,
    int width,
    int height,
    const PaletteBytes& palette,
    const uint8_t* shade_table,
    const uint8_t* keep = nullptr
);

} // namespace oa::ui::frontend_renderer
