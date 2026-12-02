$input a_position, a_texcoord0
$output v_texcoord0, v_light

#include "bgfx_shader.sh"
#include "camera.sh"
#include "flashlight.sh"

// The mesh of the scene of a camera, in camera space, into the image of the
// light: each of its points lit as the game does (FUN_0041c6d0), and the
// light spread between them across each triangle (the game's vertex colours)

// The lights of type 2 (FUN_00419e50): xyz where (camera space), w reach
// squared; rgb colour (0..1), w 1 if on
uniform vec4 u_pointPlace[4];
uniform vec4 u_pointColour[4];

// The light a point of the mesh gets (FUN_00419e50): each light adds its
// colour times its strength where it is above 0, up to 1. The flashlight:
// 2 x (1 - offset^2 / cone - depth / reach); a light of type 2: 2 x
// (reach^2 - distance^2) / reach^2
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

void main()
{
    gl_Position = cameraToClip(a_position);
    v_texcoord0 = a_texcoord0;
    v_light = meshLightAt(a_position);
}
