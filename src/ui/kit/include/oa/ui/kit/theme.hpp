// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Provisional: this header changes whenever OA's screens need it to, until the kit is declared stable (src/ui/kit/README.md).

// The OA UI kit's colours, Kit 2's type, spacing and shape scales, and the
// metrics of its three size classes, Compact, Regular and Large: each
// class's steps on those scales, and the sizes the screens are laid out
// with until they move to Kit 2's. One point is one pixel of the 640 by 480
// picture. Each colour token names a colour of a table (Tones), and the
// canvas a screen is drawn on carries the table it is read from.
#pragma once

#include "oa/ui/paint/painter.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace oa::ui::kit {

/// The colours of one look by name. A game's record names the table its
/// screens are drawn in. The tokens under `colour`, `screen_colour` and
/// `hud_colour` say what each colour is for.
struct Tones {
    // Bars, surfaces, edges and text.
    paint::Rgba band{};
    paint::Rgba list{};
    paint::Rgba panel{};
    paint::Rgba hover{};
    paint::Rgba list_selected{};
    paint::Rgba rule{};
    paint::Rgba strong_edge{};
    paint::Rgba edge_dark{};
    paint::Rgba text{};
    paint::Rgba text_secondary{};
    paint::Rgba text_tertiary{};
    // The accent and filled buttons.
    paint::Rgba accent{};
    paint::Rgba accent_light{};
    paint::Rgba accent_held{};
    paint::Rgba on_accent{};
    paint::Rgba filled{};
    paint::Rgba filled_light{};
    paint::Rgba filled_held{};
    // Controls and chips.
    paint::Rgba control_border{};
    paint::Rgba control_hover{};
    paint::Rgba switch_idle{};
    paint::Rgba raised{};
    paint::Rgba raised_hover{};
    paint::Rgba raised_border_hover{};
    paint::Rgba chip_face{};
    // Meanings, cards and marks.
    paint::Rgba lock{};
    paint::Rgba backdrop{};
    paint::Rgba chosen_card{};
    paint::Rgba chosen_card_hover{};
    paint::Rgba step_coming{};
    paint::Rgba spot_ring{};
    paint::Rgba danger{};
    paint::Rgba information{};
    // The brand's gold.
    paint::Rgba brand_light{};
    paint::Rgba brand{};
    paint::Rgba brand_shade{};
    // A key's categories.
    paint::Rgba category_selection{};
    paint::Rgba category_groups{};
    paint::Rgba category_camera{};
    paint::Rgba category_game{};
    paint::Rgba category_chat{};
    paint::Rgba category_hacks{};
    paint::Rgba category_mod{};
    paint::Rgba category_developer{};
    // The same in every table.
    paint::Rgba oa_plate{};
    paint::Rgba bone_outline{};
    paint::Rgba bone_fill{};
    paint::Rgba black{};
    paint::Rgba white{};
    // The touch controls.
    paint::Rgba hud_panel{};
    paint::Rgba hud_sheet{};
    paint::Rgba hud_cell{};
    paint::Rgba hud_pressed{};
    paint::Rgba hud_edge{};
    paint::Rgba hud_lit{};
    paint::Rgba hud_lit_pressed{};
    paint::Rgba hud_ink{};
    paint::Rgba hud_label{};
    paint::Rgba hud_quiet{};
    paint::Rgba hud_danger{};
    paint::Rgba hud_danger_panel{};
    paint::Rgba hud_danger_label{};
    paint::Rgba hud_wedge_gap{};
    // Fills of single screens.
    paint::Rgba overlay_panel{};
    paint::Rgba changed_title{};
    paint::Rgba files_header{};
    paint::Rgba files_banner{};
    paint::Rgba files_banner_edge{};
    paint::Rgba files_track{};
};

/// Olive panels, light text and a green accent.
extern const Tones olive_tones;
/// Light parchment, dark letters and a bronze accent.
extern const Tones parchment_tones;
/// Greys: what a canvas draws in until it is handed a game's table.
extern const Tones grey_tones;

/// Returns a colour as the artless painter takes one, its opacity dropped.
///
/// @param colour the colour
/// @return red, green and blue
[[nodiscard]] constexpr std::array<uint8_t, 3> rgb(paint::Rgba colour) noexcept {
    return {colour.r, colour.g, colour.b};
}

/// A colour a screen names: a tone, which each table gives its own value, or
/// a colour of its own. Either may be laid over a second one (mixed). A
/// canvas turns it into red, green, blue and opacity (Canvas::rgba).
class Colour {
  public:

    /// Opaque black.
    constexpr Colour() noexcept = default;

    /// A colour of its own.
    ///
    /// @param red red, 0 to 255
    /// @param green green, 0 to 255
    /// @param blue blue, 0 to 255
    /// @param opacity 0 clear to 255 opaque
    constexpr Colour(uint8_t red, uint8_t green, uint8_t blue, uint8_t opacity = 255) noexcept
        : value_{red, green, blue, opacity} {}

    /// A colour of its own.
    ///
    /// @param value red, green, blue and opacity
    constexpr Colour(paint::Rgba value) noexcept : value_{value} {}

    /// A tone.
    ///
    /// @param tone its name in a table
    constexpr Colour(paint::Rgba Tones::* tone) noexcept : tone_{tone} {}

    /// Returns what the colour is in a table.
    ///
    /// @param tones the table
    /// @return red, green, blue and opacity
    [[nodiscard]] constexpr paint::Rgba in(const Tones& tones) const noexcept {
        const paint::Rgba over = read(tones, tone_, value_);
        if (share_ == whole)
            return over;
        const paint::Rgba under = read(tones, ground_tone_, ground_value_);
        const auto channel = [this](uint8_t top, uint8_t bottom) {
            return static_cast<uint8_t>((top * share_ + bottom * (whole - share_) + 128U) / whole);
        };
        return {channel(over.r, under.r), channel(over.g, under.g), channel(over.b, under.b), 255};
    }

    /// Two colours match when they name the same tones, not when a table
    /// happens to give two names one value.
    friend constexpr bool operator==(const Colour&, const Colour&) = default;

    /// Returns one opaque colour laid over another at a share, each channel
    /// rounded to the nearest whole value: the tinted fills of badges and
    /// chips. Neither colour is a mixed one.
    ///
    /// @param ink the colour laid over
    /// @param ground the colour under it
    /// @param share the ink's share, in 256ths
    /// @return the mixed colour, opaque
    [[nodiscard]] friend constexpr Colour
    mixed(const Colour& ink, const Colour& ground, uint32_t share) noexcept {
        Colour both = ink;
        both.ground_tone_ = ground.tone_;
        both.ground_value_ = ground.value_;
        both.share_ = share;
        return both;
    }

  private:

    /// All 256ths.
    static constexpr uint32_t whole = 256;

    /// Reads a tone, or a value where no tone is named.
    ///
    /// @param tones the table
    /// @param tone the tone, or null
    /// @param value the value
    /// @return red, green, blue and opacity
    [[nodiscard]] static constexpr paint::Rgba
    read(const Tones& tones, paint::Rgba Tones::* tone, paint::Rgba value) noexcept {
        return tone != nullptr ? tones.*tone : value;
    }

    paint::Rgba value_{0, 0, 0, 255};
    paint::Rgba ground_value_{};
    paint::Rgba Tones::* tone_{};
    paint::Rgba Tones::* ground_tone_{};
    uint32_t share_{whole}; ///< how much covers the ground, in 256ths
};

/// Lays one colour over another (Colour's friend, for a caller that names the
/// namespace).
///
/// @param ink the colour laid over
/// @param ground the colour under it
/// @param share the ink's share, in 256ths
/// @return the mixed colour, opaque
constexpr Colour mixed(const Colour& ink, const Colour& ground, uint32_t share) noexcept;

/// How far a badge's or a chip's colour tints its fill, in 256ths: 16 percent.
inline constexpr uint32_t badge_tint = 41;
/// How far a focused text field's soft ring carries the accent, in 256ths.
inline constexpr uint32_t field_ring_tint = 64;

/// The colours of OA's own screens: the settings dialog, its notices and
/// prompts, the Library, the key editor, the pickers, first run and the OA
/// button. The surfaces are one ramp from the bars (s0) to the selected entry
/// (s4). An alias names another token's tone, so the two cannot drift apart.
/// A tint is that colour laid over the raised surface.
namespace colour {

/// The bars and wells (s0): the header's and the footer's face.
inline constexpr Colour band{&Tones::band};
/// Panels and lists (s1): the section list's face.
inline constexpr Colour list{&Tones::list};
/// Raised surfaces (s2): the dialog's face, cards and raised buttons.
inline constexpr Colour panel{&Tones::panel};
/// Hover (s3): an entry, a row or a button under the pointer.
inline constexpr Colour hover{&Tones::hover};
/// Selected (s4): the selected section's entry, a chosen chip.
inline constexpr Colour list_selected{&Tones::list_selected};
/// The hairline rules between parts.
inline constexpr Colour rule{&Tones::rule};
/// The strong edge: a raised button's border and the window's outline.
inline constexpr Colour strong_edge{&Tones::strong_edge};
/// The raised edges' light side, top and left.
inline constexpr Colour edge_light{&Tones::strong_edge};
/// The raised edges' dark side, bottom and right.
inline constexpr Colour edge_dark{&Tones::edge_dark};
/// Primary text: labels, values and the title.
inline constexpr Colour text{&Tones::text};
/// Secondary text: captions of raised buttons and entries not selected.
inline constexpr Colour text_secondary{&Tones::text_secondary};
/// Tertiary text: hints and quiet words.
inline constexpr Colour text_tertiary{&Tones::text_tertiary};
/// Hints and the title's last word.
inline constexpr Colour hint{&Tones::text_tertiary};
/// The section heading, the version and a hack's id under its title.
inline constexpr Colour quiet{&Tones::text_tertiary};
/// The list's entries that are not selected.
inline constexpr Colour list_text{&Tones::text_secondary};
/// The accent: what is selected, On, the slider's filled track and OK.
inline constexpr Colour accent{&Tones::accent};
/// The accent's lighter edge, the accent under the pointer, and the focus ring.
inline constexpr Colour accent_light{&Tones::accent_light};
/// The accent while it is held.
inline constexpr Colour accent_held{&Tones::accent_held};
/// Text on the accent.
inline constexpr Colour on_accent{&Tones::on_accent};
/// The keyboard focus ring.
inline constexpr Colour focus{&Tones::accent_light};
/// A filled button's face: the accent, deep enough to carry the white text.
inline constexpr Colour filled{&Tones::filled};
/// A filled button's face under the pointer.
inline constexpr Colour filled_light{&Tones::filled_light};
/// A filled button's face while it is held.
inline constexpr Colour filled_held{&Tones::filled_held};
/// The well of a level strip, a slider's track, a drop-down and a text field.
inline constexpr Colour well{&Tones::band};
/// The border of a switch, a level strip, a slider's track and a field.
inline constexpr Colour control_border{&Tones::control_border};
/// That border under the pointer.
inline constexpr Colour control_hover{&Tones::control_hover};
/// An Off switch's track.
inline constexpr Colour off_selected{&Tones::list_selected};
/// A disabled control's caption, and an Off switch's knob.
inline constexpr Colour switch_idle{&Tones::switch_idle};
/// A raised button's and a level's caption.
inline constexpr Colour button_text{&Tones::text_secondary};
/// A secondary button's raised face: a step lighter than the selected
/// surface, so it reads as a button on a band, a list or the panel alike.
inline constexpr Colour raised{&Tones::raised};
/// A secondary button's face under the pointer.
inline constexpr Colour raised_hover{&Tones::raised_hover};
/// A secondary button's face while it is held: pressed in, the hover surface.
inline constexpr Colour raised_held{&Tones::hover};
/// A secondary button's border, clear against its face and every surface.
inline constexpr Colour raised_border{&Tones::control_hover};
/// A secondary button's border under the pointer.
inline constexpr Colour raised_border_hover{&Tones::raised_border_hover};
/// A label chip's flat tint: a tag or a fact on a row, never a control.
/// Flatter and darker than a secondary button's face.
inline constexpr Colour chip_face{&Tones::chip_face};
/// A label chip's border, as clear as a secondary button's.
inline constexpr Colour chip_border{&Tones::control_hover};
/// Caution and locks: the padlock, the lock's text and the shared game's note.
inline constexpr Colour lock{&Tones::lock};
/// The colour the screen under the dialog is darkened with.
inline constexpr Colour backdrop{&Tones::backdrop};
/// The face of a choice card that is the chosen one. On parchment the accent
/// is as dark as every border, so the card's face tells it from the others.
inline constexpr Colour chosen_card{&Tones::chosen_card};
/// That face under the pointer.
inline constexpr Colour chosen_card_hover{&Tones::chosen_card_hover};
/// The mark of a step that is still to come, beside the accent of those done.
inline constexpr Colour step_coming{&Tones::step_coming};
/// The ring round a button lit on a darkened screen, and the line that leads to it.
inline constexpr Colour spot_ring{&Tones::spot_ring};
/// Danger: a problem, a removal, a button that cannot be undone.
inline constexpr Colour danger{&Tones::danger};
/// Information: a release offered, a note.
inline constexpr Colour information{&Tones::information};
/// Online: a chip that says a thing is on the network.
inline constexpr Colour online{&Tones::information};
/// The brand gold's light, its top: only the OA mark, the window's brand
/// word and Core Prime badges wear the gold, never an action or a warning.
inline constexpr Colour brand_light{&Tones::brand_light};
/// The brand gold.
inline constexpr Colour brand{&Tones::brand};
/// The brand gold's shade, its foot.
inline constexpr Colour brand_shade{&Tones::brand_shade};
/// A badge's or a chip's fill that says all is well.
inline constexpr Colour ok_tint = mixed(accent, panel, badge_tint);
/// A badge's or a chip's fill that asks for care.
inline constexpr Colour caution_tint = mixed(lock, panel, badge_tint);
/// A badge's or a chip's fill that says something is wrong.
inline constexpr Colour danger_tint = mixed(danger, panel, badge_tint);
/// A badge's or a chip's fill that informs.
inline constexpr Colour information_tint = mixed(information, panel, badge_tint);
/// A Core Prime badge's fill.
inline constexpr Colour brand_tint = mixed(brand, panel, badge_tint);
/// The soft ring round a focused text field.
inline constexpr Colour field_ring = mixed(accent, panel, field_ring_tint);
/// A key's orders tint: the accent.
inline constexpr Colour category_orders{&Tones::accent};
/// A key's selection tint.
inline constexpr Colour category_selection{&Tones::category_selection};
/// A key's pointer tint: the selection tint.
inline constexpr Colour category_pointer{&Tones::category_selection};
/// A key's groups tint.
inline constexpr Colour category_groups{&Tones::category_groups};
/// A key's camera tint.
inline constexpr Colour category_camera{&Tones::category_camera};
/// A key's building tint: the lock colour.
inline constexpr Colour category_building{&Tones::lock};
/// A key's game tint.
inline constexpr Colour category_game{&Tones::category_game};
/// A key's chat tint.
inline constexpr Colour category_chat{&Tones::category_chat};
/// A key's window tint: the game tint.
inline constexpr Colour category_window{&Tones::category_game};
/// A key's hacks tint.
inline constexpr Colour category_hacks{&Tones::category_hacks};
/// A key's mod tint.
inline constexpr Colour category_mod{&Tones::category_mod};
/// A key's developer tint.
inline constexpr Colour category_developer{&Tones::category_developer};
/// The OA badge's plate. The same colour in every table.
inline constexpr Colour oa_plate{&Tones::oa_plate};
/// The bone's outline. The same colour in every table.
inline constexpr Colour bone_outline{&Tones::bone_outline};
/// The bone's fill. The same colour in every table.
inline constexpr Colour bone_fill{&Tones::bone_fill};
/// Absolute black. The same in every table: a glyph's ink on a light
/// face, and the matte behind a card's picture.
inline constexpr Colour black{&Tones::black};
/// Absolute white. The same in every table: a glyph's ink on a dark face.
inline constexpr Colour white{&Tones::white};
/// The panel of the keys overlay over a battle, which shows through it. Its
/// words are the dialogs', so a table with dark letters has a light panel here.
inline constexpr Colour overlay_panel{&Tones::overlay_panel};
/// The heading of a mouse button whose binding the player changed.
inline constexpr Colour changed_title{&Tones::changed_title};

} // namespace colour

/// The Game files screen and the folder chooser. Most names are one of the
/// dialog's tokens; the bars' fills are this screen's own.
namespace screen_colour {

/// The screen behind everything.
inline constexpr Colour background{&Tones::panel};
/// Cards, rows and sheets: the hover surface, a step above the screen.
inline constexpr Colour panel{&Tones::hover};
/// Outlines and dividers: the dialog's control border.
inline constexpr Colour line{&Tones::control_border};
/// Text: the dialog's text.
inline constexpr Colour text{&Tones::text};
/// Quieter text: the dialog's tertiary text.
inline constexpr Colour dim{&Tones::text_tertiary};
/// The main button, found and done.
inline constexpr Colour green{&Tones::accent};
/// Warnings: the dialog's lock.
inline constexpr Colour amber{&Tones::lock};
/// Problems and removals: the dialog's danger.
inline constexpr Colour red{&Tones::danger};
/// The main button's text, dark ink on the green fill.
inline constexpr Colour ink{&Tones::on_accent};
/// A plain button's text.
inline constexpr Colour button_text{&Tones::text_secondary};
/// The header bar, a little darker than the screen behind it.
inline constexpr Colour header{&Tones::files_header};
/// A banner: the panel warmed towards amber.
inline constexpr Colour banner{&Tones::files_banner};
/// A banner's outline.
inline constexpr Colour banner_edge{&Tones::files_banner_edge};
/// A progress bar's track, darker than the background.
inline constexpr Colour track{&Tones::files_track};

} // namespace screen_colour

/// The touch controls. Each token is a tone of its own, also where a table
/// gives it a screen token's value. Greyed items keep one opacity in every
/// table.
namespace hud_colour {

/// Panels and buttons, at 85 percent opacity.
inline constexpr Colour panel{&Tones::hud_panel};
/// Sheets and the radial's ring: darker and nearly opaque.
inline constexpr Colour sheet{&Tones::hud_sheet};
/// An empty cell of the drawer or the MORE sheet.
inline constexpr Colour cell{&Tones::hud_cell};
/// A control a finger rests on.
inline constexpr Colour pressed{&Tones::hud_pressed};
/// The hairline round panels and buttons.
inline constexpr Colour edge{&Tones::hud_edge};
/// Lit, latched and armed controls.
inline constexpr Colour lit{&Tones::hud_lit};
/// A lit control a finger rests on.
inline constexpr Colour lit_pressed{&Tones::hud_lit_pressed};
/// Labels and icons on a lit control.
inline constexpr Colour ink{&Tones::hud_ink};
/// Labels and icons.
inline constexpr Colour label{&Tones::hud_label};
/// The quieter text of the drawer's caption and page dots.
inline constexpr Colour quiet{&Tones::hud_quiet};
/// SELF-DESTRUCT · HOLD's red: its edge, and its fill as the hold fills it.
inline constexpr Colour danger{&Tones::hud_danger};
/// SELF-DESTRUCT · HOLD's panel before its hold fills it.
inline constexpr Colour danger_panel{&Tones::hud_danger_panel};
/// SELF-DESTRUCT · HOLD's label before its hold fills it.
inline constexpr Colour danger_label{&Tones::hud_danger_label};
/// The lines between the radial's wedges.
inline constexpr Colour wedge_gap{&Tones::hud_wedge_gap};
/// Greyed items show at this opacity, in every table.
inline constexpr float greyed_opacity = 0.4F;

} // namespace hud_colour

/// How far the main menu is darkened under the dialog, in 256ths.
inline constexpr uint32_t menu_backdrop_opacity = 159;
/// How far a coach mark's spotlight dims the layer, in 256ths: 74 percent
/// of the backdrop, to the nearest 256th (189 / 256).
inline constexpr uint32_t spotlight_opacity = 189;
/// How far the in-game menu's column is darkened beside the dialog, in 256ths.
inline constexpr uint32_t ingame_backdrop_opacity = 128;
/// How far a locked row is faded into the panel, in 256ths.
inline constexpr uint32_t locked_fade = 115;
/// How far the accent tints a selected list row's face, in 256ths.
inline constexpr uint32_t selected_tint = 15;

/// The levels of the type scale. The modern look draws each at its class's
/// size (Metrics::title_size and the rest); the classic look, the game's
/// bitmap fonts at their two sizes, draws a title and a label in the
/// regular font and body text and small text in the small one
/// (classic_font in oa/ui/kit/text.hpp).
enum class TextLevel : uint8_t {
    title, ///< a page's title; a window's title has a step of its own (Metrics::window_title_size)
    label, ///< a row's label, a button's and a tab's caption
    body,  ///< a paragraph, a hint
    small, ///< an aside, a count, an eyebrow
};

/// A size class's metrics, in points. Kit 2's sizes come first: the type
/// and spacing scales, the shapes' radii, the focus ring and the controls'
/// sizes, each class's own and worked out from its spacing base (space):
/// the window padding is three spaces, rows are a space and a half apart
/// and sections three spaces. The members after them are the sizes the
/// screens are laid out with until each moves to Kit 2's: the settings
/// dialog's, its notices' and its prompts', 0.7.3's at Compact, with
/// Regular and Large giving the dialog, its notices and its prompts more
/// room and keeping every other size Compact's.
struct Metrics {
    /// A page's title's size in the modern look.
    int32_t title_size{};
    /// A window's title's size in the modern look: the title and its second
    /// word in the window's header band, in proportion with that band.
    int32_t window_title_size{};
    /// A label's size in the modern look: a row's label, a button's caption.
    int32_t label_size{};
    /// Body text's size in the modern look: a paragraph, a hint.
    int32_t body_size{};
    /// Small text's size in the modern look: an aside, a count, an eyebrow.
    int32_t small_size{};
    /// The spacing base: every gap is a multiple of it.
    int32_t space{};
    /// The points between two rows of a list or a page.
    int32_t row_gap{};
    /// The points between two sections of a page.
    int32_t section_gap{};
    /// A keycap's corners' radius.
    int32_t keycap_radius{};
    /// A control's corners' radius: a button, a field, a drop-down.
    int32_t control_radius{};
    /// A card's corners' radius: a card, a hover card, an open menu.
    int32_t card_radius{};
    /// A window's corners' radius.
    int32_t window_radius{};
    /// A dialog's corners' radius: a notice, a question.
    int32_t dialog_radius{};
    /// The keyboard focus ring's thickness. The ring lies inside the
    /// focus_inset points the screens keep round a control, its rest clear
    /// between the ring and the control.
    int32_t focus_ring{};
    /// Kit 2's control height: a button, a drop-down, a segmented strip.
    int32_t control_height{};
    /// Kit 2's list row height.
    int32_t row_height{};
    /// Kit 2's text field height.
    int32_t text_field_height{};
    /// Kit 2's filter chip height: a pill on its own that turns a filter on and off.
    int32_t filter_chip_height{};
    /// Kit 2's tab strip height.
    int32_t tab_strip_height{};
    /// Kit 2's window padding: three spaces.
    int32_t window_padding{};
    /// Kit 2's window header height: the title band, holding a Compact control.
    int32_t window_header_height{};
    /// Kit 2's window footer height: the button band, holding every class's controls.
    int32_t window_footer_height{};
    /// A switch track's width: a pill with a round knob, at its area's right.
    int32_t switch_track_width{};
    /// A switch track's height, where its area gives it the room.
    int32_t switch_height{};
    /// A status badge's height: a rounded word on a tinted fill.
    int32_t badge_height{};
    /// The raised edge's width.
    int32_t edge{};
    /// The header's height, under the top edge.
    int32_t header_height{};
    /// The footer's height, over the bottom edge.
    int32_t footer_height{};
    /// The space between a panel's edge and what it holds.
    int32_t padding{};
    /// The header mark's top row.
    int32_t mark_top{};
    /// The header mark's side.
    int32_t mark_side{};
    /// The OA mark's outlined square, which stands in for the icon.
    int32_t mark_square{};
    /// The space between the header's mark and the title.
    int32_t header_gap{};
    /// Extra columns after each glyph of a heading.
    int32_t heading_tracking{};
    /// A footer button's height.
    int32_t button_height{};
    /// OK's and Cancel's width.
    int32_t button_width{};
    /// The columns between OK and Cancel.
    int32_t button_gap{};
    /// The columns between a control and its keyboard focus ring.
    int32_t focus_inset{};
    /// A line's height in the small font.
    int32_t small_line{};
    /// A line's height in the regular font.
    int32_t regular_line{};
    /// An Off/On switch's area's width: its track lies at the area's right.
    int32_t switch_width{};
    /// A slider knob's width.
    int32_t knob_width{};
    /// A slider knob's height.
    int32_t knob_height{};
    /// A slider track's height.
    int32_t track_height{};
    /// A slider track's top row within the slider's area.
    int32_t track_offset{};
    /// A stop mark's height.
    int32_t stop_height{};
    /// A stop mark's top row within the slider's area.
    int32_t stop_offset{};
    /// Stop marks are drawn only this many columns or more apart.
    int32_t least_stop_spacing{};
    /// The columns between a drop-down field's left edge and its text.
    int32_t choice_text_inset{};
    /// The columns a drop-down field keeps at its right for its arrow.
    int32_t choice_arrow_room{};
    /// The drop-down's arrow's width.
    int32_t choice_arrow_width{};
    /// The drop-down's arrow's height.
    int32_t choice_arrow_height{};
    /// An open drop-down list's item's height.
    int32_t choice_item_height{};
    /// The most items an open drop-down list shows at once.
    int32_t most_shown_choices{};
    /// The columns between an open list item's left edge and its text.
    int32_t choice_item_text_inset{};
    /// The padlock's width.
    int32_t padlock_width{};
    /// The padlock's height.
    int32_t padlock_height{};
    /// The columns between the padlock and its text.
    int32_t padlock_gap{};
    /// A scroll bar's thumb's width.
    int32_t scroll_thumb_width{};
    /// A scroll bar's thumb's least height.
    int32_t least_thumb_height{};
    /// The columns and rows between the OA button's sides and its icon.
    int32_t button_icon_inset{};
    /// How far a held OA button's icon moves right and down.
    int32_t button_icon_press{};
    /// The OA button's outlined square, as this share of its side.
    int32_t button_square_numerator{};
    /// The denominator of the OA button's outlined square's share.
    int32_t button_square_denominator{};
    /// The least columns between the large OA mark and its square's outline.
    int32_t large_mark_margin{};
    /// A list row's height in its full form: a badge, a title and a line.
    int32_t list_row_height{};
    /// The largest side of a list row's badge.
    int32_t list_row_badge{};
    /// A list row's height in its short form: the Mods row's.
    int32_t short_list_row_height{};
    /// The columns between a list row's edges and its badge, text and chip.
    int32_t list_row_inset{};
    /// The rows from the top of a list row's text to its title's line.
    int32_t list_row_title_top{};
    /// The rows from the top of a list row's text to its first line under the title.
    int32_t list_row_line_top{};
    /// The columns between a row's title and its byline, and before its aside and its chip.
    int32_t list_row_gap{};
    /// The rows a list row tall enough for them keeps clear between its
    /// title's line and the line under it, and between its last line and its tags.
    int32_t list_row_line_gap{};
    /// A hairline's thickness: a blank badge's dashes.
    int32_t hairline{};
    /// A blank badge's dashes' length.
    int32_t badge_dash{};
    /// The space between a blank badge's dashes.
    int32_t badge_dash_gap{};
    /// A chip's height: a row's chip and its tags, and a pill.
    int32_t chip_height{};
    /// The columns between a chip's edges and its text.
    int32_t chip_padding{};
    /// The columns between two chips side by side.
    int32_t chip_gap{};
    /// A state icon's side: a chip that shows one is this square.
    int32_t state_icon_side{};
    /// A strip of tabs' height.
    int32_t tab_height{};
    /// The columns between a tab's edges and its caption and count.
    int32_t tab_padding{};
    /// Extra columns after each glyph of a tab's caption.
    int32_t tab_tracking{};
    /// The rows of the accent rule under the selected tab.
    int32_t tab_rule{};
    /// A tab's count's height.
    int32_t tab_count_height{};
    /// The columns between a tab's count's edges and its digits.
    int32_t tab_count_padding{};
    /// The columns between a tab's caption and its count.
    int32_t tab_count_gap{};
    /// A text field's height.
    int32_t field_height{};
    /// The columns between a text field's edges and its text, and around its magnifier.
    int32_t field_inset{};
    /// The magnifier's side, before a search field's text.
    int32_t magnifier_side{};
    /// The text caret's width.
    int32_t caret_width{};
    /// The narrowest a card may be and still add a column.
    int32_t card_least_width{};
    /// The points between two cards.
    int32_t card_gap{};
    /// The points between a card's edges and its preview and text, and its preview's edges and its chips.
    int32_t card_inset{};
    /// The points between a hover card's edges and its lines, and between its columns.
    int32_t hover_card_padding{};
    /// How far a hover card's arrow reaches out of its edge.
    int32_t hover_card_arrow{};
    /// A notice's or a question's first row of text: under the header, its
    /// rule and ten rows more.
    int32_t text_top{};
    /// The rows between two paragraphs of a notice or a question.
    int32_t paragraph_gap{};
    /// The rows between a notice's last line of text and the footer's rule.
    int32_t text_bottom_gap{};
    /// The width of a notice's button that opens its folder.
    int32_t open_width{};
    /// The columns a question button's caption keeps clear on its two sides together.
    int32_t prompt_button_padding{};
    /// A progress bar's height.
    int32_t progress_bar_height{};
    /// The rows between a settings row's rule and its label line, and under
    /// its last part. Developer's own rows keep half of it.
    int32_t row_padding{};
    /// The columns kept clear between a row's label and the control or lock
    /// beside it, and between a lock and the control it stands beside.
    int32_t label_gap{};
    /// The rows between a row's label line and its first hint line.
    int32_t hint_gap{};
    /// The rows added between two lines of a hint while the words are drawn
    /// in the modern fonts, whose ideographs stand as tall as a hint line.
    int32_t tall_hint_line_gap{};
    /// The most lines a hint takes.
    int32_t most_hint_lines{};
    /// The most lines a notice under a row's label takes.
    int32_t most_notice_lines{};
    /// The rows between a row's last hint line and its slider, drop-down
    /// field or text field.
    int32_t slider_gap{};
    /// A slider line's height: the track with its knob and stops, and the value.
    int32_t slider_line_height{};
    /// The width of a slider's value, right of its track.
    int32_t slider_value_width{};
    /// The columns between a slider's track and its value.
    int32_t slider_value_gap{};
    /// A lock's width: the padlock and its text, on a row's label line.
    int32_t lock_width{};
    /// A drop-down's field's width, and a row's text field's.
    int32_t choice_width{};
    /// A wide drop-down's field's width: room for the longest choice a
    /// settings row offers, in the regular font with the field's inset and arrow.
    int32_t wide_choice_width{};
    /// A row's own button's width, on its label line: MANAGE…'s.
    int32_t button_row_width{};
    /// The widths of a row of buttons on its label line, left to right: Your
    /// files' SAVES, SCREENSHOTS and MODS.
    std::array<int32_t, 3> folder_button_widths{};
    /// The columns between two buttons of a row.
    int32_t folder_button_gap{};
    /// The settings dialog's width.
    int32_t dialog_width{};
    /// The settings dialog's height.
    int32_t dialog_height{};
    /// The settings dialog's nav list's width, from its left edge: the
    /// content column starts right of it.
    int32_t nav_width{};
    /// The most characters a line of a host's text under a settings row
    /// holds, broken between words: what fits the content column's width in
    /// the small font.
    int32_t hint_line_characters{};
    /// A notice's or a question's width.
    int32_t notice_width{};
    /// A notice's or a question's least height; it grows with its text.
    int32_t least_notice_height{};
    /// A notice's or a question's greatest height: what the class's least
    /// window holds with a margin. Text below it is cut.
    int32_t greatest_notice_height{};
    /// A language card's width, in points. The design's card is 232 points
    /// wide at Large; Regular and Compact keep that card's proportions.
    int32_t language_card_width{};
    /// A language card's height, in points. The design's card is 304 points
    /// tall at Large.
    int32_t language_card_height{};
    /// How far a carousel's next card sits to the right of the one before
    /// it, in points. At Large this is the design's 236.
    int32_t carousel_step{};
    /// Tells whether two sets of metrics hold the same sizes.
    friend constexpr bool operator==(const Metrics&, const Metrics&) = default;
};

/// One size class's steps on Kit 2's scales: its type sizes, its spacing
/// base, its radii, its controls' sizes and its window title's size.
struct ClassScale {
    int32_t title_size{};         ///< a title's size
    int32_t label_size{};         ///< a label's size
    int32_t body_size{};          ///< body text's size
    int32_t small_size{};         ///< small text's size
    int32_t space{};              ///< the spacing base
    int32_t keycap_radius{};      ///< a keycap's radius
    int32_t control_radius{};     ///< a control's radius
    int32_t card_radius{};        ///< a card's radius
    int32_t window_radius{};      ///< a window's radius
    int32_t dialog_radius{};      ///< a dialog's radius
    int32_t control_height{};     ///< the control height
    int32_t row_height{};         ///< a list row's height
    int32_t text_field_height{};  ///< a text field's height
    int32_t filter_chip_height{}; ///< a filter chip's height
    int32_t tab_strip_height{};   ///< a tab strip's height
    int32_t window_title_size{};  ///< a window's title's size
};

/// Compact's steps on Kit 2's scales. A window's title is 14 points in
/// Compact's 26-point header band.
inline constexpr ClassScale compact_scale{
    17, 14, 13, 12, 4, 5, 6, 8, 10, 12, 28, 36, 30, 24, 32, 14
};
/// Regular's steps on Kit 2's scales. A window's title is 16 points in the
/// 36-point window header.
inline constexpr ClassScale regular_scale{
    20, 15, 14, 12, 6, 6, 7, 9, 11, 13, 34, 40, 36, 26, 38, 16
};
/// Large's steps on Kit 2's scales. A window's title is 17 points in the
/// 36-point window header.
inline constexpr ClassScale large_scale{
    24, 16, 15, 13, 8, 6, 8, 10, 12, 14, 38, 44, 40, 28, 44, 17
};

/// Returns metrics with a class's steps on Kit 2's scales and what follows
/// from them: the window padding three spaces, rows a space and a half
/// apart and sections three spaces apart. The screens' own sizes are kept.
///
/// @param base the metrics whose other sizes are kept
/// @param scale the class's steps
/// @return the metrics
[[nodiscard]] constexpr Metrics scaled(Metrics base, const ClassScale& scale) noexcept {
    base.title_size = scale.title_size;
    base.window_title_size = scale.window_title_size;
    base.label_size = scale.label_size;
    base.body_size = scale.body_size;
    base.small_size = scale.small_size;
    base.space = scale.space;
    base.row_gap = scale.space * 3 / 2;
    base.section_gap = scale.space * 3;
    base.window_padding = scale.space * 3;
    base.keycap_radius = scale.keycap_radius;
    base.control_radius = scale.control_radius;
    base.card_radius = scale.card_radius;
    base.window_radius = scale.window_radius;
    base.dialog_radius = scale.dialog_radius;
    base.control_height = scale.control_height;
    base.row_height = scale.row_height;
    base.text_field_height = scale.text_field_height;
    base.filter_chip_height = scale.filter_chip_height;
    base.tab_strip_height = scale.tab_strip_height;
    return base;
}

/// Compact metrics: Kit 2's Compact steps (controls 28 points high, list
/// rows 36, text fields 30, filter chips 24, tab strips 32), and the
/// settings dialog's sizes at 0.7.3, exactly, with the sizes of the
/// controls it does not have.
inline constexpr Metrics compact_metrics = scaled(
    Metrics{
        .focus_ring = 1,
        .window_header_height = 36,
        .window_footer_height = 48,
        .switch_track_width = 42,
        .switch_height = 24,
        .badge_height = 22,
        .edge = 1,
        .header_height = 26,
        .footer_height = 32,
        .padding = 12,
        .mark_top = 4,
        .mark_side = 20,
        .mark_square = 13,
        .header_gap = 6,
        .heading_tracking = 1,
        .button_height = 17,
        .button_width = 52,
        .button_gap = 5,
        .focus_inset = 2,
        .small_line = 12,
        .regular_line = 16,
        .switch_width = 52,
        .knob_width = 7,
        .knob_height = 12,
        .track_height = 4,
        .track_offset = 4,
        .stop_height = 2,
        .stop_offset = 12,
        .least_stop_spacing = 4,
        .choice_text_inset = 6,
        .choice_arrow_room = 16,
        .choice_arrow_width = 7,
        .choice_arrow_height = 4,
        .choice_item_height = 16,
        .most_shown_choices = 8,
        .choice_item_text_inset = 12,
        .padlock_width = 5,
        .padlock_height = 7,
        .padlock_gap = 3,
        .scroll_thumb_width = 5,
        .least_thumb_height = 16,
        .button_icon_inset = 3,
        .button_icon_press = 1,
        .button_square_numerator = 20,
        .button_square_denominator = 32,
        .large_mark_margin = 2,
        .list_row_height = 36,
        .list_row_badge = 28,
        .short_list_row_height = 28,
        .list_row_inset = 4,
        .list_row_title_top = 1,
        .list_row_line_top = 15,
        .list_row_gap = 6,
        .list_row_line_gap = 3,
        .hairline = 1,
        .badge_dash = 2,
        .badge_dash_gap = 1,
        .chip_height = 14,
        .chip_padding = 6,
        .chip_gap = 4,
        .state_icon_side = 14,
        .tab_height = 18,
        .tab_padding = 10,
        .tab_tracking = 1,
        .tab_rule = 2,
        .tab_count_height = 12,
        .tab_count_padding = 3,
        .tab_count_gap = 4,
        .field_height = 16,
        .field_inset = 4,
        .magnifier_side = 12,
        .caret_width = 1,
        .card_least_width = 120,
        .card_gap = 6,
        .card_inset = 4,
        .hover_card_padding = 6,
        .hover_card_arrow = 5,
        .text_top = 38,
        .paragraph_gap = 6,
        .text_bottom_gap = 10,
        .open_width = 96,
        .prompt_button_padding = 16,
        .progress_bar_height = 8,
        .row_padding = 8,
        .label_gap = 8,
        .hint_gap = 2,
        .tall_hint_line_gap = 3,
        .most_hint_lines = 2,
        .most_notice_lines = 4,
        .slider_gap = 4,
        .slider_line_height = 14,
        .slider_value_width = 110,
        .slider_value_gap = 10,
        .lock_width = 148,
        .choice_width = 200,
        .wide_choice_width = 248,
        .button_row_width = 76,
        .folder_button_widths = {46, 82, 44},
        .folder_button_gap = 4,
        .dialog_width = 480,
        .dialog_height = 324,
        .nav_width = 144,
        .hint_line_characters = 50,
        .notice_width = 400,
        .least_notice_height = 150,
        .greatest_notice_height = 440,
        .language_card_width = 139,
        .language_card_height = 182,
        .carousel_step = 132,
    },
    compact_scale
);

/// Regular metrics: Kit 2's Regular steps (controls 34 points high, list
/// rows 40, text fields 36, filter chips 26, tab strips 38), and Compact's
/// sizes with a settings dialog of 720 by 486 points, 16 points of padding,
/// a nav list 176 points wide, 82 characters to a host's line under a row,
/// and notices and prompts 520 points wide and at most 500 tall. The
/// language card is 186 by 244, the design's card at four fifths, and the
/// carousel steps 177 points. Rows, text and the other controls keep
/// Compact's sizes, so the dialog shows more of them.
inline constexpr Metrics regular_metrics = [] {
    Metrics sized = scaled(compact_metrics, regular_scale);
    sized.dialog_width = 720;
    sized.dialog_height = 486;
    sized.padding = 16;
    sized.nav_width = 176;
    sized.hint_line_characters = 82;
    sized.notice_width = 520;
    sized.greatest_notice_height = 500;
    sized.language_card_width = 186;
    sized.language_card_height = 244;
    sized.carousel_step = 177;
    return sized;
}();

/// Large metrics: Kit 2's Large steps (controls 38 points high, list rows
/// 44, text fields 40, filter chips 28, tab strips 44), and Compact's sizes
/// with a settings dialog of 960 by 600 points, 20 points of padding, a nav
/// list 208 points wide, 114 characters to a host's line under a row, and
/// notices and prompts 600 points wide and at most 640 tall. The language
/// card is 232 by 304, the design's card, and the carousel steps 236
/// points, the design's step. Rows, text and the other controls keep
/// Compact's sizes.
inline constexpr Metrics large_metrics = [] {
    Metrics sized = scaled(compact_metrics, large_scale);
    sized.dialog_width = 960;
    sized.dialog_height = 600;
    sized.padding = 20;
    sized.nav_width = 208;
    sized.hint_line_characters = 114;
    sized.notice_width = 600;
    sized.greatest_notice_height = 640;
    sized.language_card_width = 232;
    sized.language_card_height = 304;
    sized.carousel_step = 236;
    return sized;
}();

/// How much room a layout has, from the points left after the scale: the
/// largest class whose settings dialog fits with class_margin points round
/// it (oa/ui/kit/layout.hpp).
enum class SizeClass : uint8_t {
    compact, ///< below 768 by 534 points: Regular's dialog does not fit
    regular, ///< from 768 by 534 points: Regular's 720 by 486 dialog fits
    large,   ///< from 1008 by 648 points: Large's 960 by 600 dialog fits
};

/// Returns a size class's metrics: compact_metrics, regular_metrics or
/// large_metrics. A screen takes its window's sizes from them.
///
/// @param size_class the size class
/// @return its metrics
[[nodiscard]] constexpr const Metrics& metrics_of(SizeClass size_class) noexcept {
    switch (size_class) {
    case SizeClass::regular:
        return regular_metrics;
    case SizeClass::large:
        return large_metrics;
    case SizeClass::compact:
        break;
    }
    return compact_metrics;
}

/// The least height, in points, of what a finger touches on a phone.
inline constexpr int32_t touch_target = 44;

/// Metrics on a phone: Compact's text and spacing with its controls, rows,
/// fields and tabs touch_target points high, for a window that takes the
/// phone's whole room.
inline constexpr Metrics phone_metrics = [] {
    Metrics sized = compact_metrics;
    sized.control_height = touch_target;
    sized.button_height = touch_target;
    sized.row_height = touch_target;
    sized.text_field_height = touch_target;
    sized.tab_strip_height = touch_target;
    sized.filter_chip_height = touch_target;
    sized.short_list_row_height = touch_target;
    sized.choice_item_height = touch_target;
    sized.header_height = touch_target;
    sized.window_header_height = touch_target;
    sized.window_footer_height = touch_target + 2 * compact_metrics.space;
    return sized;
}();

/// Returns the radius of a control's corners from its height: the radius
/// of the class whose controls are that tall, and for a control shorter
/// than Compact's, Compact's radius in proportion, at least 2 points.
///
/// @param height the control's height, in points
/// @return the radius, in points
[[nodiscard]] constexpr int32_t control_radius_for(int32_t height) noexcept {
    if (height >= large_metrics.control_height)
        return large_metrics.control_radius;
    if (height >= regular_metrics.control_height)
        return regular_metrics.control_radius;
    if (height >= compact_metrics.control_height)
        return compact_metrics.control_radius;
    return std::max(
        height * compact_metrics.control_radius / compact_metrics.control_height, int32_t{2}
    );
}

/// Returns the radius of a keycap's corners from its height: Compact's
/// keycap radius, held to a third of the keycap's height.
///
/// @param height the keycap's height, in points
/// @return the radius, in points
[[nodiscard]] constexpr int32_t keycap_radius_for(int32_t height) noexcept {
    return std::clamp(height / 3, int32_t{1}, compact_metrics.keycap_radius);
}

} // namespace oa::ui::kit
