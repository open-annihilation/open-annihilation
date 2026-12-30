// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The replay screen shared by the games. Each host supplies the recording,
// clock and player views and owns the lifetime of its match.
#pragma once

#include "oa/ui/oa_layer.hpp"
#include "oa/ui/replay_viewer/replay_viewer.hpp"
#include "oa/ui/kit/components.hpp"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace oa::ui::replay_viewer {

/// The layer's playback controls and the actions they ask of the game.
class Screen : public oa_layer::LayerScreen {
  public:

    using LayerAnswer = oa_layer::LayerAnswer;
    using LayerPlacement = oa_layer::LayerPlacement;
    using LayerView = oa_layer::LayerView;
    using ScreenInputKind = oa::app::ScreenInputKind;

    /// Returns "replay-viewer".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return "replay-viewer"; }

    /// Covers the battlefield in the bar's own points, at the chrome's scale.
    [[nodiscard]] LayerPlacement placement(const LayerView& seen) const override {
        const auto field = battlefield(seen);
        if (!field || seen.match_layout == nullptr)
            return {};
        const oa::ui::display_layout::MatchLayout& layout = *seen.match_layout;
        const double scale = layout.chrome_scale > 0.0 ? layout.chrome_scale : layout.scale;
        if (scale <= 0.0 || field->width <= 0 || field->height <= 0)
            return {};
        const int32_t percent =
            std::max(static_cast<int32_t>(std::lround(scale * 100.0)), int32_t{100});
        const auto points_of = [percent](int pixels) {
            return static_cast<int32_t>(
                (static_cast<int64_t>(pixels) * 100 + percent / 2) / percent
            );
        };
        return {
            {field->x, field->y, field->width, field->height},
            points_of(field->width),
            points_of(field->height),
            percent
        };
    }

    /// Lays the bar out across the battlefield. The layer calls this before it
    /// draws or hands over a pointer, including after the window changes size.
    ///
    /// @param seen what the screen is placed on
    void lay_out(const LayerView& seen) override {
        const auto area = placement(seen);
        if (area.points_width <= 0 || area.points_height <= 0)
            return;
        if (area.points_width == points_width_ && area.points_height == points_height_)
            return;
        points_width_ = area.points_width;
        points_height_ = area.points_height;
        refresh();
    }

    /// The match under the bar still takes input.
    ///
    /// @return false
    [[nodiscard]] bool modal() const override { return false; }

    /// The battlefield is not darkened.
    ///
    /// @return false
    [[nodiscard]] bool backdrop() const override { return false; }

    /// The bar is laid over the battlefield by its opacity.
    ///
    /// @return false
    [[nodiscard]] bool opaque() const override { return false; }

    /// The battlefield still takes input outside the bar, cards and menus.
    [[nodiscard]] bool covers_point(kit::Point at) const override {
        if (kit::contains(layout_.figures, at) || hit_control(layout_, at) != Control::none ||
            over_watch_chrome(layout_, at) || kit::contains(layout_.speed_menu, at))
            return true;
        return layout_.shown && kit::contains(layout_.bar, at);
    }

    /// The clock moves, so the drawing is not kept from the revision alone.
    ///
    /// @return false
    [[nodiscard]] bool revision_covers_drawing() const override { return false; }

    /// Draws the current frame of the bar and its keyboard focus.
    void draw(const kit::Canvas& canvas) const override {
        replay_viewer::draw(canvas, layout_, model_);
        if (kit::focus_ring_visible(interaction_)) {
            if (const auto* item = kit::control_of(shown_, interaction_.focused))
                kit::draw_focus_ring(canvas, item->rect, false);
        }
    }

    /// The table starts with a heading. Its first player follows the whole view in the menu.
    LayerAnswer pointer_with_clicks(
        ScreenInputKind kind, uint8_t button, kit::Point at, int32_t reach, uint8_t clicks
    ) override {
        if (kind == ScreenInputKind::pointer_down && button == 1 &&
            kit::contains(layout_.figures, at) && hit_control(layout_, at) == Control::none &&
            !over_watch_chrome(layout_, at)) {
            const auto row = (at.y - layout_.figures.y) / figures_row;
            if (clicks == 2 && row > 0 && static_cast<std::size_t>(row) < model_.watch.size()) {
                choose_view_row(row);
                visibility_.show();
                refresh();
            }
            return LayerAnswer::redraw;
        }
        return pointer(kind, button, at, reach);
    }

    /// A press and release must choose the same button. A drag seeks continuously.
    LayerAnswer pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t) override {
        note_pointer(at);
        if (kind == ScreenInputKind::pointer_down)
            interaction_ = {};
        if (kind == ScreenInputKind::pointer_move) {
            if (dragging_) {
                seek_to(tick_at(layout_.timeline, at.x, model_.length));
                return LayerAnswer::redraw;
            }
            ++revision_;
            return LayerAnswer::pass;
        }
        if (kind == ScreenInputKind::pointer_down) {
            if (button != 1)
                return LayerAnswer::pass;
            const int view_item = model_.view_open ? view_menu_index(layout_, at) : -1;
            const int camera_item = model_.camera_open ? camera_menu_index(layout_, at) : -1;
            if (view_item >= 0 || camera_item >= 0 || over_watch_chrome(layout_, at)) {
                held_view_item_ = view_item;
                held_camera_item_ = camera_item;
                held_ = Control::none;
                visibility_.show();
                ++revision_;
                return LayerAnswer::redraw;
            }
            const Control hit = hit_control(layout_, at);
            held_ = hit;
            if (hit == Control::timeline) {
                dragging_ = true;
                seek_to(tick_at(layout_.timeline, at.x, model_.length));
                visibility_.show();
                refresh();
                return LayerAnswer::redraw;
            }
            if (hit == Control::none)
                return LayerAnswer::pass;
            visibility_.show();
            ++revision_;
            return LayerAnswer::redraw;
        }
        if (dragging_) {
            dragging_ = false;
            held_ = Control::none;
            return LayerAnswer::none;
        }
        if (held_view_item_ >= 0 || held_camera_item_ >= 0) {
            const int view_now = model_.view_open ? view_menu_index(layout_, at) : -1;
            const int camera_now = model_.camera_open ? camera_menu_index(layout_, at) : -1;
            const int view_was = held_view_item_;
            const int camera_was = held_camera_item_;
            held_view_item_ = -1;
            held_camera_item_ = -1;
            if (view_was >= 0 && view_was == view_now)
                choose_view_row(view_was);
            else if (camera_was >= 0 && camera_was == camera_now)
                choose_camera_row(camera_was);
            refresh();
            ++revision_;
            return LayerAnswer::redraw;
        }
        const Control hit = hit_control(layout_, at);
        const Control pressed = held_;
        held_ = Control::none;
        if (pressed == Control::none || pressed != hit)
            return hit == Control::none ? LayerAnswer::pass : LayerAnswer::none;
        return activate(pressed);
    }

    /// Tab visits the buttons. Ctrl+Tab cycles the player's view.
    LayerAnswer shortcut(uint32_t code, uint16_t modifiers) override {
        if (code == SDLK_TAB && (modifiers & SDL_KMOD_CTRL)) {
            command(
                (modifiers & SDL_KMOD_SHIFT) ? "watch.previous-player-view"
                                             : "watch.next-player-view"
            );
            return LayerAnswer::redraw;
        }
        if (const auto pressed = oa_layer::layer_key(code, modifiers, true))
            return key(*pressed, code);
        return LayerAnswer::pass;
    }

    /// The keyboard activates the same control as a press in its centre.
    LayerAnswer key(kit::Key pressed, uint32_t) override {
        using kit::Key;
        if (pressed == Key::tab || pressed == Key::back_tab) {
            visibility_.show();
            refresh();
            interaction_.focused =
                kit::next_in_tab_order(shown_, interaction_.focused, pressed == Key::tab);
            interaction_.focus_shown = true;
            ++revision_;
            return LayerAnswer::redraw;
        }
        if (!kit::focus_ring_visible(interaction_))
            return LayerAnswer::pass;
        if (pressed == Key::escape) {
            interaction_ = {};
            model_.speed_open = model_.view_open = model_.camera_open = model_.keys_open = false;
            refresh();
            ++revision_;
            return LayerAnswer::redraw;
        }
        if (pressed != Key::enter && pressed != Key::space)
            return LayerAnswer::pass;
        const auto* item = kit::control_of(shown_, interaction_.focused);
        if (!item || !item->enabled)
            return LayerAnswer::pass;
        const auto focus = item->id;
        const auto rect = item->rect;
        const kit::Point at{rect.x + rect.width / 2, rect.y + rect.height / 2};
        Screen::pointer(ScreenInputKind::pointer_down, 1, at, 0);
        const auto answer = Screen::pointer(ScreenInputKind::pointer_up, 1, at, 0);
        if (model_.speed_open || model_.view_open || model_.camera_open) {
            const auto& rows = model_.speed_open  ? layout_.speed_items
                               : model_.view_open ? layout_.view_items
                                                  : layout_.camera_items;
            if (!rows.empty()) {
                for (const auto& row : shown_.controls)
                    if (row.rect.x == rows.front().x && row.rect.y == rows.front().y)
                        interaction_.focused = row.id;
            }
        } else if (kit::control_of(shown_, focus))
            interaction_.focused = focus;
        interaction_.focus_shown = interaction_.focused != kit::no_control;
        return answer;
    }

    /// Leave wheel motion to the battlefield.
    LayerAnswer wheel(kit::Point, float) override { return LayerAnswer::pass; }

    /// Tells whether the pointer holds the timeline's handle.
    ///
    /// @return true from the press to its release
    [[nodiscard]] bool dragging() const { return dragging_; }

    /// Lists the visible controls and the order in which Tab visits them.
    [[nodiscard]] kit::DisplayList display_list() const override { return shown_; }

    /// Returns the pointer's hover. The keyboard can focus its buttons.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override { return interaction_; }

    /// Returns a number that changes when the bar is pressed.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Carries out one playback action and shows the bar.
    ///
    /// @param id the action, `watch.replay-` and the rest
    void command(std::string_view id) {
        visibility_.show();
        if (id == "watch.replay-pause") {
            if (replay_paused_)
                play();
            else
                pause();
        } else if (id == "watch.replay-back") {
            seek_by(-step_ticks);
        } else if (id == "watch.replay-forward") {
            seek_by(step_ticks);
        } else if (id == "watch.replay-back-long") {
            seek_by(-long_step_ticks);
        } else if (id == "watch.replay-forward-long") {
            seek_by(long_step_ticks);
        } else if (id == "watch.replay-previous-marker") {
            seek_marker(false);
        } else if (id == "watch.replay-next-marker") {
            seek_marker(true);
        } else if (id == "watch.replay-start") {
            seek_to(0);
        } else if (id == "watch.replay-end") {
            seek_to(model_.length);
        } else if (id == "watch.replay-bar") {
            visibility_.toggle_pin();
        } else if (id == "watch.replay-keys") {
            model_.keys_open = !model_.keys_open;
        } else if (id == "watch.next-player-view") {
            step_player_view(1);
        } else if (id == "watch.previous-player-view") {
            step_player_view(-1);
        } else if (id == "watch.whole-view") {
            show_whole_view();
        } else if (id == "watch.camera-mode") {
            step_camera_mode();
        }
        refresh();
        ++revision_;
    }

  protected:

    /// The battlefield the bar covers, in window pixels.
    ///
    /// The match layout's field, beside the column that game keeps clear. A host
    /// whose column is not that one says where its own field is. The bar, the
    /// figures and the end card are laid out inside it.
    ///
    /// @param seen what the screen is placed on
    /// @return the field, or nothing when there is no match to cover
    [[nodiscard]] virtual std::optional<oa::ui::display_layout::Rect>
    battlefield(const LayerView& seen) const {
        if (!seen.match || seen.match_layout == nullptr)
            return {};
        const oa::ui::display_layout::MatchLayout& layout = *seen.match_layout;
        if (layout.battlefield_width() <= 0 || layout.battlefield_height() <= 0)
            return {};
        return oa::ui::display_layout::Rect{
            layout.battlefield_x(),
            layout.battlefield_y(),
            layout.battlefield_width(),
            layout.battlefield_height()
        };
    }

    /// The bar remains visible while a player is using the keyboard.
    void advance_bar(uint32_t elapsed, int32_t pointer_y) {
        if (kit::focus_ring_visible(interaction_))
            visibility_.show();
        else
            visibility_.advance(elapsed, pointer_y, points_height_, layout_.bar.y);
    }

    /// Seeks by a number of ticks, kept inside the recording.
    ///
    /// @param delta the ticks to add; negative jumps back
    void seek_by(int32_t delta) {
        const int64_t next = static_cast<int64_t>(model_.tick) + delta;
        uint32_t tick = next < 0 ? 0 : static_cast<uint32_t>(std::min(next, int64_t{0x7fffffff}));
        if (model_.length > 0 && tick > model_.length)
            tick = model_.length;
        seek_to(tick);
    }

    Model model_{};
    Layout layout_{};
    BarVisibility visibility_{};
    kit::DisplayList shown_{};
    kit::Interaction interaction_{};
    bool pointer_over_{};
    bool dragging_{};
    bool replay_paused_{true};
    int held_view_item_{-1};
    int held_camera_item_{-1};
    int32_t pointer_x_{};
    int32_t pointer_y_{};
    int32_t points_width_{};
    int32_t points_height_{};
    uint64_t revision_{1};
    Control held_{Control::none};

    /// The host reads the current match and lays out the controls.
    virtual void refresh() = 0;
    /// Resume playback, starting over if the recording has ended.
    virtual void play() = 0;
    /// Hold at the current tick.
    virtual void pause() = 0;
    /// Set the requested speed in thousandths of normal speed.
    virtual void set_speed(int32_t milli) = 0;
    /// Move to a tick of the recording.
    virtual void seek_to(uint32_t tick) = 0;
    /// Select a row of the player menu, with the whole view first.
    virtual void choose_view_row(int index) = 0;
    /// Move by the given number of views, wrapping at either end.
    virtual void step_player_view(int delta) = 0;
    /// Show all players together.
    virtual void show_whole_view() = 0;
    /// Show or hide recorded messages.
    virtual void show_chat(bool shown) = 0;
    /// Open the playback menu.
    virtual void leave() = 0;
    /// Return to the Replays page.
    virtual void back_to_library() = 0;
    /// Open the recording’s export dialog.
    virtual void open_export() = 0;

    /// Only recordings with camera modes or a photo screen offer these.
    virtual void choose_camera_row(int) {}

    /// Cycle the available camera modes.
    virtual void step_camera_mode() {}

    /// Enter photo mode in a game that offers it.
    virtual void open_photo() {}

  private:

    static constexpr int32_t step_ticks = ticks_per_second * 10;
    static constexpr int32_t long_step_ticks = ticks_per_second * 60;

    /// Remembers the pointer. A point on the lower edge shows the bar.
    ///
    /// @param at the pointer
    void note_pointer(kit::Point at) {
        if (points_width_ <= 0 || points_height_ <= 0) {
            points_width_ = std::max(at.x + 1, int32_t{640});
            points_height_ = std::max(at.y + 1, int32_t{480});
            refresh();
        }
        pointer_over_ = true;
        pointer_x_ = at.x;
        pointer_y_ = at.y;
        if (layout_.bar.height > 0 && at.y + edge_band_points >= layout_.bar.y)
            visibility_.show();
        if (visibility_.shown() != layout_.shown)
            refresh();
        interaction_.hovered = kit::no_control;
    }

    /// Does what a control does on release.
    ///
    /// @param control the control
    /// @return redraw, or pass for a control that is not one
    LayerAnswer activate(Control control) {
        const uint32_t milli = milli_of(control);
        if (milli != 0) {
            set_speed(static_cast<int32_t>(milli));
            model_.speed_open = false;
            model_.asked_milli = milli;
            refresh();
            ++revision_;
            return LayerAnswer::redraw;
        }
        switch (control) {
        case Control::back:
            seek_by(-step_ticks);
            break;
        case Control::play:
            if (replay_paused_)
                play();
            else
                pause();
            break;
        case Control::forward:
            seek_by(step_ticks);
            break;
        case Control::speed:
            model_.speed_open = !model_.speed_open;
            if (model_.speed_open) {
                model_.view_open = false;
                model_.camera_open = false;
            }
            break;
        case Control::view:
            model_.view_open = !model_.view_open;
            if (model_.view_open) {
                model_.camera_open = false;
                model_.speed_open = false;
            }
            break;
        case Control::camera:
            model_.camera_open = !model_.camera_open;
            if (model_.camera_open) {
                model_.view_open = false;
                model_.speed_open = false;
            }
            break;
        case Control::photo:
            open_photo();
            break;
        case Control::chat:
            show_chat(!model_.chat_shown);
            break;
        case Control::keys:
            model_.keys_open = !model_.keys_open;
            break;
        case Control::leave:
            leave();
            break;
        case Control::watch_again:
            seek_to(0);
            play();
            break;
        case Control::library:
            back_to_library();
            break;
        case Control::export_replay:
            open_export();
            break;
        case Control::timeline:
        case Control::keys_card:
        case Control::end_card:
        case Control::none:
        case Control::speed_500:
        case Control::speed_1000:
        case Control::speed_2000:
        case Control::speed_4000:
        case Control::speed_8000:
        case Control::speed_16000:
            break;
        }
        refresh();
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Seeks to the nearest marker before or after the tick on show.
    ///
    /// @param forward the next marker; otherwise the previous
    void seek_marker(bool forward) {
        std::optional<uint32_t> found;
        for (const Marker& marker : model_.markers) {
            const bool candidate = forward ? marker.tick > model_.tick : marker.tick < model_.tick;
            if (!candidate)
                continue;
            if (!found || (forward ? marker.tick < *found : marker.tick > *found))
                found = marker.tick;
        }
        if (found)
            seek_to(*found);
    }
};

} // namespace oa::ui::replay_viewer
