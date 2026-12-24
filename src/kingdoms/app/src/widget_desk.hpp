// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// An installed screen held as toolkit window records beside the widgets it was read from.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

/// The records of one screen in a small arena of their own. The game's
/// routines fill the records; `apply` copies positions, shown flags, states,
/// captions and pictures back to the widgets, which the frame draws.
class WidgetDesk {
  public:

    /// Builds a record for the root and every control inside it.
    /// @param[in,out] root the screen; it must outlive the desk
    /// @param width display width the desktop record holds
    /// @param height display height the desktop record holds
    /// @param root_bytes size of the root's record, which begins with its window
    WidgetDesk(
        formats::gui::Widget& root,
        int32_t width,
        int32_t height,
        uint32_t root_bytes = sizeof(KingdomsWindow)
    );
    WidgetDesk(const WidgetDesk&) = delete;
    WidgetDesk& operator=(const WidgetDesk&) = delete;

    /// @return the store, hooks and desktop of the records
    [[nodiscard]] ui::gui::DesktopRecords records() const;

    /// @return the root window's reference
    [[nodiscard]] oa_ref32 root() const noexcept { return root_; }

    /// @return the record a reference names
    [[nodiscard]] KingdomsWindow& window(oa_ref32 reference);
    /// @return the widget a record came from, or null
    [[nodiscard]] formats::gui::Widget* widget(oa_ref32 reference);
    /// @return the reference of a record in this desk, 0 for none
    [[nodiscard]] oa_ref32 reference(const void* record) const;
    /// Returns storage for a record of the screen's own, zeroed.
    [[nodiscard]] oa_ref32 allocate(uint32_t bytes);
    /// Names one frame of a picture file as a picture handle of this desk.
    [[nodiscard]] int32_t
    picture(const char* file, const char* sequence, int32_t frame, int32_t flags);

    /// Resolves references below the desk's own, which name the match's records.
    void resolve_outside(void* context, uint8_t* (*bytes)(void*, oa_ref32)) {
        outside_context_ = context;
        outside_ = bytes;
    }

    /// Receives what the game's routines tell a window of this desk.
    void on_notice(void* context, void (*notice)(void*, oa_ref32, const ui::gui::WindowNotify&)) {
        notice_context_ = context;
        notice_ = notice;
    }

    /// Copies what the routines changed back to the widgets.
    void apply();
    /// The enabled control drawn at a point, deepest first, or 0.
    [[nodiscard]] oa_ref32 control_at(int32_t x, int32_t y);

    /// Lists the shown controls in drawing order for draw_controls, a group
    /// with a caption drawn as its text. A control without a font of its own
    /// draws in the text handler's default font.
    static void flatten(formats::gui::Widget& into, const formats::gui::Widget& item);

  private:

    static constexpr uint32_t arena_bytes = 0x10000;
    static constexpr oa_ref32 arena_base = 0x1000;

    std::unique_ptr<std::array<uint8_t, arena_bytes>> arena_ =
        std::make_unique<std::array<uint8_t, arena_bytes>>();
    uint32_t used_{};
    oa_ref32 desktop_{};
    oa_ref32 root_{};
    std::vector<std::pair<oa_ref32, formats::gui::Widget*>> windows_{};
    std::vector<std::pair<std::string, int32_t>> texts_{};
    std::vector<formats::gui::Frame> pictures_{};
    ui::gui::ToolkitStore store_{};
    ui::gui::ToolkitHooks hooks_{};
    void* outside_context_{};
    uint8_t* (*outside_)(void*, oa_ref32){};
    void* notice_context_{};
    void (*notice_)(void*, oa_ref32, const ui::gui::WindowNotify&){};

    /// The byte a reference names: in the arena, or a match record below it.
    uint8_t* at(oa_ref32 reference);
    /// Builds the record of one widget, then of each control inside it.
    oa_ref32 build(formats::gui::Widget& item, oa_ref32 parent, uint32_t bytes);
    /// Supplies the store and toolkit services over the arena.
    void bind();
};

} // namespace oa::kingdoms::app
