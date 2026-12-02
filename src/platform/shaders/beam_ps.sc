$input v_texcoord0, v_light

#include "bgfx_shader.sh"

// The image of the light over the picture: the scene's mesh with the light
// of its points (beam_vs). The room (u_highlight.y 1) everywhere; the objects
// of the foreground (z 1) only where the mask says they are

SAMPLER2D(s_mask, 2);

// y: 1 for the room, unless z: 1 (the objects: only where the mask says)
uniform vec4 u_highlight;

void main()
{
    if ((u_highlight.y < 0.5 || u_highlight.z > 0.5) && texture2D(s_mask, v_texcoord0).r < 0.5)
        discard;
    gl_FragColor = vec4(v_light, 1.0);
}
