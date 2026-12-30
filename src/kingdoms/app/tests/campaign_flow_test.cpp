// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drives the application through representative chapters of both installed
// books. Each chapter is loaded and ended at tick 0. With a favorite player
// already stored, flow/specs/navigation.json single_player (lines 376-429)
// records bod before playerdialogue. The test asserts that order for the
// screens the application shows.

#include "oa/kingdoms/app/start.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/campaign.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {
bool assign_declared_side(
    int8_t& side, std::string_view description, const KingdomsSide* sides, int32_t count
);
}

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

/// The first side name in the line wins, including side 0 when a later name is also present.
void first_declared_side_wins() {
    oa::kingdoms::KingdomsSide sides[2]{};
    std::snprintf(sides[0].name, sizeof sides[0].name, "ARAMON");
    std::snprintf(sides[1].name, sizeof sides[1].name, "TAROS");
    int8_t side = 7;
    const bool found =
        oa::kingdoms::app::assign_declared_side(side, "logo 0 aramon and then taros", sides, 2);
    OA_CHECK(found);
    OA_CHECK(side == 0);
}

constexpr char kBook[] = "camps/book of darien.tdf";
constexpr char kPlague[] = "camps/the iron plague.tdf";
constexpr char kBody[] =
    "The Iron Plague is not installed in this TA: Kingdoms folder. Creon, the "
    "Iron Plague campaign and its maps are not available, and games that allow "
    "Creon cannot be joined.";

constexpr std::string_view kNotice = "oa_box_iron_plague_missing";
constexpr char kIronProgress[] =
    "Campaign progress SavedGames/Walker/highwaterEXPthe iron plague.tdf.tak";

struct Run {
    int status{};
    std::string output{};
    std::string errors{};
};

struct MissionFact {
    std::string name{};
    std::string line{};
    std::string side{};
    std::string prefix{};
    /// "movies/post" plus the mission stem. A localized file keeps that stem.
    std::string movie{};
};

char lower_ascii(char letter) {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

bool same_letter(char left, char right) {
    return lower_ascii(left) == lower_ascii(right);
}

bool has_letter(std::string_view text) {
    for (char letter : text)
        if ((letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z'))
            return true;
    return false;
}

bool name_in_line(std::string_view description, std::string_view token) {
    return std::search(
               description.begin(),
               description.end(),
               token.begin(),
               token.end(),
               [](char left, char right) { return same_letter(left, right); }
           ) != description.end();
}

std::string copied(const char* field, std::size_t count) {
    return std::string(field, ::strnlen(field, count));
}

std::string text_of(const oa::AssetData& data) {
    return std::string(data.bytes.begin(), data.bytes.end());
}

const std::string* find_path(const std::vector<std::string>& paths, std::string_view name) {
    for (const auto& path : paths)
        if (path == name)
            return &path;
    return nullptr;
}

Run drive(const oa::kingdoms::app::Launch& launch) {
    std::ostringstream output;
    std::ostringstream errors;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    auto* previous_errors = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::run(launch, quiet);
    std::cout.rdbuf(previous);
    std::cerr.rdbuf(previous_errors);
    return {status, output.str(), errors.str()};
}

void report_failure(const Run& run) {
    std::fprintf(stderr, "%s\n", run.errors.c_str());
    const auto start = run.output.size() > 4000 ? run.output.size() - 4000 : 0;
    std::fprintf(stderr, "%s\n", run.output.c_str() + start);
}

oa::kingdoms::app::Launch
base_launch(const std::filesystem::path& folder, const std::filesystem::path& home) {
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    launch.profiles = home;
    launch.preferences_file = home / "options";
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    return launch;
}

void write_steps(const std::filesystem::path& path, const std::string& steps) {
    std::ofstream(path) << "{\"steps\":[" << steps << "]}";
}

std::string move_to(int x, int y) {
    return "{\"kind\":\"pointer_move\",\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y) +
           "}";
}

std::string click_at(int x, int y) {
    return move_to(x, y) + ",{\"kind\":\"button_down\"},{\"kind\":\"button_up\"}";
}

std::string step_at(int frame, const std::string& events) {
    return "{\"frame\":" + std::to_string(frame) + ",\"events\":[" + events + "]}";
}

bool read_notice_ok(const std::string& output, int& x, int& y, int& width, int& height) {
    const auto at = output.find("Notice ok ");
    if (at == std::string::npos)
        return false;
    std::istringstream line(output.substr(at));
    std::string notice;
    std::string word;
    return static_cast<bool>(line >> notice >> word >> x >> y >> width >> height) &&
           notice == "Notice" && word == "ok";
}

void save_suppressed(const oa::kingdoms::app::Launch& launch) {
    oa::kingdoms::platform::Options options;
    options.set_flag("", "PretendNoExpansion", true);
    oa::platform::preferences::save(*launch.preferences_file, options.preference_entries());
}

void notice_once(const std::filesystem::path& folder) {
    const auto home = oa::test::make_scratch_directory("kingdoms-iron-notice");
    const auto script = home / "events.json";
    auto launch = base_launch(folder, home);
    save_suppressed(launch);
    launch.frame_limit = 1;
    const auto shown = drive(launch);
    if (shown.status != 0)
        report_failure(shown);
    OA_CHECK(shown.status == 0);
    OA_CHECK(shown.output.find("OA screen oa_box_iron_plague_missing") != std::string::npos);
    // Its 400 by 150 points are centred on the 640x480 menu.
    OA_CHECK(shown.output.find("Notice origin 120 165") != std::string::npos);
    OA_CHECK(shown.output.find("Notice focus 0") != std::string::npos);
    OA_CHECK(shown.output.find(std::string("Iron Plague\n") + kBody) != std::string::npos);
    OA_CHECK(shown.output.find("OA screen mainmenu1") == std::string::npos);
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
    const bool placed = read_notice_ok(shown.output, left, top, width, height);
    OA_CHECK(placed);
    if (!placed) {
        std::filesystem::remove_all(home);
        return;
    }

    const int x = left + width / 2;
    const int y = top + height / 2;
    write_steps(script, step_at(1, move_to(0, 0)));
    launch.input_events = script;
    const auto missed = drive(launch);
    if (missed.status != 0)
        report_failure(missed);
    OA_CHECK(missed.status == 0);
    OA_CHECK(missed.output.find("Notice hit") == std::string::npos);
    OA_CHECK(missed.output.find("OA screen mainmenu1") == std::string::npos);

    write_steps(script, step_at(1, move_to(x, y)));
    const auto moved = drive(launch);
    if (moved.status != 0)
        report_failure(moved);
    OA_CHECK(moved.status == 0);
    OA_CHECK(moved.output.find("Notice hit") != std::string::npos);
    OA_CHECK(moved.output.find("OA screen mainmenu1") == std::string::npos);

    write_steps(script, step_at(1, click_at(x, y)) + "," + step_at(2, click_at(320, 300)));
    launch.frame_limit = 3;
    const auto closed = drive(launch);
    if (closed.status != 0)
        report_failure(closed);
    OA_CHECK(closed.status == 0);
    OA_CHECK(closed.output.find("OA screen mainmenu1") != std::string::npos);
    OA_CHECK(closed.output.find("Opened campaign choice.") != std::string::npos);
    oa::kingdoms::platform::Options saved;
    saved.restore(oa::platform::preferences::load(*launch.preferences_file));
    const auto folder_text = oa::platform::path_to_utf8(folder);
    OA_CHECK(saved.text("", "IronPlagueNoticeFolder").value_or("") == folder_text);

    launch.input_events.clear();
    launch.frame_limit = 1;
    const auto second = drive(launch);
    if (second.status != 0)
        report_failure(second);
    OA_CHECK(second.status == 0);
    OA_CHECK(second.output.find(kNotice) == std::string::npos);
    std::filesystem::remove_all(home);
}

void walk_without_expansion(const std::filesystem::path& folder) {
    const auto home = oa::test::make_scratch_directory("kingdoms-campaign-no-expansion");
    auto launch = base_launch(folder, home);
    launch.campaign_walk = true;
    launch.campaign_chapters = 1;
    launch.frame_limit = 1;
    save_suppressed(launch);
    const auto run = drive(launch);
    const std::string text = run.output + run.errors;
    if (run.status == 0)
        report_failure(run);
    OA_CHECK(run.status != 0);
    OA_CHECK(
        text.find("The Iron Plague is not available for the campaign walk.") != std::string::npos
    );
    OA_CHECK(run.output.find("Campaign walk Book of Darien") != std::string::npos);
    OA_CHECK(run.output.find("Campaign walk The Iron Plague") == std::string::npos);
    std::filesystem::remove_all(home);
}

std::string briefing_line(const oa::AssetStore& store, std::string_view stem) {
    const auto file = store.read_if_present(std::string("missions/") + std::string(stem) + ".txt");
    if (!file)
        return {};
    std::string line;
    const auto take = [&](std::string& current) {
        if (current.size() >= 12 && has_letter(current))
            return true;
        current.clear();
        return false;
    };
    for (char byte : file->bytes) {
        if (byte == '\n' || byte == '\r') {
            if (take(line))
                return line;
            continue;
        }
        line.push_back(byte);
    }
    if (take(line))
        return line;
    return {};
}

int count_occurrences(std::string_view text, std::string_view needle) {
    int count = 0;
    for (std::size_t at = 0; (at = text.find(needle, at)) != std::string_view::npos;
         at += needle.size())
        ++count;
    return count;
}

bool followed(std::string_view text, std::string_view mark, std::string_view later) {
    const auto at = text.rfind(mark);
    if (at == std::string_view::npos)
        return false;
    return text.find(later, at + mark.size()) != std::string_view::npos;
}

std::string last_prefixed(std::string_view text, std::string_view prefix) {
    std::string last;
    for (std::size_t at = 0; (at = text.find(prefix, at)) != std::string_view::npos;
         at += prefix.size()) {
        const auto end = text.find('\n', at);
        const auto length = end == std::string_view::npos ? text.size() - at : end - at;
        last = std::string(text.substr(at, length));
    }
    return last;
}

bool mission_facts(
    const oa::AssetStore& store,
    const oa::kingdoms::data::defs_sides::SideTable& sides,
    const oa::kingdoms::data::campaign::CampaignTable& table,
    std::vector<MissionFact>& facts
) {
    for (int32_t index = 0; index < table.count; ++index) {
        const auto& mission = table.missions[index];
        MissionFact fact;
        fact.name = mission.name;
        auto stem = copied(mission.file, sizeof mission.file);
        const auto dot = stem.rfind('.');
        if (dot != std::string::npos)
            stem.resize(dot);
        fact.movie = "movies/post" + stem;
        fact.line = briefing_line(store, fact.name);
        if (fact.line.empty()) {
            std::fprintf(stderr, "no briefing line in %s\n", fact.name.c_str());
            return false;
        }
        const auto ota = store.read_if_present(std::string("missions/") + mission.file);
        if (!ota)
            return false;
        oa::formats::tdf::OwnedDocument document;
        if (!document.parse(text_of(*ota)))
            return false;
        const auto* header = oa::formats::tdf::find_child(document.root(), "GlobalHeader");
        const char* row = header ? oa::formats::tdf::find_value(header, "Player1") : nullptr;
        if (!row)
            return false;
        bool matched = false;
        for (int32_t side = 0; side < sides.count; ++side) {
            const auto name = copied(sides.sides[side].name, sizeof sides.sides[side].name);
            if (!name_in_line(row, name))
                continue;
            fact.side = std::move(name);
            fact.prefix = copied(sides.sides[side].nameprefix, sizeof sides.sides[side].nameprefix);
            matched = true;
            break;
        }
        if (!matched || fact.prefix.empty())
            return false;
        facts.push_back(std::move(fact));
    }
    return !facts.empty();
}

/// navigation.json single_player records bod, then playerdialogue, once a favorite
/// player is known. The application shows those two screens in that order.
bool recorded_screen_order(const std::string& report) {
    const auto book = report.find("OA screen bod");
    const auto dialogue = report.find("OA screen playerdialogue");
    const bool ordered =
        book != std::string::npos && dialogue != std::string::npos && book < dialogue;
    if (!ordered)
        std::fprintf(stderr, "bod did not precede playerdialogue\n");
    OA_CHECK(ordered);
    return ordered;
}

bool reopen_on(
    const std::filesystem::path& folder,
    const std::filesystem::path& home,
    std::string_view chapter,
    bool iron = false
) {
    auto launch = base_launch(folder, home);
    launch.campaign_walk = true;
    launch.campaign_open_only = true;
    launch.campaign_iron = iron;
    launch.frame_limit = 1;
    const auto opened = drive(launch);
    if (opened.status != 0)
        report_failure(opened);
    OA_CHECK(opened.status == 0);
    const auto shown = last_prefixed(opened.output, "Chapter ");
    if (shown != chapter)
        std::fprintf(stderr, "reopened on %s\n", shown.c_str());
    OA_CHECK(shown == chapter);
    return opened.status == 0 && shown == chapter;
}

bool prove_progress(const std::filesystem::path& folder, const std::vector<MissionFact>& facts) {
    if (facts.size() < 3)
        return false;
    const auto victory = std::string("Opened guis/Victory") + facts[0].prefix + ".gui";
    const auto home = oa::test::make_scratch_directory("kingdoms-campaign-progress");
    auto win = base_launch(folder, home);
    win.campaign_walk = true;
    win.campaign_chapters = 1;
    win.frame_limit = 1;
    const auto first = drive(win);
    if (first.status != 0)
        report_failure(first);
    OA_CHECK(first.status == 0);
    OA_CHECK(count_occurrences(first.output, victory) == 1);
    OA_CHECK(count_occurrences(first.output, "Finish clock 0") == 1);
    OA_CHECK(first.output.find("Campaign movie " + facts[0].movie) != std::string::npos);
    OA_CHECK(count_occurrences(first.output, "Campaign progress ") == 1);
    OA_CHECK(
        first.output.find("Campaign progress SavedGames/Walker/highwater.tak") != std::string::npos
    );
    OA_CHECK(first.output.find("Ready for play.") != std::string::npos);
    OA_CHECK(first.output.find("Orders " + facts[0].line) != std::string::npos);
    // Victory Proceed is 534,407 39x51, so the walk's centre is 553,432.
    OA_CHECK(first.output.find("Proceed at 553 432") != std::string::npos);
    OA_CHECK(count_occurrences(first.output, "\nProceed\n") == 1);
    OA_CHECK(followed(first.output, "\nProceed\n", "Chapter " + facts[1].name + "\n"));
    OA_CHECK(followed(first.output, "\nProceed\n", "OA screen bod"));
    OA_CHECK(first.output.find("Chapter takx26_dh") == std::string::npos);
    OA_CHECK(first.output.find(kNotice) == std::string::npos);
    const bool ordered = recorded_screen_order(first.output);
    oa::kingdoms::platform::Options walked;
    walked.restore(oa::platform::preferences::load(*win.preferences_file));
    OA_CHECK(walked.text("", "IronPlagueNoticeFolder").value_or("").empty());
    const bool won =
        ordered && first.status == 0 && reopen_on(folder, home, "Chapter " + facts[1].name);
    std::filesystem::remove_all(home);
    if (!won)
        return false;

    const auto lost_home = oa::test::make_scratch_directory("kingdoms-campaign-defeat");
    auto defeat = base_launch(folder, lost_home);
    defeat.campaign_walk = true;
    defeat.campaign_chapters = 1;
    defeat.campaign_defeat = true;
    defeat.frame_limit = 1;
    const auto lost = drive(defeat);
    if (lost.status != 0)
        report_failure(lost);
    OA_CHECK(lost.status == 0);
    OA_CHECK(lost.output.find("Opened guis/Defeat.gui") != std::string::npos);
    // Defeat Proceed is 534,407 36x51, so the walk's centre is 552,432.
    OA_CHECK(lost.output.find("Proceed at 552 432") != std::string::npos);
    OA_CHECK(lost.output.find("Opened guis/Victory") == std::string::npos);
    // The loss plays the chapter again, and the walk ends that load at tick 0 too.
    OA_CHECK(count_occurrences(lost.output, "Finish clock 0") == 2);
    OA_CHECK(count_occurrences(lost.output, "Ready for play.") == 2);
    OA_CHECK(lost.output.find("Campaign movie " + facts[0].movie) == std::string::npos);
    const auto side_movie = std::string("Campaign movie Movies\\") + facts[0].side + ".bik";
    OA_CHECK(lost.output.find(side_movie) != std::string::npos);
    OA_CHECK(lost.output.find("Replay mission") != std::string::npos);
    OA_CHECK(count_occurrences(lost.output, "\nProceed\n") == 1);
    OA_CHECK(followed(lost.output, "\nProceed\n", side_movie + ": finished"));
    OA_CHECK(followed(lost.output, "\nProceed\n", "Ready for play."));
    OA_CHECK(followed(lost.output, "\nProceed\n", "Campaign mission: missions/" + facts[0].name));
    OA_CHECK(!followed(lost.output, "\nProceed\n", "OA screen bod"));
    OA_CHECK(
        lost.output.find("Campaign progress SavedGames/Walker/highwater.tak") != std::string::npos
    );
    const bool stayed =
        lost.status == 0 && reopen_on(folder, lost_home, "Chapter " + facts[0].name);
    std::filesystem::remove_all(lost_home);
    if (!stayed)
        return false;

    const auto older_home = oa::test::make_scratch_directory("kingdoms-campaign-revisit");
    auto replay = base_launch(folder, older_home);
    replay.campaign_walk = true;
    replay.campaign_chapters = 2;
    replay.campaign_revisit = true;
    replay.frame_limit = 1;
    const auto revisited = drive(replay);
    if (revisited.status != 0)
        report_failure(revisited);
    OA_CHECK(revisited.status == 0);
    OA_CHECK(count_occurrences(revisited.output, "Ready for play.") == 3);
    OA_CHECK(count_occurrences(revisited.output, "Chapter " + facts[0].name + "\n") == 2);
    OA_CHECK(count_occurrences(revisited.output, "Finish clock 0") == 3);
    OA_CHECK(count_occurrences(revisited.output, "Campaign progress ") == 2);
    OA_CHECK(count_occurrences(revisited.output, "\nProceed\n") == 3);
    const bool marked =
        revisited.status == 0 && reopen_on(folder, older_home, "Chapter " + facts[2].name);
    std::filesystem::remove_all(older_home);
    return marked;
}

bool prove_iron_opening(const std::filesystem::path& folder, const std::vector<MissionFact>& facts);
bool prove_iron_defeat(const std::filesystem::path& folder, const std::vector<MissionFact>& facts);
bool prove_iron_ending(const std::filesystem::path& folder, const std::vector<MissionFact>& facts);

void walk_books(const std::filesystem::path& folder) {
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto campaigns = store.list_effective_in_mount_order("camps", ".tdf");
    const auto* book = find_path(campaigns, kBook);
    const auto* plague = find_path(campaigns, kPlague);
    OA_CHECK(book != nullptr && plague != nullptr);
    if (book == nullptr || plague == nullptr)
        return;
    const auto darien = oa::kingdoms::data::campaign::load_campaign(text_of(store.read(*book)));
    const auto iron = oa::kingdoms::data::campaign::load_campaign(text_of(store.read(*plague)));
    OA_CHECK(darien.ok && iron.ok && darien.table.count > 0 && iron.table.count > 0);
    if (!darien.ok || !iron.ok)
        return;
    const auto sides_file = store.read_if_present("gamedata/sidedata.tdf");
    OA_CHECK(sides_file.has_value());
    if (!sides_file)
        return;
    oa::kingdoms::data::defs_sides::SideTable sides;
    OA_CHECK(
        oa::kingdoms::data::defs_sides::load_text(
            reinterpret_cast<const char*>(sides_file->bytes.data()),
            static_cast<uint32_t>(sides_file->bytes.size()),
            &sides,
            nullptr
        )
    );
    std::vector<MissionFact> darien_facts;
    std::vector<MissionFact> iron_facts;
    OA_CHECK(mission_facts(store, sides, darien.table, darien_facts));
    OA_CHECK(mission_facts(store, sides, iron.table, iron_facts));
    OA_CHECK(darien_facts.size() == 48);
    OA_CHECK(iron_facts.size() == 25);
    if (darien_facts.size() != 48 || iron_facts.size() != 25)
        return;
    OA_CHECK(oa::kingdoms::app::Launch{}.campaign_chapters == 0);
    if (!prove_progress(folder, darien_facts))
        return;
    if (!prove_iron_opening(folder, iron_facts))
        return;
    if (!prove_iron_defeat(folder, iron_facts))
        return;
    prove_iron_ending(folder, iron_facts);
}

/// The Iron Plague's first chapter loads, ends at tick 0, and Proceed opens the next page.
bool prove_iron_opening(
    const std::filesystem::path& folder, const std::vector<MissionFact>& facts
) {
    if (facts.size() < 2)
        return false;
    const auto victory = std::string("Opened guis/Victory") + facts[0].prefix + ".gui";
    const auto home = oa::test::make_scratch_directory("kingdoms-campaign-iron");
    auto launch = base_launch(folder, home);
    launch.campaign_walk = true;
    launch.campaign_iron = true;
    launch.campaign_chapters = 1;
    launch.frame_limit = 1;
    const auto run = drive(launch);
    if (run.status != 0)
        report_failure(run);
    OA_CHECK(run.status == 0);
    OA_CHECK(count_occurrences(run.output, victory) == 1);
    OA_CHECK(count_occurrences(run.output, "Finish clock 0") == 1);
    OA_CHECK(run.output.find("Campaign movie " + facts[0].movie) != std::string::npos);
    OA_CHECK(count_occurrences(run.output, "Campaign progress ") == 1);
    OA_CHECK(run.output.find(kIronProgress) != std::string::npos);
    OA_CHECK(run.output.find("Ready for play.") != std::string::npos);
    OA_CHECK(count_occurrences(run.output, "\nProceed\n") == 1);
    OA_CHECK(followed(run.output, "\nProceed\n", "Chapter " + facts[1].name + "\n"));
    OA_CHECK(followed(run.output, "\nProceed\n", "OA screen bod"));
    const bool opened =
        run.status == 0 && reopen_on(folder, home, "Chapter " + facts[1].name, true);
    std::filesystem::remove_all(home);
    return opened;
}

/// A lost Iron Plague chapter plays that side's movie and starts the chapter again.
bool prove_iron_defeat(const std::filesystem::path& folder, const std::vector<MissionFact>& facts) {
    if (facts.empty())
        return false;
    const auto home = oa::test::make_scratch_directory("kingdoms-campaign-iron-defeat");
    auto launch = base_launch(folder, home);
    launch.campaign_walk = true;
    launch.campaign_iron = true;
    launch.campaign_defeat = true;
    launch.campaign_chapters = 1;
    launch.frame_limit = 1;
    const auto run = drive(launch);
    if (run.status != 0)
        report_failure(run);
    OA_CHECK(run.status == 0);
    OA_CHECK(run.output.find("Opened guis/Defeat.gui") != std::string::npos);
    OA_CHECK(run.output.find("Opened guis/Victory") == std::string::npos);
    const auto movie = std::string("Campaign movie Movies\\") + facts[0].side + ".bik";
    OA_CHECK(run.output.find(movie) != std::string::npos);
    OA_CHECK(run.output.find("Campaign movie Movies\\ARAMON.bik") == std::string::npos);
    OA_CHECK(run.output.find("Replay mission") != std::string::npos);
    OA_CHECK(count_occurrences(run.output, "\nProceed\n") == 1);
    OA_CHECK(count_occurrences(run.output, "Ready for play.") == 2);
    OA_CHECK(followed(run.output, "\nProceed\n", movie));
    OA_CHECK(followed(run.output, "\nProceed\n", "Ready for play."));
    OA_CHECK(followed(run.output, "\nProceed\n", "Campaign mission: missions/" + facts[0].name));
    OA_CHECK(!followed(run.output, "\nProceed\n", "OA screen bod"));
    const bool stayed = run.status == 0;
    std::filesystem::remove_all(home);
    return stayed;
}

/// The Iron Plague's last chapter writes no progress, plays the ending, and returns to the menu.
bool prove_iron_ending(const std::filesystem::path& folder, const std::vector<MissionFact>& facts) {
    if (facts.empty())
        return false;
    const auto& last = facts.back();
    const auto victory = std::string("Opened guis/Victory") + last.prefix + ".gui";
    const auto home = oa::test::make_scratch_directory("kingdoms-campaign-iron-last");
    auto launch = base_launch(folder, home);
    launch.campaign_walk = true;
    launch.campaign_iron = true;
    launch.campaign_final = true;
    launch.campaign_chapters = 1;
    launch.frame_limit = 1;
    const auto run = drive(launch);
    if (run.status != 0)
        report_failure(run);
    OA_CHECK(run.status == 0);
    OA_CHECK(run.output.find("Campaign progress ") == std::string::npos);
    OA_CHECK(count_occurrences(run.output, "\nProceed\n") == 1);
    OA_CHECK(followed(run.output, "\nProceed\n", "Campaign movie Movies\\Victory.bik: finished"));
    OA_CHECK(followed(run.output, "\nProceed\n", "Campaign movie Movies\\Credits.bik: finished"));
    OA_CHECK(
        followed(run.output, "\nProceed\n", "Campaign movie Movies\\PostTakCredits.bik: finished")
    );
    OA_CHECK(followed(run.output, "\nProceed\n", "OA screen mainmenu1"));
    OA_CHECK(!followed(run.output, "\nProceed\n", "OA screen bod"));
    OA_CHECK(run.output.find("Chapter " + last.name + "\n") != std::string::npos);
    OA_CHECK(run.output.find("Ready for play.") != std::string::npos);
    OA_CHECK(count_occurrences(run.output, "Finish clock 0") == 1);
    OA_CHECK(count_occurrences(run.output, victory) == 1);
    const bool fresh = run.status == 0 && reopen_on(folder, home, "Chapter " + facts[0].name, true);
    std::filesystem::remove_all(home);
    return fresh;
}

} // namespace

int main() {
    first_declared_side_wins();
    auto folder = oa::test::kingdoms_game_directory();
    if (folder.empty()) {
        if (!oa::test::kingdoms_game_data_required())
            return oa::test::check_exit_status();
        folder = oa::test::require_kingdoms_game_directory("the campaign walk");
    }
    notice_once(folder);
    walk_without_expansion(folder);
    walk_books(folder);
    return oa::test::check_exit_status();
}
