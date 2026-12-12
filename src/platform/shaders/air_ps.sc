$input v_texcoord0, v_color0

#include "bgfx_shader.sh"
#include "flashlight.sh"
#include "drawnImage.sh"

// Ours, the flashlight's beam seen in the air, into an image of its own
// (640 x 480, as the picture, or twice as fine) added over the scene: along the line of sight
// of each pixel, from the camera up to the scene's mesh or a model (their
// depth in the image of the light's alpha, beam_ps), how much of it is inside
// the flashlight's cone, more near the lamp and fading to its reach.
// v_texcoord0: the place in the picture (0..1)

SAMPLER2D(s_beam, 2);

// x: the camera's focal (pixels of the 640 x 480), y: how strong the haze is,
// z: a number for the steps' offset, w: how far apart (0..1 of the picture)
// the four depths of a pixel are read (0: one depth)
uniform vec4 u_air;

// How far the image of the light's alpha reaches (beam_ps)
#define AIR_FAR 4096.0

// The haze at a point of camera space: inside the cone, mostly in its core
// (weaker fast to its edge) and fading fast with the distance from the lamp
// (gone at 60 % of the light's reach), none near the camera
float hazeAt(vec3 at)
{
    vec3 away = at - u_spotPlace.xyz;
    float depth = dot(away, u_spotAim.xyz);
    if (depth <= 2.0 || depth >= u_spotAim.w)
        return 0.0;
    float offset = length(away - depth * u_spotAim.xyz) * 128.0 / depth;
    float edge = max(1.0 - offset * offset / u_spotColour.w, 0.0);
    float along = max(1.0 - depth / (0.6 * u_spotAim.w), 0.0);
    // None right in front of the camera (a veil over all the picture)
    float seen = smoothstep(100.0, 300.0, at.y);
    return edge * edge * edge * along * along * along * seen;
}

void main()
{
    if (u_spotPlace.w < 0.5) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    // The line of sight: points (x, y, z) = y * sight
    vec3 sight = vec3((v_texcoord0.x * 640.0 - 320.0) / u_air.x, 1.0, (240.0 - v_texcoord0.y * 480.0) / u_air.x);
    // Four depths in the pixel (the image of the light is finer than this
    // one): where a model's edge crosses it, part of the haze is behind it,
    // as the model's own edge is smoothed, not a staircase
    vec2 apart = vec2(u_air.w, u_air.w * 4.0 / 3.0);
    vec4 depths = vec4(texture2D(s_beam, drawnImagePlace(v_texcoord0 + vec2(-apart.x, -apart.y))).a,
                       texture2D(s_beam, drawnImagePlace(v_texcoord0 + vec2(apart.x, -apart.y))).a,
                       texture2D(s_beam, drawnImagePlace(v_texcoord0 + vec2(-apart.x, apart.y))).a,
                       texture2D(s_beam, drawnImagePlace(v_texcoord0 + vec2(apart.x, apart.y))).a) * AIR_FAR;
    float scene = max(max(depths.x, depths.y), max(depths.z, depths.w));
    // Only where the line passes within the beam's reach of the lamp (a
    // sphere around it): the steps there
    float a = dot(sight, sight);
    float b = dot(sight, u_spotPlace.xyz);
    float c = dot(u_spotPlace.xyz, u_spotPlace.xyz) - u_spotAim.w * u_spotAim.w;
    float inside = b * b - a * c;
    if (inside <= 0.0) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    float root = sqrt(inside);
    float first = max((b - root) / a, 5.0);
    float last = min((b + root) / a, scene);
    if (last <= first) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    // A different offset of the steps at each pixel: no bands
    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)) + u_air.z));
    const int kSteps = 32;
    float stride = (last - first) / float(kSteps);
    float sum = 0.0;
    for (int k = 0; k < kSteps; k++) {
        float along = first + (float(k) + jitter) * stride;
        // How much of the pixel sees this far
        vec4 beyond = step(vec4_splat(along), depths);
        sum += hazeAt(sight * along) * dot(beyond, vec4_splat(0.25));
    }
    // As a length of haze crossed (a 1 for about a metre of the brightest),
    // saturating softly: a long way through it (the beam toward the
    // camera) is no white veil
    float amount = sum * stride * sqrt(a) / 100.0;
    // Seen from the side, all of it; looking into the lamp (the beam toward
    // the camera) little: there the game's flare shows the light
    float into = max(dot(u_spotAim.xyz, -sight / sqrt(a)), 0.0);
    float side = 1.0 - 0.9 * into * into;
    gl_FragColor = vec4(u_spotColour.rgb * (u_air.y * side * (1.0 - exp(-amount))), 1.0);
}
