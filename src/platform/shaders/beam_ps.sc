$input v_texcoord0, v_position

#include "bgfx_shader.sh"
#include "flashlight.sh"

// How much the flashlight (white) and the lights of type 2 (their colour)
// light each point of the scene's mesh, into
// an image of its own that is blurred before it lights the picture (ours: the
// game lights the mesh's points and spreads the light between them; lit at
// every pixel, the light was cut sharply at the edges of the foreground's
// pieces). The room (u_highlight.y 1) everywhere; the objects of the
// foreground (z 1) only where the mask says they are

SAMPLER2D(s_mask, 2);

// y: 1 for the room, unless z: 1 (the objects: only where the mask says)
uniform vec4 u_highlight;
// The lights of type 2 (FUN_00419e50): xyz where (camera space), w reach
// squared; rgb colour (0..1), w 1 if on
uniform vec4 u_pointPlace[4];
uniform vec4 u_pointColour[4];

// How much the lights of type 2 light a point, by colour: colour x 2 x
// (reach^2 - distance^2) / reach^2
vec3 pointLightsAt(vec3 at)
{
    vec3 strongest = vec3(0.0, 0.0, 0.0);
    for (int k = 0; k < 4; k++) {
        if (u_pointColour[k].w < 0.5)
            continue;
        vec3 away = at - u_pointPlace[k].xyz;
        float part = 2.0 * (u_pointPlace[k].w - dot(away, away)) / u_pointPlace[k].w;
        strongest = max(strongest, u_pointColour[k].rgb * part);
    }
    return clamp(strongest, 0.0, 1.0);
}

void main()
{
    if ((u_highlight.y < 0.5 || u_highlight.z > 0.5) && texture2D(s_mask, v_texcoord0).r < 0.5)
        discard;
    gl_FragColor = vec4(max(vec3_splat(flashlightAt(v_position)), pointLightsAt(v_position)), 1.0);
}
