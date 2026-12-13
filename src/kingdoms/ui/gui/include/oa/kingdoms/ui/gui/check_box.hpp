// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check box picture names, pointer presses, and loading and saving.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Calls a check box makes into other parts of the screen.
///
/// An unset call ends the program and names the call. It does not skip. The
/// caller owns `context` and passes it back on every call.
struct CheckBoxHooks {
    void* context{};

    /// Stores the picture `name` at `index`. `kind` is the picture kind.
    /// A null `name` is a real call.
    void (*set_frame)(
        void* context, KingdomsCheckBox* box, int32_t index, const char* name, int32_t kind
    ){};

    /// Forwards a right press of `box`. `message` may be null. The return is ignored.
    void (*forward_right_down)(
        void* context, KingdomsCheckBox* box, const WindowMessage* message
    ){};

    /// Loads the gadget fields of `box` from `input`. The return is ignored.
    void (*load_gadget)(void* context, KingdomsCheckBox& box, std::istream& input){};

    /// Writes the gadget fields of `box` to `output`. The save returns this result.
    uint32_t (*write_gadget)(void* context, KingdomsCheckBox& box, std::ostream& output){};
};

/// The press and release a check box forwards to.
///
/// `press` answers a press. `release` answers a release. The screen binds both.
/// An unset answer ends the program.
struct CheckBoxPressAccess {
    /// Answers a press. Null ends the program.
    bool (*press)(KingdomsCheckBox* box, const WindowMessage* message){};

    /// Answers a release. Null ends the program.
    bool (*release)(KingdomsCheckBox* box, const WindowMessage* message){};

    /// Forwards a press to `press`.
    ///
    /// @param box the check box
    /// @param message the pointer event, or null
    /// @return the press answer
    [[nodiscard]] bool left_down(KingdomsCheckBox* box, const WindowMessage* message) const;

    /// Forwards a release to `release`.
    ///
    /// @param box the check box
    /// @param message the pointer event, or null
    /// @return the release answer
    [[nodiscard]] bool left_up(KingdomsCheckBox* box, const WindowMessage* message) const;
};

/// Stores four picture names on a check box.
///
/// State 1 receives `down`, state 2 `checked`, state 3 `clear` and state 4 `up`.
/// Each store uses picture kind 9.
///
/// @param box the check box
/// @param down picture name for state 1; may be null or empty
/// @param checked picture name for state 2; may be null or empty
/// @param clear picture name for state 3; may be null or empty
/// @param up picture name for state 4; may be null or empty
/// @param hooks the picture store; an unset call ends the program
/// @quirk A null name and a name whose first byte is 0 are both stored.
void check_box_set_four_frames(
    KingdomsCheckBox& box,
    const char* down,
    const char* checked,
    const char* clear,
    const char* up,
    const CheckBoxHooks& hooks
);

/// Forwards a right double-click to the check box's right-press handler.
///
/// The handler's result is ignored.
///
/// @param box the check box
/// @param message the pointer event, or null
/// @param hooks the right-press handler; an unset call ends the program
void check_box_right_double(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxHooks& hooks
);

/// Forwards a left double-click to the press answer.
///
/// @param box the check box
/// @param message the pointer event, or null
/// @param access the press and release answers; an unset press ends the program
/// @return the press answer
[[nodiscard]] bool check_box_left_double(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxPressAccess& access
);

/// Forwards a right press to the press answer.
///
/// @param box the check box
/// @param message the pointer event, or null
/// @param access the press and release answers; an unset press ends the program
/// @return the press answer
[[nodiscard]] bool check_box_right_down(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxPressAccess& access
);

/// Forwards a right release to the release answer.
///
/// @param box the check box
/// @param message the pointer event, or null
/// @param access the press and release answers; an unset release ends the program
/// @return the release answer
[[nodiscard]] bool check_box_right_up(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxPressAccess& access
);

/// Loads a check box from `input` and returns the same check box.
///
/// Reads one integer and discards it, reads the caption inset, then loads the
/// gadget fields.
///
/// @param box the check box to load
/// @param input the formatted stream
/// @param hooks calls the load makes; an unset call ends the program
/// @return `box`
/// @quirk The integer read first is discarded.
[[nodiscard]] KingdomsCheckBox*
check_box_load_from_stream(KingdomsCheckBox& box, std::istream& input, const CheckBoxHooks& hooks);

/// Writes `box` to `output` and returns the gadget write's result.
///
/// Writes a count of one, a space, the caption inset, another space and a line
/// end, then flushes. The gadget write follows the flush.
///
/// @param box the check box to write
/// @param output the formatted stream
/// @param hooks calls the write makes; an unset call ends the program
/// @return the gadget write's result
[[nodiscard]] uint32_t
check_box_write_to_stream(KingdomsCheckBox& box, std::ostream& output, const CheckBoxHooks& hooks);

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_check_box() noexcept;

} // namespace oa::kingdoms::ui::gui
