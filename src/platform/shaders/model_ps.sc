$input v_texcoord0, v_normal, v_position, v_light

#include "bgfx_shader.sh"
#include "flashlight.sh"

// A model: its texture lit as the game lights models (FUN_00426070): the
// level's ambient colour, the light of the level's lights near each point
// (worked out by bone with the model: v_light) and the flashlight's beam on
// the sides facing the flashlight, twice its strength (FUN_0041b100). With
// the light everywhere (the viewer's F3), a soft light from the camera
// instead.

SAMPLER2D(s_texture, 0);
// The glass of the camera's mirror (ours): a mirrored part is drawn only
// where its mask (of the mirror's rectangle) says glass. u_glass: xy the
// rectangle's corner in the window, zw 1 / its size (0: no mask)
SAMPLER2D(s_glass, 1);
uniform vec4 u_glass;

// rgb: the level's ambient colour (0..1); w 1: a glow (its texture as it is,
// added as light)
uniform vec4 u_ambient;
// x 1: lit only by its points' light (the game's flat colour); y: how opaque
// (for the ways of blending of the game); z 1: the improved flashlight (ours)
uniform vec4 u_look;

void main()
{
    if (u_glass.z > 0.0) {
        vec2 inRect = (gl_FragCoord.xy - u_glass.xy) * u_glass.zw;
        if (texture2D(s_glass, inRect).r < 0.5)
            discard;
    }
    vec4 colour = texture2D(s_texture, v_texcoord0);
    if (colour.a < 0.5)
        discard;
    if (u_ambient.w > 0.5) {
        gl_FragColor = vec4(colour.rgb, 1.0);
        return;
    }
    if (u_look.x > 0.5) {
        gl_FragColor = vec4(colour.rgb * v_light, u_look.y);
        return;
    }
    vec3 normal = normalize(v_normal);
    // The camera looks along +y: a side facing it has its normal along -y
    float facing = abs(normal.y);
    vec3 toLamp = u_spotPlace.xyz - v_position;
    vec3 toFlashlight = normalize(toLamp);
    float turned = dot(normal, toFlashlight);
    vec3 beam;
    if (u_look.z > 0.5) {
        // Ours, the improved flashlight: the light fading over the side
        // turning away (not cut at once), and a little light round the lamp
        // (what leaks from its glass: the hand, the arm, the hip that hold it)
        float wrapped = max((turned + 0.4) / 1.4, 0.0);
        wrapped *= wrapped;  // a soft edge with no more light overall
        beam = 2.0 * flashlightColourAt(v_position) * wrapped;
        float closeBy = max(1.0 - length(toLamp) / 70.0, 0.0);
        beam += u_spotPlace.w * u_spotColour.rgb * 0.45 * closeBy * closeBy * wrapped;
    } else
        beam = 2.0 * flashlightColourAt(v_position) * max(turned, 0.0);
    vec3 dark = u_ambient.rgb + v_light;
    float everywhere = 0.35 + 0.25 * facing + 0.6 * facing;
    vec3 light = mix(dark, vec3_splat(everywhere), u_light.w) + 0.9 * beam;
    gl_FragColor = vec4(colour.rgb * light, u_look.y);
}
