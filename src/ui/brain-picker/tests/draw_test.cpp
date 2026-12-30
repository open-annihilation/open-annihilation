// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain picker drawn in the installed game's fonts, over made-up
// brains: Compact in the 640x480 window at 1x, Regular in 1920x1080 and
// Large in 2560x1440 at 2x, Compact's details page, the built-in player
// chosen with the Difficulty note at Regular, and Compact in the catalogue's
// French. Each is laid out and drawn twice into a picture with a margin
// round the window: the two drawings are byte for byte the same, the margin
// keeps its colour, and every pixel of the window is drawn. The characters
// the game's fonts lack are drawn in the modern fonts beside the test, as
// the game draws them. Given --frames DIR, it writes brain-picker-compact.png,
// brain-picker-regular.png, brain-picker-large.png,
// brain-picker-details-compact.png, brain-picker-built-in-regular.png and
// brain-picker-fr-compact.png.
//
//   oa-ui-brain-picker-draw-test --data INTERFACE_TDF [--frames DIR]

#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/brain_picker/screen.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "picker_pictures.hpp"
#include "screen_fixture.hpp"

namespace {

namespace kit = oa::ui::kit;
namespace picker = oa::ui::brain_picker;
using brain_fixture::opened;
using brain_fixture::opened_note;
using picker_pictures::texts_in;
using picker_pictures::window_of;

/// Lays the picker out over the made-up brains.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList resting(const kit::Frame& frame, const kit::Fonts& measured) {
    return picker::picker_layout(opened({}), {}, frame, measured);
}

/// Lays Compact's details page out.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList details(const kit::Frame& frame, const kit::Fonts& measured) {
    picker::ScreenState state;
    state.details_page = true;
    return picker::picker_layout(opened({}), state, frame, measured);
}

/// Lays out the built-in player, with the Difficulty note.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList built_in(const kit::Frame& frame, const kit::Fonts& measured) {
    return picker::picker_layout(opened_note({}), {}, frame, measured);
}

/// Lays the picker out in French.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList french(const kit::Frame& frame, const kit::Fonts& measured) {
    return picker::picker_layout(opened(texts_in("fr")), {}, frame, measured);
}

} // namespace

int main(int argc, char** argv) {
    picker_pictures::Album album;
    album.picker = "brain-picker";
    album.reason = "the brain picker's pictures";
    album.scenes = {
        {"compact", window_of(640, 480, 100), resting},
        {"regular", window_of(1920, 1080, 200), resting},
        {"large", window_of(2560, 1440, 200), resting},
        {"details-compact", window_of(640, 480, 100), details},
        {"built-in-regular", window_of(1920, 1080, 200), built_in},
        {"fr-compact", window_of(640, 480, 100), french},
    };
    return picker_pictures::run(argc, argv, album);
}
