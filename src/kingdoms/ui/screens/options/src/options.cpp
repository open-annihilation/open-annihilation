// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_options.hpp"
#include "control_pool.hpp"
#include "defaults.hpp"
#include "oa/base/text.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/platform/files.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/text/captions.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/frontend/options.hpp"
#include "oa/kingdoms/ui/gui/anim_buttons.hpp"
#include "oa/kingdoms/ui/gui/button_edit.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/base/text.hpp"
#include "oa/base/text/encoding.hpp"
#include "oa/boneyards/scroll.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

namespace oa::kingdoms::ui::screens_options {
namespace {
namespace fonts = text::fonts;
namespace languages = data::languages;
namespace ops = gui::toolkit_ops;
namespace rules = gui::toolkit_rules;
namespace screens = frontend::screens;
using oa::formats::gui::Widget;
using oa::formats::gui::Kind;
using Window = KingdomsWindow;
using Slider = KingdomsSlider;
using Ref = oa_ref32;
constexpr int checked = ops::face::checked_up;
constexpr int unchecked = ops::face::unchecked_up;
constexpr int raised = ops::face::unpressed;
constexpr int disabled = ops::face::disabled;
constexpr int percent = 100;
constexpr int menu_width = 640;
constexpr int menu_height = 480;

std::string_view class_name(Kind kind) {
    switch (kind) {
    case Kind::group_box:
        return "GroupBox";
    case Kind::static_widget:
        return "Static";
    case Kind::radio_button:
        return "RadioButton";
    case Kind::check_box:
        return "CheckBox";
    case Kind::slider:
        return "Slider";
    case Kind::list_box:
        return "ListBox";
    case Kind::button:
        return "Button";
    case Kind::scroll_button:
        return "SButton";
    default:
        return {};
    }
}

void caption(Widget& widget, const std::string& text) {
    const auto state = static_cast<size_t>(widget.state);
    if (state >= oa::formats::gui::limit::states)
        throw std::runtime_error("Invalid option label state.");
    gui::panel::caption(widget, text);
}

Widget decode(std::string_view bytes) {
    auto document = oa::formats::gui::parse(bytes);
    if (!document.ok() || document.value->roots.size() != 1)
        throw std::runtime_error("Invalid options screen.");
    return std::move(document.value->roots.front());
}

Widget load(const AssetStore& store, const char* name) {
    const auto file = store.read(std::string("guis/") + name);
    return decode({reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()});
}

bool contains(const Window& w, int x, int y) {
    return x >= w.left && x - w.left < w.width && y >= w.top && y - w.top < w.height;
}

} // namespace

int32_t battle_binding_code(int32_t key, bool shift, bool control, bool alt) noexcept {
    constexpr int32_t no_binding = 0;
    constexpr int32_t pause = 0x40000048;
    constexpr int32_t pause_binding = 407;
    constexpr int32_t first_function = 256;
    constexpr int32_t shifted_function = 268;
    constexpr int32_t controlled_function = 281;
    constexpr int32_t combined_function = 293;
    constexpr int32_t first_control = 305;
    constexpr int32_t first_both = 331;
    constexpr int32_t ctrl_digit = 357;
    constexpr int32_t ctrl_shift_digit = 367;
    constexpr int32_t alt_digit = 377;
    constexpr int32_t alt_shift_digit = 387;
    if (key == pause)
        return pause_binding;
    if (key >= function_key_1 && key < function_key_1 + 12) {
        const int32_t first = control ? (shift ? combined_function : controlled_function)
                                      : (shift ? shifted_function : first_function);
        return first + (key - function_key_1);
    }
    if (key >= '0' && key <= '9') {
        if (control && alt)
            return no_binding;
        if (alt)
            return (shift ? alt_shift_digit : alt_digit) + (key - '0');
        if (control)
            return (shift ? ctrl_shift_digit : ctrl_digit) + (key - '0');
        return key;
    }
    if (key >= 'a' && key <= 'z') {
        const int32_t first = control ? (shift ? first_both : first_control) : (shift ? 'A' : 'a');
        return first + (key - 'a');
    }
    return key;
}

BattleVisuals battle_visuals(const platform::Options& preferences) {
    messages::VisualSettings visual{};
    const auto language = preferences.language();
    defs_init_language_defaults(visual, language == "german" || language == "German");
    const auto saved = [&](std::string_view name, uint8_t fallback) {
        for (const auto& rule : platform::option_rules)
            if (rule.section == "VisualOptions" && rule.name == name)
                return static_cast<uint8_t>(platform::option_value(preferences, rule, fallback));
        throw std::runtime_error("Unknown Kingdoms preference.");
    };
    return {
        saved("PixelSamplingRate", visual.pixel_sampling), saved("AntiAlias", visual.anti_alias)
    };
}

void bind_music(frontend::MusicMenu& page, Ref options, const screens::ScreenHooks& panels) {
    constexpr float full_volume = 127;
    auto control = [&](const char* name, const char* kind) {
        auto* child = panels.find_child(panels.context, &page.window, name, kind);
        if (!child)
            throw std::runtime_error(std::string("Missing options control ") + name);
        return panels.identify(panels.context, child);
    };
    page.options = options;
    page.volume = control("MusicVolume", "Slider");
    page.music_on = control("MusicOn", "CheckBox");
    page.caption = control("MusicVolumeVal", "Static");
    page.scale = full_volume;
    page.divisor = percent;
    auto& bar = panels.slider(panels.context, page.volume);
    panels.set_slider_max(panels.context, bar, percent);
    bar.step = 1;
}

namespace {

/// One schema key and the command text the file gave it.
struct CustomKey {
    int32_t code{};
    std::string name;
    std::string command;
    bool changed{};
};

std::string key_text_from(const oa::AssetData& file) {
    return {reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()};
}

/// The installed keys file. An empty result means the installation has none.
/// A loose player file is preferred, which is what a battle reads.
std::string installed_key_text(const AssetStore& store) {
    auto file = store.read_if_present("Keys.tdf", oa::LoosePolicy::prefer_loose);
    if (!file || file->bytes.empty())
        file = store.read_if_present("gamedata/keys.tdf");
    if (!file || file->bytes.empty())
        return {};
    return key_text_from(*file);
}

/// The installation's key file, ignoring a loose player file of the same name.
std::string archived_key_text(const AssetStore& store) {
    auto file = store.read_if_present("gamedata/keys.tdf");
    if (!file || file->bytes.empty())
        return {};
    return key_text_from(*file);
}

/// Every byte of a file, or empty when it cannot be read or holds nothing.
std::string file_bytes(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return {};
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

bool key_name_char(unsigned char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
           (byte >= '0' && byte <= '9') || byte == '_';
}

/// Skips a line or block comment when `text[index]` starts one.
/// @return the index after the comment mark, or `index` when there is none
size_t skip_key_comment(std::string_view text, size_t index, bool& line, bool& block) {
    if (line || block || index + 1 >= text.size() || text[index] != '/')
        return index;
    if (text[index + 1] == '/') {
        line = true;
        return index + 2;
    }
    if (text[index + 1] == '*') {
        block = true;
        return index + 2;
    }
    return index;
}

/// Replaces one key's value inside `[CUSTOMKEYS]`, or inserts the key before the
/// block's closing brace. Every other byte, including comments, stays.
/// @return false when the file has no custom-keys block to edit
bool edit_custom_key(std::string& text, std::string_view name, std::string_view value) {
    const size_t count = text.size();
    bool line = false;
    bool block = false;
    size_t header = std::string::npos;
    for (size_t i = 0; i < count; ++i) {
        const char byte = text[i];
        if (line) {
            if (byte == '\n')
                line = false;
            continue;
        }
        if (block) {
            if (byte == '*' && i + 1 < count && text[i + 1] == '/') {
                block = false;
                ++i;
            }
            continue;
        }
        const size_t next = skip_key_comment(text, i, line, block);
        if (next != i) {
            i = next - 1;
            continue;
        }
        if (byte != '[')
            continue;
        size_t end = i + 1;
        while (end < count && text[end] != ']' && text[end] != '\n')
            ++end;
        if (end >= count || text[end] != ']')
            continue;
        std::string_view section(text.data() + i + 1, end - (i + 1));
        while (!section.empty() && (section.front() == ' ' || section.front() == '\t'))
            section.remove_prefix(1);
        while (!section.empty() && (section.back() == ' ' || section.back() == '\t'))
            section.remove_suffix(1);
        if (base::text::iequals(section, "customkeys")) {
            header = end + 1;
            break;
        }
        i = end;
    }
    if (header == std::string::npos)
        return false;

    line = false;
    block = false;
    size_t open = std::string::npos;
    for (size_t i = header; i < count; ++i) {
        const char byte = text[i];
        if (line) {
            if (byte == '\n')
                line = false;
            continue;
        }
        if (block) {
            if (byte == '*' && i + 1 < count && text[i + 1] == '/') {
                block = false;
                ++i;
            }
            continue;
        }
        const size_t next = skip_key_comment(text, i, line, block);
        if (next != i) {
            i = next - 1;
            continue;
        }
        if (byte == '{') {
            open = i;
            break;
        }
    }
    if (open == std::string::npos)
        return false;

    line = false;
    block = false;
    int depth = 1;
    size_t close = std::string::npos;
    size_t equals = std::string::npos;
    size_t semicolon = std::string::npos;
    for (size_t i = open + 1; i < count && close == std::string::npos;) {
        const char byte = text[i];
        if (line) {
            if (byte == '\n')
                line = false;
            ++i;
            continue;
        }
        if (block) {
            if (byte == '*' && i + 1 < count && text[i + 1] == '/') {
                block = false;
                i += 2;
                continue;
            }
            ++i;
            continue;
        }
        const size_t next = skip_key_comment(text, i, line, block);
        if (next != i) {
            i = next;
            continue;
        }
        if (byte == '{') {
            ++depth;
            ++i;
            continue;
        }
        if (byte == '}') {
            --depth;
            if (depth == 0)
                close = i;
            else
                ++i;
            continue;
        }
        if (depth == 1 && key_name_char(static_cast<unsigned char>(byte))) {
            const size_t begin = i;
            while (i < count && key_name_char(static_cast<unsigned char>(text[i])))
                ++i;
            const size_t end = i;
            while (i < count && (text[i] == ' ' || text[i] == '\t'))
                ++i;
            if (i >= count || text[i] != '=')
                continue;
            const size_t mark = i;
            ++i;
            bool value_line = false;
            bool value_block = false;
            size_t stop = std::string::npos;
            while (i < count) {
                const char value_byte = text[i];
                if (value_line) {
                    if (value_byte == '\n')
                        break;
                    ++i;
                    continue;
                }
                if (value_block) {
                    if (value_byte == '*' && i + 1 < count && text[i + 1] == '/') {
                        value_block = false;
                        i += 2;
                        continue;
                    }
                    ++i;
                    continue;
                }
                const size_t value_next = skip_key_comment(text, i, value_line, value_block);
                if (value_next != i) {
                    i = value_next;
                    continue;
                }
                if (value_byte == ';') {
                    stop = i;
                    break;
                }
                if (value_byte == '\n')
                    break;
                ++i;
            }
            if (stop != std::string::npos &&
                base::text::iequals(std::string_view(text).substr(begin, end - begin), name)) {
                equals = mark;
                semicolon = stop;
            }
            if (stop != std::string::npos)
                i = stop + 1;
            continue;
        }
        ++i;
    }
    if (close == std::string::npos)
        return false;
    if (equals != std::string::npos) {
        text.replace(equals + 1, semicolon - (equals + 1), std::string(" ") + std::string(value));
        return true;
    }
    const std::string inserted = "\n\t" + std::string(name) + " = " + std::string(value) + ";";
    text.insert(close, inserted);
    return true;
}

/// Owns the key descriptions for one information dialog.
struct Information {
    AssetStore& assets;
    frontend::GameInformation* dialog{};
    std::vector<Row> bindings{};
    std::vector<CustomKey> custom{};
    std::string phrase;
    Ref pattern{};
    Row line{};
    alignas(fonts::FontHandlerWords) KingdomsFontHandler font{};
    fonts::FontHostStore metrics{};

    Information(
        AssetStore& store, frontend::GameInformation* shell, const text::modern::Hooks* modern_fonts
    )
        : assets(store), dialog(shell) {
        metrics.modern = modern_fonts;
    }

    /// Set when the player's file is present and is not a key file. The page
    /// then shows the installed bindings and must not replace the file.
    bool blocked{};
    std::string problem{};

    /// The list walks key codes below the table count, skipping unassigned codes.
    /// A readable player file takes precedence. A player file that is not a key
    /// file leaves `blocked` set and shows the installed bindings instead.
    void read_bindings(
        const languages::TranslationTable& captions, const std::filesystem::path& player
    ) {
        problem.clear();
        blocked = false;
        std::string text;
        if (!player.empty()) {
            std::error_code error;
            if (std::filesystem::is_regular_file(player, error)) {
                std::string loaded = file_bytes(player);
                if (!loaded.empty()) {
                    data::defs_misc::KeyCommands probe;
                    if (!data::defs_misc::read_key_commands(loaded, &probe) ||
                        !probe.section_present) {
                        problem = "Could not read the key file.";
                        blocked = true;
                    } else
                        text = std::move(loaded);
                }
            }
        }
        data::defs_misc::KeyCommands commands;
        if (text.empty()) {
            // A bad player file is also the first loose Keys.tdf. Read the
            // installation's copy from its own path instead of that file.
            text = blocked ? archived_key_text(assets) : installed_key_text(assets);
            if (text.empty() || !data::defs_misc::read_key_commands(text, &commands))
                throw std::runtime_error("Invalid Kingdoms key commands.");
        } else if (!data::defs_misc::read_key_commands(text, &commands))
            throw std::runtime_error("Invalid Kingdoms key commands.");
        custom.clear();
        custom.reserve(commands.bindings.size());
        bindings.assign(commands.bindings.size(), Row{});
        for (const auto& key : commands.bindings) {
            custom.push_back(
                CustomKey{
                    key.code, std::string(key.name), key.command_set ? key.command : std::string{}
                }
            );
            auto index = static_cast<size_t>(key.code);
            if (key.command_set && index < bindings.size())
                bindings[index] = {
                    languages::translate(&captions, std::string(key.name).c_str()), key.command
                };
        }
    }

    /// Loads advances and pair spacing for the Function column without drawing glyphs.
    void read_font(const std::string& name) {
        namespace fnt = oa::formats::fnt;
        auto loaded = fnt::load_text_font(assets, "fonts/" + name);
        if (!loaded.ok())
            throw std::runtime_error("Invalid key bindings font.");
        auto& slot = fonts::font_words(font).slots.front();
        slot.references = 1;
        metrics.set_text(slot.name, name);
        if (const auto& capital = loaded.value->glyphs['I'])
            slot.line_height = capital->height;
        for (size_t i = 0; i < slot.glyphs.size(); ++i) {
            const char byte = static_cast<char>(i);
            slot.glyphs[i].width = fnt::layout_width(*loaded.value, {&byte, 1});
        }
        auto& pairs = metrics.hold_for(slot);
        pairs.open = true;
        pairs.table = std::move(loaded.value->kerning);
    }
};
} // namespace

struct Screen::Impl {
    const AssetStore& store;
    languages::TranslationTable captions{};

    ~Impl() { languages::translation_table_free(&captions); }

    void load_captions(const std::string& language) {
        if (!languages::load_translation_table(&captions, store, language.c_str()))
            throw std::runtime_error("Cannot load Kingdoms captions.");
    }

    const char* lookup(const char* id) const { return languages::translate(&captions, id); }

    platform::Options* preferences{};
    /// Measures the rows the installed fonts cannot spell. Null has none.
    const text::modern::Hooks* modern_fonts{};
    /// The player's Keys.tdf. Empty on the information preview, which does not save.
    std::filesystem::path player_keys{};
    /// The key bindings page built for Settings. Zero on the installed dialogs.
    Ref keys_host{};
    /// Status line on the key bindings page.
    Ref status_id{};
    /// Help line for the key page. The help scan reads 127 bytes, and this page
    /// is not an options control with an installed help caption.
    std::array<char, screens::k_help_chars + 1> help_words{};
    /// The player's key file is present and is not a key file, so Confirm must not write.
    bool keys_blocked{};
    /// Command copied from the first key, waiting for the key that should run it.
    std::string armed_command{};
    std::string note{};
    bool keys_dirty{};
    /// A write replaced the player's key file during this page.
    bool keys_written{};
    ControlPool pool{};
    gui::DesktopRecords desk{};
    frontend::OptionsHooks hooks{};
    frontend::DialogHooks clicks{};
    screens::ScreenHooks panels{};
    screens::ScreenMenuState menu{};
    screens::InterfaceChoices choices{};
    screens::SoundChoices sound_choices{};
    frontend::OptionsRoot live{};
    frontend::OptionsDialog& dialog =
        pool.get<frontend::OptionsDialog>(pool.make<frontend::OptionsDialog>());
    uint8_t saved_music{};
    frontend::DisplayLock lock{};
    frontend::DisplayObject display{};
    frontend::GuiLock gui_lock{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    std::array<Ref, 21> cursors{};
    int32_t cursor{};
    std::vector<Size> sizes{};
    /// The player moved the size slider, or pressed the Visual page's Defaults.
    bool size_chosen{};
    std::string_view page_name{};
    bool saved{};
    bool german{};
    Ref page_start{};
    bool replacing{};
    size_t shell_count{};
    screens::ConfirmDialog confirmation{};
    screens::WindowStack focus{};
    frontend::TextLock text_lock{};
    KingdomsGame game{};
    Ref question{};
    size_t question_start{};
    Ref question_mark{};
    void (*answer)(int32_t, uint8_t, const frontend::OptionsHooks&){};
    Ref pending{};
    std::vector<Row> rows{};
    std::vector<Row> match_rows{};
    std::string briefing_text{};
    std::unique_ptr<Information> information{};
    Ref list_slider{};
    Ref focused_slider{};
    gui::WindowMessage& pointer_move =
        pool.get<gui::WindowMessage>(pool.make<gui::WindowMessage>());

    // The pictures and captions remain in the decoded screen. The window
    // records own the live positions, parent links, states and slider values.
    struct Control {
        Ref ref{};
        Widget picture{};
    };

    std::vector<Control> controls{};
    /// The handle of a control that makes no sound at one of its moments.
    static constexpr int32_t no_sound = -1;
    /// Sounds the controls name. A handle in a control's row counts from zero here.
    std::vector<std::string> sound_names{};
    std::function<void(const std::string&, bool)> play{};
    /// Set while Enter or Escape closes the screen.
    bool closing{};
    /// Writes a step of Game Speed over the battle the options stand on; unset without one.
    std::function<int32_t(int32_t from, int32_t to)> speed_step{};
    std::string file{};
    std::string_view stream{};

    // OptionsHooks includes synchronous callbacks without a context argument.
    // Limit their current screen to the duration of a single dispatch.
    static inline thread_local Impl* active{};

    struct Dispatch {
        Impl* previous;

        explicit Dispatch(Impl& owner) : previous(std::exchange(active, &owner)) {}

        ~Dispatch() { active = previous; }
    };

    static Impl& owner(void* p) { return *static_cast<Impl*>(p); }

    gui::ToolkitAccess access() const { return {desk.store, desk.hooks, desk.desktop}; }

    Window& win(Ref id) { return pool.get<Window>(id); }

    Slider& slider(Ref id) { return pool.get<Slider>(id); }

    Widget& widget(Ref id) {
        for (auto& c : controls)
            if (c.ref == id)
                return c.picture;
        throw std::runtime_error("Unknown options widget.");
    }

    Window* find(Window& parent, const char* name, const char* type = nullptr) {
        return ops::window_find_named(&parent, name, type, access());
    }

    Ref require(Window& parent, const char* name, const char* type = nullptr) {
        const auto result = pool.ref(find(parent, name, type));
        if (!result)
            throw std::runtime_error(std::string("Missing options control ") + name);
        return result;
    }

    void state(Ref id, int value) { ops::window_set_state(&win(id), value, access()); }

    void label(Ref id, const std::string& text) { caption(widget(id), text); }

    /// Shows one line on the key page and records it for the host's report.
    void set_status(const std::string& text) {
        note = text;
        if (status_id)
            label(status_id, text);
    }

    std::string shown_line(const char* id) const {
        const char* word = id == nullptr ? "" : lookup(id);
        if (word == nullptr)
            word = "";
        return text::cross_platform_caption(word);
    }

    void show_widget_text(Widget& item) {
        if (!item.help.text.text.empty()) {
            item.help.text.text = shown_line(item.help.text.text.c_str());
            item.help.text.length = static_cast<int32_t>(item.help.text.text.size());
        }
        for (auto& line : item.texts) {
            if (line.text.text.empty())
                continue;
            line.text.text = shown_line(line.text.text.c_str());
            line.text.length = static_cast<int32_t>(line.text.text.size());
        }
    }

    /// Returns the handle a control's sound row holds for a named sound.
    int32_t sound_handle(const std::string& name) {
        if (name.empty())
            return no_sound;
        const auto known = std::ranges::find(sound_names, name);
        const auto handle = static_cast<int32_t>(known - sound_names.begin());
        if (known == sound_names.end())
            sound_names.push_back(name);
        return handle;
    }

    Ref add(Widget item, Ref parent, int dx, int dy, Ref id = 0) {
        constexpr int extent_limit = 8192;
        if (item.x < -extent_limit || item.x > extent_limit || item.y < -extent_limit ||
            item.y > extent_limit || item.width < 0 || item.width > extent_limit ||
            item.height < 0 || item.height > extent_limit || item.state_count < 0 ||
            item.state_count > oa::formats::gui::limit::states)
            throw std::runtime_error("Invalid options geometry.");
        if (!id) {
            if (item.kind == Kind::slider) {
                id = pool.make<Slider>();
                (void)gui::slider_construct(&slider(id), {desk.store, &desk.hooks});
            } else if (item.kind == Kind::list_box)
                id = pool.make<KingdomsListBox>();
            else if (item.kind == Kind::check_box)
                id = pool.make<KingdomsCheckBox>();
            else
                id = pool.make<Window>();
        }
        auto& w = win(id);
        w.left = item.x + dx;
        w.top = item.y + dy;
        w.width = item.width;
        w.height = item.height;
        w.enabled = !parent || item.enabled;
        w.hittable = item.hittable != 0;
        w.parent = parent;
        w.state_count = item.state_count;
        w.state_index = item.state;
        w.name = pool.take(item.name.text.size() + 1);
        std::memcpy(&pool.get<char>(w.name), item.name.text.c_str(), item.name.text.size() + 1);
        if (item.kind == Kind::slider) {
            auto& bar = slider(id);
            if (item.maximum > 0)
                bar.maximum = item.maximum;
            bar.value = item.value;
            bar.step = item.step;
            bar.track_start = item.track_start;
            bar.track_end = item.track_end;
        } else {
            using Sounds = std::array<int32_t, ops::face::button_count>;
            w.sound_begin = pool.make<Sounds>();
            w.sound_end = w.sound_cap = w.sound_begin + sizeof(Sounds);
            auto& sounds = pool.get<Sounds>(w.sound_begin);
            sounds.fill(no_sound);
            for (size_t slot = 0; slot < std::min(sounds.size(), item.sounds.size()); ++slot)
                sounds[slot] = sound_handle(item.sounds[slot].name.text);
        }
        auto children = std::exchange(item.children, {});
        show_widget_text(item);
        controls.push_back({id, std::move(item)});
        if (!children.empty()) {
            w.children_begin = pool.take(children.size() * sizeof(Ref));
            w.children_end = w.children_begin;
            for (auto& child : children) {
                pool.get<Ref>(w.children_end) = add(std::move(child), id, dx, dy);
                w.children_end += sizeof(Ref);
            }
            w.children_cap = w.children_end;
        }
        return id;
    }

    explicit Impl(const AssetStore& assets) : store(assets) {
        desk.desktop = pool.make<KingdomsUiBlock>();
        auto& desktop = pool.get<KingdomsUiBlock>(desk.desktop);
        desktop.leading[rules::desktop_width_word] = menu_width;
        desktop.leading[rules::desktop_height_word] = menu_height;
        auto& memory = desk.store;
        memory.context = this;
        memory.bytes = [](void* c, Ref id) { return &owner(c).pool.get<uint8_t>(id); };
        memory.reference_of = [](void* c, const void* p) { return owner(c).pool.ref(p); };
        memory.name_text = [](void* c, Ref id) { return &owner(c).pool.get<char>(id); };
        memory.allocate = [](void* c, uint32_t n) { return owner(c).pool.take(n); };
        // Blocks live until the containing page or dialog is released.
        memory.release = [](void*, Ref) {};
        desk.hooks.context = this;
        desk.hooks.contains = [](void* c, Ref id, int32_t x, int32_t y) {
            return contains(owner(c).win(id), x, y);
        };
        desk.hooks.is_class = [](void* c, Ref id, const char* name) {
            return class_name(owner(c).widget(id).kind) == name;
        };
        desk.hooks.construct_window = [](void* c, Ref id) { owner(c).win(id) = {}; };
        desk.hooks.track_pressed = [](void* c, Ref id) {
            return owner(c).win(id).state_index == ops::face::pressed;
        };
        desk.hooks.slider_set_value = [](void* c, Ref id, int32_t value) {
            auto& self = owner(c);
            ops::slider_set_value(&self.slider(id), value, self.access());
        };
        desk.hooks.notify = [](void* c, Ref target, const gui::WindowNotify* note) {
            auto& self = owner(c);
            const auto source = self.widget(note->source).kind;
            if (source == Kind::scroll_button)
                ops::slider_on_notify(&self.slider(target), note, self.access());
            else if (source == Kind::slider) {
                if (self.list_slider)
                    ops::list_on_notify(
                        &self.pool.get<KingdomsListBox>(target), note, self.access()
                    );
                else
                    self.activate(note->source);
            } else if (source == Kind::list_box) {
                // The information pages are read-only.
                return;
            } else if (note->code == rules::activated_code)
                self.pending = note->source;
            else if (self.widget(target).kind == Kind::radio_button)
                ops::radio_on_notify(&self.win(target), note, rules::controls, self.access());
        };
        desk.hooks.play_sound = [](void* c, int32_t handle) {
            const auto& self = owner(c);
            if (handle != no_sound && self.play)
                self.play(self.sound_names.at(static_cast<size_t>(handle)), self.closing);
        };
    }

    void preferences_io(bool save) {
        auto& interface = pool.get<messages::InterfaceSettings>(live.interface_options);
        auto& sound = pool.get<messages::SoundSettings>(live.sound);
        auto& music = pool.get<messages::MusicSettings>(live.music);
        auto& visual = pool.get<messages::VisualSettings>(live.visual);
        if (!save) {
            interface_defaults(interface);
            sound_defaults(sound);
            music_defaults(music);
            defs_init_language_defaults(visual, german);
        }
        // Use the platform's ranges and key spelling on both reads and writes.
        auto value = [&](std::string_view section, std::string_view key, auto initial) {
            if (save) {
                preferences->set_dword(section, key, static_cast<uint32_t>(initial));
                return initial;
            }
            for (const auto& rule : platform::option_rules)
                if (rule.section == section && rule.name == key)
                    return static_cast<decltype(initial)>(
                        platform::option_value(*preferences, rule, initial)
                    );
            throw std::runtime_error("Unknown Kingdoms preference.");
        };
        interface.game_speed = value("InterfaceOptions", "GameSpeed", interface.game_speed);
        interface.scroll_speed = value("InterfaceOptions", "ScrollSpeed", interface.scroll_speed);
        interface.text_scroll_time =
            value("InterfaceOptions", "TextScrollTime", interface.text_scroll_time);
        interface.max_text_lines =
            value("InterfaceOptions", "MaxTextLines", interface.max_text_lines);
        interface.chat_level = value("InterfaceOptions", "ChatLevel", interface.chat_level);
        interface.use_left_click =
            value("InterfaceOptions", "UseLeftClickIface", interface.use_left_click);
        interface.use_default_alt =
            value("InterfaceOptions", "UseDefaultAlt", interface.use_default_alt);
        interface.display_clock =
            value("InterfaceOptions", "DisplayOnScreenClock", interface.display_clock);
        sound.volume = value("SoundOptions", "SoundVolume", sound.volume);
        sound.sound_mode = value("SoundOptions", "SoundMode", sound.sound_mode);
        sound.speech_fx = value("SoundOptions", "SpeechFXOn", sound.speech_fx);
        music.volume = value("MusicOptions", "MusicVolume", music.volume);
        music.enabled = value("MusicOptions", "MusicOn", music.enabled);
        visual.damage_bars = value("VisualOptions", "DisplayDamageBars", visual.damage_bars);
        visual.anti_alias = value("VisualOptions", "AntiAlias", visual.anti_alias);
        visual.draw_shadows = value("VisualOptions", "DrawShadows", visual.draw_shadows);
        visual.shading = value("VisualOptions", "DoShading", visual.shading);
        visual.pixel_sampling = value("VisualOptions", "PixelSamplingRate", visual.pixel_sampling);
        visual.hardware_cursor =
            value("RendererOptions", "UseHardwareCursor", visual.hardware_cursor);
    }

    void range(Slider& bar, int maximum) {
        const auto track = ops::slider_track(&bar.window, access());
        if (track.high <= track.low)
            throw std::runtime_error("Invalid options slider track.");
        access().set_list_range(&bar, maximum);
        bar.step = 1;
    }

    void enable(Ref id, bool on) {
        if (on)
            ops::slider_enable(&win(id), access());
        else
            ops::slider_disable(&win(id), access());
    }

    void refresh_interface(screens::InterfacePage& page) {
        auto& v = pool.get<messages::InterfaceSettings>(page.options);
        choices.show_chat = v.chat_level;
        choices.use_left_click = v.use_left_click;
        choices.text_delay = v.text_scroll_time;
        choices.text_lines = v.max_text_lines;
        choices.scroll_speed = v.scroll_speed;
        choices.game_speed = v.game_speed;
        screens::ui_set_ingame_chat_off(page, panels);
    }

    void refresh_music(frontend::MusicMenu& page) {
        auto& v = pool.get<messages::MusicSettings>(page.options);
        state(page.music_on, v.enabled ? checked : unchecked);
        auto& bar = slider(page.volume);
        ops::slider_set_index(
            &bar,
            static_cast<int>(static_cast<double>(v.volume) / page.scale * page.divisor),
            access()
        );
        label(page.caption, std::to_string(bar.value));
        enable(page.volume, win(page.music_on).state_index != unchecked);
    }

    void refresh_sound(frontend::SoundMenu& page) {
        auto& v = pool.get<messages::SoundSettings>(page.options);
        state(page.sound_on, unchecked + v.sound_mode);
        state(page.unit_sounds, unchecked + v.speech_fx);
        const auto value =
            static_cast<int>(static_cast<double>(v.volume) / page.loudness * page.loudness_span);
        ops::slider_set_index(&slider(page.volume), value, access());
        label(page.volume_value, std::to_string(value));
        enable(page.volume, v.sound_mode != 0);
        state(page.unit_sounds, v.sound_mode ? unchecked + v.speech_fx : disabled);
    }

    void show_sizes(frontend::VisualPage& page, bool changed) {
        auto& settings = pool.get<messages::VisualSettings>(page.settings);
        auto& bar = slider(page.slider);
        if (changed) {
            auto size = sizes.at(static_cast<size_t>(bar.value));
            settings.screen_width = size.width;
            settings.screen_height = size.height;
            size_chosen = true;
        }
        const Size size{settings.screen_width, settings.screen_height};
        auto entry = std::find(sizes.begin(), sizes.end(), size);
        const bool custom = entry == sizes.end();
        if (!changed) {
            range(bar, static_cast<int>(sizes.size() - 1));
            ops::slider_set_index(
                &bar, custom ? 0 : static_cast<int>(entry - sizes.begin()), access()
            );
        }
        label(
            page.size_label,
            custom           ? "Custom"
            : size == Size{} ? "Desktop"
                             : std::to_string(size.width) + "x" + std::to_string(size.height)
        );
    }

    void open_panel(Window& w, Widget item) {
        Window& host = keys_host                            ? win(keys_host)
                       : information && information->dialog ? information->dialog->window
                                                            : dialog.window;
        const char* guide_name = keys_host || (information && information->dialog)
                                     ? "PanelPlacementGuide"
                                     : "PlaceHolderForOptionPages";
        const auto guide = require(host, guide_name, "GroupBox");
        const int dx = win(guide).left - item.x;
        const int dy = win(guide).top - item.y;
        add(std::move(item), guide, dx, dy, pool.ref(&w));
    }

    /// The player's file when it already holds keys, otherwise the installation's.
    std::string source_key_text() const {
        if (!player_keys.empty()) {
            std::error_code error;
            if (std::filesystem::is_regular_file(player_keys, error)) {
                std::string loaded = file_bytes(player_keys);
                if (!loaded.empty())
                    return loaded;
            }
        }
        return installed_key_text(store);
    }

    /// The words the key page shows for a command.
    std::string caption_of(const std::string& command) {
        if (command.empty())
            return {};
        char* expanded = screens::expand_key_phrase(command.c_str(), menu, panels);
        const std::string shown = expanded == nullptr ? command : std::string(expanded);
        if (expanded != nullptr)
            panels.release_phrase(this, expanded);
        return shown;
    }

    /// Brings one list row to the bottom of the visible page. Later rows fill the
    /// view, so a row with nothing after it stays the last line that fits.
    void scroll_binding(int32_t index) {
        if (!dialog.current)
            return;
        auto& page = pool.get<screens::KeyBindingsPage>(dialog.current);
        Window* list_window = find(page.help.window, "KeyMapList", "ListBox");
        if (list_window == nullptr)
            return;
        auto& list = pool.get<KingdomsListBox>(pool.ref(list_window));
        access().set_list_top(&list, index);
        ops::list_layout(&list, access());
    }

    /// Adds one binding the page skipped because the key was empty, and shows it.
    std::string append_binding_row(const std::string& label, const std::string& command) {
        auto& page = pool.get<screens::KeyBindingsPage>(dialog.current);
        char* expanded = screens::expand_key_phrase(command.c_str(), menu, panels);
        const std::string shown = expanded == nullptr ? command : std::string(expanded);
        const auto before = static_cast<int32_t>(rows.size());
        screens::ui_fill_key_binding_row(
            page, label.empty() ? nullptr : label.c_str(), expanded, panels
        );
        if (expanded != nullptr)
            panels.release_phrase(this, expanded);
        Window* list_window = find(page.help.window, "KeyMapList", "ListBox");
        if (list_window == nullptr || !information)
            return shown;
        auto& list = pool.get<KingdomsListBox>(pool.ref(list_window));
        auto& pattern = win(information->pattern);
        const auto added = static_cast<int32_t>(rows.size()) - before;
        for (int32_t extra = 0; extra < added; ++extra) {
            auto& row = win(pool.make<Window>());
            row.parent = pool.ref(&list.window);
            row.name = pattern.name;
            row.width = pattern.width;
            row.height = pattern.height;
            access().add_child(&list.window, &row);
        }
        const int32_t index = list.item_count > 0 ? list.item_count - 1 : 0;
        access().set_list_top(&list, index);
        ops::list_layout(&list, access());
        return shown;
    }

    /// Writes changed keys into the player's file. A failure leaves that file
    /// untouched and keeps the page open. Nothing is called saved unless the
    /// file was replaced. A command still waiting for a key is cleared.
    /// @return false when the page must stay open
    bool confirm_keys() {
        if (keys_blocked) {
            if (information && !information->problem.empty())
                set_status(information->problem);
            else
                set_status("Could not read the key file.");
            return false;
        }
        if (!keys_dirty || !information) {
            if (!armed_command.empty()) {
                armed_command.clear();
                set_status("Press a key, then the key that should do the same");
            }
            return true;
        }
        if (player_keys.empty()) {
            set_status("Could not save the key file.");
            return false;
        }
        std::string text = source_key_text();
        if (text.empty()) {
            set_status("Could not save the key file.");
            return false;
        }
        for (const auto& key : information->custom) {
            if (!key.changed)
                continue;
            if (!edit_custom_key(text, key.name, key.command)) {
                set_status("Could not save the key file.");
                return false;
            }
        }
        const auto bytes =
            std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size());
        std::string error;
        if (!oa::platform::replace_file(player_keys, bytes, &error)) {
            set_status("Could not save the key file.");
            return false;
        }
        keys_dirty = false;
        keys_written = true;
        armed_command.clear();
        for (auto& key : information->custom)
            key.changed = false;
        set_status("Keys saved");
        return true;
    }

    /// The first key that holds a command is waiting. The next key is given it.
    /// A custom key replaces only that key's own binding.
    bool offer_binding(int32_t code) {
        if (!keys_host || page_name != "keybindings" || !information)
            return false;
        CustomKey* row = nullptr;
        for (auto& key : information->custom)
            if (key.code == code)
                row = &key;
        if (row == nullptr)
            return false;
        if (armed_command.empty()) {
            if (!row->command.empty()) {
                armed_command = row->command;
                set_status("Press a key for " + caption_of(row->command));
            }
            return true;
        }
        if (row->command == armed_command) {
            armed_command.clear();
            return true;
        }
        row->command = armed_command;
        row->changed = true;
        keys_dirty = true;
        const auto index = static_cast<size_t>(row->code);
        bool existed = false;
        size_t shown_at = 0;
        if (index < information->bindings.size() && !information->bindings[index].right.empty()) {
            existed = true;
            for (size_t earlier = 0; earlier < index; ++earlier)
                if (!information->bindings[earlier].right.empty())
                    ++shown_at;
        }
        const char* words = lookup(row->name.c_str());
        const std::string label = words == nullptr ? row->name : std::string(words);
        if (index < information->bindings.size())
            information->bindings[index] = {label, row->command};
        std::string shown;
        if (existed) {
            shown = caption_of(row->command);
            if (shown_at < rows.size()) {
                rows[shown_at].left = label;
                rows[shown_at].right = shown;
            }
            scroll_binding(static_cast<int32_t>(shown_at));
        } else
            shown = append_binding_row(label, row->command);
        set_status("Key " + row->name + " is " + shown);
        armed_command.clear();
        return true;
    }

    void music_open_options(frontend::MusicMenu& page, Ref options) {
        open_panel(page.window, load(store, "MusicOptions.gui"));
        bind_music(page, options, panels);
        refresh_music(page);
    }

    void connect_panels() {
        auto& h = panels;
        h.context = this;
        h.construct_panel = [](void*, Window& w) { w = {}; };
        h.file_size = [](void* c, const char* path) {
            auto& s = owner(c);
            std::string name(path);
            std::replace(name.begin(), name.end(), '\\', '/');
            auto data = s.store.read(name);
            if (data.bytes.empty() || data.bytes.size() > oa::formats::gui::limit::input_bytes)
                throw std::runtime_error("Invalid options panel size.");
            s.file.assign(data.bytes.begin(), data.bytes.end());
            return static_cast<uint32_t>(s.file.size());
        };
        h.take_bytes = desk.store.allocate;
        h.bytes_of = desk.store.name_text;
        h.read_file = [](void* c, const char*, Ref block, uint32_t offset, uint32_t size) {
            auto& s = owner(c);
            std::memcpy(&s.pool.get<char>(block + offset), s.file.data(), size);
            s.file.clear();
        };
        h.make_stream = desk.store.allocate;
        h.open_stream = [](void* c, Ref, Ref block, uint32_t size, int32_t, int32_t) {
            auto& s = owner(c);
            s.stream = {&s.pool.get<char>(block), size};
        };
        h.prepare_load = [](void*, Ref, int32_t* scratch) { *scratch = 0; };
        h.load_panel = [](void* c, Window& w, Ref) {
            auto& s = owner(c);
            s.open_panel(w, decode(s.stream));
        };
        h.finish_stream = [](void* c, Ref) { owner(c).stream = {}; };
        h.destroy_stream = [](void* c, Ref block, int32_t) {
            owner(c).desk.store.release(c, block);
        };
        h.release_bytes = desk.store.release;
        h.free_object = desk.store.release;
        h.find_child = [](void* c, Window* p, const char* name, const char* kind) {
            return owner(c).find(*p, name, kind);
        };
        h.identify = [](void* c, const Window* w) { return owner(c).pool.ref(w); };
        h.control = [](void* c, Ref id) -> Window& { return owner(c).win(id); };
        h.slider = [](void* c, Ref id) -> Slider& { return owner(c).slider(id); };
        h.set_active = [](void*, Window& w, Ref id) { w.parent = id; };
        h.place = [](void*, Window& w, int x, int y) {
            w.left = x;
            w.top = y;
        };
        h.set_slider_max = [](void* c, Slider& bar, int value) { owner(c).range(bar, value); };
        h.bind_slider = [](void* c, Slider& bar, int32_t value) {
            ops::slider_set_index(&bar, value, owner(c).access());
        };
        h.set_label = [](void* c, Window& w, const char* text) {
            owner(c).label(owner(c).pool.ref(&w), text);
        };
        h.set_check = [](void* c, Window& w, int value) {
            ops::window_set_state(&w, value, owner(c).access());
        };
        h.keep_choices = [](void* c, screens::InterfaceChoices&) {
            return static_cast<Ref>(owner(c).dialog.edited.interface_options);
        };
        h.keep_sound = [](void* c, screens::SoundChoices&) {
            return static_cast<Ref>(owner(c).dialog.edited.sound);
        };
        h.interface_choices = [](void* c, Ref) -> screens::InterfaceChoices& {
            return owner(c).choices;
        };
        h.refresh_sound = [](void* c, screens::SoundPage& page) { owner(c).refresh_sound(page); };
        h.lookup = [](void* c, const char* id) { return owner(c).lookup(id); };

        // All menu work is synchronous. Text and cursor handles are owned
        // by this dialog and the drawing pass follows input.
        h.text_lock = [](void*) -> Ref { return 1; };
        h.text_acquire = [](void*, Ref) {};
        h.text_release = [](void*, Ref) {};
        h.help_caption = [](void* c, Ref, Ref, int32_t*) {
            auto& s = owner(c);
            const char* line = s.help_words.data();
            if (s.keys_host)
                return line;
            return s.widget(s.question ? s.question : s.dialog.current).help.text.text.c_str();
        };
        h.release_caption = [](void*, const char*) {};
        h.clear_caption = [](void*, Window& w, int) { w.help_text = -1; };
        h.reserve_text = [](void* c, KingdomsStringObject& line, uint32_t n, int) {
            if (!n)
                return false;
            auto& blocks = owner(c).pool;
            const Ref block = blocks.take(n + 2);
            blocks.get<uint8_t>(block) = 0xff;
            line.characters = block + 1;
            line.capacity = n;
            return true;
        };
        h.text_of = [](void* c, const KingdomsStringObject& text) {
            return &owner(c).pool.get<char>(text.characters);
        };
        h.cursors = [](void* c) -> std::span<const Ref> { return owner(c).cursors; };
        h.cursor.context = this;
        h.cursor.interface.context = this;
        h.cursor.interface.acquire = [](void* c) -> KingdomsUi& { return owner(c).ui; };
        h.cursor.interface.release = [](void*) {};
        h.cursor.acquire = [](void* c) -> KingdomsDrawPrefix& { return owner(c).draw; };
        h.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        h.cursor.cursor = [](void* c, KingdomsUi&) { return owner(c).cursor; };
        h.cursor.select = [](void* c, Ref value) { owner(c).cursor = static_cast<int32_t>(value); };
        h.cursor.release = [](void*) {};
        h.apply_cursor = [](void* c, Ref id) {
            if (id)
                owner(c).cursor = owner(c).pool.get<int32_t>(id);
        };
    }

    void connect_clicks() {
        auto& h = clicks;
        h.context = this;
        h.control = panels.control;
        h.widget_named = [](void* c, Window* w, const char* name) -> uint8_t {
            return ops::window_is_named(w, name, owner(c).access());
        };
        h.set_caption = [](void* c, Window* w, const char* text, int) {
            owner(c).label(owner(c).pool.ref(w), text);
        };
        h.lookup = panels.lookup;
        h.interface_of = [](void* c, Ref id) -> messages::InterfaceSettings& {
            return owner(c).pool.get<messages::InterfaceSettings>(id);
        };
        h.music_of = [](void* c, Ref id) -> messages::MusicSettings& {
            return owner(c).pool.get<messages::MusicSettings>(id);
        };
        h.sound_of = [](void* c, Ref id) -> messages::SoundSettings& {
            return owner(c).pool.get<messages::SoundSettings>(id);
        };
        h.restore_interface = [](void*, messages::InterfaceSettings* v) { interface_defaults(*v); };
        h.restore_music = [](void*, messages::MusicSettings* v) { music_defaults(*v); };
        h.restore_sound = [](void*, messages::SoundSettings* v) { sound_defaults(*v); };
        h.refresh_interface = [](void* c, frontend::InterfaceMenu* p) {
            owner(c).refresh_interface(*p);
        };
        h.refresh_music = [](void* c, frontend::MusicMenu* p) { owner(c).refresh_music(*p); };
        h.refresh_sound = [](void* c, frontend::SoundMenu* p) { owner(c).refresh_sound(*p); };
        h.send_speed = [](void* c, messages::InterfaceSettings* v, int speed, int) {
            const auto& step = owner(c).speed_step;
            v->game_speed = step ? step(v->game_speed, speed) : speed;
        };
        h.send_music_enabled = [](void* c, messages::MusicSettings* v, int enabled) {
            v->enabled = static_cast<uint8_t>(enabled);
            auto& s = owner(c);
            s.pool.get<messages::MusicSettings>(s.live.music).enabled = v->enabled;
        };
        h.send_music_volume = [](void*, messages::MusicSettings* v, int volume) {
            v->volume = volume;
        };
        h.send_sound_volume = [](void*, messages::SoundSettings* v, int volume) {
            v->volume = volume;
        };
    }

    void connect_dialog() {
        auto& h = hooks;
        h.store = {
            this,
            [](void* c, uint32_t n) {
                auto& s = owner(c);
                if (std::exchange(s.replacing, false)) {
                    s.controls.resize(s.shell_count);
                    s.pool.used = s.page_start;
                }
                return s.pool.take(n);
            },
            desk.store.release,
            desk.store.bytes
        };
        h.open_options_file = [](frontend::OptionsDialog& d, const char* name, int, int, int) {
            auto& s = *active;
            s.add(load(s.store, name), 0, 0, 0, s.pool.ref(&d));
            s.shell_count = s.controls.size();
        };
        h.prepare_edited = [](frontend::OptionsRoot& root) { root = {}; };
        h.copy_options = [](frontend::OptionsRoot& dst, const frontend::OptionsRoot& src) {
            messages::ui_copy_saved_options(dst, src, {}, active->hooks.store);
            if (&dst == &active->dialog.edited)
                active->page_start = active->pool.used;
        };
        h.find_child = [](Window& w, const char* name, const char* kind) {
            return active->require(w, name, kind);
        };
        h.window_named = [](Ref id, const char* name) -> uint8_t {
            return ops::window_is_named(&active->win(id), name, active->access());
        };
        h.make_interface_page =
            [](Ref id, int, frontend::OptionsDialog& d, messages::InterfaceSettings&) {
                auto& s = *active;
                d.current = id;
                s.page_name = "interfaceoptions";
                screens::ui_bind_interface_options(
                    s.pool.get<screens::InterfacePage>(id), d.window, s.choices, s.menu, s.panels
                );
                return id;
            };
        h.make_sound_page = [](Ref id, int, frontend::OptionsDialog& d, messages::SoundSettings&) {
            auto& s = *active;
            d.current = id;
            s.page_name = "soundoptions";
            screens::ui_open_sound_options(
                s.pool.get<screens::SoundPage>(id), d.window, s.sound_choices, s.menu, s.panels
            );
            return id;
        };
        h.make_music_page = [](Ref id, int, frontend::OptionsDialog& d, messages::MusicSettings&) {
            auto& s = *active;
            s.page_name = "musicoptions";
            s.music_open_options(s.pool.get<frontend::MusicMenu>(id), d.edited.music);
            return id;
        };
        h.refresh_page = [](Window& w) {
            auto& s = *active;
            const auto id = s.pool.ref(&w);
            if (s.page_name == "interfaceoptions")
                s.refresh_interface(s.pool.get<screens::InterfacePage>(id));
            else if (s.page_name == "musicoptions")
                s.refresh_music(s.pool.get<frontend::MusicMenu>(id));
            else
                s.refresh_sound(s.pool.get<frontend::SoundMenu>(id));
        };
        h.prepare_page = [](frontend::VisualPage& page) { page = {}; };
        h.load_page_file = [](frontend::VisualPage& page, const char* filename, int) {
            active->page_name = "visualoptions";
            active->open_panel(page.window, load(active->store, filename));
        };
        h.set_parent = [](Window& w, Window& parent) { w.parent = active->pool.ref(&parent); };
        h.move_to = [](Window& w, int x, int y) {
            // The file's child coordinates already include the dialog origin.
            w.left = x == active->win(w.parent).left ? x : x - active->dialog.window.left;
            w.top = y == active->win(w.parent).top ? y : y - active->dialog.window.top;
        };
        h.show_sizes = [](void* c, frontend::VisualPage& page, bool changed) {
            owner(c).show_sizes(page, changed);
        };
        h.fetch_lock = []() { return &active->lock; };
        h.acquire_display = [](frontend::DisplayLock* guard) {
            guard->held++;
            return &active->display;
        };
        h.release_display = [](frontend::DisplayLock* guard) { guard->held--; };
        h.set_hardware_cursor = [](frontend::DisplayObject* target, int on) {
            target->cursor_on = static_cast<uint8_t>(on);
        };
        h.apply_settings = [](messages::VisualSettings& v) {
            defs_init_language_defaults(v, active->german);
            active->size_chosen = true;
        };
        h.fetch_gui_lock = []() { return &active->gui_lock; };
        h.acquire_gui_lock = [](frontend::GuiLock* guard) {
            guard->held++;
            return guard;
        };
        h.release_gui_lock = [](frontend::GuiLock* guard) { guard->held--; };
        h.find_named_window = [](const char* name, int) -> Ref {
            return active->page_name == "visualoptions" &&
                           active->hooks.window_named(active->dialog.current, name)
                       ? active->dialog.current
                       : 0;
        };
        h.lookup_text = [](const char* id) { return active->lookup(id); };
        h.open_confirm = [](frontend::KingdomsMesgBox& box,
                            int,
                            const char* text,
                            int kind,
                            void (*reply)(int32_t, uint8_t, const frontend::OptionsHooks&)) {
            auto& s = *active;
            s.answer = reply;
            s.question_start = s.controls.size();
            s.question = s.pool.ref(&box);
            return frontend::ui_construct_message_box(
                box,
                text,
                kind,
                [](int32_t result) { active->answer(result, 0, active->hooks); },
                s.clicks
            );
        };
        h.save_options = [](frontend::OptionsRoot&) {
            // Key files are written from the key bindings page. A failure there
            // must not skip the other options, and this dialog does not write keys.
            active->preferences_io(true);
            active->saved = true;
        };
        h.restore_music = [](messages::MusicSettings& v, uint8_t mark) { v.enabled = mark; };
    }

    void connect_confirmation() {
        auto& h = panels;
        h.construct_dialog = h.construct_panel;
        // Pointer movement fills the installed HelpText directly. Keep that
        // control instead of allocating a second hover label.
        h.make_static = [](void*, uint32_t) -> Window* { return nullptr; };
        h.load_dialog = [](void* c, Window& w, Ref) {
            auto& s = owner(c);
            w = s.win(s.add(decode(s.stream), 0, 0, 0, s.question));
        };
        h.view_size = [](void*) { return frontend::profiles::ViewSize{menu_width, menu_height}; };
        h.windows.context = this;
        h.windows.move = [](void* c, Window& w, int x, int y) {
            auto& s = owner(c);
            auto& root = s.win(s.question);
            gui::gui_clamp_widget_in_parent(s.desk, root, x, y);
            w = root;
        };
        h.parent_enabled = [](void*, const Window& w) -> uint8_t { return w.enabled; };
        // The style wraps a question longer than its line.
        h.set_caption = [](void* c, Window& w, const char* text, int32_t style) {
            gui::panel::caption(owner(c).widget(owner(c).pool.ref(&w)), text, style);
        };
        h.create_brush = [](void* c, int red, int green, int blue, int alpha) {
            using Colour = std::array<int32_t, 4>;
            auto& blocks = owner(c).pool;
            const Ref id = blocks.make<Colour>();
            blocks.get<Colour>(id) = {red, green, blue, alpha};
            return id;
        };
        // The menu host keeps its cursor visible. The prompt has no tab stops.
        h.show_cursor = [](void*) {};
        desk.hooks.key_is_down = [](void*, int32_t) { return false; };
        desk.hooks.focus_target = [](void*, Ref, Ref, bool) -> Ref { return 0; };
        h.window_stack = [](void* c) { return &owner(c).focus; };
        h.swap_focus = [](void* c, screens::WindowStack&, Ref) {
            owner(c).access().release_capture();
        };
        h.release_brush = desk.store.release;
        h.release_text = [](void*, KingdomsStringObject& text) { text = {}; };
        h.release_dialog = [](void*, Window& w) { w.close = 1; };
        h.deliver_click = [](void* c, Window& w, uint32_t code, int x, int y) {
            auto& records = owner(c).desk;
            constexpr uint32_t press = 0x201;
            if (code == press)
                (void)gui::press_button(records, w);
            else
                (void)gui::release_button(records, w, {gui::window_codes().left_up, 0, x, y});
        };

        clicks.strings = hooks.store;
        clicks.prepare_box = [](void* c, frontend::KingdomsMesgBox*, int a, int b, int d) {
            auto& s = owner(c);
            s.confirmation = {};
            screens::build_empty_dialog(s.confirmation.dialog, a, b, d, s.panels);
        };
        using Choice = void (*)(int32_t);
        clicks.fill_box = [](void* c,
                             frontend::KingdomsMesgBox* box,
                             const char* text,
                             int kind,
                             Choice on_result) {
            auto& s = owner(c);
            const auto callback = s.pool.make<Choice>();
            s.pool.get<Choice>(callback) = on_result;
            screens::ui_open_confirm_box(
                s.confirmation, s.game, text, kind, callback, s.menu, s.panels
            );
            // The builder has two extra handles. Only the common dialog fields
            // and the result and cursor references belong in the message box.
            const auto& built = s.confirmation.dialog;
            box->window = built.help.window;
            box->enter = built.help.enter;
            box->escape = built.help.escape;
            box->count_when_open = built.count_when_open;
            box->place_when_open = built.place_when_open;
            box->brush = built.brush;
            box->hold = built.kept;
            box->dismiss_on_close = built.dismiss_on_close;
            box->answer = s.confirmation.on_choice;
            box->owned = s.confirmation.cursor_mark;
        };
        clicks.find_widget = [](void* c, void* root, const char* name, const char* kind) {
            return owner(c).find(static_cast<frontend::KingdomsMesgBox*>(root)->window, name, kind);
        };
        clicks.press_child = [](void* c, Window* w) { screens::click_control(w, owner(c).panels); };
        clicks.forward_key = [](void* c,
                                frontend::KingdomsMesgBox* box,
                                const messages::ControlClick* event) -> uint8_t {
            const gui::WindowMessage message{
                gui::window_codes().key_down, static_cast<int32_t>(event->source)
            };
            return gui::window_key_down(owner(c).desk, box->window, message);
        };
        clicks.invoke_answer = [](void* c, Ref id, int code) {
            owner(c).pool.get<Choice>(id)(code);
        };
        clicks.text_object = [](void* c) { return &owner(c).text_lock; };
        clicks.bind_text = [](void*, frontend::TextLock* text) { return text; };
        clicks.pop_text = [](void*, frontend::TextLock*) {};
        clicks.clear_draw = [](void*, frontend::TextLock*) {};
        clicks.release_owned = h.apply_cursor;
        clicks.tear_down = [](void* c, void*) {
            auto& s = owner(c);
            screens::close_dialog(s.confirmation.dialog, s.menu, s.panels);
        };
    }

    /// Hosts the key bindings page. The guide sits where the installed page expects
    /// its parent, so the Function column keeps the file's coordinates.
    void open_keys(const std::filesystem::path& path, const std::string& language) {
        Dispatch dispatch(*this);
        player_keys = path;
        load_captions(language);
        auto named = [](Kind kind,
                        const char* name,
                        int x,
                        int y,
                        int width,
                        int height,
                        int state,
                        int states,
                        bool hittable) {
            Widget item;
            const auto length = static_cast<int32_t>(std::strlen(name));
            item.kind = kind;
            item.name = {length, name};
            item.x = x;
            item.y = y;
            item.width = width;
            item.height = height;
            item.enabled = 1;
            item.hittable = hittable ? 1 : 0;
            item.active = 1;
            item.state = state;
            item.state_count = states;
            static constexpr char kFont[] = "times new roman (100)";
            item.font.name = {static_cast<int32_t>(sizeof(kFont) - 1), kFont};
            if (states > 0) {
                item.texts.resize(static_cast<size_t>(states));
                for (auto& line : item.texts)
                    line.text = {length, name};
            }
            return item;
        };
        Widget host =
            named(Kind::group_box, "KeyBindingsHost", 0, 0, menu_width, menu_height, 0, 1, true);
        host.texts.clear();
        host.children.push_back(
            named(Kind::group_box, "PanelPlacementGuide", 75, 80, 315, 123, 0, 1, false)
        );
        host.children.back().texts.clear();
        host.children.push_back(
            named(Kind::static_widget, "Status", 75, 214, 480, 22, 0, 1, false)
        );
        host.children.back().texts[0].text = {0, {}};
        host.children.push_back(named(Kind::button, "Ok", 520, 440, 90, 24, raised, 3, true));
        host.children.push_back(named(Kind::button, "Cancel", 410, 440, 90, 24, raised, 3, true));
        keys_host = add(std::move(host), 0, 0, 0);
        status_id = require(win(keys_host), "Status", "Static");
        connect_panels();
        connect_rows();
        // The font loader fills a cache. The screen does not own the store.
        information =
            std::make_unique<Information>(const_cast<AssetStore&>(store), nullptr, modern_fonts);
        // The options dialog binds its allocator when it opens. This page is
        // reached from Settings, so the record comes from this screen's pool.
        // The installed HelpText stays; a second hover label is not built.
        panels.make_static = [](void*, uint32_t) -> Window* { return nullptr; };
        const Ref id = pool.make<screens::KeyBindingsPage>();
        dialog.current = id;
        page_name = "keybindings";
        screens::build_key_bindings(
            pool.get<screens::KeyBindingsPage>(id), win(keys_host), menu, panels
        );
        if (!keys_blocked)
            set_status("Press a key, then the key that should do the same");
        if (information->pattern) {
            const Ref function = require(win(information->pattern), "Function", "Static");
            widget(status_id).font = widget(function).font;
        }
    }

    void open(platform::Options& prefs, ScreenSizes shown) {
        Dispatch dispatch(*this);
        preferences = &prefs;
        const auto language = prefs.language();
        load_captions(language);
        german = language == "german" || language == "German";
        sizes = std::move(shown.offered);
        sizes.insert(sizes.begin(), Size{});
        connect_panels();
        connect_clicks();
        connect_dialog();
        connect_confirmation();
        live = {
            pool.make<messages::ConsoleSettings>(),
            pool.make<messages::ExtraGameSettings>(),
            pool.make<KingdomsMatchSettings>(),
            pool.make<messages::InterfaceSettings>(),
            pool.make<messages::MusicSettings>(),
            pool.make<messages::SoundSettings>(),
            pool.make<messages::VisualSettings>()
        };
        preferences_io(false);
        auto& visual = pool.get<messages::VisualSettings>(live.visual);
        visual.screen_width = shown.shown.width;
        visual.screen_height = shown.shown.height;
        display.cursor_on = visual.hardware_cursor;
        frontend::ui_open_options(dialog, live, saved_music, hooks);
    }

    /// The list keeps just the two displayed captions from each template instance.
    void connect_rows() {
        auto& h = panels;
        h.list_box = [](void* c, Ref id) -> KingdomsListBox& {
            return owner(c).pool.get<KingdomsListBox>(id);
        };
        h.install_key_stream = [](void* c, screens::KeyBindingsPage&) -> uint8_t {
            auto& s = owner(c);
            s.information->read_bindings(s.captions, s.player_keys);
            s.keys_blocked = s.information->blocked;
            if (!s.information->problem.empty())
                s.set_status(s.information->problem);
            return 0;
        };
        h.write_template = [](void* c, screens::KeyBindingsPage&, Window* row) {
            auto& s = owner(c);
            if (!row)
                throw std::runtime_error("No key bindings row.");
            s.information->pattern = s.pool.ref(row);
            auto id = s.require(*row, "Function", "Static");
            s.information->read_font(s.widget(id).font.name.text);
            s.win(id).font_id = 0;
        };
        h.prepare_key_row = [](void* c, screens::KeyBindingsPage&) {
            owner(c).information->line = {};
        };
        h.make_key_row = [](void* c, screens::KeyBindingsPage&) {
            auto& s = owner(c);
            return &s.win(s.information->pattern);
        };
        h.set_caption = [](void* c, Window& w, const char* text, int) {
            auto& s = owner(c);
            auto& line = s.information->line;
            auto& column = s.widget(s.pool.ref(&w)).name.text == "Key" ? line.left : line.right;
            column = text ? text : "";
        };
        h.prepare_list = [](void* c, KingdomsListBox& list) {
            owner(c).rows.clear();
            list.item_count = 0;
        };
        h.place_row = [](void* c, KingdomsListBox& list, Window&) {
            auto& s = owner(c);
            s.rows.push_back(std::move(s.information->line));
            list.item_count = static_cast<int32_t>(s.rows.size());
        };
        h.key_count = [](void* c, int) {
            return static_cast<int32_t>(owner(c).information->bindings.size());
        };
        h.key_phrase = [](void* c, int index) {
            return owner(c).information->bindings.at(static_cast<size_t>(index)).right.c_str();
        };
        h.key_label = [](void* c, int index) {
            return owner(c).information->bindings.at(static_cast<size_t>(index)).left.c_str();
        };
        h.reserve_phrase = [](void* c, uint32_t bytes) {
            auto& line = owner(c).information->phrase;
            // A character of a language pack takes several bytes, and every one may end a row.
            constexpr std::size_t most_bytes = oa::base::text::longest_sequence + 1;
            line.assign(bytes * most_bytes + 1, '\0');
            return line.data();
        };
        h.release_phrase = [](void* c, char*) { owner(c).information->phrase.clear(); };
        h.measure_phrase = [](void* c, Ref, int width, char* text, int style) {
            auto& info = *owner(c).information;
            std::string broken(text);
            (void)fonts::break_text(info.font, info.metrics, width, broken, style);
            oa::base::text::copy_terminated({text, info.phrase.size()}, broken);
        };
        h.select_list = [](void* c, KingdomsListBox& list, int index) {
            auto& s = owner(c);
            auto& pattern = s.win(s.information->pattern);
            if (pattern.height <= 0 || list.window.height <= pattern.height)
                throw std::runtime_error("Invalid information row height.");
            s.list_slider = s.require(list.window, "slider", "Slider");
            const auto access = s.access();
            (void)access.remove_child(&list.window, &pattern);
            // The scrollbar occupies slot zero. Each read-only row shares
            // the column artwork of the installed template.
            for (int i = 0; i < list.item_count; ++i) {
                auto& row = s.win(s.pool.make<Window>());
                row.parent = s.pool.ref(&list.window);
                row.name = pattern.name;
                row.width = pattern.width;
                row.height = pattern.height;
                access.add_child(&list.window, &row);
            }
            list.selection = -1;
            ops::list_layout(&list, access);
            ops::list_box_select(&list, index, access);
        };
    }

    /// Binds the installed Game Information shell to a battle, or to the main
    /// menu's preview, which has no briefing.
    void open_list(
        AssetStore& assets,
        std::span<const Row> content,
        const std::string& language,
        std::string orders
    ) {
        connect_panels();
        connect_clicks();
        connect_dialog();
        connect_rows();
        auto& info = pool.get<frontend::GameInformation>(pool.make<frontend::GameInformation>());
        information = std::make_unique<Information>(assets, &info, modern_fonts);
        load_captions(language);
        add(load(store, "GameInformation.gui"), 0, 0, 0, pool.ref(&info));
        shell_count = controls.size();
        page_start = pool.used;
        for (const auto& row : content)
            match_rows.push_back({lookup(row.left.c_str()), lookup(row.right.c_str())});
        if (auto* briefing = find(info.window, "Briefing", "RadioButton")) {
            state(pool.ref(briefing), orders.empty() ? disabled : raised);
        }
        briefing_text = std::move(orders);
        clicks.strings = hooks.store;
        clicks.widget_class = [](void* c, Window* w, const char* name) -> uint8_t {
            auto& s = owner(c);
            return s.desk.hooks.is_class(c, s.pool.ref(w), name);
        };
        clicks.open_settings =
            [](void* c, frontend::InformationPage* page, frontend::GameInformation*) {
                return owner(c).select_list(page->panel, "gamesettings");
            };
        clicks.open_keys =
            [](void* c, frontend::InformationPage* page, frontend::GameInformation*) {
                return owner(c).select_list(page->panel, "keybindings");
            };
        clicks.open_briefing = [](void* c, screens::HelpPrefix* page, frontend::GameInformation*) {
            return owner(c).select_list(*page, "gameinfobriefing");
        };
        info.page = select_list(
            pool.get<frontend::InformationPage>(pool.make<frontend::InformationPage>()).panel,
            briefing_text.empty() ? "gamesettings" : "gameinfobriefing"
        );
    }

    /// Opens the selected panel on the shell's placement guide.
    Ref select_list(screens::HelpPrefix& page, std::string_view name) {
        auto& info = *information;
        dialog.current = pool.ref(&page);
        page_name = name;
        const bool briefing = name == "gameinfobriefing";
        const bool bindings = name == "keybindings";
        state(
            require(
                info.dialog->window,
                briefing   ? "Briefing"
                : bindings ? "KeyBindings"
                           : "GameSettings",
                "RadioButton"
            ),
            1
        );
        if (bindings) {
            auto& keys = pool.get<screens::KeyBindingsPage>(dialog.current);
            screens::build_key_bindings(keys, info.dialog->window, menu, panels);
            return dialog.current;
        }
        screens::build_panel_from_file(
            page, briefing ? "GameInfoBriefing.gui" : "GameSettings.gui", 1, menu, panels
        );
        auto& root = page.window;
        info.pattern =
            require(root, briefing ? "BriefingLineTemplate" : "SettingTemplate", "GroupBox");
        win(info.pattern).close = 1;
        auto& list = pool.get<KingdomsListBox>(
            require(root, briefing ? "Briefing" : "SettingsListbox", "ListBox")
        );
        list.hide_selection = 1;
        rows = page_rows(briefing);
        list.item_count = static_cast<int32_t>(rows.size());
        panels.select_list(this, list, 0);
        return dialog.current;
    }

    /// Gives the rows of the open page. A text wider than its label goes on in
    /// the rows below.
    /// @param briefing whether the page shows the briefing, not the settings
    std::vector<Row> page_rows(bool briefing) {
        const Ref label =
            require(win(information->pattern), briefing ? "BriefingText" : "Setting", "Static");
        std::vector<Row> lines;
        if (briefing)
            for (auto& line : wrapped(label, briefing_text))
                lines.push_back({{}, std::move(line)});
        else
            for (const auto& row : match_rows) {
                lines.push_back({row.left, {}});
                for (auto& line : wrapped(label, row.right)) {
                    if (!lines.back().right.empty())
                        lines.emplace_back();
                    lines.back().right = std::move(line);
                }
            }
        return lines;
    }

    /// Breaks a text into the lines one label can show. Empty lines are left out.
    /// @param id the label, whose font and width the lines take
    std::vector<std::string> wrapped(Ref id, std::string text) {
        auto& info = *information;
        info.read_font(widget(id).font.name.text);
        (void)fonts::break_text(info.font, info.metrics, win(id).width, text, 0);
        std::vector<std::string> lines;
        std::istringstream read(text);
        for (std::string line; std::getline(read, line);)
            if (!line.empty())
                lines.push_back(std::move(line));
        return lines;
    }

    /// Returns the shell currently receiving input.
    Window& shell() {
        if (keys_host)
            return win(keys_host);
        return information && information->dialog ? information->dialog->window : dialog.window;
    }

    void dismiss(frontend::KingdomsMesgBox& box) {
        frontend::ui_close_message_box(box, game, clicks);
        controls.resize(question_start);
        pool.used = question_mark;
        question = 0;
        answer = nullptr;
    }

    void activate(Ref id) {
        Dispatch dispatch(*this);
        if (question) {
            auto& box = pool.get<frontend::KingdomsMesgBox>(question);
            gui::WidgetHooks widgets{};
            widgets.context = this;
            widgets.store = desk.store;
            widgets.toolkit = &desk.hooks;
            widgets.desktop = desk.desktop;
            widgets.window_at = [](void* c, Ref source) { return &owner(c).win(source); };
            widgets.message_result = clicks.invoke_answer;
            const gui::WindowNotify notice{rules::activated_code, id, 0};
            gui::message_box_on_notify(box.window, box.answer, &notice, widgets);
            if (box.window.close)
                dismiss(box);
            return;
        }
        auto& item = widget(id);
        const messages::ControlClick event{rules::activated_code, id};
        if (keys_host && page_name == "keybindings") {
            if (item.name.text == "Ok") {
                if (confirm_keys())
                    win(keys_host).close = 1;
            } else if (item.name.text == "Cancel")
                win(keys_host).close = 1;
            return;
        }
        if (information && information->dialog) {
            replacing = item.kind == Kind::radio_button;
            frontend::ui_switch_game_information_page(*information->dialog, event, clicks);
            return;
        }
        const Ref page = dialog.current;
        if (item.kind == Kind::radio_button || item.name.text == "Ok" ||
            item.name.text == "Cancel") {
            if (item.kind == Kind::radio_button) {
                replacing = true;
            }
            frontend::ui_open_options_section(dialog, event, live, saved_music, 0, hooks);
            return;
        }
        if (page_name == "interfaceoptions")
            frontend::ui_apply_interface_options(
                pool.get<frontend::InterfaceMenu>(page), event, clicks
            );
        else if (page_name == "musicoptions")
            frontend::ui_apply_music_options(pool.get<frontend::MusicMenu>(page), event, clicks);
        else if (page_name == "soundoptions")
            frontend::ui_apply_sound_options(pool.get<frontend::SoundMenu>(page), event, clicks);
        else if (page_name == "visualoptions") {
            question_mark = pool.used;
            frontend::ui_apply_visual_defaults(
                pool.get<frontend::VisualPage>(page), event, 0, hooks
            );
        }
    }

    Ref hit(int x, int y) {
        auto test = [&](Window& w) { return pool.ref(ops::window_hit_test(&w, x, y, access())); };
        if (question)
            return test(win(question));
        // The list owns the help and input for its read-only rows. The
        // scrollbar takes precedence over the overlapping column artwork.
        if (list_slider) {
            auto& bar = win(list_slider);
            if (contains(bar, x, y))
                return test(bar);
            if (contains(win(bar.parent), x, y))
                return bar.parent;
        }
        if (auto id = test(win(dialog.current)))
            return id;
        return test(shell());
    }

    /// Finds the help of what is under a point. On a line of the game information it
    /// is the help of the line's column. The bare ground of a screen has none: the
    /// help text there names the buttons for Enter and Escape.
    std::string help_at(int x, int y) {
        const Ref id = hit(x, y);
        const bool ground = id == question || id == dialog.current || id == pool.ref(&shell());
        std::string help = id && !ground ? widget(id).help.text.text : std::string{};
        if (!information || keys_host || !list_slider || question || id != win(list_slider).parent)
            return help;
        auto& list = pool.get<KingdomsListBox>(id);
        for (const auto& c : controls) {
            const auto& column = win(c.ref);
            if (c.picture.kind != Kind::static_widget || !win(column.parent).close)
                continue;
            for (int i = 0; i < list.item_count; ++i) {
                const auto* line = ops::list_box_item(&list, i, access());
                Window shown = column;
                shown.top = line->top + column.top - win(column.parent).top;
                if (line->enabled && contains(shown, x, y))
                    help = c.picture.help.text.text;
            }
        }
        return help;
    }

    /// Moves the selection of an information page's list, and the shown rows with it.
    /// The rows never show the selection.
    /// @return whether the page has such a list and the key is one of its own
    bool list_key(int32_t code) {
        constexpr auto keys = rules::keys();
        if (question || keys_host || !list_slider ||
            (code != keys.up && code != keys.down && code != keys.page_up &&
             code != keys.page_down && code != keys.home && code != keys.end))
            return false;
        gui::ListSelectHooks hooks{};
        hooks.context = this;
        hooks.layout_slider = [](void* c, KingdomsListBox& list) {
            ops::list_layout(&list, owner(c).access());
        };
        hooks.notice_selection = [](void*, KingdomsListBox&) {};
        hooks.choose = [](void* c, KingdomsListBox& list, int32_t index) {
            ops::list_box_select(&list, index, owner(c).access());
        };
        const gui::WindowMessage press{gui::window_codes().key_down, code};
        auto& list = pool.get<KingdomsListBox>(win(list_slider).parent);
        return gui::list_box_on_key(list, &press, hooks, desk);
    }

    /// Presses and releases a button for a key, with the sounds of a click.
    void click(Ref id) {
        auto& w = win(id);
        (void)gui::press_button(desk, w);
        (void)gui::release_button(desk, w, {gui::window_codes().left_up, 0, w.left, w.top});
        if (pending)
            activate(std::exchange(pending, 0));
    }

    /// Repeats a held arrow or track until the pointer leaves it or is released.
    bool pulse() {
        auto* w = access().captured();
        if (!w || w->state_index != ops::face::pressed)
            return false;
        const auto& item = widget(pool.ref(w));
        const bool paging = item.kind == Kind::slider;
        if (!paging && (item.kind != Kind::scroll_button || item.name.text == "sbutton"))
            return false;
        auto& bar = slider(paging ? pool.ref(w) : w->parent);
        const int previous = bar.value;
        if (paging)
            ops::slider_pulse(&bar, access());
        else
            ops::window_notify_parent(w, rules::activated_code, 0, access());
        return bar.value != previous;
    }

    void press(int x, int y) {
        const Ref id = hit(x, y);
        focused_slider = 0;
        if (!id)
            return;
        auto& w = win(id);
        if (!w.state_index)
            return;
        auto& item = widget(id);
        if (item.kind == Kind::slider) {
            focused_slider = id;
            const gui::WindowMessage message{gui::window_codes().left_down, 0, x, y};
            (void)ops::slider_left_down(&slider(id), &message, access());
        } else if (item.kind == Kind::scroll_button) {
            focused_slider = w.parent;
            (void)ops::scroll_button_left_down(&w, rules::controls, access());
        } else if (item.kind == Kind::check_box) {
            (void)ops::check_box_left_down(&w, rules::controls, access());
        } else if (item.kind == Kind::radio_button || item.kind == Kind::button) {
            (void)gui::press_button(desk, w);
        }
    }

    void release(int x, int y) {
        Window* w = access().captured();
        if (!w)
            return;
        const auto id = pool.ref(w);
        const gui::WindowMessage message{gui::window_codes().left_up, 0, x, y};
        switch (widget(id).kind) {
        case Kind::slider:
            (void)ops::slider_left_up(&slider(id), access());
            break;
        case Kind::scroll_button:
            (void)gui::sbutton_handle_release(w, &message, access());
            break;
        case Kind::check_box:
            (void)ops::check_box_left_up(w, &message, rules::controls, access());
            break;
        case Kind::radio_button:
            (void)ops::radio_left_up(w, &message, rules::controls, access());
            if (!contains(*w, x, y))
                state(id, raised);
            break;
        default:
            (void)gui::release_button(desk, *w, message);
            break;
        }
        if (pending)
            activate(std::exchange(pending, 0));
    }

    void move(int x, int y) {
        if (auto* w = access().captured()) {
            auto id = pool.ref(w);
            const auto kind = widget(id).kind;
            constexpr uint32_t left_button = 1;
            pointer_move = {gui::window_codes().mouse_move, 0, x, y, left_button};
            if (kind == Kind::scroll_button)
                (void)gui::sbutton_track_pointer(w, &pointer_move, access());
            else if (kind == Kind::slider)
                (void)ops::slider_mouse_move(&slider(id), &pointer_move, access());
            else if (kind != Kind::check_box)
                state(id, contains(*w, x, y) ? ops::face::pressed : raised);
        }
        {
            auto& root = question ? win(question) : shell();
            if (auto* help = find(root, "HelpText", "Static"))
                label(pool.ref(help), help_at(x, y));
        }
    }

    Widget drawing() {
        Widget root;
        for (auto& c : controls) {
            auto& w = win(c.ref);
            if (w.close)
                continue;
            auto item = c.picture;
            item.x = w.left;
            item.y = w.top;
            item.state = w.state_index;
            item.enabled = w.enabled;
            if (item.kind == Kind::slider) {
                item.value = slider(c.ref).value;
                item.maximum = slider(c.ref).maximum;
                item.step = slider(c.ref).step;
            }
            if (list_slider && item.kind == Kind::static_widget && win(w.parent).close) {
                auto& list = pool.get<KingdomsListBox>(win(list_slider).parent);
                for (int i = 0; i < list.item_count; ++i) {
                    const auto* line = ops::list_box_item(&list, i, access());
                    if (!line->enabled)
                        continue;
                    const auto& row = rows.at(static_cast<size_t>(i));
                    item.y = line->top + w.top - win(w.parent).top;
                    caption(
                        item,
                        item.name.text == "Key" || item.name.text == "Attribute" ? row.left
                                                                                 : row.right
                    );
                    root.children.push_back(item);
                }
            } else
                root.children.push_back(std::move(item));
        }
        return root;
    }
};

Screen::Screen(
    const AssetStore& store,
    platform::Options& preferences,
    ScreenSizes sizes,
    std::filesystem::path player_keys
)
    : impl_(std::make_unique<Impl>(store)) {
    impl_->player_keys = std::move(player_keys);
    impl_->open(preferences, std::move(sizes));
}

Screen::Screen(
    AssetStore& store,
    std::span<const Row> rows,
    const std::string& language,
    std::string briefing,
    const text::modern::Hooks* modern_fonts
)
    : impl_(std::make_unique<Impl>(store)) {
    impl_->modern_fonts = modern_fonts;
    impl_->open_list(store, rows, language, std::move(briefing));
}

Screen::Screen(
    const AssetStore& store,
    std::filesystem::path player_keys,
    const std::string& language,
    const text::modern::Hooks* modern_fonts
)
    : impl_(std::make_unique<Impl>(store)) {
    impl_->modern_fonts = modern_fonts;
    impl_->open_keys(std::move(player_keys), language);
}

Screen::~Screen() = default;

void Screen::on_sound(std::function<void(const std::string&, bool)> play) {
    impl_->play = std::move(play);
}

void Screen::follow_speed(int32_t speed, std::function<int32_t(int32_t, int32_t)> step) {
    auto& s = *impl_;
    Impl::Dispatch dispatch(s);
    auto& page = s.pool.get<screens::InterfacePage>(s.dialog.current);
    s.pool.get<messages::InterfaceSettings>(page.options).game_speed = speed;
    s.refresh_interface(page);
    s.speed_step = std::move(step);
}

std::optional<int32_t> Screen::followed_speed() const {
    if (!impl_->speed_step)
        return std::nullopt;
    return impl_->pool.get<messages::InterfaceSettings>(impl_->live.interface_options).game_speed;
}

std::string_view Screen::page() const {
    return impl_->question ? "okcancel" : impl_->page_name;
}

Widget Screen::drawing() const {
    return impl_->drawing();
}

void Screen::press(int x, int y) {
    impl_->press(x, y);
}

void Screen::release(int x, int y) {
    impl_->release(x, y);
}

void Screen::move(int x, int y) {
    impl_->move(x, y);
}

bool Screen::covers(int x, int y) const {
    auto& s = *impl_;
    return contains(s.question ? s.win(s.question) : s.shell(), x, y);
}

bool Screen::pulse() {
    return impl_->pulse();
}

void Screen::arrow(bool increase) {
    // The keys of an information page move its list, not the list's slider.
    const bool list = impl_->list_slider && !impl_->keys_host;
    if (impl_->question || list || !impl_->focused_slider)
        return;
    constexpr auto keys = rules::keys();
    const auto code = gui::window_codes().key_down;
    const gui::WindowMessage message{code, increase ? keys.right : keys.left};
    (void)ops::slider_key_down(
        &impl_->slider(impl_->focused_slider),
        &message,
        keys,
        rules::slider_disabled_state,
        code,
        impl_->access()
    );
}

void Screen::key(int32_t code, bool shift, bool control, bool alt) {
    auto& s = *impl_;
    if (s.question) {
        Impl::Dispatch dispatch(s);
        auto& box = s.pool.get<frontend::KingdomsMesgBox>(s.question);
        const messages::ControlClick event{
            static_cast<uint32_t>(gui::window_codes().key_down), static_cast<Ref>(code)
        };
        (void)frontend::ui_message_box_result(box, event, s.clicks);
        if (s.pending)
            s.activate(std::exchange(s.pending, 0));
        else if (box.window.close)
            s.dismiss(box);
        return;
    }
    if (s.list_key(code))
        return;
    if (s.keys_host && s.page_name == "keybindings") {
        constexpr auto keys = rules::keys();
        if (code == keys.enter)
            (void)s.confirm_keys();
        else if (code == keys.escape)
            s.win(s.keys_host).close = 1;
        else
            s.offer_binding(battle_binding_code(code, shift, control, alt));
        return;
    }
    constexpr auto keys = rules::keys();
    if (code == keys.enter || code == keys.escape) {
        s.closing = true;
        s.click(
            s.require(s.shell(), !s.list_slider && code == keys.escape ? "Cancel" : "Ok", "Button")
        );
        s.closing = false;
    }
}

std::string Screen::take_note() {
    return std::exchange(impl_->note, {});
}

void Screen::finish(bool escape) {
    constexpr auto keys = rules::keys();
    key(escape ? keys.escape : keys.enter);
}

bool Screen::closed() const {
    return impl_->shell().close != 0;
}

bool Screen::accepted() const {
    return impl_->saved;
}

bool Screen::wrote_keys() const {
    return impl_->keys_written;
}

std::optional<Size> Screen::chosen_size() const {
    if (!impl_->size_chosen)
        return std::nullopt;
    const auto& v = impl_->pool.get<messages::VisualSettings>(impl_->live.visual);
    return Size{v.screen_width, v.screen_height};
}

bool Screen::hardware_cursor() const {
    return impl_->display.cursor_on != 0;
}
} // namespace oa::kingdoms::ui::screens_options
