// The light a point of the camera's scene gets, as the game lights the
// points of its mesh (FUN_0041c6d0, FUN_00419e50): beam_vs at each point (the
// game's way), beam_ps at each pixel (ours: the fine flashlight).

#include "flashlight.sh"

// The lights of type 2 (FUN_00419e50): xyz where (camera space), w reach
// squared; rgb colour (0..1), w 1 if on
uniform vec4 u_pointPlace[4];
uniform vec4 u_pointColour[4];

// Each light adds its colour times its strength where it is above 0, up to
// 1. The flashlight: 2 x (1 - offset^2 / cone - depth / reach); a light of
// type 2: 2 x (reach^2 - distance^2) / reach^2
vec3 meshLightAt(vec3 at)
{
    vec3 sum = u_spotColour.rgb * flashlightStrength(at);
    for (int k = 0; k < 4; k++) {
        if (u_pointColour[k].w < 0.5)
            continue;
        vec3 away = at - u_pointPlace[k].xyz;
        float part = 2.0 * (u_pointPlace[k].w - dot(away, away)) / u_pointPlace[k].w;
        sum += u_pointColour[k].rgb * max(part, 0.0);
    }
    return clamp(sum, 0.0, 1.0);
}
