// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// God timing, the clear colour, menu tracks and key commands.

#include "oa/kingdoms/data/defs_misc.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <string_view>

namespace defs = oa::kingdoms::data::defs_misc;

namespace {

constexpr std::string_view kGods = R"(
[TIMING]
{
	GameChance = 0.1;
	AppearTimeMin = 30.0;
	AppearTimeMax = 60.0;
}
)";

constexpr std::string_view kRender = "[RENDERINFO]\n{\n\ttransparentcolor=5;\n}\n";
constexpr std::string_view kMusic = "[InterfaceMusic]\n{\n\tmusictracks = 15;\n}\n";

constexpr std::string_view kKeys = R"(
[CUSTOMKEYS]
{
	LOWER_A = UnitCommand Attack;
	CTRL_ENTER = ;
	NOT_A_KEY = Ignored;
}
)";

const defs::KeyBinding* binding_named(const defs::KeyCommands& commands, std::string_view name) {
    for (const defs::KeyBinding& binding : commands.bindings)
        if (binding.name == name)
            return &binding;
    return nullptr;
}

void test_gods() {
    defs::GodSchedule schedule{};
    OA_CHECK(defs::read_god_schedule(kGods, &schedule));
    OA_CHECK(schedule.window_open);
    OA_CHECK(schedule.game_chance == static_cast<float>(0.1));
    OA_CHECK(schedule.earliest_second == 1800);
    OA_CHECK(schedule.latest_second == 3600);

    int16_t second = -1;
    uint32_t used = 0;
    const int32_t god_based[] = {0, 32767};
    OA_CHECK(defs::god_appearance_second(schedule, god_based, &used, &second));
    OA_CHECK(used == 2);
    OA_CHECK(second == 3599);

    const int32_t quiet[] = {32767};
    OA_CHECK(defs::god_appearance_second(schedule, quiet, &used, &second));
    OA_CHECK(used == 1);
    OA_CHECK(second == 0);

    defs::GodSchedule closed{};
    OA_CHECK(
        defs::read_god_schedule(
            "[TIMING]{GameChance=-1;AppearTimeMin=30;AppearTimeMax=60;}", &closed
        )
    );
    OA_CHECK(!closed.window_open);
    OA_CHECK(closed.game_chance == 0.f);
    const int32_t fallback[] = {13108, 0};
    OA_CHECK(defs::god_appearance_second(closed, fallback, &used, &second));
    OA_CHECK(used == 2);
    OA_CHECK(second == 1800);
    const int32_t no_god[] = {0};
    OA_CHECK(defs::god_appearance_second(closed, no_god, &used, &second));
    OA_CHECK(second == 0);

    defs::GodSchedule missing{};
    OA_CHECK(defs::read_god_schedule({}, &missing));
    OA_CHECK(!missing.window_open);
    OA_CHECK(!defs::read_god_schedule("[TIMING]", &schedule));

    defs::GodSchedule edge{};
    edge.window_open = true;
    edge.game_chance = 0.7f;
    edge.latest_second = 60;
    const int32_t misses[] = {22938, 1};
    OA_CHECK(defs::god_appearance_second(edge, misses, &used, &second));
    OA_CHECK(used == 1);
    OA_CHECK(second == 0);
    const int32_t hits[] = {22937, 0};
    OA_CHECK(defs::god_appearance_second(edge, hits, &used, &second));
    OA_CHECK(used == 2);
}

void test_render_and_music() {
    defs::RenderSettings render{};
    OA_CHECK(defs::read_render_settings(kRender, &render));
    OA_CHECK(render.listed);
    OA_CHECK(render.transparent_color == 5);
    OA_CHECK(defs::read_render_settings("[RENDERINFO]{other=1;}", &render));
    OA_CHECK(render.listed);
    OA_CHECK(render.transparent_color == 5);
    OA_CHECK(defs::read_render_settings({}, &render));
    OA_CHECK(!render.listed);
    OA_CHECK(render.transparent_color == 0);
    OA_CHECK(defs::read_render_settings("[OTHER]{transparentcolor=9;}", &render));
    OA_CHECK(!render.listed);
    OA_CHECK(render.transparent_color == 0);

    defs::InterfaceMusic music{};
    OA_CHECK(defs::read_interface_music(kMusic, &music));
    OA_CHECK(music.listed);
    OA_CHECK(music.tracks.size() == 1);
    OA_CHECK(music.tracks[0] == 15);
    OA_CHECK(defs::read_interface_music("[InterfaceMusic]{musictracks=1, 2 3\t4\n5;}", &music));
    OA_CHECK(music.tracks.size() == 5);
    OA_CHECK(music.tracks[0] == 1);
    OA_CHECK(music.tracks[4] == 5);
    OA_CHECK(defs::read_interface_music("[InterfaceMusic]{}", &music));
    OA_CHECK(music.listed);
    OA_CHECK(music.tracks.empty());
    OA_CHECK(defs::read_interface_music({}, &music));
    OA_CHECK(!music.listed);
}

void test_keys_and_startup() {
    defs::KeyCommands commands{};
    OA_CHECK(defs::read_key_commands(kKeys, &commands));
    OA_CHECK(commands.section_present);
    OA_CHECK(commands.bindings.size() == 335);
    const defs::KeyBinding* attack = binding_named(commands, "LOWER_A");
    OA_CHECK(attack != nullptr);
    OA_CHECK(attack->code == 97);
    OA_CHECK(attack->command_set);
    OA_CHECK(attack->command == "UnitCommand Attack");
    const defs::KeyBinding* enter = binding_named(commands, "CTRL_ENTER");
    OA_CHECK(enter != nullptr);
    OA_CHECK(enter->code == 280);
    OA_CHECK(!enter->command_set);
    OA_CHECK(binding_named(commands, "NOT_A_KEY") == nullptr);
    const defs::KeyBinding* first_a6 = nullptr;
    const defs::KeyBinding* second_a6 = nullptr;
    for (const defs::KeyBinding& binding : commands.bindings) {
        if (binding.name != "XCHAR_A6")
            continue;
        if (first_a6 == nullptr)
            first_a6 = &binding;
        else
            second_a6 = &binding;
    }
    OA_CHECK(first_a6 != nullptr && second_a6 != nullptr);
    OA_CHECK(first_a6->code == 166);
    OA_CHECK(second_a6->code == 167);

    OA_CHECK(defs::read_key_commands({}, &commands));
    OA_CHECK(!commands.section_present);
    OA_CHECK(!commands.bindings.front().command_set);
}

/// One change of a keys file: what it was, and what it must be, byte for byte.
struct TextChange {
    std::string_view before;
    std::string_view name;
    std::string_view command;
    std::string_view after;
};

void test_key_text() {
    static constexpr TextChange changes[] = {
        // The comment behind the value and the other line stay.
        {"[CUSTOMKEYS]\n{\n\tLOWER_A = Old; // the attack\n\tLOWER_B =;\n}\n",
         "LOWER_A",
         "NetScorecard",
         "[CUSTOMKEYS]\n{\n\tLOWER_A = NetScorecard; // the attack\n\tLOWER_B =;\n}\n"},
        // Windows line ends, a name in another case and an empty value.
        {"[CustomKeys]\r\n{\r\n\tLower_B =;\r\n}\r\n",
         "LOWER_B",
         "SaveGame",
         "[CustomKeys]\r\n{\r\n\tLower_B = SaveGame;\r\n}\r\n"},
        {"[CUSTOMKEYS]{CTRL_S=SaveGame;}", "CTRL_S", "", "[CUSTOMKEYS]{CTRL_S= ;}"},
        // A key the section does not name goes before its closing brace.
        {"[CUSTOMKEYS]\n{\n\tLOWER_A = One;\n}\n[OTHER]\n{\n}\n",
         "F5",
         "Briefing",
         "[CUSTOMKEYS]\n{\n\tLOWER_A = One;\n\n\tF5 = Briefing;}\n[OTHER]\n{\n}\n"},
        // An entry in a comment, or in another section, is not the key's, and
        // the last of two entries is.
        {"[OTHER]{F5=x;}\n[CUSTOMKEYS]{//F5=y;\n/*F5=z;*/F5=1;F5=2;}",
         "F5",
         "fsr",
         "[OTHER]{F5=x;}\n[CUSTOMKEYS]{//F5=y;\n/*F5=z;*/F5=1;F5= fsr;}"},
    };
    for (const TextChange& change : changes) {
        std::string text(change.before);
        OA_CHECK(defs::write_key_command(text, change.name, change.command));
        OA_CHECK(text == change.after);
        defs::KeyCommands read;
        OA_CHECK(defs::read_key_commands(text, &read) && read.section_present);
        const defs::KeyBinding* key = binding_named(read, change.name);
        OA_CHECK(key != nullptr && key->command == change.command);
    }
    for (const std::string_view refused : {"", "[OTHER]{F5=x;}", "[CUSTOMKEYS]{F5=x;"}) {
        std::string text(refused);
        OA_CHECK(!defs::write_key_command(text, "F5", "Briefing"));
        OA_CHECK(text == refused);
    }
}

} // namespace

int main() {
    test_gods();
    test_render_and_music();
    test_keys_and_startup();
    test_key_text();
    return oa::test::check_exit_status();
}
