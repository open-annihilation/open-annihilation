// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "command.hpp"
#include "files.hpp"

#include "oa/formats/cob.hpp"
#include "oa/ui/decoded.hpp"

#include <ostream>

namespace oa::tool {

int run_cob_listing(std::span<const std::string> arguments, Output& output) {
    auto limits = oa::formats::cob::ParseLimits{};
    limits.rules = oa::formats::cob::Rules::kingdoms;
    const auto program = oa::ui::decoded::require(
        oa::formats::cob::parse_cob(read_file(arguments[0]), limits), arguments[0]
    );
    output.out << oa::formats::cob::assembly_listing(program);
    return exit_done;
}

} // namespace oa::tool
