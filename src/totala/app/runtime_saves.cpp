// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The content a save was made with, the question shown when loading one that
// needs other content, and the load the next start finishes after TURN ON
// AND LOAD.

#include "engine_settings_state.hpp"
#include "library_host.hpp"
#include "oa_layer.hpp"

#include "oa/app/content/save_notes.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/package_install/replay_release.hpp"
#include "oa/app/runtime.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/replays/replays.hpp"
#include "oa/data/saves/content_record.hpp"
#include "oa/ui/library/content_question.hpp"
#include "oa/ui/kit/components_more.hpp"

#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace replays = oa::data::replays;
namespace saves = oa::data::saves;
namespace dialogs = oa::ui::library;

/// Views of ids a vector owns.
///
/// @param ids the ids
/// @return views of them
std::vector<std::string_view> views_of(const std::vector<std::string>& ids) {
    std::vector<std::string_view> views;
    views.reserve(ids.size());
    for (const std::string& id : ids)
        views.emplace_back(id);
    return views;
}

/// The note this run would write.
///
/// @param choice the content this run plays
/// @param mod the mod's name, or empty
/// @return the note
saves::ContentRecord
current_record(const oa::data::content_bundles::ContentChoice& choice, std::string_view mod) {
    return saves::content_record_from(choice.base_game, choice.expansions, std::string(mod));
}

/// The mod's name as the player sees it.
///
/// @param profile the mounted mod, or null
/// @return its name, its id, or empty
std::string mod_name(const oa::data::mod_profile::ModProfile* profile) {
    if (profile == nullptr || profile->id.empty())
        return {};
    return profile->name.empty() ? profile->id : profile->name;
}

/// What loading `path` asks.
///
/// @param path the save, the recording, or a film folder
/// @param film true when `path` is a film folder
/// @param choice the content this run plays
/// @param game_dir the game's folder
/// @return the gap
saves::ContentGap gap_for(
    const fs::path& path,
    bool film,
    const oa::data::content_bundles::ContentChoice& choice,
    const fs::path& game_dir
) {
    const fs::path note =
        film ? path / std::string(saves::film_content_name) : content::beside(path);
    const saves::ContentRecord saved = saves::content_record_from_text(content::read_note(note));
    const std::vector<std::string> copied = copied_content_bundles(game_dir);
    const std::vector<std::string_view> copied_ids = views_of(copied);
    saves::ContentGap gap = saves::content_gap(saved, choice, copied_ids);
    // The question names the bundles in the language shown.
    if (!gap.focus_ids.empty())
        gap.focus = dialogs::shown_bundle_names(gap.focus_ids);
    return gap;
}

/// The first sentence of the question.
///
/// @param title the file's name
/// @param gap what loading asks
/// @return the sentence, or empty when nothing is asked
std::string sentence_of(std::string_view title, const saves::ContentGap& gap) {
    if (!gap.needed)
        return {};
    const auto question = dialogs::content_switch_question({}, {}, title, gap);
    return question.paragraphs.empty() ? std::string{} : question.paragraphs[0].text;
}

/// An `.oademo` replay is compared from its manifest, not from the note beside it.
///
/// @param path the recording
/// @return true when the file's name ends `.oademo`, in capitals or not
bool manifest_replay(const fs::path& path) {
    return replays::file_kind_of(path_to_utf8(path)) == replays::FileKind::oademo;
}

} // namespace

std::string Runtime::content_switch_sentence(const fs::path& path) const {
    if (manifest_replay(path))
        return {};
    return sentence_of(
        path_to_utf8(path.filename()), gap_for(path, false, content_choice(), options_.game_dir)
    );
}

bool Runtime::offer_content_switch(const fs::path& path, std::string_view title, bool recording) {
    if (manifest_replay(path))
        return false;
    const auto choice = content_choice();
    const saves::ContentGap gap = gap_for(path, false, choice, options_.game_dir);
    if (!gap.needed)
        return false;
    const saves::ContentRecord saved =
        saves::content_record_from_text(content::read_note(content::beside(path)));
    dialogs::ContentColumn saved_column = dialogs::column_of(saved);
    dialogs::ContentColumn now_column =
        dialogs::column_of(current_record(choice, mod_name(mod_profile())));
    oa::ui::kit::Question question =
        dialogs::content_switch_question(saved_column, now_column, title, gap);
    int32_t turn_on = -1;
    for (int32_t index = 0; index < static_cast<int32_t>(question.buttons.size()); ++index) {
        if (question.buttons[static_cast<std::size_t>(index)].id == dialogs::turn_on_button_id)
            turn_on = index;
    }
    const std::string stored = path_to_utf8(path);
    const bool as_recording = recording;
    const saves::ContentGap kept = gap;
    QuestionScreen::Host answers;
    answers.answer = [this, turn_on, stored, as_recording, kept](int32_t button) {
        if (button != turn_on)
            return true;
        oa::data::content_bundles::ContentChangeResult result;
        result.choice = kept.next;
        result.applied = true;
        if (kept.clears_mod)
            result.mod_cleared = oa::data::content_bundles::ModClearReason::base_game_chosen;
        if (!store_content_change(preference_values_, result))
            return true;
        if (kept.clears_mod && engine_settings_) {
            engine_settings_->current.mod_folder.clear();
            engine_settings_->dropped_mod_folder.clear();
        }
        const std::string key =
            std::string(as_recording ? saves::pending_demo_key : saves::pending_load_key);
        preference_values_[key] = stored;
        preferences_dirty_ = true;
        flush_preferences();
        request_soft_restart();
        return true;
    };
    OaLayer& layer = oa_layer();
    layer.push(std::make_unique<QuestionScreen>(layer, screen_, std::move(question), answers));
    return true;
}

void Runtime::take_pending_content() {
    const auto take = [this](std::string_view key) {
        const auto found = preference_values_.find(std::string(key));
        if (found == preference_values_.end() || found->second.empty())
            return std::string{};
        std::string value = found->second;
        preference_values_.erase(found);
        preferences_dirty_ = true;
        return value;
    };
    const std::string demo = take(saves::pending_demo_key);
    const std::string save = take(saves::pending_load_key);
    const std::string pack = take(saves::replay_map_pack_key);
    if (!demo.empty() || !save.empty() || !pack.empty())
        flush_preferences();
    pending_demo_path_ = demo;
    pending_save_path_ = save;
    if (!demo.empty())
        arm_pending_replay_pack(pack);
}

void Runtime::arm_pending_replay_pack(std::string_view folder_text) {
    hold_replay_map_pack_ = false;
    if (folder_text.empty() || user_folder_.empty())
        return;
    const fs::path stored = path_from_utf8(std::string(folder_text));
    const std::string name = path_to_utf8(stored.filename());
    const std::optional<fs::path> verified =
        package_install::replay_release_folder(user_folder_, name);
    if (!verified)
        return;
    std::error_code error;
    if (!fs::equivalent(*verified, stored, error) || error)
        return;
    use_replay_map_pack(*verified);
    hold_replay_map_pack_ = true;
}

void Runtime::abandon_pending_replay(std::string_view reason) {
    std::cerr << "open-annihilation: library: cannot watch " << pending_demo_path_ << ": " << reason
              << '\n';
    pending_demo_path_.clear();
    hold_replay_map_pack_ = false;
    if (match_ != nullptr || screen_ == Screen::match)
        leave_match();
    use_replay_map_pack({});
    pending_replay_refusal_ = std::string(reason);
    settle_replay_content();
    // Putting the player's mod or expansions back may start the game again.
    // The Library and the reason cross that restart.
    if (soft_restart_requested_ && library_return_) {
        auto shown = std::make_shared<LibraryReturn>(*library_return_);
        shown->refusal = std::exchange(pending_replay_refusal_, std::nullopt);
        library_kept_ = std::move(shown);
    }
}

} // namespace oa::app
