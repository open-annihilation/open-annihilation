// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A surface shader for the example graphics pack. It samples a base map.
// This build stores the text. A later pass compiles it.

#version 450

layout(set = 0, binding = 0) uniform sampler2D base_map;

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

void main() {
    colour = texture(base_map, uv);
}
