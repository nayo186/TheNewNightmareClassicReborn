$input v_texcoord0, v_position

#include "bgfx_shader.sh"
#include "flashlight.sh"
#include "drawnImage.sh"

// The foreground drawn again over the models: the picture at the same place
// of the window, only where an object of the foreground (mask 1) is nearer
// than what was drawn before (the mask comes from the mesh's sheet), lit as
// the picture under it (the blurred image of the beam), red when highlighted
// (u_highlight.x). u_highlight.y 1: the player's mask (ours), its edge blended
// over what is behind, one or two pixels of the window wide, instead of cut

SAMPLER2D(s_dark, 0);
SAMPLER2D(s_lit, 1);
SAMPLER2D(s_mask, 2);
SAMPLER2D(s_beam, 3);

// Where the picture is in the window: left, top, width, height in pixels
// (with OpenGL, whose gl_FragCoord counts from the bottom: the top as counted
// from the bottom and the height negative; see renderer.cpp)
uniform vec4 u_frame;
// x: 1 to tint the foreground in red; y: 1 for a smooth mask
uniform vec4 u_highlight;

void main()
{
    float mask = texture2D(s_mask, v_texcoord0).r;
    float cover = 1.0;
    if (u_highlight.y > 0.5) {
        // How much the mask changes from one pixel of the window to the next:
        // its edge made that wide, so sharp but without steps (at most a
        // third: where two pieces of the sheet meet it jumps, and the
        // object must stay whole there)
        float step = clamp(fwidth(mask), 0.001, 0.33);
        // Centred below half: where two objects meet (each with its soft edge)
        // nothing behind shows through
        cover = clamp((mask - 0.25) / (1.5 * step) + 0.5, 0.0, 1.0);
        if (cover <= 0.0)
            discard;
    } else if (mask < 0.5) {
        discard;
    }
    vec2 picture = (gl_FragCoord.xy - u_frame.xy) / u_frame.zw;
    vec4 dark = texture2D(s_dark, picture);
    vec4 lit = texture2D(s_lit, picture);
    vec3 beam = texture2D(s_beam, drawnImagePlace(picture)).rgb;
    vec4 colour = litColour(dark, lit, u_light.w, beam);
    colour.rgb = mix(colour.rgb, vec3(1.0, 0.1, 0.1), 0.5 * u_highlight.x);
    gl_FragColor = vec4(colour.rgb, cover);
}
