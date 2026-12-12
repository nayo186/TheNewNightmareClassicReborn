$input a_position, a_texcoord0, a_color0
$output v_texcoord0, v_color0

#include "bgfx_shader.sh"

// Ours, the flashlight's beam seen in the air (air_ps): rectangles given in
// clip space of the image of the air (640 x 480, as the picture)

void main()
{
    gl_Position = vec4(a_position, 1.0);
    v_texcoord0 = a_texcoord0;
    v_color0 = a_color0;
}
