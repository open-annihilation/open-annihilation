// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Predator Cloak: a cloaked unit is drawn as a shimmer that bends the
// picture behind it, so that it is nearly invisible. Each fragment the unit
// covers shows the scene a few pixels away, moved by two slow ripples that
// run across the unit, with a faint brightening where they crest. The
// unit's own picture shows through only as a trace.

// The most a fragment's view of the scene is moved, in picture pixels.
const float bend_pixels = 3.0;
// Ripples a map pixel across the unit, and how fast they run, in radians a
// second.
const float ripple_density = 0.35;
const float ripple_speed = 2.6;
// How much brighter the scene shows where the two ripples crest together.
const float crest_brightening = 0.06;
// How much of the unit's own colour shows through.
const float own_trace = 0.03;

vec4 oa_unit_colour(vec4 standard) {
    vec2 wave = vec2(
        sin(oa_world.x * ripple_density + oa_world.y * 0.21 + oa_time * ripple_speed),
        cos(oa_world.z * ripple_density * 0.83 - oa_world.y * 0.17 +
            oa_time * ripple_speed * 1.3)
    );
    vec2 place = clamp(oa_screen + wave * bend_pixels * oa_texel, vec2(0.0), vec2(1.0));
    vec3 behind = texture(oa_scene, place).rgb;
    float crest = max(0.0, wave.x * wave.y);
    vec3 colour = behind * (1.0 + crest_brightening * crest) + standard.rgb * own_trace;
    // Where the unit covers the pixel at all, the bent scene replaces it
    // whole; the standard cloak would have blended the unit at half.
    return vec4(colour, standard.a > 0.0 ? 1.0 : 0.0);
}
