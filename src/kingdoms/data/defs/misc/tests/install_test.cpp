// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed Kingdoms definitions: every stored value matches the files
// the game reads. Without OA_KINGDOMS_GAME_DIR the test skips.

#include "oa/kingdoms/data/defs_misc.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace defs = oa::kingdoms::data::defs_misc;

namespace {

std::string_view as_text(const std::vector<uint8_t>& bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

const defs::KeyBinding* binding_named(const defs::KeyCommands& commands, std::string_view name) {
    for (const defs::KeyBinding& binding : commands.bindings)
        if (binding.name == name)
            return &binding;
    return nullptr;
}

} // namespace

int main() {
    const auto folder =
        oa::test::require_kingdoms_game_directory("Kingdoms gods, render, music, keys and startup");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    const auto gods = store.read("gamedata/gods.tdf");
    defs::GodSchedule schedule{};
    OA_CHECK(defs::read_god_schedule(as_text(gods.bytes), &schedule));
    OA_CHECK(schedule.window_open);
    OA_CHECK(schedule.game_chance == static_cast<float>(0.1));
    OA_CHECK(schedule.earliest_second == 1800);
    OA_CHECK(schedule.latest_second == 3600);

    const auto render = store.read("gamedata/render.tdf");
    defs::RenderSettings settings{};
    OA_CHECK(defs::read_render_settings(as_text(render.bytes), &settings));
    OA_CHECK(settings.listed);
    OA_CHECK(settings.transparent_color == 5);

    const auto interface_file = store.read("gamedata/interface.tdf");
    defs::InterfaceMusic music{};
    OA_CHECK(defs::read_interface_music(as_text(interface_file.bytes), &music));
    OA_CHECK(music.listed);
    OA_CHECK(music.tracks.size() == 1);
    OA_CHECK(music.tracks[0] == 15);

    // A loose keys file is opened on its own, ahead of the copy under game data.
    const auto keys = store.read("Keys.tdf", oa::LoosePolicy::prefer_loose);
    defs::KeyCommands commands{};
    OA_CHECK(defs::read_key_commands(as_text(keys.bytes), &commands));
    OA_CHECK(commands.section_present);
    OA_CHECK(commands.bindings.size() == 335);
    uint32_t set = 0;
    for (const defs::KeyBinding& binding : commands.bindings)
        if (binding.command_set)
            ++set;
    OA_CHECK(set == 152);
    const defs::KeyBinding* attack = binding_named(commands, "LOWER_A");
    OA_CHECK(attack != nullptr && attack->command == "UnitCommand Attack");
    const defs::KeyBinding* select = binding_named(commands, "CTRL_A");
    OA_CHECK(select != nullptr && select->command == "SelectAllUnits");
    const defs::KeyBinding* enter = binding_named(commands, "CTRL_ENTER");
    OA_CHECK(enter != nullptr && !enter->command_set);
    const defs::KeyBinding* monarch = binding_named(commands, "CTRL_M");
    OA_CHECK(monarch != nullptr && monarch->command == "SelectUnits Monarch, TrackUnit");

    const auto startup = store.read("Startup.tdf", oa::LoosePolicy::prefer_loose);
    defs::EarlyMessage message{};
    OA_CHECK(
        defs::read_early_message(
            as_text(startup.bytes), defs::EarlyNotice::disc_missing, "english", &message
        )
    );
    OA_CHECK(message.from_file);
    OA_CHECK(message.text.find("TA: Kingdoms") != std::string::npos);
    OA_CHECK(
        defs::read_early_message(
            as_text(startup.bytes), defs::EarlyNotice::graphics_version, "English", &message
        )
    );
    OA_CHECK(message.from_file);
    OA_CHECK(message.text.find("DirectX") != std::string::npos);
    OA_CHECK(
        defs::read_early_message(
            as_text(startup.bytes), defs::EarlyNotice::install_error, "spanish", &message
        )
    );
    OA_CHECK(message.from_file);
    OA_CHECK(!message.text.empty());
    OA_CHECK(
        defs::read_early_message(
            as_text(startup.bytes), defs::EarlyNotice::data_missing, "no-such-language", &message
        )
    );
    OA_CHECK(!message.from_file);
    OA_CHECK(message.text == "Missing Game Data");

    return oa::test::check_exit_status();
}
