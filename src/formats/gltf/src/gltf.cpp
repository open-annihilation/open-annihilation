// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// glTF 2.0 binary files. The container is a marker, a version and a length,
// then chunks. The first chunk is JSON and describes the model; the second,
// when the model has bytes, is the only buffer. Every length is checked
// against the bytes still in the span before a field is read.

#include "oa/formats/gltf.hpp"

#include "oa/formats/json.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::formats::gltf {
namespace {

using oa::base::bytes::ByteReader;
using oa::base::bytes::DecodeCode;
using oa::base::bytes::DecodeError;
using oa::base::bytes::load_le32;
using oa::formats::json::Json;
using oa::formats::json::JsonType;

/// A chunk type written as four characters, least significant byte first.
constexpr uint32_t fourcc(char a, char b, char c, char d) noexcept {
    return static_cast<uint32_t>(static_cast<uint8_t>(a)) |
           (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 8U) |
           (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 16U) |
           (static_cast<uint32_t>(static_cast<uint8_t>(d)) << 24U);
}

constexpr uint32_t file_magic = fourcc('g', 'l', 'T', 'F');
constexpr uint32_t json_chunk_type = fourcc('J', 'S', 'O', 'N');
constexpr uint32_t bin_chunk_type = fourcc('B', 'I', 'N', '\0');
constexpr uint32_t binary_version = 2;
constexpr int64_t triangle_mode = 4;
constexpr std::size_t header_bytes = 12;
constexpr std::size_t chunk_header_bytes = 8;

/// One buffer view, measured from the start of the binary buffer.
struct View {
    uint64_t offset{};
    uint64_t length{};
    uint64_t stride{}; ///< 0 when the file leaves the elements tightly packed
    uint32_t uses{};
};

/// One accessor. `view` is -1 when the accessor names no buffer view.
struct Accessor {
    int32_t view{-1};
    uint64_t offset{};
    uint32_t component{};
    ElementKind kind{ElementKind::scalar};
    uint64_t count{};
    bool normalized{}; ///< whole numbers that stand for 0 to 1
};

/// How many bytes one component of `component` occupies, or 0 when it is unknown.
int component_size(uint32_t component) noexcept {
    switch (component) {
    case component_byte:
    case component_unsigned_byte:
        return 1;
    case component_short:
    case component_unsigned_short:
        return 2;
    case component_unsigned_int:
    case component_float:
        return 4;
    default:
        return 0;
    }
}

/// How many components one element of `kind` holds.
int component_count(ElementKind kind) noexcept {
    switch (kind) {
    case ElementKind::scalar:
        return 1;
    case ElementKind::vec2:
        return 2;
    case ElementKind::vec3:
        return 3;
    case ElementKind::vec4:
    case ElementKind::mat2:
        return 4;
    case ElementKind::mat3:
        return 9;
    case ElementKind::mat4:
        return 16;
    }
    return 0;
}

/// The element kind named by a file, or nothing when the text is not one.
std::optional<ElementKind> element_kind(std::string_view text) noexcept {
    if (text == "SCALAR")
        return ElementKind::scalar;
    if (text == "VEC2")
        return ElementKind::vec2;
    if (text == "VEC3")
        return ElementKind::vec3;
    if (text == "VEC4")
        return ElementKind::vec4;
    if (text == "MAT2")
        return ElementKind::mat2;
    if (text == "MAT3")
        return ElementKind::mat3;
    if (text == "MAT4")
        return ElementKind::mat4;
    return std::nullopt;
}

/// Rounds a non-negative magnitude to signed 16.16, or nothing when it does not fit.
std::optional<int32_t> fixed_from_magnitude(uint64_t magnitude, bool negative) noexcept {
    if (magnitude > static_cast<uint64_t>(INT32_MAX))
        return std::nullopt;
    const auto positive = static_cast<int32_t>(magnitude);
    if (!negative || positive == 0)
        return positive;
    return static_cast<int32_t>(-positive);
}

/// Converts the bits of a binary32 value to signed 16.16.
///
/// A non-finite value is refused. A subnormal value, and a magnitude below
/// half a step of 16.16, becomes zero. Ties round to even.
///
/// @param bits the binary32 encoding
/// @return the fixed value, or nothing when the value is not finite or does not fit
std::optional<int32_t> fixed_from_float_bits(uint32_t bits) noexcept {
    const bool negative = (bits >> 31U) != 0U;
    const int exponent = static_cast<int>((bits >> 23U) & 0xffU);
    const uint32_t fraction = bits & 0x7fffffU;
    if (exponent == 255)
        return std::nullopt;
    if (exponent == 0)
        return 0;
    const uint32_t significand = (1U << 23U) | fraction;
    const int shift = exponent - 134;
    uint64_t magnitude = significand;
    if (shift >= 0) {
        if (shift >= 40)
            return std::nullopt;
        magnitude <<= static_cast<unsigned>(shift);
    } else {
        const int down = -shift;
        if (down >= 63)
            return 0;
        const uint64_t mask = (uint64_t{1} << static_cast<unsigned>(down)) - 1U;
        const uint64_t remainder = magnitude & mask;
        magnitude >>= static_cast<unsigned>(down);
        const uint64_t half = uint64_t{1} << static_cast<unsigned>(down - 1);
        if (remainder > half || (remainder == half && (magnitude & 1U) != 0U))
            ++magnitude;
    }
    return fixed_from_magnitude(magnitude, negative);
}

/// Significant digits kept before the rest only records that it was not zero.
///
/// A value that fits in signed 16.16 has a decimal far shorter than this, so
/// the dropped tail cannot move it onto another step. It can only show that
/// an apparent tie was not exact.
constexpr int kept_digits = 40;

/// Room for those digits multiplied by 65536, which adds at most five digits.
constexpr int magnitude_room = kept_digits + 8;

/// Converts a JSON number, as written, to signed 16.16.
///
/// Any number of digits is accepted. The value is rounded to the nearest
/// step of 16.16, and a tie rounds to even. Digits past the ones that are
/// kept round the value; they do not refuse it. A magnitude that does not
/// fit in signed 16.16 is refused. No floating-point arithmetic is used.
///
/// @param text the number as the JSON text wrote it
/// @return the fixed value, or nothing when the text is not a number or does not fit
std::optional<int32_t> fixed_from_decimal(std::string_view text) noexcept {
    if (text.empty())
        return std::nullopt;
    std::size_t at = 0;
    bool negative = false;
    if (text[at] == '+' || text[at] == '-') {
        negative = text[at] == '-';
        ++at;
        if (at == text.size())
            return std::nullopt;
    }
    uint8_t digits[kept_digits]{};
    int count = 0;
    int exp10 = 0;
    bool sticky = false;
    bool saw_digit = false;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        saw_digit = true;
        const int digit = text[at] - '0';
        // A leading zero does not change the significand.
        if (count > 0 || digit != 0) {
            if (count < kept_digits)
                digits[count++] = static_cast<uint8_t>(digit);
            else {
                ++exp10;
                if (digit != 0)
                    sticky = true;
            }
        }
        ++at;
    }
    if (at < text.size() && text[at] == '.') {
        ++at;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
            saw_digit = true;
            const int digit = text[at] - '0';
            if (count == 0 && digit == 0) {
                --exp10;
            } else if (count < kept_digits) {
                digits[count++] = static_cast<uint8_t>(digit);
                --exp10;
            } else if (digit != 0) {
                sticky = true;
            }
            ++at;
        }
    }
    if (!saw_digit)
        return std::nullopt;
    if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
        ++at;
        if (at == text.size())
            return std::nullopt;
        bool exp_negative = false;
        if (text[at] == '+' || text[at] == '-') {
            exp_negative = text[at] == '-';
            ++at;
        }
        if (at == text.size() || text[at] < '0' || text[at] > '9')
            return std::nullopt;
        int exponent = 0;
        bool exponent_huge = false;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
            if (exponent > 100000)
                exponent_huge = true;
            else
                exponent = exponent * 10 + (text[at] - '0');
            ++at;
        }
        if (exponent_huge) {
            if (count == 0 || exp_negative)
                return 0;
            return std::nullopt;
        }
        exp10 += exp_negative ? -exponent : exponent;
    }
    if (at != text.size())
        return std::nullopt;
    if (count == 0)
        return 0;
    // value = S * 10^exp10, then round(value * 65536). Six digits left of the
    // fraction means at least 100000, and that times 65536 does not fit.
    if (exp10 >= 0 && count + exp10 >= 6)
        return std::nullopt;

    uint8_t mag[magnitude_room]{};
    int mlen = count;
    for (int i = 0; i < count; ++i)
        mag[i] = digits[count - 1 - i];
    uint32_t carry = 0;
    for (int i = 0; i < mlen; ++i) {
        const uint32_t product = static_cast<uint32_t>(mag[i]) * 65536U + carry;
        mag[i] = static_cast<uint8_t>(product % 10U);
        carry = product / 10U;
    }
    while (carry != 0U) {
        if (mlen >= magnitude_room)
            return std::nullopt;
        mag[mlen++] = static_cast<uint8_t>(carry % 10U);
        carry /= 10U;
    }
    int places = 0;
    if (exp10 > 0) {
        if (mlen + exp10 > magnitude_room)
            return std::nullopt;
        for (int i = mlen - 1; i >= 0; --i)
            mag[i + exp10] = mag[i];
        for (int i = 0; i < exp10; ++i)
            mag[i] = 0;
        mlen += exp10;
    } else if (exp10 < 0) {
        places = -exp10;
    }
    if (places > mlen)
        return 0;
    const int whole_digits = mlen - places;
    if (whole_digits > 10)
        return std::nullopt;
    uint64_t magnitude = 0;
    for (int i = mlen - 1; i >= places; --i)
        magnitude = magnitude * 10U + mag[i];
    int first = 0;
    bool rest = sticky;
    if (places > 0) {
        first = mag[places - 1];
        for (int i = places - 2; i >= 0; --i) {
            if (mag[i] != 0) {
                rest = true;
                break;
            }
        }
    }
    if (first > 5 || (first == 5 && (rest || (magnitude & 1U) != 0U)))
        ++magnitude;
    return fixed_from_magnitude(magnitude, negative);
}

/// Skips one JSON string, from its opening quote. A backslash keeps the next
/// byte from ending the string.
///
/// @param text the JSON text
/// @param[in,out] index the opening quote; afterwards the byte past the string
/// @return false when the string does not end
bool skip_json_string(std::string_view text, std::size_t& index) noexcept {
    if (index >= text.size() || text[index] != '"')
        return false;
    ++index;
    while (index < text.size()) {
        const char c = text[index];
        if (c == '"') {
            ++index;
            return true;
        }
        if (c == '\\') {
            if (index + 1 >= text.size())
                return false;
            index += 2;
            continue;
        }
        ++index;
    }
    return false;
}

/// Skips one JSON number, from its first byte.
///
/// @param text the JSON text
/// @param[in,out] index the first byte; afterwards the byte past the number
/// @return false when the bytes are not a number
bool skip_json_number(std::string_view text, std::size_t& index) noexcept {
    if (index < text.size() && text[index] == '-')
        ++index;
    if (index >= text.size() || text[index] < '0' || text[index] > '9')
        return false;
    if (text[index] == '0')
        ++index;
    else
        while (index < text.size() && text[index] >= '0' && text[index] <= '9')
            ++index;
    if (index < text.size() && text[index] == '.') {
        ++index;
        if (index >= text.size() || text[index] < '0' || text[index] > '9')
            return false;
        while (index < text.size() && text[index] >= '0' && text[index] <= '9')
            ++index;
    }
    if (index < text.size() && (text[index] == 'e' || text[index] == 'E')) {
        ++index;
        if (index < text.size() && (text[index] == '+' || text[index] == '-'))
            ++index;
        if (index >= text.size() || text[index] < '0' || text[index] > '9')
            return false;
        while (index < text.size() && text[index] >= '0' && text[index] <= '9')
            ++index;
    }
    return true;
}

/// Tells whether `word` is the text at `index`.
///
/// @param text the JSON text
/// @param index where the word would start
/// @param word the word
/// @return true when those bytes are the word
bool json_word_at(std::string_view text, std::size_t index, std::string_view word) noexcept {
    return index <= text.size() && text.size() - index >= word.size() &&
           text.substr(index, word.size()) == word;
}

/// Tells whether a JSON text holds at most `limit` values.
///
/// Objects, arrays, numbers, strings and the words true, false and null each
/// count as one. An object's names do not. The walk allocates nothing. A text
/// that is not JSON, or that nests past the depth the JSON reader accepts,
/// stays within the limit when the values already seen do: the reader then
/// reports that fault and does not build the rest.
///
/// @param text the JSON chunk, padding spaces included
/// @param limit the most values accepted
/// @return false when another value would pass the limit
bool json_within_value_limit(std::string_view text, std::size_t limit) noexcept {
    enum class Phase : uint8_t { value, key, after };
    std::size_t index = 0;
    std::size_t count = 0;
    bool in_object[oa::formats::json::max_json_depth]{};
    int depth = 0;
    Phase phase = Phase::value;
    auto space = [&]() {
        while (index < text.size()) {
            const char c = text[index];
            if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
                break;
            ++index;
        }
    };
    while (true) {
        space();
        if (phase == Phase::after) {
            if (depth == 0 || index >= text.size())
                return true;
            const char c = text[index];
            const bool object = in_object[depth - 1];
            if (c == ',') {
                ++index;
                phase = object ? Phase::key : Phase::value;
                continue;
            }
            if ((object && c == '}') || (!object && c == ']')) {
                ++index;
                --depth;
                continue;
            }
            return true;
        }
        if (index >= text.size())
            return true;
        if (phase == Phase::key) {
            const char c = text[index];
            if (c == '}') {
                ++index;
                --depth;
                phase = Phase::after;
                continue;
            }
            if (c != '"' || !skip_json_string(text, index))
                return true;
            space();
            if (index >= text.size() || text[index] != ':')
                return true;
            ++index;
            phase = Phase::value;
            continue;
        }
        const char c = text[index];
        if (c == '{' || c == '[') {
            if (depth == static_cast<int>(oa::formats::json::max_json_depth))
                return true;
            if (++count > limit)
                return false;
            in_object[depth++] = c == '{';
            ++index;
            phase = c == '{' ? Phase::key : Phase::value;
            continue;
        }
        if (c == ']' && depth > 0 && !in_object[depth - 1]) {
            ++index;
            --depth;
            phase = Phase::after;
            continue;
        }
        const bool number = c == '-' || (c >= '0' && c <= '9');
        const bool word = (c == 't' && json_word_at(text, index, "true")) ||
                          (c == 'f' && json_word_at(text, index, "false")) ||
                          (c == 'n' && json_word_at(text, index, "null"));
        if (c == '"') {
            if (!skip_json_string(text, index))
                return true;
        } else if (number) {
            if (!skip_json_number(text, index))
                return true;
        } else if (word) {
            if (c == 't')
                index += 4;
            else if (c == 'f')
                index += 5;
            else
                index += 4;
        } else {
            return true;
        }
        if (++count > limit)
            return false;
        phase = Phase::after;
    }
}

/// Reads one file. The first failure is kept and every later step stops.
class Loader {
  public:

    /// Reads `bytes` as one file, its surfaces too when `detail` asks for them.
    Loader(std::span<const uint8_t> bytes, Detail detail) : bytes_(bytes), detail_(detail) {}

    /// Decodes the file into `document_`.
    ///
    /// @return true when the file was accepted
    bool read() {
        if (!read_container())
            return false;
        const std::string_view json_text(reinterpret_cast<const char*>(json_.data()), json_.size());
        if (!json_within_value_limit(json_text, max_json_values))
            return fail(DecodeCode::limit_exceeded, json_at_, "the JSON chunk has too many values");
        oa::formats::json::JsonError json_error;
        const std::optional<Json> root = oa::formats::json::parse_json(json_text, json_error);
        if (!root || root->type() != JsonType::object)
            return fail(DecodeCode::malformed, json_at_, "the JSON chunk is not one object");
        root_ = &*root;
        if (!read_asset() || !read_extensions() || !read_buffer() || !read_views() ||
            !read_accessors() || !read_materials() || !read_meshes() || !read_nodes() ||
            !read_scene())
            return false;
        return !failed_;
    }

    /// The first failure.
    ///
    /// @return the error; its code is not none
    [[nodiscard]] DecodeError error() const noexcept { return error_; }

    /// The decoded model. Empty until read() succeeds.
    [[nodiscard]] Document& document() noexcept { return document_; }

  private:

    /// Records the first failure.
    ///
    /// @param code what was wrong
    /// @param offset byte offset in the file
    /// @param message static text saying what was wrong
    /// @return false
    bool fail(DecodeCode code, uint64_t offset, const char* message) noexcept {
        if (!failed_) {
            error_ = DecodeError{code, offset, message, 0};
            failed_ = true;
        }
        return false;
    }

    /// Reads the marker, the version, the length and the chunks.
    bool read_container() {
        if (bytes_.size() < header_bytes)
            return fail(DecodeCode::truncated, bytes_.size(), "the file ends before its header");
        ByteReader reader(bytes_);
        const uint32_t magic = reader.u32();
        const uint32_t version = reader.u32();
        const uint32_t length = reader.u32();
        if (!reader.ok())
            return fail(DecodeCode::truncated, 0, "the file ends before its header");
        if (magic != file_magic)
            return fail(
                DecodeCode::bad_signature, 0, "the file does not start with the glTF marker"
            );
        if (version != binary_version)
            return fail(DecodeCode::unsupported_version, 4, "the binary version is not 2");
        if (length < header_bytes || static_cast<uint64_t>(length) != bytes_.size()) {
            const DecodeCode code = static_cast<uint64_t>(length) > bytes_.size()
                                        ? DecodeCode::truncated
                                        : DecodeCode::malformed;
            return fail(code, 8, "the length does not match the file");
        }
        bool saw_json = false;
        bool saw_bin = false;
        while (reader.remaining() != 0) {
            if (reader.remaining() < chunk_header_bytes)
                return fail(
                    DecodeCode::truncated, reader.position(), "the file ends inside a chunk header"
                );
            const uint64_t chunk_at = reader.position();
            const uint32_t chunk_length = reader.u32();
            const uint32_t chunk_type = reader.u32();
            if ((chunk_length % 4U) != 0U)
                return fail(
                    DecodeCode::malformed, chunk_at, "a chunk length is not a multiple of four"
                );
            const std::span<const uint8_t> chunk = reader.bytes(chunk_length);
            if (!reader.ok())
                return fail(
                    DecodeCode::truncated, chunk_at, "a chunk runs past the end of the file"
                );
            if (!saw_json) {
                if (chunk_type != json_chunk_type)
                    return fail(DecodeCode::malformed, chunk_at, "the first chunk is not JSON");
                if (chunk.size() > max_json_bytes)
                    return fail(
                        DecodeCode::limit_exceeded, chunk_at, "the JSON chunk is over the limit"
                    );
                json_ = chunk;
                json_at_ = chunk_at + chunk_header_bytes;
                saw_json = true;
                continue;
            }
            if (chunk_type == bin_chunk_type) {
                if (saw_bin)
                    return fail(DecodeCode::malformed, chunk_at, "the file has two binary chunks");
                bin_chunk_ = chunk;
                bin_at_ = chunk_at + chunk_header_bytes;
                saw_bin = true;
                continue;
            }
            if (chunk_type == json_chunk_type)
                return fail(DecodeCode::malformed, chunk_at, "the file has two JSON chunks");
        }
        if (!saw_json)
            return fail(DecodeCode::malformed, header_bytes, "the file has no JSON chunk");
        return true;
    }

    /// Reads a non-negative whole number.
    ///
    /// @param value the JSON value
    /// @param[out] out the number
    /// @return false when it is not a non-negative whole number
    bool non_negative(const Json& value, uint64_t& out) {
        const std::optional<int64_t> number = value.integer();
        if (!number || *number < 0)
            return fail(DecodeCode::malformed, json_at_, "a field is not a whole number");
        out = static_cast<uint64_t>(*number);
        return true;
    }

    /// Reads a coordinate into 16.16.
    ///
    /// @param value the JSON number
    /// @param[out] out the fixed value
    /// @return false when the value is not a number or does not fit
    bool fixed_number(const Json& value, int32_t& out) {
        const std::string* text = value.number_text();
        if (text == nullptr)
            return fail(DecodeCode::malformed, json_at_, "a coordinate is not a number");
        const std::optional<int32_t> fixed = fixed_from_decimal(*text);
        if (!fixed)
            return fail(DecodeCode::out_of_range, json_at_, "a coordinate does not fit");
        out = *fixed;
        return true;
    }

    /// Reads `count` coordinates into `out`.
    ///
    /// @param value a JSON array
    /// @param out the destination, with room for `count` values
    /// @param count how many coordinates the array must hold
    /// @return false when the array is the wrong length or a coordinate does not fit
    bool fixed_array(const Json& value, int32_t* out, std::size_t count) {
        if (value.type() != JsonType::array || value.elements().size() != count)
            return fail(DecodeCode::malformed, json_at_, "a coordinate array has the wrong length");
        for (std::size_t index = 0; index < count; ++index) {
            if (!fixed_number(value.elements()[index], out[index]))
                return false;
        }
        return true;
    }

    /// Checks the asset version.
    bool read_asset() {
        const Json* asset = root_->find("asset");
        if (asset == nullptr || asset->type() != JsonType::object)
            return fail(DecodeCode::malformed, json_at_, "the file has no asset object");
        const Json* version = asset->find("version");
        const std::string* text = version == nullptr ? nullptr : version->string();
        if (text == nullptr || *text != "2.0")
            return fail(DecodeCode::unsupported_version, json_at_, "the asset version is not 2.0");
        if (const Json* minimum = asset->find("minVersion")) {
            const std::string* minimum_text = minimum->string();
            if (minimum_text == nullptr || *minimum_text != "2.0")
                return fail(
                    DecodeCode::unsupported_version, json_at_, "the asset asks for a later version"
                );
        }
        return true;
    }

    /// Refuses a file that requires an extension.
    bool read_extensions() {
        const Json* required = root_->find("extensionsRequired");
        if (required == nullptr)
            return true;
        if (required->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "extensionsRequired is not an array");
        if (!required->elements().empty())
            return fail(
                DecodeCode::unsupported_version, json_at_, "the file requires an extension"
            );
        return true;
    }

    /// Keeps the first buffer, which must be the binary chunk.
    bool read_buffer() {
        const Json* buffers = root_->find("buffers");
        if (buffers == nullptr)
            return true;
        if (buffers->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "buffers is not an array");
        if (buffers->elements().size() > 1)
            return fail(DecodeCode::malformed, json_at_, "only the binary chunk can hold a buffer");
        if (buffers->elements().empty())
            return true;
        const Json& buffer = buffers->elements()[0];
        if (buffer.type() != JsonType::object)
            return fail(DecodeCode::malformed, json_at_, "a buffer is not an object");
        if (buffer.find("uri") != nullptr)
            return fail(
                DecodeCode::malformed, json_at_, "a buffer named by a URI is not in the file"
            );
        const Json* length = buffer.find("byteLength");
        if (length == nullptr)
            return fail(DecodeCode::malformed, json_at_, "a buffer has no length");
        uint64_t byte_length = 0;
        if (!non_negative(*length, byte_length))
            return false;
        if (byte_length > bin_chunk_.size())
            return fail(DecodeCode::truncated, bin_at_, "a buffer is longer than the binary chunk");
        bin_ = bin_chunk_.first(static_cast<std::size_t>(byte_length));
        return true;
    }

    /// Reads every buffer view and checks it against the buffer.
    bool read_views() {
        const Json* views = root_->find("bufferViews");
        if (views == nullptr)
            return true;
        if (views->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "bufferViews is not an array");
        if (views->elements().size() > max_buffer_views)
            return fail(DecodeCode::limit_exceeded, json_at_, "a file has too many buffer views");
        views_.reserve(views->elements().size());
        for (const Json& view_json : views->elements()) {
            if (view_json.type() != JsonType::object)
                return fail(DecodeCode::malformed, json_at_, "a buffer view is not an object");
            const Json* buffer = view_json.find("buffer");
            const Json* length = view_json.find("byteLength");
            if (buffer == nullptr || length == nullptr)
                return fail(DecodeCode::malformed, json_at_, "a buffer view is missing a field");
            uint64_t buffer_index = 0;
            uint64_t byte_length = 0;
            uint64_t byte_offset = 0;
            if (!non_negative(*buffer, buffer_index) || !non_negative(*length, byte_length))
                return false;
            if (buffer_index != 0)
                return fail(
                    DecodeCode::out_of_range, json_at_, "a buffer view names a missing buffer"
                );
            if (const Json* offset = view_json.find("byteOffset")) {
                if (!non_negative(*offset, byte_offset))
                    return false;
            }
            uint64_t stride = 0;
            if (const Json* stride_json = view_json.find("byteStride")) {
                if (!non_negative(*stride_json, stride))
                    return false;
                if (stride == 0)
                    return fail(DecodeCode::malformed, json_at_, "a byte stride is zero");
            }
            if (byte_offset > bin_.size() || byte_length > bin_.size() - byte_offset)
                return fail(
                    DecodeCode::out_of_range, bin_at_, "a buffer view runs past the buffer"
                );
            views_.push_back(View{byte_offset, byte_length, stride, 0});
        }
        return true;
    }

    /// Checks one accessor against its buffer view.
    ///
    /// @param accessor the accessor
    /// @return false when the accessor does not fit, or is not aligned
    bool accessor_fits(const Accessor& accessor) {
        if (accessor.view < 0)
            return true;
        const View& view = views_[static_cast<std::size_t>(accessor.view)];
        const int component = component_size(accessor.component);
        const int count = component_count(accessor.kind);
        if (component == 0 || count == 0)
            return fail(DecodeCode::malformed, json_at_, "an accessor type is not known");
        const uint64_t element = static_cast<uint64_t>(component) * static_cast<uint64_t>(count);
        if ((accessor.offset % static_cast<uint64_t>(component)) != 0U)
            return fail(DecodeCode::malformed, json_at_, "an accessor is not aligned");
        if (((view.offset + accessor.offset) % static_cast<uint64_t>(component)) != 0U)
            return fail(DecodeCode::malformed, json_at_, "an accessor is not aligned");
        const uint64_t stride = view.stride == 0 ? element : view.stride;
        if (view.stride != 0 &&
            (view.stride < element || (view.stride % static_cast<uint64_t>(component)) != 0U))
            return fail(
                DecodeCode::malformed, json_at_, "an accessor stride does not fit its element"
            );
        if (accessor.offset > view.length)
            return fail(
                DecodeCode::out_of_range, bin_at_, "an accessor starts past its buffer view"
            );
        if (accessor.count == 0)
            return true;
        const uint64_t room = view.length - accessor.offset;
        if (element > room)
            return fail(DecodeCode::out_of_range, bin_at_, "an accessor runs past its buffer view");
        if (accessor.count > 1) {
            const uint64_t rest = room - element;
            if (stride == 0 || rest / stride < accessor.count - 1)
                return fail(
                    DecodeCode::out_of_range, bin_at_, "an accessor runs past its buffer view"
                );
        }
        return true;
    }

    /// Reads every accessor and checks its range. No vertex is copied here.
    bool read_accessors() {
        const Json* accessors = root_->find("accessors");
        if (accessors == nullptr)
            return true;
        if (accessors->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "accessors is not an array");
        if (accessors->elements().size() > max_accessors)
            return fail(DecodeCode::limit_exceeded, json_at_, "a file has too many accessors");
        accessors_.reserve(accessors->elements().size());
        for (const Json& accessor_json : accessors->elements()) {
            if (accessor_json.type() != JsonType::object)
                return fail(DecodeCode::malformed, json_at_, "an accessor is not an object");
            if (accessor_json.find("sparse") != nullptr)
                return fail(DecodeCode::malformed, json_at_, "a sparse accessor is not read");
            const Json* component = accessor_json.find("componentType");
            const Json* type = accessor_json.find("type");
            const Json* count = accessor_json.find("count");
            if (component == nullptr || type == nullptr || count == nullptr)
                return fail(DecodeCode::malformed, json_at_, "an accessor is missing a field");
            uint64_t component_type = 0;
            uint64_t element_count = 0;
            if (!non_negative(*component, component_type) || !non_negative(*count, element_count))
                return false;
            if (component_type > UINT32_MAX ||
                component_size(static_cast<uint32_t>(component_type)) == 0)
                return fail(
                    DecodeCode::malformed, json_at_, "an accessor component type is not accepted"
                );
            const std::string* type_text = type->string();
            const std::optional<ElementKind> kind =
                type_text == nullptr ? std::nullopt : element_kind(*type_text);
            if (!kind)
                return fail(DecodeCode::malformed, json_at_, "an accessor type is not known");
            if (element_count > max_accessor_count)
                return fail(
                    DecodeCode::limit_exceeded, json_at_, "an accessor count is over the limit"
                );
            Accessor accessor;
            accessor.component = static_cast<uint32_t>(component_type);
            accessor.kind = *kind;
            accessor.count = element_count;
            const Json* normalized = accessor_json.find("normalized");
            accessor.normalized = normalized != nullptr && normalized->boolean() == true;
            if (const Json* view = accessor_json.find("bufferView")) {
                uint64_t view_index = 0;
                if (!non_negative(*view, view_index))
                    return false;
                if (view_index >= views_.size())
                    return fail(
                        DecodeCode::out_of_range,
                        json_at_,
                        "an accessor names a missing buffer view"
                    );
                accessor.view = static_cast<int32_t>(view_index);
                ++views_[static_cast<std::size_t>(view_index)].uses;
            }
            if (const Json* offset = accessor_json.find("byteOffset")) {
                if (!non_negative(*offset, accessor.offset))
                    return false;
            }
            if (!accessor_fits(accessor))
                return false;
            accessors_.push_back(accessor);
        }
        for (const View& view : views_) {
            if (view.uses > 1 && view.stride == 0)
                return fail(
                    DecodeCode::malformed, json_at_, "a shared buffer view has no byte stride"
                );
        }
        return true;
    }

    /// Reads one little-endian binary32 at `offset` in the buffer.
    ///
    /// @param offset byte offset in the buffer
    /// @param[out] out the bits
    /// @return false when the four bytes do not fit
    bool read_float_bits(uint64_t offset, uint32_t& out) {
        if (offset > bin_.size() || bin_.size() - offset < 4)
            return fail(DecodeCode::truncated, bin_at_ + offset, "a value runs past the buffer");
        out = load_le32(bin_.data() + offset);
        return true;
    }

    /// Copies a position accessor into `primitive`.
    ///
    /// @param accessor a float vector of three
    /// @param[out] primitive the triangle list being built
    /// @return false when a position is not finite or does not fit
    bool copy_positions(const Accessor& accessor, Primitive& primitive) {
        const View& view = views_[static_cast<std::size_t>(accessor.view)];
        const uint64_t element = 12;
        const uint64_t stride = view.stride == 0 ? element : view.stride;
        primitive.positions.reserve(static_cast<std::size_t>(accessor.count * 3));
        for (uint64_t index = 0; index < accessor.count; ++index) {
            const uint64_t at = view.offset + accessor.offset + index * stride;
            for (int component = 0; component < 3; ++component) {
                uint32_t bits = 0;
                if (!read_float_bits(at + static_cast<uint64_t>(component) * 4U, bits))
                    return false;
                const std::optional<int32_t> fixed = fixed_from_float_bits(bits);
                if (!fixed)
                    return fail(
                        DecodeCode::out_of_range,
                        bin_at_ + at,
                        "a position is not a finite number that fits"
                    );
                primitive.positions.push_back(*fixed);
            }
        }
        return true;
    }

    /// Copies an index accessor. Each index must name a vertex.
    ///
    /// @param accessor a scalar index accessor
    /// @param vertices how many positions the primitive holds
    /// @param[out] primitive the triangle list being built
    /// @return false when an index does not fit or names no vertex
    bool copy_indices(const Accessor& accessor, uint64_t vertices, Primitive& primitive) {
        if (accessor.component != component_unsigned_byte &&
            accessor.component != component_unsigned_short &&
            accessor.component != component_unsigned_int)
            return fail(DecodeCode::malformed, json_at_, "an index component type is not accepted");
        if (accessor.kind != ElementKind::scalar)
            return fail(DecodeCode::malformed, json_at_, "an index accessor is not a scalar");
        if (accessor.view < 0)
            return fail(DecodeCode::malformed, json_at_, "an index accessor has no buffer view");
        const int width = component_size(accessor.component);
        const View& view = views_[static_cast<std::size_t>(accessor.view)];
        const uint64_t stride = view.stride == 0 ? static_cast<uint64_t>(width) : view.stride;
        primitive.indices.reserve(static_cast<std::size_t>(accessor.count));
        for (uint64_t index = 0; index < accessor.count; ++index) {
            const uint64_t at = view.offset + accessor.offset + index * stride;
            if (at > bin_.size() || bin_.size() - at < static_cast<uint64_t>(width))
                return fail(DecodeCode::truncated, bin_at_ + at, "an index runs past the buffer");
            uint32_t value = 0;
            if (width == 1)
                value = bin_[static_cast<std::size_t>(at)];
            else if (width == 2)
                value = static_cast<uint32_t>(bin_[static_cast<std::size_t>(at)]) |
                        (static_cast<uint32_t>(bin_[static_cast<std::size_t>(at) + 1]) << 8U);
            else
                value = load_le32(bin_.data() + at);
            if (static_cast<uint64_t>(value) >= vertices)
                return fail(DecodeCode::out_of_range, bin_at_ + at, "an index names no vertex");
            primitive.indices.push_back(value);
        }
        return true;
    }

    /// Looks up an accessor index stored in JSON.
    ///
    /// @param value the JSON number
    /// @param[out] accessor the accessor
    /// @return false when the index is not a whole number or names nothing
    bool accessor_at(const Json& value, const Accessor*& accessor) {
        uint64_t index = 0;
        if (!non_negative(value, index))
            return false;
        if (index >= accessors_.size())
            return fail(DecodeCode::out_of_range, json_at_, "a primitive names a missing accessor");
        accessor = &accessors_[static_cast<std::size_t>(index)];
        return true;
    }

    /// Copies a picture coordinate accessor into `primitive`.
    ///
    /// A float is read as a position is. A normalised number is its share of
    /// the largest its type holds, rounded to the nearest step of 16.16.
    ///
    /// @param accessor the coordinates
    /// @param vertices how many positions the primitive holds
    /// @param[in,out] primitive the triangle list being built
    /// @return false when the accessor is not one pair for each position, or a value is refused
    bool copy_coordinates(const Accessor& accessor, uint64_t vertices, Primitive& primitive) {
        const bool whole = (accessor.component == component_unsigned_byte ||
                            accessor.component == component_unsigned_short) &&
                           accessor.normalized;
        if (accessor.kind != ElementKind::vec2 || (accessor.component != component_float && !whole))
            return fail(
                DecodeCode::malformed,
                json_at_,
                "a picture coordinate is not a pair of floats or of normalised whole numbers"
            );
        if (accessor.view < 0)
            return fail(DecodeCode::malformed, json_at_, "a picture coordinate has no buffer view");
        if (accessor.count != vertices)
            return fail(
                DecodeCode::malformed,
                json_at_,
                "the picture coordinates do not match the positions"
            );
        const View& view = views_[static_cast<std::size_t>(accessor.view)];
        const auto width = static_cast<uint64_t>(component_size(accessor.component));
        const uint64_t stride = view.stride == 0 ? width * 2U : view.stride;
        primitive.coordinates.reserve(static_cast<std::size_t>(accessor.count * 2));
        for (uint64_t index = 0; index < accessor.count; ++index) {
            for (uint64_t component = 0; component < 2; ++component) {
                const uint64_t at =
                    view.offset + accessor.offset + index * stride + component * width;
                if (!whole) {
                    uint32_t bits = 0;
                    if (!read_float_bits(at, bits))
                        return false;
                    const std::optional<int32_t> fixed = fixed_from_float_bits(bits);
                    if (!fixed)
                        return fail(
                            DecodeCode::out_of_range,
                            bin_at_ + at,
                            "a picture coordinate is not a finite number that fits"
                        );
                    primitive.coordinates.push_back(*fixed);
                    continue;
                }
                if (at > bin_.size() || bin_.size() - at < width)
                    return fail(
                        DecodeCode::truncated, bin_at_ + at, "a value runs past the buffer"
                    );
                uint32_t value = bin_[static_cast<std::size_t>(at)];
                uint32_t largest = UINT8_MAX;
                if (width == 2) {
                    value |= static_cast<uint32_t>(bin_[static_cast<std::size_t>(at) + 1]) << 8U;
                    largest = UINT16_MAX;
                }
                // The largest is odd and the product even, so no value ties.
                const uint64_t share = static_cast<uint64_t>(value) * static_cast<uint64_t>(unit);
                primitive.coordinates.push_back(
                    static_cast<int32_t>((share + largest / 2U) / largest)
                );
            }
        }
        return true;
    }

    /// Reads the materials' names and cut-outs, when surfaces are read.
    ///
    /// @return false when a material is refused
    bool read_materials() {
        if (detail_ != Detail::surfaces)
            return true;
        const Json* materials = root_->find("materials");
        if (materials == nullptr)
            return true;
        if (materials->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "materials is not an array");
        if (materials->elements().size() > max_materials)
            return fail(DecodeCode::limit_exceeded, json_at_, "a file has too many materials");
        document_.materials.reserve(materials->elements().size());
        for (const Json& material_json : materials->elements()) {
            if (material_json.type() != JsonType::object)
                return fail(DecodeCode::malformed, json_at_, "a material is not an object");
            Material material;
            if (const Json* name = material_json.find("name")) {
                const std::string* text = name->string();
                if (text == nullptr)
                    return fail(DecodeCode::malformed, json_at_, "a material name is not text");
                if (text->size() > max_name_bytes)
                    return fail(
                        DecodeCode::limit_exceeded, json_at_, "a material name is too long"
                    );
                material.name = *text;
            }
            if (const Json* mode = material_json.find("alphaMode")) {
                const std::string* text = mode->string();
                if (text == nullptr || (*text != "OPAQUE" && *text != "MASK"))
                    return fail(
                        DecodeCode::malformed,
                        json_at_,
                        "a material's alphaMode is not OPAQUE or MASK"
                    );
                material.cut_out = *text == "MASK";
            }
            document_.materials.push_back(std::move(material));
        }
        return true;
    }

    /// Reads one primitive's material and picture coordinates, when surfaces are read.
    ///
    /// @param primitive_json the primitive object
    /// @param attributes its attributes object
    /// @param vertices how many positions the primitive holds
    /// @param[in,out] primitive the triangle list being built
    /// @return false when either is refused; one that is absent is not
    bool read_surface(
        const Json& primitive_json, const Json& attributes, uint64_t vertices, Primitive& primitive
    ) {
        if (detail_ != Detail::surfaces)
            return true;
        if (const Json* material = primitive_json.find("material")) {
            uint64_t index = 0;
            if (!non_negative(*material, index))
                return false;
            if (index >= document_.materials.size())
                return fail(
                    DecodeCode::out_of_range, json_at_, "a primitive names a missing material"
                );
            primitive.material = static_cast<uint32_t>(index);
        }
        const Json* coordinates = attributes.find("TEXCOORD_0");
        if (coordinates == nullptr)
            return true;
        const Accessor* accessor = nullptr;
        return accessor_at(*coordinates, accessor) &&
               copy_coordinates(*accessor, vertices, primitive);
    }

    /// Reads the meshes and copies their triangle positions.
    bool read_meshes() {
        const Json* meshes = root_->find("meshes");
        if (meshes == nullptr)
            return true;
        if (meshes->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "meshes is not an array");
        if (meshes->elements().size() > max_meshes)
            return fail(DecodeCode::limit_exceeded, json_at_, "a file has too many meshes");
        document_.meshes.reserve(meshes->elements().size());
        for (const Json& mesh_json : meshes->elements()) {
            if (mesh_json.type() != JsonType::object)
                return fail(DecodeCode::malformed, json_at_, "a mesh is not an object");
            Mesh mesh;
            const Json* primitives = mesh_json.find("primitives");
            if (primitives != nullptr) {
                if (primitives->type() != JsonType::array)
                    return fail(DecodeCode::malformed, json_at_, "primitives is not an array");
                if (primitives_ + primitives->elements().size() > max_primitives)
                    return fail(
                        DecodeCode::limit_exceeded, json_at_, "a file has too many primitives"
                    );
                for (const Json& primitive_json : primitives->elements()) {
                    if (!read_primitive(primitive_json, mesh))
                        return false;
                    ++primitives_;
                }
            }
            document_.meshes.push_back(std::move(mesh));
        }
        return true;
    }

    /// Reads one primitive. Only triangles are accepted.
    ///
    /// @param primitive_json the primitive object
    /// @param[in,out] mesh the mesh being built
    /// @return false when the primitive is refused
    bool read_primitive(const Json& primitive_json, Mesh& mesh) {
        if (primitive_json.type() != JsonType::object)
            return fail(DecodeCode::malformed, json_at_, "a primitive is not an object");
        if (primitive_json.find("targets") != nullptr)
            return fail(DecodeCode::malformed, json_at_, "a primitive names morph targets");
        int64_t mode = triangle_mode;
        if (const Json* mode_json = primitive_json.find("mode")) {
            const std::optional<int64_t> number = mode_json->integer();
            if (!number || *number < 0 || *number > 6)
                return fail(
                    DecodeCode::malformed, json_at_, "a primitive mode is not a known kind"
                );
            mode = *number;
        }
        if (mode != triangle_mode)
            return fail(DecodeCode::malformed, json_at_, "only triangles are read");
        const Json* attributes = primitive_json.find("attributes");
        if (attributes == nullptr || attributes->type() != JsonType::object)
            return fail(DecodeCode::malformed, json_at_, "a primitive has no attributes");
        const Json* position = attributes->find("POSITION");
        if (position == nullptr)
            return fail(DecodeCode::malformed, json_at_, "a primitive has no position");
        const Accessor* position_accessor = nullptr;
        if (!accessor_at(*position, position_accessor))
            return false;
        if (position_accessor->kind != ElementKind::vec3 ||
            position_accessor->component != component_float)
            return fail(
                DecodeCode::malformed, json_at_, "a position is not a vector of three floats"
            );
        if (position_accessor->view < 0)
            return fail(DecodeCode::malformed, json_at_, "a position has no buffer view");
        if (position_accessor->count > max_vertices)
            return fail(DecodeCode::limit_exceeded, json_at_, "a primitive has too many vertices");
        if (vertices_total_ > max_vertices_total - position_accessor->count)
            return fail(DecodeCode::limit_exceeded, json_at_, "a file has too many vertices");
        const Json* indices = primitive_json.find("indices");
        const Accessor* index_accessor = nullptr;
        uint64_t index_count = position_accessor->count;
        if (indices != nullptr) {
            if (!accessor_at(*indices, index_accessor))
                return false;
            index_count = index_accessor->count;
        }
        if ((index_count % 3U) != 0U)
            return fail(
                DecodeCode::malformed, json_at_, "a triangle list does not hold whole triangles"
            );
        if (indices_total_ > max_indices_total - index_count)
            return fail(DecodeCode::limit_exceeded, json_at_, "a file has too many indices");
        Primitive primitive;
        if (!copy_positions(*position_accessor, primitive))
            return false;
        if (index_accessor != nullptr &&
            !copy_indices(*index_accessor, position_accessor->count, primitive))
            return false;
        if (!read_surface(primitive_json, *attributes, position_accessor->count, primitive))
            return false;
        vertices_total_ += position_accessor->count;
        indices_total_ += index_count;
        mesh.primitives.push_back(std::move(primitive));
        return true;
    }

    /// Reads the nodes, then their parent links.
    bool read_nodes() {
        const Json* nodes = root_->find("nodes");
        if (nodes == nullptr)
            return true;
        if (nodes->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "nodes is not an array");
        if (nodes->elements().size() > max_nodes)
            return fail(DecodeCode::limit_exceeded, json_at_, "a file has too many nodes");
        document_.nodes.reserve(nodes->elements().size());
        for (const Json& node_json : nodes->elements()) {
            Node node;
            if (!read_node(node_json, node))
                return false;
            document_.nodes.push_back(std::move(node));
        }
        for (std::size_t index = 0; index < nodes->elements().size(); ++index) {
            if (!read_children(nodes->elements()[index], static_cast<uint32_t>(index)))
                return false;
        }
        return true;
    }

    /// Reads one node's name, transform and mesh. Children are read later.
    ///
    /// @param node_json the node object
    /// @param[out] node the node being built
    /// @return false when a field is refused
    bool read_node(const Json& node_json, Node& node) {
        if (node_json.type() != JsonType::object)
            return fail(DecodeCode::malformed, json_at_, "a node is not an object");
        if (node_json.find("skin") != nullptr)
            return fail(DecodeCode::malformed, json_at_, "a node names a skin");
        const bool has_matrix = node_json.find("matrix") != nullptr;
        const bool has_trs = node_json.find("translation") != nullptr ||
                             node_json.find("rotation") != nullptr ||
                             node_json.find("scale") != nullptr;
        if (has_matrix && has_trs)
            return fail(
                DecodeCode::malformed,
                json_at_,
                "a node has a matrix and a translation, rotation or scale"
            );
        if (const Json* name = node_json.find("name")) {
            const std::string* text = name->string();
            if (text == nullptr)
                return fail(DecodeCode::malformed, json_at_, "a node name is not text");
            if (text->size() > max_name_bytes)
                return fail(DecodeCode::limit_exceeded, json_at_, "a node name is too long");
            node.name = *text;
        }
        if (const Json* translation = node_json.find("translation")) {
            if (!fixed_array(*translation, node.translation, 3))
                return false;
        }
        if (const Json* rotation = node_json.find("rotation")) {
            if (!fixed_array(*rotation, node.rotation, 4))
                return false;
        }
        if (const Json* scale = node_json.find("scale")) {
            if (!fixed_array(*scale, node.scale, 3))
                return false;
        }
        if (const Json* matrix = node_json.find("matrix")) {
            if (!fixed_array(*matrix, node.matrix, 16))
                return false;
            if (node.matrix[3] != 0 || node.matrix[7] != 0 || node.matrix[11] != 0 ||
                node.matrix[15] != unit)
                return fail(
                    DecodeCode::malformed, json_at_, "a node matrix is not an affine transform"
                );
            node.matrix_set = true;
        }
        if (const Json* mesh = node_json.find("mesh")) {
            uint64_t mesh_index = 0;
            if (!non_negative(*mesh, mesh_index))
                return false;
            if (mesh_index >= document_.meshes.size())
                return fail(DecodeCode::out_of_range, json_at_, "a node names a missing mesh");
            node.mesh = static_cast<int32_t>(mesh_index);
        }
        return true;
    }

    /// Records `node`'s children and refuses a cycle or a second parent.
    ///
    /// @param node_json the node object
    /// @param index the node's own index
    /// @return false when a child index is refused
    bool read_children(const Json& node_json, uint32_t index) {
        const Json* children = node_json.find("children");
        if (children == nullptr)
            return true;
        if (children->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "a node's children are not an array");
        if (children->elements().size() > max_children)
            return fail(DecodeCode::limit_exceeded, json_at_, "a node has too many children");
        for (const Json& child_json : children->elements()) {
            uint64_t child_index = 0;
            if (!non_negative(child_json, child_index))
                return false;
            if (child_index >= document_.nodes.size())
                return fail(DecodeCode::out_of_range, json_at_, "a child names a missing node");
            if (child_index == index)
                return fail(DecodeCode::cycle, json_at_, "a node names itself as a child");
            Node& child = document_.nodes[static_cast<std::size_t>(child_index)];
            if (child.parent != no_parent)
                return fail(DecodeCode::malformed, json_at_, "a node has two parents");
            for (uint32_t at = index; at != no_parent; at = document_.nodes[at].parent) {
                if (at == child_index)
                    return fail(DecodeCode::cycle, json_at_, "a node's children loop");
            }
            child.parent = index;
            document_.nodes[index].children.push_back(static_cast<uint32_t>(child_index));
        }
        return true;
    }

    /// Chooses the scene roots. With no scene, the roots are the parentless nodes.
    bool read_scene() {
        const Json* scenes = root_->find("scenes");
        const Json* scene = root_->find("scene");
        if (scenes != nullptr && scenes->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "scenes is not an array");
        const bool listed = scenes != nullptr && !scenes->elements().empty();
        if (!listed) {
            if (scene != nullptr)
                return fail(DecodeCode::malformed, json_at_, "a scene index has no scenes");
            for (uint32_t index = 0; index < document_.nodes.size(); ++index) {
                if (document_.nodes[index].parent == no_parent)
                    document_.scene_roots.push_back(index);
            }
            return true;
        }
        uint64_t scene_index = 0;
        if (scene != nullptr && !non_negative(*scene, scene_index))
            return false;
        if (scene_index >= scenes->elements().size())
            return fail(DecodeCode::out_of_range, json_at_, "a scene index names a missing scene");
        const Json& chosen = scenes->elements()[static_cast<std::size_t>(scene_index)];
        if (chosen.type() != JsonType::object)
            return fail(DecodeCode::malformed, json_at_, "a scene is not an object");
        const Json* roots = chosen.find("nodes");
        if (roots == nullptr)
            return true;
        if (roots->type() != JsonType::array)
            return fail(DecodeCode::malformed, json_at_, "a scene's nodes are not an array");
        for (const Json& root_json : roots->elements()) {
            uint64_t node_index = 0;
            if (!non_negative(root_json, node_index))
                return false;
            if (node_index >= document_.nodes.size())
                return fail(DecodeCode::out_of_range, json_at_, "a scene names a missing node");
            if (document_.nodes[static_cast<std::size_t>(node_index)].parent != no_parent)
                return fail(DecodeCode::malformed, json_at_, "a scene root is also a child");
            for (uint32_t already : document_.scene_roots) {
                if (already == node_index)
                    return fail(DecodeCode::malformed, json_at_, "a scene lists a node twice");
            }
            document_.scene_roots.push_back(static_cast<uint32_t>(node_index));
        }
        return true;
    }

    std::span<const uint8_t> bytes_{};
    Detail detail_{Detail::shape};
    std::span<const uint8_t> json_{};
    std::span<const uint8_t> bin_chunk_{};
    std::span<const uint8_t> bin_{};
    uint64_t json_at_{};
    uint64_t bin_at_{};
    const Json* root_{};
    std::vector<View> views_{};
    std::vector<Accessor> accessors_{};
    Document document_{};
    std::size_t primitives_{};
    uint64_t vertices_total_{};
    uint64_t indices_total_{};
    DecodeError error_{};
    bool failed_{};
};

} // namespace

base::bytes::Decoded<Document> load_binary(std::span<const uint8_t> bytes, Detail detail) {
    Loader loader(bytes, detail);
    if (!loader.read())
        return loader.error();
    return std::move(loader.document());
}

} // namespace oa::formats::gltf
