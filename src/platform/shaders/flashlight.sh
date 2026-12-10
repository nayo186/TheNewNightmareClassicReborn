// The light of the pictures and the models: the flashlight's beam (the game's
// spot light, type 1 of FUN_0041b100) and a light everywhere.

// w: light everywhere (0..1)
uniform vec4 u_light;
// The flashlight in camera space: xyz where it is, w 1 if it is on
uniform vec4 u_spotPlace;
// xyz where it points (a unit vector), w how far it reaches (625 cm; 1875
// with the blue lens)
uniform vec4 u_spotAim;
// rgb its colour (the HAND's +8: white, blue with the blue lens), w how wide
// its cone is (10000; 1250 with the metal cover)
uniform vec4 u_spotColour;

// How strongly the flashlight lights a point of camera space, as the game
// (0 up to 2): only ahead of it (25 cm on), inside its cone (offset of 100 at
// its focal of 128, so about 38 degrees) and weaker to the edge and farther
// away: 2 x (1 - offset^2 / 100^2 - depth / reach)
float flashlightStrength(vec3 at)
{
    if (u_spotPlace.w < 0.5)
        return 0.0;
    vec3 away = at - u_spotPlace.xyz;
    float depth = dot(away, u_spotAim.xyz);
    if (depth <= 25.0 || depth >= u_spotAim.w)
        return 0.0;
    float offset = length(away - depth * u_spotAim.xyz) * 128.0 / depth;
    return max(2.0 * (1.0 - offset * offset / u_spotColour.w - depth / u_spotAim.w), 0.0);
}

// The same, up to 1
float flashlightAt(vec3 at)
{
    return min(flashlightStrength(at), 1.0);
}

// The same in its colour
vec3 flashlightColourAt(vec3 at)
{
    return u_spotColour.rgb * flashlightAt(at);
}

// Colour of a point of the picture (0..1) with the image of the light (its
// colour at that point) and the light everywhere, as the game draws it
// (FUN_00489990, FUN_00489c50): the lit picture times the light, added to
// the dark one (the lit picture is the light's share: in some scenes, like
// level 144, the dark one has moonlight that it lacks). The light
// everywhere (menus, pictures, the viewer's F3) shows the lit one as it is.
// The flash (u_light.x, the lightning) adds the lit one everywhere
vec4 litColour(vec4 dark, vec4 lit, float everywhere, vec3 light)
{
    vec3 added = min(light + vec3_splat(u_light.x), vec3_splat(1.0));
    vec4 colour = vec4(min(dark.rgb + lit.rgb * added, vec3_splat(1.0)), dark.a);
    return mix(colour, lit, everywhere);
}
