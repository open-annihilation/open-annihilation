// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Damage Flash: a unit throbs a little brighter, warm toward white, as it
// takes damage. The flash is strongest at the hit and has faded within
// about two seconds, pulsing four times a second; a unit low on health
// flashes a little harder.

// The flash's weight at a hit, before the pulse and the health.
const float flash_strength = 0.45;
// Four pulses a second, in radians a second.
const float pulse_rate = 25.1327;
// The most of the flash's colour a fragment takes.
const float flash_most = 0.6;
// The flash's colour: warm white.
const vec3 flash_colour = vec3(1.0, 0.92, 0.85);

vec4 oa_unit_colour(vec4 standard) {
    // oa_damage falls from 1 to 0 over eight seconds; its sixth power is
    // down to a fifth after two.
    float fade = pow(oa_damage, 6.0);
    float pulse = 0.6 + 0.4 * sin(oa_time * pulse_rate);
    float weight = flash_strength * fade * pulse * (1.0 + 0.5 * (1.0 - oa_health));
    return vec4(mix(standard.rgb, flash_colour, clamp(weight, 0.0, flash_most)), standard.a);
}
