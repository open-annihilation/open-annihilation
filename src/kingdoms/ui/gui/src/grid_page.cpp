// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GridBox, DockBar, PageControl, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/grid_page.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "GridBox::create",               // GridBox: create.
    "DockBar::write_to_stream",      // DockBar: write to stream.
    "GridBox::construct",            // GridBox: construct.
    "gui_replace_frame_id",          // Replace frame id.
    "gui_replace_page_child_id",     // Replace page child id.
    "gui_append_grid_node",          // Append grid node.
    "gui_append_named_frames",       // Append named frames.
    "gui_release_named_frame",       // Release named frame.
    "GridBox::load_from_stream",     // GridBox: load from stream.
    "GridBox::write_to_stream",      // GridBox: write to stream.
    "PageControl::construct",        // PageControl: construct.
    "PageControl::destroy",          // PageControl: destroy.
    "gui_contains_object",           // Contains object.
    "gui_append_page_pair",          // Append page pair.
    "gui_remove_page",               // Remove page.
    "PageControl::cycle_focus",      // PageControl: cycle focus.
    "PageControl::load_from_stream", // PageControl: load from stream.
    "PageControl::write_to_stream",  // PageControl: write to stream.
    "IWindow::load_from_stream",     // IWindow: load from stream.
    "IWnd::load_from_stream",        // IWnd: load from stream.
    "IWnd::write_to_stream",         // IWnd: write to stream.
    "gui_init_blank_mainframe",      // Init blank mainframe.
};

} // namespace

std::span<const std::string_view> not_implemented_grid_page() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
