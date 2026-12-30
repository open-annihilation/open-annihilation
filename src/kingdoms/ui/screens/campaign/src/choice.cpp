// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The name edit, lists and delete confirmation on PlayerCampaignDialogue.
#include "oa/kingdoms/ui/screens_campaign/choice.hpp"

#include "controls.hpp"
#include "oa/base/text.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/frontend/player_folders.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <utility>

namespace oa::kingdoms::ui::screens_campaign {
namespace {
using oa::formats::gui::Widget;
using oa::formats::gui::Kind;
namespace profiles_ui = frontend::profiles;
constexpr std::string_view missing_book = "The Iron Plague (not installed)";
constexpr int32_t normal = 1;

enum Label : oa_ref32 { no_text, player_text, campaign_text, edit_slot };

constexpr int32_t home = 0x4000004a;
constexpr int32_t end = 0x4000004d;
constexpr int32_t page_up = 0x4000004b;
constexpr int32_t page_down = 0x4000004e;
constexpr int32_t up = 0x40000052;
constexpr int32_t down = 0x40000051;
constexpr int32_t left = 0x40000050;
constexpr int32_t right = 0x4000004f;

/// Writes a length-prefixed string used by the menu.
void set(oa::formats::gui::TextSpan& field, std::string_view value) {
    field.text = value;
    field.length = static_cast<int32_t>(field.text.size());
}

/// Shows the ordinary caption of a row or the characters in the edit.
void caption(Widget& label, std::string_view value) {
    label.kind = Kind::static_widget;
    label.state = normal;
    if (label.texts.size() <= normal)
        label.texts.resize(normal + 1);
    set(label.texts[normal].text, value);
}

/// Builds a visible row from the file's group and label, retaining its font and position.
void row(
    Widget& root,
    const Widget& model,
    int32_t index,
    std::string_view name,
    std::string_view value,
    bool selected,
    bool available
) {
    Widget label = model;
    const auto y = int64_t(label.y) + int64_t(index) * label.height;
    if (y > std::numeric_limits<int32_t>::max() || y < std::numeric_limits<int32_t>::min())
        return;
    label.y = static_cast<int32_t>(y);
    label.selection = selected;
    label.hittable = 1;
    label.enabled = available;
    label.active = 1;
    set(label.name, name);
    caption(label, value);
    label.texts[normal].alignment = 1;
    if (!available) {
        set(label.help.text, "The Iron Plague is not installed.");
        constexpr int32_t wrap = 16;
        label.texts[normal].alignment |= wrap;
        label.height = static_cast<int32_t>(
            std::min<int64_t>(int64_t(label.height) * 2, std::numeric_limits<int32_t>::max())
        );
    }
    root.children.push_back(std::move(label));
}

/// The base game supplies a full-width name list. Split its row and slider templates
/// into the same columns as the combined dialog so it can show the unavailable book.
void split_names(Widget& root) {
    auto* names = find_control(root, "PlayerList");
    if (!names)
        return;
    constexpr int32_t column_width = 180;
    constexpr int32_t player_arrow = 290;
    constexpr int32_t book_arrow = 482;
    constexpr int32_t campaign_x = 327;
    constexpr int32_t indent = 6;
    constexpr int32_t player_row = 170;
    constexpr int32_t book_row = 165;
    constexpr int32_t padding = 15;
    const auto place = [&](Widget& list, int32_t arrow, int32_t width) {
        list.width = column_width;
        if (auto* bar = find_control(list, "slider")) {
            for (auto& item : bar->children)
                item.x =
                    static_cast<int32_t>(uint32_t(item.x) - uint32_t(bar->x) + uint32_t(arrow));
            bar->x = arrow;
        }
        if (auto* group = find_control(list, "ListNameTemplate")) {
            group->x = list.x;
            group->width = width;
            if (auto* text = find_control(*group, "PlayerName")) {
                text->x = static_cast<int32_t>(uint32_t(group->x) + indent);
                text->width = width - padding;
            }
        }
    };
    place(*names, player_arrow, player_row);
    Widget books = *names;
    books.x = campaign_x;
    place(books, book_arrow, book_row);
    set(books.name, "CampaignList");
    if (auto* group = find_control(books, "ListNameTemplate")) {
        set(group->name, "ListCampaignTemplate");
        if (auto* text = find_control(*group, "PlayerName"))
            set(text->name, "CampaignName");
    }
    root.children.push_back(std::move(books));
}

/// Lays out complete rows only. A row touching the lower edge starts the next page.
void viewport(Widget& list, KingdomsListBox& box, int32_t height) {
    const auto capacity =
        std::min(oa::formats::gui::limit::children, (std::max(1, list.height) - 1) / height);
    const int32_t count = box.item_count;
    const int32_t first = box.first_visible;
    const auto visible = std::min(count, capacity);
    list.hittable = 1;
    list.item_count = count;
    list.selection = box.selection;
    box.first_visible = list.first_row = std::clamp(first, 0, count - visible);
    box.last_visible = list.last_row = list.first_row + visible - 1;
    layout_list_slider(list);
}

/// Returns the dialog that owns this click.
Choice& owner(void* context) {
    return *static_cast<Choice*>(context);
}

} // namespace

profiles_ui::PlayerHooks Choice::services() {
    profiles_ui::PlayerHooks h;
    h.context = h.interface.context = h.windows.context = this;
    h.windows.window = [](void* context, oa_ref32) -> KingdomsWindow& {
        auto& self = owner(context);
        return self.sender_ == "PlayerList" ? self.players_.window : self.dialog_;
    };
    h.windows.named = [](void* context, const KingdomsWindow&, const char* name) {
        return owner(context).sender_ == name;
    };
    h.windows.find = [](
                         void* context, KingdomsWindow& parent, const char* name, const char*
                     ) -> KingdomsWindow* {
        auto& self = owner(context);
        const std::string_view id(name);
        if (&parent == &self.players_.window && id == "PlayerName")
            return &self.player_label_;
        if (&parent == &self.books_.window && id == "CampaignName")
            return &self.book_label_;
        if (id == "PlayerEditName")
            return &self.edit_.window;
        if (id == "PlayerList")
            return &self.players_.window;
        if (id == "CampaignList")
            return &self.books_.window;
        if (id == "OK")
            return &self.ok_;
        return nullptr;
    };
    h.windows.is_type = [](void* context, const KingdomsWindow& w, int32_t kind) {
        auto& self = owner(context);
        if (&w == &self.edit_.window)
            return kind == OA_KINGDOMS_WIDGET_SINGLE_EDIT;
        if (&w == &self.ok_)
            return kind == OA_KINGDOMS_WIDGET_BUTTON;
        if (&w == &self.players_.window || &w == &self.books_.window)
            return kind == OA_KINGDOMS_WIDGET_LIST_BOX;
        return false;
    };
    h.windows.panel = [](void*, const char*, const char*) -> KingdomsWindow* { return nullptr; };
    h.windows.main_menu = [](void* context, const char*, int32_t) {
        owner(context).to_menu = true;
    };
    h.windows.characters = [](void* context, oa_ref32) { return owner(context).player.c_str(); };
    h.item = [](void*, KingdomsListBox& list, int32_t index) {
        return index >= 0 && index < list.item_count ? &list.window : nullptr;
    };
    h.interface.acquire = [](void* context) -> KingdomsUi& { return owner(context).ui_; };
    h.interface.release = [](void*) {};
    h.label = [](void* context, KingdomsUi&, oa_ref32 slot, int32_t) {
        auto& self = owner(context);
        if (slot == player_text)
            return self.profiles[static_cast<size_t>(self.players_.selection)];
        return self.campaigns[static_cast<size_t>(self.books_.selection)].title;
    };
    h.set_text = [](void* context, KingdomsSingleEdit&, const char* name) {
        owner(context).write_name(name);
    };
    h.set_state = [](void*, KingdomsButton& w, int32_t state) { w.state_index = state; };
    if (words_)
        h.message = [](void* context, const char* key) {
            return data::languages::translate(owner(context).words_, key);
        };
    h.confirm = [](void* context, const char* question, int32_t, profiles_ui::DeleteAction) {
        owner(context).confirmation = question;
    };
    h.submit = [](void* context, KingdomsWindow&, const char* name, const char*) -> uint8_t {
        auto& self = owner(context);
        // A folder's name does not end in spaces or full stops.
        // A row's name too wide for the field is still that player's.
        const bool whole = self.sender_ == "PlayerList" || self.written_.empty();
        std::string accepted(whole ? name : self.written_);
        accepted.resize(accepted.find_last_not_of(" .") + 1);
        if (!frontend::players::valid_name(accepted) || self.file.empty())
            return 0;
        self.accepted = std::move(accepted);
        frontend::players::add_name(self.profiles, self.accepted);
        return 1;
    };
    return h;
}

void Choice::open(
    Widget& root,
    bool installed,
    std::string_view current,
    int32_t selection,
    const data::languages::TranslationTable* words
) {
    words_ = words;
    if (!find_control(root, "CampaignList"))
        split_names(root);
    fixed_control_count_ = root.children.size();
    installed_ = installed;
    if (const auto* edit = find_control(root, "PlayerEditName"))
        field_ = *edit;
    write_name({});
    accepted.clear();
    confirmation.clear();
    focus_ = Focus::edit;
    player_bar_ticks_ = campaign_bar_ticks_ = 0;
    to_menu = false;
    profile_.name.length = static_cast<uint32_t>(current.size());
    dialog_ = {};
    players_ = {};
    books_ = {};
    player_label_.text_begin = player_text;
    if (!current.empty()) {
        frontend::players::add_name(profiles, current);
        const auto found = std::find_if(profiles.begin(), profiles.end(), [&](const auto& name) {
            return oa::base::text::iequals(std::string_view(name), current);
        });
        players_.selection = static_cast<int32_t>(found - profiles.begin());
        players_.first_visible = players_.selection;
        if (players_.selection != 0)
            write_name(selected());
    }
    for (auto* name : {"ListNameTemplate", "ListCampaignTemplate"}) {
        if (auto* group = find_control(root, name)) {
            group->close_byte = 1;
            group->hittable = 0;
        }
    }
    books_.item_count = static_cast<int32_t>(campaigns.size());
    if (selection >= 0 && selection < books_.item_count &&
        (installed || campaigns[static_cast<size_t>(selection)].control != "IronPlague"))
        books_.selection = selection;
    books_.first_visible = books_.selection;
    book_label_.text_begin = campaign_text;
    refresh(root);
}

void Choice::refresh(Widget& root) {
    root.children.resize(fixed_control_count_);
    edit_.text.length = static_cast<uint32_t>(player.size());
    edit_.text.characters = player.empty() ? no_text : player_text;
    players_.item_count = static_cast<int32_t>(profiles.size());
    const auto selected = static_cast<size_t>(books_.selection);
    file = selected < campaigns.size() ? campaigns[selected].file : "";
    iron = file == "the iron plague.tdf";
    profiles_ui::ui_rename_player(dialog_, services());
    if (auto* ok = find_control(root, "OK"))
        ok->state = ok_.state_index;
    if (auto* edit = find_control(root, "PlayerEditName")) {
        set(edit->edit_text, player);
        edit->caret = edit_.caret;
        edit->selection_start = edit_.selection_start;
        edit->selection_end = edit_.selection_end;
        edit->hittable = 1;
        caption(*edit, player);
        edit->kind = Kind::single_edit;
    }
    if (auto* help = find_control(root, "HelpText"))
        caption(*help, {});
    if (auto* list = find_control(root, "CampaignList")) {
        if (auto* label = find_control(*list, "CampaignName"); label && label->height > 0) {
            const Widget model = *label;
            viewport(*list, books_, model.height);
            for (int32_t i = books_.first_visible; i <= books_.last_visible; ++i) {
                const auto& entry = campaigns[static_cast<size_t>(i)];
                const bool available = installed_ || entry.control != "IronPlague";
                const auto* title = available ? entry.title.c_str() : missing_book.data();
                row(root,
                    model,
                    i - books_.first_visible,
                    entry.control,
                    !available && words_ ? data::languages::translate(words_, title) : title,
                    books_.selection == i,
                    available);
            }
        }
    }
    auto* names = find_control(root, "PlayerList");
    auto* group = find_control(root, "ListNameTemplate");
    if (!names || !group)
        return;
    auto* label = find_control(*group, "PlayerName");
    if (!label || label->height <= 0)
        return;
    const Widget model = *label;
    viewport(*names, players_, model.height);
    for (int32_t index = players_.first_visible; index <= players_.last_visible; ++index) {
        row(root,
            model,
            index - players_.first_visible,
            "PlayerName" + std::to_string(index),
            profiles[static_cast<size_t>(index)],
            index == players_.selection,
            true);
    }
}

int32_t Choice::campaign_index(std::string_view name) const {
    if (name.empty())
        return -1;
    for (size_t i = 0; i < campaigns.size(); ++i)
        if (oa::base::text::iequals(campaigns[i].file, name))
            return static_cast<int32_t>(i);
    for (size_t i = 0; i < campaigns.size(); ++i) {
        const auto& book = campaigns[i];
        if (oa::base::text::iequals(book.title, name) ||
            (book.control == "BookOfDarien" && oa::base::text::iequals(name, "Book of Darien")) ||
            (book.control == "IronPlague" && oa::base::text::iequals(name, "The Iron Plague")))
            return static_cast<int32_t>(i);
    }
    return -1;
}

void Choice::select_campaign(Widget& root, int32_t index) {
    books_.selection = index;
    if (index < books_.first_visible)
        books_.first_visible = index;
    else if (index > books_.last_visible)
        books_.first_visible += index - books_.last_visible;
    refresh(root);
}

void Choice::press(std::string_view name) {
    if (name == "OK" && ok_.state_index == gui::toolkit_ops::face::disabled)
        focus_ = Focus::ok;
    else if (name == "PlayerEditName")
        focus_ = Focus::edit;
}

ChoiceResult Choice::click(Widget& root, std::string_view name, bool twice) {
    if (!confirmation.empty())
        return ChoiceResult::stay;
    dialog_.close = 0;
    const auto book = std::find_if(campaigns.begin(), campaigns.end(), [&](const auto& entry) {
        return entry.control == name;
    });
    if (book != campaigns.end()) {
        if (!installed_ && book->control == "IronPlague")
            return ChoiceResult::stay;
        select_campaign(root, static_cast<int32_t>(book - campaigns.begin()));
        if (!twice)
            return ChoiceResult::stay;
        name = "CampaignList";
    } else if (name.starts_with("PlayerName") && name != "PlayerName") {
        const auto* label = find_control(root, name);
        if (!label || label->texts.size() <= normal)
            return ChoiceResult::stay;
        const auto found = std::find_if(profiles.begin(), profiles.end(), [&](const auto& value) {
            return value == label->texts[normal].text.text;
        });
        if (found == profiles.end())
            return ChoiceResult::stay;
        const auto index = static_cast<int32_t>(found - profiles.begin());
        // Only a change of the selection writes a name over what was typed.
        if (index == players_.selection && !twice)
            return ChoiceResult::stay;
        players_.selection = index;
        name = "PlayerList";
    } else if (name == "PlayerEditName") {
        // The caret stays where it was, as in the original.
        press(name);
        refresh(root);
        return ChoiceResult::stay;
    }
    constexpr uint32_t double_click = 2;
    constexpr uint32_t single_click = 1;
    sender_ = name;
    profiles_ui::ui_handle_player_profile_clicks(
        dialog_, {{twice ? double_click : single_click, 1}, 0}, profile_, services()
    );
    sender_ = {};
    if (dialog_.close)
        return name == "Cancel" ? ChoiceResult::cancel : ChoiceResult::accept;
    refresh(root);
    return ChoiceResult::stay;
}

std::string Choice::selected() const {
    const auto index = static_cast<size_t>(players_.selection);
    return players_.selection >= 0 && index < profiles.size() ? profiles[index] : std::string{};
}

void Choice::answer(Widget& root, bool remove) {
    if (remove && !selected().empty()) {
        profiles.erase(profiles.begin() + players_.selection);
        players_.selection = 0;
        write_name({});
    }
    confirmation.clear();
    refresh(root);
}

void Choice::write_name(std::string_view name) {
    player = gui::panel::shortened_line(field_, std::string(name), text_width);
    written_ = name;
    edit_.selection_start = edit_.selection_end = edit_.caret = static_cast<int32_t>(player.size());
}

void Choice::edit_key(int32_t code, gui::LineModifiers held) {
    constexpr auto keys = gui::toolkit_rules::keys();
    gui::WindowMessage message{gui::window_codes().key_down, code};
    if (code == home || code == end)
        message.key = code == home ? keys.home : keys.end;
    else if (code == left || code == right)
        message.key = code == left ? keys.left : keys.right;
    else if (code == 0x7f)
        message.key = keys.del;
    else if (code != keys.backspace && (code < ' ' || code > '~') && !gui::is_letter_key(code))
        return;

    // The name and the terminating byte stay in place throughout the edit.
    gui::ToolkitStore store{};
    store.context = this;
    store.bytes = [](void* context, oa_ref32 ref) {
        auto& self = owner(context);
        return ref == player_text ? reinterpret_cast<uint8_t*>(self.player.data())
                                  : reinterpret_cast<uint8_t*>(&self.edit_);
    };
    store.reference_of = [](void* context, const void* pointer) -> oa_ref32 {
        return pointer == &owner(context).edit_ ? edit_slot : player_text;
    };
    edit_.length_limit = campaign_name_limit;
    edit_.text.characters = player_text;
    edit_.text_length = edit_.visible_end = static_cast<int32_t>(player.size());
    player.resize(std::max(player.size(), static_cast<size_t>(campaign_name_limit)) + 1);
    std::function<bool(const std::string&)> fits;
    if (text_width)
        fits = [this](const std::string& text) {
            return gui::panel::line_room(field_, text, text_width) >= 0;
        };
    if (gui::edit_line_key(edit_, message, store, held, fits))
        written_.clear();
    player.resize(static_cast<size_t>(edit_.text_length));
}

bool Choice::one_book() const {
    return !installed_ && campaigns.back().control == "IronPlague";
}

void Choice::next_focus(bool back) {
    switch (focus_) {
    case Focus::ok:
        focus_ = back ? Focus::players : Focus::edit;
        break;
    case Focus::edit:
        focus_ = back || one_book() ? Focus::players : Focus::campaigns;
        break;
    case Focus::campaigns:
        focus_ = back ? Focus::edit : Focus::players;
        break;
    case Focus::players:
        focus_ = back && !one_book() ? Focus::campaigns : Focus::edit;
        break;
    }
}

void Choice::key(Widget& root, int32_t code, gui::LineModifiers held) {
    if (!confirmation.empty())
        return;
    if (code == gui::toolkit_rules::keys().tab) {
        next_focus(held.shift);
        return;
    }
    if (focus_ == Focus::ok)
        return;
    const bool list_end = focus_ != Focus::edit && (code == home || code == end);
    if (code == up || code == down || code == page_up || code == page_down || list_end) {
        if (focus_ == Focus::edit)
            return;
        auto& box = focus_ == Focus::players ? players_ : books_;
        if (!box.item_count || (focus_ == Focus::campaigns && one_book()))
            return;
        constexpr auto keys = gui::toolkit_rules::keys();
        const auto key = code == up        ? keys.up
                         : code == down    ? keys.down
                         : code == home    ? keys.home
                         : code == end     ? keys.end
                         : code == page_up ? keys.page_up
                                           : keys.page_down;
        const gui::WindowMessage message{gui::window_codes().key_down, key};
        gui::ListSelectHooks hooks{};

        struct Page {
            int32_t span;
            bool changed;
        } page{box.last_visible - box.first_visible, false};

        hooks.context = &page;
        hooks.layout_slider = [](void* context, KingdomsListBox& list) {
            list.last_visible = list.first_visible + static_cast<Page*>(context)->span;
        };
        hooks.notice_selection = [](void* context, KingdomsListBox&) {
            static_cast<Page*>(context)->changed = true;
        };
        hooks.choose = [](void* context, KingdomsListBox& list, int32_t index) {
            static_cast<Page*>(context)->changed = index != list.selection;
            if (index < list.first_visible)
                list.first_visible = index;
            if (index > list.last_visible)
                list.first_visible += index - list.last_visible;
            list.selection = index;
        };
        if (!gui::list_box_on_key(box, &message, hooks, {}) || !page.changed)
            return;
        if (focus_ == Focus::players) {
            write_name(profiles[static_cast<size_t>(box.selection)]);
        }
    } else if (focus_ == Focus::edit) {
        edit_key(code, held);
    }
    refresh(root);
}

} // namespace oa::kingdoms::ui::screens_campaign
