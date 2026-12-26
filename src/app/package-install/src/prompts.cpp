// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The prompts of an install, taken from the kind's own words.

#include "prompt_text.hpp"

#include "oa/app/package_install/prompts.hpp"

#include <chrono>
#include <string>
#include <string_view>

namespace oa::app::package_install {

namespace {

/// Returns a prompt a kind's words build, or an empty one when it has none.
///
/// @param prompts the kind's words; null for none
/// @param call the kind's function
/// @return the prompt
template <typename Function, typename... Arguments>
PackagePrompt
from_kind(const KindPrompts* prompts, Function KindPrompts::* call, Arguments&&... arguments) {
    if (prompts == nullptr || prompts->*call == nullptr)
        return {};
    return (prompts->*call)(std::forward<Arguments>(arguments)...);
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

PackagePrompt installing_prompt(
    const PackageKind& kind,
    const Incoming& incoming,
    uint64_t done_bytes,
    uint64_t total_bytes,
    InstallingPhase phase,
    std::string_view file_name
) {
    return from_kind(
        kind.prompts, &KindPrompts::installing, incoming, done_bytes, total_bytes, phase, file_name
    );
}

PackagePrompt question_prompt(
    const PackageKind& kind,
    const InstallPlan& plan,
    const Incoming& incoming,
    std::string_view file_name,
    const std::filesystem::path& root,
    bool played
) {
    return from_kind(kind.prompts, &KindPrompts::question, plan, incoming, file_name, root, played);
}

PackagePrompt installed_prompt(
    const PackageKind& kind,
    const Incoming& incoming,
    const std::filesystem::path& folder,
    bool play_now
) {
    return from_kind(kind.prompts, &KindPrompts::installed, incoming, folder, play_now);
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
    if (change == Change::install)
        return installed_prompt(kind, now, folder, play_now);
    return from_kind(
        kind.prompts, &KindPrompts::updated, change, now, before, folder, result, play_now
    );
}

std::string refusal_text(const PackageKind& kind, const Problem& problem) {
    if (kind.prompts == nullptr || kind.prompts->refusal_text == nullptr)
        return {};
    return kind.prompts->refusal_text(problem);
}

PackagePrompt refused_prompt(
    const PackageKind& kind, std::string_view file_name, const Problem& problem, bool change_failed
) {
    return from_kind(kind.prompts, &KindPrompts::refused, file_name, problem, change_failed);
}

PackagePrompt unknown_kind_prompt(std::string_view file_name) {
    PackagePrompt made{};
    made.prompt.title = detail::tr("NOT INSTALLED");
    made.prompt.paragraphs.push_back(
        detail::text_of(
            detail::fill(
                "{file} is not a package Open Annihilation installs.",
                {{"file", std::string(file_name)}}
            )
        )
    );
    detail::add_button(made, detail::ok_caption, Answer::ok, true);
    detail::set_keys(made, Answer::ok, Answer::ok, Answer::ok);
    return made;
}

} // namespace oa::app::package_install
