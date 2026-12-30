// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit speech through synthetic SDL input: the commander clicked says its
// select line and, clicked onto open ground, its order line, in a run's
// first skirmish and in the next one; "+Sing" sings the select line. Then
// chosen units destroy themselves: the commander's last count is read out
// before its forces' end, and the side panel is empty once they are dead.
#include "oa/app/runtime.hpp"
#include "oa/audio/game_audio.hpp"
#include "oa/audio/unit_announcements.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/languages/unit_texts.hpp"
#include "oa/ui/hud/order_panel.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

using oa::audio::game_audio::UnitAnnouncementCategory;

// Ticks the speech queue keeps the sound device to itself after a line: the
// next line is heard only this many ticks after the last one.
constexpr int kSpeechWindowTicks = 30;
// Ticks the first skirmish plays before its commander is clicked, so that
// it speaks later in its game than the second skirmish's commander does.
constexpr int kFirstSkirmishTicks = 600;
// Ticks an order given with a click has to be acknowledged in.
constexpr int kAcknowledgeTicks = 15;
// Ticks one frame owes in which chosen units count down and die: the count
// takes five seconds, and the blast comes less than a second after "zero".
constexpr uint32_t kLastWordsTicks = 240;
// Map pixels from the commander to the units placed beside it.
constexpr int32_t kBeside = 120;
// Canvas pixels from the commander to the ground the order click tries.
constexpr std::array<std::pair<float, float>, 4> kGroundOffsets{
    {{120.0F, 0.0F}, {-120.0F, 0.0F}, {0.0F, 100.0F}, {0.0F, -100.0F}}
};

[[noreturn]] void fail(const std::string& what) {
    throw std::runtime_error("unit speech check: " + what);
}

} // namespace

void Runtime::check_unit_speech() {
    if (sdl_.renderer == nullptr || sdl_.window == nullptr)
        fail("needs the SDL renderer");
    bool running = true;
    const auto send = [&](SDL_EventType type, uint8_t button, float x, float y) {
        float window_x = 0.0F;
        float window_y = 0.0F;
        if (!frame_to_window(sdl_.renderer, x, y, &window_x, &window_y))
            fail(SDL_GetError());
        SDL_Event event{};
        event.type = type;
        if (type == SDL_EVENT_MOUSE_MOTION) {
            event.motion.windowID = SDL_GetWindowID(sdl_.window);
            event.motion.x = window_x;
            event.motion.y = window_y;
        } else {
            event.button.windowID = SDL_GetWindowID(sdl_.window);
            event.button.button = button;
            event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.clicks = 1;
            event.button.x = window_x;
            event.button.y = window_y;
        }
        dispatch_event(event, running);
    };
    const auto click = [&](float x, float y) {
        send(SDL_EVENT_MOUSE_MOTION, 0, x, y);
        send(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
        send(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y);
    };
    // Lines presented while the match plays on; each tick presents one, as
    // a frame does.
    std::vector<oa::audio::game_audio::UnitAnnouncement> heard;
    const auto present = [&] {
        for (auto& line : offline_services_.pump_announcements())
            heard.push_back(std::move(line));
    };
    const auto play = [&](int ticks) {
        for (int tick = 0; tick < ticks; ++tick) {
            step_match_simulation();
            present();
        }
    };
    // The sound resources a unit may play for a category: its own from
    // SOUND.TDF, or the novelty voice's two while "+Sing" is on.
    const auto offered = [&](uint16_t unit, UnitAnnouncementCategory category) {
        std::vector<std::string> sounds;
        if (novelty_voice_ != 0) {
            for (const auto& name : novelty_sounds_)
                sounds.push_back(oa::audio::game_audio::sound_resource(name));
            return sounds;
        }
        const auto* definition = definition_for(unit);
        if (definition == nullptr)
            fail("the commander has no unit definition");
        const auto* choices = unit_sound_catalog_.choices(definition->sound_category, category);
        if (choices != nullptr)
            for (const auto& choice : *choices)
                sounds.push_back(oa::audio::game_audio::sound_resource(choice.sound));
        return sounds;
    };
    // The unit's line of the category heard since `from` must play one of
    // the sounds the unit offers for it.
    const auto said = [&](std::size_t from,
                          uint16_t unit,
                          UnitAnnouncementCategory category,
                          const std::string& what) {
        const auto sounds = offered(unit, category);
        if (sounds.empty())
            fail("the commander's sound category offers no sound for " + what);
        for (std::size_t index = from; index < heard.size(); ++index) {
            const auto& line = heard[index];
            if (line.unit_index != unit || line.category != category)
                continue;
            if (!line.sound_resource)
                fail(what + ": the line was presented without a sound");
            if (std::find(sounds.begin(), sounds.end(), *line.sound_resource) == sounds.end())
                fail(what + ": the line played " + *line.sound_resource);
            return;
        }
        fail(what + ": the line was not presented");
    };

    const auto skirmish = [&](std::string_view which, int ticks_before) {
        const std::string name(which);
        start_benchmark_skirmish();
        apply_output_mode();
        // --mute keeps the sound device closed; the queue still chooses the
        // sound each line plays.
        offline_services_.announcement_gates().play_audio = true;
        uint16_t commander = 0;
        for (const auto& slot : match_->world().slots)
            if (commander == 0 && slot.unit != nullptr && slot.record.type_index != 0 &&
                slot.record.owner_index == match_local_player_)
                commander = slot.unit_index;
        if (commander == 0)
            fail(name + ": found no local commander");
        // A line plays only once the window after the last one has passed,
        // and a match's first line no sooner than its first second.
        play(ticks_before + kSpeechWindowTicks);
        center_camera_on_unit(commander);
        const auto canvas_of_commander = [&] {
            const auto viewport = live_viewport(match_camera_x_, match_camera_z_);
            const auto point =
                project_match_point(viewport, match_->world().slots[commander].unit->position);
            return std::pair{static_cast<float>(point.x), static_cast<float>(point.y)};
        };

        auto [unit_x, unit_y] = canvas_of_commander();
        std::size_t from = heard.size();
        click(unit_x, unit_y);
        if (selected_match_unit_ != commander)
            fail(name + ": a click did not select the commander");
        present();
        said(from, commander, UnitAnnouncementCategory::select, name + ": the selected commander");

        play(kSpeechWindowTicks);
        std::tie(unit_x, unit_y) = canvas_of_commander();
        std::optional<std::pair<float, float>> ground;
        for (const auto& [dx, dy] : kGroundOffsets) {
            update_pointer(unit_x + dx, unit_y + dy);
            if (!ground && hovered_match_unit_ == 0 && match_world_point(unit_x + dx, unit_y + dy))
                ground = std::pair{unit_x + dx, unit_y + dy};
        }
        if (!ground)
            fail(name + ": found no open ground beside the commander");
        from = heard.size();
        click(ground->first, ground->second);
        play(kAcknowledgeTicks);
        said(
            from,
            commander,
            UnitAnnouncementCategory::acknowledge,
            name + ": the commander sent to open ground"
        );
        return commander;
    };

    skirmish("the first skirmish", kFirstSkirmishTicks);
    leave_match();
    load(Screen::main_menu);
    // What the first skirmish said, and when, must not silence the second.
    const auto commander = skirmish("the second skirmish", 0);

    // "+Sing": the select line sings instead.
    toggle_novelty_voice();
    play(kSpeechWindowTicks);
    const auto viewport = live_viewport(match_camera_x_, match_camera_z_);
    const auto point =
        project_match_point(viewport, match_->world().slots[commander].unit->position);
    const std::size_t from = heard.size();
    click(static_cast<float>(point.x), static_cast<float>(point.y));
    present();
    said(from, commander, UnitAnnouncementCategory::select, "\"+Sing\": the selected commander");
    toggle_novelty_voice();
    std::cout << "unit speech check: the commander said its select and order lines in two "
                 "skirmishes, and sang with +Sing\n";

    leave_match();
    load(Screen::main_menu);
    check_last_words();
}

void Runtime::check_last_words() {
    start_benchmark_skirmish();
    const uint16_t commander = selected_match_unit_;
    if (!match_unit_present(commander))
        fail("the last words' skirmish has no chosen commander");
    const auto& at = match_->world().slots[commander].unit->position;
    const auto middle_x = static_cast<int32_t>(at[0] >> 16U);
    const auto middle_z = static_cast<int32_t>(at[2] >> 16U);
    const auto beside = [&](int32_t side) {
        return place_check_unit("ARMPW", match_local_player_, middle_x + side * kBeside, middle_z);
    };
    char idle_name[256];
    oa::ui::hud::format_idle_page_name(
        idle_name, sizeof idle_name, match_side_name_prefix().c_str()
    );
    const std::string idle = oa::data::defs::gui_path(idle_name);
    const auto choose = [&](const std::vector<uint16_t>& units, const std::string& what) {
        for (auto& slot : match_->world().slots)
            if (slot.unit != nullptr)
                slot.unit->flags &= ~static_cast<uint32_t>(OA_UNIT_FLAG_SELECTED);
        for (const auto unit : units)
            match_->world().slots[unit].unit->flags |= OA_UNIT_FLAG_SELECTED;
        adopt_selected_units();
        if (selected_local_ids() != units || match_hud_panel_ == idle)
            fail(what + ": the side panel does not show the chosen units");
    };
    // The units count down and die within one frame's ticks.
    const auto destroy = [&](const std::vector<uint16_t>& units, const std::string& what) {
        match_->toggle_self_destruct(units);
        std::ignore = run_granted_ticks(kLastWordsTicks);
        for (const auto unit : units)
            if (match_unit_present(unit))
                fail(what + ": a unit outlived its countdown");
    };
    const auto check_emptied = [&](const std::string& what) {
        if (selected_match_unit_ != 0 || match_hud_panel_ != idle)
            fail(what + ": once dead, they leave " + match_hud_panel_ + " in the side panel");
    };
    const std::string alone = "a unit chosen alone";
    const std::vector<uint16_t> one{beside(1)};
    choose(one, alone);
    destroy(one, alone);
    check_emptied(alone);

    // The first of two falls and a new unit takes its slot, as a factory's
    // next one does: the panel still empties with the second.
    const std::string pair = "two units, the first one's slot taken again";
    std::vector<uint16_t> two{beside(3), beside(-3)};
    std::sort(two.begin(), two.end());
    choose(two, pair);
    destroy({two.front()}, pair);
    if (match_hud_panel_ == idle)
        fail(pair + ": the panel emptied while a chosen unit lives");
    const uint16_t newcomer = beside(3);
    if (newcomer != two.front())
        fail(pair + ": the new unit did not take the fallen one's slot");
    destroy({two.back()}, pair);
    check_emptied(pair);

    std::vector<uint16_t> last{commander, newcomer, beside(-1)};
    const auto* definition = definition_for(commander);
    if (definition == nullptr)
        fail("the commander has no unit definition");
    const std::string speaker(
        oa::data::languages::unit_display_name(definition->unit_name, definition->display_name)
    );
    const auto* setup =
        oa::world_player_info(&match_->state(), &match_->state().game.players[match_local_player_]);
    if (setup == nullptr)
        fail("the local player has no side");
    const std::string forces = std::string(oa::data::defs::side_name(setup->side)) + ' ';
    std::sort(last.begin(), last.end());
    const std::string commanded = "the commander and two more";
    choose(last, commanded);
    destroy(last, commanded);
    check_emptied(commanded);
    // What is still queued is read out too, as the next frames would.
    for (std::size_t pump = 0; pump < oa::audio::game_audio::AnnouncementQueue::capacity; ++pump)
        present_unit_announcements();
    const auto lines = match_message_lines();
    const auto count = std::find(lines.begin(), lines.end(), speaker + ": " + translate_ui("zero"));
    const auto end = std::find_if(lines.begin(), lines.end(), [&](const std::string& line) {
        return line.starts_with(forces);
    });
    std::string log;
    for (const auto& line : lines)
        log += "\n  " + line;
    if (count == lines.end() || end == lines.end())
        fail("the log lacks the commander's last count or its forces' end:" + log);
    if (end < count)
        fail("the commander's last count comes after its forces' end:" + log);
    if (end + 1 != lines.end())
        fail("a line follows the end of the last forces:" + log);
    std::cout << "unit speech check: \"" << *count << "\" was read out before \"" << *end
              << "\", and the side panel emptied with the last chosen unit\n";
}

} // namespace oa::app
