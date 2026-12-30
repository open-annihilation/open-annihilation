// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The services a test gives a game. They do nothing, and a test replaces the
// functions it looks at. No program a player starts has them.
#pragma once

#include "oa/data/languages.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

namespace oa::test {

/// Checks for no release.
class QuietGameUpdates : public ui::game_switch::GameUpdates {
  public:

    bool paint(ui::engine_settings::Dialog& /*dialog*/) override { return false; }

    void take(
        ui::engine_settings::Dialog& /*dialog*/, ui::engine_settings::DialogAction /*action*/
    ) override {}

    void keep(const ui::engine_settings::Dialog& /*dialog*/) override {}

    bool tick(const ui::game_switch::UpdateScene& /*scene*/) override { return false; }

    std::string note() override { return {}; }

    bool focus_pill(bool /*on*/) override { return false; }

    void press_pill() override {}

    /// Tells an expansion that the check failed.
    ui::game_switch::EntryUpdate entry(ui::game_switch::EntryAction /*action*/) override {
        return {ui::game_switch::EntryResult::failed};
    }
};

/// Changes no game, folder, package or language, and finds nothing wrong with
/// the game's files.
class QuietGameServices : public ui::game_switch::GameServices {
  public:

    /// Returns the rows the request alone tells of.
    ui::library::Games games() const override { return ui::game_switch::requested_games(request); }

    std::filesystem::path installed(ui::library::GameSlot /*game*/) const override { return {}; }

    std::string choose_folder(platform::GameId /*game*/, std::string& /*problem*/) override {
        return {};
    }

    void restart(const std::filesystem::path& /*folder*/) override {}

    ui::game_switch::PackageActionResult act_on_package(
        ui::library::Action /*action*/,
        const ui::library::Library& /*model*/,
        const ui::library::EntryId& /*entry*/
    ) override {
        return {};
    }

    ui::game_switch::PackageActionResult end_package_action() override { return {}; }

    /// Returns English on every machine.
    const data::languages::Language& system_language() const override {
        return data::languages::english();
    }

    void show_language(std::string_view /*choice*/) override {}

    void show_pack_words(std::span<const std::filesystem::path> /*folders*/) override {}

    ui::game_switch::SetupDone take_setup() override { return {}; }

    void fill_content(ui::engine_settings::Dialog& /*dialog*/) override {}

    bool refresh_content(ui::engine_settings::Dialog& /*dialog*/) override { return false; }

    void take_content(
        ui::engine_settings::Dialog& /*dialog*/, ui::engine_settings::DialogAction /*action*/
    ) override {}

    ui::kit::Question ask_stray(const ui::engine_settings::GameContentStray& /*stray*/) override {
        return {};
    }

    void remove_stray(
        ui::engine_settings::Dialog* /*dialog*/,
        const ui::engine_settings::GameContentStray& /*stray*/
    ) override {}

    void finish_content() override {}

    ui::game_switch::GameFileProblem
    entry_files(const std::filesystem::path& /*folder*/, bool /*quiet*/) override {
        return {};
    }

    std::optional<ui::game_switch::GameFileProblem> follow_entry_files(
        const std::filesystem::path& /*folder*/, ui::game_switch::EntryAction /*action*/
    ) override {
        return ui::game_switch::GameFileProblem{};
    }

    void follow_start(
        const std::filesystem::path& /*folder*/, const ui::game_switch::UpdateScene& /*scene*/
    ) override {}

    ui::game_switch::GameUpdates& updates() override { return updates_; }

  private:

    bool press(ui::library::GameSlot /*game*/) override { return false; }

    QuietGameUpdates updates_{};
};

} // namespace oa::test
