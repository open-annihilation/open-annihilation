// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/bytes.hpp"
#include "oa/formats/zip.hpp"
#include "oa/test/check.hpp"

#include <cstring>
#include <vector>

namespace oa::test {

/// One root directory and one uncompressed file, demo.hpi, containing "abc".
struct DemoCabinet {
    using Bytes = std::vector<uint8_t>;
    Bytes header = Bytes(144);
    Bytes volume = Bytes(63);

    /// Builds the cabinet directory and volume.
    DemoCabinet() {
        using oa::base::bytes::store_le32;
        for (auto* member : {header.data(), volume.data()}) {
            store_le32(member, 0x28635349U);
            store_le32(member + 4, 0x01005201U);
        }
        store_le32(header.data() + 12, 20);
        store_le32(header.data() + 16, 48);
        auto* descriptor = header.data() + 20;
        store_le32(descriptor + 12, 48);
        store_le32(descriptor + 20, 76);
        store_le32(descriptor + 24, 76);
        store_le32(descriptor + 28, 1);
        store_le32(descriptor + 36, 4);
        store_le32(descriptor + 40, 1);
        store_le32(descriptor + 44, 4);
        auto* table = descriptor + 48;
        store_le32(table, 66);
        store_le32(table + 4, 8);
        auto* file = table + 8;
        store_le32(file, 67);
        store_le32(file + 10, 3);
        store_le32(file + 14, 3);
        store_le32(file + 38, 60);
        constexpr uint8_t md5[] = {
            0x90,
            0x01,
            0x50,
            0x98,
            0x3c,
            0xd2,
            0x4f,
            0xb0,
            0xd6,
            0x96,
            0x3f,
            0x7d,
            0x28,
            0xe1,
            0x7f,
            0x72
        };
        std::memcpy(file + 42, md5, sizeof md5);
        std::memcpy(table + 67, "demo.hpi", 9);
        store_le32(volume.data() + 12, 60);
        store_le32(volume.data() + 20, 60);
        std::memcpy(volume.data() + 60, "abc", 3);
    }

    /// Wraps the two members in the installer archive.
    /// @param hdr the directory member name
    /// @param cab the volume member name
    /// @return the installer bytes
    Bytes installer(std::string_view hdr = "data1.hdr", std::string_view cab = "data1.cab") const {
        const oa::formats::zip::NewEntry entries[] = {{hdr, header}, {cab, volume}};
        Bytes bytes;
        oa::formats::zip::ZipError error;
        OA_CHECK(oa::formats::zip::write_archive(entries, bytes, error));
        bytes.resize(bytes.size() + 54);
        return bytes;
    }
};

} // namespace oa::test
