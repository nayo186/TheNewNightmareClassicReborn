#ifndef DRAWN_IMAGE_SH
#define DRAWN_IMAGE_SH

// An image the renderer drew itself (the beam's, the soft shadows') read at a
// place given from its top left, as Direct3D and Vulkan keep it: OpenGL
// keeps the bottom row first
vec2 drawnImagePlace(vec2 place)
{
#if BGFX_SHADER_LANGUAGE_GLSL
    return vec2(place.x, 1.0 - place.y);
#else
    return place;
#endif
}

#endif
