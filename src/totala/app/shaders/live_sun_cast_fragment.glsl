// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live renderer's sun shadow, fragment stage (renderer_live_gpu.cpp).
// One orthographic draw of the frame's casters writes the depth nearest
// the sun. A painted picture drops its transparent texels. Ground, water
// and effects write nothing: the model pass and the sprite pass submit
// their own triangles, and this stage still refuses what must not cast.
// tools/make_live_shaders.py compiles it for every graphics interface the
// renderer draws with.
#version 450

layout(location = 0) in vec2 in_uv;
layout(location = 3) in vec3 in_terrain;

layout(set = 2, binding = 0) uniform sampler2D atlas_nearest;

layout(location = 0) out vec4 out_depth;

void main() {
    // Ground, water, effects and soft pictures do not cast. Models, flat
    // units and map scenery do, and a transparent texel is left out.
    if (in_terrain.z > 0.0 || in_terrain.z == -1.0 || in_terrain.z == -2.0 ||
        in_terrain.z == -3.0 || in_terrain.z == -4.0 || in_terrain.z == -5.0)
        discard;
    if (textureLod(atlas_nearest, in_uv, 0.0).a < 0.5)
        discard;
    const float depth = clamp(gl_FragCoord.z, 0.0, 1.0);
    const uint packed = uint(round(depth * 16777215.0));
    out_depth = vec4(
        float(packed & 255u) / 255.0,
        float((packed >> 8u) & 255u) / 255.0,
        float((packed >> 16u) & 255u) / 255.0,
        1.0
    );
}
