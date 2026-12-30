// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the Library's entries ask of the game: ROLL BACK, which asks before
// exchanging a mod or graphics pack with its kept copy, a refusal told in a
// prompt; PLAY NOW, which switches the game to the mod, a refusal told in a
// note; SWITCH OFF, which asks the Switch Mod question and plays the game
// with no mod; UNINSTALL, which asks first and removes an installed
// package's folder, never the mod being played or the language pack in use;
// and the header's refresh icon, which asks the registries for their lists
// again. GET, GET WITH, UPDATE, UPDATE ALL and USE on a key layout are the
// same in every game (oa::ui::oa_layer::act_on_library); own_actions gives
// them this game's download queue and its questions.

#include "library_host.hpp"
#include "mod_install_state.hpp"
#include "oa_layer.hpp"
#include "package_paths.hpp"

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/library.hpp"
#include "oa/app/content/package_changes.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/runtime.hpp"
#include "oa/base/threads.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/mod_questions.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/library/uninstall.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"
#include "oa/ui/oa_layer/library_actions.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::app {

namespace library = oa::ui::library;
namespace install = oa::app::package_install;

namespace {

/// Writes a line of the Library's to standard error, which the log keeps.
///
/// @param line the line
void library_log(std::string_view line) {
    std::cerr << "open-annihilation: library: " << line << '\n';
}

/// The hole in the switch's line that the mod's name fills.
constexpr std::string_view kNameHole = "{name}";

/// Returns what the progress dialog says while a switch of the mod applies,
/// in the language shown.
///
/// @param on the mod is switched on; false switches it off
/// @param name the mod's name
/// @return the line, such as "Switching on Ridge…"
std::string switching_line(bool on, std::string_view name) {
    std::string line(
        oa::data::languages::interface_text(on ? "Switching on {name}…" : "Switching off {name}…")
    );
    if (const std::size_t hole = line.find(kNameHole); hole != std::string::npos)
        line.replace(hole, kNameHole.size(), name);
    return line;
}

/// Returns the installer's kind of a Library entry's kind.
///
/// @param kind the entry's kind
/// @return the kind; null when the installer has none of that name
const install::PackageKind* package_kind_of(library::Kind kind) {
    return install::find_kind(content::package_kind_name(kind));
}

} // namespace

oa::ui::oa_layer::LibraryHooks Runtime::LibraryHost::own_actions(Runtime& runtime) {
    oa::ui::oa_layer::LibraryHooks hooks;
    hooks.context = &runtime;
    // A question goes with the main menu, as the Library does.
    hooks.ask = [](void* context,
                   oa::ui::kit::Question asked,
                   std::function<bool(int32_t button)> answered) {
        Runtime& run = *static_cast<Runtime*>(context);
        QuestionScreen::Host answers;
        answers.answer = std::move(answered);
        answers.tick = [&run] { return run.screen_ != Screen::main_menu; };
        OaLayer& layer = run.oa_layer();
        layer.push(
            std::make_unique<QuestionScreen>(layer, Screen::main_menu, std::move(asked), answers)
        );
    };
    hooks.queue = [](void* context,
                     const library::EntryId& entry,
                     content::DownloadReason reason,
                     std::string& why) {
        Runtime& run = *static_cast<Runtime*>(context);
        const LibraryFeed& feed = run.library_host().feed;
        if (feed.enqueue == nullptr || entry.registry.empty())
            return false;
        // What the installer noted of an earlier try is done with.
        if (run.mod_install_state_)
            run.mod_install_state_->note_for_library(run, {entry.registry, entry.key, {}, {}});
        return feed.enqueue(feed.context, entry.registry, entry.key, reason, &why).has_value();
    };
    // GET WITH stays open with the reason; anything else says it in the status line.
    hooks.not_queued = [](void* context, std::string_view why, bool asked) {
        Runtime& run = *static_cast<Runtime*>(context);
        if (asked) {
            if (auto* question = dynamic_cast<QuestionScreen*>(run.oa_layer().top())) {
                question->question().failure = why;
                question->changed();
            }
            return true;
        }
        if (!why.empty()) {
            run.status_ = why;
            library_log(why);
        }
        return false;
    };
    // The queue line keeps saying what the update changes once its update
    // note is gone.
    hooks.update_queued = [](void* context, const library::Entry& entry) {
        LibraryHost& host = static_cast<Runtime*>(context)->library_host();
        if (entry.update == nullptr || entry.installed == nullptr)
            return;
        const library::ChangeTexts change =
            library::change_texts(*entry.installed, *entry.update, host.model.text);
        host.kept_updates.push_back(
            {entry.id.registry,
             entry.id.kind,
             entry.id.key,
             entry.update->rules,
             change.from,
             change.to}
        );
    };
    hooks.keys = [](void* context) { return static_cast<Runtime*>(context)->key_editor_host(); };
    hooks.update_leaves_details = true;
    return hooks;
}

void Runtime::library_entry_action(library::Action action, const library::EntryId& entry) {
    LibraryHost& host = library_host();
    if (action == library::Action::check_now) {
        // The header's refresh icon: the registries are asked for their lists
        // again, and the icon turns until they answer.
        content_service().refresh(content::RefreshReason::check_now);
        return;
    }
    if (action == library::Action::update || action == library::Action::update_all) {
        library::ScreenResult pressed;
        pressed.action = action;
        pressed.entry = entry;
        std::ignore = oa::ui::oa_layer::act_on_library(host.screen, pressed);
        return;
    }
    if (action == library::Action::uninstall) {
        library_uninstall(entry);
        return;
    }
    const library::Entry* found = library::find_entry(host.model, entry);
    // PLAY NOW on the base game entry is SWITCH OFF: the same question and
    // the same stored "no mod". It is not an installed package.
    const bool base_game = library::is_base_game(entry);
    if (found == nullptr || (!base_game && found->installed == nullptr))
        return;
    const fs::path folder = base_game ? fs::path{} : found->installed->folder;
    // The mod played changes only from the main menu, and never while the
    // command line chose it: PLAY NOW and SWITCH OFF are off then.
    const bool switching =
        action == library::Action::play_now || action == library::Action::switch_off;
    if (switching && (screen_ == Screen::match || match_ != nullptr || !options_.mod_dir.empty() ||
                      options_.base_game))
        return;
    if (action == library::Action::play_now && !base_game) {
        if (!library::package_can_run(host.model, *found))
            return;
        // The Library opens again after the soft restart, as it shows now.
        keep_library_for_restart();
        restart_line_ = switching_line(true, library::entry_name(*found));
        std::string refusal;
        if (!switch_to_mod_folder(folder, refusal)) {
            library_kept_.reset();
            restart_line_.clear();
            status_ = refusal;
            library_log("PLAY NOW: " + refusal);
            // The refusal is told over the Library, under the Switch Mod
            // question's title, until OK.
            host.screen.hooks.ask(
                this,
                library::switch_refused_note(
                    oa::data::languages::interface_text(refusal), host.model.text
                ),
                {}
            );
        }
        return;
    }
    if (action == library::Action::switch_off ||
        (action == library::Action::play_now && base_game)) {
        // The Switch Mod question of no mod: CANCEL leaves the mod played,
        // SWITCH plays none. PLAY NOW on the base game entry asks it too.
        // The mod switched off: the one played, which PLAY NOW on the base
        // game entry leaves too.
        std::string played_name(library::entry_name(*found));
        for (const library::Entry& each : host.model.entries)
            if (each.id.kind == library::Kind::mod && each.state == library::State::playing &&
                !library::is_base_game(each.id))
                played_name = std::string(library::entry_name(each));
        const auto switch_off = [this, played_name] {
            // The Library opens again after the soft restart, as it shows now.
            keep_library_for_restart();
            restart_line_ = switching_line(false, played_name);
            std::string refusal;
            if (!switch_to_mod_folder({}, refusal)) {
                library_kept_.reset();
                restart_line_.clear();
                status_ = refusal;
                library_log("SWITCH OFF: " + refusal);
            }
        };
        ask_first(host.screen.hooks, library::switch_off_question(host.model.text), switch_off);
        return;
    }
    if (action != library::Action::roll_back || base_game || host.model.inputs.in_match ||
        !found->installed->kept || host.model.inputs.changing ||
        (entry.kind != library::Kind::mod && entry.kind != library::Kind::graphics_pack))
        return;
    auto asked = content::library_roll_back_question(*found->installed, host.model.text);
    const auto roll_back = [this, entry, row = *found->installed] {
        ModInstallState& state = mod_install_state();
        if (row.kind == library::Kind::graphics_pack) {
            const auto& model = library_host().model;
            content::roll_back_library_package(
                state.library_change,
                user_folder_,
                options_.game_dir,
                model.inputs,
                row,
                model.text,
                [this](std::optional<oa::ui::kit::Question> failure) {
                    if (!failure)
                        return;
                    OaLayer& overlay = oa_layer();
                    overlay.push(
                        std::make_unique<QuestionScreen>(
                            overlay, Screen::main_menu, std::move(*failure), QuestionScreen::Host{}
                        )
                    );
                }
            );
        } else {
            // A mod in use reloads the game when its folder changes.
            std::string refusal;
            if (!roll_back_mod_folder(row.folder, refusal)) {
                status_ = refusal;
                library_log("ROLL BACK: " + refusal);
                state.tell_roll_back_refusal();
            }
        }
        if (state.library_change.busy())
            state.wait_for_change(entry, false);
        if (library_) {
            library_->look_again(*this);
            library_->refreshed = false;
        }
    };
    ask_first(host.screen.hooks, std::move(asked), roll_back);
}

void Runtime::library_uninstall(const library::EntryId& entry) {
    LibraryHost& host = library_host();
    const library::Entry* found = library::find_entry(host.model, entry);
    if (found == nullptr || found->installed == nullptr)
        return;
    const install::PackageKind* kind = package_kind_of(entry.kind);
    if (kind == nullptr || kind->read_installed == nullptr)
        return;
    // What UNINSTALL leads to now: the model's step, and a notice besides for
    // a package this run says is in use, though the model's inputs predate it.
    const auto step_now = [this, kind](const library::Entry& shown) {
        const library::UninstallStep step = library::uninstall_step(library_host().model, shown);
        if (step != library::UninstallStep::ask)
            return step;
        const fs::path& at = shown.installed->folder;
        if (shown.id.kind == library::Kind::mod && package_target_in_use(*kind, at))
            return library::UninstallStep::switch_off_first;
        if (shown.id.kind == library::Kind::language && language_pack_in_use(at))
            return library::UninstallStep::language_first;
        return step;
    };
    // A notice over the Library: it goes with the main menu, as the Library does.
    const auto show_notice = [this](oa::ui::kit::Question told) {
        const auto& hooks = library_host().screen.hooks;
        hooks.ask(hooks.context, std::move(told), {});
    };
    const library::UninstallStep step = step_now(*found);
    if (step == library::UninstallStep::off)
        return;
    const std::string name(library::entry_name(*found));
    if (step != library::UninstallStep::ask) {
        library_log("UNINSTALL: " + name + " is in use; nothing is removed");
        show_notice(library::uninstall_notice(*found, step, host.model.text));
        return;
    }
    // The question names the folder as the player knows it, under their own
    // folder, and the answer removes only what the folder holds now.
    const fs::path folder = found->installed->folder;
    const std::string shown_folder =
        std::string(kind->root_folder) + "/" + path_to_utf8(folder.filename());
    const install::InstalledPackage expected = kind->read_installed(folder);
    oa::ui::kit::Question asked =
        library::uninstall_question(host.model, *found, shown_folder, host.model.text);
    // UNINSTALL looks again: the entry, still installed, its button still
    // on and still not in use, then its folder, which must lie in the
    // player's own folder for its kind and hold what the question named.
    const auto uninstall_now = [this, kind, entry, expected, step_now, show_notice] {
        const library::Library& model = library_host().model;
        const library::Entry* still = library::find_entry(model, entry);
        if (still == nullptr || still->installed == nullptr)
            return;
        const library::UninstallStep again = step_now(*still);
        if (again == library::UninstallStep::off)
            return;
        if (again != library::UninstallStep::ask) {
            show_notice(library::uninstall_notice(*still, again, model.text));
            return;
        }
        const std::string title(library::entry_name(*still));
        const fs::path at = still->installed->folder;
        const bool mod_in_use = still->id.kind == library::Kind::mod &&
                                (still->installed->playing || package_target_in_use(*kind, at));
        const bool language_in_use = still->id.kind == library::Kind::language &&
                                     (still->installed->in_use || language_pack_in_use(at));
        ModInstallState& state = mod_install_state();
        const auto done = std::make_shared<content::LibraryRemoval>();
        // Takes in what the change did, at once or once its files are free.
        auto finish = [this, kind, entry, at, title, done, show_notice] {
            const content::LibraryRemoval& removal = *done;
            const library::TextHooks& text = library_host().model.text;
            mod_install_state().discarder.add(removal.discards);
            if (removal.blocked) {
                if (const auto* shown = library::find_entry(library_host().model, entry))
                    show_notice(library::uninstall_notice(*shown, *removal.blocked, text));
                return;
            }
            if (!removal.removed) {
                library_log("UNINSTALL: " + title + " not removed: " + removal.detail);
                show_notice(
                    library::uninstall_failed_notice(
                        title, removal.problem.value_or(library::UninstallProblem::not_moved), text
                    )
                );
                return;
            }
            library_log("UNINSTALL: removed " + title + " from " + path_to_utf8(at));
            // Uninstalling the default computer player clears the preference, so
            // it does not keep naming a brain that is gone. The built-in player
            // is the default again.
            if (entry.kind == library::Kind::brain &&
                content::preferred_brain(preference_values_) == entry.key)
                set_default_brain({});
            // Uninstalling the layout in use forgets every preference that names
            // it, so the next load plays OA default. Own-change folders stay.
            if (entry.kind == library::Kind::key_layout) {
                if (content::forget_key_layout(preference_values_, entry.key)) {
                    preferences_dirty_ = true;
                    save_preferences();
                    load_key_bindings();
                    if (oa::ui::engine_settings::Dialog* open = engine_settings_dialog())
                        refresh_settings_key_layout_summary(*open);
                }
            }
            // What reads the kind's folder reads it again, and the Library's
            // feed lists what is installed again.
            package_changed(*kind, at);
            if (library_) {
                library_->look_again(*this);
                library_->refreshed = false;
            }
        };
        std::ignore = state.library_change.start(
            [done, user_folder = user_folder_, kind, at, expected, mod_in_use, language_in_use](
                const install::ChangeOptions& timing
            ) {
                *done = content::remove_library_package(
                    user_folder, *kind, at, expected, mod_in_use, language_in_use, timing
                );
            },
            std::move(finish)
        );
        if (state.library_change.busy()) {
            state.removal = done;
            state.wait_for_change(entry, true);
        }
    };
    ask_first(host.screen.hooks, std::move(asked), uninstall_now);
}

bool Runtime::language_pack_in_use(const fs::path& folder) const {
    const std::string kept = kept_path(folder);
    for (const fs::path& used : language_pack_folders())
        if (same_folder(kept_path(used), kept))
            return true;
    return false;
}

} // namespace oa::app
