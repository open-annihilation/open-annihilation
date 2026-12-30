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
#include "oa/test/reference_cases.hpp"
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

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/campaign_test.txt"
};

enum ChapterPictureBuffer : int8_t {
    chapter_picture_panel,
    chapter_picture_book,
    chapter_picture_file,
    chapter_picture_page,
    chapter_picture_image
};

struct ChapterPictureCase {
    const char* name{};
    oa::test::Ref screen{};
    oa::test::Ref book_title{};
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

enum ChapterPictureCalled : uint8_t {
    chapter_picture_calls_book,
    chapter_picture_calls_page,
    chapter_picture_calls_find
};

inline const auto& chapter_picture_cases =
    reference_file.cases<ChapterPictureCase, 6>("chapter_picture");
inline const auto& chapter_picture_changes = reference_file.changes<24>("chapter_picture");
inline const auto& chapter_picture_calls =
    reference_file.calls<ChapterPictureCalled, 3, 43>("chapter_picture");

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
    static_assert(names.size() == oa::test::row_count<decltype(chapter_picture_cases)>);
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
enum BookConstructBuffer : int8_t { book_construct_file };

struct BookConstructCase {
    oa::test::Ref self{};
    int32_t kind{};
    oa::test::Ref result{};
    /// Index into book_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& book_construct_cases = reference_file.cases<BookConstructCase, 3>("book_construct");
inline const auto& book_construct_changes = reference_file.changes<207>("book_construct");

enum BookDescriptionBuffer : int8_t { book_description_file };

struct BookDescriptionCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
};

inline const auto& book_description_cases = reference_file.cases<BookDescriptionCase, 1>("book_description");

// clang-format on

enum ProfilePathBuffer : int8_t {
    profile_path_mission,
    profile_path_folder,
    profile_path_profile,
    profile_path_suffix,
    profile_path_locale
};

struct ProfilePathCase {
    const char* name{};
    oa::test::Ref record{};
    int32_t slot{};
    oa::test::Ref arg_folder{};
    oa::test::Ref arg_profile{};
    oa::test::Ref arg_suffix{};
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

enum ProfilePathCalled : uint8_t { profile_path_calls_language, profile_path_calls_size };

inline const auto& profile_path_cases = reference_file.cases<ProfilePathCase, 5>("profile_path");
inline const auto& profile_path_changes = reference_file.changes<73>("profile_path");
inline const auto& profile_path_calls =
    reference_file.calls<ProfilePathCalled, 1, 7>("profile_path");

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

enum DarienTriggerBuffer : int8_t {
    darien_trigger_script,
    darien_trigger_unit,
    darien_trigger_well,
    darien_trigger_town
};

struct DarienTriggerCase {
    const char* name{};
    oa::test::Ref script_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref script_first{};
    oa::test::Ref script_second{};
    int32_t script_count{};
    uint16_t unit_slot{};
    int32_t unit_px{};
    int32_t unit_pz{};
    int16_t unit_x{};
    int16_t unit_z{};
    oa::test::Ref unit_definition{};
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

enum DarienTriggerCalled : uint8_t { darien_trigger_calls_invoke };

using DarienTriggerCall = oa::test::Call<DarienTriggerCalled, 9>;

inline const auto& darien_trigger_cases =
    reference_file.cases<DarienTriggerCase, 8>("darien_trigger");
inline const auto& darien_trigger_changes = reference_file.changes<11>("darien_trigger");
inline const auto& darien_trigger_calls =
    reference_file.calls<DarienTriggerCalled, 9, 13>("darien_trigger");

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

struct DarienVictoryCase {
    const char* name{};
    oa::test::Ref control_ref{};
    oa::test::Ref control_first{};
    int32_t control_count{};
    int32_t control_enabled{};
    oa::test::Ref game_mission{};
    int32_t game_active{};
    oa::test::Ref game_windows{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t mission_kind{};
    oa::test::Ref window_unit{};
    oa::test::Ref condition_query{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    oa::test::Ref condition_visit{};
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
    oa::test::Ref unit_definition{};
    uint32_t unit_bits{};
    uint8_t unit_seat{};
    uint32_t unit_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into darien_victory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into darien_victory_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DarienVictoryCalled : uint8_t { darien_victory_calls_sound };

using DarienVictoryCall = oa::test::Call<DarienVictoryCalled, 4>;

inline const auto& darien_victory_cases =
    reference_file.cases<DarienVictoryCase, 12>("darien_victory");
inline const auto& darien_victory_changes = reference_file.changes<8>("darien_victory");
inline const auto& darien_victory_calls =
    reference_file.calls<DarienVictoryCalled, 4, 4>("darien_victory");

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

enum DarienDefeatBuffer : int8_t {
    darien_defeat_control,
    darien_defeat_game,
    darien_defeat_mission,
    darien_defeat_condition,
    darien_defeat_primary,
    darien_defeat_secondary,
    darien_defeat_unit
};

struct DarienDefeatCase {
    const char* name{};
    oa::test::Ref control_ref{};
    oa::test::Ref control_first{};
    int32_t control_count{};
    int32_t control_enabled{};
    int32_t control_scripted{};
    int32_t control_win{};
    oa::test::Ref game_mission{};
    int32_t game_active{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    int32_t mission_kind{};
    oa::test::Ref condition_query{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    oa::test::Ref condition_visit{};
    uint32_t unit_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into darien_defeat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into darien_defeat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DarienDefeatCalled : uint8_t { darien_defeat_calls_timer };

using DarienDefeatCall = oa::test::Call<DarienDefeatCalled, 1>;

inline const auto& darien_defeat_cases = reference_file.cases<DarienDefeatCase, 3>("darien_defeat");
inline const auto& darien_defeat_changes = reference_file.changes<1>("darien_defeat");
inline const auto& darien_defeat_calls =
    reference_file.calls<DarienDefeatCalled, 1, 2>("darien_defeat");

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
