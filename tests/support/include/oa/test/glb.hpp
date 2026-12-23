// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Small glTF binary files for the tests that read, pack or install a model.
#pragma once

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::test {

/// Appends a little-endian word.
///
/// @param[in,out] out the bytes
/// @param value the word
inline void append_u32(std::vector<uint8_t>& out, uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<uint8_t>(value >> shift));
}

/// Appends a little-endian binary32.
///
/// @param[in,out] out the bytes
/// @param value the number
inline void append_f32(std::vector<uint8_t>& out, float value) {
    append_u32(out, std::bit_cast<uint32_t>(value));
}

/// Wraps a JSON text and a buffer as one glTF binary file, each padded to
/// four bytes.
///
/// @param json the JSON chunk
/// @param bin the binary chunk; empty leaves the chunk out
/// @return the file
inline std::vector<uint8_t> glb(std::string json, std::vector<uint8_t> bin = {}) {
    while (json.size() % 4U != 0U)
        json.push_back(' ');
    while (bin.size() % 4U != 0U)
        bin.push_back(0);
    std::vector<uint8_t> out{'g', 'l', 'T', 'F'};
    append_u32(out, 2);
    append_u32(
        out,
        static_cast<uint32_t>(20U + json.size() + (bin.empty() ? std::size_t{0} : 8U + bin.size()))
    );
    append_u32(out, static_cast<uint32_t>(json.size()));
    for (const char letter : std::string_view("JSON"))
        out.push_back(static_cast<uint8_t>(letter));
    out.insert(out.end(), json.begin(), json.end());
    if (!bin.empty()) {
        append_u32(out, static_cast<uint32_t>(bin.size()));
        for (const char letter : std::string_view("BIN\0", 4))
            out.push_back(static_cast<uint8_t>(letter));
        out.insert(out.end(), bin.begin(), bin.end());
    }
    return out;
}

/// One triangle on a node named `base`, and the parts of its file that say how
/// it is coloured. Accessor 0 is the positions and accessor 1 the coordinates.
struct PaintedTriangle {
    std::string materials{R"([{"name":"body"}])"};            ///< the `materials` value
    std::string attributes{R"("POSITION":0,"TEXCOORD_0":1)"}; ///< the primitive's attributes
    std::string primitive{R"(,"material":0)"};                ///< what follows its attributes
    /// The coordinates' accessor, without its buffer view.
    std::string accessor{R"("componentType":5126,"count":3,"type":"VEC2")"};
    std::string view{R"(,"bufferView":1)"}; ///< the accessor's buffer view
    std::string stride{};                   ///< what the coordinates' view adds, such as a stride
    /// The coordinates' bytes; empty writes (0, 0), (1, 0) and (0.25, 0.5) as floats.
    std::vector<uint8_t> coordinates{};
};

/// Writes a painted triangle's file.
///
/// @param parts what the file says
/// @return the file
inline std::vector<uint8_t> painted_triangle_glb(PaintedTriangle parts = {}) {
    std::vector<uint8_t> bin;
    for (const float value : {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F})
        append_f32(bin, value);
    if (parts.coordinates.empty())
        for (const float value : {0.0F, 0.0F, 1.0F, 0.0F, 0.25F, 0.5F})
            append_f32(parts.coordinates, value);
    const std::string length = std::to_string(parts.coordinates.size());
    bin.insert(bin.end(), parts.coordinates.begin(), parts.coordinates.end());
    return glb(
        R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":)" + std::to_string(bin.size()) +
            R"(}],"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":)" +
            length + parts.stride +
            R"(}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{)" +
            parts.accessor + parts.view + R"(}],"materials":)" + parts.materials +
            R"(,"meshes":[{"primitives":[{"attributes":{)" + parts.attributes + "}" +
            parts.primitive + R"(}]}],"nodes":[{"name":"base","mesh":0}]})",
        bin
    );
}

} // namespace oa::test
