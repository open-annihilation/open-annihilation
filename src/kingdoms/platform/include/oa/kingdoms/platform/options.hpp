// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Kingdoms options kept in memory. A caller that saves them writes the same
// names into the engine's preferences file. A missing value plays as the
// caller's own, except GameSpeed (10), AllowCreon (1) and the language.

#include "oa/kingdoms/core/game.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace oa::kingdoms::platform {

/// Language played when InterfaceOptions\\Language is missing, empty, or too long.
inline constexpr std::string_view default_language = "english";

/// Bytes InterfaceOptions\\Language accepts, counting the terminating zero.
/// A stored name of this length or longer plays as default_language.
inline constexpr std::size_t language_limit = 64;

/// UseHardwareCursor when RendererOptions has no such value.
inline constexpr bool default_hardware_cursor = false;

/// GameSpeed when InterfaceOptions has no such value.
inline constexpr int32_t default_game_speed = 10;

/// AllowCreon when GameOptions has no such value.
inline constexpr int32_t default_allow_creon = 1;

/// Section a mission script uses. The script names the value, which is an exact dword.
inline constexpr std::string_view mission_script_section = "Mission Scripts";

/// Inclusive range of VisualOptions\\UnitRedrawPct.
inline constexpr int32_t unit_redraw_minimum = 0;
inline constexpr int32_t unit_redraw_maximum = 101;

/// Inclusive range of VisualOptions\\UnitScale and VisualOptions\\ShadowScale.
inline constexpr int32_t model_scale_minimum = 0;
inline constexpr int32_t model_scale_maximum = 3;

/// How a named option is read.
enum class OptionKind : uint8_t {
    flag,   ///< clamped from 0 to 1; zero is no
    ranged, ///< a dword kept inside low..high
    side,   ///< clamped from 0 to 7, then 7 when the result is above 3
    exact,  ///< a dword kept as stored
};

/// One option: its section, its name, its kind, and its inclusive range.
///
/// `low` and `high` apply to a ranged option and to a side choice. A flag
/// uses 0 and 1. An exact dword ignores them.
///
/// When `stated_fallback` is set, a missing value plays as `fallback`.
/// Otherwise it plays as the value the caller passes. That value is not
/// clamped, except that a side choice above 3 plays as 7.
struct OptionSpec {
    std::string_view section;
    std::string_view name;
    OptionKind kind{OptionKind::exact};
    int32_t low{0};
    int32_t high{0};
    bool stated_fallback{false};
    int32_t fallback{0};
};

/// One text option and how many bytes its reader accepts, counting the terminating zero.
///
/// A stored text of `capacity` or longer is missing. When `empty_is_default`
/// is set, a missing, empty, or over-long text plays as `empty_text`.
struct TextOptionSpec {
    std::string_view section;
    std::string_view name;
    uint32_t capacity{0};
    bool empty_is_default{false};
    std::string_view empty_text{};
};

/// Game, interface, sound and visual options, with the range each one keeps.
///
/// Names match without regard to letter case. The fallback is the caller's own
/// value, except AllowCreon, which plays as 1 when missing, and GameSpeed,
/// which plays as 10 when missing.
///
/// The last row is the flag whose section is "Game" joined to "Options" and
/// whose name is "corpse", "allowed", "frozen", "bluefire" and "reloadtime"
/// joined. A mission script's own value is not a row: it is an exact dword
/// under mission_script_section, named by the script.
inline constexpr OptionSpec option_rules[] = {
    {"GameOptions", "RandomStartLocations", OptionKind::flag, 0, 1},
    {"GameOptions", "MappingOn", OptionKind::flag, 0, 1},
    {"GameOptions", "LosOn", OptionKind::flag, 0, 1},
    {"GameOptions", "CanDropPlayer", OptionKind::flag, 0, 1},
    {"GameOptions", "AllowCheating", OptionKind::flag, 0, 1},
    {"GameOptions", "DisableMapScript", OptionKind::flag, 0, 1},
    {"GameOptions", "CrusadesBalance", OptionKind::flag, 0, 1},
    {"GameOptions", "Side", OptionKind::side, 0, 7},
    {"GameOptions", "EnemySide", OptionKind::side, 0, 7},
    {"GameOptions", "MonarchDeath", OptionKind::ranged, 0, 1},
    {"GameOptions", "MultiTimeOutSecs", OptionKind::ranged, 30, 150},
    {"GameOptions",
     "FavoriteUnitsPerPlayer",
     OptionKind::ranged,
     OA_KINGDOMS_UNIT_MODULUS_MIN,
     OA_KINGDOMS_UNIT_MODULUS_MAX},
    {"VisualOptions", "InGameScreenWidth", OptionKind::exact, 0, 0},
    {"VisualOptions", "InGameScreenHeight", OptionKind::exact, 0, 0},
    {"VisualOptions", "DisplayDamageBars", OptionKind::flag, 0, 1},
    {"VisualOptions", "AntiAlias", OptionKind::flag, 0, 1},
    {"VisualOptions", "DrawShadows", OptionKind::flag, 0, 1},
    {"VisualOptions", "DoShading", OptionKind::flag, 0, 1},
    {"VisualOptions", "PixelSamplingRate", OptionKind::flag, 0, 1},
    {"VisualOptions", "MinimizeOnDeactivate", OptionKind::flag, 0, 1},
    {"VisualOptions", "BiLinearFilter", OptionKind::flag, 0, 1},
    {"VisualOptions", "ScaleAll", OptionKind::flag, 0, 1},
    {"VisualOptions", "UnitScale", OptionKind::ranged, model_scale_minimum, model_scale_maximum},
    {"VisualOptions", "ShadowScale", OptionKind::ranged, model_scale_minimum, model_scale_maximum},
    {"VisualOptions",
     "UnitRedrawPct",
     OptionKind::ranged,
     unit_redraw_minimum,
     unit_redraw_maximum},
    {"RendererOptions", "UseHardwareCursor", OptionKind::flag, 0, 1},
    {"ConsoleOptions", "NoShake", OptionKind::flag, 0, 1},
    {"GameOptions", "AllowCreon", OptionKind::flag, 0, 1, true, default_allow_creon},
    {"InterfaceOptions", "ChatLevel", OptionKind::flag, 0, 1},
    {"InterfaceOptions", "UseLeftClickIface", OptionKind::flag, 0, 1},
    {"InterfaceOptions", "UseDefaultAlt", OptionKind::flag, 0, 1},
    {"InterfaceOptions", "DisplayOnScreenClock", OptionKind::flag, 0, 1},
    {"InterfaceOptions", "TextScrollTime", OptionKind::ranged, 0, 20},
    {"InterfaceOptions", "MaxTextLines", OptionKind::ranged, 0, 20},
    {"InterfaceOptions", "ScrollSpeed", OptionKind::ranged, 1, 64},
    {"InterfaceOptions", "GameSpeed", OptionKind::ranged, 0, 20, true, default_game_speed},
    {"MusicOptions", "MusicOn", OptionKind::flag, 0, 1},
    {"MusicOptions", "MusicVolume", OptionKind::ranged, 0, 127},
    {"SoundOptions", "SoundVolume", OptionKind::ranged, 0, 64},
    {"SoundOptions", "SoundMode", OptionKind::flag, 0, 1},
    {"SoundOptions", "SpeechFXOn", OptionKind::flag, 0, 1},
    {"GameOptions", "corpseallowedfrozenbluefirereloadtime", OptionKind::flag, 0, 1},
};

/// Text the game reads, with the byte count each reader accepts.
inline constexpr TextOptionSpec text_rules[] = {
    {"InterfaceOptions", "Language", 64, true, default_language},
    {"GameOptions", "IPAddress", 16, false, ""},
    {"GameOptions", "PlayerName", 16, false, ""},
    {"GameOptions", "GameName", 16, false, ""},
    {"GameOptions", "GamePassword", 16, false, ""},
    {"GameOptions", "FavoriteUser", 256, false, ""},
    {"GameOptions", "FavoriteCampaign", 256, false, ""},
};

/// Returns the language a stored name plays as.
///
/// An empty name, or a name of language_limit bytes or more, plays as
/// default_language. Any shorter name is kept, including its letters' case.
///
/// @param stored the stored name; empty when the option is missing
/// @return the name to play
[[nodiscard]] std::string language_name(std::string_view stored);

/// Returns a dword option clamped with signed compares, or the fallback when it is missing.
///
/// The stored bits are read as a signed value. A value below `low` becomes
/// `low`. A value above `high` becomes `high`. A missing value is `fallback`
/// and is not clamped.
///
/// @param stored the stored bits; nullopt when the option is missing
/// @param low the least value kept, read as signed
/// @param high the greatest value kept, read as signed
/// @param fallback the value used when `stored` is nullopt
/// @return the value to play, as unsigned bits
[[nodiscard]] uint32_t clamped_option(
    std::optional<uint32_t> stored, uint32_t low, uint32_t high, uint32_t fallback
) noexcept;

/// Kingdoms options, keyed by section and name, as in InterfaceOptions\\Language.
///
/// A preference key is `section\\name`, or `name` when the section is empty.
/// Letter case does not matter. The other game's setting keys use
/// `section|name`, so the two can share one preferences file.
class Options {
  public:

    /// Stores a text option.
    ///
    /// @param section the group, such as InterfaceOptions; empty names the root
    /// @param name the option
    /// @param value the text stored
    void set_text(std::string_view section, std::string_view name, std::string value);

    /// Returns a stored text option.
    ///
    /// @param section the group
    /// @param name the option
    /// @return the text, or nullopt when it was never stored
    [[nodiscard]] std::optional<std::string>
    text(std::string_view section, std::string_view name) const;

    /// Stores a dword option.
    ///
    /// @param section the group
    /// @param name the option
    /// @param value the value stored
    void set_dword(std::string_view section, std::string_view name, uint32_t value);

    /// Returns a dword option, or `fallback` when it is missing or not a whole dword.
    ///
    /// @param section the group
    /// @param name the option
    /// @param fallback the value used when the option is missing
    /// @return the stored value or `fallback`
    [[nodiscard]] uint32_t
    dword(std::string_view section, std::string_view name, uint32_t fallback) const;

    /// Returns the stored bits of a dword, when they are a whole dword.
    ///
    /// @param section the group
    /// @param name the option
    /// @return the bits, or nullopt when the option is missing or not a whole dword
    [[nodiscard]] std::optional<uint32_t>
    stored_dword(std::string_view section, std::string_view name) const;

    /// Returns a dword option through clamped_option.
    ///
    /// @param section the group
    /// @param name the option
    /// @param low the least value kept
    /// @param high the greatest value kept
    /// @param fallback the value used when the option is missing or not a whole dword
    /// @return the clamped value
    [[nodiscard]] uint32_t clamped_dword(
        std::string_view section,
        std::string_view name,
        uint32_t low,
        uint32_t high,
        uint32_t fallback
    ) const;

    /// Stores a yes/no option as 1 or 0.
    ///
    /// @param section the group
    /// @param name the option
    /// @param value true stores 1
    void set_flag(std::string_view section, std::string_view name, bool value);

    /// Returns a yes/no option.
    ///
    /// A stored value is clamped from 0 to 1 with signed compares, and zero is
    /// no. A missing option, or one that is not a whole dword, is `fallback`.
    ///
    /// @param section the group
    /// @param name the option
    /// @param fallback the value used when the option is missing
    /// @return the flag
    [[nodiscard]] bool flag(std::string_view section, std::string_view name, bool fallback) const;

    /// Returns the language option.
    ///
    /// A missing, empty, or over-long name plays as default_language.
    ///
    /// @return the name to play
    [[nodiscard]] std::string language() const;

    /// Copies the options into preference entries.
    ///
    /// Each key is `section\\name`, or `name` when the section is empty. The
    /// map is suitable for the engine's preferences file. A key of the other
    /// game, written as `section|name`, is a different entry.
    ///
    /// @return the entries
    [[nodiscard]] std::map<std::string, std::string> preference_entries() const;

    /// Replaces these options with preference entries from preference_entries.
    ///
    /// @param entries the entries; keys without a backslash use an empty section
    void restore(const std::map<std::string, std::string>& entries);

  private:

    /// Joins a section and a name into one preference key.
    ///
    /// @param section the group; empty leaves the name alone
    /// @param name the option
    /// @return `section\\name`, or `name` when the section is empty
    [[nodiscard]] static std::string key_of(std::string_view section, std::string_view name);

    /// Returns the stored text for `key`, matching the name without regard to letter case.
    ///
    /// @param key the preference key
    /// @return the text, or null when the key is absent
    [[nodiscard]] const std::string* find_value(std::string_view key) const;

    /// Returns the stored text for `key` so the caller can replace it.
    ///
    /// The name matches without regard to letter case.
    ///
    /// @param key the preference key
    /// @return the text, or null when the key is absent
    [[nodiscard]] std::string* find_value(std::string_view key);

    std::map<std::string, std::string> values_{};
};

/// Returns the text `spec` plays.
///
/// A missing text, or one of `spec.capacity` bytes or more, plays as
/// `fallback`, unless `spec` says an empty text plays as its own default.
/// A stored empty text plays as that default or as an empty name.
///
/// @param options the stored options
/// @param spec the name and the byte count
/// @param fallback the text used when the stored text is missing and has no default
/// @return the text to play
[[nodiscard]] std::string
text_value(const Options& options, const TextOptionSpec& spec, std::string_view fallback);

/// Returns a mission script's exact dword, or `fallback` when it is missing.
///
/// The section is mission_script_section. The script chooses `name`. The stored
/// bits are kept, including a value with the high bit set.
///
/// @param options the stored options
/// @param name the value the script named
/// @param fallback the value used when the value is missing or not a whole dword
/// @return the value to play
[[nodiscard]] int32_t
mission_script_dword(const Options& options, std::string_view name, int32_t fallback);

/// Returns the value `spec` plays, using `fallback` when the option is missing.
///
/// A flag is 1 or 0. A side choice above 3, including a fallback above 3, is 7.
/// An exact dword is the stored bits. `fallback` is the caller's own value and
/// is not clamped, except for that side-choice step. An option that states a
/// constant uses that constant instead of `fallback` when the value is missing.
///
/// @param options the stored options
/// @param spec the name, kind and range
/// @param fallback the record's current value
/// @return the value to store back into the record
[[nodiscard]] int32_t
option_value(const Options& options, const OptionSpec& spec, int32_t fallback);

} // namespace oa::kingdoms::platform
