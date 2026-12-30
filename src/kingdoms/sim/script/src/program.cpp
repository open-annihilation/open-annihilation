// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script/program.hpp"

#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/sim/script_checksum.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::script::program {

namespace cob = oa::formats::cob;
namespace vm = oa::sim::script_vm;

ScriptOwner cob_init_script_owner(
    const char* title,
    std::span<char> storage,
    vm::Host& host,
    int32_t time_scale,
    vm::MachineHooks hooks
) {
    const auto length = std::strlen(title);
    if (length >= storage.size()) {
        std::fputs("script owner title storage exhausted\n", stderr);
        std::abort();
    }
    std::memmove(storage.data(), title, length + 1);
    return {{storage.data(), length}, vm::Vm(host, machine::profile(time_scale, hooks))};
}

void cob_alloc_script_state(ScriptOwner& owner, const cob::CobProgram* image) {
    if (!image) {
        owner.machine.detach_program();
        return;
    }
    owner.machine.bind_program(
        vm::Program{
            image->code,
            image->entry_points,
            image->header.static_variable_count,
            image->header.piece_count
        },
        cob::script_identity(*image)
    );
}

oa::base::bytes::Decoded<cob::CobProgram> cob_load_script_blob(std::span<const uint8_t> bytes) {
    auto image = cob::parse_cob(bytes, {.rules = cob::Rules::kingdoms});
    if (image.ok())
        image.value->file_hash = oa::sim::script_checksum::file_hash(bytes);
    return image;
}

} // namespace oa::kingdoms::sim::script::program
