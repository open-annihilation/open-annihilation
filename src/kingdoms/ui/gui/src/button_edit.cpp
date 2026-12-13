// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window, SingleEdit, PageControl, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/button_edit.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "Window::create",                // Window: create.
    "SingleEdit::create",            // SingleEdit: create.
    "PageControl::create",           // PageControl: create.
    "SButton::construct",            // SButton: construct.
    "SButton::load_from_stream",     // SButton: load from stream.
    "SButton::write_to_stream",      // SButton: write to stream.
    "StageBtn::construct",           // StageBtn: construct.
    "StageBtn::save_state",          // StageBtn: save state.
    "EditBox::construct",            // EditBox: construct.
    "EditBox::destroy",              // EditBox: destroy.
    "EditBox::state_index_for_name", // EditBox: state index for name.
    "EditBox::state_name",           // EditBox: state name.
    "EditBox::load_from_stream",     // EditBox: load from stream.
    "EditBox::write_to_stream",      // EditBox: write to stream.
};

} // namespace

std::span<const std::string_view> not_implemented_button_edit() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
