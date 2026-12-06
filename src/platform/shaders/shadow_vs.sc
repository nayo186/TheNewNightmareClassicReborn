$input a_position, a_texcoord0, a_color0
$output v_texcoord0, v_color0

#include "bgfx_shader.sh"

// The soft shadows (ours): rectangles and triangles given in clip space
// (-1..1), as the layer over everything

void main()
{
    gl_Position = vec4(a_position, 1.0);
    v_texcoord0 = a_texcoord0;
    v_color0 = a_color0;
}
