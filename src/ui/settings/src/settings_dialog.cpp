// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "settings_dialog.hpp"

#include "oa/ui/kit/components.hpp"
#include "oa/data/languages.hpp"
#include "oa/platform/preferences.hpp"

#include <array>
#include <charconv>
#include <cstring>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::settings {
namespace {

// The menu presents these rows alongside its own window and folder settings.
// The shell owns their saved keys and the active game's sound format.
constexpr char kRenderer[] = "session.renderer";
constexpr char kShowKeys[] = "session.keys";
constexpr char kEffects[] = "session.effects";
constexpr char kVolume[] = "session.volume";
constexpr char kMusic[] = "session.music";
constexpr char kLeftOrders[] = "session.left-click-orders";
constexpr char kSpeech[] = "session.speech";
// The Mods row. It is not saved: OK writes the chosen folder under
// kModFolder and drops this key. kNoMod and kModFolder are the same text as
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

struct KingdomsLanguageRows {
    std::array<std::array<char, 16>, 5> tags{};
    std::array<std::array<char, 48>, 5> names{};
    std::size_t count{0};
};

const KingdomsLanguageRows& kingdoms_language_rows() {
    static const KingdomsLanguageRows rows = [] {
        KingdomsLanguageRows made{};
        for (const oa::data::languages::Language* language :
             oa::data::languages::known_languages()) {
            if (language == nullptr || !oa::data::languages::game_font_language(*language) ||
                made.count >= 5)
                continue;
            const auto copy = [](auto& dest, std::string_view text) {
                const std::size_t count =
                    text.size() < dest.size() - 1 ? text.size() : dest.size() - 1;
                if (count != 0)
                    std::memcpy(dest.data(), text.data(), count);
                dest[count] = '\0';
            };
            copy(made.tags[made.count], language->tag);
            copy(made.names[made.count], language->endonym);
            ++made.count;
        }
        return made;
    }();
    return rows;
}

const std::array<std::string_view, 6>& kingdoms_language_ids() {
    static const std::array<std::string_view, 6> ids = [] {
        std::array<std::string_view, 6> made{"system", "en", "de", "es", "fr", "it"};
        const KingdomsLanguageRows& rows = kingdoms_language_rows();
        for (std::size_t index = 0; index < rows.count && index + 1 < made.size(); ++index)
            made[index + 1] = rows.tags[index].data();
        return made;
    }();
    return ids;
}

const std::array<std::string_view, 6>& kingdoms_language_names() {
    static const std::array<std::string_view, 6> names = [] {
        std::array<std::string_view, 6> made{
            "System default", "English", "Deutsch", "Español", "Français", "Italiano"
        };
        const KingdomsLanguageRows& rows = kingdoms_language_rows();
        for (std::size_t index = 0; index < rows.count && index + 1 < made.size(); ++index)
            made[index + 1] = rows.names[index].data();
        return made;
    }();
    return names;
}

std::string speech_shown(const kit::PreferenceModel& model) {
    const auto found = model.values.find(std::string(engine_settings::key::language));
    const char* choice =
        found == model.values.end() || found->second.empty() ? "system" : found->second.c_str();
    const auto hooks = kingdoms_language_hooks();
    if (hooks.speech == nullptr)
        return "English";
    const char* line = hooks.speech(choice);
    return line == nullptr ? "English" : std::string(line);
}

void apply_choice(
    engine_settings::EngineSettings& chosen, const engine_settings::RegisteredWrite& write
) {
    if (write.key == kRenderer) {
        if (auto renderer = engine_settings::renderer_from_text(write.value))
            chosen.set_renderer(*renderer);
    } else if (write.key == kShowKeys)
        chosen.show_keys_on_buttons = write.value == "1";
    else if (write.key == kMusic)
        chosen.music_enabled = write.value == "1";
    else if (write.key == kLeftOrders)
        chosen.left_click_orders = write.value == "1";
    else if (write.key == kSpeech)
        chosen.unit_speech = write.value == "1";
    else if (write.key == kEffects || write.key == kVolume) {
        auto& level = write.key == kEffects ? chosen.effects_volume : chosen.music_volume;
        (void)std::from_chars(write.value.data(), write.value.data() + write.value.size(), level);
    }
}

} // namespace

MenuDisplay display_choices(const oa::platform::preferences::Values& saved) {
    MenuDisplay result;
    const auto value = [&](const char* key) -> std::string_view {
        const auto it = saved.find(key);
        return it == saved.end() ? std::string_view{} : std::string_view(it->second);
    };
    const auto rate = value("kingdoms.graphics.frames");
    if (!rate.empty()) {
        uint32_t chosen{};
        const auto end = rate.data() + rate.size();
        const auto parsed = std::from_chars(rate.data(), end, chosen);
        if (parsed.ec == std::errc{} && parsed.ptr == end && chosen >= 30 && chosen <= 240 &&
            chosen % 15 == 0)
            result.frame_rate = chosen;
    }
    result.desktop = value("kingdoms.graphics.screen") == "desktop";
    result.sync = value("kingdoms.graphics.sync") != "0";
    const auto scaling = value("kingdoms.graphics.scaling");
    result.scaling =
        engine_settings::menu_scaling_from_text(scaling == "whole" ? "whole-steps" : scaling)
            .value_or(engine_settings::MenuScaling::sharp);
    result.native_density = value("kingdoms.graphics.density") != "0";
    result.framed = value("kingdoms.graphics.frame") != "0";
    return result;
}

void SettingsDialog::open(
    kit::Point viewport,
    oa::platform::text_font::FontStack* fonts,
    const GameDetails& details,
    const OpenRequest& request,
    const SwitchHooks& hooks,
    const engine_settings::GameState& game,
    bool kingdoms_sections
) {
    profile_ = request.profile ? *request.profile : std::filesystem::path{};
    if (!profile_.empty())
        saved_ = oa::platform::preferences::load(profile_);
    command_ = none;
    options_pending_ = false;
    hooks_ = &hooks;
    if (hooks.settings)
        current_ = *hooks.settings;
    const bool picker = hooks.choose_folder != nullptr;
    fonts_.modern = fonts;
    fonts_.size_class = kit::size_class_of(viewport.x, viewport.y);
    const auto& size = kit::metrics_of(fonts_.size_class);
    origin_ = {(viewport.x - size.dialog_width) / 2, (viewport.y - size.dialog_height) / 2};
    engine_settings::open_dialog(
        dialog_,
        current_,
        engine_settings::default_settings({}),
        engine_settings::settings_locks(game),
        "v" OA_ENGINE_VERSION,
        engine_settings::Page::controls
    );
    dialog_.game_controls = hooks.game_controls;
    dialog_.drawn_fonts = &fonts_;
    engine_settings::set_dialog_size_class(dialog_, fonts_.size_class);
    // A battle menu keeps the shared sections, including Show keys on buttons.
    if (!kingdoms_sections)
        return;
    using Model = kit::PreferenceModel;
    using Row = kit::PreferenceRow;
    using namespace std::literals;
    static constexpr std::array scales{"sharp"sv, "whole"sv, "unfiltered"sv};
    static constexpr std::array scaling{"Sharp"sv, "Whole steps"sv, "Unfiltered"sv};
    static constexpr std::array screens{"window"sv, "desktop"sv};
    static constexpr std::array sizes{"Window"sv, "Desktop"sv};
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
    static const std::array controls{
        kit::preference_toggle(
            "escape", "Escape opens the game menu", "kingdoms.controls.escape", "0"
        ),
        kit::preference_toggle("keys", "Show keys on buttons", kShowKeys, "0"),
        kit::preference_slider("effects", "Sound effects", kEffects, "32", 0, 64, 1),
        kit::preference_slider("volume", "Music volume", kVolume, "64", 0, 127, 1),
        kit::preference_toggle("music", "Play music", kMusic, "1"),
        kit::preference_toggle("speech", "Unit speech", kSpeech, "1"),
        kit::preference_toggle(
            "left-click-orders",
            "Left-click orders",
            kLeftOrders,
            "1",
            {"Turn off to give orders with a right-click."}
        ),
        kit::link<Model>("key-bindings", "Key bindings", key_bindings)
    };
    static const std::array common{
        kit::link<Model>("saves", "Saves", saves),
        kit::link<Model>("screenshots", "Screenshots", screenshots),
        kit::link<Model>("recordings", "Recordings", recordings),
        kit::link<Model>("mods", "Mods", mods)
    };
    static const std::array language = [] {
        std::array<Row, 2> rows{
            kit::preference_choice(
                "language",
                "Interface language",
                engine_settings::key::language,
                "system",
                kingdoms_language_ids(),
                kingdoms_language_names(),
                {"Applies from the next start."}
            ),
            kit::value_and_button<Model>(
                "speech", "Speech", speech_shown, "", "", static_cast<kit::ActionId>(0)
            ),
        };
        // The speech line names the folder. It is not a control the player sets.
        rows[1].enabled = [](const Model&) { return false; };
        return rows;
    }();
    static constexpr std::array renderers{"software"sv, "hardware-2d"sv, "full-3d"sv};
    static constexpr std::array renderer_names{"Software"sv, "Hardware 2D"sv, "Full 3D"sv};
    static const std::array graphics{
        kit::preference_slider(
            "frames", "Maximum frame rate", "kingdoms.graphics.frames", "60", 30, 240, 15
        ),
        kit::preference_choice(
            "screen", "Screen size", "kingdoms.graphics.screen", "window", screens, sizes
        ),
        kit::preference_toggle("sync", "Vertical sync", "kingdoms.graphics.sync", "1"),
        kit::preference_choice(
            "scaling", "Menu scaling", "kingdoms.graphics.scaling", "sharp", scales, scaling
        ),
        kit::preference_toggle(
            "density",
            "Native pixel density",
            "kingdoms.graphics.density",
            "1",
            {"Applies from the next start."}
        ),
        kit::preference_toggle("frame", "Window frame", "kingdoms.graphics.frame", "1"),
        kit::preference_choice(
            "renderer",
            "Renderer",
            kRenderer,
            "software",
            renderers,
            renderer_names,
            {"Applies from the next battle."}
        )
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
        line(
            "network", details.network ? "Network play: ready" : "Network play needs KINGDOMS.icd"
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
            static_cast<SettingsDialog*>(owner)->command_ = static_cast<Command>(command);
        };
        return section;
    };
    const std::array pages{
        page("games", "Games", games_),
        page("mods", "Mods", mod_rows),
        page(
            "controls",
            "Controls",
            hooks.game_controls ? std::span<const Row>(controls)
                                : std::span<const Row>(controls).first(2)
        ),
        page("common", "Common Tweaks", common),
        page("language", "Language", language),
        page("graphics", "Graphics", graphics)
    };
    auto values = saved_;
    values[kRenderer] = engine_settings::renderer_text(current_.renderer);
    values[kShowKeys] = current_.show_keys_on_buttons ? "1" : "0";
    values[kEffects] = std::to_string(current_.effects_volume);
    values[kVolume] = std::to_string(current_.music_volume);
    values[kMusic] = current_.music_enabled ? "1" : "0";
    values[kLeftOrders] = current_.left_click_orders ? "1" : "0";
    values[kSpeech] = current_.unit_speech ? "1" : "0";
    const KingdomsModChoices chosen_mods = kingdoms_mod_choices();
    std::string selected{kNoMod};
    const auto stored = saved_.find(kModFolder);
    if (stored != saved_.end()) {
        const std::size_t index = mod_index(chosen_mods, [&](std::size_t at) {
            return !chosen_mods.folders[at].empty() && chosen_mods.folders[at] == stored->second;
        });
        if (index != chosen_mods.ids.size())
            selected = std::string(chosen_mods.ids[index]);
    }
    values[kModRow] = std::move(selected);
    engine_settings::set_registered_pages(dialog_, pages, values);
    dialog_.registered_only = true;
    dialog_.page = engine_settings::Page::registered;
    dialog_.registered_page = last_page_;
    dialog_.nav_part = engine_settings::registered_nav_control(last_page_);
    dialog_.focused = dialog_.nav_part;
}

kit::DisplayList SettingsDialog::layout() const {
    return engine_settings::geometry::dialog_list(dialog_, &fonts_);
}

void SettingsDialog::draw(const kit::Canvas& canvas, const kit::DisplayList& list) const {
    kit::paint(kit::placed_at(canvas, origin()), list);
}

bool SettingsDialog::finish(engine_settings::DialogAction action) {
    if (dialog_.page == engine_settings::Page::registered)
        last_page_ = dialog_.registered_page;
    if (action == engine_settings::DialogAction::accepted &&
        dialog_.page != engine_settings::Page::registered) {
        if (hooks_->accept_settings)
            hooks_->accept_settings(hooks_->context, dialog_.chosen, dialog_.restored);
        current_ = dialog_.chosen;
        options_pending_ = dialog_.game_controls;
        return true;
    }
    if (action == engine_settings::DialogAction::accepted) {
        // Restore defaults affects the displayed section only. Retain the
        // unedited values from the other sections, including sound.
        dialog_.chosen = current_;
        const auto writes = engine_settings::registered_writes(dialog_);
        if (!writes.empty()) {
            if (!profile_.empty())
                saved_ = oa::platform::preferences::load(profile_);
            bool save = false;
            for (const auto& write : writes) {
                if (write.key.starts_with("session.")) {
                    apply_choice(dialog_.chosen, write);
                    continue;
                }
                if (write.key == kModRow) {
                    save = true;
                    saved_.erase(std::string(kModRow));
                    const auto key = std::string(kModFolder);
                    const KingdomsModChoices choices = kingdoms_mod_choices();
                    if (write.value == kNoMod) {
                        saved_.erase(key);
                        continue;
                    }
                    const std::size_t index = mod_index(choices, [&](std::size_t at) {
                        return choices.ids[at] == write.value;
                    });
                    if (index != choices.ids.size()) {
                        if (choices.folders[index].empty())
                            saved_.erase(key);
                        else
                            saved_[key] = std::string(choices.folders[index]);
                    }
                    continue;
                }
                save = true;
                saved_[write.key] = write.value;
                if (write.key == engine_settings::key::language)
                    command_ = language_changed;
            }
            if (save && !profile_.empty())
                oa::platform::preferences::save(profile_, saved_);
            if (hooks_->accept_settings)
                hooks_->accept_settings(hooks_->context, dialog_.chosen, false);
        }
        current_ = dialog_.chosen;
        options_pending_ = dialog_.game_controls;
        return true;
    }
    return action == engine_settings::DialogAction::cancelled;
}

bool SettingsDialog::key(kit::Key key) {
    return finish(engine_settings::dialog_key(dialog_, key));
}

bool SettingsDialog::wheel(int x, int y, float notches) {
    return finish(engine_settings::dialog_wheel(dialog_, x - origin_.x, y - origin_.y, notches));
}

bool SettingsDialog::pointer(library::PointerKind kind, int x, int y) {
    x -= origin_.x;
    y -= origin_.y;
    if (kind == library::PointerKind::down)
        return finish(engine_settings::dialog_pointer_down(dialog_, x, y));
    if (kind == library::PointerKind::up)
        return finish(engine_settings::dialog_pointer_up(dialog_, x, y));
    return finish(engine_settings::dialog_pointer_move(dialog_, x, y));
}

} // namespace oa::ui::settings
