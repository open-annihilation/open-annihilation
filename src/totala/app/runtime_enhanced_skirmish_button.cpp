// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The skirmish setup's Enhanced Mode switch. It is drawn as the battle
// room's switch is, in the setup's own art: a label "Enhanced Mode" over
// one of the setup's on and off buttons, with the OA stamp, reading
// "Revision 1" or "Off", its lamp green while On and red while Off. It
// stands right of SKIRMISH SETUP, in the title's strip, at the head of the
// rules column (Commander to Difficulty): as large as the column's own
// buttons, its edges theirs. Where a setup's own gadgets meet that place it
// stands just over the column instead, and where they meet that too, at the
// free place nearest the strip's, clear of every gadget. It is Settings ›
// Engine Limits › Enhanced Mode: a press, Return, Space or the pad's A turns
// that setting and saves it (Runtime::choose_enhanced_mode). While the
// settings' lock holds the setting, as --enhanced-mode or --no-enhanced-mode
// does for a run, the switch shows the run's choice grayed, and a press or
// those keys show its card, which gives the lock's words as Settings gives
// them. Tab reads it at the head of the setup's order, just before the
// column's first rule; Up from that rule reaches it too.

#include "enhanced_switch_screen.hpp"

#include "oa/app/runtime.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_state/oa_button_place.hpp"
#include "oa/ui/gui_input/tab_order.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {

namespace {

namespace kit = oa::ui::kit;
namespace place = oa::ui::frontend_state;
namespace room = oa::ui::frontend_renderer;
namespace gui = oa::ui::gui_layout;
namespace mode = oa::data::enhanced_mode;
namespace settings = oa::ui::engine_settings;

constexpr std::string_view screen_name = "enhanced-skirmish";

/// The rules column's records, from Commander down to Difficulty. The
/// topmost of them heads the column, and the switch stands at its head.
constexpr std::array<std::string_view, 5> rule_names{
    "CommanderDeath", "StartLocation", "Mapping", "LineOfSight", "Difficulty"
};

/// The label's top row, in the frame's pixels from its top: the label and
/// the switch stand as high in the strip right of SKIRMISH SETUP as the
/// battle room's stand right of BATTLE ROOM, centred on the title's rows.
constexpr int32_t label_row = setup_label_row;
/// The switch's top row, under the label, as the battle room's is.
constexpr int32_t switch_row = setup_button_row;
/// The frame rows one line of the room's label font takes.
constexpr int32_t label_rows = 11;
/// The rows left between the switch's focus marker and the column's first
/// part, where the switch stands just over the column.
constexpr int32_t column_gap = 2;

} // namespace

/// The switch as a screen of the OA layer (EnhancedSwitchScreen), over the
/// skirmish setup. A press turns Settings' choice, unless the settings' lock
/// holds it.
struct Runtime::EnhancedSkirmishScreen final : EnhancedSwitchScreen {
    /// Makes the switch.
    ///
    /// @param runtime the runtime
    explicit EnhancedSkirmishScreen(Runtime& runtime) : EnhancedSwitchScreen(runtime) {}

    /// Tells whether the switch shows: on the skirmish setup, with no match
    /// and no message box, once the layer has its fonts.
    ///
    /// @param runtime the runtime
    /// @return true while it shows
    [[nodiscard]] static bool shows(Runtime& runtime) {
        return runtime.screen_ == Screen::skirmish && runtime.match_ == nullptr &&
               oa::ui::frontend_dialogs::dialog_count() == 0 &&
               runtime.oa_layer().screen_fonts() != nullptr;
    }

    /// Returns "enhanced-skirmish".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return screen_name; }

    /// Draws the switch in the setup's own art and fonts, and the card while
    /// it is open.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        const EnhancedSwitchPlace laid = laid_out(view_);
        if (!laid.ok)
            return;
        draw_switch(canvas, laid, BrainSeatsAccess::screen_art(runtime_));
        laid.card.draw(canvas, laid.bounds);
    }

    /// Returns the switch, its label and the open card's lines (switch_list).
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        const EnhancedSwitchPlace laid = laid_out(view_);
        kit::DisplayList list = switch_list(laid);
        laid.card.add_controls(list, laid.bounds);
        return list;
    }

  private:

    /// Turns Settings' choice and saves it, as its switch under Engine
    /// Limits and OK do.
    void press() override {
        std::ignore = runtime_.choose_enhanced_mode(!runtime_.engine_settings().enhanced_mode);
        ++revision_;
    }

    /// Tells whether the setup is gone, a match has started, or a message box is up.
    [[nodiscard]] bool room_gone() const override { return !shows(runtime_); }

    /// Returns the setup's own focus.
    [[nodiscard]] int32_t room_focus() const override { return runtime_.frontend_focus(); }

    /// Tells whether the setup's own focus is on a record.
    [[nodiscard]] bool room_has_focus() const override { return runtime_.frontend_focus() >= 0; }

    /// Returns a text that changes with the words, the lamp, the lock and the place.
    [[nodiscard]] std::string seal() const override { return switch_seal(laid_out(view_)); }

    /// Places the switch (laid_out).
    [[nodiscard]] RoomButtonPlace place_on(const LayerView& placed_on) const override {
        return laid_out(placed_on);
    }

    /// Moves the setup's own focus. Taking the focus from the setup takes it
    /// from Mutators too, where the setup opened with it there.
    ///
    /// @param index the record; -1 for none
    void set_room_focus(int32_t index) override {
        if (index < 0)
            runtime_.release_mutator_button_focus();
        runtime_.set_frontend_focus(index);
    }

    /// Places the switch and its label in frame pixels: at the head of the
    /// rules column, in the strip right of SKIRMISH SETUP; where the setup's
    /// gadgets meet that place, just over the column's first part; where
    /// they meet that too, at the free place nearest the strip's
    /// (place_nearest_free), the label, the switch and the marker round it
    /// clear of every gadget and inside the frame. Where there is none, in
    /// the strip.
    ///
    /// @param laid the geometry; its frame and label_frame are set
    /// @param column the column's first rule, in frame pixels
    /// @param gadgets every gadget, in frame pixels
    /// @param picture the frame's size
    static void place_switch(
        EnhancedSwitchPlace& laid,
        const room::SourceRect& column,
        const std::vector<room::SourceRect>& gadgets,
        oa::ui::display_layout::Point picture
    ) {
        const auto set_place = [&](int32_t left, int32_t label_top) {
            laid.label_frame = {left, label_top, column.width, label_rows};
            laid.frame = {left, label_top + (switch_row - label_row), column.width, column.height};
        };
        const auto set_rows = [&](int32_t label_top) { set_place(column.x, label_top); };
        const auto clear = [&] {
            const room::SourceRect marker = focus_marked(laid.frame);
            if (marker.x < 0 || laid.label_frame.y < 0 || marker.x + marker.width > picture.x ||
                marker.y + marker.height > picture.y)
                return false;
            return std::none_of(gadgets.begin(), gadgets.end(), [&](const room::SourceRect& one) {
                return meets(marker, one) || meets(laid.label_frame, one);
            });
        };
        set_rows(label_row);
        if (clear())
            return;
        // Just over the column: the topmost part in its span, its label
        // included, with the marker clear of it.
        int32_t head = column.y;
        for (const room::SourceRect& one : gadgets)
            if (one.x < column.x + column.width && column.x < one.x + one.width &&
                one.y + one.height <= column.y)
                head = std::min(head, one.y);
        set_rows(head - column_gap - room_focus_margin - column.height - (switch_row - label_row));
        if (clear())
            return;
        // The label and the marked switch as one block: the marker's columns
        // over its full height, from the label's top to the marker's foot.
        set_rows(label_row);
        const room::SourceRect marker = focus_marked(laid.frame);
        const place::PlaceRect block{
            marker.x,
            laid.label_frame.y,
            marker.width,
            marker.y + marker.height - laid.label_frame.y
        };
        std::vector<place::PlaceRect> others;
        others.reserve(gadgets.size());
        for (const room::SourceRect& one : gadgets)
            others.push_back(as_place(one));
        if (const std::optional<place::PlaceRect> nearest =
                place::place_nearest_free(block, others, {0, 0, picture.x, picture.y}, 0))
            set_place(nearest->x + room_focus_margin, nearest->y);
    }

    /// Places the parts, from the setup that shows and Settings' choice, and
    /// the card while it is open.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the place; not ok while the setup, its column or the fonts are absent
    [[nodiscard]] EnhancedSwitchPlace laid_out(const LayerView& placed_on) const {
        EnhancedSwitchPlace laid;
        if (placed_on.picture_size.x <= 0 || !shows(runtime_))
            return laid;
        const auto& gadgets = runtime_.resources_.layout.gadgets;
        if (gadgets.size() < 2)
            return laid;
        const auto origin = runtime_.panel_origin();
        std::vector<room::SourceRect> frames;
        frames.reserve(gadgets.size());
        std::optional<room::SourceRect> column;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const gui::CommonFields& common = gadgets[index].common;
            if (common.width <= 0 || common.height <= 0)
                continue;
            const room::SourceRect frame{
                static_cast<int32_t>(origin.x) + common.x,
                static_cast<int32_t>(origin.y) + common.y,
                static_cast<int32_t>(common.width),
                static_cast<int32_t>(common.height)
            };
            frames.push_back(frame);
            const kit::Rect points = frame_rect_points(placed_on, frame);
            if (points.width > 0 && points.height > 0)
                laid.gadgets.push_back(as_place(points));
            const bool rule =
                std::any_of(rule_names.begin(), rule_names.end(), [&](std::string_view rule_name) {
                    return Runtime::tdf_names_equal(common.name, rule_name);
                });
            if (rule && (!column || frame.y < column->y)) {
                column = frame;
                laid.under = static_cast<int32_t>(index);
            }
            if (takes_focus(gadgets[index])) {
                FocusRecord record;
                record.index = static_cast<int32_t>(index);
                record.at = as_place(points);
                record.frame_x = frame.x;
                record.frame_y = frame.y;
                laid.focusable.push_back(record);
            }
        }
        if (!column)
            return laid;
        place_switch(laid, *column, frames, placed_on.picture_size);

        // Settings' choice, the run's while the lock holds it.
        const settings::Lock lock = runtime_.enhanced_mode_lock();
        laid.locked = lock != settings::Lock::none;
        if (laid.locked)
            laid.lock =
                std::string(oa::data::languages::interface_text(settings::lock_words(lock)));
        laid.on = runtime_.engine_settings().enhanced_mode;
        laid.revision = laid.on ? mode::highest_revision : 0;

        place_parts(laid, placed_on);

        // Tab reads the switch at the head of the setup's order, just before
        // the column's first rule: after the record before that rule, the
        // last of the order where the rule comes first.
        const std::vector<int32_t> order = oa::ui::gui_input::tab_order(gadgets);
        for (std::size_t at = 0; at < order.size(); ++at) {
            if (order[at] != laid.under)
                continue;
            laid.after = laid.under;
            laid.before = order[at == 0 ? order.size() - 1 : at - 1];
        }
        laid.first = laid.under;
        place_open_card(laid, placed_on);
        return laid;
    }
};

void Runtime::keep_enhanced_skirmish_screen() {
    OaLayer& layer = oa_layer();
    if (!EnhancedSkirmishScreen::shows(*this) || layer.find(screen_name) != nullptr)
        return;
    layer.push(std::make_unique<EnhancedSkirmishScreen>(*this));
}

} // namespace oa::app
