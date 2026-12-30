// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The packages opened in the game, installed over the main menu: each taken
// from the inbox once the menu has settled, read, its question asked in a
// prompt in the settings dialog's look, a question screen of the OA layer,
// its files unpacked a budget a frame with the progress shown, put in place,
// and what came of it told; a change
// to the mod played waits for the run to end. A catalogue map pack, a
// catalogue language pack and a catalogue expansion ask nothing and show
// nothing, including while
// Settings or a notice show and once the main menu has settled; in a run
// nobody watches a language pack still installs, and a map pack while the
// map browser is the top screen or GET MAP shows over the battle room. A
// package whose origin is a catalogue never shows the notice that it was
// installed or updated: the Library's row already says so. A file the
// player opened still does, with OPEN FOLDER and OK. A failure is still
// told. A mod the player chose in the Library also starts while the Library
// shows: a built-in registry's asks nothing, an added registry's asks only
// before it replaces another registry's copy or goes beside a folder of the
// player's own, and while the Library shows its questions show over it and
// the rest in its queue; its update to the mod being played waits until the
// player leaves that mod, and is not told in a notice once it is made.
// PLAY NOW switches to the mod installed, SWITCH OFF in the Library to no
// mod, and ROLL BACK in the Library swaps a mod folder with the version
// its .backup keeps.

#include "engine_settings_state.hpp"
#include "library_host.hpp"
#include "mod_install_state.hpp"
#include "oa_layer.hpp"
#include "user_folder_state.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "package_paths.hpp"

#include "oa/app/package_install.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/package_install/oamod.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/engine_settings/prompt.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_state/app_modes.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/map_browser/screen.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace settings = oa::ui::engine_settings;
namespace install = oa::app::package_install;

namespace {

/// Frames in a row the main menu shows before a prompt.
constexpr uint32_t kPromptMenuFrames = 2;
/// The sound a prompt's button plays as it closes the prompt.
constexpr std::string_view kCloseSound = "Options";

/// REPLACE MOD's title: an added registry's mod over the copy another
/// registry installed.
constexpr std::string_view kReplaceModTitle = "REPLACE MOD";
/// What REPLACE MOD asks, with the mod's name and the registries' names.
constexpr std::string_view kReplaceModText =
    "{name} from {installed} is installed. Replace it with {name} from {new}? The one from "
    "{installed} is kept, and Roll back brings it back.";
/// Why a built-in registry's mod is not installed where its folder name
/// holds a folder of the player's own that is not the mod.
constexpr std::string_view kOwnFolderText =
    "{folder} is a folder of your own, not {name}. Move or rename it, then Retry.";
/// The title of the prompt that says a mod was not installed, the same
/// English words as the installer's own, so one catalogue entry serves both.
constexpr std::string_view kNotInstalledTitle = "MOD NOT INSTALLED";
/// Its first sentence, with the package's name, as the installer's.
constexpr std::string_view kNotInstalledText = "{file} cannot be installed.";
/// The buttons' captions, as the settings' own dialogs show them.
constexpr std::string_view kCancelCaption = "Cancel";
constexpr std::string_view kReplaceCaption = "Replace";
constexpr std::string_view kOkCaption = "OK";

/// Returns a template looked up in the language shown, with its places
/// ({name}) filled; the values are not looked up.
///
/// @param english the template, in English
/// @param places each place's name and value
/// @return the text
std::string filled(
    std::string_view english,
    std::initializer_list<std::pair<std::string_view, std::string_view>> places
) {
    const std::string_view pattern = oa::data::languages::interface_text(english);
    std::string text;
    std::size_t at = 0;
    while (at < pattern.size()) {
        const std::size_t opening = pattern.find('{', at);
        const std::size_t closing =
            opening == std::string_view::npos ? opening : pattern.find('}', opening + 1);
        if (closing == std::string_view::npos) {
            text.append(pattern.substr(at));
            break;
        }
        text.append(pattern.substr(at, opening - at));
        const std::string_view place = pattern.substr(opening + 1, closing - opening - 1);
        const auto value = std::find_if(places.begin(), places.end(), [&](const auto& named) {
            return named.first == place;
        });
        text.append(
            value != places.end() ? value->second : pattern.substr(opening, closing - opening + 1)
        );
        at = closing + 1;
    }
    return text;
}

/// What a mod the player chose in the Library does with a plan that asks,
/// by whether its registry is built in and by the origin record of the
/// folder the plan acts on.
enum class ChosenModStep : uint8_t {
    ask,           ///< asks the plan's own question, as a file does
    replace,       ///< replaces the folder's copy with no question; the copy goes to .backup
    reinstall,     ///< installs the same registry's copy again with no question
    ask_registry,  ///< asks REPLACE MOD: the folder holds the mod from another registry
    refuse_folder, ///< refused with no question: the folder is the player's own, not the mod
};

/// Decides what a mod the player chose in the Library does with its plan.
/// A built-in registry's never asks: it replaces whatever copy the folder
/// holds, and never goes beside a folder of the player's own. An added
/// registry's replaces its own copy, and a copy with no record, with no
/// question; asks REPLACE MOD over another registry's copy; and otherwise
/// asks what a file asks.
///
/// @param plan the plan
/// @param origin the package's catalogue origin
/// @param built_in its registry is built in
/// @return what it does
ChosenModStep
chosen_mod_step(const install::InstallPlan& plan, const install::Origin& origin, bool built_in) {
    switch (plan.kind) {
    case install::PlanKind::ask_update:
    case install::PlanKind::ask_reinstall:
    case install::PlanKind::ask_version: {
        const std::optional<install::Origin>& record = plan.installed.origin;
        const bool same = record && record->kind == install::OriginKind::catalogue &&
                          record->registry == origin.registry &&
                          record->catalogue_id == origin.catalogue_id;
        // The same registry's copy of this revision is installed again; any
        // other copy is kept as the .backup, which ROLL BACK brings back.
        const ChosenModStep silent = plan.kind == install::PlanKind::ask_reinstall && same
                                         ? ChosenModStep::reinstall
                                         : ChosenModStep::replace;
        if (built_in || !record || same)
            return silent;
        if (record->kind == install::OriginKind::catalogue && record->registry != origin.registry)
            return ChosenModStep::ask_registry;
        return ChosenModStep::ask;
    }
    case install::PlanKind::ask_alongside:
        return built_in ? ChosenModStep::refuse_folder : ChosenModStep::ask;
    default:
        return ChosenModStep::ask;
    }
}

/// Returns REPLACE MOD: CANCEL, and REPLACE, which replaces the folder's
/// copy and keeps it as the .backup; CANCEL is marked first.
///
/// @param name the mod's name
/// @param installed the name of the registry whose copy is installed
/// @param incoming the name of the registry the package comes from
/// @return the prompt
install::PackagePrompt replace_registry_prompt(
    std::string_view name, std::string_view installed, std::string_view incoming
) {
    install::PackagePrompt made{};
    made.prompt.title = std::string(oa::data::languages::interface_text(kReplaceModTitle));
    made.prompt.paragraphs.push_back(
        {filled(kReplaceModText, {{"name", name}, {"installed", installed}, {"new", incoming}}),
         false}
    );
    made.prompt.buttons.push_back(
        {std::string(oa::data::languages::interface_text(kCancelCaption)), false, {}}
    );
    made.prompt.buttons.push_back(
        {std::string(oa::data::languages::interface_text(kReplaceCaption)), true, {}}
    );
    made.answers = {install::Answer::cancel, install::Answer::replace};
    made.prompt.cancel_button = 0;
    made.prompt.primary_button = 1;
    made.prompt.marked = 0;
    return made;
}

/// Returns the prompt that says a mod was not installed because its folder
/// name holds a folder of the player's own: MOD NOT INSTALLED, with OK.
///
/// @param file_name the package's name
/// @param reason why, as the Library's queue says it
/// @return the prompt
install::PackagePrompt own_folder_prompt(std::string_view file_name, std::string reason) {
    install::PackagePrompt made{};
    made.prompt.title = std::string(oa::data::languages::interface_text(kNotInstalledTitle));
    made.prompt.paragraphs.push_back({filled(kNotInstalledText, {{"file", file_name}}), false});
    made.prompt.paragraphs.push_back({std::move(reason), false});
    made.prompt.buttons.push_back(
        {std::string(oa::data::languages::interface_text(kOkCaption)), true, {}}
    );
    made.answers = {install::Answer::ok};
    return made;
}

/// Returns a prompt's words as one line: its paragraphs, a space between.
///
/// @param prompt the prompt
/// @return the words
std::string prompt_words(const settings::Prompt& prompt) {
    std::string words;
    for (const auto& paragraph : prompt.paragraphs) {
        if (!words.empty())
            words += ' ';
        words += paragraph.text;
    }
    return words;
}

} // namespace

void Runtime::destroy_mod_install_state(ModInstallState* state) noexcept {
    state->leave_library_change();
    delete state;
}

Runtime::ModInstallState& Runtime::mod_install_state() {
    if (!mod_install_state_)
        mod_install_state_.reset(new ModInstallState(*this));
    return *mod_install_state_;
}

bool Runtime::mod_install_prompt_shown() const noexcept {
    return oa_layer_ && mod_install_state_ && mod_install_state_->prompt != nullptr &&
           oa_layer_->holds(mod_install_state_->prompt);
}

void Runtime::ModInstallState::show_prompt(settings::Prompt made) {
    ++prompts_shown;
    if (prompt != nullptr) {
        prompt->question() = std::move(made);
        prompt->changed();
        return;
    }
    QuestionScreen::Host host;
    // The answer goes to the install, which takes the prompt off itself
    // once it is done with it (hide_prompt).
    host.answer = [this](int32_t button) {
        answer(button);
        return false;
    };
    // A question is set aside, and a telling ends, once another screen
    // replaces the main menu; an unpacking runs on under its prompt, which
    // shows again over the main menu.
    host.tick = [this] { return run.screen_ != Screen::main_menu && stage != Stage::unpacking; };
    host.closed = [this](const QuestionScreen& leaving) {
        if (prompt != &leaving)
            return;
        prompt = nullptr;
        set_aside();
    };
    auto& layer = run.oa_layer();
    auto screen = std::make_unique<QuestionScreen>(
        layer, Screen::main_menu, std::move(made), std::move(host)
    );
    prompt = screen.get();
    if (over_screen || told_elsewhere())
        layer.push(std::move(screen));
    else
        layer.show_when_free(std::move(screen));
}

void Runtime::ModInstallState::update_prompt(settings::Prompt made) {
    if (prompt != nullptr) {
        made.hovered = prompt->question().hovered;
        made.pressed = prompt->question().pressed;
    }
    const uint32_t counted = prompts_shown;
    show_prompt(std::move(made));
    prompts_shown = counted;
}

void Runtime::ModInstallState::hide_prompt() {
    if (prompt == nullptr)
        return;
    // Let go first, so that its leaving sets nothing aside.
    const QuestionScreen* leaving = prompt;
    prompt = nullptr;
    run.oa_layer().close(leaving);
}

void Runtime::ModInstallState::fail_prompt(std::string why) {
    if (prompt == nullptr)
        return;
    prompt->question().failure = std::move(why);
    prompt->changed();
}

void Runtime::ModInstallState::sound_close() {
    run.play_ui_sound(kCloseSound, 0);
}

fs::path Runtime::ModInstallState::packages_folder() const {
    return run.user_folder_;
}

std::string_view Runtime::ModInstallState::game_id() const {
    return oa::platform::total_annihilation().id;
}

install::PackageOptions
Runtime::ModInstallState::options_for(const install::PackageKind& kind) const {
    return run.package_options(kind);
}

bool Runtime::ModInstallState::plays(
    const install::PackageKind& kind, const fs::path& folder
) const {
    return run.package_target_in_use(kind, folder);
}

bool Runtime::ModInstallState::offers_play(const install::PackageKind& kind) const {
    return run.package_offers_play(kind);
}

void Runtime::ModInstallState::changed(const install::PackageKind& kind, const fs::path& folder) {
    run.package_changed(kind, folder);
}

FolderOpening Runtime::ModInstallState::show_folder(const fs::path& folder) {
    return run.open_player_folder(folder);
}

std::string Runtime::ModInstallState::play(const fs::path& folder) {
    std::string refusal;
    if (run.switch_to_mod_folder(folder, refusal))
        return {};
    return std::string(oa::data::languages::interface_text(refusal));
}

bool Runtime::ModInstallState::restart() {
    run.request_soft_restart();
    return true;
}

std::string Runtime::ModInstallState::install_date() const {
    return run.options_.fixed_clock ? "2000-01-01" : PackageHost::install_date();
}

bool Runtime::ModInstallState::told_elsewhere() const {
    return chosen && run.oa_layer_ && run.oa_layer_->find(library_screen_name) != nullptr;
}

PlanDecision Runtime::ModInstallState::decide(
    const install::PackageKind& kind,
    const install::InstallPlan& plan,
    const install::Incoming& incoming
) const {
    PlanDecision decision{};
    // A mod the player chose in the Library asks only what its registry
    // must: the player asked for it there.
    if (!chosen)
        return decision;
    // A registry's name as the Library shows it; its id when the Library
    // does not list it.
    const auto registry_name = [this](std::string_view registry) {
        for (const oa::ui::library::Registry& listed : run.library_host().model.inputs.registries)
            if (listed.id == registry && !listed.name.empty())
                return listed.name;
        return std::string(registry);
    };
    switch (const ChosenModStep step = chosen_mod_step(plan, incoming.origin, from_built_in)) {
    case ChosenModStep::replace:
    case ChosenModStep::reinstall:
        decision.change = install::PlannedChange{
            .folder = plan.target,
            .change = step == ChosenModStep::reinstall ? install::Change::reinstall
                                                       : install::Change::replace,
            .expected = plan.installed,
        };
        break;
    case ChosenModStep::refuse_folder: {
        // The folder is left as it is, and nothing goes beside it.
        const std::string folder = std::string(kind.root_folder) + "/" + incoming.id;
        decision.refusal = filled(kOwnFolderText, {{"folder", folder}, {"name", incoming.name}});
        decision.prompt = own_folder_prompt(package_name(), decision.refusal);
        break;
    }
    case ChosenModStep::ask_registry:
        decision.prompt = replace_registry_prompt(
            incoming.name,
            registry_name(plan.installed.origin->registry),
            registry_name(incoming.origin.registry)
        );
        break;
    case ChosenModStep::ask:
        break;
    }
    return decision;
}

bool Runtime::ModInstallState::holds_changes() const {
    return chosen;
}

void Runtime::ModInstallState::held(const std::string& target) {
    note_for_library(run, {origin().registry, origin().catalogue_id, {}, target});
}

void Runtime::ModInstallState::reported(install::OutcomeResult result, const std::string& reason) {
    if (!chosen)
        return;
    LibraryNote note{origin().registry, origin().catalogue_id, {}, {}};
    if (result == install::OutcomeResult::refused || result == install::OutcomeResult::failed)
        note.problem = reason;
    note_for_library(run, std::move(note));
}

void Runtime::ModInstallState::finished() {
    chosen = false;
    from_built_in = false;
}

void Runtime::ModInstallState::note_for_library(Runtime& runtime, LibraryNote note) {
    std::erase_if(library_notes, [&note](const LibraryNote& kept) {
        return kept.registry == note.registry && kept.key == note.key;
    });
    if (!note.problem.empty() || !note.held_target.empty() || note.cancelled)
        library_notes.push_back(std::move(note));
    // The Library builds its model again at its next tick.
    if (runtime.library_)
        runtime.library_->refreshed = false;
}

void Runtime::ModInstallState::tell_roll_back_refusal() {
    if (!roll_back_refusal)
        return;
    install::PackagePrompt made = std::move(*roll_back_refusal);
    roll_back_refusal.reset();
    if (prompt != nullptr || stage != Stage::idle)
        return;
    over_screen = true;
    tell(std::move(made));
    over_screen = false;
}

void Runtime::ModInstallState::wait_for_change(
    const oa::ui::library::EntryId& entry, bool removes
) {
    change_shown = oa::ui::library::PackageChange{entry.registry, entry.kind, entry.key, removes};
    if (run.library_)
        run.library_->refreshed = false;
}

void Runtime::ModInstallState::pump_library_change() {
    if (!library_change.ended())
        return;
    // The entry is as before when the change's own notice shows over it.
    change_shown.reset();
    removal.reset();
    std::ignore = library_change.pump();
    if (run.library_) {
        run.library_->look_again(run);
        run.library_->refreshed = false;
    }
}

void Runtime::ModInstallState::leave_library_change() noexcept {
    // The last rename may have succeeded before stop joined the worker.
    // No screen survives to take the usual completion notice.
    library_change.stop();
    const auto done = std::exchange(removal, nullptr);
    const auto entry = std::exchange(change_shown, std::nullopt);
    if (!done || !done->removed || !entry)
        return;
    try {
        auto& values = run.preference_values_;
        using oa::ui::library::Kind;
        if ((entry->kind == Kind::brain && content::preferred_brain(values) == entry->key &&
             content::choose_default_brain(values, {})) ||
            (entry->kind == Kind::key_layout && content::forget_key_layout(values, entry->key))) {
            run.preferences_dirty_ = true;
            run.flush_preferences();
        }
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: Uninstall: " << error.what() << '\n';
    }
}

void Runtime::take_handed_mod_files() {
    PackageSession::take_handed_files(sdl_.window);
}

void Runtime::tell_mod_installs() {
    auto& state = mod_install_state();
    // A run nobody watches, unless its check shows the prompts.
    const bool nobody_watches =
        UserFolderState::unwatched(options_.unattended) && !state.check_shows_prompts;
    // An unpacking runs on under its prompt, a budget a frame, whatever
    // shows. A mod's prompt is modal on the main menu. A catalogue map pack
    // unpacks with no prompt on any screen but a match.
    // Leave even a catalogue update in the inbox until Uninstall or Roll back ends.
    if (state.advance(!nobody_watches) || state.library_change.busy())
        return;
    namespace frontend_state = oa::ui::frontend_state;
    const bool settled = screen_ == Screen::main_menu && !frame_owned_by_package() &&
                         state_.state == frontend_state::state_id::main_menu &&
                         state_.pending_signal != frontend_state::signal_id::multiplayer &&
                         !saves_notice_shown() && oa::ui::frontend_dialogs::dialog_count() == 0 &&
                         engine_settings_dialog() == nullptr;
    // Opens the package taken. A quiet install shows nothing: a plan that
    // asks goes back to the inbox, and a refusal is reported.
    const auto begin_package = [&](const install::OpenedPackage& opened_file, bool quietly) {
        // A mod the player chose in the Library: its origin says so, and its
        // registry, asked once, whether it asks before it replaces. An
        // earlier note of the same registry and key is done with.
        const install::Origin& origin = opened_file.origin;
        const install::PackageKind* kind = install::kind_for_file(opened_file.file);
        state.chosen = kind != nullptr && kind->name == "oamod" &&
                       origin.kind == install::OriginKind::catalogue;
        state.from_built_in = state.chosen && library_registry_built_in(origin.registry);
        if (state.chosen)
            state.note_for_library(*this, {origin.registry, origin.catalogue_id, {}, {}});
        if (!state.begin(opened_file, quietly))
            state.catalogue_question = opened_file.file;
    };
    // A catalogue language pack asks nothing. It is installed with no prompt
    // while Settings or a notice show, and in a run nobody watches. A match
    // still waits. Any other package is left in the inbox.
    const auto take_catalogue_language = [&]() -> bool {
        if (state.stage != ModInstallState::Stage::idle || state.prompt != nullptr)
            return false;
        const auto next = install::next_package_file();
        if (!next)
            return false;
        const install::PackageKind* kind = install::kind_for_file(next->file);
        if (kind == nullptr || kind->name != "oalang" ||
            next->origin.kind != install::OriginKind::catalogue)
            return false;
        const auto opened_file = install::take_package_file();
        if (!opened_file)
            return false;
        begin_package(*opened_file, true);
        return true;
    };
    // A catalogue expansion asks nothing. It is copied with no prompt while
    // Settings or a notice show, and in a run nobody watches. A match still
    // waits.
    const auto take_catalogue_expansion = [&]() -> bool {
        if (state.stage != ModInstallState::Stage::idle || state.prompt != nullptr)
            return false;
        const auto next = install::next_package_file();
        if (!next)
            return false;
        const install::PackageKind* waiting_kind = install::kind_for_file(next->file);
        if (waiting_kind == nullptr || waiting_kind->name != "expansion" ||
            next->origin.kind != install::OriginKind::catalogue)
            return false;
        const auto opened_file = install::take_package_file();
        if (!opened_file)
            return false;
        begin_package(*opened_file, true);
        return true;
    };
    // A mod the player chose in the Library starts as catalogue_mod_may_start
    // says: on the main menu and also while the Library is the top screen
    // over it, Settings under it included. Any other package waits for the
    // settled main menu, as a file always has.
    const auto chosen_mod = [](const install::OpenedPackage& waiting) {
        const install::PackageKind* kind = install::kind_for_file(waiting.file);
        return kind != nullptr && kind->name == "oamod" &&
               waiting.origin.kind == install::OriginKind::catalogue;
    };
    const auto take_chosen_mod = [&]() -> bool {
        if (state.stage != ModInstallState::Stage::idle || state.prompt != nullptr)
            return false;
        const auto next = install::next_package_file();
        if (!next || !chosen_mod(*next) || !catalogue_mod_may_start())
            return false;
        const auto opened_file = install::take_package_file();
        if (!opened_file)
            return false;
        begin_package(*opened_file, false);
        return true;
    };
    // In a run nobody watches, a chosen mod starts only while the Library is
    // the top screen: whoever drives the run asked for it there, and the
    // Library's queue tells what a prompt would. With the Library closed it
    // waits in the inbox, so a run nobody drives leaves a package an earlier
    // run's download queue hands over for a run someone watches or drives.
    const auto library_on_top = [this] {
        const LayerScreen* top = oa_layer_ ? oa_layer_->top() : nullptr;
        return top != nullptr && top->name() == library_screen_name;
    };
    // A map pack, a mutator, a brain, a key layout or a graphics pack from a
    // catalogue: an oamap, oamut, oabrain, oakeys or oagfx package whose origin
    // is one. It asks nothing, and installs with no prompt off the settled
    // main menu.
    const auto catalogue_map_pack = [](const install::OpenedPackage& waiting) {
        const install::PackageKind* kind = install::kind_for_file(waiting.file);
        return kind != nullptr &&
               (kind->name == "oamap" || kind->name == "oamut" || kind->name == "oabrain" ||
                kind->name == "oakeys" || kind->name == "oagfx") &&
               waiting.origin.kind == install::OriginKind::catalogue;
    };
    // Takes a catalogue map pack, mutator, brain, key layout or graphics pack
    // first in the inbox and installs it with no prompt. One whose plan asked
    // waits, as it does off the main menu, for the settled main menu of a run
    // someone watches.
    const auto take_catalogue_map = [&]() -> bool {
        if (state.stage != ModInstallState::Stage::idle || state.prompt != nullptr ||
            !state.catalogue_question.empty())
            return false;
        const auto next = install::next_package_file();
        if (!next || !catalogue_map_pack(*next))
            return false;
        const auto opened_file = install::take_package_file();
        if (!opened_file)
            return false;
        begin_package(*opened_file, true);
        return true;
    };
    // In a run nobody watches, a catalogue map pack, mutator, brain, key layout
    // or graphics pack installs only while the player is getting one: the map browser
    // is the top screen, GET MAP or GET MUTATORS shows over the battle room,
    // or the Library is the top screen because a replay's Get asked for it.
    // Otherwise it waits in the inbox, as a chosen mod does with the Library
    // closed, so a run nobody drives leaves a package an earlier run's
    // download queue hands over for a later run.
    const auto getting_map_pack = [this] {
        const LayerScreen* top = oa_layer_ ? oa_layer_->top() : nullptr;
        return (top != nullptr && top->name() == oa::ui::map_browser::screen_name) ||
               ModInstallState::get_map_shows(*this) || ModInstallState::get_mutators_shows(*this);
    };
    if (!settled) {
        state.settled_frames = 0;
        // Nothing starts while a match loads or runs. A catalogue map pack,
        // mutator, brain, key layout or graphics pack, a language pack or an
        // expansion otherwise installs here, with no prompt; every other
        // package waits.
        if (match_ != nullptr || screen_ == Screen::loading || screen_ == Screen::match)
            return;
        if (state.stage != ModInstallState::Stage::idle || state.prompt != nullptr)
            return;
        if (take_catalogue_language())
            return;
        if (take_catalogue_expansion())
            return;
        if (nobody_watches) {
            // The Library's Get for a replay installs a map pack or a mutator
            // with the Library on top, the same way a chosen mod starts there.
            if (library_on_top()) {
                std::ignore = take_chosen_mod();
                std::ignore = take_catalogue_map();
            }
            if (getting_map_pack())
                std::ignore = take_catalogue_map();
            return;
        }
        if (take_chosen_mod())
            return;
        if (!state.catalogue_question.empty())
            return;
        const auto opened_file = install::take_package_file();
        if (!opened_file)
            return;
        if (!catalogue_map_pack(*opened_file)) {
            install::return_package_file(*opened_file);
            return;
        }
        begin_package(*opened_file, true);
        return;
    }
    if (++state.settled_frames < kPromptMenuFrames || engine_settings_fonts() == nullptr)
        return;
    // A run nobody watches leaves the packages waiting for one someone does,
    // except a catalogue language pack and a catalogue expansion, which ask
    // nothing; a catalogue map pack, mutator, brain, key layout or graphics pack
    // while the player is getting a map pack or while the Library is the top screen (a replay's
    // Get), which installs with no prompt; and a mod chosen in the Library
    // while the Library is the top screen, which asks and installs as it does
    // for a player watching, the folders its changes drop going a step a frame
    // there too.
    if (nobody_watches) {
        if (take_catalogue_language())
            return;
        if (take_catalogue_expansion())
            return;
        if (getting_map_pack() && take_catalogue_map())
            return;
        if (!library_on_top())
            return;
        if (state.discarder.busy())
            std::ignore = state.discarder.step();
        if (take_catalogue_map())
            return;
        std::ignore = take_chosen_mod();
        return;
    }
    if (state.discarder.busy())
        std::ignore = state.discarder.step();
    if (state.stage != ModInstallState::Stage::idle || state.prompt != nullptr)
        return;
    // What a change that waited for the last run did.
    if (state.tell_waited_change())
        return;
    state.poll_handed_files(sdl_.window);
    // A catalogue language pack, a catalogue expansion, and a catalogue map
    // pack, mutator, brain, key layout or graphics pack that asks nothing, install here with
    // nothing shown, as they do off this menu. One whose plan asks is put
    // back for the take below, which shows the question.
    if (take_catalogue_language())
        return;
    if (take_catalogue_expansion())
        return;
    if (take_catalogue_map())
        return;
    // A catalogue map pack, mutator, brain, key layout or graphics pack that needed a question
    // waited for this menu.
    state.catalogue_question.clear();
    if (take_chosen_mod())
        return;
    // A chosen mod first in the inbox waits while another OA screen shows.
    if (const auto next = install::next_package_file(); !next || chosen_mod(*next))
        return;
    const auto opened_file = install::take_package_file();
    if (!opened_file)
        return;
    begin_package(*opened_file, false);
}

bool Runtime::catalogue_mod_may_start() {
    namespace frontend_state = oa::ui::frontend_state;
    // Never in a match or on a loading screen, nor while a package owns the
    // frame, the menu is leaving for another or a message box shows.
    if (match_ != nullptr || screen_ != Screen::main_menu || frame_owned_by_package() ||
        state_.state != frontend_state::state_id::main_menu ||
        state_.pending_signal == frontend_state::signal_id::multiplayer ||
        oa::ui::frontend_dialogs::dialog_count() != 0 || engine_settings_fonts() == nullptr)
        return false;
    // Nothing of Open Annihilation's own over the main menu, or the Library
    // on top; never Settings, a notice or a question.
    const LayerScreen* top = oa_layer_ ? oa_layer_->top() : nullptr;
    return top == nullptr || top->name() == library_screen_name;
}

void Runtime::answer_mod_install_prompt(int32_t button) {
    mod_install_state().answer(button);
}

bool Runtime::switch_to_mod_folder(const fs::path& folder, std::string& refusal) {
    auto& state = engine_settings_state();
    settings::EngineSettings chosen = state.current;
    // No mod needs no check: the game folder plays as it is, and the folder
    // an earlier version picked is forgotten with the mod it was.
    chosen.mod_folder = folder.empty() ? std::string() : kept_path(folder);
    if (folder.empty())
        chosen.picked_mod_folder.clear();
    const auto& game_folder =
        options_.game_folders.empty() ? options_.game_dir : options_.game_folders.back();
    if (!folder.empty()) {
        auto check = check_picked_mod_folder(
            folder,
            game_folder,
            ModChoice{{}, {}, options_.accept_unimplemented_hacks, &preference_values_}
        );
        // Without a profile, the start ends on a SIDEDATA it cannot play,
        // such as one a side's section is missing from, in the language
        // chosen.
        if (check.refusal.empty() && check.without_profile)
            if (auto problem =
                    side_data_problem_over(folder, game_folder, data_word_for(chosen.language));
                !problem.empty()) {
                check.refusal = "That folder cannot be played; the log says why.";
                check.errors.push_back(std::move(problem));
            }
        for (const auto& line : check.errors)
            std::cerr << "open-annihilation: the mod chosen: " << line << '\n';
        if (!check.refusal.empty()) {
            refusal = check.refusal;
            return false;
        }
    }
    const settings::EngineSettings opened = state.current;
    apply_engine_settings(chosen);
    if (const auto failure = save_engine_settings(opened, chosen, false)) {
        EngineSettingsState::report_failed_save(*this, *failure);
        refusal = *failure;
        return false;
    }
    request_soft_restart();
    return true;
}

void Runtime::keep_plain_string(std::string_view key, std::string_view value) {
    const std::string name(key);
    if (value.empty()) {
        if (preference_values_.erase(name) != 0)
            preferences_dirty_ = true;
        return;
    }
    const std::string text(value);
    const auto found = preference_values_.find(name);
    if (found != preference_values_.end() && found->second == text)
        return;
    preference_values_[name] = text;
    preferences_dirty_ = true;
}

std::optional<std::string> Runtime::plain_string(std::string_view key) const {
    const auto found = preference_values_.find(std::string(key));
    if (found == preference_values_.end() || found->second.empty())
        return std::nullopt;
    return found->second;
}

bool Runtime::roll_back_mod_folder(const fs::path& folder, std::string& refusal) {
    const fs::path mods = folder.parent_path();
    const std::string target = path_to_utf8(folder.filename());
    const install::PackageKind& kind = install::mod_kind();
    const install::InstalledPackage installed = install::oamod::read_installed_mod(folder);
    const auto backup = install::oamod::read_backup(folder);
    const std::string title = installed.name.empty() ? target : installed.name;
    auto& install_state = mod_install_state();
    install_state.roll_back_refusal.reset();
    // A refusal changes nothing. Its words go to the caller, and its prompt
    // is kept for the Library to show over itself.
    const auto refuse = [&](install::PackagePrompt made, std::string_view why) {
        log_package_install(path_to_utf8(folder) + ": not rolled back: " + std::string(why));
        refusal = prompt_words(made.prompt);
        install_state.roll_back_refusal = std::move(made);
        return false;
    };
    if (!backup || backup->kind != install::FolderKind::package)
        return refuse(
            install::oamod::roll_back_failed_prompt(title), "it keeps no version that can be read"
        );
    // The kept version must still be playable: an engine since may refuse it.
    const auto& game_folder =
        options_.game_folders.empty() ? options_.game_dir : options_.game_folders.back();
    const fs::path kept = entry_without_case(folder, install::backup_folder_name)
                              .value_or(folder / std::string(install::backup_folder_name));
    const auto check = check_picked_mod_folder(
        kept,
        game_folder,
        ModChoice{{}, {}, options_.accept_unimplemented_hacks, &preference_values_}
    );
    for (const auto& line : check.errors)
        log_package_install(path_to_utf8(kept) + ": " + line);
    if (!check.refusal.empty())
        return refuse(
            install::oamod::roll_back_refused_prompt(
                title,
                install::version_label(
                    backup->version, backup->revision, backup->version == installed.version
                ),
                oa::data::languages::interface_text(check.refusal)
            ),
            "the version it keeps cannot be played"
        );
    const bool played = package_target_in_use(kind, folder);
    install::PendingChange pending{};
    pending.kind = &kind;
    pending.root = mods;
    pending.target = target;
    pending.change = install::Change::roll_back;
    pending.incoming = {backup->id, backup->name, backup->version, backup->revision};
    pending.replaced = installed;
    if (played) {
        // As OK does: Settings, where it is open, keeps its choices, saves
        // them and closes, and the run ends for the folder to change.
        if (settings::Dialog* dialog = engine_settings_dialog()) {
            take_renderer_retry(*dialog);
            keep_renderer_records();
            apply_engine_settings(dialog->chosen);
            const auto failure =
                save_engine_settings(dialog->opened, dialog->chosen, dialog->restored);
            oa_layer().drop_settings_dialog();
            if (failure) {
                EngineSettingsState::report_failed_save(*this, *failure);
                refusal = *failure;
                return false;
            }
        }
        install::set_pending_change(std::move(pending));
        log_package_install(path_to_utf8(folder) + ": rolled back as the run ends");
        request_soft_restart();
        return true;
    }
    const auto result = std::make_shared<install::ChangeResult>();
    // Says what came of it, now or, when it had to wait, over the Library.
    const auto finish =
        [this, &kind, result, folder, title, version = backup->version](std::string* why) {
            auto& state = mod_install_state();
            state.discarder.add(result->discards);
            if (result->changed) {
                log_package_install(path_to_utf8(folder) + ": rolled back to " + version);
                package_changed(kind, folder);
                return;
            }
            log_package_install(path_to_utf8(folder) + ": not rolled back: " + result->detail);
            state.roll_back_refusal = install::oamod::roll_back_failed_prompt(title);
            std::string words = prompt_words(state.roll_back_refusal->prompt);
            if (why != nullptr) {
                *why = std::move(words);
                return;
            }
            status_ = std::move(words);
            state.tell_roll_back_refusal();
        };
    const auto waited = std::make_shared<bool>(false);
    if (!install_state.library_change.start(
            [&kind, result, mods, target, installed](const install::ChangeOptions& timing) {
                install::ChangeOptions options = timing;
                options.expected = installed;
                *result =
                    install::commit_change(kind, mods, target, install::Change::roll_back, options);
            },
            [waited, finish] {
                if (*waited)
                    finish(nullptr);
            }
        ))
        return refuse(
            install::oamod::roll_back_failed_prompt(title), "another package is being changed"
        );
    if (install_state.library_change.busy()) {
        *waited = true;
        return true;
    }
    finish(&refusal);
    return result->changed;
}

} // namespace oa::app
