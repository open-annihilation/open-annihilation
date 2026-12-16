// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/script_save.hpp"

#include "oa/data/save_bank/bank.hpp"
#include "oa/formats/cob.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/sim/script_vm.hpp"

#include <exception>
#include <vector>

namespace oa::app::shell {

bool write_script_state(
    data::save_bank::Bank& bank,
    const sim::script_vm::Vm& machine,
    const formats::cob::CobProgram& image,
    const sim::script_state::MachineLayout& layout
) {
    const auto exported = machine.export_state(formats::cob::script_identity(image));
    if (!exported.ok())
        return false;
    std::vector<uint8_t> bytes;
    try {
        bytes = sim::script_state::encode(*exported.state, layout);
    } catch (const std::exception&) {
        return false;
    }
    if (bytes.empty())
        return false;
    bank_blob_seek(&bank, 0);
    return bank_blob_write(&bank, bytes.data(), static_cast<uint32_t>(bytes.size())) ==
           bytes.size();
}

bool read_script_state(
    data::save_bank::Bank& bank,
    sim::script_vm::Vm& machine,
    const formats::cob::CobProgram& image,
    const sim::script_state::MachineLayout& layout
) {
    const auto& header = image.header;
    const auto size =
        sim::script_state::encoded_size(header.static_variable_count, header.piece_count, layout);
    const int32_t available = bank_blob_size(&bank);
    if (!size || available < 0 || static_cast<std::size_t>(available) != *size)
        return false;
    std::vector<uint8_t> bytes(*size);
    bank_blob_seek(&bank, 0);
    if (bank_blob_read(&bank, bytes.data(), static_cast<uint32_t>(*size)) != *size)
        return false;
    const auto decoded = sim::script_state::decode(
        bytes,
        formats::cob::script_identity(image),
        header.static_variable_count,
        header.piece_count,
        layout
    );
    return decoded.ok() && !machine.import_state(*decoded.state).has_value();
}

} // namespace oa::app::shell
