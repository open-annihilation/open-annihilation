// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 16-bit picture a Kingdoms frame is drawn into.

#include "oa/kingdoms/present/surface.hpp"

#include <cstddef>

namespace oa::kingdoms::present::surface {
namespace {

uint16_t pack_colour(uint32_t colour) {
    const uint32_t red = (colour >> 16) & 0xffu;
    const uint32_t green = (colour >> 8) & 0xffu;
    const uint32_t blue = colour & 0xffu;
    return uint16_t(((red & 0xf8u) << 8) | ((green & 0xfcu) << 3) | (blue >> 3));
}

} // namespace

Frame::Frame(int32_t width, int32_t height) : Frame(width, height, width) {
}

Frame::Frame(int32_t width, int32_t height, int32_t stride)
    : width_(width), height_(height), stride_(stride), clip_right_(width), clip_bottom_(height) {
    const int64_t count = int64_t(stride) * int64_t(height);
    if (count > 0) {
        pixels_.assign(static_cast<std::size_t>(count), 0);
    }
}

void Frame::set_clip(int32_t left, int32_t top, int32_t right, int32_t bottom) {
    clip_left_ = left;
    clip_top_ = top;
    clip_right_ = right;
    clip_bottom_ = bottom;
}

void Frame::render_apply_surface_extent() {
    set_clip(0, 0, width(), height());
}

void Frame::fill(uint32_t colour) {
    const int64_t count64 = int64_t(stride_) * int64_t(height_);
    if (count64 <= 0 || pixels_.empty()) {
        return;
    }
    const uint16_t pixel = pack_colour(colour);
    int32_t painted = static_cast<int32_t>(count64) & ~int32_t{3};
    if (painted > pixel_count()) {
        painted = pixel_count() & ~int32_t{3};
    }
    for (int32_t i = 0; i < painted; ++i) {
        pixels_[static_cast<std::size_t>(i)] = pixel;
    }
}

int32_t Frame::width() const noexcept {
    return width_;
}

int32_t Frame::height() const noexcept {
    return height_;
}

int32_t Frame::stride() const noexcept {
    return stride_;
}

uint16_t* Frame::pixels() noexcept {
    return pixels_.data();
}

const uint16_t* Frame::pixels() const noexcept {
    return pixels_.data();
}

int32_t Frame::pixel_count() const noexcept {
    return static_cast<int32_t>(pixels_.size());
}

int32_t Frame::clip_left() const noexcept {
    return clip_left_;
}

int32_t Frame::clip_top() const noexcept {
    return clip_top_;
}

int32_t Frame::clip_right() const noexcept {
    return clip_right_;
}

int32_t Frame::clip_bottom() const noexcept {
    return clip_bottom_;
}

} // namespace oa::kingdoms::present::surface
