// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Provisional: this header changes whenever OA's screens need it to, until the kit is declared stable (src/ui/kit/README.md).

// The OA UI kit's colours, Kit 2's type, spacing and shape scales, and the
// metrics of its three size classes, Compact, Regular and Large: each
// class's steps on those scales, and the sizes the screens are laid out
// with until they move to Kit 2's. One point is one pixel of the 640 by 480
// picture. Each colour token is read from the active tone set: Total
// Annihilation, Kingdoms, or the neutral set shown before a game is chosen.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace oa::ui::kit {

/// A colour: red, green, blue and opacity, each 0 to 255.
struct Colour {
    uint8_t r{};    ///< red
    uint8_t g{};    ///< green
    uint8_t b{};    ///< blue
    uint8_t a{255}; ///< opacity; 255 is opaque
    friend constexpr bool operator==(Colour, Colour) = default;
};

/// Returns a colour as the artless painter takes one, its opacity dropped.
///
/// @param colour the colour
/// @return red, green and blue
[[nodiscard]] constexpr std::array<uint8_t, 3> rgb(Colour colour) noexcept {
    return {colour.r, colour.g, colour.b};
}

/// Returns one opaque colour laid over another at a share, each channel
/// rounded to the nearest whole value: the tinted fills of badges and
/// chips, worked out once.
///
/// @param ink the colour laid over
/// @param ground the colour under it
/// @param share the ink's share, in 256ths
/// @return the mixed colour, opaque
[[nodiscard]] constexpr Colour mixed(Colour ink, Colour ground, uint32_t share) noexcept {
    const uint32_t kept = 256U - share;
    const auto channel = [share, kept](uint8_t over, uint8_t under) {
        return static_cast<uint8_t>((over * share + under * kept + 128U) / 256U);
    };
    return {channel(ink.r, ground.r), channel(ink.g, ground.g), channel(ink.b, ground.b)};
}

/// How far a badge's or a chip's colour tints its fill, in 256ths: 16 percent.
inline constexpr uint32_t badge_tint = 41;
/// How far a focused text field's soft ring carries the accent, in 256ths.
inline constexpr uint32_t field_ring_tint = 64;

/// Which set of colour tokens the kit draws with. A screen that never
/// chooses one keeps Total Annihilation.
enum class ToneSet : uint8_t {
    total_annihilation, ///< the colours the screens have drawn
    kingdoms,           ///< the Kingdoms recolour: light parchment, letter bronze
    neutral,            ///< the grey set shown before a game is chosen
};

/// One colour a token reads. An alias names another slot. A tint is mixed
/// from the set's own colours as it is read.
enum class ToneSlot : uint16_t {
    band,
    list,
    panel,
    hover,
    list_selected,
    rule,
    strong_edge,
    edge_dark,
    text,
    text_secondary,
    text_tertiary,
    accent,
    accent_light,
    accent_held,
    on_accent,
    filled,
    filled_light,
    filled_held,
    control_border,
    control_hover,
    switch_idle,
    raised,
    raised_hover,
    raised_border_hover,
    chip_face,
    lock,
    backdrop,
    chosen_card,
    chosen_card_hover,
    step_coming,
    spot_ring,
    danger,
    information,
    brand_light,
    brand,
    brand_shade,
    category_selection,
    category_groups,
    category_camera,
    category_game,
    category_chat,
    category_hacks,
    category_mod,
    category_developer,
    oa_plate,
    bone_outline,
    bone_fill,
    black,
    white,
    hud_panel,
    hud_sheet,
    hud_cell,
    hud_pressed,
    hud_edge,
    hud_lit,
    hud_lit_pressed,
    hud_ink,
    hud_label,
    hud_quiet,
    hud_danger,
    hud_danger_panel,
    hud_danger_label,
    hud_wedge_gap,
    ok_tint,
    caution_tint,
    danger_tint,
    information_tint,
    brand_tint,
    field_ring,
};

/// Returns the tone set a colour token is read from.
///
/// @return the active set
[[nodiscard]] ToneSet active_tone_set() noexcept;

/// Draws later reads of every colour token from one set.
///
/// @param set the set to draw with
void set_active_tone_set(ToneSet set) noexcept;

/// Selects a tone set until it goes out of scope, then restores the one
/// that was active.
class ToneSetGuard {
  public:

    /// Remembers the active set and selects another.
    ///
    /// @param set the set to draw with
    explicit ToneSetGuard(ToneSet set) noexcept : previous_{active_tone_set()} {
        set_active_tone_set(set);
    }

    /// Restores the set this guard remembered.
    ~ToneSetGuard() { set_active_tone_set(previous_); }

    ToneSetGuard(const ToneSetGuard&) = delete;
    ToneSetGuard& operator=(const ToneSetGuard&) = delete;

  private:

    ToneSet previous_{};
};

/// One channel of a colour token, read from the active tone set.
class ToneChannel {
  public:

    /// One channel of a slot.
    ///
    /// @param slot which colour
    /// @param member which channel of Colour
    constexpr ToneChannel(ToneSlot slot, uint8_t Colour::* member) noexcept
        : slot_{slot}, member_{member} {}

    /// The channel in the active tone set, 0 to 255.
    ///
    /// @return the channel
    [[nodiscard]] operator uint8_t() const noexcept;

  private:

    ToneSlot slot_{};
    uint8_t Colour::* member_{};
};

/// A named colour. Reading it, or one of its channels, takes the colour
/// from the tone set that is active.
class ToneToken {
    // Declared before the channels so each channel copies a slot that is
    // already set. A copied token keeps that slot in the channel itself.
    ToneSlot slot_{};

  public:

    /// A token for one slot.
    ///
    /// @param slot which colour
    constexpr explicit ToneToken(ToneSlot slot) noexcept : slot_{slot} {}

    /// The colour in the active tone set.
    ///
    /// @return red, green, blue and opacity
    [[nodiscard]] Colour get() const noexcept;

    /// The colour in the active tone set.
    ///
    /// @return red, green, blue and opacity
    [[nodiscard]] operator Colour() const noexcept;

    /// Red in the active tone set, 0 to 255.
    ToneChannel r{slot_, &Colour::r};
    /// Green in the active tone set, 0 to 255.
    ToneChannel g{slot_, &Colour::g};
    /// Blue in the active tone set, 0 to 255.
    ToneChannel b{slot_, &Colour::b};
    /// Opacity in the active tone set, 0 to 255. 255 is opaque.
    ToneChannel a{slot_, &Colour::a};

    /// Two tokens match when the active set gives them the same colour.
    ///
    /// @param left one token
    /// @param right the other
    /// @return true when the colours match
    [[nodiscard]] friend bool operator==(ToneToken left, ToneToken right) noexcept {
        return left.get() == right.get();
    }

    /// A token matches a colour when the active set gives it that colour.
    ///
    /// @param token the token
    /// @param colour the colour
    /// @return true when they match
    [[nodiscard]] friend bool operator==(ToneToken token, Colour colour) noexcept {
        return token.get() == colour;
    }
};

/// The colours of OA's own screens: the settings dialog, its notices and
/// prompts, the Library, the key editor, the pickers, first run and the OA
/// button. Reading a token returns its colour in the active tone set. The
/// surfaces are one ramp from the bars (s0) to the selected entry (s4).
/// An alias names another token's slot, so the two cannot drift apart. A
/// tint is that colour laid over the raised surface, mixed as it is read.
namespace colour {

/// The bars and wells (s0): the header's and the footer's face.
inline constexpr ToneToken band{ToneSlot::band};
/// Panels and lists (s1): the section list's face.
inline constexpr ToneToken list{ToneSlot::list};
/// Raised surfaces (s2): the dialog's face, cards and raised buttons.
inline constexpr ToneToken panel{ToneSlot::panel};
/// Hover (s3): an entry, a row or a button under the pointer.
inline constexpr ToneToken hover{ToneSlot::hover};
/// Selected (s4): the selected section's entry, a chosen chip.
inline constexpr ToneToken list_selected{ToneSlot::list_selected};
/// The hairline rules between parts.
inline constexpr ToneToken rule{ToneSlot::rule};
/// The strong edge: a raised button's border and the window's outline.
inline constexpr ToneToken strong_edge{ToneSlot::strong_edge};
/// The raised edges' light side, top and left.
inline constexpr ToneToken edge_light{ToneSlot::strong_edge};
/// The raised edges' dark side, bottom and right.
inline constexpr ToneToken edge_dark{ToneSlot::edge_dark};
/// Primary text: labels, values and the title.
inline constexpr ToneToken text{ToneSlot::text};
/// Secondary text: captions of raised buttons and entries not selected.
inline constexpr ToneToken text_secondary{ToneSlot::text_secondary};
/// Tertiary text: hints and quiet words.
inline constexpr ToneToken text_tertiary{ToneSlot::text_tertiary};
/// Hints and the title's last word.
inline constexpr ToneToken hint{ToneSlot::text_tertiary};
/// The section heading, the version and a hack's id under its title.
inline constexpr ToneToken quiet{ToneSlot::text_tertiary};
/// The list's entries that are not selected.
inline constexpr ToneToken list_text{ToneSlot::text_secondary};
/// The accent: what is selected, On, the slider's filled track and OK.
inline constexpr ToneToken accent{ToneSlot::accent};
/// The accent's lighter edge, the accent under the pointer, and the focus ring.
inline constexpr ToneToken accent_light{ToneSlot::accent_light};
/// The accent while it is held.
inline constexpr ToneToken accent_held{ToneSlot::accent_held};
/// Text on the accent.
inline constexpr ToneToken on_accent{ToneSlot::on_accent};
/// The keyboard focus ring.
inline constexpr ToneToken focus{ToneSlot::accent_light};
/// A filled button's face: the accent, deep enough to carry the white text.
inline constexpr ToneToken filled{ToneSlot::filled};
/// A filled button's face under the pointer.
inline constexpr ToneToken filled_light{ToneSlot::filled_light};
/// A filled button's face while it is held.
inline constexpr ToneToken filled_held{ToneSlot::filled_held};
/// The well of a level strip, a slider's track, a drop-down and a text field.
inline constexpr ToneToken well{ToneSlot::band};
/// The border of a switch, a level strip, a slider's track and a field.
inline constexpr ToneToken control_border{ToneSlot::control_border};
/// That border under the pointer.
inline constexpr ToneToken control_hover{ToneSlot::control_hover};
/// An Off switch's track.
inline constexpr ToneToken off_selected{ToneSlot::list_selected};
/// A disabled control's caption, and an Off switch's knob.
inline constexpr ToneToken switch_idle{ToneSlot::switch_idle};
/// A raised button's and a level's caption.
inline constexpr ToneToken button_text{ToneSlot::text_secondary};
/// A secondary button's raised face: a step lighter than the selected
/// surface, so it reads as a button on a band, a list or the panel alike.
inline constexpr ToneToken raised{ToneSlot::raised};
/// A secondary button's face under the pointer.
inline constexpr ToneToken raised_hover{ToneSlot::raised_hover};
/// A secondary button's face while it is held: pressed in, the hover surface.
inline constexpr ToneToken raised_held{ToneSlot::hover};
/// A secondary button's border, clear against its face and every surface.
inline constexpr ToneToken raised_border{ToneSlot::control_hover};
/// A secondary button's border under the pointer.
inline constexpr ToneToken raised_border_hover{ToneSlot::raised_border_hover};
/// A label chip's flat tint: a tag or a fact on a row, never a control.
/// Flatter and darker than a secondary button's face.
inline constexpr ToneToken chip_face{ToneSlot::chip_face};
/// A label chip's border, as clear as a secondary button's.
inline constexpr ToneToken chip_border{ToneSlot::control_hover};
/// Caution and locks: the padlock, the lock's text and the shared game's note.
inline constexpr ToneToken lock{ToneSlot::lock};
/// The colour the screen under the dialog is darkened with.
inline constexpr ToneToken backdrop{ToneSlot::backdrop};
/// The face of a choice card that is the chosen one. In Kingdoms the accent
/// is as dark as every border, so the card's face tells it from the others.
inline constexpr ToneToken chosen_card{ToneSlot::chosen_card};
/// That face under the pointer.
inline constexpr ToneToken chosen_card_hover{ToneSlot::chosen_card_hover};
/// The mark of a step that is still to come, beside the accent of those done.
inline constexpr ToneToken step_coming{ToneSlot::step_coming};
/// The ring round a button lit on a darkened screen, and the line that leads to it.
inline constexpr ToneToken spot_ring{ToneSlot::spot_ring};
/// Danger: a problem, a removal, a button that cannot be undone.
inline constexpr ToneToken danger{ToneSlot::danger};
/// Information: a release offered, a note.
inline constexpr ToneToken information{ToneSlot::information};
/// Online: a chip that says a thing is on the network.
inline constexpr ToneToken online{ToneSlot::information};
/// The brand gold's light, its top: only the OA mark, the window's brand
/// word and Core Prime badges wear the gold, never an action or a warning.
inline constexpr ToneToken brand_light{ToneSlot::brand_light};
/// The brand gold.
inline constexpr ToneToken brand{ToneSlot::brand};
/// The brand gold's shade, its foot.
inline constexpr ToneToken brand_shade{ToneSlot::brand_shade};
/// A badge's or a chip's fill that says all is well.
inline constexpr ToneToken ok_tint{ToneSlot::ok_tint};
/// A badge's or a chip's fill that asks for care.
inline constexpr ToneToken caution_tint{ToneSlot::caution_tint};
/// A badge's or a chip's fill that says something is wrong.
inline constexpr ToneToken danger_tint{ToneSlot::danger_tint};
/// A badge's or a chip's fill that informs.
inline constexpr ToneToken information_tint{ToneSlot::information_tint};
/// A Core Prime badge's fill.
inline constexpr ToneToken brand_tint{ToneSlot::brand_tint};
/// The soft ring round a focused text field.
inline constexpr ToneToken field_ring{ToneSlot::field_ring};
/// A key's orders tint: the accent.
inline constexpr ToneToken category_orders{ToneSlot::accent};
/// A key's selection tint.
inline constexpr ToneToken category_selection{ToneSlot::category_selection};
/// A key's pointer tint: the selection tint.
inline constexpr ToneToken category_pointer{ToneSlot::category_selection};
/// A key's groups tint.
inline constexpr ToneToken category_groups{ToneSlot::category_groups};
/// A key's camera tint.
inline constexpr ToneToken category_camera{ToneSlot::category_camera};
/// A key's building tint: the lock colour.
inline constexpr ToneToken category_building{ToneSlot::lock};
/// A key's game tint.
inline constexpr ToneToken category_game{ToneSlot::category_game};
/// A key's chat tint.
inline constexpr ToneToken category_chat{ToneSlot::category_chat};
/// A key's window tint: the game tint.
inline constexpr ToneToken category_window{ToneSlot::category_game};
/// A key's hacks tint.
inline constexpr ToneToken category_hacks{ToneSlot::category_hacks};
/// A key's mod tint.
inline constexpr ToneToken category_mod{ToneSlot::category_mod};
/// A key's developer tint.
inline constexpr ToneToken category_developer{ToneSlot::category_developer};
/// The OA badge's plate. The same colour in every tone set.
inline constexpr ToneToken oa_plate{ToneSlot::oa_plate};
/// The bone's outline. The same colour in every tone set.
inline constexpr ToneToken bone_outline{ToneSlot::bone_outline};
/// The bone's fill. The same colour in every tone set.
inline constexpr ToneToken bone_fill{ToneSlot::bone_fill};
/// Absolute black. The same in every tone set: a glyph's ink on a light
/// face, and the matte behind a card's picture.
inline constexpr ToneToken black{ToneSlot::black};
/// Absolute white. The same in every tone set: a glyph's ink on a dark face.
inline constexpr ToneToken white{ToneSlot::white};

} // namespace colour

/// The Game files screen and the folder chooser. Each name is one of the
/// dialog's tokens, so it follows the active tone set with that token.
namespace screen_colour {

/// The screen behind everything.
inline constexpr ToneToken background{ToneSlot::panel};
/// Cards, rows and sheets: the hover surface, a step above the screen.
inline constexpr ToneToken panel{ToneSlot::hover};
/// Outlines and dividers: the dialog's control border.
inline constexpr ToneToken line{ToneSlot::control_border};
/// Text: the dialog's text.
inline constexpr ToneToken text{ToneSlot::text};
/// Quieter text: the dialog's tertiary text.
inline constexpr ToneToken dim{ToneSlot::text_tertiary};
/// The main button, found and done.
inline constexpr ToneToken green{ToneSlot::accent};
/// Warnings: the dialog's lock.
inline constexpr ToneToken amber{ToneSlot::lock};
/// Problems and removals: the dialog's danger.
inline constexpr ToneToken red{ToneSlot::danger};
/// The main button's text, dark ink on the green fill.
inline constexpr ToneToken ink{ToneSlot::on_accent};
/// A plain button's text.
inline constexpr ToneToken button_text{ToneSlot::text_secondary};

} // namespace screen_colour

/// The touch controls. Each token is its own colour in the active tone set,
/// including where that colour matches a screen token. Greyed items keep
/// one opacity in every set.
namespace hud_colour {

/// Panels and buttons, at 85 percent opacity.
inline constexpr ToneToken panel{ToneSlot::hud_panel};
/// Sheets and the radial's ring: darker and nearly opaque.
inline constexpr ToneToken sheet{ToneSlot::hud_sheet};
/// An empty cell of the drawer or the MORE sheet.
inline constexpr ToneToken cell{ToneSlot::hud_cell};
/// A control a finger rests on.
inline constexpr ToneToken pressed{ToneSlot::hud_pressed};
/// The hairline round panels and buttons.
inline constexpr ToneToken edge{ToneSlot::hud_edge};
/// Lit, latched and armed controls.
inline constexpr ToneToken lit{ToneSlot::hud_lit};
/// A lit control a finger rests on.
inline constexpr ToneToken lit_pressed{ToneSlot::hud_lit_pressed};
/// Labels and icons on a lit control.
inline constexpr ToneToken ink{ToneSlot::hud_ink};
/// Labels and icons.
inline constexpr ToneToken label{ToneSlot::hud_label};
/// The quieter text of the drawer's caption and page dots.
inline constexpr ToneToken quiet{ToneSlot::hud_quiet};
/// SELF-DESTRUCT · HOLD's red: its edge, and its fill as the hold fills it.
inline constexpr ToneToken danger{ToneSlot::hud_danger};
/// SELF-DESTRUCT · HOLD's panel before its hold fills it.
inline constexpr ToneToken danger_panel{ToneSlot::hud_danger_panel};
/// SELF-DESTRUCT · HOLD's label before its hold fills it.
inline constexpr ToneToken danger_label{ToneSlot::hud_danger_label};
/// The lines between the radial's wedges.
inline constexpr ToneToken wedge_gap{ToneSlot::hud_wedge_gap};
/// Greyed items show at this opacity, in every tone set.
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
