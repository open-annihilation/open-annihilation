// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutator picker drawn in the installed game's fonts, over a made-up
// set: Compact in the 640x480 window at 1x, Regular in 1920x1080 and Large
// in 2560x1440 at 2x, Compact's details page, a drag at Regular over a
// middle row, read-only at Regular and Compact in the catalogue's French.
// Each is laid out and drawn twice into a picture with a margin round the
// window: the two drawings are byte for byte the same, the margin keeps its
// colour, and every pixel of the window is drawn. In the game's fonts every
// text fits and every part lies in the window, including the list, Compact's
// details page and read-only at each class in German, French, Spanish and
// Italian, and the On numbers through 24 at Compact and Regular. The
// characters the game's fonts lack are drawn in the modern fonts beside the
// test, as the game draws them. Given --frames DIR, it writes
// mutator-picker-compact.png, mutator-picker-regular.png,
// mutator-picker-large.png, mutator-picker-details-compact.png,
// mutator-picker-drag-regular.png, mutator-picker-view-regular.png and
// mutator-picker-fr-compact.png.
//
//   oa-ui-mutator-picker-draw-test --data INTERFACE_TDF [--frames DIR]

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/mutator_picker/model.hpp"
#include "oa/ui/mutator_picker/screen.hpp"
#include "oa/ui/mutator_picker/text.hpp"
#include "picker_checks.hpp"
#include "picker_pictures.hpp"
#include "screen_fixture.hpp"

#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace kit = oa::ui::kit;
namespace picker = oa::ui::mutator_picker;
namespace lib = oa::ui::library;
namespace languages = oa::data::languages;
using picker_checks::texts_not_fitting;
using picker_fixture::opened;
using picker_pictures::texts_in;
using picker_pictures::window_of;

/// Lays the picker out over the made-up set.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList resting(const kit::Frame& frame, const kit::Fonts& measured) {
    return picker::picker_layout(opened({}, false), {}, frame, measured);
}

/// Lays Compact's details page out.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList details(const kit::Frame& frame, const kit::Fonts& measured) {
    picker::ScreenState state;
    state.details_page = true;
    return picker::picker_layout(opened({}, false), state, frame, measured);
}

/// Lays out a drag of Scout Post over a middle row.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList dragged(const kit::Frame& frame, const kit::Fonts& measured) {
    const picker::Picker model = opened({}, false);
    picker::ScreenState state;
    const kit::DisplayList before = picker::picker_layout(model, state, frame, measured);
    const kit::Control* gatehouse = nullptr;
    for (const kit::Control& control : before.controls) {
        if (control.name == "mutators.row.gatehouse")
            gatehouse = &control;
    }
    picker::DragShown drag;
    drag.id = "scout-post";
    drag.y = gatehouse != nullptr ? gatehouse->rect.y + 10 : 0;
    drag.target = picker::Drop{true, 1};
    state.drag = std::move(drag);
    return picker::picker_layout(model, state, frame, measured);
}

/// Lays the picker out for a guest, who only looks.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList viewing(const kit::Frame& frame, const kit::Fonts& measured) {
    return picker::picker_layout(opened({}, true), {}, frame, measured);
}

/// Lays the picker out in French.
///
/// @param frame the frame
/// @param measured the fonts
/// @return the display list
kit::DisplayList french(const kit::Frame& frame, const kit::Fonts& measured) {
    return picker::picker_layout(opened(texts_in("fr"), false), {}, frame, measured);
}

/// Reports texts that do not fit, and fails the check when any do.
///
/// @param list the display list
/// @param measured the fonts
/// @param where the case
void expect_fitting(const kit::DisplayList& list, const kit::Fonts& measured, const char* where) {
    for (const std::string& problem : texts_not_fitting(list, measured)) {
        std::fprintf(stderr, "%s: %s does not fit\n", where, problem.c_str());
        ++oa::test::failed_checks();
    }
}

/// Lays the list, the details page and read-only out in one language, at
/// each size class, and checks that every text fits.
///
/// @param measured the game's fonts
/// @param tag the language's tag
void check_language_fit(const kit::Fonts& measured, const char* tag) {
    const lib::TextHooks text = texts_in(tag);
    OA_CHECK(text.shown != nullptr);
    if (text.shown == nullptr)
        return;
    OA_CHECK(languages::interface_text(picker::words::switch_on) != picker::words::switch_on);
    OA_CHECK(languages::interface_text(picker::words::heading_off) != picker::words::heading_off);
    const picker::Picker model = opened(text, false);
    const picker::Picker guest = opened(text, true);
    const kit::Viewport windows[] = {
        window_of(640, 480, 100),
        window_of(1920, 1080, 200),
        window_of(2560, 1440, 200),
    };
    const char* names[] = {"compact", "regular", "large"};
    for (std::size_t place = 0; place < 3; ++place) {
        const kit::Frame frame = kit::frame_of(windows[place]);
        const std::string where = std::string(tag) + " " + names[place];
        picker::ScreenState state;
        const kit::DisplayList list = picker::picker_layout(model, state, frame, measured);
        expect_fitting(list, measured, (where + " list").c_str());
        state.details_page = true;
        const kit::DisplayList page = picker::details_page_layout(model, state, frame, measured);
        expect_fitting(page, measured, (where + " details").c_str());
        picker::ScreenState view;
        const kit::DisplayList locked = picker::picker_layout(guest, view, frame, measured);
        expect_fitting(locked, measured, (where + " read-only").c_str());
    }
}

/// Checks that every On number through 24 is drawn whole at Compact and Regular.
///
/// @param measured the game's fonts
void check_wide_numbers(const kit::Fonts& measured) {
    constexpr int count = 24;
    picker::Inputs inputs;
    inputs.mod_name = "Ridge";
    inputs.setup = picker::Setup::skirmish;
    for (int number = 1; number <= count; ++number) {
        const std::string id = "ridge-" + std::to_string(number);
        picker::Mutator mutator;
        mutator.id = id;
        mutator.name = "Ridge " + std::to_string(number);
        mutator.installed = true;
        mutator.summary = "A ridge.";
        inputs.mutators.push_back(mutator);
        picker::Chosen chosen;
        chosen.id = id;
        inputs.last_set.push_back(std::move(chosen));
    }
    picker::Picker model;
    picker::open(model, std::move(inputs));
    OA_CHECK(model.on.size() == static_cast<std::size_t>(count));
    const kit::Viewport windows[] = {window_of(640, 480, 100), window_of(1920, 1080, 200)};
    const char* names[] = {"compact numbers", "regular numbers"};
    for (std::size_t place = 0; place < 2; ++place) {
        const kit::Frame frame = kit::frame_of(windows[place]);
        picker::ScreenState state;
        const kit::DisplayList list = picker::picker_layout(model, state, frame, measured);
        expect_fitting(list, measured, names[place]);
        std::vector<std::string> numbers;
        for (const kit::Item& item : list.items) {
            if (item.role != kit::Role::text || item.font != kit::FontRole::small)
                continue;
            if (item.align != kit::Align::right || item.colour != kit::colour::quiet)
                continue;
            if (item.text.find(kit::ellipsis) != std::string::npos)
                std::fprintf(stderr, "%s: number \"%s\" is cut\n", names[place], item.text.c_str());
            OA_CHECK(item.text.find(kit::ellipsis) == std::string::npos);
            numbers.push_back(item.text);
        }
        OA_CHECK(numbers.size() == static_cast<std::size_t>(count));
        for (int number = 1; number <= count && number <= static_cast<int>(numbers.size());
             ++number)
            OA_CHECK(numbers[static_cast<std::size_t>(number - 1)] == std::to_string(number));
    }
}

} // namespace

int main(int argc, char** argv) {
    picker_pictures::Album album;
    album.picker = "mutator-picker";
    album.reason = "the mutator picker's pictures";
    album.scenes = {
        {"compact", window_of(640, 480, 100), resting},
        {"regular", window_of(1920, 1080, 200), resting},
        {"large", window_of(2560, 1440, 200), resting},
        {"details-compact", window_of(640, 480, 100), details},
        {"drag-regular", window_of(1920, 1080, 200), dragged},
        {"view-regular", window_of(1920, 1080, 200), viewing},
        {"fr-compact", window_of(640, 480, 100), french},
    };
    album.more = [](const kit::Fonts& measured) {
        for (const char* tag : {"de", "fr", "es", "it"})
            check_language_fit(measured, tag);
        languages::set_interface_language(nullptr, languages::english());
        check_wide_numbers(measured);
    };
    return picker_pictures::run(argc, argv, album);
}
