// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "settings_dialog.hpp"

#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/settings/profile.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::settings {
namespace {

// The Mods row. It is not saved: OK writes the chosen folder under
// kModFolder. kNoMod and kModFolder are the same text as
// oa::kingdoms::data::mods::none_id and folder_preference. This screen is
// shared, so it does not include that Kingdoms header.
constexpr char kModRow[] = "kingdoms.mods.row";
constexpr char kNoMod[] = "none";
constexpr char kModFolder[] = "open-annihilation.kingdoms.mod-directory";

template <class Match>
std::size_t mod_index(const KingdomsModChoices& choices, Match match) {
    std::size_t index = 0;
    const std::size_t end = choices.ids.size();
    while (index != end) {
        if (match(index))
            return index;
        ++index;
    }
    return end;
}

std::string mod_detail(const kit::PreferenceModel& model) {
    const KingdomsModChoices choices = kingdoms_mod_choices();
    std::string_view id = kNoMod;
    const auto found = model.values.find(kModRow);
    if (found != model.values.end())
        id = found->second;
    const std::size_t index =
        mod_index(choices, [&](std::size_t at) { return choices.ids[at] == id; });
    if (index == choices.ids.size())
        return {};
    return std::string(choices.details[index]);
}

/// The speech line. The language's own row chooses the words, and this says
/// which language the game's voices are in.
std::string speech_shown(const kit::PreferenceModel& /*model*/) {
    const auto hooks = kingdoms_language_hooks();
    const char* line = hooks.speech == nullptr ? nullptr : hooks.speech("");
    return line == nullptr ? "English" : std::string(line);
}

/// The mod folder a Mods row's choice stores.
///
/// @param id the row's choice
/// @return the folder; empty for No Mod and for a choice no longer listed
std::string_view mod_folder(std::string_view id) {
    const KingdomsModChoices choices = kingdoms_mod_choices();
    const std::size_t index =
        mod_index(choices, [&](std::size_t at) { return choices.ids[at] == id; });
    return index == choices.ids.size() ? std::string_view{} : choices.folders[index];
}

} // namespace

ActiveSettings active_settings(const SwitchHooks& hooks, const std::filesystem::path* profile) {
    oa::platform::preferences::Values saved;
    if (profile != nullptr)
        saved = oa::platform::preferences::load(*profile);
    const auto size = saved.find(std::string(engine_settings::key::screen_size));
    return {
        hooks.settings != nullptr ? hooks.settings->current
                                  : read_kingdoms_settings(saved, {}).current,
        size != saved.end() &&
            size->second == engine_settings::screen_size_text(engine_settings::desktop_screen_size)
    };
}

MenuDisplay display_choices(const ActiveSettings& active) {
    const engine_settings::EngineSettings& settings = active.settings;
    return {
        .frame_rate = settings.max_frame_rate,
        .scaling = settings.menu_scaling,
        .desktop = active.desktop,
        .sync = settings.vertical_sync,
        .native_density = settings.native_density,
        .framed = settings.window_frame == engine_settings::WindowFrame::always_shown,
        .interface_percent =
            engine_settings::layer_interface_percent(settings.interface_size, settings.modern_fonts)
    };
}

void SettingsDialog::open(
    kit::SizeClass size_class,
    kit::Point window,
    oa::platform::text_font::FontStack* fonts,
    const GameDetails& details,
    const OpenRequest& request,
    const SwitchHooks& hooks,
    const engine_settings::GameState& game,
    const Overlay::Devices& devices
) {
    profile_ = request.profile ? *request.profile : std::filesystem::path{};
    command_ = none;
    options_pending_ = false;
    hooks_ = &hooks;
    // A session without a profile or a shell keeps its accepted choices here.
    if (hooks.settings != nullptr || request.profile != nullptr)
        active_ = active_settings(hooks, request.profile);
    const bool picker = hooks.choose_folder != nullptr;
    fonts_.modern = fonts;
    fonts_.size_class = size_class;
    engine_settings::open_dialog(
        dialog_,
        active_.settings,
        hooks.settings ? hooks.settings->defaults : engine_settings::default_settings({}),
        engine_settings::settings_locks(game),
        "v" OA_ENGINE_VERSION,
        last_page_ == engine_settings::Page::registered ? engine_settings::Page::controls
                                                        : last_page_,
        {},
        engine_settings::highest_unit_limit,
        {},
        hooks.system_language,
        request.phone || devices.touch,
        false,
        devices.pad
    );
    dialog_.game_controls = hooks.game_controls;
    // This dialog always shows Kingdoms, which keeps its own keys: the
    // key layout card must not say the layout applies to it.
    dialog_.kingdoms_key_bindings = true;
    dialog_.library_link = hooks.read_packages != nullptr;
    if (request.files != nullptr)
        dialog_.user_folder = oa::platform::path_to_utf8(*request.files / "Kingdoms");
    // Without a stored size the window keeps its own, which the slider shows.
    const auto stops = std::ranges::find(
        dialog_.offered_screen_sizes,
        engine_settings::ScreenSize{
            static_cast<uint16_t>(window.x), static_cast<uint16_t>(window.y)
        }
    );
    window_size_shown_ = !active_.desktop &&
                         active_.settings.screen_size == engine_settings::desktop_screen_size &&
                         stops != dialog_.offered_screen_sizes.end();
    if (window_size_shown_)
        dialog_.window_screen_size = *stops;
    dialog_.drawn_fonts = &fonts_;
    engine_settings::set_dialog_size_class(dialog_, fonts_.size_class);
    using Model = kit::PreferenceModel;
    using Row = kit::PreferenceRow;
    using namespace std::literals;
    static constexpr std::array stock{"none"sv};
    static constexpr std::array no_mod{"No Mod"sv};
    static const std::array stock_rows{
        kit::preference_choice(
            "profile",
            "Rules",
            kModRow,
            "none",
            stock,
            no_mod,
            {"The game's own rules, as 4.0BB plays them."}
        ),
        kit::link<Model>("open", "Open Mods folder", mods)
    };
    const KingdomsModChoices published = kingdoms_mod_choices();
    const bool listed = !published.ids.empty();
    std::span<const Row> mod_rows = stock_rows;
    if (listed) {
        // Replace the rows. A second open of the same dialog must not keep the previous list.
        mods_ = {
            kit::preference_choice(
                "profile", "Rules", kModRow, "none", published.ids, published.names
            ),
            kit::text<Model>("about", "About", mod_detail),
            kit::link<Model>("open", "Open Mods folder", mods),
        };
        mod_rows = mods_;
    }
    static const std::array common{
        kit::link<Model>("saves", "Saves", saves),
        kit::link<Model>("screenshots", "Screenshots", screenshots),
        kit::link<Model>("recordings", "Recordings", recordings),
        kit::link<Model>("mods", "Mods", mods)
    };
    games_ = {
        kit::text<Model>(
            "playing",
            details.gog ? "Kingdoms (GOG 30BB)" : "Kingdoms",
            [](const Model&) {
                const auto status = current_games();
                for (const auto& game : status.rows)
                    if (game.playing)
                        return game.version + " · Playing";
                return std::string{};
            }
        ),
        kit::text<Model>("speech", "Speech", speech_shown),
        kit::link<Model>("open", "Open game folder", installed)
    };
    if (!details.folder.empty())
        games_.push_back(kit::link<Model>("atlas", "Atlas of Darien", atlas));
    const auto line = [&](const char* id, std::string_view label) {
        games_.push_back(kit::text<Model>(id, label, [](const Model&) { return std::string{}; }));
    };
    const bool locked = request.during_match || request.command_line_chose;
    if (locked)
        line(
            "locked",
            request.during_match ? "Locked during a game. Switch games from the main menu."
                                 : "Locked by command line"
        );
    else if (picker)
        games_.push_back(kit::link<Model>("change", "Change Kingdoms folder…", change));
    if (!details.folder.empty()) {
        line("folder", details.folder);
        line(
            "expansion",
            details.expansion ? "The Iron Plague: installed" : "The Iron Plague: not installed"
        );
    }
    if (request.may_switch(GameShown::totala) == SwitchRefusal::none)
        games_.push_back(kit::link<Model>("play", "Play Total Annihilation", play));
    if (!request.both_installed) {
        line("other", "Total Annihilation: not set up");
        if (!locked && picker)
            games_.push_back(
                kit::link<Model>("locate", request.phone ? "Set up…" : "Locate…", change_ta)
            );
    }
    if (!details.other.empty()) {
        games_.push_back(kit::text<Model>("ta", "Total Annihilation", [](const Model&) {
            return current_games().rows[0].version;
        }));
        line("ta-folder", details.other);
        games_.push_back(kit::link<Model>("ta-open", "Open TA folder", other));
        if (!locked && picker)
            games_.push_back(kit::link<Model>("ta-change", "Change TA folder…", change_ta));
    }
    games_.push_back(kit::link<Model>("library", "Manage games in Library", library));
    const auto page = [&](const char* id, const char* title, std::span<const Row> rows) {
        engine_settings::RegisteredPage section;
        section.id = id;
        section.title = title;
        section.owner = "Kingdoms";
        section.rows = rows.data();
        section.row_count = rows.size();
        section.state = this;
        section.act = [](void* owner, kit::ActionId command) {
            auto& self = *static_cast<SettingsDialog*>(owner);
            self.command_ = static_cast<Command>(command);
            self.library_tab_ = library::Tab::games;
        };
        return section;
    };
    const std::array pages{
        page("games", "Games", games_),
        page("mods", "Mods", mod_rows),
        page("common", "Common Tweaks", common)
    };
    // The Mods row is the one choice these pages hold.
    oa::platform::preferences::Values values;
    const KingdomsModChoices chosen_mods = kingdoms_mod_choices();
    std::string selected{kNoMod};
    const auto saved = profile_.empty() ? values : oa::platform::preferences::load(profile_);
    if (const auto stored = saved.find(kModFolder); stored != saved.end()) {
        const std::size_t index = mod_index(chosen_mods, [&](std::size_t at) {
            return !chosen_mods.folders[at].empty() && chosen_mods.folders[at] == stored->second;
        });
        if (index != chosen_mods.ids.size())
            selected = std::string(chosen_mods.ids[index]);
    }
    values[kModRow] = std::move(selected);
    engine_settings::set_registered_pages(dialog_, pages, values);
    if (last_page_ == engine_settings::Page::registered) {
        dialog_.page = last_page_;
        dialog_.registered_page = last_registered_;
        dialog_.nav_part = engine_settings::registered_nav_control(last_registered_);
        dialog_.focused = dialog_.nav_part;
    }
}

kit::Point SettingsDialog::resize(kit::SizeClass size_class) {
    if (fonts_.size_class != size_class) {
        fonts_.size_class = size_class;
        engine_settings::set_dialog_size_class(dialog_, size_class);
    }
    const auto& size = kit::metrics_of(size_class);
    return {size.dialog_width, size.dialog_height};
}

int32_t SettingsDialog::interface_percent() const {
    return engine_settings::layer_interface_percent(
        dialog_.chosen.interface_size, dialog_.chosen.modern_fonts
    );
}

kit::DisplayList SettingsDialog::layout() const {
    return engine_settings::geometry::dialog_list(dialog_, &fonts_);
}

void SettingsDialog::draw(const kit::Canvas& canvas, const kit::DisplayList& list) const {
    kit::paint(canvas, list);
}

bool SettingsDialog::finish(engine_settings::DialogAction action) {
    using Action = engine_settings::DialogAction;
    using Folder = engine_settings::FolderButton;
    last_page_ = dialog_.page;
    last_registered_ = dialog_.registered_page;
    redraw_ = redraw_ || action != Action::none;
    switch (action) {
    case Action::accepted:
        accept();
        return true;
    case Action::cancelled:
        return true;
    case Action::open_folder:
        command_ = dialog_.folder_to_open == Folder::saves         ? saves
                   : dialog_.folder_to_open == Folder::screenshots ? screenshots
                                                                   : mods;
        return false;
    case Action::open_library:
        command_ = library;
        library_tab_ = dialog_.library_tab == engine_settings::LibraryTab::keys ? library::Tab::keys
                       : dialog_.library_tab == engine_settings::LibraryTab::registries
                           ? library::Tab::registries
                           : library::Tab::languages;
        return false;
    case Action::edit_keys:
        command_ = key_bindings;
        return false;
    default:
        return false;
    }
}

void SettingsDialog::accept() {
    namespace prefs = oa::platform::preferences;
    const auto before = active_.settings;
    active_.settings = dialog_.chosen;
    const auto& chosen = active_.settings;
    // Desktop is also the size in effect while none is stored, when the
    // slider shows the window's own. Moving it to Desktop is still a choice.
    const bool moved = chosen.screen_size != before.screen_size ||
                       (window_size_shown_ && !dialog_.window_screen_size);
    active_.desktop = chosen.screen_size == engine_settings::desktop_screen_size &&
                      (active_.desktop || (moved && !dialog_.restored));
    if (hooks_->accept_settings)
        hooks_->accept_settings(hooks_->context, chosen, dialog_.restored);
    const auto writes = engine_settings::registered_writes(dialog_);
    if (!profile_.empty() && (active_.desktop || !writes.empty())) {
        auto saved = prefs::load(profile_);
        if (active_.desktop)
            saved[std::string(engine_settings::key::screen_size)] =
                engine_settings::screen_size_text(chosen.screen_size);
        for (const auto& write : writes) {
            const std::string_view folder = mod_folder(write.value);
            if (folder.empty())
                saved.erase(kModFolder);
            else
                saved[kModFolder] = folder;
        }
        prefs::save(profile_, saved);
    }
    if (chosen.language != before.language)
        command_ = language_changed;
    options_pending_ = dialog_.game_controls;
}

bool SettingsDialog::key(kit::Key key) {
    return finish(engine_settings::dialog_key(dialog_, key));
}

bool SettingsDialog::wheel(int x, int y, float notches) {
    return finish(engine_settings::dialog_wheel(dialog_, x, y, notches));
}

bool SettingsDialog::pointer(library::PointerKind kind, int x, int y) {
    if (kind == library::PointerKind::down)
        return finish(engine_settings::dialog_pointer_down(dialog_, x, y));
    if (kind == library::PointerKind::up)
        return finish(engine_settings::dialog_pointer_up(dialog_, x, y));
    return finish(engine_settings::dialog_pointer_move(dialog_, x, y));
}

} // namespace oa::ui::settings
