// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/kingdoms_screen.hpp"

#include "oa/platform/files.hpp"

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
    model.kingdoms = true;
    model.offers_pick_folder = true;
    if (system_picker())
        model.offers_pick_files = true;
    update_space();
    if (!model.offers_copy_yourself)
        offer_installs(search);
    return true;
}

bool KingdomsScreen::system_picker() const {
    return model.kingdoms && !hooks_.show_picker;
}

bool KingdomsScreen::busy() const {
    // The window polls only while a worker is running. The step is not that signal.
    return model.kingdoms && worker_ != Worker::idle;
}

std::size_t KingdomsScreen::held() const {
    return source_.empty() ? 0 : 1;
}

void KingdomsScreen::release() {
    oa::base::threads::join_thread(thread_);
    // The worker may have published a result while this joined it. Drop that result: the
    // caller is abandoning the pick, and a later poll must not treat it as a finished copy.
    finished_.store(false);
    worker_ = Worker::idle;
    mac_source_.reset();
    if (!source_.empty() && hooks_.release_source)
        hooks_.release_source(hooks_.context, path_to_utf8(source_).c_str());
    source_.clear();
}

bool KingdomsScreen::poll() {
    if (!finished_.exchange(false))
        return false;
    if (worker_ == Worker::checking) {
        oa::base::threads::join_thread(thread_);
        worker_ = Worker::idle;
        if (!pending_source_) {
            std::string detail = std::move(pending_error_);
            release();
            problem(Problem::cannot_play, std::move(detail));
            return true;
        }
        mac_source_ = std::move(pending_source_);
        recognised_ = pending_report_.build;
        if (selection_ != nullptr)
            selection_->where = std::string(kingdoms_build_name(recognised_));
        static_cast<void>(offer_copy(source_, pending_report_));
        return true;
    }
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

view::Outcome KingdomsScreen::pick_on_desktop(
    PickKind kind, SDL_Window* window, decltype(pick_folder_with_dialog)& dialog
) {
    fs::path chosen;
    std::string error;
    const bool installer = kind == PickKind::demo_installer;
    const auto result = dialog(
        {},
        installer ? "Choose a Kingdoms disk image, application or demo installer"
                  : "Choose your Total Annihilation or TA: Kingdoms folder",
        &chosen,
        &error,
        window,
        installer
    );
    return picked(result, chosen, error, kind);
}

view::Outcome KingdomsScreen::picked(
    FolderPick result, const fs::path& folder, const std::string& error, PickKind kind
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
        start_package_check();
        return {};
    }
    KingdomsReport report;
    std::string detail;
    auto windows = open_kingdoms_windows_source(folder, module_, report, detail);
    if (windows) {
        source_ = folder;
        mac_source_ = std::move(windows);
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

void KingdomsScreen::start_package_check() {
    // picked() has already released any earlier worker, so this starts from a clear result.
    worker_ = Worker::checking;
    const auto work = [](void* context) {
        auto& state = *static_cast<KingdomsScreen*>(context);
        std::string detail;
        KingdomsReport report;
        auto opened =
            open_kingdoms_mac_source(state.source_, state.module_, report, detail, state.marks_);
        state.pending_source_ = std::move(opened);
        state.pending_report_ = report;
        state.pending_error_ = std::move(detail);
        state.finished_.store(true);
    };
    if (!oa::base::threads::start_thread(thread_, work, this))
        problem(view::Problem::cannot_play, "The package could not be checked.");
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
    if (busy())
        return {};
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
