$input v_texcoord0, v_color0

#include "bgfx_shader.sh"

// The film grain (ours, as in Alone in the Dark: Classic Reborn): a fine
// noise, new 24 times a second, that lightens or darkens each cell of the
// window a little. Drawn twice: once added (its light half, u_grain.w 1) and
// once taken away (its dark half, w -1), as what is under it is not read

// x: how strong (0..1), y: the grain's frame, z: a cell's size in pixels,
// w: 1 the light half, -1 the dark half
uniform vec4 u_grain;

// Hash without sin() (Dave Hoskins), stable on every card
float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main()
{
    // Two even values make a triangular noise (-1..1)
    vec2 cell = floor(gl_FragCoord.xy / u_grain.z);
    vec2 frameOffset = vec2(u_grain.y * 17.0, u_grain.y * 59.0);
    float noise = hash12(cell + frameOffset) + hash12(cell * 1.37 + frameOffset + 71.0) - 1.0;
    gl_FragColor = vec4(vec3_splat(max(noise * u_grain.w, 0.0) * u_grain.x), 1.0);
}
