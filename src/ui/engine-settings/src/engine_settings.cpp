// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/engine_settings.hpp"

#include "stored_words.hpp"

#include "oa/data/mod_profile.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/ui/kit/layout.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::engine_settings {

namespace mod_profile = oa::data::mod_profile;
namespace pad_controls = oa::ui::pad_controls;

static_assert(key::colour_vision == oa::present::colour_vision::kColourVisionKey);
static_assert(key::shape_cues == oa::present::colour_vision::kShapeCuesKey);
static_assert(
    static_cast<uint8_t>(ColourVision::off) ==
    static_cast<uint8_t>(oa::present::colour_vision::Mode::off)
);
static_assert(
    static_cast<uint8_t>(ColourVision::achromatopsia) ==
    static_cast<uint8_t>(oa::present::colour_vision::Mode::achromatopsia)
);
static_assert(default_unit_limit == oa::data::limits::UnitsPerPlayer{}.default_limit);
static_assert(lowest_stored_unit_limit == oa::data::limits::UnitsPerPlayer{}.minimum);
static_assert(lowest_stored_unit_limit <= lowest_unit_limit);
static_assert(oa::data::limits::UnitsPerPlayer{}.maximum <= highest_unit_limit);
static_assert(highest_offered_unit_limit({}) == highest_unit_limit);
static_assert(raspberry_pi_frame_rate >= lowest_frame_rate);
static_assert(raspberry_pi_frame_rate <= highest_frame_rate);
static_assert((raspberry_pi_frame_rate - lowest_frame_rate) % frame_rate_step == 0);
static_assert(light_machine_frame_rate >= lowest_frame_rate);
static_assert(light_machine_frame_rate <= highest_frame_rate);
static_assert((light_machine_frame_rate - lowest_frame_rate) % frame_rate_step == 0);
static_assert((highest_text_size - lowest_text_size) % text_size_step == 0);
static_assert((default_text_size - lowest_text_size) % text_size_step == 0);
static_assert(
    lowest_text_size <= oa::present::game_font_text_size &&
    oa::present::game_font_text_size <= highest_text_size
);

namespace {

using oa::platform::preferences::Values;

/// Numbers past this size, either side of 0, read as it: every setting's
/// range lies far inside it.
constexpr int64_t number_bound = 1'000'000'000;

/// The section of totala.ini that holds the unit limit.
constexpr std::string_view installation_section = "Preferences";
/// The key of totala.ini's unit limit.
constexpr std::string_view installation_unit_limit_key = "UnitLimit";

/// A number read from the start of a text, and how much of the text it took.
struct LeadingNumber {
    int64_t value{};      ///< the number, within -number_bound..number_bound
    std::size_t length{}; ///< characters taken: the sign and the digits
};

/// Reads the whole decimal number at the start of a text: an optional sign,
/// then digits.
///
/// @param text the text
/// @return the number, its size held to number_bound; nothing without a digit
std::optional<LeadingNumber> leading_number(std::string_view text) noexcept {
    std::size_t at = 0;
    const bool negative = !text.empty() && text.front() == '-';
    if (!text.empty() && (text.front() == '-' || text.front() == '+'))
        at = 1;
    const std::size_t first_digit = at;
    int64_t magnitude = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        magnitude = std::min(magnitude * 10 + (text[at] - '0'), number_bound);
        ++at;
    }
    if (at == first_digit)
        return std::nullopt;
    return LeadingNumber{negative ? -magnitude : magnitude, at};
}

/// Returns the number a preferences key holds.
///
/// @param values the preferences
/// @param key the key
/// @return the number; nothing when the key is absent or its whole value is
///     not a decimal number
std::optional<int64_t> stored_number(const Values& values, std::string_view key) {
    const auto found = values.find(std::string{key});
    if (found == values.end())
        return std::nullopt;
    const auto number = leading_number(found->second);
    if (!number || number->length != found->second.size())
        return std::nullopt;
    return number->value;
}

/// Returns a stored number clamped into a setting's range.
///
/// @param number the stored number
/// @param lowest the setting's lowest value
/// @param highest the setting's highest value
/// @return the value
template <typename Value>
Value clamped(int64_t number, Value lowest, Value highest) noexcept {
    return static_cast<Value>(
        std::clamp(number, static_cast<int64_t>(lowest), static_cast<int64_t>(highest))
    );
}

/// Returns the intensity an effect's keys hold: its percent key, clamped to
/// 0 to 200 and rounded to the nearest stop of 10, or else the On and Off
/// switch the effect had before, as 100 or 0.
///
/// @param values the preferences
/// @param intensity_key the key of the effect's percent
/// @param switch_key the key of the effect's earlier switch; empty for none
/// @return the intensity in percent; nothing when neither key holds a number
std::optional<uint32_t> stored_intensity(
    const Values& values, std::string_view intensity_key, std::string_view switch_key = {}
) {
    if (const auto number = stored_number(values, intensity_key))
        return static_cast<uint32_t>((clamped(*number, 0, 200) + 5) / 10 * 10);
    if (switch_key.empty())
        return std::nullopt;
    if (const auto number = stored_number(values, switch_key))
        return *number > 0 ? 100U : 0U;
    return std::nullopt;
}

/// Returns the anti-aliasing level a stored number reads as.
///
/// @param number the stored number
/// @return the highest level whose factor is not above `number`; off below 2
AntiAliasing anti_aliasing_from_number(int64_t number) noexcept {
    AntiAliasing level = AntiAliasing::off;
    for (const AntiAliasing candidate : anti_aliasing_levels)
        if (static_cast<int64_t>(candidate) <= number)
            level = candidate;
    return level;
}

/// Returns the span of Performance graph a stored number of seconds reads as.
///
/// @param number the stored number
/// @return the longest span not above `number`; two seconds below 5
FrameGraphSpan frame_graph_from_number(int64_t number) noexcept {
    FrameGraphSpan span = FrameGraphSpan::seconds_2;
    for (const FrameGraphSpan candidate : frame_graph_spans)
        if (static_cast<int64_t>(candidate) <= number)
            span = candidate;
    return span;
}

/// Returns a text with the spaces, tabs and carriage returns at its ends removed.
///
/// @param text the text
/// @return the trimmed text, a view into `text`
std::string_view trimmed(std::string_view text) noexcept {
    constexpr std::string_view blanks = " \t\r";
    const auto first = text.find_first_not_of(blanks);
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

/// Tells whether two names are the same, ignoring the case of ASCII letters.
///
/// @param left a name
/// @param right a name
/// @return true when they match
bool same_name(std::string_view left, std::string_view right) noexcept {
    const auto lower = [](char letter) {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    };
    return left.size() == right.size() &&
           std::equal(left.begin(), left.end(), right.begin(), [&](char a, char b) {
               return lower(a) == lower(b);
           });
}

/// Writes or erases one setting's key, as write_settings describes.
///
/// @param[in,out] values the preferences
/// @param key the setting's key
/// @param text the chosen value as stored
/// @param changed the chosen value differs from the one the dialog opened with
/// @param at_default the chosen value is the default
/// @param restored Restore defaults was pressed
void store(
    Values& values,
    std::string_view key,
    const std::string& text,
    bool changed,
    bool at_default,
    bool restored
) {
    if (restored && at_default)
        values.erase(std::string{key});
    else if (changed)
        values[std::string{key}] = text;
}

/// The stored text of the desktop's screen size.
constexpr std::string_view desktop_text = "desktop";

/// Returns a switch's stored text.
///
/// @param on the switch's state
/// @return "1" or "0"
std::string switch_text(bool on) {
    return on ? "1" : "0";
}

/// Tells whether a switch kept as the words on and off is on: a file type's,
/// or Record my games. Only the word off turns it off; a missing key, "on",
/// and any other text leave it on.
///
/// @param values the preferences
/// @param key the switch's key
/// @return false when the key's text is off
bool file_type_on(const oa::platform::preferences::Values& values, std::string_view key) {
    const auto found = values.find(std::string{key});
    return found == values.end() || found->second != "off";
}

/// The stored text of a switch kept as the words on and off.
///
/// @param on the switch's state
/// @return "on" or "off"
std::string file_type_text(bool on) {
    return on ? "on" : "off";
}

/// Returns the level of hardware acceleration a stored value reads as.
///
/// @param text the stored value
/// @return the level its word names; for a whole number, as the switch the
///     setting was before, Full above 0 and Off otherwise; nothing for any
///     other text
std::optional<HardwareAcceleration> stored_acceleration(std::string_view text) {
    if (const auto level = hardware_acceleration_from_text(text))
        return level;
    const auto number = leading_number(text);
    if (!number || number->length != text.size())
        return std::nullopt;
    return number->value > 0 ? HardwareAcceleration::full : HardwareAcceleration::off;
}

/// Returns the renderer the preferences keep: the renderer key's word, a
/// retired renderer's word read as the renderer that draws in its place,
/// else the renderer the hardware acceleration key the setting was before
/// stood for (renderer_for).
///
/// @param values the preferences
/// @return the renderer; nothing when neither key holds a value read so
std::optional<Renderer> stored_renderer(const oa::platform::preferences::Values& values) {
    if (const auto found = values.find(std::string{key::renderer}); found != values.end()) {
        if (const auto renderer = renderer_from_text(found->second))
            return renderer;
        if (const RetiredRenderer* const retired = retired_renderer(found->second))
            return retired->now;
    }
    if (const auto found = values.find(std::string{key::hardware_acceleration});
        found != values.end())
        if (const auto level = stored_acceleration(found->second))
            return renderer_for(*level);
    return std::nullopt;
}

/// A switch of the Language, the Touch, the Controller or the Game files
/// section: its key and the member of EngineSettings it is.
struct TextSwitch {
    std::string_view key;            ///< its preferences key
    bool EngineSettings::* member{}; ///< its value
};

/// The Language switches, read and written alike.
constexpr std::array<TextSwitch, 5> text_switches{{
    {key::modern_fonts, &EngineSettings::modern_fonts},
    {key::text_outline, &EngineSettings::text_outline},
    {key::text_shadow, &EngineSettings::text_shadow},
    {key::text_background, &EngineSettings::text_background},
    {key::unicode_chat, &EngineSettings::unicode_chat},
}};

/// The Touch and Game files sections' switches, read and written as the
/// Language ones.
constexpr std::array<TextSwitch, 3> touch_switches{{
    {key::touch_haptics, &EngineSettings::touch_haptics},
    {key::touch_left_handed, &EngineSettings::touch_left_handed},
    {key::game_files_backed_up, &EngineSettings::game_files_backed_up},
}};

/// Returns the key a profile's overrides are kept under.
///
/// @param profile_id the profile's id
/// @return key::hack_overrides followed by the id
std::string overrides_key(std::string_view profile_id) {
    return std::string{key::hack_overrides} + std::string{profile_id};
}

/// The Controller section's switches, read and written as the Touch ones.
constexpr std::array<TextSwitch, 3> pad_switches{{
    {key::pad_glide, &EngineSettings::pad_glide},
    {key::pad_magnetism, &EngineSettings::pad_magnetism},
    {key::pad_left_handed, &EngineSettings::pad_left_handed},
}};

/// Returns the choice a stored word names.
///
/// @param words the setting's choices and words
/// @param text the stored word
/// @return the choice; nothing for any other text
template <typename Choice, std::size_t Count>
std::optional<Choice>
choice_of_word(const std::array<ChoiceWord<Choice>, Count>& words, std::string_view text) noexcept {
    for (const ChoiceWord<Choice>& entry : words)
        if (entry.word == text)
            return entry.choice;
    return std::nullopt;
}

/// Reads a stored word into a setting, leaving it as it is when the key is
/// absent or holds any other text.
///
/// @param values the preferences
/// @param key the setting's key
/// @param words the setting's choices and words
/// @param[in,out] setting the setting
template <typename Choice, std::size_t Count>
void read_word(
    const Values& values,
    std::string_view key,
    const std::array<ChoiceWord<Choice>, Count>& words,
    Choice& setting
) {
    if (const auto found = values.find(std::string{key}); found != values.end())
        setting = choice_of_word(words, found->second).value_or(setting);
}

/// Writes or erases a setting kept as a word, as write_settings describes.
///
/// @param[in,out] values the preferences
/// @param key the setting's key
/// @param words the setting's choices and words
/// @param opened the setting when the dialog opened
/// @param chosen the setting the player keeps
/// @param at_default the default
/// @param restored Restore defaults was pressed
template <typename Choice, std::size_t Count>
void store_word(
    Values& values,
    std::string_view key,
    const std::array<ChoiceWord<Choice>, Count>& words,
    Choice opened,
    Choice chosen,
    Choice at_default,
    bool restored
) {
    store(
        values,
        key,
        std::string{word_of(words, chosen)},
        chosen != opened,
        chosen == at_default,
        restored
    );
}

/// Returns a stored access timing, or the default when the key cannot be read.
///
/// Zero stays zero when it means the system's own timing. Any other number
/// is held to the range.
///
/// @param values the preferences
/// @param key the key
/// @param absent the value used when the key is absent or not a whole number
/// @param least the lowest value of the range
/// @param most the highest value of the range
/// @param zero_is_system true when zero means the system's own timing
/// @return the timing, in the units the key stores
uint32_t access_number(
    const Values& values,
    std::string_view key,
    uint32_t absent,
    uint32_t least,
    uint32_t most,
    bool zero_is_system
) {
    const auto number = stored_number(values, key);
    if (!number)
        return absent;
    if (zero_is_system && *number <= 0)
        return 0;
    return clamped(*number, least, most);
}

/// Returns a stored number held to a setting's range and put on its nearest stop.
///
/// @param number the stored number
/// @param lowest the setting's lowest value, its first stop
/// @param highest the setting's highest value, a stop
/// @param step the stops' spacing
/// @return lowest to highest, a whole number of steps above lowest; half a step rounds up
constexpr uint32_t
on_stop(int64_t number, uint32_t lowest, uint32_t highest, uint32_t step) noexcept {
    const int64_t held = std::clamp(number, int64_t{lowest}, int64_t{highest});
    const int64_t steps = (held - lowest + step / 2) / step;
    return static_cast<uint32_t>(std::min(int64_t{lowest} + steps * step, int64_t{highest}));
}

static_assert(
    (pad_controls::highest_pointer_speed - pad_controls::lowest_pointer_speed) %
                pad_controls::pointer_speed_step ==
            0 &&
        (pad_controls::default_pointer_speed - pad_controls::lowest_pointer_speed) %
                pad_controls::pointer_speed_step ==
            0,
    "Pointer speed's stops run from its lowest to its highest, its default among them"
);
static_assert(
    (pad_controls::highest_gyro_speed - pad_controls::lowest_gyro_speed) %
                pad_controls::gyro_speed_step ==
            0 &&
        (pad_controls::default_gyro_speed - pad_controls::lowest_gyro_speed) %
                pad_controls::gyro_speed_step ==
            0,
    "Gyro speed's stops run from its lowest to its highest, its default among them"
);
static_assert(on_stop(62, lowest_frame_rate, highest_frame_rate, frame_rate_step) == 60);
static_assert(on_stop(63, lowest_frame_rate, highest_frame_rate, frame_rate_step) == 65);
static_assert(on_stop(240, lowest_frame_rate, highest_frame_rate, frame_rate_step) == 120);

/// Check for content updates' words, in the order the Downloads page lists them.
constexpr std::array<ChoiceWord<ContentCheck>, 3> content_check_words{{
    {ContentCheck::automatically, "automatically"},
    {ContentCheck::when_library_opens, "library"},
    {ContentCheck::never, "never"},
}};
/// Check for updates' words, in the order the Updates page lists them.
constexpr std::array<ChoiceWord<UpdateCheck>, 3> update_check_words{{
    {UpdateCheck::automatically, "automatically"},
    {UpdateCheck::when_asked, "when-asked"},
    {UpdateCheck::never, "never"},
}};
/// Graphics card's words, in the order the Graphics page lists them.
constexpr std::array<ChoiceWord<GraphicsCard>, 3> graphics_card_words{{
    {GraphicsCard::automatic, graphics_card_text(GraphicsCard::automatic)},
    {GraphicsCard::power_saving, graphics_card_text(GraphicsCard::power_saving)},
    {GraphicsCard::high_performance, graphics_card_text(GraphicsCard::high_performance)},
}};
/// Install updates' words, in the order the Updates page lists them.
constexpr std::array<ChoiceWord<UpdateInstall>, 2> update_install_words{{
    {UpdateInstall::ask, "ask"},
    {UpdateInstall::when_i_quit, "when-i-quit"},
}};

} // namespace

EngineSettings default_settings(const Inputs& inputs) {
    EngineSettings settings{};
    settings.escape_opens_menu = inputs.players_own_profile;
    // Full 3D for the player's own file on every machine: whether the
    // graphics card is used is decided apart, so the default never moves
    // with it.
    settings.set_renderer(inputs.players_own_profile ? Renderer::full_3d : Renderer::software);
    settings.sun_shadows = oa::present::renderer::sun_shadows_default(
        inputs.light_machine, renderer_info(settings.renderer).can
    );
    for (const EffectSlider& slider : effect_sliders)
        settings.*slider.percent =
            default_effect_intensity(slider.percent, settings.hardware_acceleration);
    // A game that keeps its own keys starts the sea as that game draws it:
    // none of the four water effects. Total Annihilation has no such keys
    // and keeps the sliders' defaults.
    if (!inputs.own_keys.empty()) {
        settings.water_ripples = 0;
        settings.coastal_waves = 0;
        settings.underwater_shimmer = 0;
        settings.naval_reflections = 0;
    }
    // A named file draws game text in the game's own fonts, and OA's own
    // screens in them too.
    settings.modern_fonts = inputs.players_own_profile;
    settings.look = inputs.players_own_profile ? Look::modern : Look::classic;
    // A named file plays in English, as the game does without a language on
    // its command line; the player's own follows the operating system.
    settings.language = inputs.players_own_profile
                            ? std::string(oa::data::languages::system_choice)
                            : std::string(oa::data::languages::english().tag);
    if (inputs.players_own_profile)
        settings.unit_limit =
            installation_unit_limit(inputs.installation_ini, inputs.units_per_player)
                .value_or(inputs.units_per_player.default_limit);
    else
        settings.unit_limit = inputs.units_per_player.default_limit;
    // Where the platform opens every window at native density, the setting
    // says so.
    settings.native_density = inputs.native_density_windows;
    if (inputs.players_own_profile && inputs.raspberry_pi) {
        settings.max_frame_rate = raspberry_pi_frame_rate;
        settings.anti_aliasing = AntiAliasing::off;
    }
    if (inputs.players_own_profile && inputs.light_machine) {
        settings.max_frame_rate = light_machine_frame_rate;
        settings.anti_aliasing = AntiAliasing::off;
        const bool small_desktop = inputs.desktop != desktop_screen_size &&
                                   (inputs.desktop.width < light_machine_screen_size.width ||
                                    inputs.desktop.height < light_machine_screen_size.height);
        settings.screen_size =
            small_desktop ? small_desktop_screen_size : light_machine_screen_size;
    }
    // A Steam Deck starts at its screen's own rate, with the touch controls
    // at the size that suits its small, dense screen.
    if (inputs.players_own_profile && inputs.steam_deck_panel_hz != 0) {
        settings.max_frame_rate = on_stop(
            inputs.steam_deck_panel_hz, lowest_frame_rate, highest_frame_rate, frame_rate_step
        );
        settings.touch_control_size = steam_deck_control_size;
    }
    // A game that keeps its own keys starts from the picture it already
    // draws. New unit shadows are off there: on would soften every aircraft
    // shadow in the pictures already checked. Coloured weapon lighting is off
    // there too: Full acceleration would otherwise light every weapon effect.
    // Fog of war stays Classic: the live drawer already paints the fog, and
    // Smooth would feather every sight edge. Heat distortion stays off:
    // Full acceleration would otherwise shimmer every weapon effect.
    // Zoomed out units stay rendered: dots would mark every far unit.
    if (!inputs.own_keys.empty()) {
        settings.new_unit_shadows = false;
        settings.weapon_lighting = 0;
        settings.fog_of_war = FogOfWar::classic;
        settings.heat_distortion = 0;
        settings.zoomed_out_units = ZoomedOutUnits::rendered;
    }
    // A game that keeps its own keys draws one picture a tick until the
    // player asks for more, does not move the view on a group's key, holds
    // the view on the map, leaves the pointer free, keeps playing when the
    // window loses focus, draws its battle panels at one size, and keeps
    // every recording, until the player says otherwise. Weapon lighting and
    // heat distortion stay at the percent already chosen when the renderer
    // changes. A game with no keys of its own keeps the shared defaults.
    if (!inputs.own_keys.empty()) {
        settings.smooth_motion = false;
        settings.group_keys_centre = GroupKeysCentre::never;
        settings.view_past_map_edge = ViewPastMapEdge::off;
        settings.window_edge = WindowEdge::free;
        settings.focus_lost = FocusLost::keep_playing;
        settings.hud_scaling = false;
        settings.replays_keep = ReplayKeep::forever;
        // Modern letters are off until the player turns them on. Text size
        // 100 and no outline, shadow or background is how a language pack
        // that forces the modern letters is drawn today.
        settings.modern_fonts = false;
        settings.interface_half_step = true;
        settings.text_outline = false;
        settings.text_shadow = false;
        settings.text_background = false;
        settings.text_size = 100;
    }
    return settings;
}

std::string screen_size_text(ScreenSize size) {
    if (size == desktop_screen_size)
        return std::string{desktop_text};
    return std::to_string(size.width) + "x" + std::to_string(size.height);
}

std::optional<ScreenSize> screen_size_from_text(std::string_view text) {
    if (text == desktop_text)
        return desktop_screen_size;
    const auto cross = text.find('x');
    if (cross == std::string_view::npos)
        return std::nullopt;
    // A side: digits alone, no leading zero, at least `least` and at most
    // longest_screen_side.
    const auto side = [](std::string_view digits, uint16_t least) -> std::optional<uint16_t> {
        if (digits.empty() || digits.size() > 5 || digits.front() == '0')
            return std::nullopt;
        uint32_t value = 0;
        for (const char digit : digits) {
            if (digit < '0' || digit > '9')
                return std::nullopt;
            value = value * 10 + static_cast<uint32_t>(digit - '0');
        }
        if (value < least || value > longest_screen_side)
            return std::nullopt;
        return static_cast<uint16_t>(value);
    };
    const auto width = side(text.substr(0, cross), smallest_screen_size.width);
    const auto height = side(text.substr(cross + 1), smallest_screen_size.height);
    if (!width || !height)
        return std::nullopt;
    return ScreenSize{*width, *height};
}

std::string edge_stickiness_text(uint32_t tenths) {
    return std::to_string(tenths / edge_stickiness_per_level) + "." +
           std::to_string(tenths % edge_stickiness_per_level);
}

std::optional<uint32_t> edge_stickiness_from_text(std::string_view text) noexcept {
    std::size_t at = 0;
    const bool negative = !text.empty() && text.front() == '-';
    if (!text.empty() && (text.front() == '-' || text.front() == '+'))
        at = 1;
    // The whole part, then at most one point and the fraction's digits.
    // Hundredths and beyond only round the tenths.
    int64_t whole = 0;
    std::size_t digits = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        whole = std::min(whole * 10 + (text[at] - '0'), number_bound);
        ++at;
        ++digits;
    }
    int64_t tenths = 0;
    int64_t hundredths = 0;
    if (at < text.size() && text[at] == '.') {
        ++at;
        std::size_t place = 0;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
            if (place == 0)
                tenths = text[at] - '0';
            else if (place == 1)
                hundredths = text[at] - '0';
            ++place;
            ++at;
            ++digits;
        }
    }
    if (digits == 0 || at != text.size())
        return std::nullopt;
    int64_t level = whole * edge_stickiness_per_level + tenths + (hundredths >= 5 ? 1 : 0);
    if (negative)
        level = -level;
    return static_cast<uint32_t>(
        std::clamp(level, int64_t{lowest_edge_stickiness}, int64_t{highest_edge_stickiness})
    );
}

std::string_view hardware_acceleration_text(HardwareAcceleration level) noexcept {
    switch (level) {
    case HardwareAcceleration::off:
        return "off";
    case HardwareAcceleration::basic:
        return "basic";
    case HardwareAcceleration::full:
        return "full";
    }
    return {};
}

std::optional<HardwareAcceleration>
hardware_acceleration_from_text(std::string_view text) noexcept {
    for (const HardwareAcceleration level : hardware_acceleration_levels)
        if (text == hardware_acceleration_text(level))
            return level;
    return std::nullopt;
}

std::string_view menu_scaling_text(MenuScaling scaling) noexcept {
    switch (scaling) {
    case MenuScaling::sharp:
        return "sharp";
    case MenuScaling::whole_steps:
        return "whole-steps";
    case MenuScaling::unfiltered:
        return "unfiltered";
    }
    return {};
}

std::optional<MenuScaling> menu_scaling_from_text(std::string_view text) noexcept {
    for (const MenuScaling scaling : menu_scaling_choices)
        if (text == menu_scaling_text(scaling))
            return scaling;
    return std::nullopt;
}

std::string_view interface_size_text(InterfaceSize size) noexcept {
    switch (size) {
    case InterfaceSize::automatic:
        return "automatic";
    case InterfaceSize::size_100:
        return "100";
    case InterfaceSize::size_150:
        return "150";
    case InterfaceSize::size_200:
        return "200";
    case InterfaceSize::size_300:
        return "300";
    case InterfaceSize::size_400:
        return "400";
    }
    return {};
}

int32_t layer_interface_percent(InterfaceSize size, bool modern_fonts) noexcept {
    if (size == InterfaceSize::automatic && modern_fonts)
        return kit::auto_with_fraction_percent;
    return interface_size_percent(interface_size_with_fonts(size, modern_fonts));
}

std::optional<InterfaceSize> interface_size_from_text(std::string_view text) noexcept {
    for (const InterfaceSize size : interface_size_choices)
        if (text == interface_size_text(size))
            return size;
    return std::nullopt;
}

std::string_view cursor_size_text(CursorSize size) noexcept {
    switch (size) {
    case CursorSize::size_100:
        return "100";
    case CursorSize::size_150:
        return "150";
    case CursorSize::size_200:
        return "200";
    case CursorSize::size_300:
        return "300";
    case CursorSize::size_400:
        return "400";
    }
    return {};
}

std::optional<CursorSize> cursor_size_from_text(std::string_view text) noexcept {
    for (const CursorSize size : cursor_size_choices)
        if (text == cursor_size_text(size))
            return size;
    return std::nullopt;
}

std::string_view touch_drag_text(TouchDrag drag) noexcept {
    switch (drag) {
    case TouchDrag::automatic:
        return "automatic";
    case TouchDrag::box:
        return "box";
    case TouchDrag::scroll:
        return "scroll";
    }
    return {};
}

std::optional<TouchDrag> touch_drag_from_text(std::string_view text) noexcept {
    for (const TouchDrag drag : touch_drag_choices)
        if (text == touch_drag_text(drag))
            return drag;
    return std::nullopt;
}

std::string_view touch_latches_text(TouchLatches latches) noexcept {
    switch (latches) {
    case TouchLatches::stay_on:
        return "stay-on";
    case TouchLatches::one_action:
        return "one-action";
    }
    return {};
}

std::optional<TouchLatches> touch_latches_from_text(std::string_view text) noexcept {
    for (const TouchLatches latches : touch_latches_choices)
        if (text == touch_latches_text(latches))
            return latches;
    return std::nullopt;
}

void follow_acceleration_with_effects(
    EngineSettings& settings, HardwareAcceleration before
) noexcept {
    const bool was_full = before == HardwareAcceleration::full;
    const bool is_full = settings.hardware_acceleration == HardwareAcceleration::full;
    if (was_full == is_full)
        return;
    for (const EffectSlider& slider : effect_sliders)
        if (slider.follows_acceleration)
            settings.*slider.percent =
                default_effect_intensity(slider.percent, settings.hardware_acceleration);
}

void follow_acceleration_with_unset_effects(
    EngineSettings& settings, const Values& values, HardwareAcceleration acceleration
) {
    const auto follow = [&](uint32_t EngineSettings::* percent,
                            std::string_view intensity_key,
                            std::string_view switch_key) {
        if (!stored_intensity(values, intensity_key, switch_key))
            settings.*percent = default_effect_intensity(percent, acceleration);
    };
    follow(&EngineSettings::weapon_lighting, key::weapon_lighting_intensity, key::weapon_lighting);
    follow(
        &EngineSettings::nanolathe_lighting,
        key::nanolathe_lighting_intensity,
        key::nanolathe_lighting
    );
    follow(&EngineSettings::wreck_glow, key::wreck_glow_intensity, key::wreck_glow);
    follow(&EngineSettings::heat_distortion, key::heat_distortion_intensity, key::heat_distortion);
}

void read_replays_settings(
    const oa::platform::preferences::Values& values, EngineSettings& settings
) {
    settings.replays_record = file_type_on(values, key::replays_record);
    settings.replays_keep = ReplayKeep::thirty_days;
    read_word(values, key::replays_keep, replay_keep_words, settings.replays_keep);
    settings.replays_open_files = file_type_on(values, key::replays_open_files);
}

void restore_own_replay_keep(
    const oa::platform::preferences::Values& values,
    EngineSettings& settings,
    std::string_view own_keys
) {
    if (own_keys.empty())
        return;
    // read_replays_settings always starts from the shared span. A game that
    // keeps its own span starts again from that game's default, then reads
    // the prefixed key. The shared key is left as the other game stored it.
    Inputs inputs{};
    inputs.own_keys = own_keys;
    settings.replays_keep = default_settings(inputs).replays_keep;
    read_word(
        values, kept_key(key::replays_keep, own_keys), replay_keep_words, settings.replays_keep
    );
}

/// The settings each game keeps for itself (Inputs::own_keys).
constexpr std::array own_settings{
    key::path_search_nodes,
    key::enhanced_mode,
    key::hardware_cursor,
    key::developer_mode,
    key::frame_stats,
    key::frame_graph,
    key::smooth_motion,
    key::new_unit_shadows,
    key::explosion_flash,
    key::weapon_lighting,
    key::weapon_lighting_intensity,
    key::fog_of_war,
    key::heat_distortion,
    key::heat_distortion_intensity,
    key::lighter_far_units,
    key::zoomed_out_units,
    key::zoomed_out_after,
    key::water_ripples_intensity,
    key::coastal_waves_intensity,
    key::underwater_shimmer_intensity,
    key::naval_reflections_intensity,
    key::group_keys_centre,
    key::view_past_map_edge,
    key::window_edge,
    key::focus_lost,
    key::hud_scaling,
    key::replays_keep,
    key::modern_fonts,
    key::text_outline,
    key::text_shadow,
    key::text_background,
    key::text_size,
};

std::string kept_key(std::string_view name, std::string_view own_keys) {
    constexpr std::string_view shared{"open-annihilation."};
    if (own_keys.empty() || std::ranges::find(own_settings, name) == own_settings.end())
        return std::string(name);
    return std::string(own_keys).append(name.substr(shared.size()));
}

EngineSettings read_settings(
    const oa::platform::preferences::Values& values, const Inputs& inputs, bool switch_alt
) {
    EngineSettings settings = default_settings(inputs);
    settings.switch_alt = switch_alt;
    const auto own = [&inputs](std::string_view name) { return kept_key(name, inputs.own_keys); };
    if (const auto number = stored_number(values, own(key::enhanced_mode)))
        settings.enhanced_mode = *number > 0;
    if (const auto number = stored_number(values, own(key::path_search_nodes)))
        settings.path_search_nodes =
            clamped(*number, base_path_search_nodes, highest_path_search_nodes);
    if (const auto number = stored_number(values, key::wheel_zoom))
        settings.wheel_zoom = *number > 0;
    if (const auto number = stored_number(values, key::keys_show_on_buttons))
        settings.show_keys_on_buttons = *number > 0;
    if (const auto number = stored_number(values, key::sticky_modifiers))
        settings.sticky_modifiers = *number > 0;
    if (const auto number = stored_number(values, key::pointer_keys))
        settings.pointer_keys = *number > 0;
    if (const auto number = stored_number(values, key::hold_to_confirm))
        settings.hold_to_confirm = *number > 0;
    if (const auto number = stored_number(values, key::edge_scroll))
        settings.edge_scroll = *number > 0;
    if (const auto number = stored_number(values, key::move_overlays))
        settings.move_overlays = *number > 0;
    read_word(values, key::colour_vision, colour_vision_words, settings.colour_vision);
    if (const auto number = stored_number(values, key::shape_cues))
        settings.shape_cues = *number > 0;
    if (settings.colour_vision == ColourVision::achromatopsia)
        settings.shape_cues = true;
    read_word(values, key::screen_reader, screen_reader_words, settings.screen_reader);
    read_word(values, key::speak_chat, speak_chat_words, settings.speak_chat);
    if (const auto found = values.find(std::string{key::speak_lobby}); found != values.end())
        settings.speak_lobby = found->second != "0";
    if (const auto found = values.find(std::string{key::speak_ticker}); found != values.end())
        settings.speak_ticker = found->second == "1";
    if (const auto number = stored_number(values, key::always_show_focus))
        settings.always_show_focus = *number > 0;
    read_word(values, key::order_wheel, order_wheel_words, settings.order_wheel);
    read_word(values, key::max_zoom_out, zoom_out_words, settings.max_zoom_out);
    read_word(values, key::max_zoom_in, zoom_in_words, settings.max_zoom_in);
    read_word(
        values, own(key::view_past_map_edge), view_past_map_edge_words, settings.view_past_map_edge
    );
    read_word(values, own(key::window_edge), window_edge_words, settings.window_edge);
    if (const auto found = values.find(std::string{key::edge_stickiness}); found != values.end())
        settings.edge_stickiness =
            edge_stickiness_from_text(found->second).value_or(settings.edge_stickiness);
    if (const auto number = stored_number(values, key::middle_click_pan))
        settings.middle_click_pan = *number > 0;
    if (const auto number = stored_number(values, key::invert_3d_camera_pan))
        settings.invert_3d_camera_pan = *number > 0;
    if (const auto number = stored_number(values, key::invert_3d_camera_rotation))
        settings.invert_3d_camera_rotation = *number > 0;
    if (const auto number = stored_number(values, key::invert_mouse_zoom))
        settings.invert_mouse_zoom = *number > 0;
    if (const auto number = stored_number(values, key::escape_opens_menu))
        settings.escape_opens_menu = *number > 0;
    if (const auto number = stored_number(values, key::play_any_game))
        settings.play_any_game = *number > 0;
    read_word(
        values, own(key::group_keys_centre), group_keys_centre_words, settings.group_keys_centre
    );
    read_word(
        values, key::double_click_selects, double_click_selects_words, settings.double_click_selects
    );
    read_word(values, own(key::focus_lost), focus_lost_words, settings.focus_lost);
    settings.unit_limit = clamped(
        settings.unit_limit,
        inputs.units_per_player.minimum,
        highest_offered_unit_limit(inputs.units_per_player, settings.enhanced_mode)
    );
    if (const auto number = stored_number(values, key::unit_limit))
        settings.unit_limit = clamped(
            *number,
            inputs.units_per_player.minimum,
            highest_offered_unit_limit(inputs.units_per_player, settings.enhanced_mode)
        );
    if (const auto number = stored_number(values, key::max_frame_rate))
        settings.max_frame_rate = clamped(*number, lowest_frame_rate, highest_frame_rate);
    if (const auto number = stored_number(values, key::anti_aliasing))
        settings.anti_aliasing = anti_aliasing_from_number(*number);
    if (const auto number = stored_number(values, own(key::frame_stats)))
        settings.frame_stats = *number > 0;
    if (const auto number = stored_number(values, own(key::frame_graph)))
        settings.frame_graph = frame_graph_from_number(*number);
    if (const auto found = values.find(std::string{key::screen_size}); found != values.end())
        settings.screen_size = screen_size_from_text(found->second).value_or(settings.screen_size);
    settings.set_renderer(stored_renderer(values).value_or(settings.renderer));
    read_word(values, key::graphics_card, graphics_card_words, settings.graphics_card);
    if (const auto number = stored_number(values, key::vertical_sync))
        settings.vertical_sync = *number > 0;
    if (const auto number = stored_number(values, key::allow_full_3d))
        settings.allow_full_3d = *number > 0;
    if (const auto number = stored_number(values, key::unlocked_camera))
        settings.unlocked_camera = *number > 0;
    if (const auto number = stored_number(values, own(key::smooth_motion)))
        settings.smooth_motion = *number > 0;
    if (const auto number = stored_number(values, own(key::lighter_far_units)))
        settings.lighter_far_units = *number > 0;
    if (const auto number = stored_number(values, own(key::new_unit_shadows)))
        settings.new_unit_shadows = *number > 0;
    if (const auto number = stored_number(values, key::sun_shadows))
        settings.sun_shadows = *number > 0;
    if (const auto number = stored_number(values, key::shader_packages))
        settings.shader_packages = *number > 0;
    // An effect with no stored percent follows the stored acceleration.
    const auto unset_effect = [&](uint32_t EngineSettings::* percent) {
        return default_effect_intensity(percent, settings.hardware_acceleration);
    };
    if (const auto stored = stored_intensity(
            values, own(key::weapon_lighting_intensity), own(key::weapon_lighting)
        ))
        settings.weapon_lighting = *stored;
    else if (inputs.own_keys.empty())
        settings.weapon_lighting = unset_effect(&EngineSettings::weapon_lighting);
    else
        settings.weapon_lighting = 0;
    settings.nanolathe_lighting =
        stored_intensity(values, key::nanolathe_lighting_intensity, key::nanolathe_lighting)
            .value_or(unset_effect(&EngineSettings::nanolathe_lighting));
    settings.wreck_glow = stored_intensity(values, key::wreck_glow_intensity, key::wreck_glow)
                              .value_or(unset_effect(&EngineSettings::wreck_glow));
    settings.water_ripples = stored_intensity(values, own(key::water_ripples_intensity))
                                 .value_or(settings.water_ripples);
    settings.coastal_waves = stored_intensity(values, own(key::coastal_waves_intensity))
                                 .value_or(settings.coastal_waves);
    settings.underwater_shimmer = stored_intensity(values, own(key::underwater_shimmer_intensity))
                                      .value_or(settings.underwater_shimmer);
    settings.naval_reflections = stored_intensity(values, own(key::naval_reflections_intensity))
                                     .value_or(settings.naval_reflections);
    if (const auto stored = stored_intensity(
            values, own(key::heat_distortion_intensity), own(key::heat_distortion)
        ))
        settings.heat_distortion = *stored;
    else if (inputs.own_keys.empty())
        settings.heat_distortion = unset_effect(&EngineSettings::heat_distortion);
    else
        settings.heat_distortion = 0;

    if (const auto found = values.find(std::string{key::menu_scaling}); found != values.end())
        settings.menu_scaling =
            menu_scaling_from_text(found->second).value_or(settings.menu_scaling);
    if (const auto number = stored_number(values, key::native_density))
        settings.native_density = inputs.native_density_windows || *number > 0;
    read_word(values, own(key::explosion_flash), explosion_flash_words, settings.explosion_flash);
    read_word(values, own(key::fog_of_war), fog_of_war_words, settings.fog_of_war);
    read_word(
        values, own(key::zoomed_out_units), zoomed_out_units_words, settings.zoomed_out_units
    );
    read_word(
        values, own(key::zoomed_out_after), zoomed_out_after_words, settings.zoomed_out_after
    );
    read_word(values, key::window_frame, window_frame_words, settings.window_frame);
    read_word(values, key::window_size, window_size_words, settings.window_size);
    read_word(values, key::look, look_words, settings.look);
    if (const auto number = stored_number(values, own(key::hud_scaling)))
        settings.hud_scaling = *number > 0;
    if (const auto found = values.find(std::string{key::interface_size}); found != values.end())
        settings.interface_size =
            interface_size_from_text(found->second).value_or(settings.interface_size);
    if (const auto found = values.find(std::string{key::cursor_size}); found != values.end())
        settings.cursor_size = cursor_size_from_text(found->second).value_or(settings.cursor_size);
    if (const auto number = stored_number(values, own(key::hardware_cursor)))
        settings.hardware_cursor = *number > 0;
    if (const auto number = stored_number(values, key::build_cards))
        settings.build_cards = *number > 0;
    for (const TextSwitch& entry : text_switches)
        if (const auto number = stored_number(values, own(entry.key)))
            settings.*entry.member = *number > 0;
    // 150% is drawn in the modern fonts: read with them off, it is 100%.
    // A game that keeps its own text rows still offers 150% with them off.
    if (inputs.own_keys.empty())
        settings.interface_size =
            interface_size_with_fonts(settings.interface_size, settings.modern_fonts);
    if (const auto number = stored_number(values, own(key::text_size)))
        settings.text_size = clamped(*number, lowest_text_size, highest_text_size);
    settings.language = stored_language(values, inputs.players_own_profile);
    if (inputs.own_keys.empty())
        settings.picked_mod_folder = remembered_picked_folder(values);
    if (const auto found = values.find(std::string{key::mod_directory});
        inputs.own_keys.empty() && found != values.end()) {
        settings.mod_folder = found->second;
        // A folder the game folder does not offer was picked: it is kept as
        // the picked one, which the Library lists.
        if (!settings.mod_folder.empty() &&
            std::find(inputs.mod_folders.begin(), inputs.mod_folders.end(), settings.mod_folder) ==
                inputs.mod_folders.end())
            settings.picked_mod_folder = settings.mod_folder;
    }
    if (const auto number = stored_number(values, own(key::developer_mode)))
        settings.developer_mode = *number > 0;
    if (const auto found = values.find(std::string{key::touch_drag}); found != values.end())
        settings.touch_drag = touch_drag_from_text(found->second).value_or(settings.touch_drag);
    if (const auto number = stored_number(values, key::touch_hold_delay))
        settings.touch_hold_ms = snapped_touch_hold_ms(*number);
    if (const auto found = values.find(std::string{key::touch_latches}); found != values.end())
        settings.touch_latches =
            touch_latches_from_text(found->second).value_or(settings.touch_latches);
    for (const TextSwitch& entry : touch_switches)
        if (const auto number = stored_number(values, entry.key))
            settings.*entry.member = *number > 0;
    read_word(values, key::touch_control_size, control_size_words, settings.touch_control_size);
    read_word(values, key::pad_scheme, scheme_words, settings.pad_scheme);
    read_word(values, key::pad_right_trackpad, right_trackpad_words, settings.pad_right_trackpad);
    if (const auto number = stored_number(values, key::pad_pointer_speed))
        settings.pad_pointer_speed = on_stop(
            *number,
            pad_controls::lowest_pointer_speed,
            pad_controls::highest_pointer_speed,
            pad_controls::pointer_speed_step
        );
    read_word(values, key::pad_acceleration, acceleration_words, settings.pad_acceleration);
    read_word(values, key::pad_right_stick, right_stick_words, settings.pad_right_stick);
    read_word(values, key::pad_gyro, gyro_words, settings.pad_gyro);
    if (const auto number = stored_number(values, key::pad_gyro_speed))
        settings.pad_gyro_speed = on_stop(
            *number,
            pad_controls::lowest_gyro_speed,
            pad_controls::highest_gyro_speed,
            pad_controls::gyro_speed_step
        );
    read_word(values, key::pad_haptics, haptics_words, settings.pad_haptics);
    read_word(values, key::pad_prompts, prompts_words, settings.pad_prompts);
    for (const TextSwitch& entry : pad_switches)
        if (const auto number = stored_number(values, entry.key))
            settings.*entry.member = *number > 0;
    if (!inputs.profile_id.empty())
        if (const auto found = values.find(overrides_key(inputs.profile_id)); found != values.end())
            settings.hack_overrides = mod_profile::read_overrides(found->second);
    // Unknown text leaves the default read_settings started from.
    read_word(values, key::content_check, content_check_words, settings.content_check);
    read_word(values, key::update_check, update_check_words, settings.update_check);
    if (const auto number = stored_number(values, key::update_download))
        settings.update_download = *number > 0;
    read_word(values, key::update_install, update_install_words, settings.update_install);
    read_word(values, key::update_channel, update_channel_words, settings.update_channel);
    settings.file_type_oamod = file_type_on(values, key::file_type_oamod);
    settings.file_type_oamap = file_type_on(values, key::file_type_oamap);
    settings.file_type_oalang = file_type_on(values, key::file_type_oalang);
    settings.file_type_oareg = file_type_on(values, key::file_type_oareg);
    settings.file_type_oamut = file_type_on(values, key::file_type_oamut);
    settings.file_type_oabrain = file_type_on(values, key::file_type_oabrain);
    settings.file_type_oakeys = file_type_on(values, key::file_type_oakeys);
    settings.file_type_oalaunch = file_type_on(values, key::file_type_oalaunch);
    read_replays_settings(values, settings);
    restore_own_replay_keep(values, settings, inputs.own_keys);
    settings.slow_keys_ms = access_number(values, key::access_slow_keys, 0, 0, 1000, false);
    settings.bounce_keys_ms = access_number(values, key::access_bounce_keys, 0, 0, 1000, false);
    settings.double_press_ms = access_number(values, key::access_double_press, 0, 200, 1000, true);
    settings.long_press_ms = access_number(values, key::access_long_press, 500, 200, 1000, false);
    settings.repeat_delay_ms = access_number(values, key::access_repeat_delay, 0, 150, 1000, true);
    settings.repeat_rate = access_number(values, key::access_repeat_rate, 0, 2, 30, true);
    settings.drag_threshold = access_number(values, key::access_drag_threshold, 32, 32, 96, false);
    // A pack is off only for a stored 0, or a number below it. The keys come
    // in order, so the ids do.
    for (auto pack = values.lower_bound(std::string{key::graphics_pack_prefix});
         pack != values.end() && pack->first.starts_with(key::graphics_pack_prefix);
         ++pack) {
        const std::string_view id =
            std::string_view{pack->first}.substr(key::graphics_pack_prefix.size());
        const auto number = stored_number(values, pack->first);
        if (!id.empty() && number && *number <= 0)
            settings.graphics_packs_off.emplace_back(id);
    }
    return settings;
}

const RetiredRenderer* move_retired_renderer(oa::platform::preferences::Values& values) {
    const auto found = values.find(std::string{key::renderer});
    if (found == values.end())
        return nullptr;
    const RetiredRenderer* const retired = retired_renderer(found->second);
    if (retired == nullptr)
        return nullptr;
    found->second = std::string{renderer_text(retired->now)};
    values[std::string{key::renderer_note}] = std::string{retired->word};
    return retired;
}

const RetiredRenderer* noted_retired_renderer(const oa::platform::preferences::Values& values) {
    const auto found = values.find(std::string{key::renderer_note});
    return found == values.end() ? nullptr : retired_renderer(found->second);
}

ExplosionFlash
explosion_flash_drawn(const oa::data::mod_profile::UiRules& ui, ExplosionFlash player) noexcept {
    // Each level by its strength, so that the lower one wins.
    const auto strength = [](ExplosionFlash level) {
        switch (level) {
        case ExplosionFlash::off:
            return 0;
        case ExplosionFlash::reduced:
            return 1;
        case ExplosionFlash::full:
            break;
        }
        return 2;
    };
    ExplosionFlash designed = ExplosionFlash::full;
    if (ui.explosion_flash.enabled) {
        switch (ui.explosion_flash.level) {
        case mod_profile::UiExplosionFlashLevel::off:
            designed = ExplosionFlash::off;
            break;
        case mod_profile::UiExplosionFlashLevel::reduced:
            designed = ExplosionFlash::reduced;
            break;
        case mod_profile::UiExplosionFlashLevel::full:
            break;
        }
    }
    return strength(designed) < strength(player) ? designed : player;
}

bool forget_renderer_note(oa::platform::preferences::Values& values) {
    return values.erase(std::string{key::renderer_note}) != 0;
}

bool graphics_pack_on(const EngineSettings& settings, std::string_view id) noexcept {
    return !std::binary_search(
        settings.graphics_packs_off.begin(), settings.graphics_packs_off.end(), id, std::less<>{}
    );
}

void set_graphics_pack(EngineSettings& settings, std::string_view id, bool on) {
    if (id.empty())
        return;
    auto& off = settings.graphics_packs_off;
    const auto place = std::lower_bound(off.begin(), off.end(), id, std::less<>{});
    const bool listed = place != off.end() && *place == id;
    if (on && listed)
        off.erase(place);
    else if (!on && !listed)
        off.emplace(place, id);
}

void write_settings(
    oa::platform::preferences::Values& values,
    const EngineSettings& opened,
    const EngineSettings& chosen,
    const EngineSettings& defaults,
    bool restored,
    std::string_view profile_id,
    std::string_view own_keys
) {
    const auto own = [own_keys](std::string_view name) { return kept_key(name, own_keys); };
    // No mod, and no picked folder, is stored as no key, never as an empty
    // path.
    const auto store_folder = [&values](std::string_view key, const std::string& folder) {
        if (folder.empty())
            values.erase(std::string{key});
        else
            values[std::string{key}] = folder;
    };
    if (own_keys.empty()) {
        if ((restored && chosen.mod_folder == defaults.mod_folder) ||
            chosen.mod_folder != opened.mod_folder)
            store_folder(key::mod_directory, chosen.mod_folder);
        if (chosen.picked_mod_folder != opened.picked_mod_folder)
            store_folder(key::picked_mod_directory, chosen.picked_mod_folder);
        // A picked folder is forgotten once it is no longer the mod stored.
        if (remembered_picked_folder(values).empty())
            values.erase(std::string{key::picked_mod_directory});
    }
    store(
        values,
        own(key::enhanced_mode),
        switch_text(chosen.enhanced_mode),
        chosen.enhanced_mode != opened.enhanced_mode,
        chosen.enhanced_mode == defaults.enhanced_mode,
        restored
    );
    store(
        values,
        own(key::path_search_nodes),
        std::to_string(chosen.path_search_nodes),
        chosen.path_search_nodes != opened.path_search_nodes,
        chosen.path_search_nodes == defaults.path_search_nodes,
        restored
    );
    store(
        values,
        key::wheel_zoom,
        switch_text(chosen.wheel_zoom),
        chosen.wheel_zoom != opened.wheel_zoom,
        chosen.wheel_zoom == defaults.wheel_zoom,
        restored
    );
    store(
        values,
        key::keys_show_on_buttons,
        switch_text(chosen.show_keys_on_buttons),
        chosen.show_keys_on_buttons != opened.show_keys_on_buttons,
        chosen.show_keys_on_buttons == defaults.show_keys_on_buttons,
        restored
    );
    // A mod's layout is kept under its id. The base game, and a dialog with
    // no mod, leave that family of keys alone.
    if (!profile_id.empty() && profile_id != mod_profile::base_game_id) {
        const std::string layout_key =
            std::string(key::keys_layout) + "." + std::string(profile_id);
        const bool same = chosen.key_layout_for_mod.empty() || chosen.key_layout_for_mod == "same";
        store(
            values,
            layout_key,
            same ? std::string("same") : chosen.key_layout_for_mod,
            chosen.key_layout_for_mod != opened.key_layout_for_mod,
            same,
            restored
        );
    }
    store(
        values,
        key::sticky_modifiers,
        switch_text(chosen.sticky_modifiers),
        chosen.sticky_modifiers != opened.sticky_modifiers,
        chosen.sticky_modifiers == defaults.sticky_modifiers,
        restored
    );
    store(
        values,
        key::pointer_keys,
        switch_text(chosen.pointer_keys),
        chosen.pointer_keys != opened.pointer_keys,
        chosen.pointer_keys == defaults.pointer_keys,
        restored
    );
    store(
        values,
        key::hold_to_confirm,
        switch_text(chosen.hold_to_confirm),
        chosen.hold_to_confirm != opened.hold_to_confirm,
        chosen.hold_to_confirm == defaults.hold_to_confirm,
        restored
    );
    store(
        values,
        key::edge_scroll,
        switch_text(chosen.edge_scroll),
        chosen.edge_scroll != opened.edge_scroll,
        chosen.edge_scroll == defaults.edge_scroll,
        restored
    );
    store(
        values,
        key::move_overlays,
        switch_text(chosen.move_overlays),
        chosen.move_overlays != opened.move_overlays,
        chosen.move_overlays == defaults.move_overlays,
        restored
    );
    store_word(
        values,
        key::colour_vision,
        colour_vision_words,
        opened.colour_vision,
        chosen.colour_vision,
        defaults.colour_vision,
        restored
    );
    // Achromatopsia keeps shape cues on. Forcing the field on at read would
    // look unchanged here and leave a stored 0, so a file that is not already
    // 1 is written.
    {
        const bool shape_on =
            chosen.shape_cues || chosen.colour_vision == ColourVision::achromatopsia;
        const auto shape_now = values.find(std::string{key::shape_cues});
        const bool shape_not_one =
            shape_on && (shape_now == values.end() || shape_now->second != "1");
        store(
            values,
            key::shape_cues,
            switch_text(shape_on),
            chosen.shape_cues != opened.shape_cues || shape_not_one,
            !shape_on && chosen.shape_cues == defaults.shape_cues,
            restored
        );
    }
    store_word(
        values,
        key::screen_reader,
        screen_reader_words,
        opened.screen_reader,
        chosen.screen_reader,
        defaults.screen_reader,
        restored
    );
    store_word(
        values,
        key::speak_chat,
        speak_chat_words,
        opened.speak_chat,
        chosen.speak_chat,
        defaults.speak_chat,
        restored
    );
    store(
        values,
        key::speak_lobby,
        switch_text(chosen.speak_lobby),
        chosen.speak_lobby != opened.speak_lobby,
        chosen.speak_lobby == defaults.speak_lobby,
        restored
    );
    store(
        values,
        key::speak_ticker,
        switch_text(chosen.speak_ticker),
        chosen.speak_ticker != opened.speak_ticker,
        chosen.speak_ticker == defaults.speak_ticker,
        restored
    );
    store(
        values,
        key::always_show_focus,
        switch_text(chosen.always_show_focus),
        chosen.always_show_focus != opened.always_show_focus,
        chosen.always_show_focus == defaults.always_show_focus,
        restored
    );
    store_word(
        values,
        key::order_wheel,
        order_wheel_words,
        opened.order_wheel,
        chosen.order_wheel,
        defaults.order_wheel,
        restored
    );
    store_word(
        values,
        key::max_zoom_out,
        zoom_out_words,
        opened.max_zoom_out,
        chosen.max_zoom_out,
        defaults.max_zoom_out,
        restored
    );
    store_word(
        values,
        key::max_zoom_in,
        zoom_in_words,
        opened.max_zoom_in,
        chosen.max_zoom_in,
        defaults.max_zoom_in,
        restored
    );
    store_word(
        values,
        own(key::view_past_map_edge),
        view_past_map_edge_words,
        opened.view_past_map_edge,
        chosen.view_past_map_edge,
        defaults.view_past_map_edge,
        restored
    );
    store(
        values,
        key::middle_click_pan,
        switch_text(chosen.middle_click_pan),
        chosen.middle_click_pan != opened.middle_click_pan,
        chosen.middle_click_pan == defaults.middle_click_pan,
        restored
    );
    store(
        values,
        key::invert_3d_camera_pan,
        switch_text(chosen.invert_3d_camera_pan),
        chosen.invert_3d_camera_pan != opened.invert_3d_camera_pan,
        chosen.invert_3d_camera_pan == defaults.invert_3d_camera_pan,
        restored
    );
    store(
        values,
        key::invert_3d_camera_rotation,
        switch_text(chosen.invert_3d_camera_rotation),
        chosen.invert_3d_camera_rotation != opened.invert_3d_camera_rotation,
        chosen.invert_3d_camera_rotation == defaults.invert_3d_camera_rotation,
        restored
    );
    store(
        values,
        key::invert_mouse_zoom,
        switch_text(chosen.invert_mouse_zoom),
        chosen.invert_mouse_zoom != opened.invert_mouse_zoom,
        chosen.invert_mouse_zoom == defaults.invert_mouse_zoom,
        restored
    );
    store(
        values,
        key::escape_opens_menu,
        switch_text(chosen.escape_opens_menu),
        chosen.escape_opens_menu != opened.escape_opens_menu,
        chosen.escape_opens_menu == defaults.escape_opens_menu,
        restored
    );
    store(
        values,
        key::play_any_game,
        switch_text(chosen.play_any_game),
        chosen.play_any_game != opened.play_any_game,
        chosen.play_any_game == defaults.play_any_game,
        restored
    );
    store_word(
        values,
        own(key::group_keys_centre),
        group_keys_centre_words,
        opened.group_keys_centre,
        chosen.group_keys_centre,
        defaults.group_keys_centre,
        restored
    );
    store_word(
        values,
        key::double_click_selects,
        double_click_selects_words,
        opened.double_click_selects,
        chosen.double_click_selects,
        defaults.double_click_selects,
        restored
    );
    store_word(
        values,
        own(key::focus_lost),
        focus_lost_words,
        opened.focus_lost,
        chosen.focus_lost,
        defaults.focus_lost,
        restored
    );
    store(
        values,
        key::unit_limit,
        std::to_string(chosen.unit_limit),
        chosen.unit_limit != opened.unit_limit,
        chosen.unit_limit == defaults.unit_limit,
        restored
    );
    store(
        values,
        key::max_frame_rate,
        std::to_string(chosen.max_frame_rate),
        chosen.max_frame_rate != opened.max_frame_rate,
        chosen.max_frame_rate == defaults.max_frame_rate,
        restored
    );
    store(
        values,
        key::anti_aliasing,
        std::to_string(static_cast<int>(chosen.anti_aliasing)),
        chosen.anti_aliasing != opened.anti_aliasing,
        chosen.anti_aliasing == defaults.anti_aliasing,
        restored
    );
    store(
        values,
        own(key::frame_stats),
        switch_text(chosen.frame_stats),
        chosen.frame_stats != opened.frame_stats,
        chosen.frame_stats == defaults.frame_stats,
        restored
    );
    store(
        values,
        own(key::frame_graph),
        std::to_string(static_cast<int>(chosen.frame_graph)),
        chosen.frame_graph != opened.frame_graph,
        chosen.frame_graph == defaults.frame_graph,
        restored
    );
    store(
        values,
        key::screen_size,
        screen_size_text(chosen.screen_size),
        chosen.screen_size != opened.screen_size,
        chosen.screen_size == defaults.screen_size,
        restored
    );
    // The renderer: writing or erasing its key erases the hardware
    // acceleration key it was before, which would otherwise decide again
    // where the key is absent.
    const bool renderer_changed = chosen.renderer != opened.renderer;
    const bool renderer_at_default = chosen.renderer == defaults.renderer;
    store(
        values,
        key::renderer,
        std::string{renderer_text(chosen.renderer)},
        renderer_changed,
        renderer_at_default,
        restored
    );
    if (renderer_changed || (restored && renderer_at_default))
        values.erase(std::string{key::hardware_acceleration});
    store_word(
        values,
        key::graphics_card,
        graphics_card_words,
        opened.graphics_card,
        chosen.graphics_card,
        defaults.graphics_card,
        restored
    );
    store(
        values,
        key::vertical_sync,
        switch_text(chosen.vertical_sync),
        chosen.vertical_sync != opened.vertical_sync,
        chosen.vertical_sync == defaults.vertical_sync,
        restored
    );
    store(
        values,
        key::allow_full_3d,
        switch_text(chosen.allow_full_3d),
        chosen.allow_full_3d != opened.allow_full_3d,
        chosen.allow_full_3d == defaults.allow_full_3d,
        restored
    );
    store(
        values,
        key::unlocked_camera,
        switch_text(chosen.unlocked_camera),
        chosen.unlocked_camera != opened.unlocked_camera,
        chosen.unlocked_camera == defaults.unlocked_camera,
        restored
    );
    store(
        values,
        own(key::smooth_motion),
        switch_text(chosen.smooth_motion),
        chosen.smooth_motion != opened.smooth_motion,
        chosen.smooth_motion == defaults.smooth_motion,
        restored
    );
    store(
        values,
        own(key::lighter_far_units),
        switch_text(chosen.lighter_far_units),
        chosen.lighter_far_units != opened.lighter_far_units,
        chosen.lighter_far_units == defaults.lighter_far_units,
        restored
    );
    store(
        values,
        own(key::new_unit_shadows),
        switch_text(chosen.new_unit_shadows),
        chosen.new_unit_shadows != opened.new_unit_shadows,
        chosen.new_unit_shadows == defaults.new_unit_shadows,
        restored
    );
    store(
        values,
        key::sun_shadows,
        switch_text(chosen.sun_shadows),
        chosen.sun_shadows != opened.sun_shadows,
        chosen.sun_shadows == defaults.sun_shadows,
        restored
    );
    store(
        values,
        key::shader_packages,
        switch_text(chosen.shader_packages),
        chosen.shader_packages != opened.shader_packages,
        chosen.shader_packages == defaults.shader_packages,
        restored
    );
    // Coloured weapon lighting, Nanolathe glow, Wreck glow and Heat
    // distortion: the percent the chosen acceleration gives the effect when
    // unset (default_effect_intensity, each effect's own) is stored as no
    // key, any other as its key, and a change of acceleration counts as a
    // change of all four, so the file reads back as chosen. An effect's earlier On and Off key goes when
    // its percent key is written or erased, never alone, so that a Restore
    // defaults followed by the value read from it keeps that value.
    const bool acceleration_moved = chosen.hardware_acceleration != opened.hardware_acceleration;
    const auto store_effect = [&](std::string_view switch_key,
                                  std::string_view intensity_key,
                                  uint32_t EngineSettings::* field) {
        const uint32_t percent = chosen.*field;
        const bool changed = percent != opened.*field || acceleration_moved;
        const bool unset = percent == default_effect_intensity(field, chosen.hardware_acceleration);
        if (!changed && !(restored && unset))
            return;
        values.erase(std::string{own(switch_key)});
        if (unset)
            values.erase(std::string{own(intensity_key)});
        else
            values[std::string{own(intensity_key)}] = std::to_string(percent);
    };
    store_effect(
        key::weapon_lighting, key::weapon_lighting_intensity, &EngineSettings::weapon_lighting
    );
    store_effect(
        key::nanolathe_lighting,
        key::nanolathe_lighting_intensity,
        &EngineSettings::nanolathe_lighting
    );
    store_effect(key::wreck_glow, key::wreck_glow_intensity, &EngineSettings::wreck_glow);
    store_effect(
        key::heat_distortion, key::heat_distortion_intensity, &EngineSettings::heat_distortion
    );
    store(
        values,
        own(key::water_ripples_intensity),
        std::to_string(chosen.water_ripples),
        chosen.water_ripples != opened.water_ripples,
        chosen.water_ripples == defaults.water_ripples,
        restored
    );
    store(
        values,
        own(key::coastal_waves_intensity),
        std::to_string(chosen.coastal_waves),
        chosen.coastal_waves != opened.coastal_waves,
        chosen.coastal_waves == defaults.coastal_waves,
        restored
    );
    store(
        values,
        own(key::underwater_shimmer_intensity),
        std::to_string(chosen.underwater_shimmer),
        chosen.underwater_shimmer != opened.underwater_shimmer,
        chosen.underwater_shimmer == defaults.underwater_shimmer,
        restored
    );
    store(
        values,
        own(key::naval_reflections_intensity),
        std::to_string(chosen.naval_reflections),
        chosen.naval_reflections != opened.naval_reflections,
        chosen.naval_reflections == defaults.naval_reflections,
        restored
    );
    store(
        values,
        key::menu_scaling,
        std::string{menu_scaling_text(chosen.menu_scaling)},
        chosen.menu_scaling != opened.menu_scaling,
        chosen.menu_scaling == defaults.menu_scaling,
        restored
    );
    store(
        values,
        key::native_density,
        switch_text(chosen.native_density),
        chosen.native_density != opened.native_density,
        chosen.native_density == defaults.native_density,
        restored
    );
    store_word(
        values,
        own(key::explosion_flash),
        explosion_flash_words,
        opened.explosion_flash,
        chosen.explosion_flash,
        defaults.explosion_flash,
        restored
    );
    store_word(
        values,
        own(key::fog_of_war),
        fog_of_war_words,
        opened.fog_of_war,
        chosen.fog_of_war,
        defaults.fog_of_war,
        restored
    );
    store_word(
        values,
        own(key::zoomed_out_units),
        zoomed_out_units_words,
        opened.zoomed_out_units,
        chosen.zoomed_out_units,
        defaults.zoomed_out_units,
        restored
    );
    store_word(
        values,
        own(key::zoomed_out_after),
        zoomed_out_after_words,
        opened.zoomed_out_after,
        chosen.zoomed_out_after,
        defaults.zoomed_out_after,
        restored
    );
    store_word(
        values,
        own(key::window_edge),
        window_edge_words,
        opened.window_edge,
        chosen.window_edge,
        defaults.window_edge,
        restored
    );
    store(
        values,
        key::edge_stickiness,
        edge_stickiness_text(chosen.edge_stickiness),
        chosen.edge_stickiness != opened.edge_stickiness,
        chosen.edge_stickiness == defaults.edge_stickiness,
        restored
    );
    store_word(
        values,
        key::window_frame,
        window_frame_words,
        opened.window_frame,
        chosen.window_frame,
        defaults.window_frame,
        restored
    );
    store(
        values,
        own(key::hud_scaling),
        switch_text(chosen.hud_scaling),
        chosen.hud_scaling != opened.hud_scaling,
        chosen.hud_scaling == defaults.hud_scaling,
        restored
    );
    store(
        values,
        key::interface_size,
        std::string{interface_size_text(chosen.interface_size)},
        chosen.interface_size != opened.interface_size,
        chosen.interface_size == defaults.interface_size,
        restored
    );
    store(
        values,
        key::cursor_size,
        std::string{cursor_size_text(chosen.cursor_size)},
        chosen.cursor_size != opened.cursor_size,
        chosen.cursor_size == defaults.cursor_size,
        restored
    );
    store(
        values,
        own(key::hardware_cursor),
        switch_text(chosen.hardware_cursor),
        chosen.hardware_cursor != opened.hardware_cursor,
        chosen.hardware_cursor == defaults.hardware_cursor,
        restored
    );
    store(
        values,
        key::build_cards,
        switch_text(chosen.build_cards),
        chosen.build_cards != opened.build_cards,
        chosen.build_cards == defaults.build_cards,
        restored
    );
    store_word(
        values,
        key::window_size,
        window_size_words,
        opened.window_size,
        chosen.window_size,
        defaults.window_size,
        restored
    );
    store_word(values, key::look, look_words, opened.look, chosen.look, defaults.look, restored);
    for (const TextSwitch& entry : text_switches)
        store(
            values,
            own(entry.key),
            switch_text(chosen.*entry.member),
            chosen.*entry.member != opened.*entry.member,
            chosen.*entry.member == defaults.*entry.member,
            restored
        );
    store(
        values,
        own(key::text_size),
        std::to_string(chosen.text_size),
        chosen.text_size != opened.text_size,
        chosen.text_size == defaults.text_size,
        restored
    );
    store(
        values,
        key::language,
        chosen.language,
        chosen.language != opened.language,
        chosen.language == defaults.language,
        restored
    );
    store(
        values,
        own(key::developer_mode),
        switch_text(chosen.developer_mode),
        chosen.developer_mode != opened.developer_mode,
        chosen.developer_mode == defaults.developer_mode,
        restored
    );
    store(
        values,
        key::touch_drag,
        std::string{touch_drag_text(chosen.touch_drag)},
        chosen.touch_drag != opened.touch_drag,
        chosen.touch_drag == defaults.touch_drag,
        restored
    );
    store(
        values,
        key::touch_hold_delay,
        std::to_string(chosen.touch_hold_ms),
        chosen.touch_hold_ms != opened.touch_hold_ms,
        chosen.touch_hold_ms == defaults.touch_hold_ms,
        restored
    );
    const auto store_access = [&](std::string_view access_key,
                                  uint32_t chosen_value,
                                  uint32_t opened_value,
                                  uint32_t default_value) {
        store(
            values,
            access_key,
            std::to_string(chosen_value),
            chosen_value != opened_value,
            chosen_value == default_value,
            restored
        );
    };
    store_access(
        key::access_slow_keys, chosen.slow_keys_ms, opened.slow_keys_ms, defaults.slow_keys_ms
    );
    store_access(
        key::access_bounce_keys,
        chosen.bounce_keys_ms,
        opened.bounce_keys_ms,
        defaults.bounce_keys_ms
    );
    store_access(
        key::access_double_press,
        chosen.double_press_ms,
        opened.double_press_ms,
        defaults.double_press_ms
    );
    store_access(
        key::access_long_press, chosen.long_press_ms, opened.long_press_ms, defaults.long_press_ms
    );
    store_access(
        key::access_repeat_delay,
        chosen.repeat_delay_ms,
        opened.repeat_delay_ms,
        defaults.repeat_delay_ms
    );
    store_access(
        key::access_repeat_rate, chosen.repeat_rate, opened.repeat_rate, defaults.repeat_rate
    );
    store_access(
        key::access_drag_threshold,
        chosen.drag_threshold,
        opened.drag_threshold,
        defaults.drag_threshold
    );
    store(
        values,
        key::touch_latches,
        std::string{touch_latches_text(chosen.touch_latches)},
        chosen.touch_latches != opened.touch_latches,
        chosen.touch_latches == defaults.touch_latches,
        restored
    );
    for (const TextSwitch& entry : touch_switches)
        store(
            values,
            entry.key,
            switch_text(chosen.*entry.member),
            chosen.*entry.member != opened.*entry.member,
            chosen.*entry.member == defaults.*entry.member,
            restored
        );
    store_word(
        values,
        key::touch_control_size,
        control_size_words,
        opened.touch_control_size,
        chosen.touch_control_size,
        defaults.touch_control_size,
        restored
    );
    store_word(
        values,
        key::pad_scheme,
        scheme_words,
        opened.pad_scheme,
        chosen.pad_scheme,
        defaults.pad_scheme,
        restored
    );
    store_word(
        values,
        key::pad_right_trackpad,
        right_trackpad_words,
        opened.pad_right_trackpad,
        chosen.pad_right_trackpad,
        defaults.pad_right_trackpad,
        restored
    );
    store(
        values,
        key::pad_pointer_speed,
        std::to_string(chosen.pad_pointer_speed),
        chosen.pad_pointer_speed != opened.pad_pointer_speed,
        chosen.pad_pointer_speed == defaults.pad_pointer_speed,
        restored
    );
    store_word(
        values,
        key::pad_acceleration,
        acceleration_words,
        opened.pad_acceleration,
        chosen.pad_acceleration,
        defaults.pad_acceleration,
        restored
    );
    store_word(
        values,
        key::pad_right_stick,
        right_stick_words,
        opened.pad_right_stick,
        chosen.pad_right_stick,
        defaults.pad_right_stick,
        restored
    );
    store_word(
        values,
        key::pad_gyro,
        gyro_words,
        opened.pad_gyro,
        chosen.pad_gyro,
        defaults.pad_gyro,
        restored
    );
    store(
        values,
        key::pad_gyro_speed,
        std::to_string(chosen.pad_gyro_speed),
        chosen.pad_gyro_speed != opened.pad_gyro_speed,
        chosen.pad_gyro_speed == defaults.pad_gyro_speed,
        restored
    );
    store_word(
        values,
        key::pad_haptics,
        haptics_words,
        opened.pad_haptics,
        chosen.pad_haptics,
        defaults.pad_haptics,
        restored
    );
    store_word(
        values,
        key::pad_prompts,
        prompts_words,
        opened.pad_prompts,
        chosen.pad_prompts,
        defaults.pad_prompts,
        restored
    );
    for (const TextSwitch& entry : pad_switches)
        store(
            values,
            entry.key,
            switch_text(chosen.*entry.member),
            chosen.*entry.member != opened.*entry.member,
            chosen.*entry.member == defaults.*entry.member,
            restored
        );
    store_word(
        values,
        key::content_check,
        content_check_words,
        opened.content_check,
        chosen.content_check,
        defaults.content_check,
        restored
    );
    store_word(
        values,
        key::update_check,
        update_check_words,
        opened.update_check,
        chosen.update_check,
        defaults.update_check,
        restored
    );
    store(
        values,
        key::update_download,
        switch_text(chosen.update_download),
        chosen.update_download != opened.update_download,
        chosen.update_download == defaults.update_download,
        restored
    );
    store_word(
        values,
        key::update_install,
        update_install_words,
        opened.update_install,
        chosen.update_install,
        defaults.update_install,
        restored
    );
    store_word(
        values,
        key::update_channel,
        update_channel_words,
        opened.update_channel,
        chosen.update_channel,
        defaults.update_channel,
        restored
    );
    const auto store_file_type = [&](std::string_view key, bool EngineSettings::* member) {
        store(
            values,
            key,
            file_type_text(chosen.*member),
            chosen.*member != opened.*member,
            chosen.*member == defaults.*member,
            restored
        );
    };
    store_file_type(key::file_type_oamod, &EngineSettings::file_type_oamod);
    store_file_type(key::file_type_oamap, &EngineSettings::file_type_oamap);
    store_file_type(key::file_type_oalang, &EngineSettings::file_type_oalang);
    store_file_type(key::file_type_oareg, &EngineSettings::file_type_oareg);
    store_file_type(key::file_type_oamut, &EngineSettings::file_type_oamut);
    store_file_type(key::file_type_oabrain, &EngineSettings::file_type_oabrain);
    store_file_type(key::file_type_oakeys, &EngineSettings::file_type_oakeys);
    store_file_type(key::file_type_oalaunch, &EngineSettings::file_type_oalaunch);
    store_file_type(key::replays_record, &EngineSettings::replays_record);
    store_file_type(key::replays_open_files, &EngineSettings::replays_open_files);
    store_word(
        values,
        own(key::replays_keep),
        replay_keep_words,
        opened.replays_keep,
        chosen.replays_keep,
        defaults.replays_keep,
        restored
    );
    // Each graphics pack whose switch moved, in either list. A pack is on by
    // default, so Restore defaults erases the key of every pack that is on.
    {
        std::vector<std::string> packs;
        std::set_union(
            opened.graphics_packs_off.begin(),
            opened.graphics_packs_off.end(),
            chosen.graphics_packs_off.begin(),
            chosen.graphics_packs_off.end(),
            std::back_inserter(packs)
        );
        for (const std::string& id : packs) {
            const bool on = graphics_pack_on(chosen, id);
            store(
                values,
                std::string{key::graphics_pack_prefix} + id,
                switch_text(on),
                on != graphics_pack_on(opened, id),
                on == graphics_pack_on(defaults, id),
                restored
            );
        }
    }
    // Restore defaults keeps the overrides: Restore profile values clears them.
    if (!profile_id.empty() && chosen.hack_overrides != opened.hack_overrides) {
        if (chosen.hack_overrides.empty())
            values.erase(overrides_key(profile_id));
        else
            values[overrides_key(profile_id)] = mod_profile::overrides_text(chosen.hack_overrides);
    }
}

namespace {

/// Reads one key as the file holds it.
///
/// @param values the preferences
/// @param key the key
/// @return present when the key is there
AccessPreference preference_of(const Values& values, std::string_view key) {
    AccessPreference preference;
    const auto found = values.find(std::string{key});
    if (found == values.end())
        return preference;
    preference.present = true;
    preference.text = found->second;
    return preference;
}

/// Puts one key back, or erases it when the snapshot had none.
///
/// @param[in,out] values the preferences
/// @param key the key
/// @param preference the snapshot
void put_preference(Values& values, std::string_view key, const AccessPreference& preference) {
    if (preference.present)
        values[std::string{key}] = preference.text;
    else
        values.erase(std::string{key});
}

/// Writes a key, or erases it when the setting is at its default.
///
/// @param[in,out] values the preferences
/// @param key the key
/// @param text the stored word
/// @param at_default the setting is at its default
void keep_live(Values& values, std::string_view key, const std::string& text, bool at_default) {
    if (at_default)
        values.erase(std::string{key});
    else
        values[std::string{key}] = text;
}

} // namespace

AccessSnapshot capture_access_preferences(const Values& values) {
    AccessSnapshot snapshot;
    snapshot.colour_vision = preference_of(values, key::colour_vision);
    snapshot.shape_cues = preference_of(values, key::shape_cues);
    snapshot.screen_reader = preference_of(values, key::screen_reader);
    snapshot.speak_chat = preference_of(values, key::speak_chat);
    snapshot.speak_lobby = preference_of(values, key::speak_lobby);
    snapshot.speak_ticker = preference_of(values, key::speak_ticker);
    snapshot.always_show_focus = preference_of(values, key::always_show_focus);
    return snapshot;
}

void restore_access_preferences(Values& values, const AccessSnapshot& snapshot) {
    put_preference(values, key::colour_vision, snapshot.colour_vision);
    put_preference(values, key::shape_cues, snapshot.shape_cues);
    put_preference(values, key::screen_reader, snapshot.screen_reader);
    put_preference(values, key::speak_chat, snapshot.speak_chat);
    put_preference(values, key::speak_lobby, snapshot.speak_lobby);
    put_preference(values, key::speak_ticker, snapshot.speak_ticker);
    put_preference(values, key::always_show_focus, snapshot.always_show_focus);
}

void store_access_preferences(Values& values, const EngineSettings& chosen) {
    const bool colour_off = chosen.colour_vision == ColourVision::off;
    keep_live(
        values,
        key::colour_vision,
        std::string{word_of(colour_vision_words, chosen.colour_vision)},
        colour_off
    );
    const bool shape_on = chosen.shape_cues || chosen.colour_vision == ColourVision::achromatopsia;
    keep_live(values, key::shape_cues, switch_text(true), !shape_on);
    const bool reader_auto = chosen.screen_reader == ScreenReaderMode::automatic;
    keep_live(
        values,
        key::screen_reader,
        std::string{word_of(screen_reader_words, chosen.screen_reader)},
        reader_auto
    );
    const bool chat_all = chosen.speak_chat == SpeakChat::all;
    keep_live(
        values, key::speak_chat, std::string{word_of(speak_chat_words, chosen.speak_chat)}, chat_all
    );
    keep_live(values, key::speak_lobby, switch_text(false), chosen.speak_lobby);
    keep_live(values, key::speak_ticker, switch_text(true), !chosen.speak_ticker);
    keep_live(values, key::always_show_focus, switch_text(true), !chosen.always_show_focus);
}

std::string remembered_picked_folder(const oa::platform::preferences::Values& values) {
    const auto picked = values.find(std::string{key::picked_mod_directory});
    const auto mod = values.find(std::string{key::mod_directory});
    if (picked == values.end() || mod == values.end() || picked->second != mod->second)
        return {};
    return picked->second;
}

std::string
stored_language(const oa::platform::preferences::Values& values, bool players_own_profile) {
    namespace languages = oa::data::languages;
    if (const auto found = values.find(std::string{key::language}); found != values.end()) {
        const std::string_view stored = trimmed(found->second);
        if (same_name(stored, languages::system_choice))
            return std::string(languages::system_choice);
        if (const auto* language = languages::find_by_tag(stored);
            language != nullptr && languages::drawable(*language))
            return std::string(language->tag);
    }
    return players_own_profile ? std::string(languages::system_choice)
                               : std::string(languages::english().tag);
}

std::optional<uint16_t>
installation_unit_limit(std::string_view ini_text, const oa::data::limits::UnitsPerPlayer& units) {
    std::string_view rest = ini_text.substr(0, std::min(ini_text.size(), installation_ini_limit));
    bool in_section = false;
    bool section_seen = false;
    while (!rest.empty()) {
        const auto end = rest.find('\n');
        const std::string_view line =
            trimmed(end == std::string_view::npos ? rest : rest.substr(0, end));
        rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
        if (line.empty() || line.front() == ';')
            continue;
        if (line.front() == '[') {
            if (section_seen)
                return std::nullopt;
            const auto close = line.find(']');
            const auto name =
                trimmed(line.substr(1, close == std::string_view::npos ? close : close - 1));
            in_section = same_name(name, installation_section);
            section_seen = in_section;
            continue;
        }
        if (!in_section)
            continue;
        const auto equals = line.find('=');
        if (equals == std::string_view::npos ||
            !same_name(trimmed(line.substr(0, equals)), installation_unit_limit_key))
            continue;
        const auto number = leading_number(trimmed(line.substr(equals + 1)));
        const auto limit = static_cast<int32_t>(number ? std::max(number->value, int64_t{0}) : 0);
        return static_cast<uint16_t>(
            limit > units.maximum ? units.maximum : std::max<int32_t>(limit, units.minimum)
        );
    }
    return std::nullopt;
}

void choose_enhanced_mode(EngineSettings& settings, bool on, uint16_t classic_ceiling) noexcept {
    settings.enhanced_mode = on;
    if (!on)
        settings.unit_limit = std::min(settings.unit_limit, classic_ceiling);
}

int32_t path_search_multiplier(int32_t nodes) noexcept {
    const int64_t nearest = (int64_t{nodes} + base_path_search_nodes / 2) / base_path_search_nodes;
    return clamped(nearest, int32_t{1}, highest_path_search_multiplier);
}

int32_t match_path_search_nodes(
    const EngineSettings& settings, bool shared_or_replay, int32_t game_nodes
) noexcept {
    if (shared_or_replay)
        return game_nodes;
    const int64_t scaled =
        int64_t{settings.path_search_nodes} * game_nodes / base_path_search_nodes;
    return static_cast<int32_t>(
        std::clamp<int64_t>(scaled, 1, oa::data::limits::highest_path_search_nodes)
    );
}

Locks settings_locks(const GameState& state) noexcept {
    Locks locks{};
    const Lock game_lock = !state.in_game                      ? Lock::none
                           : state.shared_game || state.replay ? Lock::set_by_host
                                                               : Lock::in_game;
    locks.enhanced_mode = game_lock;
    locks.path_search = game_lock;
    locks.unit_limit = game_lock;
    locks.skirmish_players = game_lock;
    locks.max_frame_rate = state.frame_rate_from_command_line ? Lock::command_line : Lock::none;
    locks.shared_game = state.in_game && state.shared_game;
    // A game never locks hardware acceleration: Off must stay possible in a
    // shared game, where On waits for the match to end.
    locks.renderer = state.renderer_from_command_line ? Lock::command_line
                     : state.acceleration_unavailable ? Lock::unavailable
                                                      : Lock::none;
    locks.vertical_sync = state.vertical_sync_unavailable                        ? Lock::unavailable
                          : state.in_game && (state.shared_game || state.replay) ? Lock::in_game
                                                                                 : Lock::none;
    // The window's density holds for the run and changes from the next
    // start, so no game locks it.
    locks.native_density = state.native_density_windows             ? Lock::always_on
                           : state.native_density_from_command_line ? Lock::command_line
                                                                    : Lock::none;
    // The language changes only what players read, so no game locks it.
    locks.language = state.language_from_command_line ? Lock::command_line : Lock::none;
    // SHOW AGAIN starts the welcome setup at the next main menu, so a game
    // locks the button until the player is back there.
    locks.welcome_setup = state.in_game ? Lock::main_menu : Lock::none;
    return locks;
}

static_assert(
    oa::ui::pad_controls::default_hold_ms == default_touch_hold_ms,
    "the gamepad's hold delay defaults to the touch controls' own"
);

float control_size_scale(ControlSize size) noexcept {
    // The points scale of each Control size.
    constexpr float standard_scale = 1.0F;
    constexpr float large_scale = 1.25F;
    constexpr float larger_scale = 1.5F;
    switch (size) {
    case ControlSize::standard:
        break;
    case ControlSize::large:
        return large_scale;
    case ControlSize::larger:
        return larger_scale;
    }
    return standard_scale;
}

} // namespace oa::ui::engine_settings
