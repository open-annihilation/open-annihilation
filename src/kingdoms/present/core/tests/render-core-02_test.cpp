// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's 8-bit rectangle copies, tiles and row commands, including
// padding, transparent pixels and the ends of clipped runs.
#include "picture_cases.hpp"

#include "oa/kingdoms/present/core/render_core_02.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>
#include <type_traits>

namespace {

using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
// Reference cases, generated: set yhvyszvprx, 8 cases. Do not edit by hand.
enum ClippedBuffer : int8_t { clipped_dst, clipped_src, clipped_out, clipped_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClippedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClippedCase {
    const char* name{};
    ClippedRef dst_arg{};
    ClippedRef src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    ClippedRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    ClippedRef src_pixels{};
    /// Index into clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClippedCase clipped_cases[] = {
    {"aligned", {clipped_dst, 0}, {clipped_src, 0}, 0, 1, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 0, 32},
    {"trim left and top", {clipped_dst, 0}, {clipped_src, 0}, -3, -2, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 32, 10},
    {"trim far edges", {clipped_dst, 0}, {clipped_src, 0}, 7, 4, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 42, 6},
    {"last pixel", {clipped_dst, 0}, {clipped_src, 0}, 9, 5, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 48, 1},
    {"above", {clipped_dst, 0}, {clipped_src, 0}, 1, -4, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 49, 0},
    {"left", {clipped_dst, 0}, {clipped_src, 0}, -8, 1, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 49, 0},
    {"right", {clipped_dst, 0}, {clipped_src, 0}, 10, 2, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 49, 0},
    {"below", {clipped_dst, 0}, {clipped_src, 0}, 0, 6, 10, 6, 12, {clipped_out, 0}, 8, 4, 10, {clipped_input, 0}, 49, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClippedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClippedChange clipped_changes[] = {
    {clipped_out, 12, 0x50},
    {clipped_out, 13, 0xff},
    {clipped_out, 14, 0x23},
    {clipped_out, 15, 0x4e},
    {clipped_out, 16, 0x4f},
    {clipped_out, 17, 0x00},
    {clipped_out, 18, 0x51},
    {clipped_out, 19, 0xac},
    {clipped_out, 24, 0xfe},
    {clipped_out, 25, 0x23},
    {clipped_out, 26, 0x50},
    {clipped_out, 27, 0x4f},
    {clipped_out, 28, 0x4e},
    {clipped_out, 29, 0xff},
    {clipped_out, 30, 0x23},
    {clipped_out, 31, 0x55},
    {clipped_out, 36, 0x23},
    {clipped_out, 37, 0x52},
    {clipped_out, 38, 0x23},
    {clipped_out, 39, 0x00},
    {clipped_out, 40, 0x51},
    {clipped_out, 41, 0xcb},
    {clipped_out, 42, 0x4f},
    {clipped_out, 43, 0x4e},
    {clipped_out, 48, 0x12},
    {clipped_out, 49, 0x55},
    {clipped_out, 50, 0x4f},
    {clipped_out, 51, 0x4e},
    {clipped_out, 52, 0x23},
    {clipped_out, 53, 0x7a},
    {clipped_out, 54, 0xff},
    {clipped_out, 55, 0x23},
    {clipped_out, 0, 0x00},
    {clipped_out, 1, 0x51},
    {clipped_out, 2, 0xcb},
    {clipped_out, 3, 0x4f},
    {clipped_out, 4, 0x4e},
    {clipped_out, 12, 0x4e},
    {clipped_out, 13, 0x23},
    {clipped_out, 14, 0x7a},
    {clipped_out, 15, 0xff},
    {clipped_out, 16, 0x23},
    {clipped_out, 55, 0x50},
    {clipped_out, 56, 0xff},
    {clipped_out, 57, 0x23},
    {clipped_out, 67, 0xfe},
    {clipped_out, 68, 0x23},
    {clipped_out, 69, 0x50},
    {clipped_out, 69, 0x50},
};
// End of reference cases yhvyszvprx.

// Reference cases, generated: set njhhypyvkt, 8 cases. Do not edit by hand.
enum KeyedBuffer : int8_t { keyed_dst, keyed_src, keyed_out, keyed_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeyedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeyedCase {
    const char* name{};
    KeyedRef dst_arg{};
    KeyedRef src_arg{};
    int32_t x{};
    int32_t y{};
    uint8_t key{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    KeyedRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    KeyedRef src_pixels{};
    /// Index into keyed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr KeyedCase keyed_cases[] = {
    {"aligned", {keyed_dst, 0}, {keyed_src, 0}, 0, 1, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 0, 25},
    {"trim left and top", {keyed_dst, 0}, {keyed_src, 0}, -3, -2, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 25, 8},
    {"trim far edges", {keyed_dst, 0}, {keyed_src, 0}, 7, 4, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 33, 4},
    {"last pixel", {keyed_dst, 0}, {keyed_src, 0}, 9, 5, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 37, 1},
    {"above", {keyed_dst, 0}, {keyed_src, 0}, 1, -4, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 38, 0},
    {"left", {keyed_dst, 0}, {keyed_src, 0}, -8, 1, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 38, 0},
    {"right", {keyed_dst, 0}, {keyed_src, 0}, 10, 2, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 38, 0},
    {"below", {keyed_dst, 0}, {keyed_src, 0}, 0, 6, 35u, 10, 6, 12, {keyed_out, 0}, 8, 4, 10, {keyed_input, 0}, 38, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KeyedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr KeyedChange keyed_changes[] = {
    {keyed_out, 12, 0x50},
    {keyed_out, 13, 0xff},
    {keyed_out, 15, 0x4e},
    {keyed_out, 16, 0x4f},
    {keyed_out, 17, 0x00},
    {keyed_out, 18, 0x51},
    {keyed_out, 19, 0xac},
    {keyed_out, 24, 0xfe},
    {keyed_out, 26, 0x50},
    {keyed_out, 27, 0x4f},
    {keyed_out, 28, 0x4e},
    {keyed_out, 29, 0xff},
    {keyed_out, 31, 0x55},
    {keyed_out, 37, 0x52},
    {keyed_out, 39, 0x00},
    {keyed_out, 40, 0x51},
    {keyed_out, 41, 0xcb},
    {keyed_out, 42, 0x4f},
    {keyed_out, 43, 0x4e},
    {keyed_out, 48, 0x12},
    {keyed_out, 49, 0x55},
    {keyed_out, 50, 0x4f},
    {keyed_out, 51, 0x4e},
    {keyed_out, 53, 0x7a},
    {keyed_out, 54, 0xff},
    {keyed_out, 0, 0x00},
    {keyed_out, 1, 0x51},
    {keyed_out, 2, 0xcb},
    {keyed_out, 3, 0x4f},
    {keyed_out, 4, 0x4e},
    {keyed_out, 12, 0x4e},
    {keyed_out, 14, 0x7a},
    {keyed_out, 15, 0xff},
    {keyed_out, 55, 0x50},
    {keyed_out, 56, 0xff},
    {keyed_out, 67, 0xfe},
    {keyed_out, 69, 0x50},
    {keyed_out, 69, 0x50},
};
// End of reference cases njhhypyvkt.

// Reference cases, generated: set qtvqwwrnmv, 4 cases. Do not edit by hand.
enum RegionBuffer : int8_t { region_dst, region_src, region_out, region_input, region_area, region_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RegionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RegionCase {
    const char* name{};
    RegionRef dst_arg{};
    RegionRef src_arg{};
    RegionRef area_arg{};
    RegionRef pos_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    RegionRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    RegionRef src_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    /// Index into region_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RegionCase region_cases[] = {
    {"odd width", {region_dst, 0}, {region_src, 0}, {region_area, 0}, {region_pos, 0}, 10, 6, 12, {region_out, 0}, 8, 4, 10, {region_input, 0}, 1, 1, 5, 3, 3, 2, -8, -9, 0, 15},
    {"even width", {region_dst, 0}, {region_src, 0}, {region_area, 0}, {region_pos, 0}, 10, 6, 12, {region_out, 0}, 8, 4, 10, {region_input, 0}, 0, 0, 5, 1, 1, 3, -8, -9, 15, 12},
    {"four columns", {region_dst, 0}, {region_src, 0}, {region_area, 0}, {region_pos, 0}, 10, 6, 12, {region_out, 0}, 8, 4, 10, {region_input, 0}, 4, 2, 7, 3, 6, 4, -8, -9, 27, 8},
    {"single key", {region_dst, 0}, {region_src, 0}, {region_area, 0}, {region_pos, 0}, 10, 6, 12, {region_out, 0}, 8, 4, 10, {region_input, 0}, 7, 3, 7, 3, 0, 0, -8, -9, 35, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RegionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RegionChange region_changes[] = {
    {region_out, 27, 0x23},
    {region_out, 28, 0x50},
    {region_out, 29, 0x4f},
    {region_out, 30, 0x4e},
    {region_out, 31, 0xff},
    {region_out, 39, 0x52},
    {region_out, 40, 0x23},
    {region_out, 41, 0x00},
    {region_out, 42, 0x51},
    {region_out, 43, 0xcb},
    {region_out, 51, 0x55},
    {region_out, 52, 0x4f},
    {region_out, 53, 0x4e},
    {region_out, 54, 0x23},
    {region_out, 55, 0x7a},
    {region_out, 37, 0x50},
    {region_out, 38, 0xff},
    {region_out, 39, 0x23},
    {region_out, 40, 0x4e},
    {region_out, 41, 0x4f},
    {region_out, 42, 0x00},
    {region_out, 49, 0xfe},
    {region_out, 50, 0x23},
    {region_out, 51, 0x50},
    {region_out, 52, 0x4f},
    {region_out, 53, 0x4e},
    {region_out, 54, 0xff},
    {region_out, 54, 0x51},
    {region_out, 55, 0xcb},
    {region_out, 56, 0x4f},
    {region_out, 57, 0x4e},
    {region_out, 66, 0x23},
    {region_out, 67, 0x7a},
    {region_out, 68, 0xff},
    {region_out, 69, 0x23},
    {region_out, 0, 0x23},
};
// End of reference cases qtvqwwrnmv.

// Reference cases, generated: set zkqgxxjtqh, 4 cases. Do not edit by hand.
enum KeyRegionBuffer : int8_t { key_region_dst, key_region_src, key_region_out, key_region_input, key_region_area, key_region_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeyRegionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeyRegionCase {
    const char* name{};
    KeyRegionRef dst_arg{};
    KeyRegionRef src_arg{};
    KeyRegionRef area_arg{};
    KeyRegionRef pos_arg{};
    uint8_t key{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    KeyRegionRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    KeyRegionRef src_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    /// Index into key_region_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr KeyRegionCase key_region_cases[] = {
    {"odd width", {key_region_dst, 0}, {key_region_src, 0}, {key_region_area, 0}, {key_region_pos, 0}, 35u, 10, 6, 12, {key_region_out, 0}, 8, 4, 10, {key_region_input, 0}, 1, 1, 5, 3, 3, 2, -8, -9, 0, 12},
    {"even width", {key_region_dst, 0}, {key_region_src, 0}, {key_region_area, 0}, {key_region_pos, 0}, 35u, 10, 6, 12, {key_region_out, 0}, 8, 4, 10, {key_region_input, 0}, 0, 0, 5, 1, 1, 3, -8, -9, 12, 10},
    {"four columns", {key_region_dst, 0}, {key_region_src, 0}, {key_region_area, 0}, {key_region_pos, 0}, 35u, 10, 6, 12, {key_region_out, 0}, 8, 4, 10, {key_region_input, 0}, 4, 2, 7, 3, 6, 4, -8, -9, 22, 6},
    {"single key", {key_region_dst, 0}, {key_region_src, 0}, {key_region_area, 0}, {key_region_pos, 0}, 35u, 10, 6, 12, {key_region_out, 0}, 8, 4, 10, {key_region_input, 0}, 7, 3, 7, 3, 0, 0, -8, -9, 28, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KeyRegionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr KeyRegionChange key_region_changes[] = {
    {key_region_out, 28, 0x50},
    {key_region_out, 29, 0x4f},
    {key_region_out, 30, 0x4e},
    {key_region_out, 31, 0xff},
    {key_region_out, 39, 0x52},
    {key_region_out, 41, 0x00},
    {key_region_out, 42, 0x51},
    {key_region_out, 43, 0xcb},
    {key_region_out, 51, 0x55},
    {key_region_out, 52, 0x4f},
    {key_region_out, 53, 0x4e},
    {key_region_out, 55, 0x7a},
    {key_region_out, 37, 0x50},
    {key_region_out, 38, 0xff},
    {key_region_out, 40, 0x4e},
    {key_region_out, 41, 0x4f},
    {key_region_out, 42, 0x00},
    {key_region_out, 49, 0xfe},
    {key_region_out, 51, 0x50},
    {key_region_out, 52, 0x4f},
    {key_region_out, 53, 0x4e},
    {key_region_out, 54, 0xff},
    {key_region_out, 54, 0x51},
    {key_region_out, 55, 0xcb},
    {key_region_out, 56, 0x4f},
    {key_region_out, 57, 0x4e},
    {key_region_out, 67, 0x7a},
    {key_region_out, 68, 0xff},
};
// End of reference cases zkqgxxjtqh.

// Reference cases, generated: set rpwwtzqqjh, 4 cases. Do not edit by hand.
enum MixRegionBuffer : int8_t { mix_region_dst, mix_region_src, mix_region_out, mix_region_input, mix_region_area, mix_region_pos, mix_region_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MixRegionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MixRegionCase {
    const char* name{};
    MixRegionRef dst_arg{};
    MixRegionRef src_arg{};
    MixRegionRef area_arg{};
    MixRegionRef pos_arg{};
    uint8_t key{};
    MixRegionRef lut_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    MixRegionRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    MixRegionRef src_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    /// Index into mix_region_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MixRegionCase mix_region_cases[] = {
    {"odd width", {mix_region_dst, 0}, {mix_region_src, 0}, {mix_region_area, 0}, {mix_region_pos, 0}, 35u, {mix_region_lut, 0}, 10, 6, 12, {mix_region_out, 0}, 8, 4, 10, {mix_region_input, 0}, 1, 1, 5, 3, 3, 2, -8, -9, 0, 12},
    {"even width", {mix_region_dst, 0}, {mix_region_src, 0}, {mix_region_area, 0}, {mix_region_pos, 0}, 35u, {mix_region_lut, 0}, 10, 6, 12, {mix_region_out, 0}, 8, 4, 10, {mix_region_input, 0}, 0, 0, 5, 1, 1, 3, -8, -9, 12, 10},
    {"four columns", {mix_region_dst, 0}, {mix_region_src, 0}, {mix_region_area, 0}, {mix_region_pos, 0}, 35u, {mix_region_lut, 0}, 10, 6, 12, {mix_region_out, 0}, 8, 4, 10, {mix_region_input, 0}, 4, 2, 7, 3, 6, 4, -8, -9, 22, 5},
    {"single key", {mix_region_dst, 0}, {mix_region_src, 0}, {mix_region_area, 0}, {mix_region_pos, 0}, 35u, {mix_region_lut, 0}, 10, 6, 12, {mix_region_out, 0}, 8, 4, 10, {mix_region_input, 0}, 7, 3, 7, 3, 0, 0, -8, -9, 27, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MixRegionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MixRegionChange mix_region_changes[] = {
    {mix_region_out, 28, 0xfc},
    {mix_region_out, 29, 0x66},
    {mix_region_out, 30, 0xd0},
    {mix_region_out, 31, 0x44},
    {mix_region_out, 39, 0x33},
    {mix_region_out, 41, 0xf7},
    {mix_region_out, 42, 0x8b},
    {mix_region_out, 43, 0x34},
    {mix_region_out, 51, 0xee},
    {mix_region_out, 52, 0x17},
    {mix_region_out, 53, 0x81},
    {mix_region_out, 55, 0xab},
    {mix_region_out, 37, 0x2b},
    {mix_region_out, 38, 0x85},
    {mix_region_out, 40, 0x76},
    {mix_region_out, 41, 0xfa},
    {mix_region_out, 42, 0x6e},
    {mix_region_out, 49, 0x95},
    {mix_region_out, 51, 0xad},
    {mix_region_out, 52, 0x17},
    {mix_region_out, 53, 0x81},
    {mix_region_out, 54, 0xf5},
    {mix_region_out, 54, 0x1f},
    {mix_region_out, 56, 0xf3},
    {mix_region_out, 57, 0x5d},
    {mix_region_out, 67, 0x3f},
    {mix_region_out, 68, 0x77},
};
// End of reference cases rpwwtzqqjh.

// Reference cases, generated: set pzqnxzrhjz, 4 cases. Do not edit by hand.
enum MaskRegionBuffer : int8_t { mask_region_dst, mask_region_src, mask_region_out, mask_region_input, mask_region_area, mask_region_pos, mask_region_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MaskRegionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MaskRegionCase {
    const char* name{};
    MaskRegionRef dst_arg{};
    MaskRegionRef src_arg{};
    MaskRegionRef area_arg{};
    MaskRegionRef pos_arg{};
    uint8_t key{};
    MaskRegionRef lut_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    MaskRegionRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    MaskRegionRef src_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    /// Index into mask_region_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MaskRegionCase mask_region_cases[] = {
    {"odd width", {mask_region_dst, 0}, {mask_region_src, 0}, {mask_region_area, 0}, {mask_region_pos, 0}, 35u, {mask_region_lut, 0}, 10, 6, 12, {mask_region_out, 0}, 8, 4, 10, {mask_region_input, 0}, 1, 1, 5, 3, 3, 2, -8, -9, 0, 12},
    {"even width", {mask_region_dst, 0}, {mask_region_src, 0}, {mask_region_area, 0}, {mask_region_pos, 0}, 35u, {mask_region_lut, 0}, 10, 6, 12, {mask_region_out, 0}, 8, 4, 10, {mask_region_input, 0}, 0, 0, 5, 1, 1, 3, -8, -9, 12, 10},
    {"four columns", {mask_region_dst, 0}, {mask_region_src, 0}, {mask_region_area, 0}, {mask_region_pos, 0}, 35u, {mask_region_lut, 0}, 10, 6, 12, {mask_region_out, 0}, 8, 4, 10, {mask_region_input, 0}, 4, 2, 7, 3, 6, 4, -8, -9, 22, 6},
    {"single key", {mask_region_dst, 0}, {mask_region_src, 0}, {mask_region_area, 0}, {mask_region_pos, 0}, 35u, {mask_region_lut, 0}, 10, 6, 12, {mask_region_out, 0}, 8, 4, 10, {mask_region_input, 0}, 7, 3, 7, 3, 0, 0, -8, -9, 28, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MaskRegionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MaskRegionChange mask_region_changes[] = {
    {mask_region_out, 28, 0x08},
    {mask_region_out, 29, 0xd5},
    {mask_region_out, 30, 0xa2},
    {mask_region_out, 31, 0x6f},
    {mask_region_out, 39, 0xd7},
    {mask_region_out, 41, 0x71},
    {mask_region_out, 42, 0x3e},
    {mask_region_out, 43, 0x0b},
    {mask_region_out, 51, 0x73},
    {mask_region_out, 52, 0x40},
    {mask_region_out, 53, 0x0d},
    {mask_region_out, 55, 0xa7},
    {mask_region_out, 37, 0x3d},
    {mask_region_out, 38, 0x0a},
    {mask_region_out, 40, 0xa4},
    {mask_region_out, 41, 0x71},
    {mask_region_out, 42, 0x3e},
    {mask_region_out, 49, 0xd9},
    {mask_region_out, 51, 0x73},
    {mask_region_out, 52, 0x40},
    {mask_region_out, 53, 0x0d},
    {mask_region_out, 54, 0xda},
    {mask_region_out, 54, 0xda},
    {mask_region_out, 55, 0xa7},
    {mask_region_out, 56, 0x74},
    {mask_region_out, 57, 0x41},
    {mask_region_out, 67, 0x43},
    {mask_region_out, 68, 0x10},
};
// End of reference cases pzqnxzrhjz.

// Reference cases, generated: set vhyjptrrxx, 4 cases. Do not edit by hand.
enum ShadeRegionBuffer : int8_t { shade_region_dst, shade_region_src, shade_region_out, shade_region_input, shade_region_area, shade_region_pos, shade_region_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShadeRegionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShadeRegionCase {
    const char* name{};
    ShadeRegionRef dst_arg{};
    ShadeRegionRef src_arg{};
    ShadeRegionRef area_arg{};
    ShadeRegionRef pos_arg{};
    uint8_t key{};
    ShadeRegionRef lut_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    ShadeRegionRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    ShadeRegionRef src_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    /// Index into shade_region_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ShadeRegionCase shade_region_cases[] = {
    {"odd width", {shade_region_dst, 0}, {shade_region_src, 0}, {shade_region_area, 0}, {shade_region_pos, 0}, 35u, {shade_region_lut, 20224}, 10, 6, 12, {shade_region_out, 0}, 8, 4, 10, {shade_region_input, 0}, 1, 1, 5, 3, 3, 2, -8, -9, 0, 12},
    {"even width", {shade_region_dst, 0}, {shade_region_src, 0}, {shade_region_area, 0}, {shade_region_pos, 0}, 35u, {shade_region_lut, 20224}, 10, 6, 12, {shade_region_out, 0}, 8, 4, 10, {shade_region_input, 0}, 0, 0, 5, 1, 1, 3, -8, -9, 12, 10},
    {"four columns", {shade_region_dst, 0}, {shade_region_src, 0}, {shade_region_area, 0}, {shade_region_pos, 0}, 35u, {shade_region_lut, 20224}, 10, 6, 12, {shade_region_out, 0}, 8, 4, 10, {shade_region_input, 0}, 4, 2, 7, 3, 6, 4, -8, -9, 22, 6},
    {"single key", {shade_region_dst, 0}, {shade_region_src, 0}, {shade_region_area, 0}, {shade_region_pos, 0}, 35u, {shade_region_lut, 20224}, 10, 6, 12, {shade_region_out, 0}, 8, 4, 10, {shade_region_input, 0}, 7, 3, 7, 3, 0, 0, -8, -9, 28, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShadeRegionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShadeRegionChange shade_region_changes[] = {
    {shade_region_out, 28, 0x04},
    {shade_region_out, 29, 0x3c},
    {shade_region_out, 30, 0x74},
    {shade_region_out, 31, 0xd6},
    {shade_region_out, 39, 0xe5},
    {shade_region_out, 41, 0x45},
    {shade_region_out, 42, 0xc7},
    {shade_region_out, 43, 0xee},
    {shade_region_out, 51, 0x38},
    {shade_region_out, 52, 0xdf},
    {shade_region_out, 53, 0x17},
    {shade_region_out, 55, 0xbd},
    {shade_region_out, 37, 0x01},
    {shade_region_out, 38, 0x29},
    {shade_region_out, 40, 0xc6},
    {shade_region_out, 41, 0x38},
    {shade_region_out, 42, 0x9a},
    {shade_region_out, 49, 0xb3},
    {shade_region_out, 51, 0xa7},
    {shade_region_out, 52, 0xdf},
    {shade_region_out, 53, 0x17},
    {shade_region_out, 54, 0x79},
    {shade_region_out, 54, 0xc3},
    {shade_region_out, 55, 0xea},
    {shade_region_out, 56, 0x33},
    {shade_region_out, 57, 0x6b},
    {shade_region_out, 67, 0xb9},
    {shade_region_out, 68, 0x1f},
};
// End of reference cases vhyjptrrxx.

// Reference cases, generated: set myggpvrnks, 1 case. Do not edit by hand.
enum TileBuffer : int8_t { tile_dst, tile_out, tile_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TileRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TileCase {
    const char* name{};
    TileRef dst_arg{};
    int32_t x{};
    int32_t y{};
    TileRef input_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    TileRef dst_pixels{};
    /// Index into tile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr TileCase tile_cases[] = {
    {"packed rows into padded surface", {tile_dst, 0}, 3, 2, {tile_input, 0}, 36, 35, 40, {tile_out, 0}, 0, 94},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TileChange tile_changes[] = {
    {tile_out, 83, 0x6f},
    {tile_out, 114, 0xff},
    {tile_out, 123, 0x02},
    {tile_out, 130, 0x70},
    {tile_out, 154, 0xfe},
    {tile_out, 163, 0x03},
    {tile_out, 177, 0x71},
    {tile_out, 194, 0xfd},
    {tile_out, 203, 0x04},
    {tile_out, 224, 0x72},
    {tile_out, 234, 0xfc},
    {tile_out, 243, 0x05},
    {tile_out, 271, 0x73},
    {tile_out, 274, 0xfb},
    {tile_out, 283, 0x06},
    {tile_out, 286, 0x74},
    {tile_out, 314, 0xfa},
    {tile_out, 323, 0x07},
    {tile_out, 333, 0x75},
    {tile_out, 354, 0xf9},
    {tile_out, 363, 0x08},
    {tile_out, 380, 0x76},
    {tile_out, 394, 0xf8},
    {tile_out, 403, 0x09},
    {tile_out, 427, 0x77},
    {tile_out, 434, 0xf7},
    {tile_out, 443, 0x0a},
    {tile_out, 474, 0x78},
    {tile_out, 483, 0x0b},
    {tile_out, 489, 0x79},
    {tile_out, 514, 0xf5},
    {tile_out, 523, 0x0c},
    {tile_out, 536, 0x7a},
    {tile_out, 554, 0xf4},
    {tile_out, 563, 0x0d},
    {tile_out, 583, 0x7b},
    {tile_out, 594, 0xf3},
    {tile_out, 603, 0x0e},
    {tile_out, 630, 0x7c},
    {tile_out, 634, 0xf2},
    {tile_out, 643, 0x0f},
    {tile_out, 645, 0x7d},
    {tile_out, 674, 0xf1},
    {tile_out, 683, 0x10},
    {tile_out, 692, 0x7e},
    {tile_out, 714, 0xf0},
    {tile_out, 723, 0x11},
    {tile_out, 739, 0x7f},
    {tile_out, 754, 0xef},
    {tile_out, 763, 0x12},
    {tile_out, 786, 0x80},
    {tile_out, 794, 0xee},
    {tile_out, 803, 0x13},
    {tile_out, 833, 0x81},
    {tile_out, 834, 0xed},
    {tile_out, 843, 0x14},
    {tile_out, 848, 0x82},
    {tile_out, 874, 0xec},
    {tile_out, 883, 0x15},
    {tile_out, 895, 0x83},
    {tile_out, 914, 0xeb},
    {tile_out, 923, 0x16},
    {tile_out, 942, 0x84},
    {tile_out, 954, 0xea},
    {tile_out, 963, 0x17},
    {tile_out, 989, 0x85},
    {tile_out, 994, 0xe9},
    {tile_out, 1003, 0x18},
    {tile_out, 1004, 0x86},
    {tile_out, 1034, 0xe8},
    {tile_out, 1043, 0x19},
    {tile_out, 1051, 0x87},
    {tile_out, 1074, 0xe7},
    {tile_out, 1083, 0x1a},
    {tile_out, 1098, 0x88},
    {tile_out, 1114, 0xe6},
    {tile_out, 1123, 0x1b},
    {tile_out, 1145, 0x89},
    {tile_out, 1154, 0xe5},
    {tile_out, 1163, 0x1c},
    {tile_out, 1192, 0x8a},
    {tile_out, 1194, 0xe4},
    {tile_out, 1203, 0x1d},
    {tile_out, 1207, 0x8b},
    {tile_out, 1234, 0xe3},
    {tile_out, 1243, 0x1e},
    {tile_out, 1254, 0x8c},
    {tile_out, 1274, 0xe2},
    {tile_out, 1283, 0x1f},
    {tile_out, 1301, 0x8d},
    {tile_out, 1314, 0xe1},
    {tile_out, 1323, 0x20},
    {tile_out, 1348, 0x8e},
    {tile_out, 1354, 0xe0},
};
// End of reference cases myggpvrnks.

// Reference cases, generated: set tppmyptzzs, 8 cases. Do not edit by hand.
enum PlainRowsBuffer : int8_t { plain_rows_out, plain_rows_pos, plain_rows_stream, plain_rows_area };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlainRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlainRowsCase {
    const char* name{};
    PlainRowsRef out_arg{};
    int32_t pitch{};
    PlainRowsRef pos_arg{};
    PlainRowsRef stream_arg{};
    PlainRowsRef area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into plain_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PlainRowsCase plain_rows_cases[] = {
    {"literal skip fill and empty row", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 0, 0, 11, 2, 0, 16},
    {"inside literal to inside fill", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 1, 0, 8, 0, 16, 5},
    {"inside skip", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 5, 0, 10, 0, 21, 4},
    {"inside fill", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 8, 0, 11, 0, 25, 3},
    {"skip two rows and trim literal", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 2, 2, 7, 2, 28, 4},
    {"at command boundary", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 3, 2, 9, 2, 32, 5},
    {"empty width", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 4, 0, 3, 0, 37, 0},
    {"empty height", {plain_rows_out, 0}, 17, {plain_rows_pos, 0}, {plain_rows_stream, 0}, {plain_rows_area, 0}, 2, 1, -7, -8, 1, 1, 8, 0, 37, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlainRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PlainRowsChange plain_rows_changes[] = {
    {plain_rows_out, 19, 0x4f},
    {plain_rows_out, 20, 0x4e},
    {plain_rows_out, 21, 0xff},
    {plain_rows_out, 22, 0x23},
    {plain_rows_out, 26, 0x51},
    {plain_rows_out, 27, 0x51},
    {plain_rows_out, 28, 0x51},
    {plain_rows_out, 29, 0x51},
    {plain_rows_out, 53, 0x50},
    {plain_rows_out, 54, 0x50},
    {plain_rows_out, 55, 0x50},
    {plain_rows_out, 58, 0x59},
    {plain_rows_out, 59, 0x4e},
    {plain_rows_out, 60, 0xff},
    {plain_rows_out, 61, 0x4f},
    {plain_rows_out, 62, 0x23},
    {plain_rows_out, 19, 0x4e},
    {plain_rows_out, 20, 0xff},
    {plain_rows_out, 21, 0x23},
    {plain_rows_out, 25, 0x51},
    {plain_rows_out, 26, 0x51},
    {plain_rows_out, 21, 0x51},
    {plain_rows_out, 22, 0x51},
    {plain_rows_out, 23, 0x51},
    {plain_rows_out, 24, 0x51},
    {plain_rows_out, 19, 0x51},
    {plain_rows_out, 20, 0x51},
    {plain_rows_out, 21, 0x51},
    {plain_rows_out, 19, 0x50},
    {plain_rows_out, 22, 0x59},
    {plain_rows_out, 23, 0x4e},
    {plain_rows_out, 24, 0xff},
    {plain_rows_out, 21, 0x59},
    {plain_rows_out, 22, 0x4e},
    {plain_rows_out, 23, 0xff},
    {plain_rows_out, 24, 0x4f},
    {plain_rows_out, 25, 0x23},
};
// End of reference cases tppmyptzzs.

// Reference cases, generated: set hgtghxzvjj, 8 cases. Do not edit by hand.
enum MappedRowsBuffer : int8_t { mapped_rows_out, mapped_rows_pos, mapped_rows_stream, mapped_rows_area, mapped_rows_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MappedRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MappedRowsCase {
    const char* name{};
    MappedRowsRef out_arg{};
    int32_t pitch{};
    MappedRowsRef pos_arg{};
    MappedRowsRef stream_arg{};
    MappedRowsRef area_arg{};
    MappedRowsRef lut_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into mapped_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MappedRowsCase mapped_rows_cases[] = {
    {"literal skip fill and empty row", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 0, 0, 11, 2, 0, 16},
    {"inside literal to inside fill", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 1, 0, 8, 0, 16, 5},
    {"inside skip", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 5, 0, 10, 0, 21, 4},
    {"inside fill", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 8, 0, 11, 0, 25, 3},
    {"skip two rows and trim literal", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 2, 2, 7, 2, 28, 4},
    {"at command boundary", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 3, 2, 9, 2, 32, 5},
    {"empty width", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 4, 0, 3, 0, 37, 0},
    {"empty height", {mapped_rows_out, 0}, 17, {mapped_rows_pos, 0}, {mapped_rows_stream, 0}, {mapped_rows_area, 0}, {mapped_rows_lut, 0}, 2, 1, -7, -8, 1, 1, 8, 0, 37, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MappedRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MappedRowsChange mapped_rows_changes[] = {
    {mapped_rows_out, 19, 0x12},
    {mapped_rows_out, 20, 0x15},
    {mapped_rows_out, 21, 0x02},
    {mapped_rows_out, 22, 0x96},
    {mapped_rows_out, 26, 0x0c},
    {mapped_rows_out, 27, 0x0c},
    {mapped_rows_out, 28, 0x0c},
    {mapped_rows_out, 29, 0x0c},
    {mapped_rows_out, 53, 0x0f},
    {mapped_rows_out, 54, 0x0f},
    {mapped_rows_out, 55, 0x0f},
    {mapped_rows_out, 58, 0xf4},
    {mapped_rows_out, 59, 0x15},
    {mapped_rows_out, 60, 0x02},
    {mapped_rows_out, 61, 0x12},
    {mapped_rows_out, 62, 0x96},
    {mapped_rows_out, 19, 0x15},
    {mapped_rows_out, 20, 0x02},
    {mapped_rows_out, 21, 0x96},
    {mapped_rows_out, 25, 0x0c},
    {mapped_rows_out, 26, 0x0c},
    {mapped_rows_out, 21, 0x0c},
    {mapped_rows_out, 22, 0x0c},
    {mapped_rows_out, 23, 0x0c},
    {mapped_rows_out, 24, 0x0c},
    {mapped_rows_out, 19, 0x0c},
    {mapped_rows_out, 20, 0x0c},
    {mapped_rows_out, 21, 0x0c},
    {mapped_rows_out, 19, 0x0f},
    {mapped_rows_out, 22, 0xf4},
    {mapped_rows_out, 23, 0x15},
    {mapped_rows_out, 24, 0x02},
    {mapped_rows_out, 21, 0xf4},
    {mapped_rows_out, 22, 0x15},
    {mapped_rows_out, 23, 0x02},
    {mapped_rows_out, 24, 0x12},
    {mapped_rows_out, 25, 0x96},
};
// End of reference cases hgtghxzvjj.

// Reference cases, generated: set tsnqkvrknr, 8 cases. Do not edit by hand.
enum MixedRowsBuffer : int8_t { mixed_rows_out, mixed_rows_pos, mixed_rows_stream, mixed_rows_area, mixed_rows_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MixedRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MixedRowsCase {
    const char* name{};
    MixedRowsRef out_arg{};
    int32_t pitch{};
    MixedRowsRef pos_arg{};
    MixedRowsRef stream_arg{};
    MixedRowsRef area_arg{};
    MixedRowsRef lut_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into mixed_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MixedRowsCase mixed_rows_cases[] = {
    {"literal skip fill and empty row", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 0, 0, 11, 2, 0, 16},
    {"inside literal to inside fill", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 1, 0, 8, 0, 16, 5},
    {"inside skip", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 5, 0, 10, 0, 21, 4},
    {"inside fill", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 8, 0, 11, 0, 25, 3},
    {"skip two rows and trim literal", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 2, 2, 7, 2, 28, 4},
    {"at command boundary", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 3, 2, 9, 2, 32, 5},
    {"empty width", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 4, 0, 3, 0, 37, 0},
    {"empty height", {mixed_rows_out, 0}, 17, {mixed_rows_pos, 0}, {mixed_rows_stream, 0}, {mixed_rows_area, 0}, {mixed_rows_lut, 0}, 2, 1, -7, -8, 1, 1, 8, 0, 37, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MixedRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MixedRowsChange mixed_rows_changes[] = {
    {mixed_rows_out, 19, 0xc0},
    {mixed_rows_out, 20, 0x2a},
    {mixed_rows_out, 21, 0x9e},
    {mixed_rows_out, 22, 0xe9},
    {mixed_rows_out, 26, 0x1b},
    {mixed_rows_out, 27, 0x92},
    {mixed_rows_out, 28, 0x09},
    {mixed_rows_out, 29, 0x80},
    {mixed_rows_out, 53, 0x9b},
    {mixed_rows_out, 54, 0x12},
    {mixed_rows_out, 55, 0x89},
    {mixed_rows_out, 58, 0x63},
    {mixed_rows_out, 59, 0x4b},
    {mixed_rows_out, 60, 0xbf},
    {mixed_rows_out, 61, 0x46},
    {mixed_rows_out, 62, 0x81},
    {mixed_rows_out, 19, 0xb3},
    {mixed_rows_out, 20, 0x27},
    {mixed_rows_out, 21, 0x72},
    {mixed_rows_out, 25, 0xa4},
    {mixed_rows_out, 26, 0x1b},
    {mixed_rows_out, 21, 0xc8},
    {mixed_rows_out, 22, 0x3f},
    {mixed_rows_out, 23, 0xb6},
    {mixed_rows_out, 24, 0x2d},
    {mixed_rows_out, 19, 0xda},
    {mixed_rows_out, 20, 0x51},
    {mixed_rows_out, 21, 0xc8},
    {mixed_rows_out, 19, 0xcd},
    {mixed_rows_out, 22, 0xa7},
    {mixed_rows_out, 23, 0x8f},
    {mixed_rows_out, 24, 0x03},
    {mixed_rows_out, 21, 0x30},
    {mixed_rows_out, 22, 0x18},
    {mixed_rows_out, 23, 0x8c},
    {mixed_rows_out, 24, 0x13},
    {mixed_rows_out, 25, 0x4e},
};
// End of reference cases tsnqkvrknr.

// Reference cases, generated: set jwgjjzvqqj, 8 cases. Do not edit by hand.
enum ShadedRowsBuffer : int8_t { shaded_rows_out, shaded_rows_pos, shaded_rows_stream, shaded_rows_area, shaded_rows_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShadedRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShadedRowsCase {
    const char* name{};
    ShadedRowsRef out_arg{};
    int32_t pitch{};
    ShadedRowsRef pos_arg{};
    ShadedRowsRef stream_arg{};
    ShadedRowsRef area_arg{};
    ShadedRowsRef lut_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into shaded_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ShadedRowsCase shaded_rows_cases[] = {
    {"literal skip fill and empty row", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 0, 0, 11, 2, 0, 16},
    {"inside literal to inside fill", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 1, 0, 8, 0, 16, 5},
    {"inside skip", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 5, 0, 10, 0, 21, 4},
    {"inside fill", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 8, 0, 11, 0, 25, 3},
    {"skip two rows and trim literal", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 2, 2, 7, 2, 28, 4},
    {"at command boundary", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 3, 2, 9, 2, 32, 5},
    {"empty width", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 4, 0, 3, 0, 37, 0},
    {"empty height", {shaded_rows_out, 0}, 17, {shaded_rows_pos, 0}, {shaded_rows_stream, 0}, {shaded_rows_area, 0}, {shaded_rows_lut, 20224}, 2, 1, -7, -8, 1, 1, 8, 0, 37, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShadedRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShadedRowsChange shaded_rows_changes[] = {
    {shaded_rows_out, 19, 0xea},
    {shaded_rows_out, 20, 0x22},
    {shaded_rows_out, 21, 0x84},
    {shaded_rows_out, 22, 0xed},
    {shaded_rows_out, 26, 0x77},
    {shaded_rows_out, 27, 0xcc},
    {shaded_rows_out, 28, 0x21},
    {shaded_rows_out, 29, 0x76},
    {shaded_rows_out, 53, 0x51},
    {shaded_rows_out, 54, 0xa6},
    {shaded_rows_out, 55, 0xfb},
    {shaded_rows_out, 58, 0xff},
    {shaded_rows_out, 59, 0x15},
    {shaded_rows_out, 60, 0x77},
    {shaded_rows_out, 61, 0xdc},
    {shaded_rows_out, 62, 0x35},
    {shaded_rows_out, 19, 0xcd},
    {shaded_rows_out, 20, 0x2f},
    {shaded_rows_out, 21, 0x98},
    {shaded_rows_out, 25, 0x22},
    {shaded_rows_out, 26, 0x77},
    {shaded_rows_out, 21, 0xce},
    {shaded_rows_out, 22, 0x23},
    {shaded_rows_out, 23, 0x78},
    {shaded_rows_out, 24, 0xcd},
    {shaded_rows_out, 19, 0x24},
    {shaded_rows_out, 20, 0x79},
    {shaded_rows_out, 21, 0xce},
    {shaded_rows_out, 19, 0x07},
    {shaded_rows_out, 22, 0x0b},
    {shaded_rows_out, 23, 0x21},
    {shaded_rows_out, 24, 0x83},
    {shaded_rows_out, 21, 0xb6},
    {shaded_rows_out, 22, 0xcc},
    {shaded_rows_out, 23, 0x2e},
    {shaded_rows_out, 24, 0x93},
    {shaded_rows_out, 25, 0xec},
};
// End of reference cases jwgjjzvqqj.

// Reference cases, generated: set zshwwrsjqz, 1 case. Do not edit by hand.
enum OverlapClippedBuffer : int8_t { overlap_clipped_dst, overlap_clipped_src, overlap_clipped_out };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverlapClippedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverlapClippedCase {
    const char* name{};
    OverlapClippedRef dst_arg{};
    OverlapClippedRef src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    OverlapClippedRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    OverlapClippedRef src_pixels{};
    /// Index into overlap_clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OverlapClippedCase overlap_clipped_cases[] = {
    {"one byte forward", {overlap_clipped_dst, 0}, {overlap_clipped_src, 0}, 0, 0, 8, 1, 12, {overlap_clipped_out, 4}, 8, 1, 12, {overlap_clipped_out, 3}, 0, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OverlapClippedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OverlapClippedChange overlap_clipped_changes[] = {
    {overlap_clipped_out, 4, 0x54},
    {overlap_clipped_out, 5, 0x65},
    {overlap_clipped_out, 6, 0x76},
    {overlap_clipped_out, 7, 0x87},
    {overlap_clipped_out, 8, 0x87},
    {overlap_clipped_out, 9, 0xa9},
    {overlap_clipped_out, 10, 0xba},
    {overlap_clipped_out, 11, 0xcb},
};
// End of reference cases zshwwrsjqz.

// Reference cases, generated: set ynhwpgqzht, 6 cases. Do not edit by hand.
enum WidthsClippedBuffer : int8_t { widths_clipped_dst, widths_clipped_src, widths_clipped_out };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WidthsClippedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WidthsClippedCase {
    const char* name{};
    WidthsClippedRef dst_arg{};
    WidthsClippedRef src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    WidthsClippedRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    WidthsClippedRef src_pixels{};
    /// Index into widths_clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr WidthsClippedCase widths_clipped_cases[] = {
    {"unaligned four", {widths_clipped_dst, 0}, {widths_clipped_src, 0}, 0, 0, 4, 2, 12, {widths_clipped_out, 5}, 4, 2, 12, {widths_clipped_out, 4}, 0, 8},
    {"six pixels", {widths_clipped_dst, 0}, {widths_clipped_src, 0}, 0, 0, 6, 2, 12, {widths_clipped_out, 4}, 6, 2, 12, {widths_clipped_out, 3}, 8, 12},
    {"odd width", {widths_clipped_dst, 0}, {widths_clipped_src, 0}, 0, 0, 5, 2, 12, {widths_clipped_out, 4}, 5, 2, 12, {widths_clipped_out, 3}, 20, 10},
    {"two pixels", {widths_clipped_dst, 0}, {widths_clipped_src, 0}, 0, 0, 2, 1, 12, {widths_clipped_out, 6}, 2, 1, 12, {widths_clipped_out, 5}, 30, 2},
    {"four after trim", {widths_clipped_dst, 0}, {widths_clipped_src, 0}, -1, 0, 5, 1, 12, {widths_clipped_out, 4}, 5, 1, 12, {widths_clipped_out, 2}, 32, 4},
    {"aligned first row only", {widths_clipped_dst, 0}, {widths_clipped_src, 0}, 0, 0, 4, 2, 11, {widths_clipped_out, 4}, 4, 2, 11, {widths_clipped_out, 3}, 36, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WidthsClippedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WidthsClippedChange widths_clipped_changes[] = {
    {widths_clipped_out, 5, 0x65},
    {widths_clipped_out, 6, 0x65},
    {widths_clipped_out, 7, 0x65},
    {widths_clipped_out, 8, 0x65},
    {widths_clipped_out, 17, 0x31},
    {widths_clipped_out, 18, 0x31},
    {widths_clipped_out, 19, 0x31},
    {widths_clipped_out, 20, 0x31},
    {widths_clipped_out, 4, 0x54},
    {widths_clipped_out, 5, 0x54},
    {widths_clipped_out, 6, 0x54},
    {widths_clipped_out, 7, 0x54},
    {widths_clipped_out, 8, 0x54},
    {widths_clipped_out, 9, 0x54},
    {widths_clipped_out, 16, 0x20},
    {widths_clipped_out, 17, 0x20},
    {widths_clipped_out, 18, 0x20},
    {widths_clipped_out, 19, 0x20},
    {widths_clipped_out, 20, 0x20},
    {widths_clipped_out, 21, 0x20},
    {widths_clipped_out, 4, 0x54},
    {widths_clipped_out, 5, 0x54},
    {widths_clipped_out, 6, 0x54},
    {widths_clipped_out, 7, 0x54},
    {widths_clipped_out, 8, 0x54},
    {widths_clipped_out, 16, 0x20},
    {widths_clipped_out, 17, 0x20},
    {widths_clipped_out, 18, 0x20},
    {widths_clipped_out, 19, 0x20},
    {widths_clipped_out, 20, 0x20},
    {widths_clipped_out, 6, 0x76},
    {widths_clipped_out, 7, 0x76},
    {widths_clipped_out, 4, 0x54},
    {widths_clipped_out, 5, 0x65},
    {widths_clipped_out, 6, 0x76},
    {widths_clipped_out, 7, 0x87},
    {widths_clipped_out, 4, 0x54},
    {widths_clipped_out, 5, 0x65},
    {widths_clipped_out, 6, 0x76},
    {widths_clipped_out, 7, 0x87},
    {widths_clipped_out, 15, 0x0f},
    {widths_clipped_out, 16, 0x20},
    {widths_clipped_out, 17, 0x31},
    {widths_clipped_out, 18, 0x42},
};
// End of reference cases ynhwpgqzht.

// Reference cases, generated: set wvzgzqzspm, 1 case. Do not edit by hand.
enum OverlapRegionBuffer : int8_t { overlap_region_dst, overlap_region_src, overlap_region_out, overlap_region_area, overlap_region_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverlapRegionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverlapRegionCase {
    const char* name{};
    OverlapRegionRef dst_arg{};
    OverlapRegionRef src_arg{};
    OverlapRegionRef area_arg{};
    OverlapRegionRef pos_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    OverlapRegionRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    OverlapRegionRef src_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    /// Index into overlap_region_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OverlapRegionCase overlap_region_cases[] = {
    {"one byte forward", {overlap_region_dst, 0}, {overlap_region_src, 0}, {overlap_region_area, 0}, {overlap_region_pos, 0}, 8, 1, 12, {overlap_region_out, 4}, 8, 1, 12, {overlap_region_out, 3}, 0, 0, 7, 0, 0, 0, 7, 0, 0, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OverlapRegionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OverlapRegionChange overlap_region_changes[] = {
    {overlap_region_out, 4, 0x54},
    {overlap_region_out, 5, 0x65},
    {overlap_region_out, 6, 0x76},
    {overlap_region_out, 7, 0x87},
    {overlap_region_out, 8, 0x87},
    {overlap_region_out, 9, 0xa9},
    {overlap_region_out, 10, 0xba},
    {overlap_region_out, 11, 0xcb},
};
// End of reference cases wvzgzqzspm.

// Reference cases, generated: set rrmmhmwrym, 5 cases. Do not edit by hand.
enum WidthsRegionBuffer : int8_t { widths_region_dst, widths_region_src, widths_region_out, widths_region_area, widths_region_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WidthsRegionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WidthsRegionCase {
    const char* name{};
    WidthsRegionRef dst_arg{};
    WidthsRegionRef src_arg{};
    WidthsRegionRef area_arg{};
    WidthsRegionRef pos_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    WidthsRegionRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    WidthsRegionRef src_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    /// Index into widths_region_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr WidthsRegionCase widths_region_cases[] = {
    {"unaligned four", {widths_region_dst, 0}, {widths_region_src, 0}, {widths_region_area, 0}, {widths_region_pos, 0}, 4, 2, 12, {widths_region_out, 5}, 4, 2, 12, {widths_region_out, 4}, 0, 0, 3, 1, 0, 0, 3, 1, 0, 8},
    {"six pixels", {widths_region_dst, 0}, {widths_region_src, 0}, {widths_region_area, 0}, {widths_region_pos, 0}, 6, 2, 12, {widths_region_out, 4}, 6, 2, 12, {widths_region_out, 3}, 0, 0, 5, 1, 0, 0, 5, 1, 8, 12},
    {"odd width", {widths_region_dst, 0}, {widths_region_src, 0}, {widths_region_area, 0}, {widths_region_pos, 0}, 5, 2, 12, {widths_region_out, 4}, 5, 2, 12, {widths_region_out, 3}, 0, 0, 4, 1, 0, 0, 4, 1, 20, 10},
    {"two pixels", {widths_region_dst, 0}, {widths_region_src, 0}, {widths_region_area, 0}, {widths_region_pos, 0}, 2, 1, 12, {widths_region_out, 6}, 2, 1, 12, {widths_region_out, 5}, 0, 0, 1, 0, 0, 0, 1, 0, 30, 2},
    {"aligned first row only", {widths_region_dst, 0}, {widths_region_src, 0}, {widths_region_area, 0}, {widths_region_pos, 0}, 4, 2, 11, {widths_region_out, 4}, 4, 2, 11, {widths_region_out, 3}, 0, 0, 3, 1, 0, 0, 3, 1, 32, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WidthsRegionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WidthsRegionChange widths_region_changes[] = {
    {widths_region_out, 5, 0x65},
    {widths_region_out, 6, 0x76},
    {widths_region_out, 7, 0x87},
    {widths_region_out, 8, 0x98},
    {widths_region_out, 17, 0x31},
    {widths_region_out, 18, 0x42},
    {widths_region_out, 19, 0x53},
    {widths_region_out, 20, 0x64},
    {widths_region_out, 4, 0x54},
    {widths_region_out, 5, 0x65},
    {widths_region_out, 6, 0x65},
    {widths_region_out, 7, 0x87},
    {widths_region_out, 8, 0x87},
    {widths_region_out, 9, 0xa9},
    {widths_region_out, 16, 0x20},
    {widths_region_out, 17, 0x31},
    {widths_region_out, 18, 0x31},
    {widths_region_out, 19, 0x53},
    {widths_region_out, 20, 0x53},
    {widths_region_out, 21, 0x75},
    {widths_region_out, 4, 0x54},
    {widths_region_out, 5, 0x54},
    {widths_region_out, 6, 0x54},
    {widths_region_out, 7, 0x54},
    {widths_region_out, 8, 0x54},
    {widths_region_out, 16, 0x20},
    {widths_region_out, 17, 0x20},
    {widths_region_out, 18, 0x20},
    {widths_region_out, 19, 0x20},
    {widths_region_out, 20, 0x20},
    {widths_region_out, 6, 0x76},
    {widths_region_out, 7, 0x87},
    {widths_region_out, 4, 0x54},
    {widths_region_out, 5, 0x65},
    {widths_region_out, 6, 0x76},
    {widths_region_out, 7, 0x87},
    {widths_region_out, 15, 0x0f},
    {widths_region_out, 16, 0x20},
    {widths_region_out, 17, 0x31},
    {widths_region_out, 18, 0x42},
};
// End of reference cases rrmmhmwrym.

// Reference cases, generated: set hkskrqhmwg, 1 case. Do not edit by hand.
enum OverlapTileBuffer : int8_t { overlap_tile_dst, overlap_tile_out };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverlapTileRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverlapTileCase {
    const char* name{};
    OverlapTileRef dst_arg{};
    int32_t x{};
    int32_t y{};
    OverlapTileRef out_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    OverlapTileRef dst_pixels{};
    /// Index into overlap_tile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OverlapTileCase overlap_tile_cases[] = {
    {"first row one byte forward", {overlap_tile_dst, 0}, 0, 0, {overlap_tile_out, 0}, 32, 32, 33, {overlap_tile_out, 1}, 0, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OverlapTileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OverlapTileChange overlap_tile_changes[] = {
    {overlap_tile_out, 1, 0x01},
    {overlap_tile_out, 2, 0x02},
    {overlap_tile_out, 3, 0x03},
    {overlap_tile_out, 4, 0x04},
    {overlap_tile_out, 5, 0x04},
    {overlap_tile_out, 6, 0x06},
    {overlap_tile_out, 7, 0x07},
    {overlap_tile_out, 8, 0x08},
    {overlap_tile_out, 9, 0x08},
};
// End of reference cases hkskrqhmwg.

// Reference cases, generated: set jxxmmyvxps, 1 case. Do not edit by hand.
enum ShortPlainRowsBuffer : int8_t { short_plain_rows_out, short_plain_rows_pos, short_plain_rows_stream, short_plain_rows_area };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShortPlainRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShortPlainRowsCase {
    const char* name{};
    ShortPlainRowsRef out_arg{};
    int32_t pitch{};
    ShortPlainRowsRef pos_arg{};
    ShortPlainRowsRef stream_arg{};
    ShortPlainRowsRef area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into short_plain_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ShortPlainRowsCase short_plain_rows_cases[] = {
    {"literal extends past row length", {short_plain_rows_out, 0}, 17, {short_plain_rows_pos, 0}, {short_plain_rows_stream, 0}, {short_plain_rows_area, 0}, 2, 1, -7, -8, 0, 0, 3, 0, 0, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShortPlainRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShortPlainRowsChange short_plain_rows_changes[] = {
    {short_plain_rows_out, 19, 0x4f},
    {short_plain_rows_out, 20, 0x4e},
    {short_plain_rows_out, 21, 0xff},
    {short_plain_rows_out, 22, 0x23},
};
// End of reference cases jxxmmyvxps.

// Reference cases, generated: set jgphwsrwsv, 1 case. Do not edit by hand.
enum ShortMappedRowsBuffer : int8_t { short_mapped_rows_out, short_mapped_rows_pos, short_mapped_rows_stream, short_mapped_rows_area, short_mapped_rows_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShortMappedRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShortMappedRowsCase {
    const char* name{};
    ShortMappedRowsRef out_arg{};
    int32_t pitch{};
    ShortMappedRowsRef pos_arg{};
    ShortMappedRowsRef stream_arg{};
    ShortMappedRowsRef area_arg{};
    ShortMappedRowsRef lut_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into short_mapped_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ShortMappedRowsCase short_mapped_rows_cases[] = {
    {"literal extends past row length", {short_mapped_rows_out, 0}, 17, {short_mapped_rows_pos, 0}, {short_mapped_rows_stream, 0}, {short_mapped_rows_area, 0}, {short_mapped_rows_lut, 0}, 2, 1, -7, -8, 0, 0, 3, 0, 0, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShortMappedRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShortMappedRowsChange short_mapped_rows_changes[] = {
    {short_mapped_rows_out, 19, 0x12},
    {short_mapped_rows_out, 20, 0x15},
    {short_mapped_rows_out, 21, 0x02},
    {short_mapped_rows_out, 22, 0x96},
};
// End of reference cases jgphwsrwsv.

// Reference cases, generated: set kjtmzhgvmn, 1 case. Do not edit by hand.
enum ShortMixedRowsBuffer : int8_t { short_mixed_rows_out, short_mixed_rows_pos, short_mixed_rows_stream, short_mixed_rows_area, short_mixed_rows_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShortMixedRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShortMixedRowsCase {
    const char* name{};
    ShortMixedRowsRef out_arg{};
    int32_t pitch{};
    ShortMixedRowsRef pos_arg{};
    ShortMixedRowsRef stream_arg{};
    ShortMixedRowsRef area_arg{};
    ShortMixedRowsRef lut_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into short_mixed_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ShortMixedRowsCase short_mixed_rows_cases[] = {
    {"literal extends past row length", {short_mixed_rows_out, 0}, 17, {short_mixed_rows_pos, 0}, {short_mixed_rows_stream, 0}, {short_mixed_rows_area, 0}, {short_mixed_rows_lut, 0}, 2, 1, -7, -8, 0, 0, 3, 0, 0, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShortMixedRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShortMixedRowsChange short_mixed_rows_changes[] = {
    {short_mixed_rows_out, 19, 0xc0},
    {short_mixed_rows_out, 20, 0x2a},
    {short_mixed_rows_out, 21, 0x9e},
    {short_mixed_rows_out, 22, 0xe9},
};
// End of reference cases kjtmzhgvmn.

// Reference cases, generated: set hzmyhhmkkv, 1 case. Do not edit by hand.
enum ShortShadedRowsBuffer : int8_t { short_shaded_rows_out, short_shaded_rows_pos, short_shaded_rows_stream, short_shaded_rows_area, short_shaded_rows_lut };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShortShadedRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShortShadedRowsCase {
    const char* name{};
    ShortShadedRowsRef out_arg{};
    int32_t pitch{};
    ShortShadedRowsRef pos_arg{};
    ShortShadedRowsRef stream_arg{};
    ShortShadedRowsRef area_arg{};
    ShortShadedRowsRef lut_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into short_shaded_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ShortShadedRowsCase short_shaded_rows_cases[] = {
    {"literal extends past row length", {short_shaded_rows_out, 0}, 17, {short_shaded_rows_pos, 0}, {short_shaded_rows_stream, 0}, {short_shaded_rows_area, 0}, {short_shaded_rows_lut, 20224}, 2, 1, -7, -8, 0, 0, 3, 0, 0, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShortShadedRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShortShadedRowsChange short_shaded_rows_changes[] = {
    {short_shaded_rows_out, 19, 0xea},
    {short_shaded_rows_out, 20, 0x22},
    {short_shaded_rows_out, 21, 0x84},
    {short_shaded_rows_out, 22, 0xed},
};
// End of reference cases hzmyhhmkkv.

// Reference cases, generated: set kgtmhqnvgj, 4 cases. Do not edit by hand.
enum PairsBuffer : int8_t { pairs_pos, pairs_stream, pairs_area };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PairsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PairsCase {
    const char* name{};
    PairsRef out_arg{};
    int32_t pitch{};
    PairsRef pos_arg{};
    PairsRef stream_arg{};
    PairsRef area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into pairs_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PairsCase pairs_cases[] = {
    {"odd clipped pairs", {pairs_stream, 0}, 15, {pairs_pos, 0}, {pairs_stream, 0}, {pairs_area, 0}, 4, 0, 12, 0, 0, 0, 4, 0, 0, 5},
    {"inside literal", {pairs_stream, 0}, 15, {pairs_pos, 0}, {pairs_stream, 0}, {pairs_area, 0}, 5, 0, 12, 0, 1, 0, 4, 0, 5, 4},
    {"one pixel", {pairs_stream, 0}, 15, {pairs_pos, 0}, {pairs_stream, 0}, {pairs_area, 0}, 4, 0, 12, 0, 0, 0, 0, 0, 9, 1},
    {"even pairs", {pairs_stream, 0}, 15, {pairs_pos, 0}, {pairs_stream, 0}, {pairs_area, 0}, 4, 0, 12, 0, 0, 0, 3, 0, 10, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PairsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PairsChange pairs_changes[] = {
    {pairs_stream, 4, 0x01},
    {pairs_stream, 5, 0x02},
    {pairs_stream, 6, 0x02},
    {pairs_stream, 7, 0x04},
    {pairs_stream, 8, 0x04},
    {pairs_stream, 5, 0x02},
    {pairs_stream, 6, 0x03},
    {pairs_stream, 7, 0x03},
    {pairs_stream, 8, 0x05},
    {pairs_stream, 4, 0x01},
    {pairs_stream, 4, 0x01},
    {pairs_stream, 5, 0x02},
    {pairs_stream, 6, 0x02},
    {pairs_stream, 7, 0x04},
};
// End of reference cases kgtmhqnvgj.

// Reference cases, generated: set npwqjpmnmt, 11 cases. Do not edit by hand.
enum EdgeRowsBuffer : int8_t { edge_rows_out, edge_rows_pos, edge_rows_stream, edge_rows_area };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EdgeRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EdgeRowsCase {
    const char* name{};
    EdgeRowsRef out_arg{};
    int32_t pitch{};
    EdgeRowsRef pos_arg{};
    EdgeRowsRef stream_arg{};
    EdgeRowsRef area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into edge_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr EdgeRowsCase edge_rows_cases[] = {
    {"length locates next row", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 0, 0, 3, 1, 0, 8},
    {"start second row", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 0, 1, 3, 1, 8, 4},
    {"empty then fill", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 0, 0, 2, 1, 12, 3},
    {"negative column", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, -2, 0, 0, 0, 15, 3},
    {"last of repeat", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 2, 0, 2, 0, 18, 1},
    {"first two repeat", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 0, 0, 1, 0, 19, 2},
    {"last of literal", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 3, 0, 3, 0, 21, 1},
    {"end in skip", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 3, 0, 4, 0, 22, 0},
    {"skip then single", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 3, 0, 3, 0, 22, 1},
    {"zero run and literal", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 0, 0, 0, 0, 23, 1},
    {"exact skip", {edge_rows_out, 0}, 17, {edge_rows_pos, 0}, {edge_rows_stream, 0}, {edge_rows_area, 0}, 2, 1, -7, -8, 0, 0, 2, 0, 24, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EdgeRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EdgeRowsChange edge_rows_changes[] = {
    {edge_rows_out, 19, 0x0d},
    {edge_rows_out, 20, 0x02},
    {edge_rows_out, 21, 0x00},
    {edge_rows_out, 22, 0x0e},
    {edge_rows_out, 36, 0x39},
    {edge_rows_out, 37, 0x39},
    {edge_rows_out, 38, 0x39},
    {edge_rows_out, 39, 0x39},
    {edge_rows_out, 19, 0x39},
    {edge_rows_out, 20, 0x39},
    {edge_rows_out, 21, 0x39},
    {edge_rows_out, 22, 0x39},
    {edge_rows_out, 36, 0x52},
    {edge_rows_out, 37, 0x52},
    {edge_rows_out, 38, 0x52},
    {edge_rows_out, 19, 0x52},
    {edge_rows_out, 20, 0x52},
    {edge_rows_out, 21, 0x52},
    {edge_rows_out, 19, 0x52},
    {edge_rows_out, 19, 0x52},
    {edge_rows_out, 20, 0x52},
    {edge_rows_out, 19, 0x04},
    {edge_rows_out, 19, 0xce},
    {edge_rows_out, 19, 0xab},
};
// End of reference cases npwqjpmnmt.

// Reference cases, generated: set xymqrryrwx, 6 cases. Do not edit by hand.
enum OutsideBuffer : int8_t { outside_dst, outside_src };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OutsideRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OutsideCase {
    const char* name{};
    OutsideRef dst_arg{};
    OutsideRef src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    OutsideRef dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    OutsideRef src_pixels{};
};
inline constexpr OutsideCase outside_cases[] = {
    {"above", {outside_dst, 0}, {outside_src, 0}, 1, -4, 10, 6, 12, {-1, 0}, 8, 4, 10, {-1, 0}},
    {"left", {outside_dst, 0}, {outside_src, 0}, -8, 1, 10, 6, 12, {-1, 0}, 8, 4, 10, {-1, 0}},
    {"right", {outside_dst, 0}, {outside_src, 0}, 10, 2, 10, 6, 12, {-1, 0}, 8, 4, 10, {-1, 0}},
    {"below", {outside_dst, 0}, {outside_src, 0}, 0, 6, 10, 6, 12, {-1, 0}, 8, 4, 10, {-1, 0}},
    {"beyond right", {outside_dst, 0}, {outside_src, 0}, 11, 1, 10, 6, 12, {-1, 0}, 8, 4, 10, {-1, 0}},
    {"beyond top", {outside_dst, 0}, {outside_src, 0}, 1, -6, 10, 6, 12, {-1, 0}, 8, 4, 10, {-1, 0}},
};
// End of reference cases xymqrryrwx.

// clang-format on

/// Converts a case's pixel reference to the surface's reference.
template <typename Ref>
core::PictureReference pixel_reference(Ref ref) {
    if (ref.buffer < 0) {
        return static_cast<core::PictureReference>(ref.offset);
    }
    return Buffers::reference(static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset));
}

/// Locates an argument in the case's buffers.
template <typename Ref>
uint8_t* address(Buffers& b, Ref ref) {
    return resolve_reference(&b, pixel_reference(ref));
}

/// Adds a destination whose colours vary with the pixel position.
void add_pixels(Buffers& b, size_t count) {
    b.add(count, 0);
    auto& pixels = b.bytes.back();
    for (size_t i = 0; i < count; ++i) {
        pixels[i] = static_cast<uint8_t>(17 * i + 33);
    }
}

/// Adds the lookup table following the case's other buffers.
void add_table(Buffers& b, Table table) {
    b.add(table == Table::gray ? 256 : 65536, 0);
    fill_table(b, b.bytes.size() - 1, table);
}

/// Builds the surface a case draws on.
template <typename Case>
core::PictureSurface destination(const Case& c) {
    return {c.dst_width, c.dst_height, c.dst_pitch, pixel_reference(c.dst_pixels)};
}

/// Sets up two surfaces with different pitches and a key on each source row.
template <typename Case>
Buffers surfaces(const Case& c) {
    Buffers b;
    b.add(sizeof(core::PictureSurface), 0);
    b.add(sizeof(core::PictureSurface), 0);
    add_pixels(b, 96);
    b.add(60, 0);
    b.put_hex(
        3,
        0,
        "50ff234e4f0051acaabb"
        "fe23504f4eff2355ccdd"
        "2352230051cb4f4eeeff"
        "12554f4e237aff239988"
    );
    write_record(b, 0, destination(c));
    const core::PictureSurface src{
        c.src_width, c.src_height, c.src_pitch, pixel_reference(c.src_pixels)
    };
    write_record(b, 1, src);
    return b;
}

/// Adds the inclusive source rectangle and the destination point.
template <typename Case>
void add_rects(Buffers& b, const Case& c) {
    b.add(sizeof(core::PictureRect), 0);
    b.add(sizeof(core::PictureRect), 0);
    write_record(
        b,
        static_cast<size_t>(c.area_arg.buffer),
        core::PictureRect{c.area_x1, c.area_y1, c.area_x2, c.area_y2}
    );
    write_record(
        b,
        static_cast<size_t>(c.pos_arg.buffer),
        core::PictureRect{c.pos_x1, c.pos_y1, c.pos_x2, c.pos_y2}
    );
}

/// Sets up a source region, optionally with a table.
template <typename Case>
Buffers region_buffers(const Case& c) {
    Buffers b = surfaces(c);
    add_rects(b, c);
    if constexpr (std::is_same_v<Case, MixRegionCase>) {
        add_table(b, Table::alpha);
    } else if constexpr (std::is_same_v<Case, MaskRegionCase>) {
        add_table(b, Table::gray);
    } else if constexpr (std::is_same_v<Case, ShadeRegionCase>) {
        add_table(b, Table::light);
    }
    return b;
}

/// A picture wholly outside the destination needs no pixel storage on either surface.
void check_outside() {
    core::PictureAccess access{};
    access.resolve = [](void*, core::PictureReference ref) -> uint8_t* {
        OA_CHECK(ref != 0);
        return nullptr;
    };
    for (const auto& c : outside_cases) {
        auto dst = destination(c);
        const core::PictureSurface src{
            c.src_width, c.src_height, c.src_pitch, pixel_reference(c.src_pixels)
        };
        core::render_copy_rect_clipped(access, dst, src, c.x, c.y);
    }
}

/// Checks clipped and unclipped copies with and without a colour key.
void check_copies() {
    check_cases(
        "clipped",
        clipped_cases,
        clipped_changes,
        surfaces<ClippedCase>,
        [](Buffers& b, const ClippedCase& c) {
            core::render_copy_rect_clipped(
                access_for(b),
                b.record<core::PictureSurface>(clipped_dst),
                b.record<core::PictureSurface>(clipped_src),
                c.x,
                c.y
            );
        }
    );
    check_cases(
        "keyed",
        keyed_cases,
        keyed_changes,
        surfaces<KeyedCase>,
        [](Buffers& b, const KeyedCase& c) {
            core::render_copy_rect_keyed(
                access_for(b),
                b.record<core::PictureSurface>(keyed_dst),
                b.record<core::PictureSurface>(keyed_src),
                c.x,
                c.y,
                c.key
            );
        }
    );
    check_cases(
        "region",
        region_cases,
        region_changes,
        region_buffers<RegionCase>,
        [](Buffers& b, const RegionCase&) {
            core::render_copy_rect_region(
                access_for(b),
                b.record<core::PictureSurface>(region_dst),
                b.record<core::PictureSurface>(region_src),
                b.record<core::PictureRect>(region_area),
                b.record<core::PictureRect>(region_pos)
            );
        }
    );
    check_cases(
        "keyed region",
        key_region_cases,
        key_region_changes,
        region_buffers<KeyRegionCase>,
        [](Buffers& b, const KeyRegionCase& c) {
            core::gui_blit_color_keyed_rect(
                access_for(b),
                b.record<core::PictureSurface>(key_region_dst),
                b.record<core::PictureSurface>(key_region_src),
                b.record<core::PictureRect>(key_region_area),
                b.record<core::PictureRect>(key_region_pos),
                c.key
            );
        }
    );
}

/// Checks that masks, blends and light ramps index different table entries.
void check_tables() {
    check_cases(
        "blend",
        mix_region_cases,
        mix_region_changes,
        region_buffers<MixRegionCase>,
        [](Buffers& b, const MixRegionCase& c) {
            core::render_copy_rect_region_lut(
                access_for(b),
                b.record<core::PictureSurface>(mix_region_dst),
                b.record<core::PictureSurface>(mix_region_src),
                b.record<core::PictureRect>(mix_region_area),
                b.record<core::PictureRect>(mix_region_pos),
                c.key,
                address(b, c.lut_arg)
            );
        }
    );
    check_cases(
        "mask",
        mask_region_cases,
        mask_region_changes,
        region_buffers<MaskRegionCase>,
        [](Buffers& b, const MaskRegionCase& c) {
            core::render_process_block_ac464(
                access_for(b),
                b.record<core::PictureSurface>(mask_region_dst),
                b.record<core::PictureSurface>(mask_region_src),
                b.record<core::PictureRect>(mask_region_area),
                b.record<core::PictureRect>(mask_region_pos),
                c.key,
                address(b, c.lut_arg)
            );
        }
    );
    check_cases(
        "shade",
        shade_region_cases,
        shade_region_changes,
        region_buffers<ShadeRegionCase>,
        [](Buffers& b, const ShadeRegionCase& c) {
            core::render_process_block_ac7d2(
                access_for(b),
                b.record<core::PictureSurface>(shade_region_dst),
                b.record<core::PictureSurface>(shade_region_src),
                b.record<core::PictureRect>(shade_region_area),
                b.record<core::PictureRect>(shade_region_pos),
                c.key,
                address(b, c.lut_arg)
            );
        }
    );
}

/// Marks both edges and a moving column on each tile row.
Buffers tile_buffers(const TileCase& c) {
    Buffers b;
    b.add(sizeof(core::PictureSurface), 0);
    b.add(1440, 0);
    b.add(1024, 0);
    write_record(b, tile_dst, destination(c));
    for (uint32_t y = 0; y < 32; ++y) {
        b.put8(tile_input, 32 * y, y + 1);
        b.put8(tile_input, 32 * y + 31, 255 - y);
        b.put8(tile_input, 32 * y + (y * 7) % 32, 111 + y);
    }
    return b;
}

/// Checks every row and the margins of a tile drawn at a nonzero position.
void check_tile() {
    check_cases("tile", tile_cases, tile_changes, tile_buffers, [](Buffers& b, const TileCase& c) {
        core::render_copy_tile_block(
            access_for(b),
            b.record<core::PictureSurface>(tile_dst),
            c.x,
            c.y,
            address(b, c.input_arg)
        );
    });
}

/// Builds two views of the same pixels, with the destination one byte ahead.
template <typename Case>
Buffers overlap_buffers(const Case& c) {
    Buffers b;
    b.add(sizeof(core::PictureSurface), 0);
    b.add(sizeof(core::PictureSurface), 0);
    add_pixels(b, 32);
    write_record(b, 0, destination(c));
    write_record(
        b,
        1,
        core::PictureSurface{c.src_width, c.src_height, c.src_pitch, pixel_reference(c.src_pixels)}
    );
    if constexpr (requires { c.area_arg; }) {
        add_rects(b, c);
    }
    return b;
}

template <typename Case, size_t N, typename Change>
void check_overlap(const char* name, const Case (&cases)[N], const Change* changes) {
    check_cases(name, cases, changes, overlap_buffers<Case>, [](Buffers& b, const Case& c) {
        auto& dst = b.record<core::PictureSurface>(0);
        const auto& src = b.record<core::PictureSurface>(1);
        if constexpr (requires { c.area_arg; }) {
            core::render_copy_rect_region(
                access_for(b),
                dst,
                src,
                b.record<core::PictureRect>(static_cast<size_t>(c.area_arg.buffer)),
                b.record<core::PictureRect>(static_cast<size_t>(c.pos_arg.buffer))
            );
        } else {
            core::render_copy_rect_clipped(access_for(b), dst, src, c.x, c.y);
        }
    });
}

void check_overlaps() {
    check_overlap("clipped overlap", overlap_clipped_cases, overlap_clipped_changes);
    check_overlap("clipped widths", widths_clipped_cases, widths_clipped_changes);
    check_overlap("region overlap", overlap_region_cases, overlap_region_changes);
    check_overlap("region widths", widths_region_cases, widths_region_changes);
    check_cases(
        "tile overlap",
        overlap_tile_cases,
        overlap_tile_changes,
        [](const OverlapTileCase& c) {
            Buffers b;
            b.add(sizeof(core::PictureSurface), 0);
            b.add(1100, 0);
            b.put_hex(overlap_tile_out, 0, "0102030405060708");
            write_record(b, overlap_tile_dst, destination(c));
            return b;
        },
        [](Buffers& b, const OverlapTileCase& c) {
            core::render_copy_tile_block(
                access_for(b),
                b.record<core::PictureSurface>(overlap_tile_dst),
                c.x,
                c.y,
                address(b, c.out_arg)
            );
        }
    );
}

/// The streams for cases that vary the commands as well as the clip.
constexpr std::string_view edge_streams[] = {
    "02000c0d02000e390000", // length locates next row
    "02000c0d02000e390000", // start second row
    "000002000a520000",     // empty then fill
    "02000a520000",         // negative column
    "02000a520000",         // last of repeat
    "02000a520000",         // first two repeat
    "05000c010203040000",   // last of literal
    "01000b0000",           // end in skip
    "03000700ce0000",       // skip then single
    "03000100ab0000",       // zero run and literal
    "0100070000",           // exact skip
};

/// Builds a row draw, including draws onto the literal bytes themselves.
template <typename Case>
Buffers row_buffers(const Case& c) {
    Buffers b;
    if constexpr (!std::is_same_v<Case, PairsCase>) {
        add_pixels(b, 112);
    }
    b.add(sizeof(core::PictureRect), 0);
    b.add(27, 0);
    b.add(sizeof(core::PictureRect), 0);
    const auto stream = static_cast<size_t>(c.stream_arg.buffer);
    if constexpr (std::is_same_v<Case, PairsCase>) {
        b.put_hex(stream, 0, "06001001020304050000");
    } else if constexpr (std::is_same_v<Case, EdgeRowsCase>) {
        b.put_hex(stream, 0, edge_streams[&c - edge_rows_cases]);
    } else {
        b.put_hex(
            stream,
            0,
            "09000c4f4eff23070e5103"
            "0000"
            "0a000a500510594eff4f2307"
            "0000"
        );
        if constexpr (
            std::is_same_v<Case, ShortPlainRowsCase> || std::is_same_v<Case, ShortMappedRowsCase> ||
            std::is_same_v<Case, ShortMixedRowsCase> || std::is_same_v<Case, ShortShadedRowsCase>
        ) {
            b.put16(stream, 0, 2);
        }
    }
    write_record(
        b,
        static_cast<size_t>(c.pos_arg.buffer),
        core::PictureRect{c.pos_x1, c.pos_y1, c.pos_x2, c.pos_y2}
    );
    write_record(
        b,
        static_cast<size_t>(c.area_arg.buffer),
        core::PictureRect{c.area_x1, c.area_y1, c.area_x2, c.area_y2}
    );
    if constexpr (
        std::is_same_v<Case, MappedRowsCase> || std::is_same_v<Case, ShortMappedRowsCase>
    ) {
        add_table(b, Table::gray);
    } else if constexpr (
        std::is_same_v<Case, MixedRowsCase> || std::is_same_v<Case, ShortMixedRowsCase>
    ) {
        add_table(b, Table::alpha);
    } else if constexpr (
        std::is_same_v<Case, ShadedRowsCase> || std::is_same_v<Case, ShortShadedRowsCase>
    ) {
        add_table(b, Table::light);
    }
    return b;
}

template <typename Case, typename Draw>
bool decode(Buffers& b, const Case& c, Draw draw) {
    auto* out = address(b, c.out_arg);
    const auto& pos = b.record<core::PictureRect>(static_cast<size_t>(c.pos_arg.buffer));
    const auto& area = b.record<core::PictureRect>(static_cast<size_t>(c.area_arg.buffer));
    const auto& stream = b.bytes[static_cast<size_t>(c.stream_arg.buffer)];
    if constexpr (requires { c.lut_arg; }) {
        return draw(out, c.pitch, pos, stream, area, address(b, c.lut_arg));
    } else {
        return draw(out, c.pitch, pos, stream, area);
    }
}

/// Checks the bytes of every draw, including literals that cross a row length.
template <typename Case, size_t N, typename Change, typename Draw>
void check_rows(const char* name, const Case (&cases)[N], const Change* changes, Draw draw) {
    check_cases(name, cases, changes, row_buffers<Case>, [draw](Buffers& b, const Case& c) {
        OA_CHECK(decode(b, c, draw));
    });
}

/// The fourth literal is the last byte required, regardless of the row length.
template <typename Case, typename Change, typename Draw>
void check_storage(const Case& c, const Change* changes, Draw draw) {
    auto b = row_buffers(c);
    auto& bytes = b.bytes[static_cast<size_t>(c.stream_arg.buffer)];
    bytes.resize(7);
    const Buffers before = b;
    OA_CHECK(decode(b, c, draw));
    OA_CHECK(matches(before, b, changes, c.first_change, c.change_count));
    while (!bytes.empty()) {
        bytes.pop_back();
        OA_CHECK(!decode(b, c, draw));
    }
}

void check_stream_bounds() {
    const core::PictureRect pos{};
    uint8_t out{};
    const uint8_t fill[] = {1, 0, 2};
    const uint8_t skip[] = {1, 0, 3};
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, fill, pos));
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, skip, {0, 0, 1, 0}));
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, skip, {0, -1, 0, 0}));
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, skip, {0, 1, 0, 1}));
    check_storage(
        short_plain_rows_cases[0], short_plain_rows_changes, core::gui_blit_encoded_row_data
    );
    check_storage(
        short_mapped_rows_cases[0], short_mapped_rows_changes, core::render_expand_row_table
    );
    check_storage(
        short_mixed_rows_cases[0], short_mixed_rows_changes, core::render_expand_row_runs
    );
    check_storage(
        short_shaded_rows_cases[0], short_shaded_rows_changes, core::render_process_block_ac65f
    );
}

} // namespace

// Reference cases, generated: set wmmynrzvmz, 8 cases. Do not edit by hand.
enum ClipLineBuffer : int8_t { clip_line_dst, clip_line_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClipLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClipLineCase {
    const char* name{};
    ClipLineRef dst_arg{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    ClipLineRef dst_pixels{};
    int32_t result{};
};

inline constexpr ClipLineCase clip_line_cases[] = {
    {"left to bottom", {clip_line_dst, 0}, -2, 2, 6, 10, 8, 6, 12, {clip_line_out, 0}, 2},
    {"outside", {clip_line_dst, 0}, 10, 0, 9, 3, 8, 6, 12, {clip_line_out, 0}, 0},
    {"shallow", {clip_line_dst, 0}, 1, 1, 7, 4, 8, 6, 12, {clip_line_out, 0}, 1},
    {"steep", {clip_line_dst, 0}, 7, 0, 5, 5, 8, 6, 12, {clip_line_out, 0}, 1},
    {"vertical", {clip_line_dst, 0}, 3, 4, 3, 1, 8, 6, 12, {clip_line_out, 0}, 1},
    {"horizontal", {clip_line_dst, 0}, 6, 3, 2, 3, 8, 6, 12, {clip_line_out, 0}, 1},
    {"both left reversed", {clip_line_dst, 0}, -1, 1, -5, 3, 8, 6, 12, {clip_line_out, 0}, 0},
    {"start on right edge", {clip_line_dst, 0}, 8, 1, 9, 3, 8, 6, 12, {clip_line_out, 0}, 0},
};
// End of reference cases wmmynrzvmz.

// Reference cases, generated: set thwvyjhxsn, 11 cases. Do not edit by hand.
enum ClipSegmentBuffer : int8_t { clip_segment_extent, clip_segment_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClipSegmentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClipSegmentCase {
    const char* name{};
    ClipSegmentRef area_arg{};
    ClipSegmentRef esi{};
    uint16_t extent_width{};
    uint16_t extent_height{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into clip_segment_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClipSegmentCase clip_segment_cases[] = {
    {"left to bottom",
     {clip_segment_area, 0},
     {clip_segment_extent, 0},
     8u,
     6u,
     -2,
     2,
     6,
     10,
     2,
     0,
     7},
    {"outside", {clip_segment_area, 0}, {clip_segment_extent, 0}, 8u, 6u, 10, 0, 9, 3, 0, 7, 0},
    {"shallow", {clip_segment_area, 0}, {clip_segment_extent, 0}, 8u, 6u, 1, 1, 7, 4, 1, 7, 0},
    {"steep", {clip_segment_area, 0}, {clip_segment_extent, 0}, 8u, 6u, 7, 0, 5, 5, 1, 7, 0},
    {"vertical", {clip_segment_area, 0}, {clip_segment_extent, 0}, 8u, 6u, 3, 4, 3, 1, 1, 7, 0},
    {"horizontal", {clip_segment_area, 0}, {clip_segment_extent, 0}, 8u, 6u, 6, 3, 2, 3, 1, 7, 0},
    {"low word negative",
     {clip_segment_area, 0},
     {clip_segment_extent, 0},
     8u,
     6u,
     0,
     1,
     1,
     32768,
     0,
     7,
     0},
    {"right to left clips",
     {clip_segment_area, 0},
     {clip_segment_extent, 0},
     8u,
     6u,
     10,
     1,
     2,
     3,
     1,
     7,
     1},
    {"end on left edge from below",
     {clip_segment_area, 0},
     {clip_segment_extent, 0},
     8u,
     6u,
     2,
     9,
     0,
     1,
     1,
     8,
     2},
    {"both above reversed",
     {clip_segment_area, 0},
     {clip_segment_extent, 0},
     8u,
     6u,
     1,
     -2,
     3,
     -4,
     0,
     10,
     0},
    {"vertical to bottom edge",
     {clip_segment_area, 0},
     {clip_segment_extent, 0},
     8u,
     6u,
     0,
     1,
     0,
     9,
     2,
     10,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClipSegmentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClipSegmentChange clip_segment_changes[] = {
    {clip_segment_area, 0, 0x00},
    {clip_segment_area, 1, 0x00},
    {clip_segment_area, 2, 0x00},
    {clip_segment_area, 3, 0x00},
    {clip_segment_area, 4, 0x04},
    {clip_segment_area, 8, 0x01},
    {clip_segment_area, 12, 0x05},
    {clip_segment_area, 0, 0x07},
    {clip_segment_area, 0, 0x01},
    {clip_segment_area, 4, 0x05},
    {clip_segment_area, 12, 0x05},
};
// End of reference cases thwvyjhxsn.

// Reference cases, generated: set jktzqvwwvn, 6 cases. Do not edit by hand.
enum FillLineBuffer : int8_t { fill_line_dst, fill_line_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillLineCase {
    const char* name{};
    FillLineRef dst_arg{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    uint8_t ink{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    FillLineRef dst_pixels{};
    /// Index into fill_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FillLineCase fill_line_cases[] = {
    {"left to bottom", {fill_line_dst, 0}, -2, 2, 6, 10, 182u, 8, 6, 12, {fill_line_out, 0}, 0, 2},
    {"outside", {fill_line_dst, 0}, 10, 0, 9, 3, 182u, 8, 6, 12, {fill_line_out, 0}, 2, 0},
    {"shallow", {fill_line_dst, 0}, 1, 1, 7, 4, 182u, 8, 6, 12, {fill_line_out, 0}, 2, 7},
    {"steep", {fill_line_dst, 0}, 7, 0, 5, 5, 182u, 8, 6, 12, {fill_line_out, 0}, 9, 6},
    {"vertical", {fill_line_dst, 0}, 3, 4, 3, 1, 182u, 8, 6, 12, {fill_line_out, 0}, 15, 4},
    {"horizontal", {fill_line_dst, 0}, 6, 3, 2, 3, 182u, 8, 6, 12, {fill_line_out, 0}, 19, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillLineChange fill_line_changes[] = {
    {fill_line_out, 48, 0xb6}, {fill_line_out, 61, 0xb6}, {fill_line_out, 13, 0xb6},
    {fill_line_out, 26, 0xb6}, {fill_line_out, 27, 0xb6}, {fill_line_out, 40, 0xb6},
    {fill_line_out, 41, 0xb6}, {fill_line_out, 54, 0xb6}, {fill_line_out, 55, 0xb6},
    {fill_line_out, 7, 0xb6},  {fill_line_out, 19, 0xb6}, {fill_line_out, 30, 0xb6},
    {fill_line_out, 42, 0xb6}, {fill_line_out, 53, 0xb6}, {fill_line_out, 65, 0xb6},
    {fill_line_out, 15, 0xb6}, {fill_line_out, 27, 0xb6}, {fill_line_out, 39, 0xb6},
    {fill_line_out, 51, 0xb6}, {fill_line_out, 38, 0xb6}, {fill_line_out, 39, 0xb6},
    {fill_line_out, 40, 0xb6}, {fill_line_out, 41, 0xb6}, {fill_line_out, 42, 0xb6},
};
// End of reference cases jktzqvwwvn.

// Reference cases, generated: set hkwnpmjwxx, 4 cases. Do not edit by hand.
enum FillRectBuffer : int8_t { fill_rect_dst, fill_rect_out, fill_rect_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillRectCase {
    const char* name{};
    FillRectRef dst_arg{};
    FillRectRef area_arg{};
    uint8_t ink{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    FillRectRef dst_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into fill_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FillRectCase fill_rect_cases[] = {
    {"unaligned",
     {fill_rect_dst, 0},
     {fill_rect_area, 0},
     182u,
     8,
     6,
     12,
     {fill_rect_out, 0},
     1,
     2,
     5,
     4,
     0,
     15},
    {"aligned",
     {fill_rect_dst, 0},
     {fill_rect_area, 0},
     182u,
     8,
     6,
     12,
     {fill_rect_out, 0},
     0,
     1,
     7,
     2,
     15,
     16},
    {"inverted",
     {fill_rect_dst, 0},
     {fill_rect_area, 0},
     182u,
     8,
     6,
     12,
     {fill_rect_out, 0},
     2,
     4,
     5,
     1,
     31,
     4},
    {"single column",
     {fill_rect_dst, 0},
     {fill_rect_area, 0},
     182u,
     8,
     6,
     12,
     {fill_rect_out, 0},
     2,
     1,
     2,
     3,
     35,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillRectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillRectChange fill_rect_changes[] = {
    {fill_rect_out, 25, 0xb6}, {fill_rect_out, 26, 0xb6}, {fill_rect_out, 27, 0xb6},
    {fill_rect_out, 28, 0xb6}, {fill_rect_out, 29, 0xb6}, {fill_rect_out, 37, 0xb6},
    {fill_rect_out, 38, 0xb6}, {fill_rect_out, 39, 0xb6}, {fill_rect_out, 40, 0xb6},
    {fill_rect_out, 41, 0xb6}, {fill_rect_out, 49, 0xb6}, {fill_rect_out, 50, 0xb6},
    {fill_rect_out, 51, 0xb6}, {fill_rect_out, 52, 0xb6}, {fill_rect_out, 53, 0xb6},
    {fill_rect_out, 12, 0xb6}, {fill_rect_out, 13, 0xb6}, {fill_rect_out, 14, 0xb6},
    {fill_rect_out, 15, 0xb6}, {fill_rect_out, 16, 0xb6}, {fill_rect_out, 17, 0xb6},
    {fill_rect_out, 18, 0xb6}, {fill_rect_out, 19, 0xb6}, {fill_rect_out, 24, 0xb6},
    {fill_rect_out, 25, 0xb6}, {fill_rect_out, 26, 0xb6}, {fill_rect_out, 27, 0xb6},
    {fill_rect_out, 28, 0xb6}, {fill_rect_out, 29, 0xb6}, {fill_rect_out, 30, 0xb6},
    {fill_rect_out, 31, 0xb6}, {fill_rect_out, 50, 0xb6}, {fill_rect_out, 51, 0xb6},
    {fill_rect_out, 52, 0xb6}, {fill_rect_out, 53, 0xb6}, {fill_rect_out, 14, 0xb6},
    {fill_rect_out, 26, 0xb6}, {fill_rect_out, 38, 0xb6},
};
// End of reference cases hkwnpmjwxx.

// Reference cases, generated: set wsnwtqnhzh, 4 cases. Do not edit by hand.
enum XorLineBuffer : int8_t { xor_line_bitmap, xor_line_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct XorLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct XorLineCase {
    const char* name{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    uint8_t ink{};
    XorLineRef edi{};
    uint16_t bitmap_pitch{};
    XorLineRef bitmap_pixels{};
    /// Index into xor_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into xor_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr XorLineCase xor_line_cases[] = {
    {"shallow", 1, 1, 7, 4, 182u, {xor_line_bitmap, 0}, 12u, {xor_line_out, 0}, 0, 7, 0, 1},
    {"steep", 7, 0, 5, 5, 182u, {xor_line_bitmap, 0}, 12u, {xor_line_out, 0}, 7, 6, 1, 1},
    {"vertical", 3, 4, 3, 1, 182u, {xor_line_bitmap, 0}, 12u, {xor_line_out, 0}, 13, 4, 2, 1},
    {"horizontal", 6, 3, 2, 3, 182u, {xor_line_bitmap, 0}, 12u, {xor_line_out, 0}, 17, 5, 3, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct XorLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr XorLineChange xor_line_changes[] = {
    {xor_line_out, 13, 0x48}, {xor_line_out, 26, 0x6d}, {xor_line_out, 27, 0x5a},
    {xor_line_out, 40, 0x7f}, {xor_line_out, 41, 0x6c}, {xor_line_out, 54, 0x01},
    {xor_line_out, 55, 0x7e}, {xor_line_out, 7, 0x2e},  {xor_line_out, 19, 0xd2},
    {xor_line_out, 30, 0xa9}, {xor_line_out, 42, 0x5d}, {xor_line_out, 53, 0x10},
    {xor_line_out, 65, 0xc4}, {xor_line_out, 15, 0x96}, {xor_line_out, 27, 0x5a},
    {xor_line_out, 39, 0x0e}, {xor_line_out, 51, 0x32}, {xor_line_out, 38, 0x11},
    {xor_line_out, 39, 0x0e}, {xor_line_out, 40, 0x7f}, {xor_line_out, 41, 0x6c},
    {xor_line_out, 42, 0x5d},
};

enum XorLineCalled : uint8_t { xor_line_calls_clip };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct XorLineCall {
    XorLineCalled called{};
    uint8_t argument_count{};
    XorLineRef arguments[4]{};
    XorLineRef result{};
};

inline constexpr XorLineCall xor_line_calls[] = {
    {xor_line_calls_clip, 4, {{-1, 1}, {-1, 1}, {-1, 7}, {-1, 4}}, {-1, 1}},
    {xor_line_calls_clip, 4, {{-1, 7}, {-1, 0}, {-1, 5}, {-1, 5}}, {-1, 1}},
    {xor_line_calls_clip, 4, {{-1, 3}, {-1, 4}, {-1, 3}, {-1, 1}}, {-1, 1}},
    {xor_line_calls_clip, 4, {{-1, 6}, {-1, 3}, {-1, 2}, {-1, 3}}, {-1, 1}},
};
// End of reference cases wsnwtqnhzh.

// Reference cases, generated: set njygztpxnk, 3 cases. Do not edit by hand.
enum XorRectBuffer : int8_t { xor_rect_bitmap, xor_rect_out, xor_rect_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct XorRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct XorRectCase {
    const char* name{};
    XorRectRef bitmap_arg{};
    XorRectRef area_arg{};
    uint8_t ink{};
    uint16_t bitmap_pitch{};
    XorRectRef bitmap_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into xor_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr XorRectCase xor_rect_cases[] = {
    {"unaligned",
     {xor_rect_bitmap, 0},
     {xor_rect_area, 0},
     182u,
     12u,
     {xor_rect_out, 0},
     1,
     2,
     5,
     4,
     0,
     15},
    {"aligned",
     {xor_rect_bitmap, 0},
     {xor_rect_area, 0},
     182u,
     12u,
     {xor_rect_out, 0},
     0,
     1,
     7,
     2,
     15,
     16},
    {"inverted",
     {xor_rect_bitmap, 0},
     {xor_rect_area, 0},
     182u,
     12u,
     {xor_rect_out, 0},
     2,
     4,
     5,
     1,
     31,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct XorRectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr XorRectChange xor_rect_changes[] = {
    {xor_rect_out, 25, 0x7c}, {xor_rect_out, 26, 0x6d}, {xor_rect_out, 27, 0x5a},
    {xor_rect_out, 28, 0x4b}, {xor_rect_out, 29, 0xb8}, {xor_rect_out, 37, 0x20},
    {xor_rect_out, 38, 0x11}, {xor_rect_out, 39, 0x0e}, {xor_rect_out, 40, 0x7f},
    {xor_rect_out, 41, 0x6c}, {xor_rect_out, 49, 0xd4}, {xor_rect_out, 50, 0xc5},
    {xor_rect_out, 51, 0x32}, {xor_rect_out, 52, 0x23}, {xor_rect_out, 53, 0x10},
    {xor_rect_out, 12, 0x5b}, {xor_rect_out, 13, 0x48}, {xor_rect_out, 14, 0xb9},
    {xor_rect_out, 15, 0x96}, {xor_rect_out, 16, 0x87}, {xor_rect_out, 17, 0xf4},
    {xor_rect_out, 18, 0xe5}, {xor_rect_out, 19, 0xd2}, {xor_rect_out, 24, 0x0f},
    {xor_rect_out, 25, 0x7c}, {xor_rect_out, 26, 0x6d}, {xor_rect_out, 27, 0x5a},
    {xor_rect_out, 28, 0x4b}, {xor_rect_out, 29, 0xb8}, {xor_rect_out, 30, 0xa9},
    {xor_rect_out, 31, 0x86}, {xor_rect_out, 50, 0xc5}, {xor_rect_out, 51, 0x32},
    {xor_rect_out, 52, 0x23}, {xor_rect_out, 53, 0x10},
};
// End of reference cases njygztpxnk.

// Reference cases, generated: set zqrtmyqrvx, 1 case. Do not edit by hand.
enum OutlineBuffer : int8_t { outline_dst, outline_out, outline_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OutlineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OutlineCase {
    const char* name{};
    OutlineRef dst_arg{};
    OutlineRef area_arg{};
    uint8_t ink{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    OutlineRef dst_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into outline_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OutlineCase outline_cases[] = {
    {"four edges",
     {outline_dst, 0},
     {outline_area, 0},
     182u,
     8,
     6,
     12,
     {outline_out, 0},
     2,
     1,
     6,
     5,
     0,
     4},
};

enum OutlineCalled : uint8_t { outline_calls_edge };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OutlineCall {
    OutlineCalled called{};
    uint8_t argument_count{};
    OutlineRef arguments[6]{};
    OutlineRef result{};
};

inline constexpr OutlineCall outline_calls[] = {
    {outline_calls_edge,
     6,
     {{outline_dst, 0}, {-1, 2}, {-1, 1}, {-1, 6}, {-1, 1}, {-1, 182}},
     {-1, 0}},
    {outline_calls_edge,
     6,
     {{outline_dst, 0}, {-1, 2}, {-1, 5}, {-1, 6}, {-1, 5}, {-1, 182}},
     {-1, 0}},
    {outline_calls_edge,
     6,
     {{outline_dst, 0}, {-1, 2}, {-1, 1}, {-1, 2}, {-1, 5}, {-1, 182}},
     {-1, 0}},
    {outline_calls_edge,
     6,
     {{outline_dst, 0}, {-1, 6}, {-1, 1}, {-1, 6}, {-1, 5}, {-1, 182}},
     {-1, 0}},
};
// End of reference cases zqrtmyqrvx.

// Reference cases, generated: set ptrprpnyqr, 1 case. Do not edit by hand.
enum XorOutlineBuffer : int8_t { xor_outline_bitmap, xor_outline_out, xor_outline_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct XorOutlineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct XorOutlineCase {
    const char* name{};
    XorOutlineRef area_arg{};
    uint8_t ink{};
    XorOutlineRef edi{};
    uint16_t bitmap_pitch{};
    XorOutlineRef bitmap_pixels{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into xor_outline_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr XorOutlineCase xor_outline_cases[] = {
    {"corners once",
     {xor_outline_area, 0},
     182u,
     {xor_outline_bitmap, 0},
     12u,
     {xor_outline_out, 0},
     1,
     1,
     6,
     4,
     0,
     4},
};

enum XorOutlineCalled : uint8_t { xor_outline_calls_edge };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct XorOutlineCall {
    XorOutlineCalled called{};
    uint8_t argument_count{};
    XorOutlineRef arguments[5]{};
    XorOutlineRef result{};
};

inline constexpr XorOutlineCall xor_outline_calls[] = {
    {xor_outline_calls_edge, 5, {{-1, 1}, {-1, 1}, {-1, 6}, {-1, 1}, {-1, 182}}, {-1, 0}},
    {xor_outline_calls_edge, 5, {{-1, 1}, {-1, 4}, {-1, 6}, {-1, 4}, {-1, 182}}, {-1, 0}},
    {xor_outline_calls_edge, 5, {{-1, 1}, {-1, 2}, {-1, 1}, {-1, 3}, {-1, 182}}, {-1, 0}},
    {xor_outline_calls_edge, 5, {{-1, 6}, {-1, 2}, {-1, 6}, {-1, 3}, {-1, 182}}, {-1, 0}},
};
// End of reference cases ptrprpnyqr.

// Reference cases, generated: set ppkppptgrs, 7 cases. Do not edit by hand.
enum RemapLineBuffer : int8_t { remap_line_dst, remap_line_out, remap_line_lut };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemapLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RemapLineCase {
    const char* name{};
    RemapLineRef dst_arg{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    int32_t level{};
    RemapLineRef lut_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    RemapLineRef dst_pixels{};
    /// Index into remap_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RemapLineCase remap_line_cases[] = {
    {"shallow",
     {remap_line_dst, 0},
     1,
     1,
     7,
     4,
     2,
     {remap_line_lut, 0},
     8,
     6,
     12,
     {remap_line_out, 0},
     0,
     4},
    {"steep",
     {remap_line_dst, 0},
     7,
     0,
     5,
     5,
     2,
     {remap_line_lut, 0},
     8,
     6,
     12,
     {remap_line_out, 0},
     4,
     6},
    {"vertical",
     {remap_line_dst, 0},
     3,
     4,
     3,
     1,
     2,
     {remap_line_lut, 0},
     8,
     6,
     12,
     {remap_line_out, 0},
     10,
     4},
    {"horizontal",
     {remap_line_dst, 0},
     6,
     3,
     2,
     3,
     2,
     {remap_line_lut, 0},
     8,
     6,
     12,
     {remap_line_out, 0},
     14,
     5},
    {"diagonal",
     {remap_line_dst, 0},
     0,
     0,
     2,
     2,
     2,
     {remap_line_lut, 0},
     8,
     6,
     12,
     {remap_line_out, 0},
     19,
     3},
    {"half slope",
     {remap_line_dst, 0},
     0,
     0,
     4,
     2,
     2,
     {remap_line_lut, 0},
     8,
     6,
     12,
     {remap_line_out, 0},
     22,
     3},
    {"steep half",
     {remap_line_dst, 0},
     0,
     0,
     2,
     4,
     2,
     {remap_line_lut, 0},
     8,
     6,
     12,
     {remap_line_out, 0},
     25,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemapLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RemapLineChange remap_line_changes[] = {
    {remap_line_out, 13, 0x04}, {remap_line_out, 25, 0xc6}, {remap_line_out, 37, 0x52},
    {remap_line_out, 49, 0xde}, {remap_line_out, 2, 0x71},  {remap_line_out, 15, 0x36},
    {remap_line_out, 27, 0x62}, {remap_line_out, 40, 0x27}, {remap_line_out, 52, 0x53},
    {remap_line_out, 65, 0x18}, {remap_line_out, 11, 0xd2}, {remap_line_out, 23, 0xfe},
    {remap_line_out, 35, 0x2a}, {remap_line_out, 47, 0x56}, {remap_line_out, 38, 0xf5},
    {remap_line_out, 39, 0x8e}, {remap_line_out, 40, 0x27}, {remap_line_out, 41, 0xc0},
    {remap_line_out, 42, 0x59}, {remap_line_out, 0, 0x3f},  {remap_line_out, 12, 0x6b},
    {remap_line_out, 24, 0x97}, {remap_line_out, 0, 0x3f},  {remap_line_out, 12, 0xd9},
    {remap_line_out, 24, 0x65}, {remap_line_out, 0, 0x3f},  {remap_line_out, 12, 0x6b},
    {remap_line_out, 23, 0xfe}, {remap_line_out, 35, 0x2a}, {remap_line_out, 46, 0xbd},
};
// End of reference cases ppkppptgrs.

// Reference cases, generated: set xksqjvxswn, 1 case. Do not edit by hand.
enum SteepRemapBuffer : int8_t { steep_remap_dst, steep_remap_out, steep_remap_lut };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SteepRemapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SteepRemapCase {
    const char* name{};
    SteepRemapRef dst_arg{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    int32_t level{};
    SteepRemapRef lut_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    SteepRemapRef dst_pixels{};
    /// Index into steep_remap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SteepRemapCase steep_remap_cases[] = {
    {"steep line with leading space",
     {steep_remap_dst, 0},
     0,
     5,
     1,
     0,
     2,
     {steep_remap_lut, 0},
     8,
     6,
     12,
     {steep_remap_out, 16},
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SteepRemapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SteepRemapChange steep_remap_changes[] = {
    {steep_remap_out, 12, 0x6b},
    {steep_remap_out, 25, 0x30},
    {steep_remap_out, 38, 0xf5},
    {steep_remap_out, 50, 0x21},
    {steep_remap_out, 63, 0xe6},
    {steep_remap_out, 76, 0xab},
};
// End of reference cases xksqjvxswn.

// Reference cases, generated: set hrgstpymnp, 3 cases. Do not edit by hand.
enum RemapBlockBuffer : int8_t { remap_block_out, remap_block_lut };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemapBlockRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RemapBlockCase {
    const char* name{};
    RemapBlockRef out_arg{};
    int32_t pitch{};
    int32_t width{};
    int32_t height{};
    RemapBlockRef lut_arg{};
    /// Index into remap_block_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RemapBlockCase remap_block_cases[] = {
    {"aligned", {remap_block_out, 0}, 12, 8, 3, {remap_block_lut, 0}, 0, 24},
    {"unaligned", {remap_block_out, 1}, 12, 8, 3, {remap_block_lut, 0}, 24, 24},
    {"odd", {remap_block_out, 0}, 12, 7, 3, {remap_block_lut, 0}, 48, 21},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemapBlockChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RemapBlockChange remap_block_changes[] = {
    {remap_block_out, 0, 0x9c},  {remap_block_out, 1, 0x69},  {remap_block_out, 2, 0x36},
    {remap_block_out, 3, 0x03},  {remap_block_out, 4, 0xd0},  {remap_block_out, 5, 0x9d},
    {remap_block_out, 6, 0x6a},  {remap_block_out, 7, 0x37},  {remap_block_out, 12, 0x38},
    {remap_block_out, 13, 0x05}, {remap_block_out, 14, 0xd2}, {remap_block_out, 15, 0x9f},
    {remap_block_out, 16, 0x6c}, {remap_block_out, 17, 0x39}, {remap_block_out, 18, 0x06},
    {remap_block_out, 19, 0xd3}, {remap_block_out, 24, 0xd4}, {remap_block_out, 25, 0xa1},
    {remap_block_out, 26, 0x6e}, {remap_block_out, 27, 0x3b}, {remap_block_out, 28, 0x08},
    {remap_block_out, 29, 0xd5}, {remap_block_out, 30, 0xa2}, {remap_block_out, 31, 0x6f},
    {remap_block_out, 1, 0x69},  {remap_block_out, 2, 0x36},  {remap_block_out, 3, 0x03},
    {remap_block_out, 4, 0xd0},  {remap_block_out, 5, 0x9d},  {remap_block_out, 6, 0x6a},
    {remap_block_out, 7, 0x37},  {remap_block_out, 8, 0x04},  {remap_block_out, 13, 0x05},
    {remap_block_out, 14, 0xd2}, {remap_block_out, 15, 0x9f}, {remap_block_out, 16, 0x6c},
    {remap_block_out, 17, 0x39}, {remap_block_out, 18, 0x06}, {remap_block_out, 19, 0xd3},
    {remap_block_out, 20, 0xa0}, {remap_block_out, 25, 0xa1}, {remap_block_out, 26, 0x6e},
    {remap_block_out, 27, 0x3b}, {remap_block_out, 28, 0x08}, {remap_block_out, 29, 0xd5},
    {remap_block_out, 30, 0xa2}, {remap_block_out, 31, 0x6f}, {remap_block_out, 32, 0x3c},
    {remap_block_out, 0, 0x9c},  {remap_block_out, 1, 0x69},  {remap_block_out, 2, 0x36},
    {remap_block_out, 3, 0x03},  {remap_block_out, 4, 0xd0},  {remap_block_out, 5, 0x9d},
    {remap_block_out, 6, 0x6a},  {remap_block_out, 12, 0x38}, {remap_block_out, 13, 0x05},
    {remap_block_out, 14, 0xd2}, {remap_block_out, 15, 0x9f}, {remap_block_out, 16, 0x6c},
    {remap_block_out, 17, 0x39}, {remap_block_out, 18, 0x06}, {remap_block_out, 24, 0xd4},
    {remap_block_out, 25, 0xa1}, {remap_block_out, 26, 0x6e}, {remap_block_out, 27, 0x3b},
    {remap_block_out, 28, 0x08}, {remap_block_out, 29, 0xd5}, {remap_block_out, 30, 0xa2},
};
// End of reference cases hrgstpymnp.

/// Fills a case's pixel buffer with the pattern its description gave it.
void fill_pattern(Buffers& b, size_t buffer) {
    for (size_t i = 0; i < b.bytes[buffer].size(); ++i)
        b.bytes[buffer][i] = static_cast<uint8_t>(0x21 + 0x11 * i);
}

/// Builds the surface record of a line case over its pixel buffer.
core::PictureSurface line_surface(Buffers& b, size_t dst, size_t out, const auto& c) {
    auto& surface = b.record<core::PictureSurface>(dst);
    surface.width = c.dst_width;
    surface.height = c.dst_height;
    surface.pitch = c.dst_pitch;
    surface.pixels = Buffers::reference(out, static_cast<size_t>(c.dst_pixels.offset));
    return surface;
}

void check_recorded_lines() {
    for (const auto& c : clip_line_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(96, 0);
        fill_pattern(b, 1);
        int32_t x0 = c.x, y0 = c.y, x1 = c.end_x, y1 = c.end_y;
        OA_CHECK(
            core::render_clip_line_bounds(c.dst_width, c.dst_height, x0, y0, x1, y1) == c.result
        );
    }
    for (const auto& c : clip_segment_cases) {
        Buffers b;
        b.add(4, 0);
        b.add(16, 0);
        b.put16(0, 0, c.extent_width);
        b.put16(0, 2, c.extent_height);
        b.put32(1, 0, static_cast<uint32_t>(c.area_x1));
        b.put32(1, 4, static_cast<uint32_t>(c.area_y1));
        b.put32(1, 8, static_cast<uint32_t>(c.area_x2));
        b.put32(1, 12, static_cast<uint32_t>(c.area_y2));
        core::PictureRect segment{c.area_x1, c.area_y1, c.area_x2, c.area_y2};
        const Buffers before = b;
        OA_CHECK(core::util_clip_rect(c.extent_width, c.extent_height, segment) == c.result);
        // The changed bytes of the area buffer are the clipped segment.
        b.put32(1, 0, static_cast<uint32_t>(segment.x1));
        b.put32(1, 4, static_cast<uint32_t>(segment.y1));
        b.put32(1, 8, static_cast<uint32_t>(segment.x2));
        b.put32(1, 12, static_cast<uint32_t>(segment.y2));
        OA_CHECK(matches(before, b, clip_segment_changes, c.first_change, c.change_count));
    }
    for (const auto& c : fill_line_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(96, 0);
        fill_pattern(b, 1);
        auto surface = line_surface(b, 0, 1, c);
        const Buffers before = b;
        core::render_draw_line_span(access_for(b), surface, c.x, c.y, c.end_x, c.end_y, c.ink);
        OA_CHECK(matches(before, b, fill_line_changes, c.first_change, c.change_count));
    }
    for (const auto& c : fill_rect_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(96, 0);
        b.add(16, 0);
        fill_pattern(b, 1);
        auto surface = line_surface(b, 0, 1, c);
        const Buffers before = b;
        core::render_fill_rect(
            access_for(b), surface, {c.area_x1, c.area_y1, c.area_x2, c.area_y2}, c.ink
        );
        OA_CHECK(matches(before, b, fill_rect_changes, c.first_change, c.change_count));
    }
    for (const auto& c : xor_line_cases) {
        Buffers b;
        b.add(8, 0);
        b.add(96, 0);
        fill_pattern(b, 1);
        auto& bitmap = b.record<core::PictureBitmap>(0);
        bitmap.pitch = c.bitmap_pitch;
        bitmap.pixels = Buffers::reference(1, 0);
        const Buffers before = b;
        core::render_xor_line_span(access_for(b), bitmap, 8, 6, c.x, c.y, c.end_x, c.end_y, c.ink);
        OA_CHECK(matches(before, b, xor_line_changes, c.first_change, c.change_count));
    }
    for (const auto& c : xor_rect_cases) {
        Buffers b;
        b.add(8, 0);
        b.add(96, 0);
        b.add(16, 0);
        fill_pattern(b, 1);
        auto& bitmap = b.record<core::PictureBitmap>(0);
        bitmap.pitch = c.bitmap_pitch;
        bitmap.pixels = Buffers::reference(1, 0);
        const Buffers before = b;
        core::render_xor_rect(
            access_for(b), bitmap, {c.area_x1, c.area_y1, c.area_x2, c.area_y2}, c.ink
        );
        OA_CHECK(matches(before, b, xor_rect_changes, c.first_change, c.change_count));
    }
    for (const auto& c : outline_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(96, 0);
        b.add(16, 0);
        fill_pattern(b, 1);
        auto surface = line_surface(b, 0, 1, c);
        core::render_draw_rect_outline(
            access_for(b), surface, {c.area_x1, c.area_y1, c.area_x2, c.area_y2}, c.ink
        );
        // The four recorded edge calls, drawn on the pattern, are the result.
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = outline_calls[i];
            const int32_t x0 = static_cast<int32_t>(call.arguments[1].offset);
            const int32_t y0 = static_cast<int32_t>(call.arguments[2].offset);
            const int32_t x1 = static_cast<int32_t>(call.arguments[3].offset);
            const int32_t y1 = static_cast<int32_t>(call.arguments[4].offset);
            for (int32_t y = y0; y <= y1; ++y)
                for (int32_t x = x0; x <= x1; ++x)
                    OA_CHECK(b.bytes[1][static_cast<size_t>(y * 12 + x)] == c.ink);
        }
    }
    for (const auto& c : xor_outline_cases) {
        Buffers b;
        b.add(8, 0);
        b.add(96, 0);
        b.add(16, 0);
        fill_pattern(b, 1);
        auto& bitmap = b.record<core::PictureBitmap>(0);
        bitmap.pitch = c.bitmap_pitch;
        bitmap.pixels = Buffers::reference(1, 0);
        Buffers expected = b;
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = xor_outline_calls[i];
            const int32_t x0 = static_cast<int32_t>(call.arguments[0].offset);
            const int32_t y0 = static_cast<int32_t>(call.arguments[1].offset);
            const int32_t x1 = static_cast<int32_t>(call.arguments[2].offset);
            const int32_t y1 = static_cast<int32_t>(call.arguments[3].offset);
            for (int32_t y = y0; y <= y1; ++y)
                for (int32_t x = x0; x <= x1; ++x) {
                    auto& byte = expected.bytes[1][static_cast<size_t>(y * 12 + x)];
                    byte = static_cast<uint8_t>(byte ^ c.ink);
                }
        }
        core::render_xor_rect_outline(
            access_for(b), bitmap, 8, 6, {c.area_x1, c.area_y1, c.area_x2, c.area_y2}, c.ink
        );
        OA_CHECK(b.bytes == expected.bytes);
    }
    for (const auto& c : remap_line_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(96, 0);
        b.add(768, 0);
        fill_pattern(b, 1);
        for (size_t i = 0; i < b.bytes[2].size(); ++i)
            b.bytes[2][i] = static_cast<uint8_t>(9 * (i % 256) + 11 * (i / 256));
        auto surface = line_surface(b, 0, 1, c);
        const Buffers before = b;
        core::render_draw_line_span_lut(
            access_for(b), surface, c.x, c.y, c.end_x, c.end_y, c.level, b.bytes[2].data()
        );
        OA_CHECK(matches(before, b, remap_line_changes, c.first_change, c.change_count));
    }
    for (const auto& c : steep_remap_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(96, 0);
        b.add(768, 0);
        fill_pattern(b, 1);
        for (size_t i = 0; i < b.bytes[2].size(); ++i)
            b.bytes[2][i] = static_cast<uint8_t>(9 * (i % 256) + 11 * (i / 256));
        auto surface = line_surface(b, 0, 1, c);
        const Buffers before = b;
        core::render_draw_line_span_lut(
            access_for(b), surface, c.x, c.y, c.end_x, c.end_y, c.level, b.bytes[2].data()
        );
        OA_CHECK(matches(before, b, steep_remap_changes, c.first_change, c.change_count));
    }
    for (const auto& c : remap_block_cases) {
        Buffers b;
        b.add(96, 0);
        b.add(256, 0);
        fill_pattern(b, 0);
        for (size_t i = 0; i < b.bytes[1].size(); ++i)
            b.bytes[1][i] = static_cast<uint8_t>(255 - 3 * i);
        const Buffers before = b;
        core::render_apply_lut_rows(
            b.bytes[0].data() + c.out_arg.offset, c.pitch, c.width, c.height, b.bytes[1].data()
        );
        OA_CHECK(matches(before, b, remap_block_changes, c.first_change, c.change_count));
    }
}

/// Checks the 8-bit draws and the display and raster operations still pending.
void check_render_core_02() {
    constexpr std::string_view pending[] = {
        "video_get_palette_field",
    };
    const auto names = core::pending_render_core_02();
    OA_CHECK(std::ranges::equal(names, pending));
    for (const auto name : names) {
        std::printf("%.*s\n", static_cast<int>(name.size()), name.data());
    }
    check_recorded_lines();
    check_copies();
    check_outside();
    check_tables();
    check_tile();
    check_overlaps();
    check_rows("plain rows", plain_rows_cases, plain_rows_changes, core::gui_blit_encoded_row_data);
    check_rows(
        "short plain rows",
        short_plain_rows_cases,
        short_plain_rows_changes,
        core::gui_blit_encoded_row_data
    );
    check_rows(
        "mapped rows", mapped_rows_cases, mapped_rows_changes, core::render_expand_row_table
    );
    check_rows(
        "short mapped rows",
        short_mapped_rows_cases,
        short_mapped_rows_changes,
        core::render_expand_row_table
    );
    check_rows("mixed rows", mixed_rows_cases, mixed_rows_changes, core::render_expand_row_runs);
    check_rows(
        "short mixed rows",
        short_mixed_rows_cases,
        short_mixed_rows_changes,
        core::render_expand_row_runs
    );
    check_rows(
        "shaded rows", shaded_rows_cases, shaded_rows_changes, core::render_process_block_ac65f
    );
    check_rows(
        "short shaded rows",
        short_shaded_rows_cases,
        short_shaded_rows_changes,
        core::render_process_block_ac65f
    );
    check_rows("row edges", edge_rows_cases, edge_rows_changes, core::gui_blit_encoded_row_data);
    check_rows("literal pairs", pairs_cases, pairs_changes, core::gui_blit_encoded_row_data);
    check_stream_bounds();
}
