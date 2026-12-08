$input a_position, a_texcoord0
$output v_texcoord0, v_light, v_position

#include "bgfx_shader.sh"
#include "camera.sh"
#include "meshLight.sh"

// The mesh of the scene of a camera, in camera space, into the image of the
// light: each of its points lit as the game does (FUN_0041c6d0), and the
// light spread between them across each triangle (the game's vertex
// colours); its place too, for the fine flashlight (beam_ps)

void main()
{
    gl_Position = cameraToClip(a_position);
    v_texcoord0 = a_texcoord0;
    v_light = meshLightAt(a_position);
    v_position = a_position;
}
