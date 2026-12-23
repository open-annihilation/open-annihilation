// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Typed commands, key bindings and command files.
#pragma once

#include "oa/kingdoms/audio/sound/world.hpp"
#include "oa/kingdoms/ui/console/dialog.hpp"
#include "oa/kingdoms/ui/console/registration.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {
struct CommandUi;
struct SelectionDesktop;
} // namespace oa::kingdoms::ui::hud

namespace oa::kingdoms::ui::console {

#pragma pack(push, 1)

/// Holds a command's terminated words. References count from one in text,
/// followed by successive enclosing lines' text for percent arguments.
struct TokenRecord {
    oa_ref32 words[128]{};
    char text[128]{};
    int32_t count{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(TokenRecord, 644);
OA_ASSERT_OFFSET(TokenRecord, words, 0);
OA_ASSERT_OFFSET(TokenRecord, text, 512);
OA_ASSERT_OFFSET(TokenRecord, count, 640);

struct CommandLine {
    TokenRecord tokens{};
    const CommandLine* caller{}; ///< must outlive the expanded line
};

enum class DebugFault { breakpoint, allocation, named_allocation, division };

/// Services required on the paths that reach them. Each missing service stops play.
struct CommandHooks {
    void* context{};
    /// Fills the cleared selection and returns 1 for a unit name or 0 for a category.
    int32_t (*parse_mask)(void*, UnitMask&, const char*){};
    /// Applies a weight to a squad seat, given the mask and single-name flag.
    void (*weight)(void*, int32_t, const UnitMask&, float, int32_t){};
    /// Applies a limit to a computer seat, given the mask and single-name flag.
    void (*limit)(void*, int32_t, const UnitMask&, int32_t, int32_t){};
    /// Updates the changed interface settings with two zero arguments.
    void (*apply)(void*, frontend::messages::InterfaceSettings&, int32_t, int32_t){};
    /// Marks the movie directory as supplied on the match.
    void (*film_directory)(void*, KingdomsGame&){};
    /// Marks the movie rate as supplied on the match.
    void (*film_speed)(void*, KingdomsGame&){};
    /// Reads the session's stored-only switch, zero when compression is enabled.
    uint32_t (*stored_only)(void*, const KingdomsGame&){};
    /// Writes the session's stored-only switch.
    void (*set_stored_only)(void*, KingdomsGame&, uint32_t){};
    /// Adds the original line and unsigned sender to the locked battle menu.
    /// The panel owns the display and must copy any text it needs after this call.
    void (*present_chat)(void*, oa_ref32 panel, const char* text, int32_t sender){};
    /// Opens a binary command file under the active archive rules, zero on failure.
    oa_ref32 (*open)(void*, const char*){};
    /// Reads an open file into storage valid until close. An empty view runs no commands.
    std::string_view (*read)(void*, const char*, oa_ref32){};
    /// Releases the open file and its text.
    void (*close)(void*, oa_ref32){};
    /// Tests a definition name against a wildcard pattern, nonzero on a match.
    int32_t (*matches)(void*, const char*, const char*){};
    /// Requests a diagnostic fault from the platform, with the allocation size in bytes.
    void (*fault)(void*, DebugFault, uint32_t){};
    /// Writes a seat's weights to an open binary stream.
    void (*write_weights)(void*, int32_t, std::ostream&){};
    /// Sets the console error percentage after applying the settings limits.
    void (*send_error)(void*, frontend::messages::ExtraGameSettings&, int32_t){};
    /// Returns the selected units in display order, live throughout the naming pass.
    std::span<KingdomsUnit* const> (*selected)(void*){};
    /// Reads the effective cheat switch from the match settings.
    uint8_t (*cheats)(void*, const KingdomsMatchSettings&){};
    /// Removes one key from the input queue, returning zero when empty.
    int32_t (*pop_key)(void*){};
    /// Focuses the match's console dialog.
    void (*show_dialog)(void*, KingdomsGame&){};
    /// Runs the command bound to a key, preserving the entire key code.
    void (*run_binding)(void*, int32_t){};
    /// Toggles line of sight from the typed words and refills the map.
    void (*line_of_sight)(void*, const CommandLine*){};
    /// Toggles the mapped view and refills the map.
    void (*mapping)(void*){};
    /// Clears line of sight and the mapped view, then refills the map.
    void (*reveal)(void*){};
    /// Applies the radar byte after the command has stored it. Nonzero marks every living unit.
    void (*refresh_radar)(void*, uint8_t){};
    /// Writes the poster described by the typed line.
    void (*poster)(void*, const CommandLine*){};
    /// Fills mana on the units the local player has selected.
    void (*fill_mana)(void*){};
};

/// Match services and globals used by the registered commands. The settings and
/// simulation owners supply the live objects for each enabled command family.
struct CommandContext {
    KingdomsGame& game;
    CommandTable table{};
    CommandHooks hooks{};
    frontend::messages::VisualSettings* visual{};
    frontend::messages::InterfaceSettings* interface_options{};
    frontend::messages::ConsoleSettings* console_settings{};
    frontend::messages::ExtraGameSettings* extra{};
    KingdomsMatchSettings* match{};
    sim::core::units::UnitEnv* units{};
    sim::map::CellHeightHooks heights{};
    const audio::sound::SoundPlayback* playback{}; ///< incoming message sound
    hud::Desktop* desktop{};                       ///< live battle controls for this match
    std::span<KingdomsPlayerPool> pools{};
    sim::economy::pool::ShareHooks sharing{};
    netgame::records::RecordSession* session{};
    std::span<netgame::records::GivenName> names{};
    int32_t plan_matches{1}; // Profiles can start with weights and limits before a plan.
    float render_target{};
    float render_min{};
    float frame_interval{};
    int32_t contour_first{};
    int32_t contour_second{};
    uint8_t locked{};
    int32_t step{};
    float share_limit{};
    float share_pct{};
    uint8_t water{};
    double frequency{};
    int32_t amplitude{};
    float vet_mul{};
    int32_t vet_max{};
    uint8_t no_color_key{};
    uint8_t stats{};
    uint8_t developer{};
    uint8_t breaks{};
    char previous[200]{};
    SelectHooks unit_filters{};         ///< category and type selection for the local seat
    hud::SelectionDesktop* selection{}; ///< summary on the active desktop
    hud::CommandUi* command_ui{};       ///< controls for the unit command menu
};

/// Lends a battle desktop to the commands run while this object lives, and
/// takes it back at the end, also when a command throws.
class CommandDesktop {
  public:

    /// @param[in,out] state the match whose commands use the desktop
    /// @param desktop live battle controls, which must outlive this object
    CommandDesktop(CommandContext& state, hud::Desktop& desktop) : state_(state) {
        state_.desktop = &desktop;
    }

    /// Leaves the match without a desktop.
    ~CommandDesktop() { state_.desktop = nullptr; }

    /// One owner takes the desktop back.
    CommandDesktop(const CommandDesktop&) = delete;
    /// One owner takes the desktop back.
    CommandDesktop& operator=(const CommandDesktop&) = delete;

  private:

    CommandContext& state_;
};

/// Posts a nonempty line when the interface allows message lines. The ring
/// drops its oldest line on overflow. Remote players also trigger a sound.
/// @param[in,out] state match, interface options, playback and battle desktop
/// @param text terminated message or null
/// @param channel low four bits select the message channel
/// @param extra code stored with the message
/// @param sender seat number or ten for a system notice
void net_handle_chat(
    CommandContext& state, const char* text, uint8_t channel, uint16_t extra, uint8_t sender
);

/// Empties the line without overwriting its text or references.
/// @param[out] line command to clear
void console_clear_tokens(CommandLine& line);

/// Gets one word, following any substitution into an enclosing command.
/// @param line parsed line
/// @param index zero-based word index
/// @param fallback text for an absent word
/// @return the referenced text or fallback
[[nodiscard]] const char*
console_get_token(const CommandLine& line, int32_t index, const char* fallback);

/// Parses a signed decimal prefix with 32-bit wraparound.
/// @param line parsed line
/// @param index zero-based word index
/// @param fallback value for an absent word
/// @return the integer or fallback
[[nodiscard]] int32_t
console_get_token_int(const CommandLine& line, int32_t index, int32_t fallback);

/// Parses a decimal prefix in double precision.
/// @param line parsed line
/// @param index zero-based word index
/// @param fallback single-precision value for an absent word
/// @return the number or widened fallback
[[nodiscard]] double
console_get_token_float(const CommandLine& line, int32_t index, float fallback);

/// Splits on whitespace and stops at the first hash.
/// @param[out] line tokens and their text
/// @param begin first character
/// @param end exclusive end or null for terminated text
void console_tokenize_line(CommandLine& line, const char* begin, const char* end = nullptr);

/// Substitutes percent arguments by reference, leaving invalid indices alone.
/// @param[in,out] line script tokens
/// @param caller enclosing command, which stays live throughout dispatch
void console_substitute_percent_args(CommandLine& line, const CommandLine& caller);

/// Removes words from the command.
/// @param[in,out] line command to shorten
/// @param count number to drop, at most the token count
/// @quirk Even a partial drop empties the line.
void console_drop_tokens(CommandLine& line, int32_t count);

/// Empties the sorted range while keeping the fallback.
/// @param[out] table owner-provided command storage
/// @param flag table flag
void console_reset_command_table(CommandTable& table, uint8_t flag);

/// Sets the handler used for missing or disallowed commands.
/// @param[in,out] table active commands
/// @param handler one-based handler reference or zero to disable
/// @param mask accepted command classes
void console_set_fallback_handler(CommandTable& table, oa_ref32 handler, uint32_t mask);

/// Dispatches one command under the permitted classes.
/// @param[in,out] state active commands and match
/// @param line command to execute
/// @param mask permitted command classes
/// @return the full mask of the handler called or zero
[[nodiscard]] uint32_t
console_dispatch_command(CommandContext& state, const CommandLine& line, uint32_t mask);

/// Executes a command file, skipping blank lines and double-slash comments.
/// @param[in,out] state active commands and match
/// @param text file contents
/// @param caller enclosing command for percent arguments
/// @param mask permitted command classes
/// @return the union of all dispatched masks
[[nodiscard]] uint32_t console_exec_script(
    CommandContext& state, std::string_view text, const CommandLine& caller, uint32_t mask
);

/// Executes typed text, remembering the last developer command when requested.
/// @param[in,out] state active commands and match
/// @param text terminated command or null to repeat in developer mode
/// @param save nonzero to remember the text unless it requests a repeat
/// @return the full dispatched mask or zero
[[nodiscard]] uint32_t
console_exec_typed_line(CommandContext& state, const char* text, int32_t save);

/// Handles one queued key. Escape requires the live desktop for this match.
/// It clears selection before refreshing the panel or cancels the current order.
/// @param[in,out] state match, input queue and battle controls
void console_dispatch_key(CommandContext& state);

/// Applies a unit or category weight to every seat with a squad group.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_ai_weight(CommandContext& state, const CommandLine& line);

/// Applies a unit or category limit to occupied computer seats.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_ai_limit(CommandContext& state, const CommandLine& line);

/// Sets the integer target rate or resets it to 45 frames per second.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_render_target(CommandContext& state, const CommandLine& line);

/// Sets the integer minimum rate or resets it to five frames per second.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_render_min(CommandContext& state, const CommandLine& line);

/// Negates the frame interval or sets it to the reciprocal rate in seconds.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_max_fps(CommandContext& state, const CommandLine& line);

/// Toggles the redraw percentage or limits it to the range 0 through 101.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_kenny(CommandContext& state, const CommandLine& line);

/// Toggles default Alt handling or sets it inversely, then applies the settings.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_switch_alt(CommandContext& state, const CommandLine& line);

/// Subtracts horizontal and vertical margins from map dimensions in pixels.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_edge(CommandContext& state, const CommandLine& line);

/// Offsets the build point in whole tiles for the move command only.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_move_point(CommandContext& state, const CommandLine& line);

/// Fills the local seat's pool up to its cap and adds that gap to the total.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_fill_local_pool(CommandContext& state, const CommandLine& line);

/// Selects the periodic view of an occupied playable seat.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_view_seat(CommandContext& state, const CommandLine& line);

/// Applies the interface scroll speed limits to the first argument.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_scroll_speed(CommandContext& state, const CommandLine& line);

/// Scales both contours by 256 and truncates each toward zero.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_contour(CommandContext& state, const CommandLine& line);

/// Copies the film directory and removes one trailing path separator.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_film_directory(CommandContext& state, const CommandLine& line);

/// Accepts a positive number of steps between recorded frames.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_film_speed(CommandContext& state, const CommandLine& line);

/// Toggles locked updates or enables them with one through five steps.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_lock_updates(CommandContext& state, const CommandLine& line);

/// Toggles phase marks or starts a fresh interval for a positive sample count.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_profile(CommandContext& state, const CommandLine& line);

/// Toggles each named phase in argument order, including repeats.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_toggle_profile_ignore(CommandContext& state, const CommandLine& line);

/// Runs the command's text file with all classes enabled and restores the build point.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_include_debugdat(CommandContext& state, const CommandLine& line);

/// Places each matching definition across the map or runs the command file.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_spawn_or_run_debugdat(CommandContext& state, const CommandLine& line);

/// Requests a platform diagnostic only when both developer switches are set.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_debug_break(CommandContext& state, const CommandLine& line);

/// Writes the requested seat's weights to the named binary file.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_print_weights(CommandContext& state, const CommandLine& line);

/// Sets the error percentage, using zero for values outside zero through 100.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_send_error(CommandContext& state, const CommandLine& line);

/// Offers the specified amount of mana to a playable seat.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_give_mana(CommandContext& state, const CommandLine& line);

/// Accepts a mana sharing limit between zero and one inclusive.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_share_mana_limit(CommandContext& state, const CommandLine& line);

/// Accepts a sharing fraction between zero and one inclusive.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_share_mana_pct(CommandContext& state, const CommandLine& line);

/// Toggles outgoing compression and announces its new state when sending is enabled.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_toggle_compression(CommandContext& state, const CommandLine& line);

/// Joins the words after the command and announces the name for each selected unit.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_name_unit(CommandContext& state, const CommandLine& line);

/// Toggles the water effect or sets its frequency or amplitude.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_wacky_water(CommandContext& state, const CommandLine& line);

/// Sets the single-precision veteran multiplier when supplied.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_vet_mul(CommandContext& state, const CommandLine& line);

/// Sets the maximum veteran level when supplied.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_vet_max(CommandContext& state, const CommandLine& line);

/// Toggles or sets the unit color key override.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_no_unit_color_key(CommandContext& state, const CommandLine& line);

/// Toggles or sets the statistics display.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_stats(CommandContext& state, const CommandLine& line);

/// Toggles the radar byte. A bound refresh applies that byte to the live radar.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_radar(CommandContext& state, const CommandLine& line);

/// Toggles line of sight, or sets it from Off or On. A bound hook refills sight.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_line_of_sight(CommandContext& state, const CommandLine& line);

/// Toggles the mapped view. A bound hook refills sight.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_mapping(CommandContext& state, const CommandLine& line);

/// Toggles doubled damage and clears halved damage when doubling turns on.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_double_shot(CommandContext& state, const CommandLine& line);

/// Toggles halved damage and clears doubled damage when halving turns on.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_half_shot(CommandContext& state, const CommandLine& line);

/// Turns line of sight and the mapped view off. A bound hook refills sight.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_set_now_i_see(CommandContext& state, const CommandLine& line);

/// Writes a poster of the current view. A bound hook performs the write.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_make_poster(CommandContext& state, const CommandLine& line);

/// Fills mana on the selected units when that service is bound.
/// @param[in,out] state active match and command services
/// @param line parsed command and arguments
void console_fill_selected_mana(CommandContext& state, const CommandLine& line);

} // namespace oa::kingdoms::ui::console
