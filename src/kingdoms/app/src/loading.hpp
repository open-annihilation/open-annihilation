// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed loading dialog during local map setup.
#pragma once

#include "menu_controls.hpp"

#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/screens_movies.hpp"

#include <array>
#include <functional>
#include <span>

namespace oa::kingdoms::app {

/// Clips and fills a progress rectangle on a software frame.
/// @param[in,out] target destination picture
/// @param x left edge
/// @param y top edge
/// @param w pixel width
/// @param h pixel height
/// @param brush packed colour
void fill_progress(
    present::surface::Frame& target, int32_t x, int32_t y, int32_t w, int32_t h, int32_t brush
);

/// Owns the installed interface translation table for a screen's lifetime.
struct InterfaceLabels : data::languages::TranslationTable {
    /// Reads all installed translations.
    /// @param store mounted game data
    /// @param language_name saved interface language, null for the default
    void load(AssetStore& store, const char* language_name);

    /// Releases the loaded words on close or a failed load.
    ~InterfaceLabels() { data::languages::translation_table_free(this); }
};

/// Keeps the frontend's controls and decoder alive between loading stages.
class LoadDialog : public ui::screens_movies::LoadMovie {
  public:

    /// Opens the installed panel over the application's software frame.
    /// @param store mounted game files
    /// @param labels installed captions owned by the match
    /// @param target loading picture
    /// @param map_name name of the selected map
    /// @param kind kind of mission being prepared
    /// @param players live seat settings for a multiplayer load, empty for local games
    LoadDialog(
        AssetStore& store,
        const InterfaceLabels& labels,
        present::surface::Frame& target,
        std::string map_name,
        int32_t kind,
        std::span<const KingdomsPlayerInfo> players = {}
    );
    LoadDialog(const LoadDialog&) = delete;
    LoadDialog& operator=(const LoadDialog&) = delete;
    /// Closes the movie and releases the controls, also on a setup error.
    ~LoadDialog();

    /// Updates the text and bar, presents the current picture and seeks the next.
    /// @param game match being prepared
    /// @param stages current percentages from map and definition loading
    void update(KingdomsGame& game, const ui::frontend::LoadStageMarks& stages);

    /// @return controls with the captions, visibility and bars of the last drawn frame
    [[nodiscard]] const formats::gui::Widget& panel() const { return panel_; }

    ui::frontend::LoadScreen screen{};
    int32_t percent{};
    /// Names the player whose list of units is still missing, null for nobody. Unset in a
    /// battle without a network.
    std::function<const char*()> waiting_name{};

  private:

    /// Resolves the dialog from its embedded movie services.
    /// @param context the frontend callback's movie owner
    static LoadDialog& dialog(void* context);
    /// Reads the panel and its nested controls in drawing order.
    /// @param name installed dialog name
    void open(const char* name);
    /// Paints the panel, captions and bar before the movie is drawn.
    void draw();

    AssetStore& store_;
    std::string map_;
    int32_t kind_;
    std::span<const KingdomsPlayerInfo> players_{};
    PictureCache pictures_{};
    formats::gui::Widget panel_{};
    std::vector<KingdomsProgress> controls_{};
    /// Red, green, blue and opacity of each control's bar.
    std::vector<std::array<int32_t, 4>> brushes_{};

    const InterfaceLabels& labels_;

    ui::frontend::TextLock text_{};
    ui::frontend::DialogHooks hooks_{};
};

} // namespace oa::kingdoms::app
