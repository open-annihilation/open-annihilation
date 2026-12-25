// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The chapter image on the first and last pages of both stories.
#include "campaign.hpp"
#include "menu_controls.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"
#include "oa/data/campaign_file.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include <fstream>
#include <cstring>
#include "oa/test/game_data.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace {
/// The aims of The Iron Plague's first chapter break where the original game's picture of them
/// breaks: the second does not fit its line, and "point." stands alone on the next.
void aims_break_as_the_originals(const std::string& orders) {
    using namespace oa::kingdoms;
    using oa::formats::gui::Widget;
    // The store of the books has a stand-in for this screen.
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("campaign aims"));
    store.discover(oa::kingdoms_discovery_plan());

    struct Drawing {
        oa::AssetStore& store;
        present::surface::Frame frame{640, 480};
        app::PictureCache cache{};
    } drawing{store};

    Widget root;
    OA_CHECK(app::read_panel(store, "briefing", root).empty());
    const auto game = std::make_unique<KingdomsGame>();
    uint8_t held{};
    ui::screens_campaign::fill_briefing(
        root,
        *game,
        held,
        1,
        0,
        "Chapter",
        "Blood and Gold",
        orders,
        {640, 480},
        [](void* context, const Widget& label, std::string& text) {
            auto& d = *static_cast<Drawing*>(context);
            app::wrap_briefing(d.store, d.frame, d.cache, label, text);
        },
        &drawing
    );
    const auto line = [&](int number) {
        const auto* label = ui::gui::panel::find(root, ("Line" + std::to_string(number)).c_str());
        OA_CHECK(label != nullptr && label->texts.size() > 1);
        auto text = label ? label->texts.at(1).text.text : std::string{};
        std::erase(text, '\r');
        return text;
    };
    OA_CHECK(line(2).ends_with("Sink all Verunan transports on their way to Creon."));
    OA_CHECK(line(3).ends_with("Do not let any transport make it past the lighthouse at Kuvera"));
    OA_CHECK(line(4) == "point.");
    OA_CHECK(line(5).ends_with("The Cult of Lokken ship cannot be destroyed."));
}

// Reference cases, generated: set zvtvmqjmgj, 6 cases. Do not edit by hand.
enum ChapterPictureBuffer : int8_t {
    chapter_picture_panel,
    chapter_picture_book,
    chapter_picture_file,
    chapter_picture_page,
    chapter_picture_image
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChapterPictureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChapterPictureCase {
    const char* name{};
    ChapterPictureRef screen{};
    ChapterPictureRef book_title{};
    int32_t page_index{};
    int32_t image_state{};
    int32_t image_count{};
    /// Index into chapter_picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chapter_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChapterPictureCase chapter_picture_cases[] = {
    {"book of darien0",
     {chapter_picture_panel, 0},
     {chapter_picture_file, 0},
     0,
     -1,
     49,
     0,
     4,
     0,
     8},
    {"book of darien47",
     {chapter_picture_panel, 0},
     {chapter_picture_file, 0},
     47,
     -1,
     49,
     4,
     4,
     8,
     8},
    {"the iron plague0",
     {chapter_picture_panel, 0},
     {chapter_picture_file, 0},
     0,
     -1,
     75,
     8,
     4,
     16,
     6},
    {"IPalt24", {chapter_picture_panel, 0}, {chapter_picture_file, 0}, 24, -1, 75, 12, 4, 22, 7},
    {"other3", {chapter_picture_panel, 0}, {chapter_picture_file, 0}, 3, -1, 75, 16, 4, 29, 8},
    {"the iron plague24",
     {chapter_picture_panel, 0},
     {chapter_picture_file, 0},
     24,
     -1,
     74,
     20,
     4,
     37,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChapterPictureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChapterPictureChange chapter_picture_changes[] = {
    {chapter_picture_image, 60, 0x01}, {chapter_picture_image, 61, 0x00},
    {chapter_picture_image, 62, 0x00}, {chapter_picture_image, 63, 0x00},
    {chapter_picture_image, 60, 0x30}, {chapter_picture_image, 61, 0x00},
    {chapter_picture_image, 62, 0x00}, {chapter_picture_image, 63, 0x00},
    {chapter_picture_image, 60, 0x32}, {chapter_picture_image, 61, 0x00},
    {chapter_picture_image, 62, 0x00}, {chapter_picture_image, 63, 0x00},
    {chapter_picture_image, 60, 0x4a}, {chapter_picture_image, 61, 0x00},
    {chapter_picture_image, 62, 0x00}, {chapter_picture_image, 63, 0x00},
    {chapter_picture_image, 60, 0x31}, {chapter_picture_image, 61, 0x00},
    {chapter_picture_image, 62, 0x00}, {chapter_picture_image, 63, 0x00},
    {chapter_picture_image, 60, 0x00}, {chapter_picture_image, 61, 0x00},
    {chapter_picture_image, 62, 0x00}, {chapter_picture_image, 63, 0x00},
};

enum ChapterPictureCalled : uint8_t {
    chapter_picture_calls_book,
    chapter_picture_calls_page,
    chapter_picture_calls_find
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChapterPictureCall {
    ChapterPictureCalled called{};
    uint8_t argument_count{};
    ChapterPictureRef arguments[3]{};
    ChapterPictureRef result{};
};

inline constexpr ChapterPictureCall chapter_picture_calls[] = {
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_page, 1, {{chapter_picture_book, 0}}, {chapter_picture_page, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_image, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_page, 1, {{chapter_picture_book, 0}}, {chapter_picture_page, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_image, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_page, 1, {{chapter_picture_book, 0}}, {chapter_picture_page, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_image, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_page, 1, {{chapter_picture_book, 0}}, {chapter_picture_page, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_image, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_page, 1, {{chapter_picture_book, 0}}, {chapter_picture_page, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_image, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_page, 1, {{chapter_picture_book, 0}}, {chapter_picture_page, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {chapter_picture_calls_book, 1, {{-3, 0}}, {chapter_picture_book, 0}},
    {chapter_picture_calls_find,
     3,
     {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}},
     {chapter_picture_image, 0}},
    {chapter_picture_calls_find, 3, {{chapter_picture_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases zvtvmqjmgj.

/// Checks all four bytes of each selected picture number.
void check_chapter_images() {
    using oa::kingdoms::ui::screens_campaign::chapter_picture;
    using oa::kingdoms::KingdomsWindow;
    constexpr std::array names = {
        "book of darien.tdf",
        "book of darien.tdf",
        "the iron plague.tdf",
        "IPalt.tdf",
        "other.tdf",
        "the iron plague.tdf"
    };
    static_assert(names.size() == std::size(chapter_picture_cases));
    for (size_t i = 0; i < names.size(); ++i) {
        const auto& sample = chapter_picture_cases[i];
        const auto result =
            static_cast<uint32_t>(chapter_picture(names[i], sample.page_index, sample.image_count));
        const auto calls =
            std::span(chapter_picture_calls).subspan(sample.first_call, sample.call_count);
        const auto image = std::find_if(calls.begin(), calls.end(), [&](const auto& call) {
            return call.called == chapter_picture_calls_find &&
                   call.arguments[0].buffer == sample.screen.buffer &&
                   call.result.buffer == chapter_picture_image;
        });
        OA_CHECK(image != calls.end());
        if (image == calls.end())
            continue;
        OA_CHECK(sample.change_count == sizeof(KingdomsWindow::state_index));
        for (uint32_t j = 0; j < sample.change_count; ++j) {
            const auto& change = chapter_picture_changes[sample.first_change + j];
            OA_CHECK(change.buffer == image->result.buffer);
            OA_CHECK(
                change.offset == static_cast<size_t>(image->result.offset) +
                                     offsetof(KingdomsWindow, state_index) + j
            );
            OA_CHECK(static_cast<uint8_t>(result >> (8 * j)) == change.value);
        }
    }
}

/// Switching books must replace the chapter links, including the end stops.
void check_book_change(oa::kingdoms::app::Campaign& story) {
    auto& journal = story.journal;
    constexpr int32_t left = 0x40000050, right = 0x4000004f;
    for (int choice : {0, 1, 0}) {
        journal.click("ChangeUser");
        journal.click(choice ? "IronPlague" : "BookOfDarien", true);
        const uint32_t count = choice ? 25 : 48;
        OA_CHECK(journal.player() == "Walk" && journal.choice.iron == (choice != 0));
        OA_CHECK(journal.page() == 1 && story.book().table.count == static_cast<int32_t>(count));
        const auto turn = [&](uint32_t page) {
            journal.resume_page(story.book().file, page);
            OA_CHECK(journal.page() == page);
            OA_CHECK(&story.chapter() == &story.book().table.missions[page - 1]);
            // The arrow keys turn no page.
            for (const int32_t arrow : {right, left}) {
                journal.key(arrow);
                OA_CHECK(journal.page() == page);
            }
        };
        for (uint32_t i = 1; i <= count; ++i)
            turn(i);
        for (uint32_t i = count; i > 0; --i)
            turn(i);
        OA_CHECK(journal.page() == 1);
    }
}

/// A closed page must keep its caption when the other page changes.
void check_captions() {
    oa::formats::gui::Widget title;
    title.texts.resize(2);
    title.state = 0;
    oa::kingdoms::ui::gui::panel::caption_existing(title, "Book of Darien");
    title.state = 1;
    oa::kingdoms::ui::gui::panel::caption_existing(title, "The Iron Plague");
    for (int state : {-1, 2}) {
        title.state = state;
        oa::kingdoms::ui::gui::panel::caption_existing(title, "");
    }
    OA_CHECK(title.texts[0].text.text == "Book of Darien" && title.texts[0].text.length == 14);
    OA_CHECK(title.texts[1].text.text == "The Iron Plague" && title.texts[1].text.length == 15);
}

/// Check the chapter's actual file bindings, even for the pages locked to a new player.
// clang-format off
// Reference cases, generated: set wgzqpynhxr, 3 cases. Do not edit by hand.
enum BookConstructBuffer : int8_t { book_construct_file };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BookConstructRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BookConstructCase {
    BookConstructRef self{};
    int32_t kind{};
    BookConstructRef result{};
    /// Index into book_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr BookConstructCase book_construct_cases[] = {
    {{book_construct_file, 0}, 1, {book_construct_file, 0}, 0, 69},
    {{book_construct_file, 0}, 2, {book_construct_file, 0}, 69, 69},
    {{book_construct_file, 0}, 3, {book_construct_file, 0}, 138, 69},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BookConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BookConstructChange book_construct_changes[] = {
    {book_construct_file, 0, 0x01},
    {book_construct_file, 1, 0x00},
    {book_construct_file, 2, 0x00},
    {book_construct_file, 3, 0x00},
    {book_construct_file, 4, 0x00},
    {book_construct_file, 260, 0x00},
    {book_construct_file, 516, 0x00},
    {book_construct_file, 772, 0x00},
    {book_construct_file, 1028, 0x00},
    {book_construct_file, 1284, 0x00},
    {book_construct_file, 1540, 0x00},
    {book_construct_file, 1796, 0x00},
    {book_construct_file, 2052, 0x00},
    {book_construct_file, 2308, 0x00},
    {book_construct_file, 2564, 0x00},
    {book_construct_file, 2565, 0x00},
    {book_construct_file, 2566, 0x00},
    {book_construct_file, 2567, 0x00},
    {book_construct_file, 2568, 0x00},
    {book_construct_file, 2569, 0x00},
    {book_construct_file, 2570, 0x00},
    {book_construct_file, 2571, 0x00},
    {book_construct_file, 2576, 0x00},
    {book_construct_file, 2577, 0x00},
    {book_construct_file, 2578, 0x00},
    {book_construct_file, 2579, 0x00},
    {book_construct_file, 2580, 0x00},
    {book_construct_file, 2581, 0x00},
    {book_construct_file, 2582, 0x00},
    {book_construct_file, 2583, 0x00},
    {book_construct_file, 2584, 0x00},
    {book_construct_file, 2585, 0x00},
    {book_construct_file, 2586, 0x00},
    {book_construct_file, 2587, 0x00},
    {book_construct_file, 2588, 0x00},
    {book_construct_file, 2844, 0x00},
    {book_construct_file, 3100, 0x00},
    {book_construct_file, 3101, 0x00},
    {book_construct_file, 3102, 0x00},
    {book_construct_file, 3103, 0x00},
    {book_construct_file, 3108, 0x00},
    {book_construct_file, 3109, 0x00},
    {book_construct_file, 3110, 0x00},
    {book_construct_file, 3111, 0x00},
    {book_construct_file, 3372, 0x00},
    {book_construct_file, 3537, 0x00},
    {book_construct_file, 3538, 0x00},
    {book_construct_file, 3539, 0x00},
    {book_construct_file, 3540, 0x00},
    {book_construct_file, 3541, 0x00},
    {book_construct_file, 3542, 0x00},
    {book_construct_file, 3543, 0x00},
    {book_construct_file, 3544, 0x00},
    {book_construct_file, 3545, 0x00},
    {book_construct_file, 3546, 0x00},
    {book_construct_file, 3547, 0x00},
    {book_construct_file, 3548, 0x00},
    {book_construct_file, 3549, 0x00},
    {book_construct_file, 3550, 0x00},
    {book_construct_file, 3551, 0x00},
    {book_construct_file, 3552, 0x00},
    {book_construct_file, 3553, 0x00},
    {book_construct_file, 3554, 0x00},
    {book_construct_file, 3555, 0x00},
    {book_construct_file, 3556, 0x00},
    {book_construct_file, 3557, 0x00},
    {book_construct_file, 3558, 0x00},
    {book_construct_file, 3559, 0x00},
    {book_construct_file, 3560, 0x00},
    {book_construct_file, 0, 0x02},
    {book_construct_file, 1, 0x00},
    {book_construct_file, 2, 0x00},
    {book_construct_file, 3, 0x00},
    {book_construct_file, 4, 0x00},
    {book_construct_file, 260, 0x00},
    {book_construct_file, 516, 0x00},
    {book_construct_file, 772, 0x00},
    {book_construct_file, 1028, 0x00},
    {book_construct_file, 1284, 0x00},
    {book_construct_file, 1540, 0x00},
    {book_construct_file, 1796, 0x00},
    {book_construct_file, 2052, 0x00},
    {book_construct_file, 2308, 0x00},
    {book_construct_file, 2564, 0x00},
    {book_construct_file, 2565, 0x00},
    {book_construct_file, 2566, 0x00},
    {book_construct_file, 2567, 0x00},
    {book_construct_file, 2568, 0x00},
    {book_construct_file, 2569, 0x00},
    {book_construct_file, 2570, 0x00},
    {book_construct_file, 2571, 0x00},
    {book_construct_file, 2576, 0x00},
    {book_construct_file, 2577, 0x00},
    {book_construct_file, 2578, 0x00},
    {book_construct_file, 2579, 0x00},
    {book_construct_file, 2580, 0x00},
    {book_construct_file, 2581, 0x00},
    {book_construct_file, 2582, 0x00},
    {book_construct_file, 2583, 0x00},
    {book_construct_file, 2584, 0x00},
    {book_construct_file, 2585, 0x00},
    {book_construct_file, 2586, 0x00},
    {book_construct_file, 2587, 0x00},
    {book_construct_file, 2588, 0x00},
    {book_construct_file, 2844, 0x00},
    {book_construct_file, 3100, 0x00},
    {book_construct_file, 3101, 0x00},
    {book_construct_file, 3102, 0x00},
    {book_construct_file, 3103, 0x00},
    {book_construct_file, 3108, 0x00},
    {book_construct_file, 3109, 0x00},
    {book_construct_file, 3110, 0x00},
    {book_construct_file, 3111, 0x00},
    {book_construct_file, 3372, 0x00},
    {book_construct_file, 3537, 0x00},
    {book_construct_file, 3538, 0x00},
    {book_construct_file, 3539, 0x00},
    {book_construct_file, 3540, 0x00},
    {book_construct_file, 3541, 0x00},
    {book_construct_file, 3542, 0x00},
    {book_construct_file, 3543, 0x00},
    {book_construct_file, 3544, 0x00},
    {book_construct_file, 3545, 0x00},
    {book_construct_file, 3546, 0x00},
    {book_construct_file, 3547, 0x00},
    {book_construct_file, 3548, 0x00},
    {book_construct_file, 3549, 0x00},
    {book_construct_file, 3550, 0x00},
    {book_construct_file, 3551, 0x00},
    {book_construct_file, 3552, 0x00},
    {book_construct_file, 3553, 0x00},
    {book_construct_file, 3554, 0x00},
    {book_construct_file, 3555, 0x00},
    {book_construct_file, 3556, 0x00},
    {book_construct_file, 3557, 0x00},
    {book_construct_file, 3558, 0x00},
    {book_construct_file, 3559, 0x00},
    {book_construct_file, 3560, 0x00},
    {book_construct_file, 0, 0x03},
    {book_construct_file, 1, 0x00},
    {book_construct_file, 2, 0x00},
    {book_construct_file, 3, 0x00},
    {book_construct_file, 4, 0x00},
    {book_construct_file, 260, 0x00},
    {book_construct_file, 516, 0x00},
    {book_construct_file, 772, 0x00},
    {book_construct_file, 1028, 0x00},
    {book_construct_file, 1284, 0x00},
    {book_construct_file, 1540, 0x00},
    {book_construct_file, 1796, 0x00},
    {book_construct_file, 2052, 0x00},
    {book_construct_file, 2308, 0x00},
    {book_construct_file, 2564, 0x00},
    {book_construct_file, 2565, 0x00},
    {book_construct_file, 2566, 0x00},
    {book_construct_file, 2567, 0x00},
    {book_construct_file, 2568, 0x00},
    {book_construct_file, 2569, 0x00},
    {book_construct_file, 2570, 0x00},
    {book_construct_file, 2571, 0x00},
    {book_construct_file, 2576, 0x00},
    {book_construct_file, 2577, 0x00},
    {book_construct_file, 2578, 0x00},
    {book_construct_file, 2579, 0x00},
    {book_construct_file, 2580, 0x00},
    {book_construct_file, 2581, 0x00},
    {book_construct_file, 2582, 0x00},
    {book_construct_file, 2583, 0x00},
    {book_construct_file, 2584, 0x00},
    {book_construct_file, 2585, 0x00},
    {book_construct_file, 2586, 0x00},
    {book_construct_file, 2587, 0x00},
    {book_construct_file, 2588, 0x00},
    {book_construct_file, 2844, 0x00},
    {book_construct_file, 3100, 0x00},
    {book_construct_file, 3101, 0x00},
    {book_construct_file, 3102, 0x00},
    {book_construct_file, 3103, 0x00},
    {book_construct_file, 3108, 0x00},
    {book_construct_file, 3109, 0x00},
    {book_construct_file, 3110, 0x00},
    {book_construct_file, 3111, 0x00},
    {book_construct_file, 3372, 0x00},
    {book_construct_file, 3537, 0x00},
    {book_construct_file, 3538, 0x00},
    {book_construct_file, 3539, 0x00},
    {book_construct_file, 3540, 0x00},
    {book_construct_file, 3541, 0x00},
    {book_construct_file, 3542, 0x00},
    {book_construct_file, 3543, 0x00},
    {book_construct_file, 3544, 0x00},
    {book_construct_file, 3545, 0x00},
    {book_construct_file, 3546, 0x00},
    {book_construct_file, 3547, 0x00},
    {book_construct_file, 3548, 0x00},
    {book_construct_file, 3549, 0x00},
    {book_construct_file, 3550, 0x00},
    {book_construct_file, 3551, 0x00},
    {book_construct_file, 3552, 0x00},
    {book_construct_file, 3553, 0x00},
    {book_construct_file, 3554, 0x00},
    {book_construct_file, 3555, 0x00},
    {book_construct_file, 3556, 0x00},
    {book_construct_file, 3557, 0x00},
    {book_construct_file, 3558, 0x00},
    {book_construct_file, 3559, 0x00},
    {book_construct_file, 3560, 0x00},
};
// End of reference cases wgzqpynhxr.
// Reference cases, generated: set ztytqtpxhq, 1 case. Do not edit by hand.
enum BookDescriptionBuffer : int8_t { book_description_file };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BookDescriptionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BookDescriptionCase {
    BookDescriptionRef self{};
    BookDescriptionRef result{};
};
inline constexpr BookDescriptionCase book_description_cases[] = {
    {{book_description_file, 0}, {book_description_file, 3116}},
};
// End of reference cases ztytqtpxhq.
// clang-format on

// Reference cases, generated: set zjsztvtnrh, 5 cases. Do not edit by hand.
enum ProfilePathBuffer : int8_t {
    profile_path_mission,
    profile_path_folder,
    profile_path_profile,
    profile_path_suffix,
    profile_path_locale
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProfilePathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProfilePathCase {
    const char* name{};
    ProfilePathRef record{};
    int32_t slot{};
    ProfilePathRef arg_folder{};
    ProfilePathRef arg_profile{};
    ProfilePathRef arg_suffix{};
    uint8_t folder_text[3]{};
    uint8_t profile_text[12]{};
    uint8_t suffix_text[4]{};
    uint8_t locale_key[3]{};
    /// Index into profile_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into profile_path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProfilePathCase profile_path_cases[] = {
    {"map",
     {profile_path_mission, 0},
     6,
     {profile_path_folder, 0},
     {profile_path_profile, 0},
     {profile_path_suffix, 0},
     {97u, 105u, 0u},
     {105u, 115u, 108u, 97u, 110u, 100u, 115u, 0u, 0u, 0u, 0u, 0u},
     {116u, 120u, 116u, 0u},
     {0u, 0u, 0u},
     0,
     14,
     0,
     1},
    {"extension",
     {profile_path_mission, 0},
     6,
     {profile_path_folder, 0},
     {profile_path_profile, 0},
     {profile_path_suffix, 0},
     {97u, 105u, 0u},
     {102u, 111u, 114u, 116u, 46u, 118u, 50u, 46u, 97u, 105u, 0u, 0u},
     {116u, 120u, 116u, 0u},
     {0u, 0u, 0u},
     14,
     14,
     1,
     1},
    {"default",
     {profile_path_mission, 0},
     6,
     {profile_path_folder, 0},
     {profile_path_profile, 0},
     {profile_path_suffix, 0},
     {97u, 105u, 0u},
     {100u, 101u, 102u, 97u, 117u, 108u, 116u, 0u, 0u, 0u, 0u, 0u},
     {116u, 120u, 116u, 0u},
     {0u, 0u, 0u},
     28,
     14,
     2,
     1},
    {"localized",
     {profile_path_mission, 0},
     6,
     {profile_path_folder, 0},
     {profile_path_profile, 0},
     {profile_path_suffix, 0},
     {97u, 105u, 0u},
     {105u, 115u, 108u, 97u, 110u, 100u, 115u, 0u, 0u, 0u, 0u, 0u},
     {116u, 120u, 116u, 0u},
     {100u, 101u, 0u},
     42,
     17,
     3,
     2},
    {"unavailable",
     {profile_path_mission, 0},
     6,
     {profile_path_folder, 0},
     {profile_path_profile, 0},
     {profile_path_suffix, 0},
     {97u, 105u, 0u},
     {105u, 115u, 108u, 97u, 110u, 100u, 115u, 0u, 0u, 0u, 0u, 0u},
     {116u, 120u, 116u, 0u},
     {100u, 101u, 0u},
     59,
     14,
     5,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProfilePathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProfilePathChange profile_path_changes[] = {
    {profile_path_mission, 1796, 0x61}, {profile_path_mission, 1797, 0x69},
    {profile_path_mission, 1798, 0x5c}, {profile_path_mission, 1799, 0x69},
    {profile_path_mission, 1800, 0x73}, {profile_path_mission, 1801, 0x6c},
    {profile_path_mission, 1802, 0x61}, {profile_path_mission, 1803, 0x6e},
    {profile_path_mission, 1804, 0x64}, {profile_path_mission, 1805, 0x73},
    {profile_path_mission, 1806, 0x2e}, {profile_path_mission, 1807, 0x74},
    {profile_path_mission, 1808, 0x78}, {profile_path_mission, 1809, 0x74},
    {profile_path_mission, 1796, 0x61}, {profile_path_mission, 1797, 0x69},
    {profile_path_mission, 1798, 0x5c}, {profile_path_mission, 1799, 0x66},
    {profile_path_mission, 1800, 0x6f}, {profile_path_mission, 1801, 0x72},
    {profile_path_mission, 1802, 0x74}, {profile_path_mission, 1803, 0x2e},
    {profile_path_mission, 1804, 0x76}, {profile_path_mission, 1805, 0x32},
    {profile_path_mission, 1806, 0x2e}, {profile_path_mission, 1807, 0x74},
    {profile_path_mission, 1808, 0x78}, {profile_path_mission, 1809, 0x74},
    {profile_path_mission, 1796, 0x61}, {profile_path_mission, 1797, 0x69},
    {profile_path_mission, 1798, 0x5c}, {profile_path_mission, 1799, 0x64},
    {profile_path_mission, 1800, 0x65}, {profile_path_mission, 1801, 0x66},
    {profile_path_mission, 1802, 0x61}, {profile_path_mission, 1803, 0x75},
    {profile_path_mission, 1804, 0x6c}, {profile_path_mission, 1805, 0x74},
    {profile_path_mission, 1806, 0x2e}, {profile_path_mission, 1807, 0x74},
    {profile_path_mission, 1808, 0x78}, {profile_path_mission, 1809, 0x74},
    {profile_path_mission, 1796, 0x61}, {profile_path_mission, 1797, 0x69},
    {profile_path_mission, 1798, 0x5c}, {profile_path_mission, 1799, 0x69},
    {profile_path_mission, 1800, 0x73}, {profile_path_mission, 1801, 0x6c},
    {profile_path_mission, 1802, 0x61}, {profile_path_mission, 1803, 0x6e},
    {profile_path_mission, 1804, 0x64}, {profile_path_mission, 1805, 0x73},
    {profile_path_mission, 1806, 0x5f}, {profile_path_mission, 1807, 0x64},
    {profile_path_mission, 1808, 0x65}, {profile_path_mission, 1809, 0x2e},
    {profile_path_mission, 1810, 0x74}, {profile_path_mission, 1811, 0x78},
    {profile_path_mission, 1812, 0x74}, {profile_path_mission, 1796, 0x61},
    {profile_path_mission, 1797, 0x69}, {profile_path_mission, 1798, 0x5c},
    {profile_path_mission, 1799, 0x69}, {profile_path_mission, 1800, 0x73},
    {profile_path_mission, 1801, 0x6c}, {profile_path_mission, 1802, 0x61},
    {profile_path_mission, 1803, 0x6e}, {profile_path_mission, 1804, 0x64},
    {profile_path_mission, 1805, 0x73}, {profile_path_mission, 1806, 0x2e},
    {profile_path_mission, 1807, 0x74}, {profile_path_mission, 1808, 0x78},
    {profile_path_mission, 1809, 0x74},
};

enum ProfilePathCalled : uint8_t { profile_path_calls_language, profile_path_calls_size };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProfilePathCall {
    ProfilePathCalled called{};
    uint8_t argument_count{};
    ProfilePathRef arguments[1]{};
    ProfilePathRef result{};
};

inline constexpr ProfilePathCall profile_path_calls[] = {
    {profile_path_calls_language, 0, {}, {-1, 0}},
    {profile_path_calls_language, 0, {}, {-1, 0}},
    {profile_path_calls_language, 0, {}, {-1, 0}},
    {profile_path_calls_language, 0, {}, {profile_path_locale, 0}},
    {profile_path_calls_size, 1, {{-2, 0}}, {-1, 15}},
    {profile_path_calls_language, 0, {}, {profile_path_locale, 0}},
    {profile_path_calls_size, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases zjsztvtnrh.

/// Checks the packed mission path, including localized profiles and the base fallback.
void check_computer_profiles() {
    using namespace oa::kingdoms::app;
    for (const auto& row : profile_path_cases) {
        const auto folder = oa::test::make_scratch_directory("kingdoms-profile");
        const auto calls = std::span{profile_path_calls}.subspan(row.first_call, row.call_count);
        OA_CHECK(calls.front().called == profile_path_calls_language);
        const auto* language = reinterpret_cast<const char*>(row.locale_key);
        if (*language) {
            OA_CHECK(calls.size() == 2 && calls.back().called == profile_path_calls_size);
            std::filesystem::create_directory(folder / "ai");
            std::ofstream(folder / "ai" / "islands_de.txt", std::ios::binary)
                << std::string(static_cast<size_t>(calls.back().result.offset), ' ');
        }
        CampaignFile::Mission mission{};
        std::array<std::byte, sizeof mission> expected{};
        for (const auto& change :
             std::span{profile_path_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == profile_path_mission);
            expected.at(change.offset) = static_cast<std::byte>(change.value);
        }
        const auto* name = reinterpret_cast<const char*>(row.profile_text);
        {
            oa::AssetStore store(folder);
            OA_CHECK(set_computer_profile(mission, store, name, language));
            OA_CHECK(std::memcmp(&mission, expected.data(), sizeof mission) == 0);
            if (std::string_view(name) == "default") {
                mission = {};
                OA_CHECK(set_computer_profile(mission, store, "", language));
                OA_CHECK(std::memcmp(&mission, expected.data(), sizeof mission) == 0);
            }
            OA_CHECK(set_computer_profile(mission, store, std::string(248, 'x'), language));
            OA_CHECK(std::strlen(mission.strings[row.slot]) == 255);
            const auto prior = mission;
            OA_CHECK(!set_computer_profile(mission, store, std::string(249, 'x'), language));
            OA_CHECK(std::memcmp(&mission, &prior, sizeof mission) == 0);
        }
        std::filesystem::remove_all(folder);
    }
}

void check_book_fields() {
    using oa::kingdoms::app::CampaignFile;
    oa::AssetStore store(std::filesystem::path{"."});
    for (const auto& c : book_construct_cases) {
        CampaignFile::Mission mission{};
        auto raw = std::as_writable_bytes(std::span{&mission, 1});
        std::fill(raw.begin(), raw.end(), std::byte{0xa5});
        std::array<std::byte, sizeof mission> expected;
        expected.fill(std::byte{0xa5});
        for (const auto& change :
             std::span{book_construct_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == book_construct_file);
            expected.at(change.offset) = static_cast<std::byte>(change.value);
        }
        CampaignFile book(mission, c.kind, store);
        OA_CHECK(&book.record == &mission);
        OA_CHECK(std::equal(raw.begin(), raw.end(), expected.begin()));
    }
    for (const auto& c : book_description_cases) {
        CampaignFile::Mission mission{};
        const auto* description = oa::data::campaign_file::description(mission);
        OA_CHECK(c.result.buffer == book_description_file);
        OA_CHECK(description == reinterpret_cast<const char*>(&mission) + c.result.offset);
    }
}

void check_missions() {
    using namespace oa::kingdoms;
    const auto folder = oa::test::require_kingdoms_game_directory("campaign journal");
    const auto home = oa::test::make_scratch_directory("campaign-catalogue");
    // Browsing a book needs the mission text, but only the battle opens the briefing panel.
    std::filesystem::create_directory(home / "guis");
    std::ofstream(home / "guis" / "briefing.gui") << " ";
    oa::AssetStore store(std::vector<std::filesystem::path>{home, folder});
    store.discover(oa::kingdoms_discovery_plan());
    auto game = std::make_unique<KingdomsGame>();
    app::Campaign story(store, *game);
    auto& journal = story.journal;
    ui::screens_campaign::Progress progress;
    OA_CHECK(store.file_size("guis/briefing.gui") == 1);
    std::vector<std::string> reports;
    std::filesystem::create_directory(home / "players");
    OA_CHECK(story.open(store, reports, home / "players", {.progress = &progress}).empty());
    OA_CHECK(story.books.size() == 2 && reports.size() == 75);
    if (story.books.size() != 2)
        return;
    for (const auto& field : journal.root.children)
        if (field.name.text == "CampaignList") {
            OA_CHECK(field.x == 327 && field.y == 203 && field.height == 119);
            OA_CHECK(field.item_count == 2 && field.first_row == 0 && field.last_row == 1);
        }
    for (auto c : std::string_view("Walk"))
        journal.key(c);
    journal.click("OK");
    check_book_change(story);
    // The bank stores the mission table name. Only the book displays its localized title.
    const auto& iron = story.books[1];
    OA_CHECK(iron.titles.at(1) == "Dark Hulls");
    const auto* saved_name = iron.table.missions[1].name;
    OA_CHECK(!story.find_chapter(store, "missing.tdf", saved_name));
    OA_CHECK(!story.find_chapter(store, "book of darien.tdf", saved_name));
    const auto second = story.find_chapter(store, "THE IRON PLAGUE.TDF", saved_name);
    OA_CHECK(second && second->book == 1 && second->page == 2);
    for (int choice : {0, 1}) {
        journal.click("ChangeUser");
        journal.click(choice ? "IronPlague" : "BookOfDarien", true);
        const int count = choice ? 25 : 48;
        OA_CHECK(story.book().title == (choice ? "The Iron Plague" : "Book of Darien"));
        OA_CHECK(story.book().table.count == count);
        if (story.book().table.count != count)
            return;
        for (int i = 0; i < count; ++i) {
            OA_CHECK(story.read_orders(store).empty());
            OA_CHECK(journal.playable() == (i == 0));
            const auto& fields = journal.root.children;
            const auto line = std::find_if(fields.begin(), fields.end(), [](const auto& field) {
                return field.name.text == "ChapterNumber";
            });
            OA_CHECK(line != fields.end());
            if (line != fields.end()) {
                const auto& label = line->texts.at(static_cast<size_t>(line->state)).text;
                OA_CHECK(label.text == std::to_string(i + 1));
            }
            const auto& mission = story.mission;
            OA_CHECK(mission.header.kind == 1 && mission.mission_index == i);
            OA_CHECK(story.book().file == mission.campaign_name);
            const auto location =
                story.find_chapter(store, mission.campaign_name, mission.mission_name);
            OA_CHECK(
                location && location->book == choice &&
                location->page == static_cast<uint32_t>(i + 1)
            );
            OA_CHECK(std::string_view(mission.mission_name) == story.chapter().name);
            OA_CHECK(std::string("missions/") + story.chapter().file == story.mission_path);
            OA_CHECK(std::string("camps/") + story.book().file == mission.strings[0]);
            OA_CHECK(store.file_size(story.mission_path) > 0);
            OA_CHECK(mission.document == store.file_size(mission.strings[1]));
            OA_CHECK(mission.briefing == 1);
            OA_CHECK(mission.strings[3][0] == 0);
            OA_CHECK(store.file_size(mission.strings[0]) > 0);
            OA_CHECK(store.file_size(mission.strings[1]) > 0);
            // Some missions ship without a map program or a unit list.
            constexpr int darien_no_program[] = {5, 7, 23, 28, 41};
            constexpr int iron_no_program[] = {7, 10, 12, 14, 15, 17};
            constexpr int darien_no_list[] = {24, 32, 33, 36, 37, 38, 39, 40, 43};
            constexpr int iron_no_list[] = {12};
            const auto present = [i](std::span<const int> missing) {
                return std::find(missing.begin(), missing.end(), i + 1) == missing.end();
            };
            OA_CHECK(
                (store.file_size(mission.strings[2]) != 0) ==
                (choice ? present(iron_no_program) : present(darien_no_program))
            );
            OA_CHECK(
                (store.file_size(mission.strings[5]) != 0) ==
                (choice ? present(iron_no_list) : present(darien_no_list))
            );
            OA_CHECK(!story.orders.empty() && store.file_size(mission.strings[4]) > 0);
            OA_CHECK(story.notice.empty() == (i == 0));
            if (i == 0) {
                const auto stem =
                    std::string(choice ? "missions/takx01_dh" : "missions/takmission01_mt");
                const std::string movie = choice ? "takx01_dh.bik" : "takmission01_mt.bik";
                OA_CHECK("movies/" + movie == mission.strings[7]);
                OA_CHECK("movies/post" + movie == mission.strings[8]);
                if (choice)
                    OA_CHECK(
                        std::string_view(oa::data::campaign_file::description(mission)) ==
                        "Destroy Verunan ships"
                    );
                OA_CHECK(stem + ".tnt" == mission.strings[1]);
                OA_CHECK(stem + ".cob" == mission.strings[2]);
                OA_CHECK(stem + ".txt" == mission.strings[4]);
                OA_CHECK(stem + ".tdf" == mission.strings[5]);
                OA_CHECK(
                    story.orders.find(choice ? "Cult of Lokken" : "Protect Emen") !=
                    std::string::npos
                );
            }
            if (i == 0 && choice)
                aims_break_as_the_originals(story.orders);
            for (const auto& widget : journal.root.children) {
                const std::string_view name = widget.name.text;
                if (name == "Play")
                    OA_CHECK(widget.state == (i ? 0 : 2));
                if (name == "PreviousPage")
                    OA_CHECK(widget.state == (i ? 2 : 0));
                if (name == "NextPage")
                    OA_CHECK(widget.state == 0);
                if (name == "ChapterImage")
                    OA_CHECK(
                        !widget.frames.empty() &&
                        widget.frames.front().frame == (choice ? 50 : 1) + i
                    );
            }
            // A chapter that is not open is reached only as a saved mission's.
            journal.key(0x4000004f);
            journal.click("NextPage");
            OA_CHECK(journal.page() == static_cast<uint32_t>(i + 1));
            journal.resume_page(story.book().file, static_cast<uint32_t>(std::min(i + 2, count)));
            OA_CHECK(journal.page() == static_cast<uint32_t>(std::min(i + 2, count)));
        }
    }
    // Following a saved mission changes the page without changing the unlocked chapters.
    journal.resume_page("book of darien.tdf", 1);
    OA_CHECK(journal.player() == "Walk" && journal.mission() == "takmission01_mt");
    OA_CHECK(journal.playable() && progress.empty());
    journal.resume_page("the iron plague.tdf", 2);
    OA_CHECK(story.book().title == "The Iron Plague" && journal.page() == 2);
    OA_CHECK(!journal.playable() && progress.empty());
    journal.resume_page("the iron plague.tdf", 1);
    OA_CHECK(journal.mission() == "takx01_dh" && journal.playable());
    journal.click("ChangeUser");
    journal.click("BookOfDarien", true);
    journal.finish(false);
    OA_CHECK(journal.page() == 1 && progress.empty());
    journal.finish(true);
    OA_CHECK(journal.page() == 2 && journal.playable());
    journal.click("ChangeUser");
    journal.click("IronPlague", true);
    OA_CHECK(journal.page() == 1);
    journal.click("ChangeUser");
    journal.click("BookOfDarien", true);
    OA_CHECK(journal.page() == 2);
    journal.click("ChangeUser");
    journal.key('a');
    journal.click("OK");
    OA_CHECK(journal.page() == 1 && journal.player() == "a");
    std::filesystem::remove_all(home);
}

// Reference cases, generated: set rywpnwhqtr, 8 cases. Do not edit by hand.
enum DarienTriggerBuffer : int8_t {
    darien_trigger_script,
    darien_trigger_unit,
    darien_trigger_well,
    darien_trigger_town
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DarienTriggerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DarienTriggerCase {
    const char* name{};
    DarienTriggerRef script_ref{};
    DarienTriggerRef unit_ref{};
    DarienTriggerRef script_first{};
    DarienTriggerRef script_second{};
    int32_t script_count{};
    uint16_t unit_slot{};
    int32_t unit_px{};
    int32_t unit_pz{};
    int16_t unit_x{};
    int16_t unit_z{};
    DarienTriggerRef unit_definition{};
    uint32_t unit_bits{};
    uint8_t unit_seat{};
    uint32_t unit_flags{};
    int16_t well_x{};
    int16_t well_z{};
    int16_t well_x2{};
    int16_t well_z2{};
    int32_t well_radius{};
    int16_t town_x{};
    int16_t town_z{};
    int16_t town_x2{};
    int16_t town_z2{};
    int32_t town_radius{};
    /// Index into darien_trigger_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into darien_trigger_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DarienTriggerCase darien_trigger_cases[] = {
    {"start",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     73,
     173,
     {-1, 0},
     0u,
     0u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     0,
     1,
     0,
     1},
    {"town",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     32,
     46,
     {-1, 0},
     0u,
     0u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     1,
     2,
     1,
     2},
    {"town edge",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     112,
     84,
     {-1, 0},
     0u,
     0u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     3,
     2,
     3,
     3},
    {"well edge",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     105,
     76,
     {-1, 0},
     0u,
     0u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     5,
     2,
     6,
     3},
    {"well only",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     120,
     76,
     {-1, 0},
     0u,
     0u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     7,
     2,
     9,
     2},
    {"outside",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     156,
     76,
     {-1, 0},
     0u,
     0u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     9,
     1,
     11,
     1},
    {"both already fired",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     110,
     76,
     {-1, 0},
     2147483651u,
     0u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     10,
     0,
     12,
     0},
    {"enemy",
     {darien_trigger_script, 0},
     {darien_trigger_unit, 0},
     {darien_trigger_well, 0},
     {darien_trigger_town, 0},
     2,
     110u,
     0,
     0,
     130,
     76,
     {-1, 0},
     2147483648u,
     1u,
     16777248u,
     130,
     76,
     0,
     0,
     25,
     32,
     46,
     112,
     84,
     0,
     10,
     1,
     12,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DarienTriggerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DarienTriggerChange darien_trigger_changes[] = {
    {darien_trigger_unit, 215, 0x80},
    {darien_trigger_unit, 212, 0x02},
    {darien_trigger_unit, 215, 0x80},
    {darien_trigger_unit, 212, 0x03},
    {darien_trigger_unit, 215, 0x80},
    {darien_trigger_unit, 212, 0x03},
    {darien_trigger_unit, 215, 0x80},
    {darien_trigger_unit, 212, 0x01},
    {darien_trigger_unit, 215, 0x80},
    {darien_trigger_unit, 215, 0x80},
    {darien_trigger_unit, 212, 0x01},
};

enum DarienTriggerCalled : uint8_t { darien_trigger_calls_invoke };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DarienTriggerCall {
    DarienTriggerCalled called{};
    uint8_t argument_count{};
    DarienTriggerRef arguments[9]{};
    DarienTriggerRef result{};
};

inline constexpr DarienTriggerCall darien_trigger_calls[] = {
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 2},
      {-1, 110},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 2},
      {-1, 110},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 3},
      {-1, 1},
      {-1, 110},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 2},
      {-1, 110},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 3},
      {-1, 0},
      {-1, 110},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 3},
      {-1, 1},
      {-1, 110},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 2},
      {-1, 110},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 3},
      {-1, 0},
      {-1, 110},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 3},
      {-1, 1},
      {-1, 110},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 2},
      {-1, 110},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 3},
      {-1, 0},
      {-1, 110},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 2},
      {-1, 110},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {darien_trigger_calls_invoke,
     9,
     {{darien_trigger_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 3},
      {-1, 0},
      {-1, 110},
      {-1, 1},
      {-1, 0}},
     {-1, 0}},
};
// End of reference cases rywpnwhqtr.

// Reference cases, generated: set nnyvjnhmzj, 12 cases. Do not edit by hand.
enum DarienVictoryBuffer : int8_t {
    darien_victory_control,
    darien_victory_game,
    darien_victory_mission,
    darien_victory_window,
    darien_victory_condition,
    darien_victory_primary,
    darien_victory_secondary,
    darien_victory_definition,
    darien_victory_unit
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DarienVictoryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DarienVictoryCase {
    const char* name{};
    DarienVictoryRef control_ref{};
    DarienVictoryRef control_first{};
    int32_t control_count{};
    int32_t control_enabled{};
    DarienVictoryRef game_mission{};
    int32_t game_active{};
    DarienVictoryRef game_windows{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t mission_kind{};
    DarienVictoryRef window_unit{};
    DarienVictoryRef condition_query{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    DarienVictoryRef condition_visit{};
    uint8_t condition_key[8]{};
    int32_t condition_x{};
    int32_t condition_z{};
    int32_t condition_radius{};
    uint8_t definition_key[8]{};
    uint16_t unit_slot{};
    int32_t unit_px{};
    int32_t unit_pz{};
    int16_t unit_x{};
    int16_t unit_z{};
    DarienVictoryRef unit_definition{};
    uint32_t unit_bits{};
    uint8_t unit_seat{};
    uint32_t unit_flags{};
    DarienVictoryRef match{};
    int32_t result{};
    /// Index into darien_victory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into darien_victory_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DarienVictoryCase darien_victory_cases[] = {
    {"1 center",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     136314880,
     79691776,
     15728640,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     136314880,
     79691776,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     1,
     0,
     2,
     0,
     1},
    {"1 edge",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     136314880,
     79691776,
     15728640,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     152043520,
     79691776,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     1,
     2,
     2,
     1,
     1},
    {"1 outside",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     136314880,
     79691776,
     15728640,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     153092096,
     79691776,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     0,
     4,
     0,
     2,
     0},
    {"1 outside diagonal",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     136314880,
     79691776,
     15728640,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     152043520,
     80740352,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     0,
     4,
     0,
     2,
     0},
    {"1 escort",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     136314880,
     79691776,
     15728640,
     {65u, 82u, 65u, 83u, 87u, 79u, 82u, 68u},
     110u,
     136314880,
     79691776,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     0,
     4,
     0,
     2,
     0},
    {"1 enemy",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     136314880,
     79691776,
     15728640,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     136314880,
     79691776,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     1u,
     16777248u,
     {darien_victory_game, 0},
     0,
     4,
     0,
     2,
     0},
    {"2 center",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     134217728,
     35651584,
     16777216,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     134217728,
     35651584,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     1,
     4,
     2,
     2,
     1},
    {"2 edge",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     134217728,
     35651584,
     16777216,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     150994944,
     35651584,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     1,
     6,
     2,
     3,
     1},
    {"2 outside",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     134217728,
     35651584,
     16777216,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     152043520,
     35651584,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     0,
     8,
     0,
     4,
     0},
    {"2 outside diagonal",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     134217728,
     35651584,
     16777216,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     150994944,
     36700160,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     0,
     8,
     0,
     4,
     0},
    {"2 escort",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     134217728,
     35651584,
     16777216,
     {65u, 82u, 65u, 83u, 87u, 79u, 82u, 68u},
     110u,
     134217728,
     35651584,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     0u,
     16777248u,
     {darien_victory_game, 0},
     0,
     8,
     0,
     4,
     0},
    {"2 enemy",
     {darien_victory_control, 0},
     {darien_victory_condition, 0},
     1,
     1,
     {darien_victory_mission, 0},
     1,
     {darien_victory_window, 0},
     1,
     1,
     1,
     {darien_victory_unit, 0},
     {darien_victory_primary, 0},
     0,
     0,
     {darien_victory_secondary, 0},
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     134217728,
     35651584,
     16777216,
     {78u, 80u, 67u, 69u, 77u, 69u, 78u, 0u},
     110u,
     134217728,
     35651584,
     0,
     0,
     {darien_victory_definition, 0},
     0u,
     1u,
     16777248u,
     {darien_victory_game, 0},
     0,
     8,
     0,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DarienVictoryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DarienVictoryChange darien_victory_changes[] = {
    {darien_victory_condition, 4, 0x01},
    {darien_victory_condition, 8, 0x01},
    {darien_victory_condition, 4, 0x01},
    {darien_victory_condition, 8, 0x01},
    {darien_victory_condition, 4, 0x01},
    {darien_victory_condition, 8, 0x01},
    {darien_victory_condition, 4, 0x01},
    {darien_victory_condition, 8, 0x01},
};

enum DarienVictoryCalled : uint8_t { darien_victory_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DarienVictoryCall {
    DarienVictoryCalled called{};
    uint8_t argument_count{};
    DarienVictoryRef arguments[4]{};
    DarienVictoryRef result{};
};

inline constexpr DarienVictoryCall darien_victory_calls[] = {
    {darien_victory_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {darien_victory_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {darien_victory_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {darien_victory_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};
// End of reference cases nnyvjnhmzj.

namespace darien {
using namespace oa::kingdoms;
namespace script = sim::scenario::map_script;
namespace goals = sim::scenario::victory;
namespace outcome = sim::scenario::mission_end;

struct TriggerCalls {
    std::span<const DarienTriggerCall> remaining{};
};

/// Check the town and well separately, together and after both have fired.
void check_triggers() {
    for (const auto& row : darien_trigger_cases) {
        script::MapScript map{};
        map.trigger_count = row.script_count;
        map.trigger_filled[0] = 1;
        map.trigger_filled[1] = 1;
        map.triggers[0] = {row.well_x, row.well_z, row.well_x2, row.well_z2, row.well_radius};
        map.triggers[1] = {row.town_x, row.town_z, row.town_x2, row.town_z2, row.town_radius};
        KingdomsUnit unit{};
        unit.cell[0] = row.unit_x;
        unit.cell[1] = row.unit_z;
        unit.flags = row.unit_flags;
        unit.trigger_bits = row.unit_bits;
        unit.slot_index = row.unit_slot;
        unit.seat_byte = row.unit_seat;
        TriggerCalls calls{std::span(darien_trigger_calls).subspan(row.first_call, row.call_count)};
        script::MapScriptHooks hooks{};
        hooks.context = &calls;
        hooks.invoke = [](void* context,
                          script::MapScript&,
                          const char* name,
                          int32_t callback,
                          int32_t immediate,
                          int32_t count,
                          int32_t a,
                          int32_t b,
                          int32_t c,
                          int32_t d) {
            auto& queue = static_cast<TriggerCalls*>(context)->remaining;
            OA_CHECK(!queue.empty());
            if (queue.empty())
                return;
            const auto& call = queue.front();
            queue = queue.subspan(1);
            OA_CHECK(
                std::string_view(name) ==
                (call.arguments[4].offset == 2 ? "UnitCreated" : "TriggerHit")
            );
            const std::array args{callback, immediate, count, a, b, c, d};
            for (size_t i = 0; i < args.size(); ++i)
                OA_CHECK(args[i] == call.arguments[i + 2].offset);
        };
        auto expected = unit;
        for (const auto& change :
             std::span(darien_trigger_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == darien_trigger_unit);
            std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
                std::byte{change.value};
        }
        script::sim_script_unit_created(map, unit, hooks);
        OA_CHECK(calls.remaining.empty());
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

/// The area visit and victory check share one occupied grid cell.
struct Visit {
    sim::map::MapWorld world{};
    goals::Controller goals{};
    goals::Hooks services{};
    std::span<const DarienVictoryCall> sounds{};
};

/// Run the campaign condition list, grid walk, unit check and victory cue together.
void check_well() {
    for (const auto& row : darien_victory_cases) {
        Visit visit{};
        auto& list = visit.goals;
        list.enabled = row.control_enabled;
        list.victory_count = row.control_count;
        auto& goal = list.victory.front();
        goal.kind = goals::Kind::move_unit_to_radius;
        goal.point = {row.condition_x, 0, row.condition_z};
        goal.radius = row.condition_radius;
        std::memcpy(goal.type_name, row.condition_key, sizeof row.condition_key);
        auto expected = goal;
        for (const auto& change :
             std::span(darien_victory_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == darien_victory_condition);
            std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
                std::byte{change.value};
        }
        KingdomsGame game{};
        game.players[0].units_built = row.game_active;
        game.unit_grid_x = row.game_width;
        game.unit_grid_y = row.game_height;
        sim::map::GridCell cell{};
        cell.head = row.unit_slot;
        KingdomsUnitDef definition{};
        std::memcpy(definition.unitname, row.definition_key, sizeof row.definition_key);
        std::vector<KingdomsUnit> units(row.unit_slot + 1);
        auto& unit = units.back();
        unit.slot_index = row.unit_slot;
        unit.pos_x = row.unit_px;
        unit.pos_z = row.unit_pz;
        unit.seat_byte = row.unit_seat;
        unit.flags = row.unit_flags;
        visit.world.game = &game;
        visit.world.units = units.data();
        visit.world.units_end = &unit;
        visit.world.definitions = &definition;
        visit.world.world_grid = &cell;
        visit.sounds = std::span(darien_victory_calls).subspan(row.first_call, row.call_count);
        auto& hooks = visit.services;
        hooks.context = &visit;
        hooks.unit_def = [](void* context, const KingdomsUnit&) {
            return static_cast<Visit*>(context)->world.definitions;
        };
        hooks.play_named_sound =
            [](void* context, const char* name, int32_t kind, int32_t zero, int32_t volume) {
                auto& queue = static_cast<Visit*>(context)->sounds;
                OA_CHECK(!queue.empty());
                if (queue.empty())
                    return;
                const auto& call = queue.front();
                queue = queue.subspan(1);
                OA_CHECK(std::string_view(name) == "Victory Condition");
                OA_CHECK(kind == call.arguments[1].offset);
                OA_CHECK(zero == call.arguments[2].offset);
                OA_CHECK(volume == call.arguments[3].offset);
            };
        hooks.visit_area = [](void* context,
                              const sim::map::CellPoint& point,
                              int32_t radius,
                              goals::RadiusVisitor visitor) {
            sim::map::sim_visit_area(
                point,
                radius,
                static_cast<Visit*>(context)->world,
                [](void* data, KingdomsUnit& found) {
                    (*static_cast<goals::RadiusVisitor*>(data))(found);
                },
                &visitor
            );
        };
        hooks.campaign_victory = [](void* context, goals::Controller& current) {
            outcome::EndLists checks{};
            checks.victory_count = current.victory_count;
            checks.victory[0] = 1;
            outcome::EndHooks events{};
            events.context = context;
            events.query = [](void* owner, oa_ref32 ref) {
                auto& state = *static_cast<Visit*>(owner);
                return static_cast<uint32_t>(
                    goals::sim_scan_move_to_radius(state.goals.victory.at(ref - 1), state.services)
                );
            };
            return outcome::sim_end_list_all_pass(
                       checks, *static_cast<Visit*>(context)->world.game, events
                   ) != 0;
        };
        const sim::core::units::MissionHeader mission{row.mission_kind};
        OA_CHECK(
            static_cast<int32_t>(
                goals::sim_handle_game_end_check(list, mission, game, {}, hooks)
            ) == row.result
        );
        OA_CHECK(visit.sounds.empty());
        OA_CHECK(std::memcmp(&goal, &expected, sizeof goal) == 0);
    }
}

// Reference cases, generated: set zrjqkmvrxq, 3 cases. Do not edit by hand.
enum DarienDefeatBuffer : int8_t {
    darien_defeat_control,
    darien_defeat_game,
    darien_defeat_mission,
    darien_defeat_condition,
    darien_defeat_primary,
    darien_defeat_secondary,
    darien_defeat_unit
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DarienDefeatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DarienDefeatCase {
    const char* name{};
    DarienDefeatRef control_ref{};
    DarienDefeatRef control_first{};
    int32_t control_count{};
    int32_t control_enabled{};
    int32_t control_scripted{};
    int32_t control_win{};
    DarienDefeatRef game_mission{};
    int32_t game_active{};
    DarienDefeatRef game_first{};
    DarienDefeatRef game_last{};
    int32_t mission_kind{};
    DarienDefeatRef condition_query{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    DarienDefeatRef condition_visit{};
    uint32_t unit_flags{};
    DarienDefeatRef match{};
    int32_t result{};
    /// Index into darien_defeat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into darien_defeat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DarienDefeatCase darien_defeat_cases[] = {
    {"Emen and escort alive",
     {darien_defeat_control, 0},
     {darien_defeat_condition, 0},
     1,
     1,
     0,
     0,
     {darien_defeat_mission, 0},
     1,
     {darien_defeat_unit, 0},
     {darien_defeat_unit, 0},
     1,
     {darien_defeat_primary, 0},
     0,
     0,
     {darien_defeat_secondary, 0},
     16777248u,
     {darien_defeat_game, 0},
     0,
     0,
     0,
     0,
     1},
    {"Emen death with escort alive",
     {darien_defeat_control, 0},
     {darien_defeat_condition, 0},
     1,
     1,
     1,
     0,
     {darien_defeat_mission, 0},
     1,
     {darien_defeat_unit, 0},
     {darien_defeat_unit, 0},
     1,
     {darien_defeat_primary, 0},
     0,
     0,
     {darien_defeat_secondary, 0},
     16777248u,
     {darien_defeat_game, 0},
     1,
     0,
     0,
     1,
     0},
    {"seat wiped",
     {darien_defeat_control, 0},
     {darien_defeat_condition, 0},
     1,
     1,
     0,
     0,
     {darien_defeat_mission, 0},
     1,
     {darien_defeat_unit, 0},
     {darien_defeat_unit, 0},
     1,
     {darien_defeat_primary, 0},
     0,
     0,
     {darien_defeat_secondary, 0},
     0u,
     {darien_defeat_game, 0},
     1,
     0,
     1,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DarienDefeatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DarienDefeatChange darien_defeat_changes[] = {
    {darien_defeat_condition, 4, 0x01},
};

enum DarienDefeatCalled : uint8_t { darien_defeat_calls_timer };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DarienDefeatCall {
    DarienDefeatCalled called{};
    uint8_t argument_count{};
    DarienDefeatRef arguments[1]{};
    DarienDefeatRef result{};
};

inline constexpr DarienDefeatCall darien_defeat_calls[] = {
    {darien_defeat_calls_timer, 0, {}, {-1, 0}},
    {darien_defeat_calls_timer, 0, {}, {-1, 0}},
};
// End of reference cases zrjqkmvrxq.

/// The mission script can report a defeat while other local units still live.
void check_defeat() {
    for (const auto& row : darien_defeat_cases) {
        KingdomsGame game{};
        game.players[0].units_built = row.game_active;
        KingdomsUnit unit{};
        unit.flags = row.unit_flags;
        outcome::MissionHeader mission{row.mission_kind};
        outcome::UnitEnv env{};
        env.game = &game;
        env.mission = &mission;
        env.units = &unit;
        env.unit_count = 1;
        outcome::EndState state{};
        auto& list = state.lists;
        list.enabled = row.control_enabled;
        list.defeat_count = row.control_count;
        list.defeat[0] = 1;
        KingdomsMatchSettings settings{};
        if (row.control_scripted)
            script::cob_set_mission_value(game, settings, list, 2, row.control_win, {});

        struct Poll {
            outcome::UnitCheck check{{outcome::Kind::all_killed}};
            outcome::UnitEnv& env;
            std::span<const DarienDefeatCall> calls;
        } poll{
            .env = env,
            .calls = std::span(darien_defeat_calls).subspan(row.first_call, row.call_count)
        };

        auto expected = poll.check;
        for (const auto& change :
             std::span(darien_defeat_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == darien_defeat_condition);
            std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
                std::byte{change.value};
        }
        outcome::EndHooks hooks{};
        hooks.context = &poll;
        hooks.timed = [](void* context) -> uint8_t {
            auto& calls = static_cast<Poll*>(context)->calls;
            OA_CHECK(!calls.empty());
            if (calls.empty())
                return 0;
            const auto& timer = calls.front();
            calls = calls.subspan(1);
            OA_CHECK(timer.called == darien_defeat_calls_timer);
            OA_CHECK(timer.argument_count == 0);
            OA_CHECK(timer.result.buffer == -1);
            return static_cast<uint8_t>(timer.result.offset);
        };
        hooks.query = [](void* context, oa_ref32 ref) {
            auto& active = *static_cast<Poll*>(context);
            OA_CHECK(ref == 1);
            return outcome::sim_test_seat_cleared(active.check, active.env, {});
        };
        OA_CHECK(
            outcome::sim_poll_mission_end(state, env, hooks) == static_cast<uint32_t>(row.result)
        );
        OA_CHECK(poll.calls.empty());
        OA_CHECK(std::memcmp(&poll.check, &expected, sizeof expected) == 0);
    }
}
} // namespace darien

} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--data")
        check_missions();
    darien::check_triggers();
    darien::check_well();
    darien::check_defeat();
    check_computer_profiles();
    check_book_fields();
    check_captions();
    check_chapter_images();
    return oa::test::check_exit_status();
}
