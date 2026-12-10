$input v_texcoord0, v_color0

#include "bgfx_shader.sh"
#include "drawnImage.sh"

// The soft shadows (ours): the shadows are drawn into an image of their own
// (red: inside a shadow volume, green: under a shadow on the floor), blurred there one way and then the other, and the scene is
// darkened by it. u_shadow: xy the step between two samples (in the image's
// 0..1), z 1 to darken; u_shadowDark: how much each kind darkens

SAMPLER2D(s_shadow, 0);
uniform vec4 u_shadow;
uniform vec4 u_shadowDark;

void main()
{
    vec2 at = drawnImagePlace(v_texcoord0);
    if (u_shadow.z > 0.5) {
        // What the scene is multiplied by
        // The blur only softens the edge: from half way in the shadow is
        // as dark as the game's, so it does not get lighter (a horror game)
        vec4 shadow = smoothstep(0.0, 0.5, texture2D(s_shadow, at));
        // The floor's shadows not inside a volume's, as the game
        float dark = shadow.r * u_shadowDark.x + (1.0 - shadow.r) * shadow.g * u_shadowDark.y;
        float keep = 1.0 - clamp(dark, 0.0, 1.0);
        gl_FragColor = vec4(keep, keep, keep, 1.0);
        return;
    }
    // A blur of nine samples along one way (a bell curve)
    vec2 step = u_shadow.xy;
    vec4 sum = texture2D(s_shadow, at) * 0.2270270;
    sum += texture2D(s_shadow, at + step * 1.3846154) * 0.3162162;
    sum += texture2D(s_shadow, at - step * 1.3846154) * 0.3162162;
    sum += texture2D(s_shadow, at + step * 3.2307692) * 0.0702703;
    sum += texture2D(s_shadow, at - step * 3.2307692) * 0.0702703;
    gl_FragColor = sum;
}
