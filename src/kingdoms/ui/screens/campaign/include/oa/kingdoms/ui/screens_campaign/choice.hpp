// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Player names and available books on the campaign dialog.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::data::languages {
struct TranslationTable;
}

namespace oa::kingdoms::ui::gui {
class ToolkitAccess;
}

namespace oa::kingdoms::ui::screens_campaign {

enum class ChoiceResult { stay, cancel, accept };

/// The longest name in bytes. The original's box counts none and stops at the width of its
/// field, which is full long before this.
inline constexpr int32_t campaign_name_limit = 64;

/// A campaign's identity stays with its caption as the list is sorted and scrolled.
struct CampaignRow {
    std::string file{};
    std::string title{};
    std::string control{};
};

/// Keeps the profile list across visits and owns the controls used by the profile handler.
class Choice {
  public:

    /// Opens the two lists with the active name and book selected when available. The name's
    /// field is empty, or holds the active name when that is not the list's first: only a
    /// change of the selection writes there.
    ///
    /// @param[in,out] root campaign dialog from the installation
    /// @param installed whether the expansion can be played
    /// @param current player to select
    /// @param selection initial campaign row
    /// @param words language catalogue kept by the book while the dialog is open,
    ///              required for the delete confirmation
    void open(
        oa::formats::gui::Widget& root,
        bool installed,
        std::string_view current,
        int32_t selection,
        const data::languages::TranslationTable* words = nullptr
    );

    /// Selects an installed book by filename or remembered caption.
    /// @param name campaign file or caption
    /// @return its row, or -1 when absent
    [[nodiscard]] int32_t campaign_index(std::string_view name) const;

    /// Routes the keyboard on a press, even when the button cannot activate.
    /// @param name control under the pointer
    void press(std::string_view name);

    /// Handles a control activation, including a double click on a list row.
    ///
    /// @param[in,out] root open dialog
    /// @param name activated control
    /// @param twice true for a double click
    /// @return whether to keep the dialog open, cancel or enter the book
    ChoiceResult click(oa::formats::gui::Widget& root, std::string_view name, bool twice);

    /// Edits the name, chooses in the list that has the keyboard, or passes the keyboard on with Tab.
    ///
    /// @param[in,out] root open dialog
    /// @param code character or navigation key
    /// @param held modifier keys held with a caret key in the name
    void key(oa::formats::gui::Widget& root, int32_t code, gui::LineModifiers held = {});

    /// Takes the answer to the question in `confirmation`.
    ///
    /// @param[in,out] root open dialog
    /// @param remove true takes the player off the list and clears the name
    void answer(oa::formats::gui::Widget& root, bool remove);

    /// @return the player selected in the list, whom Delete asks about; empty without one
    [[nodiscard]] std::string selected() const;

    std::vector<std::string> profiles{}; ///< Names in the order of the alphabet.
    std::string player{};                ///< The text in the name's field.
    std::string accepted{};              ///< The player whose book OK opened.
    /// Measures the name in its control's font. Without it only the length limit holds it.
    gui::panel::TextMeasure text_width{};
    std::string confirmation{}; ///< The open question, which holds every other input back.
    std::vector<CampaignRow> campaigns{
        {"book of darien.tdf", "Book of Darien", "BookOfDarien"},
        {"the iron plague.tdf", "The Iron Plague", "IronPlague"}
    };
    std::string file{}; ///< Selected campaign file, independent of its displayed caption.
    bool iron{};
    bool to_menu{}; ///< Cancel with no active profile also closes the book.

  private:

    /// Binds the dialog's controls to the player handler.
    /// @return services valid during this control notification
    frontend::profiles::PlayerHooks services();
    /// Updates visible rows, the edit and the button states.
    /// @param[in,out] root open dialog and its control templates
    void refresh(oa::formats::gui::Widget& root);

    /// Changes the selected campaign and keeps its row in view.
    /// @param[in,out] root open dialog
    /// @param index pressed campaign row
    void select_campaign(oa::formats::gui::Widget& root, int32_t index);

    /// @return whether Darien is the only book, beside the row of the missing Iron Plague
    [[nodiscard]] bool one_book() const;

    /// Passes the keyboard from the name to the campaigns, the players and round again.
    /// With one book there is nothing to choose among the campaigns, so they are passed over.
    /// @param back true with Shift held, which goes round the other way
    void next_focus(bool back);

    /// Writes a name from the list into the field, with the caret at its end.
    /// @param name the whole name, of which the field shows what fits
    void write_name(std::string_view name);
    /// Handles text entry, selection and the caret using the single-line edit.
    void edit_key(int32_t code, gui::LineModifiers held);

    formats::gui::Widget field_{}; ///< The name's control, for its width and font.
    std::string written_{};        ///< The whole name in the field since a row wrote it there.
    KingdomsDialog dialog_{};
    KingdomsSingleEdit edit_{};
    KingdomsButton ok_{};
    KingdomsListBox players_{};
    KingdomsListBox books_{};
    KingdomsStatic player_label_{};
    KingdomsStatic book_label_{};
    KingdomsUi ui_{};
    frontend::profiles::PlayerProfile profile_{};
    const data::languages::TranslationTable* words_{};
    std::string_view sender_{};
    bool installed_{};
    enum class Focus { edit, players, campaigns, ok };
    Focus focus_{Focus::edit};
    /// Ticks each bar has been held for. A release of the track leaves them.
    int32_t player_bar_ticks_{};
    int32_t campaign_bar_ticks_{};

    friend class ListPointer;
    std::size_t fixed_control_count_{};
};

/// Positions the thumb over the visible portion of the list, disabling it when every row fits.
/// @param[in,out] list loaded control with its range of visible rows
void layout_list_slider(oa::formats::gui::Widget& list);

/// Retains capture while the pointer moves outside a list or its visible rows change.
class ListPointer {
  public:

    enum class Action { press, move, release, pulse };

    /// Dispatches pointer input to one of the chooser lists or the game information list.
    /// @param[in,out] root installed controls including the list and its slider
    /// @param[in,out] choice chooser holding player and book selections
    /// @param[in,out] rows list in the game information panel
    /// @param action pointer event
    /// @param x screen position
    /// @param y screen position
    /// @return true for an event taken by a list
    bool handle(
        oa::formats::gui::Widget& root,
        Choice& choice,
        KingdomsListBox& rows,
        Action action,
        int32_t x,
        int32_t y
    );

    /// Activated chooser row for the menu's click and double click routing.
    std::string row{};

    /// Sound file of the arrow the last event pressed, empty for none.
    std::string sound{};

  private:

    /// Shares the track and button records with the initial layout and refresh.
    /// @param[in,out] list control whose slider is being positioned
    friend void layout_list_slider(oa::formats::gui::Widget& list);

    /// Binds one track and its buttons for layout or a new press.
    /// @param slider slider within the selected list
    /// @param access resolves this pointer's controls and names
    /// @return true if the thumb has room to move between the arrows
    bool bind_slider(oa::formats::gui::Widget& slider, const gui::ToolkitAccess& access);

    std::string_view list_name_{};
    std::string_view part_{};
    KingdomsUiBlock desktop_{};
    KingdomsSlider slider_{};
    KingdomsSButton buttons_[3]{};
    oa_ref32 children_[3]{};
    char names_[3][10]{"incbutton", "decbutton", "sbutton"};
    /// The sounds of each button's three moments, counted from one. Zero is no sound.
    int32_t sounds_[3][3]{};
    gui::WindowMessage message_{};
};

} // namespace oa::kingdoms::ui::screens_campaign
