// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Turns a packet capture into a recording, for the native checks that watch one.

#include "packet_capture.hpp"

#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s CAPTURE RECORDING\n", argv[0]);
        return 2;
    }
    oa::test::capture::write_recording(argv[1], argv[2]);
    return oa::test::check_exit_status();
}
