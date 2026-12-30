// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saving a watched battle into the shared keyframe reel, and continuing a
// headless recording from the nearest kept moment.

#include "recording_keyframes.hpp"

#include "match_setup.hpp"
#include "runtime_calls.hpp"

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/data/persist/match_sections.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace oa::kingdoms::app {
namespace {

namespace sb = oa::data::save_bank;
namespace keyframes = oa::session::keyframes;

/// Forgets the saved bytes of ticks the reel has dropped.
void drop_images(RecordingKeyframes& frames, const std::vector<uint32_t>& ticks) {
    for (const uint32_t tick : ticks)
        frames.images.erase(tick);
}

/// Writes one whole file into `bytes`, replacing an earlier write.
bool keep_file(void* context, const char*, const uint8_t* data, std::size_t size) {
    if (data == nullptr && size != 0)
        return false;
    auto& bytes = *static_cast<std::vector<uint8_t>*>(context);
    bytes.assign(data, data + size);
    return true;
}

/// Reads the one file `keep_file` stored.
bool read_kept(void* context, const char*, sb::ByteImage* out) {
    const auto& bytes = *static_cast<const std::vector<uint8_t>*>(context);
    if (bytes.size() > sb::bank_image_byte_limit)
        return false;
    return sb::byte_image_assign(out, bytes.data(), static_cast<uint32_t>(bytes.size()));
}

/// A kept moment has to name units, or restoring it would start an empty battle.
bool image_has_units(std::vector<uint8_t>& saved) {
    if (saved.empty() || saved.size() > sb::bank_image_byte_limit)
        return false;
    const sb::FileSource files{&saved, read_kept};
    auto game = data::persist::save_open_kingdoms_saved_game("keyframe.sav", files);
    if (!game)
        return false;
    auto* bank = game.get();
    return sb::bank_open_account(bank, "Units") && sb::bank_get_int(bank, "Number of Units", 0) > 0;
}

} // namespace

RecordingKeyframes::RecordingKeyframes() {
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    reel.set_budget(keyframes::keyframe_budget_bytes_ios);
#endif
}

std::string
recording_jump_line(uint32_t restored, uint32_t target, uint32_t simulated, int64_t milliseconds) {
    std::ostringstream line;
    line << "Recording keyframe restored at tick " << restored << "; jump to " << target
         << " simulated " << simulated << " ticks in " << milliseconds << " ms.\n";
    return line.str();
}

namespace match_calls {

void take_recording_keyframe(Setup& state, uint32_t tick) {
    auto* frames = state.recording_keyframes.get();
    if (frames == nullptr || frames->refused || !state.recorded)
        return;
    if (frames->reel.contains(tick) || !keyframes::keyframe_due(tick))
        return;
    const bool catching = frames->landing != 0;
    const uint32_t kept_near = catching ? frames->landing : state.game.sim_tick;
    if (catching && !keyframes::keyframe_kept(tick, kept_near))
        return;

    std::vector<uint8_t> saved;
    const sb::FileSink files{&saved, keep_file};
    bool wrote = false;
    try {
        wrote = write_battle_save(state, "keyframe.sav", &files) && !saved.empty();
    } catch (const std::exception&) {
        wrote = false;
    }
    // A tick can be too early to save, or can save before any unit exists.
    // A later one still can, so neither is the reel's refusal.
    if (!wrote || !image_has_units(saved)) {
        if (!wrote && !frames->noted_failure) {
            std::fprintf(
                stderr,
                "open-annihilation: no keyframe at tick %u: the battle could not be saved\n",
                tick
            );
            frames->noted_failure = true;
        }
        return;
    }

    frames->images.insert_or_assign(tick, saved);
    frames->working.swap(saved);
    frames->working.clear();
    frames->reel.set_working_bytes(frames->working.capacity());
    frames->reel.add(tick, frames->images.find(tick)->second.size());
    // The working buffer alone, before any kept moment, is the reel's budget.
    if (frames->reel.base_bytes() + frames->reel.working_bytes() > frames->reel.budget()) {
        frames->reel.forget(tick);
        frames->images.erase(tick);
        frames->working.clear();
        frames->working.shrink_to_fit();
        frames->reel.set_working_bytes(0);
        if (!frames->refused) {
            std::fprintf(
                stderr, "open-annihilation: no keyframe at tick %u: over the memory budget\n", tick
            );
            frames->refused = true;
        }
    }
}

void note_recording_keyframes(Setup& state, uint32_t after, uint32_t through) {
    auto* frames = state.recording_keyframes.get();
    // A catch-up restores a moment and runs to its landing. Saving along that
    // run would make a jump through a long recording wait on every ten seconds
    // it crosses, which is the wait the jump is there to avoid.
    if (frames == nullptr || !state.recorded || through <= after || frames->landing != 0)
        return;
    for (uint32_t tick = after + 1;; ++tick) {
        if (keyframes::keyframe_due(tick))
            take_recording_keyframe(state, tick);
        if (tick == through)
            break;
    }
    drop_images(*frames, frames->reel.thin(through));
    drop_images(*frames, frames->reel.evict(through));
}

void write_recorded_scores(const Setup& state, std::ostream& out) {
    for (const auto& seat : state.game.players)
        if (seat.occupied && seat.index != state.game.local_seat)
            out << "Recorded score " << seat.name << ' ' << seat.kills << ' ' << seat.losses << ' '
                << seat.score << '\n';
}

} // namespace match_calls

namespace runtime_calls {

std::shared_ptr<RecordingKeyframes> armed_keyframes(std::shared_ptr<RecordingKeyframes> frames) {
    if (!frames)
        frames = std::make_shared<RecordingKeyframes>();
    return frames;
}

bool open_keyframe_image(LiveBattle& battle, std::span<const uint8_t> image) {
    if (image.empty() || image.size() > sb::bank_image_byte_limit)
        return false;
    // The span has to outlive the read, and the read copies it.
    std::vector<uint8_t> bytes(image.begin(), image.end());
    const sb::FileSource files{&bytes, read_kept};
    auto game = data::persist::save_open_kingdoms_saved_game("keyframe.sav", files);
    if (!game)
        return false;
    auto* bank = game.get();
    if (!sb::bank_open_account(bank, "Units") || sb::bank_get_int(bank, "Number of Units", 0) <= 0)
        return false;
    battle.resume = std::move(game);
    return true;
}

namespace {

/// Loads the watched battle and keeps it, without simulating a tick.
std::string load_recorded_battle(Runtime& runtime, LiveBattle& battle) {
    std::string part;
    const auto problem = open_recorded_match(runtime, part, &battle, std::optional<std::size_t>{0});
    runtime.terrain_report += part;
    if (!problem.empty())
        return problem;
    if (!runtime.match_completed || battle.state == nullptr)
        return "The recorded battle did not start.";
    // A counted playback stops at a result the same way one load of every tick does.
    battle.state->counted_run = true;
    return {};
}

/// Lists the units now, in the same lines a straight playback writes at its end.
std::string append_recorded_units(Runtime& runtime, Setup& state) {
    std::ostringstream out;
    if (!report_units(state, "FINAL", out))
        return "Live unit has an invalid type or order queue.";
    if (state.recorded)
        write_recorded_scores(state, out);
    runtime.terrain_report += out.str();
    return {};
}

/// Plays `count` more ticks of the battle that is already loaded.
std::string play_recorded_ticks(LiveBattle& battle, std::size_t count) {
    if (count == 0 || battle.state == nullptr)
        return {};
    const auto ran = advance_match(*battle.state, count, tick::ReplayOutput::simulation);
    if (ran != count && plays_on(*battle.state))
        return "The skirmish stopped before the requested tick.";
    return {};
}

} // namespace

std::string play_demo_jumps(Runtime& runtime) {
    // Jumps run in the order of the tick that arms them.
    auto seeks = runtime.recording_seeks;
    std::ranges::sort(seeks, [](const RecordingSeek& earlier, const RecordingSeek& later) {
        return earlier.from < later.from;
    });
    auto battle = begin_battle(runtime.options, true, live_pace(runtime), runtime.ui_rules);
    battle->recording_keyframes = armed_keyframes({});
    if (const auto problem = load_recorded_battle(runtime, *battle); !problem.empty())
        return problem;
    const auto at = [&]() -> uint32_t { return battle->state ? battle->state->game.sim_tick : 0U; };
    const auto end = static_cast<uint32_t>(runtime.match_ticks.value_or(0));
    const auto play_to = [&](uint32_t target) -> std::string {
        if (target < at())
            return {};
        if (const auto problem = play_recorded_ticks(*battle, target - at()); !problem.empty())
            return problem;
        return append_recorded_units(runtime, *battle->state);
    };

    for (const RecordingSeek& seek : seeks) {
        if (seek.from > at()) {
            if (const auto problem = play_to(seek.from); !problem.empty())
                return problem;
        }
        if (seek.to >= at())
            continue;
        std::vector<uint8_t> image;
        if (const auto* frames = battle->recording_keyframes.get()) {
            if (const auto tick = frames->reel.nearest_at_or_before(seek.to)) {
                // The opening save is the battle's own start. Restoring it
                // diverges from playing the recording through, so a jump to
                // the start begins again.
                if (*tick != 0) {
                    const auto found = frames->images.find(*tick);
                    if (found != frames->images.end())
                        image = found->second;
                }
            }
        }
        // The kept moments live on the battle, so dropping its match keeps them.
        battle->state.reset();
        if (image.empty()) {
            if (const auto problem = load_recorded_battle(runtime, *battle); !problem.empty())
                return problem;
            if (const auto problem = play_to(seek.to); !problem.empty())
                return problem;
            continue;
        }
        if (!open_keyframe_image(*battle, image))
            return "The recording could not restore a kept moment.";
        const auto began = std::chrono::steady_clock::now();
        if (const auto problem = load_recorded_battle(runtime, *battle); !problem.empty())
            return problem;
        const auto restored = at();
        if (restored > seek.to)
            return "The recording could not restore a kept moment.";
        // The sample counter of a loaded moment starts at zero. The simulation
        // tick is already that moment, so the catch-up must not list the
        // opening units a second time.
        battle->state->sampled = restored;
        if (auto* frames = battle->recording_keyframes.get())
            frames->landing = seek.to;
        const auto distance = static_cast<std::size_t>(seek.to - restored);
        auto problem = play_recorded_ticks(*battle, distance);
        if (auto* frames = battle->recording_keyframes.get())
            frames->landing = 0;
        if (!problem.empty())
            return problem;
        const auto landed = at();
        if (landed < restored)
            return "The recording could not restore a kept moment.";
        if (const auto listed = append_recorded_units(runtime, *battle->state); !listed.empty())
            return listed;
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - began
        );
        const auto milliseconds = elapsed.count() < 0 ? int64_t{0} : elapsed.count();
        runtime.terrain_report +=
            recording_jump_line(restored, seek.to, landed - restored, milliseconds);
    }
    if (end > at()) {
        if (const auto problem = play_to(end); !problem.empty())
            return problem;
    }
    return {};
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
