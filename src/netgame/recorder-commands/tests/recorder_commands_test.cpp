// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The dot-commands players type as chat.

#include "oa/netgame/recorder_commands.hpp"
#include "oa/test/check.hpp"

#include <string_view>

using namespace oa::netgame;

namespace {

// Chat lines carry the recorder's commands, with the sender's name first.
void recorder_commands_parse() {
    auto line = parse_recorder_command("<Alpha> .syncon 0 5");
    OA_CHECK(line.command == RecorderCommand::speed_lock && line.first == 0 && line.second == 5);
    OA_CHECK(parse_recorder_command(".AUTOPAUSE").command == RecorderCommand::autopause);
    OA_CHECK(parse_recorder_command("<Bravo> .cmdwarp").command == RecorderCommand::commander_warp);
    line = parse_recorder_command(".crcreport");
    OA_CHECK(line.command == RecorderCommand::integrity_report && line.integrity_op == 7);
    OA_CHECK(parse_recorder_command(".record xrec").argument == std::string_view("xrec"));
    OA_CHECK(parse_recorder_command("hello").command == RecorderCommand::none);
    OA_CHECK(parse_recorder_command("<Alpha> hello .report").command == RecorderCommand::none);
    OA_CHECK(parse_recorder_command(".nosuch").command == RecorderCommand::none);
    OA_CHECK(parse_recorder_command(nullptr).command == RecorderCommand::none);
    OA_CHECK(recorder_command_host_only(RecorderCommand::speed_lock));
    OA_CHECK(!recorder_command_host_only(RecorderCommand::report));
    OA_CHECK(recorder_session_command(RecorderCommand::random_map));
    OA_CHECK(!recorder_session_command(RecorderCommand::commander_warp));

    OA_CHECK(recorder_speed_command(RecorderCommand::speed_lock));
    OA_CHECK(recorder_speed_command(RecorderCommand::speed_unlock));
    OA_CHECK(!recorder_speed_command(RecorderCommand::autopause));
}

// .give and .stopgive name players by whole words, matched without case;
// any player asks for its base with .dobase, while .base and .baseoff are
// the host's.
void recorder_take_and_base_commands_parse() {
    auto line = parse_recorder_command("<Alpha> .give bravo Charlie");
    OA_CHECK(line.command == RecorderCommand::give);
    OA_CHECK(recorder_arguments_name(line, "Bravo", 16));
    OA_CHECK(recorder_arguments_name(line, "CHARLIE\0junk", 16));
    OA_CHECK(!recorder_arguments_name(line, "Brav", 16));
    OA_CHECK(!recorder_arguments_name(line, "Alpha", 16));
    OA_CHECK(!recorder_arguments_name(line, "", 16));
    line = parse_recorder_command(".stopgive Bravo");
    OA_CHECK(
        line.command == RecorderCommand::stop_give && recorder_arguments_name(line, "bravo", 5)
    );
    // A take names its player with the whole rest of the line, quoted or not.
    line = parse_recorder_command("<Alpha> .take  \"Old  Bravo\" ");
    OA_CHECK(recorder_arguments_as_name(line) == "Old  Bravo");
    OA_CHECK(recorder_arguments_as_name(parse_recorder_command(".take old bravo")) == "old bravo");
    OA_CHECK(recorder_arguments_as_name(parse_recorder_command(".take")).empty());
    OA_CHECK(recorder_name_match("old  bravo", "Old  Bravo", 16) == RecorderNameMatch::whole);
    OA_CHECK(recorder_name_match("OLD", "Old  Bravo", 16) == RecorderNameMatch::start);
    OA_CHECK(recorder_name_match("Bravo", "Old  Bravo", 16) == RecorderNameMatch::none);
    OA_CHECK(recorder_name_match("", "Bravo", 16) == RecorderNameMatch::none);
    OA_CHECK(parse_recorder_command(".TAKECMD").command == RecorderCommand::take_commander);
    OA_CHECK(parse_recorder_command(".take").command == RecorderCommand::take);
    OA_CHECK(!recorder_command_host_only(RecorderCommand::do_base));
    OA_CHECK(recorder_command_host_only(RecorderCommand::base_file));
    OA_CHECK(recorder_command_host_only(RecorderCommand::base_off));
    OA_CHECK(parse_recorder_command(".base base.txt").argument == std::string_view("base.txt"));
}

} // namespace

int main() {
    recorder_commands_parse();
    recorder_take_and_base_commands_parse();
    return oa::test::check_exit_status();
}
