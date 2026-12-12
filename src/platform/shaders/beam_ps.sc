$input v_texcoord0, v_light, v_position

#include "bgfx_shader.sh"
#include "meshLight.sh"

// The image of the light over the picture: the scene's mesh with the light
// of its points (beam_vs), or worked out at each pixel (w: the fine
// flashlight, ours: a round, clean edge at any size). The room (u_highlight.y
// 1) everywhere; the objects of the foreground (z 1) only where the mask says
// they are

SAMPLER2D(s_mask, 2);

// y: 1 for the room, unless z: 1 (the objects: only where the mask says);
// w: 1 the light at each pixel
uniform vec4 u_highlight;

void main()
{
    if ((u_highlight.y < 0.5 || u_highlight.z > 0.5) && texture2D(s_mask, v_texcoord0).r < 0.5)
        discard;
    vec3 light = u_highlight.w > 0.5 ? meshLightAt(v_position) : v_light;
    // Its alpha: how deep the mesh is (up to 4096 cm), for the beam seen in
    // the air (air_ps)
    gl_FragColor = vec4(light, clamp(v_position.y / 4096.0, 0.0, 1.0));
}
