// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/game_files/kingdoms_screen.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <algorithm>
#include <utility>

namespace oa::app::game_files {
namespace view = oa::ui::game_files;

/// Returns the bytes free on the volume of a folder, or of its nearest existing parent.
///
/// @param hooks the platform's hooks
/// @param folder the folder
/// @return the bytes free; nothing when they cannot be read
[[nodiscard]] std::optional<uint64_t> free_space_at(const GameFilesHooks& hooks, fs::path folder) {
    std::error_code error;
    while (!folder.empty() && !fs::exists(folder, error)) {
        fs::path parent = folder.parent_path();
        if (parent == folder)
            break;
        folder = std::move(parent);
    }
    if (folder.empty())
        return std::nullopt;
    if (hooks.free_space != nullptr) {
        uint64_t bytes = 0;
        if (hooks.free_space(hooks.context, path_to_utf8(folder).c_str(), &bytes))
            return bytes;
        return std::nullopt;
    }
    const auto info = fs::space(folder, error);
    if (error)
        return std::nullopt;
    return static_cast<uint64_t>(info.available);
}

struct KingdomsScreen::PackageCheck {
    enum class State { running, abandoned, finished };
    fs::path path;
    oa::platform::HashedFile module;
    KingdomsReleaseMarks marks;
    decltype(open_kingdoms_mac_source)& open;
    oa::base::threads::Thread thread{};
    std::atomic<State> state{State::running};
    std::unique_ptr<ContentSource> source{};
    KingdomsReport report{};
    std::string error{};
};

KingdomsScreen::KingdomsScreen(
    Model& screen,
    LocatedInstall* selection,
    const fs::path& destination,
    const GameFilesHooks& hooks,
    const DemoRelease& demo,
    const oa::platform::HashedFile& module,
    const KingdomsReleaseMarks& marks
)
    : model(screen), selection_(selection), destination_(destination), hooks_(hooks), demo_(demo),
      module_(module), marks_(marks) {
}

KingdomsScreen::~KingdomsScreen() {
    release();
    reap_checks(true);
}

void KingdomsScreen::step(Step next) {
    model.step = next;
    model.scroll_points = 0;
    model.sheet = view::Sheet::none;
}

void KingdomsScreen::problem(Problem reason, std::string message) {
    // Showing a problem means the worker is finished. Otherwise the window stays busy and
    // will not take the next choice.
    worker_ = Worker::idle;
    model.problem = reason;
    model.detail = std::move(message);
    step(Step::problem);
}

bool KingdomsScreen::open(Search search) {
    if (!selection_)
        return false;
    opened_ = true;
    view::hand_other_game_files(model, oa::platform::kingdoms());
    model.offers_pick_folder = true;
    if (system_picker())
        model.offers_pick_files = true;
    update_space();
    if (!model.offers_copy_yourself)
        offer_installs(search);
    return true;
}

bool KingdomsScreen::system_picker() const {
    return opened_ && !hooks_.show_picker;
}

bool KingdomsScreen::busy() const {
    return opened_ && worker_ != Worker::idle;
}

bool KingdomsScreen::needs_poll() const {
    return busy() || !checks_.empty();
}

std::size_t KingdomsScreen::held() const {
    return checks_.size() + (!source_.empty() && worker_ != Worker::checking ? 1 : 0);
}

void KingdomsScreen::end_access(const fs::path& path) {
    const auto holds = [&](const PackageCheck& check) { return check.path == path; };
    if (hooks_.release_source && path != source_ && std::ranges::none_of(checks_, holds))
        hooks_.release_source(hooks_.context, path_to_utf8(path).c_str());
}

void KingdomsScreen::reap_checks(bool wait) {
    for (auto check = checks_.begin(); check != checks_.end();) {
        const bool current = worker_ == Worker::checking && &*check == &checks_.back();
        if (current || (!wait && check->state.load() != PackageCheck::State::finished)) {
            ++check;
            continue;
        }
        oa::base::threads::join_thread(check->thread);
        const auto path = check->path;
        check = checks_.erase(check); // Closes the image before its access ends.
        end_access(path);
    }
}

void KingdomsScreen::release() {
    if (worker_ == Worker::checking) {
        using State = PackageCheck::State;
        auto running = State::running;
        checks_.back().state.compare_exchange_strong(running, State::abandoned);
        source_.clear(); // The check keeps the pick until its last read.
    }
    oa::base::threads::join_thread(thread_);
    finished_.store(false);
    worker_ = Worker::idle;
    reap_checks(false);
    mac_source_.reset();
    const auto path = std::exchange(source_, {});
    if (!path.empty())
        end_access(path);
}

bool KingdomsScreen::poll() {
    reap_checks(false);
    if (worker_ == Worker::checking) {
        auto& check = checks_.back();
        if (check.state.load() != PackageCheck::State::finished)
            return false;
        oa::base::threads::join_thread(check.thread);
        mac_source_ = std::move(check.source);
        auto report = std::move(check.report);
        auto detail = std::move(check.error);
        checks_.pop_back();
        worker_ = Worker::idle;
        if (!mac_source_) {
            release();
            problem(Problem::cannot_play, std::move(detail));
            return true;
        }
        recognised_ = report.build;
        if (selection_ != nullptr)
            selection_->where = std::string(kingdoms_build_name(recognised_));
        static_cast<void>(offer_copy(source_, report));
        return true;
    }
    if (!finished_.exchange(false))
        return false;
    release();
    if (!error_.empty())
        problem(Problem::staging_unwritable, error_);
    else if (!model.demo)
        ready();
    else if (setup_.outcome == DemoOutcome::disk_full)
        problem(Problem::short_space, setup_.problem);
    else if (setup_.outcome == DemoOutcome::unpack_failed)
        problem(Problem::staging_unwritable, setup_.problem);
    else if (setup_.outcome != DemoOutcome::ready)
        problem(Problem::not_demo_installer, {});
    else {
        model.uses_bytes = demo_.archive_size;
        model.ready_summary = oa::platform::kingdoms().demo_name;
        *selection_ = {setup_.folder, "kingdoms", {}};
        step(Step::ready_to_play);
    }
    return true;
}

void KingdomsScreen::update_space() {
    // The Crusades need the extra maps. Leave them a separate choice for offline play.
    if (model.parts.size() == kingdoms_part_count) {
        const auto& online = model.parts.at(static_cast<std::size_t>(KingdomsPart::online));
        auto& maps = model.parts.at(static_cast<std::size_t>(KingdomsPart::maps));
        if (maps.mark == view::Mark::found) {
            maps.has_switch = !online.on;
            if (online.on)
                maps.on = true;
        }
    }
    model.copy_bytes = 0;
    for (std::size_t index = 0; index < model.parts.size(); ++index) {
        const auto& row = model.parts.at(index);
        switches_.copy[index] = row.on;
        if (row.on)
            model.copy_bytes += row.bytes;
    }
    model.need_bytes = model.copy_bytes;
    const auto free = free_space_at(hooks_, destination_);
    model.free_known = free.has_value();
    model.free_bytes = free.value_or(0);
    model.space_short = free && *free < model.need_bytes;
}

void KingdomsScreen::offer_installs(Search search) {
    installs_ = search();
    for (const auto& install : installs_) {
        const bool kingdoms = install.game_id == "kingdoms";
        const bool playable = kingdoms
                                  ? game_files::kingdoms_presence(install.folder).runtime_accepts
                                  : usable(inspect_game_install(install.folder));
        model.found_install = installs_.size() == 1 && playable;
        model.nested.push_back(
            std::string(kingdoms ? "TA: Kingdoms" : "Total Annihilation") + " · " + install.where +
            (playable ? " · Playable · " : " · Incomplete · ") + path_to_utf8(install.folder)
        );
    }
    if (!installs_.empty()) {
        model.choosing_install = true;
        step(view::Step::nested_offer);
    }
}

view::Outcome
KingdomsScreen::pick_on_desktop(PickKind kind, SDL_Window* window, FolderDialog& dialog) {
    fs::path chosen;
    std::string error;
    const bool installer = kind == PickKind::demo_installer;
    const auto result = dialog(
        {},
        installer ? "Choose a Kingdoms disk image, application or demo installer"
                  : oa::data::languages::interface_text("Choose the Kingdoms folder"),
        &chosen,
        &error,
        window,
        installer
    );
    return picked(result, chosen, error, kind);
}

view::Outcome KingdomsScreen::picked(
    FolderPick result,
    const fs::path& folder,
    const std::string& error,
    PickKind kind,
    decltype(open_kingdoms_mac_source)& open_package
) {
    if (result == FolderPick::cancelled)
        return {};
    release();
    recognised_ = KingdomsBuild::none;
    if (selection_ != nullptr)
        selection_->where.clear();
    picked_kind_ = kind;
    if (result == FolderPick::unavailable) {
        problem(view::Problem::picker_failed, error);
        return {};
    }
    const auto extension = path_to_utf8(folder.extension());
    const bool mac =
        same_game_file_name(extension, ".dmg") || same_game_file_name(extension, ".app");
    model.demo = false;
    model.package = mac;
    if (!mac && kind == PickKind::demo_installer && kingdoms_demo_candidate(folder, demo_)) {
        model.demo = true;
        source_ = folder;
        model.location = path_to_utf8(folder.filename());
        model.parts = {{.kind = view::PartKind::demo, .bytes = demo_.archive_size, .count = 1}};
        model.source_checked = false;
        update_space();
        step(Step::ready_to_copy);
        return {};
    }
    if (mac) {
        // The container is about 1 GB. Hash and open it on the worker; poll publishes the result.
        source_ = folder;
        model.location = path_to_utf8(folder.filename());
        model.source_checked = false;
        model.parts.clear();
        step(Step::looking);
        start_package_check(open_package);
        return {};
    }
    KingdomsReport report;
    std::string detail;
    auto windows = open_kingdoms_windows_source(folder, module_, report, detail);
    if (windows) {
        source_ = folder;
        mac_source_ = std::move(windows);
        model.package = true;
    } else if (kind == PickKind::demo_installer) {
        problem(Problem::not_demo_installer, {});
        return {};
    } else {
        report = kingdoms_presence(folder);
        if (model.offers_copy_yourself) {
            source_ = folder;
        } else if (report.runtime_accepts || usable(inspect_game_install(folder))) {
            *selection_ = {folder, report.runtime_accepts ? "kingdoms" : "totala", {}};
            return {view::Command::play};
        }
    }
    return offer_copy(folder, report);
}

view::Outcome KingdomsScreen::offer_copy(const fs::path& folder, const KingdomsReport& report) {
    if (!report.runtime_accepts) {
        release();
        problem(view::Problem::cannot_play, "Choose a Kingdoms folder with a readable data.hpi.");
        return {};
    }
    std::error_code failure;
    if (fs::equivalent(folder, destination_, failure)) {
        release();
        ready();
        return {};
    }
    model.location = path_to_utf8(folder.filename());
    model.parts.clear();
    std::array<bool, view::kingdoms_part_count> present{};
    for (std::size_t i = 0; i < present.size(); ++i)
        present[i] = report.parts.at(i).present;
    const auto choices = view::kingdoms_part_choices(present);
    for (std::size_t i = 0; i < choices.size(); ++i) {
        view::PartRow row;
        row.kind = choices.at(i).kind;
        if (!choices.at(i).optional)
            row.files = "data.hpi";
        row.bytes = report.parts.at(i).bytes;
        row.count = report.parts.at(i).files;
        row.mark = present[i] ? view::Mark::found : view::Mark::missing;
        row.has_switch = choices.at(i).optional && present[i];
        row.on = present[i] && choices.at(i).on;
        model.parts.push_back(std::move(row));
    }
    model.source_checked = true;
    update_space();
    step(view::Step::ready_to_copy);
    return {};
}

void KingdomsScreen::start_package_check(decltype(open_kingdoms_mac_source)& open_package) {
    auto& check = checks_.emplace_back(source_, module_, marks_, open_package);
    const auto work = [](void* context) {
        auto& job = *static_cast<PackageCheck*>(context);
        using State = PackageCheck::State;
        try {
            job.source = job.open(job.path, job.module, job.report, job.error, job.marks);
        } catch (const std::exception& error) {
            job.error = error.what();
        }
        // Whoever loses the race to publish or abandon closes the image. A cancelled
        // read drops it even if the window has not polled again yet.
        auto running = State::running;
        if (!job.state.compare_exchange_strong(running, State::finished)) {
            job.source.reset();
            job.state.store(State::finished);
        }
    };
    if (!oa::base::threads::start_thread(check.thread, work, &check)) {
        checks_.pop_back();
        release();
        problem(view::Problem::cannot_play, "The package could not be checked.");
        return;
    }
    worker_ = Worker::checking;
}

void KingdomsScreen::copy() {
    error_.clear();
    model.progress.total_bytes = model.copy_bytes;
    step(view::Step::copying);
    const auto work = [](void* context) {
        auto& state = *static_cast<KingdomsScreen*>(context);
        const auto& destination = state.destination_;
        // Publish only a checked copy. Never overlay an existing game or follow
        // an existing staging folder into the player's files.
        const auto staging = destination.parent_path() / "Kingdoms.incoming";
        try {
            if (state.model.demo) {
                state.setup_ = set_up_demo(state.source_, destination.parent_path(), state.demo_);
            } else if (!fs::create_directories(staging)) {
                state.error_ = "The incoming game folder is already in use.";
            } else {
                std::error_code error;
                const bool copied =
                    state.mac_source_
                        ? copy_kingdoms_source(
                              *state.mac_source_, staging, state.switches_, &state.error_
                          )
                        : copy_kingdoms_folder(
                              state.source_, staging, state.switches_, &state.error_
                          );
                if (copied) {
                    fs::rename(staging, destination, error);
                    if (error)
                        state.error_ = error.message();
                } else if (state.error_.empty()) {
                    state.error_ = "The game files could not be copied.";
                }
                if (!state.error_.empty())
                    fs::remove_all(staging, error);
            }
        } catch (const std::exception& error) {
            state.error_ = error.what();
        }
        state.finished_.store(true);
    };
    worker_ = Worker::copying;
    if (!oa::base::threads::start_thread(thread_, work, this))
        problem(view::Problem::staging_unwritable, "The copy could not start.");
}

void KingdomsScreen::ready() {
    const auto& folder = destination_;
    const auto report = game_files::kingdoms_presence(folder);
    if (!report.runtime_accepts) {
        problem(
            view::Problem::cannot_play, "Kingdoms needs a readable data.hpi in the Kingdoms folder."
        );
        return;
    }
    std::array<bool, view::kingdoms_part_count> present{};
    model.uses_bytes = 0;
    for (std::size_t i = 0; i < present.size(); ++i) {
        present[i] = report.parts.at(i).present;
        model.uses_bytes += report.parts.at(i).bytes;
    }
    model.ready_summary = view::kingdoms_ready_text(present);
    *selection_ = {folder, "kingdoms", std::string(kingdoms_build_name(recognised_))};
    step(view::Step::ready_to_play);
}

view::Outcome KingdomsScreen::handle(Outcome outcome) {
    using view::Command;
    if (busy()) {
        if (worker_ != Worker::checking ||
            (outcome.command != Command::cancel_scan && outcome.command != Command::back))
            return {};
        outcome.command = Command::back;
    }
    if (model.step == Step::ready_to_copy)
        update_space();
    switch (outcome.command) {
    case Command::choose_totala:
        *selection_ = {{}, "totala", {}};
        return {Command::play};
    case Command::use_nested:
        return picked(FolderPick::chosen, installs_.at(outcome.index).folder, {});
    case Command::check_copied:
        ready();
        break;
    case Command::recheck_space:
        update_space();
        if (!model.space_short)
            step(Step::ready_to_copy);
        break;
    case Command::start_copy:
        if (model.space_short)
            problem(Problem::short_space, {});
        else
            copy();
        break;
    case Command::back:
        release();
        model.demo = false;
        model.package = false;
        model.choosing_install = false;
        model.found_install = false;
        model.nested.clear();
        model.parts.clear();
        step(Step::first_run);
        break;
    case Command::retry:
        return {
            picked_kind_ == PickKind::demo_installer ? Command::pick_installer
                                                     : Command::pick_game_folder
        };
    default:
        return outcome;
    }
    return {};
}

} // namespace oa::app::game_files
