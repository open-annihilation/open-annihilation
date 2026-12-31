// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The prompts of an install, written once for every kind; kind_words.cpp
// holds what each kind says.

#include "kind_words.hpp"
#include "prompt_text.hpp"

#include "oa/app/package_install/prompts.hpp"
#include "oa/ui/game_files.hpp"

#include <chrono>
#include <string>
#include <string_view>

namespace oa::app::package_install {

namespace settings = oa::ui::engine_settings;

using detail::add_button;
using detail::cancel_caption;
using detail::fill;
using detail::install_caption;
using detail::ok_caption;
using detail::open_folder_caption;
using detail::play_now_caption;
using detail::reinstall_caption;
using detail::replace_caption;
using detail::set_keys;
using detail::shown_path;
using detail::text_of;
using detail::tr;
using detail::word;

namespace {

/// The most manifest diagnostics a refusal shows; the log has them all.
constexpr std::size_t shown_diagnostics = 3;

/// What every kind says for a refusal its own words do not name.
constexpr RefusalWords shared_refusals[] = {
    {Refusal::not_zip, word("It is not a zip archive.")},
    {Refusal::damaged,
     word("It is damaged: {name} does not unpack as recorded."),
     word("It is damaged.")},
    {Refusal::unsafe_name, word("It holds a file it cannot unpack safely: {name}.")},
    {Refusal::case_clash, word("It holds two names that differ only in case: {name}.")},
    {Refusal::link, word("It holds a link to another file: {name}.")},
    {Refusal::encrypted, word("It holds an encrypted file: {name}.")},
    {Refusal::method,
     word(
         "It holds a file packed in a way it cannot unpack: {name}. Pack it again with "
         "standard (deflate) compression."
     )},
    {.refusal = Refusal::path_too_long, .detail_first = true},
    {Refusal::reserved_id, word("Its id, {id}, cannot name a folder on Windows.")},
    {Refusal::not_placed,
     word(
         "Its files could not be put in place. Another program, such as a file sync or a "
         "virus scanner, may be using its files; try again in a moment."
     )},
    {Refusal::unknown_kind, word("It is not a kind of package this game installs.")},
    {.refusal = Refusal::engine_unmet,
     .text = word("It needs a different Open Annihilation."),
     .detail_first = true},
    {Refusal::icon_invalid,
     word("Its icon {name} is not a square PNG of at most 256 pixels and 256 KiB.")},
};

/// Finds what a kind says for a refusal: its own words, those of the kind it
/// follows, then the shared ones.
///
/// @param words the kind's words
/// @param refusal the refusal
/// @return the words; null when it has none
const RefusalWords* words_for(const KindWords* words, Refusal refusal) {
    for (; words != nullptr; words = words->rest)
        for (const RefusalWords& own : words->refusals)
            if (own.refusal == refusal)
                return &own;
    for (const RefusalWords& shared : shared_refusals)
        if (shared.refusal == refusal)
            return &shared;
    return nullptr;
}

/// Returns a refusal's sentence.
///
/// @param words the kind's words
/// @param problem the problem
/// @return the sentence
std::string refusal_sentence(const KindWords& words, const Problem& problem) {
    if (words.refusal != nullptr)
        if (std::string own = words.refusal(problem); !own.empty())
            return own;
    const std::string& name = problem.subject;
    if (problem.refusal == Refusal::reserved_id && name.starts_with("own-"))
        return fill("The id {id} is kept for your own changes.", {{"id", name}});
    if (problem.refusal == Refusal::script_missing)
        return problem.limit_bytes == 0
                   ? fill("Its script {name} is missing.", {{"name", name}})
                   : fill("Its script {name} is larger than 1 MiB.", {{"name", name}});
    const RefusalWords* said = words_for(&words, problem.refusal);
    if (said == nullptr)
        return tr("It cannot be read.");
    if (said->detail_first && (!problem.detail.empty() || said->text.empty()))
        return problem.detail;
    const std::string limit = oa::ui::game_files::size_text(problem.limit_bytes);
    return fill(
        name.empty() && !said->unnamed.empty() ? said->unnamed : said->text,
        {{"name", name},
         {"id", name},
         {"file", name},
         {"size", oa::ui::game_files::size_text(problem.size_bytes)},
         {"limit",
          problem.refusal == Refusal::too_many_folders ? std::to_string(max_package_folders)
                                                       : limit},
         {"packed", limit},
         {"free", limit}}
    );
}

/// Tells whether a question replaces a package from another registry.
///
/// @param plan the plan
/// @param incoming the package
/// @return true when both records are catalogues and their registries differ
bool other_registry(const InstallPlan& plan, const Incoming& incoming) {
    return incoming.origin.kind == OriginKind::catalogue && plan.installed.origin &&
           plan.installed.origin->kind == OriginKind::catalogue &&
           plan.installed.origin->registry != incoming.origin.registry;
}

/// Returns a package's name in English, or its id when the manifest names none.
///
/// @param incoming the package
/// @return the name
std::string english_of(const Incoming& incoming) {
    return incoming.english_name.empty() ? incoming.id : incoming.english_name;
}

/// Lists what this build cannot use, for a file the player opened.
///
/// @param[in,out] made the question
/// @param incoming the package
void add_cannot_use(PackagePrompt& made, const Incoming& incoming) {
    // The last line's count follows its newline, as plan_oakeys.cpp writes it.
    constexpr std::string_view more = "and {n} more\n";
    if (incoming.origin.kind == OriginKind::catalogue || incoming.cannot_use.empty())
        return;
    auto& text = made.prompt.paragraphs;
    text.push_back(text_of(tr("This version cannot use:")));
    for (const std::string& line : incoming.cannot_use)
        text.push_back(text_of(
            line.starts_with(more) ? fill("and {n} more", {{"n", line.substr(more.size())}}) : line
        ));
}

/// Adds OPEN FOLDER, PLAY NOW when the kind offers it, and OK.
///
/// @param[in,out] made the notice
/// @param words the kind's words
/// @param play_now the game can switch to the package
void add_done_buttons(PackagePrompt& made, const KindWords& words, bool play_now) {
    add_button(made, open_folder_caption, Answer::open_folder);
    if (play_now && words.offers_play_now)
        add_button(made, play_now_caption, Answer::play_now);
    add_button(made, ok_caption, Answer::ok, true);
    set_keys(made, Answer::ok, Answer::ok, Answer::ok);
}

/// Returns the word a prompt's button is named by to automation: what it
/// answers, its enumerator's name with '_' as '-'.
///
/// @param answer what the button answers
/// @return the word
std::string_view answer_word(Answer answer) noexcept {
    switch (answer) {
    case Answer::cancel:
        return "cancel";
    case Answer::ok:
        return "ok";
    case Answer::replace:
        return "replace";
    case Answer::alongside:
        return "alongside";
    case Answer::reinstall:
        return "reinstall";
    case Answer::open_folder:
        return "open-folder";
    case Answer::play_now:
        return "play-now";
    }
    return {};
}

/// The package bytes an unpacking step reads.
constexpr uint64_t kUnpackBudget = uint64_t{256} << 10;
/// The most time a frame spends unpacking.
constexpr std::chrono::milliseconds kUnpackFrameTime{15};

} // namespace

void PackagePrompt::name_buttons() {
    for (std::size_t place = 0; place < prompt.buttons.size() && place < answers.size(); ++place)
        prompt.buttons[place].id = std::string(answer_word(answers[place]));
}

std::optional<PlannedChange> answered_change(const InstallPlan& plan, Answer answer) {
    if (answer == Answer::alongside)
        return PlannedChange{plan.alongside, Change::install, {}};
    if (answer == Answer::replace || answer == Answer::reinstall)
        return PlannedChange{
            plan.target,
            answer == Answer::replace ? Change::replace : Change::reinstall,
            plan.installed
        };
    return std::nullopt;
}

oa::formats::zip::StreamStep unpack_frame(Unpacking& unpacking, bool watched, Problem& problem) {
    const auto started = std::chrono::steady_clock::now();
    auto step = oa::formats::zip::StreamStep::more;
    while (step == oa::formats::zip::StreamStep::more) {
        step = unpacking.step(kUnpackBudget, problem);
        if (watched && std::chrono::steady_clock::now() - started >= kUnpackFrameTime)
            break;
    }
    return step;
}

PackagePrompt
unpacking_prompt(const Package& package, const Incoming& incoming, const Unpacking& unpacking) {
    const bool checking = unpacking.checking();
    return installing_prompt(
        *package.kind,
        incoming,
        checking ? unpacking.checked_bytes() : unpacking.done_bytes(),
        checking ? unpacking.archive_bytes() : unpacking.total_bytes(),
        checking ? InstallingPhase::checking : InstallingPhase::unpacking,
        package.file_name
    );
}

namespace detail {

void add_choice(PackagePrompt& made, std::string_view caption, Answer answer, bool cancel_marked) {
    add_button(made, cancel_caption, Answer::cancel);
    add_button(made, caption, answer, true);
    set_keys(made, Answer::cancel, answer, cancel_marked ? Answer::cancel : answer);
}

void add_replaced(
    PackagePrompt& made,
    const KindWords& words,
    const InstallPlan& plan,
    std::string installed,
    bool played
) {
    auto& text = made.prompt.paragraphs;
    text.push_back(text_of(std::move(installed)));
    if (plan.backup && plan.backup->kind != FolderKind::package)
        text.push_back(text_of(tr(words.kept->removed_unread)));
    else if (plan.backup)
        text.push_back(text_of(fill(
            words.kept->removed,
            {{"backup",
              version_label(plan.backup->version, plan.backup->revision, !words.hides_revisions)}}
        )));
    if (played && !words.played_text.empty())
        text.push_back(text_of(tr(words.played_text)));
}

PackagePrompt notice(std::string_view title) {
    PackagePrompt made{};
    made.prompt.title = tr(title);
    add_button(made, ok_caption, Answer::ok, true);
    set_keys(made, Answer::ok, Answer::ok, Answer::ok);
    return made;
}

} // namespace detail

std::string version_label(std::string_view version, int64_t revision, bool with_revision) {
    if (!with_revision)
        return std::string(version);
    if (revision == 0)
        return fill("{version} of an unknown revision", {{"version", std::string(version)}});
    return fill(
        "{version} revision {n}",
        {{"version", std::string(version)}, {"n", std::to_string(revision)}}
    );
}

PackagePrompt installing_prompt(
    const PackageKind& kind,
    const Incoming& incoming,
    uint64_t done_bytes,
    uint64_t total_bytes,
    InstallingPhase phase,
    std::string_view file_name
) {
    PackagePrompt made{};
    if (kind.words == nullptr)
        return made;
    made.prompt.title = tr(kind.words->installing_title);
    auto& text = made.prompt.paragraphs;
    if (phase == InstallingPhase::checking)
        text.push_back(text_of(fill("Checking {file}...", {{"file", std::string(file_name)}})));
    else if (phase == InstallingPhase::placing)
        text.push_back(text_of(tr("Putting the files in place...")));
    else
        text.push_back(text_of(fill(
            "Unpacking {title} {version}...",
            {{"title", incoming.name}, {"version", incoming.version}}
        )));
    if (phase != InstallingPhase::placing)
        text.push_back(text_of(fill(
            "{done} of {total}",
            {{"done", oa::ui::game_files::size_text(done_bytes)},
             {"total", oa::ui::game_files::size_text(total_bytes)}}
        )));
    if (!kind.words->no_progress)
        made.prompt.progress =
            total_bytes == 0 || phase == InstallingPhase::placing
                ? settings::prompt_progress_whole
                : static_cast<int32_t>(
                      done_bytes * static_cast<uint64_t>(settings::prompt_progress_whole) /
                      total_bytes
                  );
    add_button(made, cancel_caption, Answer::cancel, kind.words->no_progress);
    set_keys(made, Answer::cancel, Answer::cancel, Answer::cancel);
    return made;
}

PackagePrompt question_prompt(
    const PackageKind& kind,
    const InstallPlan& plan,
    const Incoming& incoming,
    std::string_view file_name,
    const std::filesystem::path& root,
    bool played
) {
    PackagePrompt made{};
    if (kind.words == nullptr)
        return made;
    const KindWords& words = *kind.words;
    if (words.question != nullptr && words.question(plan, incoming, root, played, made))
        return made;
    auto& text = made.prompt.paragraphs;
    const InstalledPackage& installed = plan.installed;
    const std::string file(file_name);
    const std::string incoming_revision = std::to_string(incoming.revision);
    const auto another_version = [&] {
        return fill(
            "{title} {installed} is installed. Replace it with {incoming} from {file}?",
            {{"title", incoming.name},
             {"installed", installed.version},
             {"incoming", incoming.version},
             {"file", file}}
        );
    };
    switch (plan.kind) {
    case PlanKind::ask_install:
        made.prompt.title = tr(words.install_title);
        text.push_back(text_of(fill(
            incoming.missions != 0 ? word("Install the campaign {name} {version} ({n} missions)?")
                                   : words.install_question,
            {{"name", incoming.name},
             {"endonym", incoming.name},
             {"english", english_of(incoming)},
             {"version", incoming.version},
             {"n", std::to_string(incoming.missions != 0 ? incoming.missions : incoming.maps)}}
        )));
        add_cannot_use(made, incoming);
        detail::add_choice(made, install_caption, Answer::alongside, false);
        break;
    case PlanKind::ask_update: {
        made.prompt.title = tr(words.update_title);
        const bool known = installed.revision != 0;
        if (!words.updates_revisions)
            text.push_back(text_of(another_version()));
        else
            text.push_back(text_of(fill(
                known ? word(
                            "{title} {version}, revision {installed}, is installed. Replace it "
                            "with revision {incoming} from {file}?"
                        )
                      : word(
                            "{title} {version}, an unknown revision, is installed. Replace it "
                            "with revision {incoming} from {file}?"
                        ),
                {{"title", incoming.name},
                 {"version", incoming.version},
                 {"installed", std::to_string(installed.revision)},
                 {"incoming", incoming_revision},
                 {"file", file}}
            )));
        if (words.updates_revisions && plan.older)
            text.push_back(text_of(fill(
                "Revision {incoming} is older than the one installed.",
                {{"incoming", incoming_revision}}
            )));
        detail::add_replaced(
            made,
            words,
            plan,
            fill(
                known && !words.kept->installed_revision.empty() ? words.kept->installed_revision
                                                                 : words.kept->installed,
                {{"installed", std::to_string(installed.revision)}}
            ),
            played
        );
        add_cannot_use(made, incoming);
        detail::add_choice(made, replace_caption, Answer::replace, plan.backup.has_value());
        break;
    }
    case PlanKind::ask_reinstall:
        made.prompt.title = tr(words.reinstall_title);
        text.push_back(text_of(fill(
            words.reinstall_question,
            {{"title", incoming.name},
             {"version", incoming.version},
             {"revision", incoming_revision},
             {"file", file}}
        )));
        text.push_back(text_of(
            tr("Files added to its folder, or changed, since it was installed are replaced or "
               "removed.")
        ));
        if (plan.backup && plan.backup->kind != FolderKind::package)
            text.push_back(text_of(tr(words.kept->stays_unread)));
        else if (plan.backup)
            text.push_back(text_of(fill(
                "The version kept, {backup}, stays.",
                {{"backup",
                  version_label(
                      plan.backup->version, plan.backup->revision, !words.hides_revisions
                  )}}
            )));
        if (played && !words.played_text.empty())
            text.push_back(text_of(tr(words.played_text)));
        add_cannot_use(made, incoming);
        detail::add_choice(made, reinstall_caption, Answer::reinstall, true);
        break;
    case PlanKind::ask_version:
        made.prompt.title = tr(words.replace_title);
        if (words.replace_question != nullptr)
            text.push_back(text_of(words.replace_question(plan, incoming, file_name)));
        else if (other_registry(plan, incoming))
            text.push_back(text_of(fill(
                "Replace {name} from {old} with the one from {new}?",
                {{"name", incoming.name},
                 {"old", installed.origin->registry},
                 {"new", incoming.origin.registry}}
            )));
        else
            text.push_back(text_of(another_version()));
        detail::add_replaced(made, words, plan, tr(words.kept->installed), played);
        detail::add_choice(made, replace_caption, Answer::replace, plan.backup.has_value());
        break;
    case PlanKind::install:
    case PlanKind::ask_alongside:
    case PlanKind::refuse:
        break;
    }
    return made;
}

PackagePrompt installed_prompt(
    const PackageKind& kind,
    const Incoming& incoming,
    const std::filesystem::path& folder,
    bool play_now
) {
    PackagePrompt made{};
    if (kind.words == nullptr)
        return made;
    const KindWords& words = *kind.words;
    made.prompt.title = tr(words.installed_title);
    auto& text = made.prompt.paragraphs;
    text.push_back(text_of(fill(
        words.installed_text,
        {{"name", incoming.name},
         {"title", incoming.name},
         {"endonym", incoming.name},
         {"english", english_of(incoming)},
         {"version", incoming.version}}
    )));
    text.push_back(shown_path(folder));
    if (!words.how_to_play.empty())
        text.push_back(text_of(tr(play_now ? words.how_to_play_now : words.how_to_play)));
    add_done_buttons(made, words, play_now);
    return made;
}

PackagePrompt updated_prompt(
    const PackageKind& kind,
    Change change,
    const Incoming& now,
    const InstalledPackage& before,
    const std::filesystem::path& folder,
    const ChangeResult& result,
    bool play_now
) {
    if (change == Change::install || kind.words == nullptr || kind.words->updated_title.empty())
        return installed_prompt(kind, now, folder, play_now);
    const KindWords& words = *kind.words;
    PackagePrompt made{};
    made.prompt.title = tr(words.updated_title);
    auto& text = made.prompt.paragraphs;
    const bool same_version = now.version == before.version;
    const std::string old_label = version_label(before.version, before.revision, same_version);
    const bool back = change == Change::roll_back;
    std::string_view said = word("The files of {title} {version} were installed again.");
    if (change != Change::reinstall && result.backup_kept)
        said = back ? words.kept->rolled_back : words.kept->updated;
    else if (change != Change::reinstall)
        said = back ? word("{title} is back to {new}.") : word("{title} is now {new}.");
    text.push_back(text_of(fill(
        said,
        {{"title", now.name},
         {"version", now.version},
         {"new", version_label(now.version, now.revision, same_version)},
         {"old", old_label}}
    )));
    text.push_back(shown_path(folder));
    if (!result.left_over.empty()) {
        text.push_back(text_of(
            fill("{old} could not be kept as the earlier version; it is in:", {{"old", old_label}})
        ));
        text.push_back(shown_path(result.left_over));
    }
    add_done_buttons(made, words, play_now);
    return made;
}

std::string refusal_text(const PackageKind& kind, const Problem& problem) {
    return kind.words == nullptr ? std::string{} : refusal_sentence(*kind.words, problem);
}

PackagePrompt refused_prompt(
    const PackageKind& kind, std::string_view file_name, const Problem& problem, bool change_failed
) {
    if (kind.words == nullptr)
        return {};
    const KindWords& words = *kind.words;
    PackagePrompt made = detail::notice(words.refused_title);
    auto& text = made.prompt.paragraphs;
    text.push_back(
        text_of(fill("{file} cannot be installed.", {{"file", std::string(file_name)}}))
    );
    text.push_back(text_of(refusal_sentence(words, problem)));
    if (problem.refusal == Refusal::manifest_errors && !words.problems_heading.empty())
        text.push_back(text_of(tr(words.problems_heading)));
    const RefusalWords* said = words_for(&words, problem.refusal);
    if (!words.detail_is_whole || said == nullptr || !said->detail_first) {
        for (std::size_t index = 0; index < problem.lines.size() && index < shown_diagnostics;
             ++index)
            text.push_back(text_of(problem.lines[index]));
        if (problem.lines.size() > shown_diagnostics)
            text.push_back(text_of(fill(
                "And {n} more; the log has them all.",
                {{"n", std::to_string(problem.lines.size() - shown_diagnostics)}}
            )));
    }
    if (change_failed && problem.refusal != Refusal::changed && !words.quiet_failure)
        text.push_back(text_of(tr("Nothing was changed.")));
    return made;
}

PackagePrompt unknown_kind_prompt(std::string_view file_name) {
    PackagePrompt made = detail::notice(word("NOT INSTALLED"));
    made.prompt.paragraphs.push_back(text_of(fill(
        "{file} is not a package Open Annihilation installs.", {{"file", std::string(file_name)}}
    )));
    return made;
}

} // namespace oa::app::package_install
