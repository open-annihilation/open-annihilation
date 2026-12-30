// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The install of a package the player opened, in either game
// (package_session.hpp).

#include "oa/app/shell/package_session.hpp"

#include "oa/app/content/expansion.hpp"
#include "oa/app/mod_profile.hpp"
#include "oa/app/shell/platform_hooks.hpp"
#include "oa/platform/files.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <tuple>
#include <utility>

namespace oa::app {

namespace fs = std::filesystem;
namespace install = oa::app::package_install;
using oa::platform::path_from_utf8;
using oa::platform::path_to_utf8;

namespace {

/// How often the hand-off folder is looked in, in milliseconds.
constexpr uint64_t handoff_poll_ms = 1000;
/// What the download queue is told of a file that is no package.
constexpr std::string_view unknown_kind_text = "It is not a kind of package this game installs.";

/// Writes a refusal's text for a log line, with the problem's detail in
/// brackets only when the text does not already hold it.
///
/// @param text the refusal's text
/// @param detail the problem's detail; may be empty
/// @return the text, naming the detail once
std::string with_detail(std::string text, std::string_view detail) {
    if (!detail.empty() && text.find(detail) == std::string::npos)
        text += " (" + std::string(detail) + ")";
    return text;
}

} // namespace

void log_package_install(std::string_view line) {
    std::cerr << "open-annihilation: package install: " << line << '\n';
}

std::string PackageHost::install_date() const {
    return install::utc_date_text(std::chrono::system_clock::now());
}

PlanDecision PackageHost::decide(
    const install::PackageKind& /*kind*/,
    const install::InstallPlan& /*plan*/,
    const install::Incoming& /*incoming*/
) const {
    return {};
}

void PackageHost::held(const std::string& /*target*/) {
}

void PackageHost::reported(install::OutcomeResult /*result*/, const std::string& /*reason*/) {
}

PackageSession::PackageSession(PackageHost& host) : host_(host) {
    discarder.add(install::take_discards());
}

PackageSession::~PackageSession() {
    if (changer.busy()) {
        changer.stop();
        if (result_->changed) {
            unpacking.reset();
            install::finish_package_file();
            install::report_package_outcome(
                {.file = source_.file, .result = install::OutcomeResult::installed, .reason = {}}
            );
        } else {
            install::return_package_file(source_);
        }
    }
    if (unpacking && stage == Stage::unpacking)
        unpacking->cancel();
    release_copy();
}

void PackageSession::show(install::PackagePrompt made) {
    made.name_buttons();
    answers = std::move(made.answers);
    host_.show_prompt(std::move(made.prompt));
}

void PackageSession::update(install::PackagePrompt made) {
    made.name_buttons();
    answers = std::move(made.answers);
    host_.update_prompt(std::move(made.prompt));
}

bool PackageSession::finish_untold() {
    if (!quiet_ && !host_.told_elsewhere())
        return false;
    answers.clear();
    host_.hide_prompt();
    quiet_ = false;
    stage = Stage::idle;
    return true;
}

void PackageSession::tell(install::PackagePrompt made) {
    if (finish_untold())
        return;
    stage = Stage::telling;
    show(std::move(made));
}

void PackageSession::report(
    install::OutcomeResult result, std::string reason, const std::vector<std::string>& lines
) {
    if (!reason.empty() && reason.back() == ':' && !lines.empty())
        reason += ' ' + lines.front();
    host_.reported(result, reason);
    install::report_package_outcome(
        {.file = source_.file, .result = result, .reason = std::move(reason)}
    );
}

void PackageSession::refuse(const install::Problem& problem, bool change_failed) {
    for (const auto& line : problem.lines)
        log_package_install(name_ + ": " + line);
    const std::string text = install::refusal_text(*kind_, problem);
    log_package_install(
        change_failed ? name_ + ": not put in place: " + problem.detail
                      : name_ + ": " + with_detail(text, problem.detail)
    );
    report(
        change_failed ? install::OutcomeResult::failed : install::OutcomeResult::refused,
        text,
        problem.lines
    );
    tell(install::refused_prompt(*kind_, name_, problem, change_failed));
    finish();
}

void PackageSession::refuse_unknown(const std::string& name) {
    log_package_install(name + ": it is not a kind of package this game installs");
    report(install::OutcomeResult::refused, std::string(unknown_kind_text));
    tell(install::unknown_kind_prompt(name));
    finish();
}

void PackageSession::release_copy() {
    if (!readable_.empty())
        release_brought_file(source_.file, readable_);
    readable_.clear();
}

void PackageSession::finish() {
    release_copy();
    package_.reset();
    kind_ = nullptr;
    install::finish_package_file();
    host_.finished();
}

bool PackageSession::begin(const install::OpenedPackage& opened, bool quietly) {
    source_ = opened;
    origin_ = opened.origin;
    quiet_ = quietly;
    folder_.clear();
    kind_ = install::kind_for_file(source_.file);
    name_ = path_to_utf8(source_.file.filename());
    log_package_install("opening " + path_to_utf8(source_.file));
    if (kind_ == nullptr || kind_->plan == nullptr) {
        refuse_unknown(name_);
        return true;
    }
    // The platform may bring a file the system opened into the game's own
    // storage first. A catalogue package was not opened that way.
    readable_ = source_.file;
    if (origin_.kind != install::OriginKind::catalogue) {
        const BroughtFile brought = bring_opened_file(source_.file);
        if (!brought.brought) {
            install::Problem problem{};
            problem.refusal = install::Refusal::unreadable;
            problem.detail = brought.why;
            refuse(problem);
            return true;
        }
        readable_ = brought.readable;
    }
    auto read = install::open_package(readable_, host_.options_for(*kind_));
    if (!read.package) {
        if (read.problem.refusal == install::Refusal::unknown_kind)
            refuse_unknown(name_);
        else
            refuse(read.problem);
        return true;
    }
    package_ = std::move(read.package);
    // The texts name the file the player opened, not the platform's copy.
    package_->file_name = name_;
    for (const auto& warning : package_->warnings)
        log_package_install(name_ + ": " + warning);
    if (package_->backup_left_out)
        log_package_install(name_ + ": its own .backup folder is left out");
    if (package_->origin_left_out)
        log_package_install(name_ + ": its own .oa-origin.yaml is left out");
    incoming_ = package_->incoming;
    incoming_.origin = origin_;
    root_ = host_.packages_folder() / std::string(kind_->root_folder);
    if (kind_->name == "expansion") {
        install_expansion();
        return true;
    }
    plan_ = kind_->plan(incoming_, install::folder_hooks(*kind_, root_));
    if (plan_.kind == install::PlanKind::install) {
        start(install::change_from_plan(plan_));
        return true;
    }
    if (plan_.kind == install::PlanKind::refuse) {
        install::Problem problem{};
        problem.refusal = plan_.refusal;
        problem.subject = incoming_.id;
        refuse(problem);
        return true;
    }
    if (quiet_) {
        install::return_package_file(source_);
        release_copy();
        package_.reset();
        kind_ = nullptr;
        std::ignore = finish_untold();
        return false;
    }
    PlanDecision decision = host_.decide(*kind_, plan_, incoming_);
    if (!decision.refusal.empty()) {
        log_package_install(name_ + ": " + decision.refusal);
        report(install::OutcomeResult::refused, std::move(decision.refusal));
        if (decision.prompt)
            tell(std::move(*decision.prompt));
        finish();
        return true;
    }
    if (decision.change) {
        start(std::move(*decision.change));
        return true;
    }
    stage = Stage::asking;
    // A change that is held says nothing of a reload.
    const bool reloads = !host_.holds_changes() && !plan_.target.empty() &&
                         host_.plays(*kind_, root_ / path_from_utf8(plan_.target));
    show(
        decision.prompt ? std::move(*decision.prompt)
                        : install::question_prompt(*kind_, plan_, incoming_, name_, root_, reloads)
    );
    return true;
}

void PackageSession::install_expansion() {
    stage = Stage::unpacking;
    result_ = std::make_shared<install::ChangeResult>();
    const auto problem = std::make_shared<install::Problem>();
    const auto installed = std::make_shared<fs::path>();
    std::ignore = changer.start(
        [file = readable_,
         user = host_.packages_folder(),
         game = std::string(host_.game_id()),
         origin = origin_,
         id = incoming_.id,
         result = result_,
         installed,
         problem](const install::ChangeOptions& timing) {
            result->changed = content::install_game_expansion(
                file, user, game, origin, id, installed.get(), *problem, timing
            );
        },
        [this, installed, problem] {
            if (!std::exchange(result_, nullptr)->changed) {
                refuse(*problem);
                return;
            }
            folder_ = std::move(*installed);
            log_package_install(name_ + ": installed in " + path_to_utf8(folder_));
            report(install::OutcomeResult::installed);
            host_.changed(*kind_, folder_);
            tell_installed(install::installed_prompt(*kind_, incoming_, folder_, false));
            finish();
        }
    );
}

void PackageSession::start(install::PlannedChange change) {
    change_ = std::move(change);
    folder_ = root_ / path_from_utf8(change_.folder);
    played_ = host_.plays(*kind_, folder_);
    placing_ = false;
    origin_.installed = host_.install_date();
    unpacking = std::make_unique<install::Unpacking>();
    install::Problem problem{};
    if (!unpacking->start(*package_, root_, change_.folder, change_.expected, origin_, problem)) {
        discarder.add(unpacking->discards());
        unpacking.reset();
        refuse(problem);
        return;
    }
    log_package_install(name_ + ": unpacking into " + path_to_utf8(unpacking->staging()));
    stage = Stage::unpacking;
    if (quiet_ || host_.told_elsewhere()) {
        answers.clear();
        host_.hide_prompt();
        return;
    }
    show(
        install::installing_prompt(
            *kind_,
            incoming_,
            0,
            unpacking->archive_bytes(),
            install::InstallingPhase::checking,
            name_
        )
    );
}

void PackageSession::drop_unpacking() {
    unpacking->cancel();
    discarder.add(unpacking->discards());
    unpacking.reset();
}

bool PackageSession::advance(bool watched) {
    if (changer.busy()) {
        std::ignore = changer.pump();
        return true;
    }
    if (stage != Stage::unpacking || !unpacking || kind_ == nullptr)
        return false;
    if (placing_) {
        put_in_place();
        return true;
    }
    install::Problem problem{};
    const auto step = install::unpack_frame(*unpacking, watched, problem);
    if (step == oa::formats::zip::StreamStep::failed) {
        discarder.add(unpacking->discards());
        unpacking.reset();
        refuse(problem);
    } else if (step == oa::formats::zip::StreamStep::done) {
        check_unpacked();
    } else if (quiet_ || host_.told_elsewhere()) {
        answers.clear();
        host_.hide_prompt();
    } else {
        update(install::unpacking_prompt(*package_, incoming_, *unpacking));
    }
    return true;
}

void PackageSession::check_unpacked() {
    const install::PackageOptions options = host_.options_for(*kind_);
    install::Problem problem{};
    bool accepted =
        install::accept_staged(*kind_, unpacking->staging(), *package_, options, problem);
    if (kind_->check_staged == nullptr && played_) {
        // The next run must be able to play it, as PLAY NOW checks a folder.
        ModChoice choice{};
        choice.accept_unimplemented_hacks = options.accept_unimplemented_hacks;
        choice.preferences = options.preferences;
        choice.game = options.game;
        const auto check =
            check_picked_mod_folder(unpacking->staging(), options.game_folder, choice);
        accepted = check.refusal.empty();
        if (!accepted) {
            problem.refusal = install::Refusal::manifest_errors;
            problem.lines = check.errors;
        }
    }
    if (!accepted) {
        drop_unpacking();
        refuse(problem);
        return;
    }
    if (played_) {
        leave_for_restart();
        return;
    }
    placing_ = true;
    if (quiet_ || host_.told_elsewhere()) {
        answers.clear();
        host_.hide_prompt();
        return;
    }
    update(
        install::installing_prompt(
            *kind_,
            incoming_,
            unpacking->total_bytes(),
            unpacking->total_bytes(),
            install::InstallingPhase::placing,
            name_
        )
    );
}

void PackageSession::leave_for_restart() {
    install::PendingChange pending{};
    pending.kind = kind_;
    pending.root = root_;
    pending.target = change_.folder;
    pending.change = change_.change;
    pending.incoming = incoming_;
    pending.replaced = change_.expected;
    pending.file_name = name_;
    pending.origin = origin_;
    pending.file = source_.file;
    pending.hold = unpacking->take_hold();
    install::set_pending_change(std::move(pending));
    log_package_install(name_ + ": put in place as the run ends");
    unpacking.reset();
    if (host_.holds_changes()) {
        // The download queue counts it installed, so that it is not fetched
        // again at the next start.
        log_package_install(name_ + ": held until the player leaves the mod");
        answers.clear();
        host_.hide_prompt();
        stage = Stage::idle;
        report(install::OutcomeResult::installed);
        host_.held(change_.folder);
        finish();
        return;
    }
    if (!host_.restart()) {
        std::ignore = install::discard_pending_change();
        discarder.add(install::take_discards());
        install::Problem problem{};
        problem.refusal = install::Refusal::busy;
        problem.detail = "the run cannot be started again";
        refuse(problem, true);
        return;
    }
    answers.clear();
    host_.hide_prompt();
    stage = Stage::idle;
    finish();
}

void PackageSession::put_in_place() {
    result_ = std::make_shared<install::ChangeResult>();
    std::ignore = changer.start(
        [result = result_, kind = kind_, root = root_, change = change_](
            const install::ChangeOptions& timing
        ) {
            install::ChangeOptions options = timing;
            options.expected = change.expected;
            *result = install::commit_change(*kind, root, change.folder, change.change, options);
        },
        [this] {
            const auto result = std::exchange(result_, nullptr);
            tell_placed(*result);
        }
    );
}

void PackageSession::tell_placed(const install::ChangeResult& result) {
    placing_ = false;
    discarder.add(result.discards);
    discarder.add(unpacking->discards());
    unpacking.reset();
    if (!result.changed) {
        install::Problem problem{};
        problem.refusal = result.refusal;
        problem.detail = result.detail;
        refuse(problem, true);
        return;
    }
    log_package_install(name_ + ": installed in " + path_to_utf8(folder_));
    report(install::OutcomeResult::installed);
    host_.changed(*kind_, folder_);
    tell_installed(
        install::updated_prompt(
            *kind_,
            change_.change,
            incoming_,
            change_.expected,
            folder_,
            result,
            host_.offers_play(*kind_)
        )
    );
    finish();
}

void PackageSession::tell_installed(install::PackagePrompt made) {
    if (origin_.kind != install::OriginKind::catalogue) {
        tell(std::move(made));
        return;
    }
    if (finish_untold())
        return;
    answers.clear();
    host_.hide_prompt();
    stage = Stage::idle;
}

void PackageSession::cancel(std::string_view what) {
    log_package_install(name_ + ": " + std::string(what));
    report(install::OutcomeResult::set_aside);
    host_.sound_close();
    answers.clear();
    host_.hide_prompt();
    stage = Stage::idle;
    finish();
}

void PackageSession::answer(int32_t button) {
    if (button < 0 || static_cast<std::size_t>(button) >= answers.size())
        return;
    const install::Answer answer = answers[static_cast<std::size_t>(button)];
    switch (stage) {
    case Stage::idle:
        return;
    case Stage::asking:
        if (auto chosen = install::answered_change(plan_, answer))
            start(std::move(*chosen));
        else
            cancel("cancelled");
        return;
    case Stage::unpacking:
        if (answer != install::Answer::cancel || placing_ || !unpacking)
            return;
        drop_unpacking();
        cancel("unpacking cancelled");
        return;
    case Stage::telling:
        break;
    }
    if (answer == install::Answer::open_folder) {
        const FolderOpening opening = host_.show_folder(folder_);
        host_.fail_prompt(opening.opened ? std::string() : opening.reason);
        return;
    }
    if (answer == install::Answer::play_now) {
        if (std::string refusal = host_.play(folder_); !refusal.empty()) {
            host_.fail_prompt(std::move(refusal));
            return;
        }
    } else {
        host_.sound_close();
    }
    answers.clear();
    host_.hide_prompt();
    stage = Stage::idle;
}

void PackageSession::set_aside() {
    answers.clear();
    if (stage == Stage::unpacking)
        return;
    if (stage == Stage::asking) {
        install::return_package_file(source_);
        release_copy();
        package_.reset();
        kind_ = nullptr;
        host_.finished();
    }
    stage = Stage::idle;
}

bool PackageSession::tell_waited_change() {
    const auto outcome = install::take_change_outcome();
    if (!outcome)
        return false;
    const install::PendingChange& change = outcome->change;
    const std::string told = change.file_name.empty() ? change.target : change.file_name;
    folder_ = change.root / path_from_utf8(change.target);
    quiet_ = false;
    if (change.kind == nullptr) {
        log_package_install(told + ": a change waited with no kind");
        tell(install::unknown_kind_prompt(told));
    } else if (!outcome->result.changed) {
        install::Problem problem{};
        problem.refusal = outcome->result.refusal;
        problem.detail = outcome->result.detail;
        tell(install::refused_prompt(*change.kind, told, problem, true));
    } else if (change.origin.kind != install::OriginKind::catalogue) {
        // The Library's row shows a catalogue install that waited. A roll
        // back carries no catalogue origin, so it is still told.
        tell(
            install::updated_prompt(
                *change.kind,
                change.change,
                change.incoming,
                change.replaced,
                folder_,
                outcome->result,
                false
            )
        );
    }
    return true;
}

void PackageSession::take_handed_files(SDL_Window* window) {
    if (!install::collect_handed_files() || window == nullptr)
        return;
    if ((SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0)
        std::ignore = SDL_RestoreWindow(window);
    std::ignore = SDL_RaiseWindow(window);
}

void PackageSession::poll_handed_files(SDL_Window* window) {
    const uint64_t now = SDL_GetTicks();
    if (now < next_handoff_ms_)
        return;
    next_handoff_ms_ = now + handoff_poll_ms;
    take_handed_files(window);
}

} // namespace oa::app
