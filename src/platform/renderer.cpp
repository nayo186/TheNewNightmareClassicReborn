#include "renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <bgfx/bgfx.h>
#include <bgfx/platform.h>
#include <SDL3/SDL_timer.h>

#include "embeddedShaders.h"
#include "window.h"

namespace {

// The winding of a model's triangles that faces away from the eye (its back,
// not drawn unless its material says both sides), and in a mirrored copy
constexpr uint64_t kCullBack = BGFX_STATE_CULL_CW;
constexpr uint64_t kCullMirrored = BGFX_STATE_CULL_CCW;

// What bgfx tells the program: only the screenshots are kept (as .bmp files,
// requestScreenshot); the rest is left as bgfx does it
struct RendererCallback : public bgfx::CallbackI {
    void fatal(const char*, uint16_t, bgfx::Fatal::Enum, const char*) override {}
    void traceVargs(const char*, uint16_t, const char*, va_list) override {}
    void profilerBegin(const char*, uint32_t, const char*, uint16_t) override {}
    void profilerBeginLiteral(const char*, uint32_t, const char*, uint16_t) override {}
    void profilerEnd() override {}
    uint32_t cacheReadSize(uint64_t) override { return 0; }
    bool cacheRead(uint64_t, void*, uint32_t) override { return false; }
    void cacheWrite(uint64_t, const void*, uint32_t) override {}
    void captureBegin(uint32_t, uint32_t, uint32_t, bgfx::TextureFormat::Enum, bool) override {}
    void captureEnd() override {}
    void captureFrame(const void*, uint32_t) override {}
    // The frame as 32-bit BGRA rows, the first at the top unless yflip
    void screenShot(const char* path, uint32_t width, uint32_t height, uint32_t pitch, const void* data, uint32_t,
                    bool yflip) override
    {
        FILE* file = std::fopen(path, "wb");
        if (!file)
            return;
        const uint32_t rowSize = width * 4, imageSize = rowSize * height;
        uint8_t header[54] = { 'B', 'M' };
        auto put32 = [&](int at, uint32_t value) { std::memcpy(header + at, &value, 4); };
        put32(2, 54 + imageSize);
        put32(10, 54);
        put32(14, 40);
        put32(18, width);
        put32(22, height);  // rows from the bottom
        header[26] = 1;
        header[28] = 32;
        put32(34, imageSize);
        std::fwrite(header, 1, sizeof(header), file);
        const uint8_t* rows = static_cast<const uint8_t*>(data);
        std::vector<uint8_t> row(rowSize);
        for (uint32_t k = 0; k < height; k++) {
            const uint32_t from = yflip ? k : height - 1 - k;  // the bottom row first
            std::memcpy(row.data(), rows + size_t(from) * pitch, rowSize);
            for (uint32_t x = 0; x < width; x++)
                row[4 * x + 3] = 0xFF;  // opaque
            std::fwrite(row.data(), 1, rowSize, file);
        }
        std::fclose(file);
    }
};
RendererCallback s_callback;

struct PictureVertex {
    float x, y, z;
    float u, v;
};

struct OverlayVertex {
    float x, y, z;
    float u, v;
    uint32_t colour;
};

// The two versions of a texture: in the dark and lit
enum PictureKind { Dark, Lit, PictureKinds };

// A pair of textures (dark and lit), kept here too: after a change of
// renderer they are uploaded again
struct TexturePair {
    std::vector<uint32_t> colours[PictureKinds];
    int width = 0, height = 0;
    bool changed = false;
    bgfx::TextureHandle handles[PictureKinds] = { BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE };
    int handleWidth = 0, handleHeight = 0;

    void set(int w, int h, const uint32_t* dark, const uint32_t* lit)
    {
        if (!dark || !lit || w <= 0 || h <= 0)
            return;  // nothing to show: the last picture stays
        const size_t count = size_t(w) * h;
        colours[Dark].assign(dark, dark + count);
        colours[Lit].assign(lit, lit + count);
        width = w;
        height = h;
        changed = true;
    }

    void destroy()
    {
        for (bgfx::TextureHandle& handle : handles) {
            if (bgfx::isValid(handle))
                bgfx::destroy(handle);
            handle = BGFX_INVALID_HANDLE;
        }
        handleWidth = handleHeight = 0;
    }

    void upload()
    {
        if (!changed || colours[Dark].empty())
            return;
        if (handleWidth != width || handleHeight != height)
            destroy();
        for (int kind = 0; kind < PictureKinds; kind++) {
            if (!bgfx::isValid(handles[kind]))
                handles[kind] = bgfx::createTexture2D(uint16_t(width), uint16_t(height), false, 1,
                                                      bgfx::TextureFormat::RGBA8,
                                                      BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            bgfx::updateTexture2D(handles[kind], 0, 0, 0, 0, uint16_t(width), uint16_t(height),
                                  bgfx::copy(colours[kind].data(), uint32_t(colours[kind].size() * sizeof(uint32_t))));
        }
        handleWidth = width;
        handleHeight = height;
        changed = false;
    }

    bool ready() const { return bgfx::isValid(handles[Dark]) && bgfx::isValid(handles[Lit]); }
};

// Depth of the 3D meshes: what is nearer or farther from the camera is not drawn
constexpr float kNear = 10.0f;
constexpr float kFar = 100000.0f;

bgfx::VertexLayout s_textureLayout;  // position + texture place (pictures and meshes)
bgfx::VertexLayout s_modelLayout;    // position + normal + texture place (models)
bgfx::VertexLayout s_overlayLayout;  // position + texture place + colour (the layer over everything)
bgfx::ProgramHandle s_pictureProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle s_foregroundProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle s_modelProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle s_overlayProgram = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_overlaySampler = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_modelSampler = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_samplers[PictureKinds] = { BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE };
bgfx::UniformHandle s_lightUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_spotPlaceUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_spotAimUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_spotColourUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_pointPlaceUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_pointColourUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_cameraUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_frameUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_highlightUniform = BGFX_INVALID_HANDLE;
int s_width = 0, s_height = 0;
// The size drawn at this frame: the window's, or the image of the chosen
// height (s_renderHeight, 0 none) scaled to the window afterwards
int s_drawWidth = 0, s_drawHeight = 0;
int s_renderHeight = 0;
bool s_started = false;

TexturePair s_picture;
// Mask of the foreground: one byte a pixel, kept for a change of renderer
std::vector<uint8_t> s_mask;
int s_maskWidth = 0, s_maskHeight = 0;
bool s_maskChanged = false;
bool s_maskSmooth = false;  // the player's mask: read smoothly, its edge blended (ours)
bool s_fineFlashlight = false;  // ours: the image of the light worked out at each pixel, 4 times larger
bool s_anisotropic = false;     // ours: the models' textures with mipmaps and anisotropic filtering
bool s_filmGrain = false;       // ours: the film grain over the game
bgfx::ProgramHandle s_grainProgram = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_grainUniform = BGFX_INVALID_HANDLE;
// Ours: the flashlight's beam seen in the air (setBeamInAir); the image it
// is drawn in (640 x 480, added over the scene), its program and numbers
bool s_airBeam = false;
bgfx::FrameBufferHandle s_air = BGFX_INVALID_HANDLE;
uint16_t s_airScale = 1;  // how much finer than 640 x 480 it is
bgfx::ProgramHandle s_airProgram = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_airUniform = BGFX_INVALID_HANDLE;
bgfx::TextureHandle s_maskTexture = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_maskSampler = BGFX_INVALID_HANDLE;
std::vector<MeshVertex> s_foregroundPoints;
std::vector<uint32_t> s_foregroundTriangles;
// The same split: the room's and the objects' (only where the mask says)
std::vector<uint32_t> s_roomTriangles, s_objectTriangles;
std::vector<ModelPoint> s_modelPoints;
std::vector<ModelPart> s_modelParts;
// Textures of the model (kept for a change of renderer) and a grey one for
// the parts without texture
std::vector<ModelImage> s_modelImages;
std::vector<bgfx::TextureHandle> s_modelTextures;
bool s_modelTexturesChanged = false;
bgfx::TextureHandle s_greyTexture = BGFX_INVALID_HANDLE;
float s_focal = 0.0f;
bool s_highlight = false;
// The layer over everything: its image (kept for a change of renderer), a
// white one for the plain rectangles, and what it shows
std::vector<uint32_t> s_overlayPixels;
int s_overlayWidth = 0, s_overlayHeight = 0;
bool s_overlayChanged = false;
bool s_overlaySmooth = false;  // its image blends the nearest pixels
bgfx::TextureHandle s_overlayTexture = BGFX_INVALID_HANDLE;
bgfx::TextureHandle s_whiteTexture = BGFX_INVALID_HANDLE;
std::vector<OverlayRect> s_overlayRects;
std::vector<OverlayShape> s_overlayShapes;
// The glows: their image and rectangles, added as light
std::vector<uint32_t> s_glowPixels;
int s_glowWidth = 0, s_glowHeight = 0;
bool s_glowChanged = false;
bgfx::TextureHandle s_glowTexture = BGFX_INVALID_HANDLE;
std::vector<OverlayRect> s_glowRects;
std::vector<GlowQuad> s_glowQuads;
float s_bandHeight = 0;  // the cinema bands
// 16:9 (setWideView): how the picture fills the window, the row in the
// middle, and the scene's picture in the window at the last frame (as
// fractions of the window: left, top, width, height)
WideView s_wideView = WideView::Off;
float s_wideCenterY = 240.0f;
float s_scenePlace[4] = { 0, 0, 1, 1 };
// The picture small (kSidesWidth x kSidesHeight), for the blurred sides
constexpr int kSidesWidth = 32, kSidesHeight = 24;
bool s_sidesStale = true;
bgfx::TextureHandle s_sidesTexture = BGFX_INVALID_HANDLE;
float s_shake[2] = {};   // the scene shaken, in pixels of the picture
float s_fadeBlack = 0, s_fadeWhite = 0;
bgfx::UniformHandle s_shakeUniform = BGFX_INVALID_HANDLE;
// The models' light and the shadows
float s_ambient[4] = { 0.16f, 0.16f, 0.16f, 0 };
bgfx::UniformHandle s_ambientUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_lookUniform = BGFX_INVALID_HANDLE;
std::vector<float> s_shadowTriangles;
float s_shadowDarkness = 0;
// The shadow volumes: x, y, z in camera space, three points a triangle
std::vector<float> s_shadowVolumes;

// Light everywhere, and the flashlight (shaders/flashlight.sh)
float s_lightEverywhere = 1.0f;
float s_flash = 0.0f;
float s_spotPlace[4] = {}, s_spotAim[4] = { 0, 1, 0, 625 }, s_spotColour[4] = { 1, 1, 1, 10000 };
float s_airPlace[4] = {};  // ours: where the beam in the air starts (the lens)
bool s_mirrorOn = false;
float s_mirrorRect[4] = {};
float s_mirrorSpotPlace[4] = {}, s_mirrorSpotAim[4] = {};
// The mirror's glass: its mask (of the rectangle) and its texture
std::vector<uint8_t> s_glass;
int s_glassWidth = 0, s_glassHeight = 0;
bool s_glassChanged = false;
bgfx::TextureHandle s_glassTexture = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_glassSampler = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_glassUniform = BGFX_INVALID_HANDLE;
// The lights of type 2 over the scene: xyz place, w reach squared; rgb colour, w 1 if on
float s_pointPlace[kMaxSceneLights][4] = {}, s_pointColour[kMaxSceneLights][4] = {};
bool s_pointLightsOn = false;

// The views: the image of the light (the scene's mesh lit at its points,
// with its own depth); the soft shadows' image, blurred across and down; the
// picture lit by the light; then the models, the foreground and the layer
// over everything
// kClearView only clears the whole target before the picture's view, whose
// clear Vulkan and Direct3D 12 keep inside its scissor (the bands beside the
// picture would keep whatever that memory held)
constexpr bgfx::ViewId kBeamView = 0, kShadowView = 1, kShadowAcrossView = 2, kShadowDownView = 3, kAirView = 4,
                       kClearView = 5, kPictureView = 6, kModelView = 7, kScreenView = 8, kGrainView = 9, kUiView = 10;

// Our menus' layer (setUiLayer) and its texture
std::vector<UiPoint> s_uiPoints;
std::vector<uint32_t> s_uiIndices;
std::vector<UiPart> s_uiParts;
std::vector<uint32_t> s_uiImage;
int s_uiImageWidth = 0, s_uiImageHeight = 0;
bool s_uiImageChanged = false;
bgfx::TextureHandle s_uiTexture = BGFX_INVALID_HANDLE;

// The image of the chosen height everything is drawn into, with its depth
// and stencil, and its size
bgfx::FrameBufferHandle s_scaled = BGFX_INVALID_HANDLE;
int s_scaledWidth = 0, s_scaledHeight = 0;
int s_antialiasing = 0;        // samples a pixel asked for (0 off)
uint64_t s_scaledSamples = 0;  // the multisampling flag s_scaled was made with

// The image of the light: 640 x 480 like the pictures, with depth. Black when off
constexpr uint16_t kBeamWidth = 640, kBeamHeight = 480;
bgfx::FrameBufferHandle s_beam = BGFX_INVALID_HANDLE;
// With the player's backgrounds (ours) the light's image four times as big:
// at the game's size its edges (an object seen only lit, as a coffin) are
// steps of the game's pixels over a sharp picture
constexpr uint16_t kBigBeamScale = 4;
bgfx::FrameBufferHandle s_bigBeam = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle s_beamProgram = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_beamSampler = BGFX_INVALID_HANDLE;
bgfx::TextureHandle s_blackTexture = BGFX_INVALID_HANDLE;

// The soft shadows (ours, setSoftShadows): the shadows drawn into an image of
// their own at half the size (red: inside a shadow volume, green: under a
// shadow on the floor), blurred across, then down, and the
// scene darkened by it where the game darkens it
bool s_softShadows = true;
bgfx::FrameBufferHandle s_shadowImages[3] = { BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE };
int s_shadowWidth = 0, s_shadowHeight = 0;
bgfx::ProgramHandle s_shadowProgram = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_shadowSampler = BGFX_INVALID_HANDLE, s_shadowUniform = BGFX_INVALID_HANDLE,
                    s_shadowDarkUniform = BGFX_INVALID_HANDLE;
// How soft: the blur's step, in pixels of the game's 640 x 480 picture
constexpr float kShadowSoftness = 1.0f;
// What a shadow volume leaves of the colour (FUN_00497509: grey 0.65)
constexpr float kVolumeShadowKeeps = 0xA6 / 255.0f;
// The soft shadows a little darker than the game's (the player's taste: a
// horror game, its shadows must be seen)
constexpr float kSoftShadowDarker = 1.15f;

void destroyShadowImages()
{
    for (bgfx::FrameBufferHandle& image : s_shadowImages) {
        if (bgfx::isValid(image))
            bgfx::destroy(image);
        image = BGFX_INVALID_HANDLE;
    }
    s_shadowWidth = s_shadowHeight = 0;
}

// The three images of the soft shadows at that size (the first with its
// depth and stencil, for the shadow volumes)
void makeShadowImages(int width, int height)
{
    if (width == s_shadowWidth && height == s_shadowHeight && bgfx::isValid(s_shadowImages[0]))
        return;
    destroyShadowImages();
    const uint64_t flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    bgfx::TextureHandle drawn[2] = {
        bgfx::createTexture2D(uint16_t(width), uint16_t(height), false, 1, bgfx::TextureFormat::RGBA8, flags),
        bgfx::createTexture2D(uint16_t(width), uint16_t(height), false, 1, bgfx::TextureFormat::D24S8,
                              BGFX_TEXTURE_RT_WRITE_ONLY)
    };
    s_shadowImages[0] = bgfx::createFrameBuffer(2, drawn, true);
    for (int k = 1; k < 3; k++) {
        bgfx::TextureHandle blurred =
            bgfx::createTexture2D(uint16_t(width), uint16_t(height), false, 1, bgfx::TextureFormat::RGBA8, flags);
        s_shadowImages[k] = bgfx::createFrameBuffer(1, &blurred, true);
    }
    s_shadowWidth = width;
    s_shadowHeight = height;
}

void destroyGlassTexture()
{
    if (bgfx::isValid(s_glassTexture))
        bgfx::destroy(s_glassTexture);
    s_glassTexture = BGFX_INVALID_HANDLE;
}

// Uploads the mirror's glass, read smoothly (it is finer than the picture)
void uploadGlass()
{
    if (!s_glassChanged)
        return;
    destroyGlassTexture();
    if (!s_glass.empty())
        s_glassTexture = bgfx::createTexture2D(uint16_t(s_glassWidth), uint16_t(s_glassHeight), false, 1,
                                               bgfx::TextureFormat::R8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                               bgfx::copy(s_glass.data(), uint32_t(s_glass.size())));
    s_glassChanged = false;
}

void destroyMaskTexture()
{
    if (bgfx::isValid(s_maskTexture))
        bgfx::destroy(s_maskTexture);
    s_maskTexture = BGFX_INVALID_HANDLE;
}

// Uploads the mask, read pixel by pixel (no smoothing: its pieces lie side by
// side on the sheet and must not mix); the player's, big, read smoothly (they
// mix only half a pixel of theirs at the pieces' sides)
void uploadMask()
{
    if (!s_maskChanged)
        return;
    destroyMaskTexture();
    if (!s_mask.empty())
        s_maskTexture = bgfx::createTexture2D(uint16_t(s_maskWidth), uint16_t(s_maskHeight), false, 1,
                                              bgfx::TextureFormat::R8,
                                              BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP
                                                  | (s_maskSmooth ? 0 : BGFX_SAMPLER_POINT),
                                              bgfx::copy(s_mask.data(), uint32_t(s_mask.size())));
    s_maskChanged = false;
}

void destroyModelTextures()
{
    for (bgfx::TextureHandle& texture : s_modelTextures)
        if (bgfx::isValid(texture))
            bgfx::destroy(texture);
    s_modelTextures.clear();
}

void uploadModelTextures()
{
    if (!s_modelTexturesChanged)
        return;
    destroyModelTextures();
    for (const ModelImage& image : s_modelImages) {
        if (!s_anisotropic) {
            s_modelTextures.push_back(bgfx::createTexture2D(
                uint16_t(image.size), uint16_t(image.size), false, 1, bgfx::TextureFormat::RGBA8,
                BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                bgfx::copy(image.rgba.data(), uint32_t(image.rgba.size() * sizeof(uint32_t)))));
            continue;
        }
        // Ours: every half size down to 1 (each pixel the mean of four),
        // read with anisotropic filtering: sharp seen from the side, no
        // shimmer far away
        std::vector<uint32_t> levels(image.rgba);
        std::vector<uint32_t> level(image.rgba);
        for (int size = image.size; size > 1;) {
            const int half = size / 2;
            std::vector<uint32_t> smaller(size_t(half) * size_t(half));
            for (int y = 0; y < half; y++)
                for (int x = 0; x < half; x++) {
                    uint32_t out = 0;
                    for (int c = 0; c < 32; c += 8) {
                        uint32_t sum = 0;
                        for (int k = 0; k < 4; k++)
                            sum += level[size_t(2 * y + k / 2) * size_t(size) + size_t(2 * x + k % 2)] >> c & 0xFF;
                        out |= ((sum + 2) / 4) << c;
                    }
                    smaller[size_t(y) * size_t(half) + size_t(x)] = out;
                }
            levels.insert(levels.end(), smaller.begin(), smaller.end());
            level.swap(smaller);
            size = half;
        }
        s_modelTextures.push_back(bgfx::createTexture2D(
            uint16_t(image.size), uint16_t(image.size), true, 1, bgfx::TextureFormat::RGBA8,
            BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC,
            bgfx::copy(levels.data(), uint32_t(levels.size() * sizeof(uint32_t)))));
    }
    s_modelTexturesChanged = false;
}

bgfx::RendererType::Enum toBgfx(RendererChoice choice)
{
    switch (choice) {
    case RendererChoice::Direct3D12: return bgfx::RendererType::Direct3D12;
    case RendererChoice::Vulkan: return bgfx::RendererType::Vulkan;
    case RendererChoice::OpenGL: return bgfx::RendererType::OpenGL;
    case RendererChoice::Metal: return bgfx::RendererType::Metal;
    case RendererChoice::OpenGLES: return bgfx::RendererType::OpenGLES;
    case RendererChoice::Direct3D11: return bgfx::RendererType::Direct3D11;
    case RendererChoice::Auto:
    default: return toBgfx(defaultRendererChoice());
    }
}

// Size of the 4:3 picture in the middle of the window, as a fraction of the
// window (1 on the side that fills it)
void pictureScale(int windowWidth, int windowHeight, float& sx, float& sy)
{
    sx = sy = 1.0f;
    const float window = float(windowWidth) / float(windowHeight);
    if (window > 4.0f / 3.0f)
        sx = (4.0f / 3.0f) / window;
    else
        sy = window / (4.0f / 3.0f);
}

void destroyHandle(bgfx::UniformHandle& handle)
{
    if (bgfx::isValid(handle))
        bgfx::destroy(handle);
    handle = BGFX_INVALID_HANDLE;
}

void destroyHandle(bgfx::ProgramHandle& handle)
{
    if (bgfx::isValid(handle))
        bgfx::destroy(handle);
    handle = BGFX_INVALID_HANDLE;
}

// A transient copy of those points for this frame. False if there is no room
template <typename Vertex>
bool copyPoints(const std::vector<Vertex>& points, const bgfx::VertexLayout& layout,
                bgfx::TransientVertexBuffer& out)
{
    const uint32_t count = uint32_t(points.size());
    if (count == 0 || bgfx::getAvailTransientVertexBuffer(count, layout) < count)
        return false;
    bgfx::allocTransientVertexBuffer(&out, count, layout);
    std::memcpy(out.data, points.data(), count * sizeof(Vertex));
    return true;
}

// Sets those points and triangles for the next draw, if there is room
bool setTriangles(const bgfx::TransientVertexBuffer& points, const std::vector<uint32_t>& triangles)
{
    const uint32_t count = uint32_t(triangles.size());
    if (count == 0 || bgfx::getAvailTransientIndexBuffer(count, true) < count)
        return false;
    bgfx::TransientIndexBuffer indices;
    bgfx::allocTransientIndexBuffer(&indices, count, true);
    std::memcpy(indices.data, triangles.data(), count * sizeof(uint32_t));
    bgfx::setVertexBuffer(0, &points);
    bgfx::setIndexBuffer(&indices);
    return true;
}

// A rectangle over the whole of a view with the soft shadows' program:
// blurring an image of them (dark null) or darkening the scene by the blurred
// one (multiplied: the program gives what is kept), with that stencil test
void drawSoftShadow(bgfx::ViewId view, bgfx::TextureHandle image, const float shadow[4], const float* dark,
                    uint32_t stencil)
{
    const OverlayVertex c[4] = { { -1, 1, 0, 0, 0, 0xFFFFFFFFu }, { 1, 1, 0, 1, 0, 0xFFFFFFFFu },
                                 { -1, -1, 0, 0, 1, 0xFFFFFFFFu }, { 1, -1, 0, 1, 1, 0xFFFFFFFFu } };
    const std::vector<OverlayVertex> points = { c[0], c[1], c[2], c[2], c[1], c[3] };
    bgfx::TransientVertexBuffer buffer;
    if (!copyPoints(points, s_overlayLayout, buffer))
        return;
    const float noDark[4] = {};
    bgfx::setVertexBuffer(0, &buffer);
    bgfx::setTexture(0, s_shadowSampler, image);
    bgfx::setUniform(s_shadowUniform, shadow);
    bgfx::setUniform(s_shadowDarkUniform, dark ? dark : noDark);
    if (dark) {
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_SRC_COLOR));
        if (stencil != 0)
            bgfx::setStencil(stencil);
    } else
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
    bgfx::submit(view, s_shadowProgram);
}

void destroyOverlayTexture()
{
    if (bgfx::isValid(s_overlayTexture))
        bgfx::destroy(s_overlayTexture);
    s_overlayTexture = BGFX_INVALID_HANDLE;
}

// Uploads the layer's image, read pixel by pixel (sharp letters) or smooth
void uploadOverlayImage()
{
    if (!s_overlayChanged)
        return;
    destroyOverlayTexture();
    if (!s_overlayPixels.empty())
        s_overlayTexture = bgfx::createTexture2D(
            uint16_t(s_overlayWidth), uint16_t(s_overlayHeight), false, 1, bgfx::TextureFormat::RGBA8,
            BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | (s_overlaySmooth ? 0 : BGFX_SAMPLER_POINT),
            bgfx::copy(s_overlayPixels.data(), uint32_t(s_overlayPixels.size() * sizeof(uint32_t))));
    s_overlayChanged = false;
}

// Draws the rectangles that are (or are not) textured, with an image (else
// plain white) and a way of blending, over the picture placed at sx, sy of the
// window (as pictureScale)
void drawRects(const std::vector<OverlayRect>& rects, bool textured, bgfx::TextureHandle texture, uint64_t blend,
               float sx, float sy, float offsetY = 0.0f)
{
    std::vector<OverlayVertex> points;
    for (const OverlayRect& r : rects) {
        if (r.textured != textured)
            continue;
        // The corners in pixels of the picture, then in the window
        auto corner = [&](float x, float y, float u, float v) {
            return OverlayVertex{ -sx + 2.0f * sx * x / 640.0f, sy + offsetY - 2.0f * sy * y / 480.0f, 0, u, v, r.colour };
        };
        const float width = r.hairline && s_drawWidth > 0 ? 640.0f / (sx * float(s_drawWidth)) : r.width;
        const OverlayVertex a = corner(r.x, r.y, r.u0, r.v0);
        OverlayVertex b = corner(r.x + width, r.y, r.u1, r.v0);
        const OverlayVertex c = corner(r.x, r.y + r.height, r.u0, r.v1);
        OverlayVertex d = corner(r.x + width, r.y + r.height, r.u1, r.v1);
        if (r.colourRight != 0)
            b.colour = d.colour = r.colourRight;
        points.insert(points.end(), { a, b, c, c, b, d });
    }
    bgfx::TextureHandle image = textured ? texture : s_whiteTexture;
    bgfx::TransientVertexBuffer buffer;
    if (points.empty() || !bgfx::isValid(image) || !copyPoints(points, s_overlayLayout, buffer))
        return;
    bgfx::setVertexBuffer(0, &buffer);
    bgfx::setTexture(0, s_overlaySampler, image);
    bgfx::setState(BGFX_STATE_WRITE_RGB | blend);
    bgfx::submit(kModelView, s_overlayProgram);
}

// The layer's rectangles under the glows, or the others
// Our menus' layer, over everything at the window's pixels
// Ours: how strong the haze of the flashlight's beam in the air is
constexpr float kHazeStrength = 0.8f;

// Draws the beam's haze into the image of the air; it, or none (no beam
// this frame). From the big image of the light (its depth at a finer
// grain), twice as fine: where a model cuts the haze its edge is not a
// staircase of the 640 x 480 grid
bgfx::TextureHandle drawAir(bgfx::TextureHandle beam, bool fine)
{
    if (!s_airBeam || s_spotPlace[3] <= 0.0f || s_focal <= 0.0f || !bgfx::isValid(beam) || !bgfx::isValid(s_airProgram))
        return BGFX_INVALID_HANDLE;
    const uint16_t scale = fine ? 2 : 1;
    if (bgfx::isValid(s_air) && s_airScale != scale) {
        bgfx::destroy(s_air);
        s_air = BGFX_INVALID_HANDLE;
    }
    if (!bgfx::isValid(s_air)) {
        bgfx::TextureHandle image = bgfx::createTexture2D(kBeamWidth * scale, kBeamHeight * scale, false, 1,
                                                          bgfx::TextureFormat::RGBA8,
                                                          BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        s_air = bgfx::createFrameBuffer(1, &image, true);
        s_airScale = scale;
    }
    bgfx::setViewFrameBuffer(kAirView, s_air);
    bgfx::setViewRect(kAirView, 0, 0, kBeamWidth * scale, kBeamHeight * scale);
    bgfx::touch(kAirView);
    const uint32_t white = 0xFFFFFFFFu;
    const OverlayVertex c[4] = { { -1, 1, 0, 0, 0, white }, { 1, 1, 0, 1, 0, white },
                                 { -1, -1, 0, 0, 1, white }, { 1, -1, 0, 1, 1, white } };
    const std::vector<OverlayVertex> whole = { c[0], c[1], c[2], c[2], c[1], c[3] };
    bgfx::TransientVertexBuffer buffer;
    if (copyPoints(whole, s_overlayLayout, buffer)) {
        // Its four depths a quarter of its pixel from its middle: the centres
        // of the 2 x 2 texels of the big image of the light under it
        const float apart = fine ? 0.25f / float(kBeamWidth * scale) : 0.0f;
        const float haze[4] = { s_focal, kHazeStrength, 0.0f, apart };
        bgfx::setVertexBuffer(0, &buffer);
        bgfx::setTexture(2, s_beamSampler, beam);
        bgfx::setUniform(s_airUniform, haze);
        bgfx::setUniform(s_spotPlaceUniform, s_airPlace);  // its cone from the lens
        bgfx::setUniform(s_spotAimUniform, s_spotAim);
        bgfx::setUniform(s_spotColourUniform, s_spotColour);
        bgfx::setState(BGFX_STATE_WRITE_RGB);
        bgfx::submit(kAirView, s_airProgram);
    }
    return bgfx::getTexture(s_air, 0);
}

// The film grain (ours, as in Alone in the Dark: Classic Reborn) over the
// whole window, under our menus: 3.5 % strong, new 24 times a second (by the
// clock: the same at any frame rate), a pixel big up to 1200 lines high and
// two above. Its light half added, its dark half taken away
void drawFilmGrain()
{
    if (!s_filmGrain || !bgfx::isValid(s_grainProgram))
        return;
    bgfx::setViewFrameBuffer(kGrainView, BGFX_INVALID_HANDLE);
    bgfx::setViewRect(kGrainView, 0, 0, uint16_t(s_width), uint16_t(s_height));
    bgfx::touch(kGrainView);
    const double seconds = double(SDL_GetTicksNS()) / 1e9;
    const float frame = float(std::fmod(std::floor(seconds * 24.0), 1000.0));
    const uint32_t white = 0xFFFFFFFFu;
    const OverlayVertex c[4] = { { -1, 1, 0, 0, 0, white }, { 1, 1, 0, 1, 0, white },
                                 { -1, -1, 0, 0, 1, white }, { 1, -1, 0, 1, 1, white } };
    for (int half = 0; half < 2; half++) {
        std::vector<OverlayVertex> points = { c[0], c[1], c[2], c[2], c[1], c[3] };
        bgfx::TransientVertexBuffer buffer;
        if (!copyPoints(points, s_overlayLayout, buffer))
            return;
        const float grain[4] = { 0.035f, frame, s_height > 1200 ? 2.0f : 1.0f, half == 0 ? 1.0f : -1.0f };
        bgfx::setVertexBuffer(0, &buffer);
        bgfx::setUniform(s_grainUniform, grain);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD
                       | (half == 1 ? BGFX_STATE_BLEND_EQUATION_REVSUB : 0));
        bgfx::submit(kGrainView, s_grainProgram);
    }
}

void drawUiLayer()
{
    if (s_uiImageChanged) {
        if (bgfx::isValid(s_uiTexture))
            bgfx::destroy(s_uiTexture);
        s_uiTexture = bgfx::createTexture2D(uint16_t(s_uiImageWidth), uint16_t(s_uiImageHeight), false, 1,
                                            bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                            bgfx::copy(s_uiImage.data(), uint32_t(s_uiImage.size() * 4)));
        s_uiImageChanged = false;
    }
    if (s_uiParts.empty() || !bgfx::isValid(s_uiTexture) || s_width <= 0 || s_height <= 0)
        return;
    bgfx::setViewFrameBuffer(kUiView, BGFX_INVALID_HANDLE);
    bgfx::setViewRect(kUiView, 0, 0, uint16_t(s_width), uint16_t(s_height));
    bgfx::touch(kUiView);
    const uint32_t count = uint32_t(s_uiPoints.size());
    if (count == 0 || bgfx::getAvailTransientVertexBuffer(count, s_overlayLayout) < count
        || bgfx::getAvailTransientIndexBuffer(uint32_t(s_uiIndices.size()), true) < s_uiIndices.size())
        return;
    bgfx::TransientVertexBuffer vertices;
    bgfx::allocTransientVertexBuffer(&vertices, count, s_overlayLayout);
    auto* out = reinterpret_cast<OverlayVertex*>(vertices.data);
    for (uint32_t k = 0; k < count; k++) {
        const UiPoint& p = s_uiPoints[k];
        out[k] = { 2.0f * p.x / float(s_width) - 1.0f, 1.0f - 2.0f * p.y / float(s_height), 0, p.u, p.v, p.colour };
    }
    bgfx::TransientIndexBuffer indices;
    bgfx::allocTransientIndexBuffer(&indices, uint32_t(s_uiIndices.size()), true);
    std::memcpy(indices.data, s_uiIndices.data(), s_uiIndices.size() * sizeof(uint32_t));
    for (const UiPart& part : s_uiParts) {
        const float left = std::max(0.0f, part.clip[0]), top = std::max(0.0f, part.clip[1]);
        const float right = std::min(float(s_width), part.clip[2]), bottom = std::min(float(s_height), part.clip[3]);
        if (right <= left || bottom <= top || part.indexCount == 0)
            continue;
        bgfx::setScissor(uint16_t(left), uint16_t(top), uint16_t(right - left), uint16_t(bottom - top));
        bgfx::setVertexBuffer(0, &vertices);
        bgfx::setIndexBuffer(&indices, part.firstIndex, part.indexCount);
        bgfx::setTexture(0, s_overlaySampler, s_uiTexture);
        // Colour only: a see-through part (F1's darkening) must not make the
        // window itself see-through (fullscreen Vulkan showed the desktop)
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ALPHA);
        bgfx::submit(kUiView, s_overlayProgram);
    }
}

void drawOverlay(bool textured, bool underGlows, float sx, float sy)
{
    std::vector<OverlayRect> rects;
    for (const OverlayRect& r : s_overlayRects)
        if (r.underGlows == underGlows && !r.added)
            rects.push_back(r);
    if (!rects.empty())
        drawRects(rects, textured, s_overlayTexture, BGFX_STATE_BLEND_ALPHA, sx, sy);
}

void uploadGlowImage()
{
    if (!s_glowChanged)
        return;
    if (bgfx::isValid(s_glowTexture))
        bgfx::destroy(s_glowTexture);
    s_glowTexture = BGFX_INVALID_HANDLE;
    if (!s_glowPixels.empty())
        s_glowTexture = bgfx::createTexture2D(
            uint16_t(s_glowWidth), uint16_t(s_glowHeight), false, 1, bgfx::TextureFormat::RGBA8,
            BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
            bgfx::copy(s_glowPixels.data(), uint32_t(s_glowPixels.size() * sizeof(uint32_t))));
    s_glowChanged = false;
}

} // namespace

namespace {

struct RendererName {
    RendererChoice choice;
    const char* key;
    const char* name;
};

// This system's, the first the default
#if defined(_WIN32)
const RendererName kRenderers[] = {
    { RendererChoice::Direct3D11, "d3d11", "Direct3D 11" },
    { RendererChoice::Direct3D12, "d3d12", "Direct3D 12" },
    { RendererChoice::Vulkan, "vulkan", "Vulkan" },
};
#elif defined(__ANDROID__)
// Phones: Vulkan, or OpenGL ES 3.0 where its driver fails
const RendererName kRenderers[] = {
    { RendererChoice::Vulkan, "vulkan", "Vulkan" },
    { RendererChoice::OpenGLES, "opengles", "OpenGL ES" },
};
#elif defined(__APPLE__)
// Apple's own (its OpenGL is old and Vulkan would need MoltenVK)
const RendererName kRenderers[] = {
    { RendererChoice::Metal, "metal", "Metal" },
};
#else
const RendererName kRenderers[] = {
    { RendererChoice::Vulkan, "vulkan", "Vulkan" },
    { RendererChoice::OpenGL, "opengl", "OpenGL" },
};
#endif
constexpr int kRendererCount = int(sizeof(kRenderers) / sizeof(kRenderers[0]));

// Its place in the list; Auto and one not of this system: the first
int rendererIndex(RendererChoice choice)
{
    for (int k = 0; k < kRendererCount; k++)
        if (kRenderers[k].choice == choice)
            return k;
    return 0;
}

} // namespace

RendererChoice defaultRendererChoice()
{
    return kRenderers[0].choice;
}

RendererChoice parseRendererChoice(const char* name)
{
    if (name)
        for (const RendererName& renderer : kRenderers)
            if (std::strcmp(name, renderer.key) == 0)
                return renderer.choice;
    return RendererChoice::Auto;
}

RendererChoice nextRendererChoice(RendererChoice choice)
{
    return kRenderers[(rendererIndex(choice) + 1) % kRendererCount].choice;
}

RendererChoice previousRendererChoice(RendererChoice choice)
{
    return kRenderers[(rendererIndex(choice) + kRendererCount - 1) % kRendererCount].choice;
}

const char* rendererChoiceKey(RendererChoice choice)
{
    return kRenderers[rendererIndex(choice)].key;
}

const char* rendererChoiceName(RendererChoice choice)
{
    return kRenderers[rendererIndex(choice)].name;
}

namespace {
bool s_verticalSync = true;
void* s_nativeWindow = nullptr;  // the surface bgfx draws on (Android changes it)
bool s_verticalSyncShown = true;  // the one bgfx has
int s_frameLimit = 0;
uint64_t s_nextFrame = 0;  // nanoseconds (SDL_GetTicksNS) the next frame may be shown at

uint32_t resetFlags()
{
    // The most anisotropy the card has, for the samplers that ask for it
    return (s_verticalSync ? BGFX_RESET_VSYNC : BGFX_RESET_NONE) | BGFX_RESET_MAXANISOTROPY;
}

// Waits until the frame's time is over at the limit of frames a second
void keepFrameLimit()
{
    if (s_frameLimit <= 0) {
        s_nextFrame = 0;
        return;
    }
    const uint64_t period = 1000000000ull / uint64_t(s_frameLimit);
    uint64_t now = SDL_GetTicksNS();
    if (s_nextFrame > now)
        SDL_DelayPrecise(s_nextFrame - now);
    now = SDL_GetTicksNS();
    // The next one a period on; never more than a period behind (after a
    // slow frame it does not hurry to catch up)
    s_nextFrame = std::max(s_nextFrame + period, now);
    if (s_nextFrame > now + period)
        s_nextFrame = now + period;
}
}  // namespace

void setVerticalSync(bool on)
{
    s_verticalSync = on;
}

void setFrameLimit(int framesPerSecond)
{
    s_frameLimit = std::max(framesPerSecond, 0);
}

void setRenderHeight(int height)
{
    s_renderHeight = std::max(height, 0);
}

void setAntialiasing(int samples)
{
    s_antialiasing = std::max(samples, 0);
}

bool initRenderer(RendererChoice choice, int width, int height)
{
    // bgfx is built without a render thread (BGFX_CONFIG_MULTITHREADED off):
    // calling renderFrame before init, as before, cannot be done again after
    // a shutdown (its check fails in Debug)
    bgfx::Init init;
    init.type = toBgfx(choice);
    const NativeWindow native = nativeWindow();
    init.platformData.ndt = native.display;
    init.platformData.nwh = native.window;
    s_nativeWindow = native.window;
    if (native.wayland)
        init.platformData.type = bgfx::NativeWindowHandleType::Wayland;
    init.resolution.width = uint32_t(width);
    init.resolution.height = uint32_t(height);
    init.resolution.reset = resetFlags();
    init.callback = &s_callback;
    s_verticalSyncShown = s_verticalSync;
    if (!bgfx::init(init))
        return false;
    s_started = true;
    s_width = width;
    s_height = height;
    bgfx::setViewClear(kClearView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL, 0x000000FF, 1.0f, 0);
    bgfx::setViewClear(kPictureView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL, 0x000000FF, 1.0f, 0);
    // The stencil is kept: the shadow volumes counted in it in the picture's view
    bgfx::setViewClear(kModelView, BGFX_CLEAR_DEPTH, 0x000000FF, 1.0f, 0);
    // In the order they are given: picture, beam; model, foreground, layer
    bgfx::setViewMode(kPictureView, bgfx::ViewMode::Sequential);
    bgfx::setViewMode(kModelView, bgfx::ViewMode::Sequential);
    bgfx::setViewClear(kScreenView, BGFX_CLEAR_COLOR, 0x000000FF, 1.0f, 0);
    bgfx::setViewMode(kUiView, bgfx::ViewMode::Sequential);
    s_textureLayout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .end();
    s_modelLayout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord1, 3, bgfx::AttribType::Float)
        .end();
    s_pictureProgram = loadShaderProgram("picture");
    s_foregroundProgram = loadShaderProgram("foreground");
    s_modelProgram = loadShaderProgram("model");
    s_overlayProgram = loadShaderProgram("overlay");
    s_grainProgram = loadShaderProgram("grain");
    s_grainUniform = bgfx::createUniform("u_grain", bgfx::UniformType::Vec4);
    s_airProgram = loadShaderProgram("air");
    s_airUniform = bgfx::createUniform("u_air", bgfx::UniformType::Vec4);
    bgfx::setViewClear(kAirView, BGFX_CLEAR_COLOR, 0x000000FF, 1.0f, 0);
    bgfx::setViewMode(kAirView, bgfx::ViewMode::Sequential);
    s_overlayLayout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
        .end();
    s_overlaySampler = bgfx::createUniform("s_overlay", bgfx::UniformType::Sampler);
    const uint32_t white = 0xFFFFFFFFu;
    s_whiteTexture = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, 0, bgfx::copy(&white, 4));
    s_overlayChanged = true;
    s_modelSampler = bgfx::createUniform("s_texture", bgfx::UniformType::Sampler);
    const uint32_t grey = 0xFFB0B0B0u;
    s_greyTexture = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, 0, bgfx::copy(&grey, 4));
    s_modelTexturesChanged = true;
    s_samplers[Dark] = bgfx::createUniform("s_dark", bgfx::UniformType::Sampler);
    s_samplers[Lit] = bgfx::createUniform("s_lit", bgfx::UniformType::Sampler);
    s_maskSampler = bgfx::createUniform("s_mask", bgfx::UniformType::Sampler);
    s_lightUniform = bgfx::createUniform("u_light", bgfx::UniformType::Vec4);
    s_spotPlaceUniform = bgfx::createUniform("u_spotPlace", bgfx::UniformType::Vec4);
    s_spotAimUniform = bgfx::createUniform("u_spotAim", bgfx::UniformType::Vec4);
    s_spotColourUniform = bgfx::createUniform("u_spotColour", bgfx::UniformType::Vec4);
    s_pointPlaceUniform = bgfx::createUniform("u_pointPlace", bgfx::UniformType::Vec4, uint16_t(kMaxSceneLights));
    s_pointColourUniform = bgfx::createUniform("u_pointColour", bgfx::UniformType::Vec4, uint16_t(kMaxSceneLights));
    s_cameraUniform = bgfx::createUniform("u_camera", bgfx::UniformType::Vec4);
    s_shakeUniform = bgfx::createUniform("u_shake", bgfx::UniformType::Vec4);
    s_frameUniform = bgfx::createUniform("u_frame", bgfx::UniformType::Vec4);
    s_highlightUniform = bgfx::createUniform("u_highlight", bgfx::UniformType::Vec4);
    s_ambientUniform = bgfx::createUniform("u_ambient", bgfx::UniformType::Vec4);
    s_lookUniform = bgfx::createUniform("u_look", bgfx::UniformType::Vec4);
    s_glassSampler = bgfx::createUniform("s_glass", bgfx::UniformType::Sampler);
    s_glassUniform = bgfx::createUniform("u_glass", bgfx::UniformType::Vec4);
    s_glassChanged = true;

    s_beamProgram = loadShaderProgram("beam");
    s_beamSampler = bgfx::createUniform("s_beam", bgfx::UniformType::Sampler);
    const uint32_t black = 0xFF000000u;
    s_blackTexture = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, 0, bgfx::copy(&black, 4));
    {
        const uint64_t flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        bgfx::TextureHandle a[2] = {
            bgfx::createTexture2D(kBeamWidth, kBeamHeight, false, 1, bgfx::TextureFormat::RGBA8, flags),
            bgfx::createTexture2D(kBeamWidth, kBeamHeight, false, 1, bgfx::TextureFormat::D24S8, BGFX_TEXTURE_RT_WRITE_ONLY)
        };
        s_beam = bgfx::createFrameBuffer(2, a, true);
    }
    bgfx::setViewClear(kBeamView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x000000FF, 1.0f, 0);
    bgfx::setViewMode(kBeamView, bgfx::ViewMode::Sequential);
    s_shadowProgram = loadShaderProgram("shadow");
    s_shadowSampler = bgfx::createUniform("s_shadow", bgfx::UniformType::Sampler);
    s_shadowUniform = bgfx::createUniform("u_shadow", bgfx::UniformType::Vec4);
    s_shadowDarkUniform = bgfx::createUniform("u_shadowDark", bgfx::UniformType::Vec4);
    bgfx::setViewClear(kShadowView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL, 0x00000000, 1.0f, 0);
    bgfx::setViewMode(kShadowView, bgfx::ViewMode::Sequential);
    s_picture.changed = s_maskChanged = true;
    return bgfx::isValid(s_pictureProgram) && bgfx::isValid(s_foregroundProgram) && bgfx::isValid(s_modelProgram)
           && bgfx::isValid(s_overlayProgram) && bgfx::isValid(s_beamProgram);
}

void shutdownRenderer()
{
    if (!s_started)
        return;
    s_picture.destroy();
    if (bgfx::isValid(s_sidesTexture))
        bgfx::destroy(s_sidesTexture);
    s_sidesTexture = BGFX_INVALID_HANDLE;
    s_sidesStale = true;
    destroyMaskTexture();
    destroyHandle(s_maskSampler);
    for (bgfx::UniformHandle& sampler : s_samplers)
        destroyHandle(sampler);
    destroyHandle(s_lightUniform);
    destroyHandle(s_spotPlaceUniform);
    destroyHandle(s_pointPlaceUniform);
    destroyHandle(s_pointColourUniform);
    destroyHandle(s_spotAimUniform);
    destroyHandle(s_spotColourUniform);
    destroyHandle(s_cameraUniform);
    destroyHandle(s_shakeUniform);
    destroyHandle(s_frameUniform);
    destroyHandle(s_highlightUniform);
    destroyHandle(s_ambientUniform);
    destroyHandle(s_lookUniform);
    destroyHandle(s_grainUniform);
    destroyHandle(s_airUniform);
    if (bgfx::isValid(s_airProgram))
        bgfx::destroy(s_airProgram);
    s_airProgram = BGFX_INVALID_HANDLE;
    if (bgfx::isValid(s_air))
        bgfx::destroy(s_air);
    s_air = BGFX_INVALID_HANDLE;
    if (bgfx::isValid(s_grainProgram))
        bgfx::destroy(s_grainProgram);
    s_grainProgram = BGFX_INVALID_HANDLE;

    destroyHandle(s_beamProgram);
    destroyHandle(s_beamSampler);
    destroyShadowImages();
    destroyHandle(s_shadowProgram);
    destroyHandle(s_shadowSampler);
    destroyHandle(s_shadowUniform);
    destroyHandle(s_shadowDarkUniform);
    if (bgfx::isValid(s_blackTexture))
        bgfx::destroy(s_blackTexture);
    s_blackTexture = BGFX_INVALID_HANDLE;
    if (bgfx::isValid(s_beam))
        bgfx::destroy(s_beam);
    s_beam = BGFX_INVALID_HANDLE;
    if (bgfx::isValid(s_bigBeam))
        bgfx::destroy(s_bigBeam);
    s_bigBeam = BGFX_INVALID_HANDLE;
    if (bgfx::isValid(s_scaled))
        bgfx::destroy(s_scaled);
    s_scaled = BGFX_INVALID_HANDLE;
    s_scaledWidth = s_scaledHeight = 0;
    destroyHandle(s_pictureProgram);
    destroyHandle(s_foregroundProgram);
    destroyHandle(s_modelProgram);
    destroyHandle(s_modelSampler);
    destroyHandle(s_glassSampler);
    destroyHandle(s_glassUniform);
    destroyGlassTexture();
    if (bgfx::isValid(s_uiTexture))
        bgfx::destroy(s_uiTexture);
    s_uiTexture = BGFX_INVALID_HANDLE;
    s_uiImageChanged = !s_uiImage.empty();
    destroyHandle(s_overlayProgram);
    destroyHandle(s_overlaySampler);
    destroyOverlayTexture();
    if (bgfx::isValid(s_glowTexture))
        bgfx::destroy(s_glowTexture);
    s_glowTexture = BGFX_INVALID_HANDLE;
    s_glowChanged = true;
    if (bgfx::isValid(s_whiteTexture))
        bgfx::destroy(s_whiteTexture);
    s_whiteTexture = BGFX_INVALID_HANDLE;
    destroyModelTextures();
    if (bgfx::isValid(s_greyTexture))
        bgfx::destroy(s_greyTexture);
    s_greyTexture = BGFX_INVALID_HANDLE;
    bgfx::shutdown();
    s_started = false;
}

const char* rendererName()
{
    return s_started ? bgfx::getRendererName(bgfx::getRendererType()) : "none";
}

void setPictures(int width, int height, const uint32_t* dark, const uint32_t* lit)
{
    s_picture.set(width, height, dark, lit);
    s_sidesStale = true;
}

void setWideView(WideView view, float centerY)
{
    s_wideView = view;
    s_wideCenterY = centerY;
}

void setLight(float everywhere)
{
    s_lightEverywhere = everywhere;
}

void setFlash(float strength)
{
    s_flash = std::clamp(strength, 0.0f, 1.0f);
}

void setFlashlight(bool on, const float place[3], const float aim[3], float reach, float coneSquared,
                   const float* colour)
{
    for (int k = 0; k < 3; k++) {
        s_spotPlace[k] = place[k];
        s_spotAim[k] = aim[k];
        s_spotColour[k] = colour ? colour[k] : 1.0f;
    }
    s_spotPlace[3] = on ? 1.0f : 0.0f;
    s_spotAim[3] = reach;
    s_spotColour[3] = coneSquared;
}

void setMirror(bool on, const float rect[4], const float spotPlace[3], const float spotAim[3])
{
    s_mirrorOn = on;
    for (int k = 0; k < 3; k++) {
        s_mirrorSpotPlace[k] = spotPlace[k];
        s_mirrorSpotAim[k] = spotAim[k];
    }
    for (int k = 0; k < 4; k++)
        s_mirrorRect[k] = rect[k];
}

void setMirrorGlass(const uint8_t* mask, int width, int height)
{
    if (mask && width > 0 && height > 0)
        s_glass.assign(mask, mask + size_t(width) * size_t(height));
    else
        s_glass.clear();
    s_glassWidth = s_glass.empty() ? 0 : width;
    s_glassHeight = s_glass.empty() ? 0 : height;
    s_glassChanged = true;
}

void setSceneLights(const std::vector<SceneLight>& lights)
{
    s_pointLightsOn = false;
    for (size_t k = 0; k < kMaxSceneLights; k++) {
        const bool on = k < lights.size() && lights[k].reach > 0.0f;
        for (int i = 0; i < 3; i++) {
            s_pointPlace[k][i] = on ? lights[k].place[i] : 0.0f;
            s_pointColour[k][i] = on ? lights[k].colour[i] : 0.0f;
        }
        s_pointPlace[k][3] = on ? lights[k].reach * lights[k].reach : 1.0f;
        s_pointColour[k][3] = on ? 1.0f : 0.0f;
        s_pointLightsOn = s_pointLightsOn || on;
    }
}

void setCameraFocal(float focal)
{
    s_focal = focal;
}

void setBeamInAir(bool on, const float lens[3])
{
    s_airBeam = on;
    for (int k = 0; k < 3; k++)
        s_airPlace[k] = lens[k];
    s_airPlace[3] = 1.0f;
}

void setForegroundMesh(const std::vector<MeshVertex>& points, const std::vector<uint32_t>& triangles,
                       size_t roomCount, int width, int height, const uint8_t* mask, bool smoothMask)
{
    s_foregroundPoints = points;
    s_foregroundTriangles = triangles;
    s_roomTriangles.assign(triangles.begin(), triangles.begin() + std::min(roomCount, triangles.size()));
    s_objectTriangles.assign(triangles.begin() + std::min(roomCount, triangles.size()), triangles.end());
    s_mask.assign(mask, mask + size_t(width) * height);
    s_maskWidth = width;
    s_maskHeight = height;
    s_maskSmooth = smoothMask;
    s_maskChanged = true;
}

void setFineFlashlight(bool on)
{
    s_fineFlashlight = on;
}

void setFilmGrain(bool on)
{
    s_filmGrain = on;
}

void setAnisotropicFiltering(bool on)
{
    if (on != s_anisotropic)
        s_modelTexturesChanged = true;
    s_anisotropic = on;
}

void setModelTextures(const std::vector<ModelImage>& textures)
{
    s_modelImages = textures;
    s_modelTexturesChanged = true;
}

void setModel(const std::vector<ModelPoint>& points, const std::vector<ModelPart>& parts)
{
    s_modelPoints = points;
    s_modelParts = parts;
}

void setOverlayImage(int width, int height, const uint32_t* rgba, bool smooth)
{
    s_overlaySmooth = smooth;
    s_overlayPixels.assign(rgba, rgba + size_t(width) * height);
    s_overlayWidth = width;
    s_overlayHeight = height;
    s_overlayChanged = true;
}

void setGlowImage(int width, int height, const uint32_t* rgba)
{
    s_glowPixels.assign(rgba, rgba + size_t(width) * size_t(height));
    s_glowWidth = width;
    s_glowHeight = height;
    s_glowChanged = true;
}

void setModelLight(const float ambient[3])
{
    for (int k = 0; k < 3; k++)
        s_ambient[k] = ambient[k];
}

void setShadows(const std::vector<float>& triangles, float darkness)
{
    s_shadowTriangles = triangles;
    s_shadowDarkness = darkness;
}

void setSoftShadows(bool on)
{
    s_softShadows = on;
}

void setShadowVolumes(const std::vector<float>& triangles)
{
    s_shadowVolumes = triangles;
}

void setCinemaBands(float height)
{
    s_bandHeight = height;
}

void setSceneShake(float x, float y)
{
    s_shake[0] = x;
    s_shake[1] = y;
}

void setSceneFade(float black, float white)
{
    s_fadeBlack = std::clamp(black, 0.0f, 1.0f);
    s_fadeWhite = std::clamp(white, 0.0f, 1.0f);
}

void setGlowQuads(const std::vector<GlowQuad>& quads)
{
    s_glowQuads = quads;
}

void setGlows(const std::vector<OverlayRect>& rects)
{
    s_glowRects = rects;
}

void setOverlayShapes(const std::vector<OverlayShape>& shapes)
{
    s_overlayShapes = shapes;
}

void setOverlay(const std::vector<OverlayRect>& rects)
{
    s_overlayRects = rects;
}

void setForegroundHighlight(bool on)
{
    s_highlight = on;
}

bool pictureFromWindow(float windowX, float windowY, float& x, float& y)
{
    if (s_width <= 0 || s_height <= 0)
        return false;
    float sx, sy;
    pictureScale(s_width, s_height, sx, sy);
    x = (windowX - (1.0f - sx) * 0.5f * float(s_width)) / (sx * float(s_width));
    y = (windowY - (1.0f - sy) * 0.5f * float(s_height)) / (sy * float(s_height));
    return x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f;
}

bool sceneFromWindow(float windowX, float windowY, float& x, float& y)
{
    if (s_width <= 0 || s_height <= 0 || s_scenePlace[2] <= 0.0f || s_scenePlace[3] <= 0.0f)
        return false;
    x = (windowX / float(s_width) - s_scenePlace[0]) / s_scenePlace[2];
    y = (windowY / float(s_height) - s_scenePlace[1]) / s_scenePlace[3];
    return x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f;
}

void drawFrame(int windowWidth, int windowHeight)
{
    if (!s_started || windowWidth <= 0 || windowHeight <= 0)
        return;
    bool surfaceChanged = false;
#if defined(__ANDROID__)
    // Back from the background (a call, another app), Android gives the
    // window a new surface: bgfx draws on it after a reset
    const NativeWindow native = nativeWindow();
    if (native.window && native.window != s_nativeWindow) {
        bgfx::PlatformData data;
        data.nwh = native.window;
        bgfx::setPlatformData(data);
        s_nativeWindow = native.window;
        surfaceChanged = true;
    }
#endif
    if (surfaceChanged || windowWidth != s_width || windowHeight != s_height
        || s_verticalSync != s_verticalSyncShown) {
        bgfx::reset(uint32_t(windowWidth), uint32_t(windowHeight), resetFlags());
        s_verticalSyncShown = s_verticalSync;
        s_width = windowWidth;
        s_height = windowHeight;
    }
    s_picture.upload();
    uploadMask();
    uploadModelTextures();
    uploadOverlayImage();
    uploadGlowImage();

    // With a height chosen or the edges smoothed, everything is drawn into an
    // image of that height (or the window's) and the window's shape, then
    // scaled to the window. Smoothed: the image and its depth and stencil
    // multisampled (the shadows' edges too), resolved by bgfx to be shown
    const uint64_t samples = s_antialiasing >= 8   ? BGFX_TEXTURE_RT_MSAA_X8
                             : s_antialiasing >= 4 ? BGFX_TEXTURE_RT_MSAA_X4
                             : s_antialiasing >= 2 ? BGFX_TEXTURE_RT_MSAA_X2
                                                   : 0;
    const bool scaled = (s_renderHeight > 0 && s_renderHeight != windowHeight) || samples != 0;
    if (scaled) {
        const int height = s_renderHeight > 0 ? std::min(s_renderHeight, 4320) : windowHeight;
        const int width = std::max(int(float(height) * float(windowWidth) / float(windowHeight) + 0.5f), 1);
        if (width != s_scaledWidth || height != s_scaledHeight || samples != s_scaledSamples
            || !bgfx::isValid(s_scaled)) {
            if (bgfx::isValid(s_scaled))
                bgfx::destroy(s_scaled);
            const uint64_t rt = samples != 0 ? samples : BGFX_TEXTURE_RT;
            bgfx::TextureHandle a[2] = {
                bgfx::createTexture2D(uint16_t(width), uint16_t(height), false, 1, bgfx::TextureFormat::BGRA8,
                                      rt | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP),
                bgfx::createTexture2D(uint16_t(width), uint16_t(height), false, 1, bgfx::TextureFormat::D24S8,
                                      rt | BGFX_TEXTURE_RT_WRITE_ONLY)
            };
            s_scaled = bgfx::createFrameBuffer(2, a, true);
            s_scaledWidth = width;
            s_scaledHeight = height;
            s_scaledSamples = samples;
        }
        windowWidth = width;
        windowHeight = height;
    }
    const bgfx::FrameBufferHandle target = scaled ? s_scaled : bgfx::FrameBufferHandle(BGFX_INVALID_HANDLE);
    bgfx::setViewFrameBuffer(kClearView, target);
    bgfx::setViewFrameBuffer(kPictureView, target);
    bgfx::setViewFrameBuffer(kModelView, target);
    s_drawWidth = windowWidth;
    s_drawHeight = windowHeight;

    bgfx::setViewRect(kClearView, 0, 0, uint16_t(windowWidth), uint16_t(windowHeight));
    bgfx::touch(kClearView);
    bgfx::setViewRect(kPictureView, 0, 0, uint16_t(windowWidth), uint16_t(windowHeight));
    bgfx::setViewRect(kModelView, 0, 0, uint16_t(windowWidth), uint16_t(windowHeight));
    bgfx::touch(kPictureView);
    bgfx::touch(kModelView);

    // Our layer (texts, menus) in the 4:3 box in the middle; the scene there
    // too, or enlarged to the width of a wide window while playing (16:9:
    // offsetY moves it up or down, in clip space)
    float boxX, boxY;
    pictureScale(windowWidth, windowHeight, boxX, boxY);
    float sx = boxX, sy = boxY, offsetY = 0.0f;
    float left = (1.0f - sx) * 0.5f * float(windowWidth);
    float top = (1.0f - sy) * 0.5f * float(windowHeight);
    float pictureWidth = sx * float(windowWidth), pictureHeight = sy * float(windowHeight);
    if (s_wideView == WideView::Zoomed && boxX < 0.999f) {
        // The 4:3 picture at the width of the window, up to 16:9 (wider, the
        // sides blurred beyond it, as outside play)
        const float window = float(windowWidth) / float(windowHeight);
        sx = std::min(1.0f, (16.0f / 9.0f) / window);
        sy = boxY / boxX * sx;
        pictureWidth = sx * float(windowWidth);
        left = 0.5f * (float(windowWidth) - pictureWidth);
        pictureHeight = sy * float(windowHeight);
        top = 0.5f * float(windowHeight) - std::clamp(s_wideCenterY, 0.0f, 480.0f) / 480.0f * pictureHeight;
        top = std::clamp(top, float(windowHeight) - pictureHeight, 0.0f);
        offsetY = 1.0f - 2.0f * (top + 0.5f * pictureHeight) / float(windowHeight);
    }
    s_scenePlace[0] = left / float(windowWidth);
    s_scenePlace[1] = top / float(windowHeight);
    s_scenePlace[2] = pictureWidth / float(windowWidth);
    s_scenePlace[3] = pictureHeight / float(windowHeight);
    // Nothing is drawn outside the picture (the game's screen is only its
    // 640 x 480): a model near the camera no longer spills over the black
    // bands at the sides
    const uint16_t clipX = uint16_t(std::lround(left)), clipY = uint16_t(std::lround(std::max(top, 0.0f)));
    const uint16_t clipWidth = uint16_t(std::lround(left + pictureWidth) - clipX);
    const uint16_t clipHeight =
        uint16_t(std::lround(std::min(top + pictureHeight, float(windowHeight))) - clipY);
    bgfx::setViewScissor(kPictureView, clipX, clipY, clipWidth, clipHeight);
    bgfx::setViewScissor(kModelView, clipX, clipY, clipWidth, clipHeight);
    // For the shaders: the flash over the whole picture (x), the light everywhere (w)
    const float light[4] = { s_flash, 0, 0, s_lightEverywhere };
    // Where the picture is in the window, in pixels
    const float frame[4] = { left, top, pictureWidth, pictureHeight };
    // Camera space to the window: x and z over the depth y, as the game projects
    // (the focal is in pixels of the game's 640 x 480 picture, also when the
    // player's picture is larger)
    const float camera[4] = { s_picture.width > 0 ? s_focal / (0.5f * 640.0f) * sx : 0.0f,
                              s_picture.height > 0 ? s_focal / (0.5f * 480.0f) * sy : 0.0f,
                              kFar / (kFar - kNear), -kNear * kFar / (kFar - kNear) };
    const float highlight[4] = { s_highlight ? 1.0f : 0.0f, s_maskSmooth ? 1.0f : 0.0f, 0, 0 };
    // The scene shaken: in clip space for the shaders, in the window for the
    // foreground's look-up of the picture
    const float shakeX = 2.0f * sx * s_shake[0] / 640.0f, shakeY = -2.0f * sy * s_shake[1] / 480.0f + offsetY;
    const float shake[4] = { shakeX, shakeY, 0, 0 }, noShake[4] = {};
    // OpenGL's gl_FragCoord counts from the bottom of the window: there the
    // shaders get the top counted from the bottom and the height negative,
    // and their sums come out the same
    const bool fromBottom = bgfx::getCaps()->originBottomLeft;
    const float shakenTop = top + pictureHeight * s_shake[1] / 480.0f;
    const float shakenFrame[4] = { left + pictureWidth * s_shake[0] / 640.0f,
                                   fromBottom ? float(windowHeight) - shakenTop : shakenTop, pictureWidth,
                                   fromBottom ? -pictureHeight : pictureHeight };

    // The image of the light: the scene's mesh lit at each of its points and
    // spread across its triangles, as the game's vertex colours (the nearest
    // piece at each pixel; the objects of the foreground only where the mask
    // says)
    bgfx::TextureHandle beam = s_blackTexture;
    bgfx::TransientVertexBuffer meshPoints;
    if ((s_spotPlace[3] > 0.0f || s_pointLightsOn) && s_focal > 0.0f && s_picture.ready() && bgfx::isValid(s_maskTexture)
        && bgfx::isValid(s_beam)
        && copyPoints(s_foregroundPoints, s_textureLayout, meshPoints)) {
        const uint16_t scale = s_maskSmooth || s_fineFlashlight ? kBigBeamScale : 1;
        if (scale > 1 && !bgfx::isValid(s_bigBeam)) {
            const uint64_t flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
            bgfx::TextureHandle a[2] = {
                bgfx::createTexture2D(kBeamWidth * scale, kBeamHeight * scale, false, 1, bgfx::TextureFormat::RGBA8, flags),
                bgfx::createTexture2D(kBeamWidth * scale, kBeamHeight * scale, false, 1, bgfx::TextureFormat::D24S8,
                                      BGFX_TEXTURE_RT_WRITE_ONLY)
            };
            s_bigBeam = bgfx::createFrameBuffer(2, a, true);
        }
        const bgfx::FrameBufferHandle target = scale > 1 ? s_bigBeam : s_beam;
        bgfx::setViewFrameBuffer(kBeamView, target);
        bgfx::setViewRect(kBeamView, 0, 0, kBeamWidth * scale, kBeamHeight * scale);
        bgfx::touch(kBeamView);
        const float wholeCamera[4] = { s_focal / (0.5f * float(kBeamWidth)), s_focal / (0.5f * float(kBeamHeight)),
                                       kFar / (kFar - kNear), -kNear * kFar / (kFar - kNear) };
        const float fine = s_fineFlashlight ? 1.0f : 0.0f;
        const float roomEverywhere[4] = { 0, 1, 0, fine }, objectsOnly[4] = { 0, 1, 1, fine };
        for (int part = 0; part < 2; part++) {
            if (!setTriangles(meshPoints, part == 0 ? s_roomTriangles : s_objectTriangles))
                continue;
            bgfx::setTexture(2, s_maskSampler, s_maskTexture);
            bgfx::setUniform(s_cameraUniform, wholeCamera);
            bgfx::setUniform(s_shakeUniform, noShake);
            bgfx::setUniform(s_lightUniform, light);
            bgfx::setUniform(s_spotPlaceUniform, s_spotPlace);
            bgfx::setUniform(s_spotAimUniform, s_spotAim);
            bgfx::setUniform(s_spotColourUniform, s_spotColour);
            bgfx::setUniform(s_pointPlaceUniform, s_pointPlace, uint16_t(kMaxSceneLights));
            bgfx::setUniform(s_pointColourUniform, s_pointColour, uint16_t(kMaxSceneLights));
            bgfx::setUniform(s_highlightUniform, part == 0 ? roomEverywhere : objectsOnly);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
            bgfx::submit(kBeamView, s_beamProgram);
        }
        // Ours, for the beam seen in the air: the solid models' depth too
        // (only in the alpha: they hide the beam behind them)
        bgfx::TransientVertexBuffer modelDepthPoints;
        if (s_airBeam && s_spotPlace[3] > 0.0f && copyPoints(s_modelPoints, s_modelLayout, modelDepthPoints))
            for (const ModelPart& part : s_modelParts) {
                if (part.mirrored || part.glow || part.blend >= 0 || !setTriangles(modelDepthPoints, part.triangles))
                    continue;
                bgfx::setTexture(2, s_maskSampler, s_maskTexture);
                bgfx::setUniform(s_cameraUniform, wholeCamera);
                bgfx::setUniform(s_shakeUniform, noShake);
                bgfx::setUniform(s_highlightUniform, roomEverywhere);
                bgfx::setState(BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(kBeamView, s_beamProgram);
            }
        beam = bgfx::getTexture(target, 0);
    }
    // Ours: the beam seen in the air, from the image of the light (its depth)
    const bool fineBeam = bgfx::isValid(s_bigBeam) && beam.idx == bgfx::getTexture(s_bigBeam, 0).idx;
    const bgfx::TextureHandle air =
        drawAir(beam.idx != s_blackTexture.idx ? beam : bgfx::TextureHandle BGFX_INVALID_HANDLE, fineBeam);

    // 16:9 outside play: the picture blurred and darkened over the whole
    // window, under it (its small copy spread by the sampler). The picture's
    // view then clears no colour (a clear ignores its scissor: it would take
    // the sides away)
    const bool sides = (s_wideView == WideView::Sides ? boxX < 0.999f : s_wideView == WideView::Zoomed && sx < 0.999f)
                       && !s_picture.colours[Lit].empty();
    bgfx::setViewClear(kPictureView, (sides ? 0 : BGFX_CLEAR_COLOR) | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL, 0x000000FF,
                       1.0f, 0);
    if (sides) {
        if (s_sidesStale || !bgfx::isValid(s_sidesTexture)) {
            std::vector<uint32_t> small(size_t(kSidesWidth * kSidesHeight));
            const std::vector<uint32_t>& from = s_picture.colours[Lit];
            const int w = s_picture.width, h = s_picture.height;
            for (int y = 0; y < kSidesHeight; y++)
                for (int x = 0; x < kSidesWidth; x++) {
                    const int x0 = x * w / kSidesWidth, x1 = std::max((x + 1) * w / kSidesWidth, x0 + 1);
                    const int y0 = y * h / kSidesHeight, y1 = std::max((y + 1) * h / kSidesHeight, y0 + 1);
                    uint32_t sum[4] = {};
                    for (int yy = y0; yy < y1; yy += 2)
                        for (int xx = x0; xx < x1; xx += 2) {
                            const uint32_t c = from[size_t(yy) * size_t(w) + size_t(xx)];
                            for (int k = 0; k < 4; k++)
                                sum[k] += (c >> (8 * k)) & 0xFFu;
                        }
                    const uint32_t count = uint32_t(((y1 - y0 + 1) / 2) * ((x1 - x0 + 1) / 2));
                    uint32_t c = 0xFF000000u;
                    for (int k = 0; k < 3; k++)
                        c |= (sum[k] / std::max(count, 1u)) << (8 * k);
                    small[size_t(y * kSidesWidth + x)] = c;
                }
            if (!bgfx::isValid(s_sidesTexture))
                s_sidesTexture = bgfx::createTexture2D(kSidesWidth, kSidesHeight, false, 1, bgfx::TextureFormat::RGBA8,
                                                       BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            bgfx::updateTexture2D(s_sidesTexture, 0, 0, 0, 0, kSidesWidth, kSidesHeight,
                                  bgfx::copy(small.data(), uint32_t(small.size() * sizeof(uint32_t))));
            s_sidesStale = false;
        }
        // As wide as the window, the same shape: cut above and below
        std::vector<OverlayVertex> points;
        const float wideY = boxY / boxX;
        points = { { -1, wideY, 0, 0, 0, 0xFF505050u }, { 1, wideY, 0, 1, 0, 0xFF505050u },
                   { -1, -wideY, 0, 0, 1, 0xFF505050u }, { -1, -wideY, 0, 0, 1, 0xFF505050u },
                   { 1, wideY, 0, 1, 0, 0xFF505050u }, { 1, -wideY, 0, 1, 1, 0xFF505050u } };
        bgfx::TransientVertexBuffer buffer;
        if (copyPoints(points, s_overlayLayout, buffer)) {
            bgfx::setVertexBuffer(0, &buffer);
            bgfx::setTexture(0, s_overlaySampler, s_sidesTexture);
            bgfx::setState(BGFX_STATE_WRITE_RGB);
            bgfx::submit(kClearView, s_overlayProgram);
        }
    }

    if (s_picture.ready() && bgfx::getAvailTransientVertexBuffer(6, s_textureLayout) == 6) {
        bgfx::TransientVertexBuffer buffer;
        bgfx::allocTransientVertexBuffer(&buffer, 6, s_textureLayout);
        PictureVertex* v = reinterpret_cast<PictureVertex*>(buffer.data);
        const PictureVertex topLeft = { -sx + shakeX, sy + shakeY, 0, 0, 0 }, topRight = { sx + shakeX, sy + shakeY, 0, 1, 0 };
        const PictureVertex bottomLeft = { -sx + shakeX, -sy + shakeY, 0, 0, 1 }, bottomRight = { sx + shakeX, -sy + shakeY, 0, 1, 1 };
        v[0] = topLeft; v[1] = topRight; v[2] = bottomLeft;
        v[3] = bottomLeft; v[4] = topRight; v[5] = bottomRight;
        bgfx::setVertexBuffer(0, &buffer);
        bgfx::setTexture(0, s_samplers[Dark], s_picture.handles[Dark]);
        bgfx::setTexture(1, s_samplers[Lit], s_picture.handles[Lit]);
        bgfx::setTexture(2, s_beamSampler, beam);
        bgfx::setUniform(s_lightUniform, light);
        bgfx::setState(BGFX_STATE_WRITE_RGB);
        bgfx::submit(kPictureView, s_pictureProgram);
    }

    // The shadow volumes, as the game's (FUN_00489e00): the room's mesh gives
    // the depth (only that), then the volumes count in the stencil where they
    // are in front of it, their front faces up and their back faces down
    // (zpass); what is left above 0 is in a shadow
    const bool volumes = !s_shadowVolumes.empty() && s_focal > 0.0f && bgfx::isValid(s_maskTexture);
    const bool floorShadows = !s_shadowTriangles.empty() && s_shadowDarkness > 0.0f;
    // Soft (ours): the same shadows counted and drawn into an image of their
    // own, blurred, then the scene darkened by it (drawSoftShadow)
    const bool soft = s_softShadows && bgfx::isValid(s_shadowProgram) && (volumes || floorShadows);
    const bgfx::ViewId volumeView = soft ? kShadowView : kPictureView;
    if (soft) {
        makeShadowImages(std::max(windowWidth / 2, 1), std::max(windowHeight / 2, 1));
        bgfx::setViewFrameBuffer(kShadowView, s_shadowImages[0]);
        bgfx::setViewRect(kShadowView, 0, 0, uint16_t(s_shadowWidth), uint16_t(s_shadowHeight));
        bgfx::setViewScissor(kShadowView, uint16_t(clipX / 2), uint16_t(clipY / 2), uint16_t(clipWidth / 2),
                             uint16_t(clipHeight / 2));
        bgfx::touch(kShadowView);
    }
    if (volumes) {
        const float everywhere[4] = { 0, 1, 0, 0 }, objectsOnly[4] = { 0, 1, 1, 0 };
        bgfx::TransientVertexBuffer roomPoints;
        if (copyPoints(s_foregroundPoints, s_textureLayout, roomPoints))
            for (int part = 0; part < 2; part++) {
                if (!setTriangles(roomPoints, part == 0 ? s_roomTriangles : s_objectTriangles))
                    continue;
                bgfx::setTexture(2, s_maskSampler, s_maskTexture);
                bgfx::setUniform(s_cameraUniform, camera);
                bgfx::setUniform(s_shakeUniform, shake);
                bgfx::setUniform(s_highlightUniform, part == 0 ? everywhere : objectsOnly);
                bgfx::setState(BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(volumeView, s_beamProgram);
            }
        std::vector<PictureVertex> corners;
        corners.reserve(s_shadowVolumes.size() / 3);
        for (size_t k = 0; k + 2 < s_shadowVolumes.size(); k += 3)
            corners.push_back({ s_shadowVolumes[k], s_shadowVolumes[k + 1], s_shadowVolumes[k + 2], 0, 0 });
        bgfx::TransientVertexBuffer volumePoints;
        if (copyPoints(corners, s_textureLayout, volumePoints)) {
            bgfx::setVertexBuffer(0, &volumePoints);
            bgfx::setTexture(2, s_maskSampler, s_maskTexture);
            bgfx::setUniform(s_cameraUniform, camera);
            bgfx::setUniform(s_shakeUniform, shake);
            bgfx::setUniform(s_highlightUniform, everywhere);
            bgfx::setState(BGFX_STATE_DEPTH_TEST_LESS);
            const uint32_t count = BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_RMASK(0xFF)
                                   | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP;
            bgfx::setStencil(count | BGFX_STENCIL_OP_PASS_Z_INCR, count | BGFX_STENCIL_OP_PASS_Z_DECR);
            bgfx::submit(volumeView, s_beamProgram);
        }
    }

    // Soft: what is left counted is red in the shadows' image, the shadows on
    // the floor green (once where they overlap, as the game darkens each
    // pixel once); then blurred across and down
    if (soft) {
        const uint64_t largest = BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE)
                                 | BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_MAX);
        if (volumes) {
            const uint32_t red = 0xFF0000FFu;
            const OverlayVertex c[4] = { { -1, 1, 0, 0, 0, red }, { 1, 1, 0, 1, 0, red }, { -1, -1, 0, 0, 1, red },
                                         { 1, -1, 0, 1, 1, red } };
            const std::vector<OverlayVertex> points = { c[0], c[1], c[2], c[2], c[1], c[3] };
            bgfx::TransientVertexBuffer buffer;
            if (copyPoints(points, s_overlayLayout, buffer)) {
                bgfx::setVertexBuffer(0, &buffer);
                bgfx::setTexture(0, s_overlaySampler, s_whiteTexture);
                bgfx::setState(largest);
                bgfx::setStencil(BGFX_STENCIL_TEST_NOTEQUAL | BGFX_STENCIL_FUNC_REF(0) | BGFX_STENCIL_FUNC_RMASK(0xFF)
                                 | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_KEEP);
                bgfx::submit(kShadowView, s_overlayProgram);
            }
        }
        if (floorShadows) {
            std::vector<OverlayVertex> points;
            const uint32_t green = 0xFF00FF00u;  // where they are; their darkness when darkening
            for (size_t k = 0; k + 1 < s_shadowTriangles.size(); k += 2)
                points.push_back({ -sx + shakeX + 2.0f * sx * s_shadowTriangles[k] / 640.0f,
                                   sy + shakeY - 2.0f * sy * s_shadowTriangles[k + 1] / 480.0f, 0, 0, 0, green });
            bgfx::TransientVertexBuffer buffer;
            if (copyPoints(points, s_overlayLayout, buffer)) {
                bgfx::setVertexBuffer(0, &buffer);
                bgfx::setTexture(0, s_overlaySampler, s_whiteTexture);
                bgfx::setState(largest);
                bgfx::submit(kShadowView, s_overlayProgram);
            }
        }
        // The blur's step: so many pixels of the game's picture, in the
        // shadows' image (half the size of the drawing)
        const float step = kShadowSoftness * pictureHeight / 480.0f * 0.5f;
        const bgfx::ViewId blurViews[2] = { kShadowAcrossView, kShadowDownView };
        for (int k = 0; k < 2; k++) {
            bgfx::setViewFrameBuffer(blurViews[k], s_shadowImages[k + 1]);
            bgfx::setViewRect(blurViews[k], 0, 0, uint16_t(s_shadowWidth), uint16_t(s_shadowHeight));
            const float blur[4] = { k == 0 ? step / float(s_shadowWidth) : 0.0f,
                                    k == 1 ? step / float(s_shadowHeight) : 0.0f, 0, 0 };
            drawSoftShadow(blurViews[k], bgfx::getTexture(s_shadowImages[k], 0), blur, nullptr, 0);
        }
    }

    // The shadows on the floor, each pixel darkened once (the stencil counts).
    // Soft: by the blurred image, but not inside a shadow volume, as the game
    if (soft && floorShadows) {
        const float apply[4] = { 0, 0, 1, 0 }, dark[4] = { 0, std::clamp(s_shadowDarkness * kSoftShadowDarker, 0.0f, 1.0f), 0, 0 };
        drawSoftShadow(kModelView, bgfx::getTexture(s_shadowImages[2], 0), apply, dark, 0);
    } else if (floorShadows) {
        std::vector<OverlayVertex> points;
        const uint32_t colour = uint32_t(std::clamp(s_shadowDarkness, 0.0f, 1.0f) * 255.0f) << 24;
        for (size_t k = 0; k + 1 < s_shadowTriangles.size(); k += 2)
            points.push_back({ -sx + shakeX + 2.0f * sx * s_shadowTriangles[k] / 640.0f,
                               sy + shakeY - 2.0f * sy * s_shadowTriangles[k + 1] / 480.0f, 0, 0, 0, colour });
        bgfx::TransientVertexBuffer buffer;
        if (copyPoints(points, s_overlayLayout, buffer)) {
            bgfx::setVertexBuffer(0, &buffer);
            bgfx::setTexture(0, s_overlaySampler, s_whiteTexture);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ALPHA);
            bgfx::setStencil(BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(0) | BGFX_STENCIL_FUNC_RMASK(0xFF)
                             | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_INCR);
            bgfx::submit(kModelView, s_overlayProgram);
        }
    }

    // The room's mesh into the depth before the models, as the game draws it
    // (FUN_00489990: depth tested and written, not cleared before the models):
    // what of a model is under or behind it is hidden, as the hero up to the
    // waist in the water (its surface in the mesh, the floor he stands on
    // below it)
    bgfx::TransientVertexBuffer roomDepthPoints;
    if (s_focal > 0.0f && bgfx::isValid(s_maskTexture) && copyPoints(s_foregroundPoints, s_textureLayout, roomDepthPoints)
        && setTriangles(roomDepthPoints, s_roomTriangles)) {
        const float everywhere[4] = { 0, 1, 0, 0 };
        bgfx::setTexture(2, s_maskSampler, s_maskTexture);
        bgfx::setUniform(s_cameraUniform, camera);
        bgfx::setUniform(s_shakeUniform, shake);
        bgfx::setUniform(s_highlightUniform, everywhere);
        bgfx::setState(BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
        bgfx::submit(kModelView, s_beamProgram);
    }

    // The models: the solid parts now, the see-through ones (blended or
    // glowing: no depth written) after the foreground. The game draws the
    // whole mesh of the scene before its models (FUN_00489990, then
    // FUN_0042189a), so what is drawn without depth still goes over the
    // objects of the foreground it is in front of; here the foreground is
    // drawn after the solid models, and would cover those
    bgfx::TransientVertexBuffer modelPoints;
    const bool modelsReady = s_focal > 0.0f && copyPoints(s_modelPoints, s_modelLayout, modelPoints);
    uploadGlass();
    auto drawModelParts = [&](bool seeThrough) {
        if (!modelsReady)
            return;
        for (const ModelPart& part : s_modelParts) {
            if (part.mirrored && !s_mirrorOn)
                continue;
            if ((part.glow || part.blend >= 0) != seeThrough)
                continue;
            if (!setTriangles(modelPoints, part.triangles))
                continue;
            const bool textured = part.texture >= 0 && size_t(part.texture) < s_modelTextures.size();
            bgfx::setTexture(0, s_modelSampler, textured ? s_modelTextures[size_t(part.texture)] : s_greyTexture);
            bgfx::setUniform(s_cameraUniform, camera);
            bgfx::setUniform(s_shakeUniform, shake);
            bgfx::setUniform(s_lightUniform, light);
            if (part.mirrored) {
                // Only inside the mirror (the game's glScissor), by the beam
                // seen in it
                const float spotPlace[4] = { s_mirrorSpotPlace[0], s_mirrorSpotPlace[1], s_mirrorSpotPlace[2], s_spotPlace[3] };
                const float spotAim[4] = { s_mirrorSpotAim[0], s_mirrorSpotAim[1], s_mirrorSpotAim[2], s_spotAim[3] };
                bgfx::setUniform(s_spotPlaceUniform, spotPlace);
                bgfx::setUniform(s_spotAimUniform, spotAim);
                const float x0 = left + s_mirrorRect[0] / 640.0f * pictureWidth;
                const float y0 = top + s_mirrorRect[1] / 480.0f * pictureHeight;
                const float x1 = left + (s_mirrorRect[0] + s_mirrorRect[2]) / 640.0f * pictureWidth;
                const float y1 = top + (s_mirrorRect[1] + s_mirrorRect[3]) / 480.0f * pictureHeight;
                bgfx::setScissor(uint16_t(std::max(x0, 0.0f)), uint16_t(std::max(y0, 0.0f)),
                                 uint16_t(std::max(x1 - std::max(x0, 0.0f), 0.0f)), uint16_t(std::max(y1 - std::max(y0, 0.0f), 0.0f)));
                // And only on its glass (ours): the shader reads the glass's
                // mask where the pixel falls in the rectangle
                const bool glass = bgfx::isValid(s_glassTexture) && x1 > x0 && y1 > y0;
                // (counted from the bottom with OpenGL, as the foreground's frame)
                const float place[4] = { x0, fromBottom ? float(windowHeight) - y0 : y0, glass ? 1.0f / (x1 - x0) : 0.0f,
                                         glass ? (fromBottom ? -1.0f : 1.0f) / (y1 - y0) : 0.0f };
                bgfx::setUniform(s_glassUniform, place);
                bgfx::setTexture(1, s_glassSampler, glass ? s_glassTexture : s_whiteTexture);
            } else {
                bgfx::setUniform(s_spotPlaceUniform, s_spotPlace);
                bgfx::setUniform(s_spotAimUniform, s_spotAim);
                const float none[4] = {};
                bgfx::setUniform(s_glassUniform, none);
                bgfx::setTexture(1, s_glassSampler, s_whiteTexture);
            }
            bgfx::setUniform(s_spotColourUniform, s_spotColour);
            // A glow: w of the ambient says so to the shader
            const float ambient[4] = { s_ambient[0], s_ambient[1], s_ambient[2], part.glow ? 1.0f : 0.0f };
            bgfx::setUniform(s_ambientUniform, ambient);
            // Flat and how opaque (the game's alphas of its ways of blending)
            static const float kAlphas[4] = { 0x7F / 255.0f, 1.0f, 1.0f, 0x3F / 255.0f };
            const float look[4] = { part.flat ? 1.0f : 0.0f, part.blend >= 0 && part.blend < 4 ? kAlphas[part.blend] : 1.0f,
                                    s_fineFlashlight ? 1.0f : 0.0f, 0 };
            bgfx::setUniform(s_lookUniform, look);
            uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS;
            if (part.glow)
                state = BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD | BGFX_STATE_DEPTH_TEST_LESS;
            else if (part.blend >= 0) {
                // No depth written (glDepthMask 0), and the game's pair of
                // factors (its table: 0x302/0x302, 1/1, 0/0x301, 0x302/1)
                static const uint64_t kBlends[4] = {
                    BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_SRC_ALPHA),
                    BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE),
                    BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_INV_SRC_COLOR),
                    BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE),
                };
                state = BGFX_STATE_WRITE_RGB | BGFX_STATE_DEPTH_TEST_LESS | kBlends[std::clamp(part.blend, 0, 3)];
            }
            // Only the side facing the eye (the game's glCullFace(GL_BACK));
            // a mirrored copy is turned over, so its other side
            if (!part.bothSides)
                state |= part.mirrored ? kCullMirrored : kCullBack;
            bgfx::setState(state);
            // The models are kept out of the shadows (the game's stencil
            // set to 0x80 where they are drawn)
            if (volumes)
                bgfx::setStencil(BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(soft ? 1 : 0)
                                 | BGFX_STENCIL_FUNC_RMASK(0xFF) | BGFX_STENCIL_OP_FAIL_S_KEEP
                                 | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_REPLACE);
            bgfx::submit(kModelView, s_modelProgram);
        }
    };
    drawModelParts(false);

    bgfx::TransientVertexBuffer foregroundPoints;
    if (s_focal > 0.0f && s_picture.ready() && bgfx::isValid(s_maskTexture)
        && copyPoints(s_foregroundPoints, s_textureLayout, foregroundPoints)
        && setTriangles(foregroundPoints, s_foregroundTriangles)) {
        bgfx::setTexture(0, s_samplers[Dark], s_picture.handles[Dark]);
        bgfx::setTexture(1, s_samplers[Lit], s_picture.handles[Lit]);
        bgfx::setTexture(2, s_maskSampler, s_maskTexture);
        bgfx::setTexture(3, s_beamSampler, beam);
        bgfx::setUniform(s_cameraUniform, camera);
        bgfx::setUniform(s_shakeUniform, shake);
        bgfx::setUniform(s_lightUniform, light);
        bgfx::setUniform(s_spotPlaceUniform, s_spotPlace);
        bgfx::setUniform(s_spotAimUniform, s_spotAim);
        bgfx::setUniform(s_spotColourUniform, s_spotColour);
        bgfx::setUniform(s_frameUniform, shakenFrame);
        bgfx::setUniform(s_highlightUniform, highlight);
        // Its depth too: the particles behind it are hidden. A smooth mask
        // blends its edge over the models
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS
                       | (s_maskSmooth ? BGFX_STATE_BLEND_ALPHA : 0));
        bgfx::submit(kModelView, s_foregroundProgram);
    }
    drawModelParts(true);

    // Where a shadow volume was left counted: darkened to 0.65 (FUN_00497509:
    // grey 0.65 times what is there). Soft: by the blurred image, where no
    // model was drawn
    if (soft && volumes) {
        const float apply[4] = { 0, 0, 1, 0 }, dark[4] = { (1.0f - kVolumeShadowKeeps) * kSoftShadowDarker, 0, 0, 0 };
        drawSoftShadow(kModelView, bgfx::getTexture(s_shadowImages[2], 0), apply, dark,
                       BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(0) | BGFX_STENCIL_FUNC_RMASK(0xFF)
                           | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_KEEP);
    } else if (volumes) {
        const uint32_t grey = 0xFF000000u | 0xA6A6A6u;
        std::vector<OverlayVertex> points;
        const OverlayVertex c[4] = { { -1, 1, 0, 0, 0, grey }, { 1, 1, 0, 1, 0, grey }, { -1, -1, 0, 0, 1, grey },
                                     { 1, -1, 0, 1, 1, grey } };
        points.insert(points.end(), { c[0], c[1], c[2], c[2], c[1], c[3] });
        bgfx::TransientVertexBuffer buffer;
        if (copyPoints(points, s_overlayLayout, buffer)) {
            bgfx::setVertexBuffer(0, &buffer);
            bgfx::setTexture(0, s_overlaySampler, s_whiteTexture);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_SRC_COLOR));
            bgfx::setStencil(BGFX_STENCIL_TEST_NOTEQUAL | BGFX_STENCIL_FUNC_REF(0) | BGFX_STENCIL_FUNC_RMASK(0xFF)
                             | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_KEEP);
            bgfx::submit(kModelView, s_overlayProgram);
        }
    }

    // The part of the layer under the glows
    if (!s_overlayRects.empty()) {
        drawOverlay(false, true, boxX, boxY);
        drawOverlay(true, true, boxX, boxY);
    }

    // The glows: the particles (each its way of blending, in their order),
    // then the flare
    for (size_t first = 0; first < s_glowQuads.size() && bgfx::isValid(s_glowTexture);) {
        const int blend = std::clamp(s_glowQuads[first].blend, 0, 3);
        size_t end = first;
        while (end < s_glowQuads.size() && std::clamp(s_glowQuads[end].blend, 0, 3) == blend)
            end++;
        std::vector<OverlayVertex> points;
        points.reserve((end - first) * 6);
        for (size_t n = first; n < end; n++) {
            const GlowQuad& q = s_glowQuads[n];
            // The depth as cameraToClip gives it (kept short of the far plane)
            const auto clipDepth = [](float depth) {
                return depth > 0.0f
                           ? std::clamp(kFar / (kFar - kNear) - kNear * kFar / ((kFar - kNear) * depth), 0.0f, 0.99999f)
                           : 0.0f;
            };
            OverlayVertex c[4];
            for (int k = 0; k < 4; k++)
                c[k] = OverlayVertex{ -sx + shakeX + 2.0f * sx * q.x[k] / 640.0f, sy + shakeY - 2.0f * sy * q.y[k] / 480.0f,
                                      clipDepth(q.cornerDepth[k] > 0.0f ? q.cornerDepth[k] : q.depth),
                                      q.u[k], q.v[k], q.colour };
            points.insert(points.end(), { c[0], c[1], c[2], c[2], c[1], c[3] });
        }
        first = end;
        static const uint64_t kBlends[4] = {
            BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_SRC_ALPHA),
            BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE),
            BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_INV_SRC_COLOR),
            BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE),
        };
        bgfx::TransientVertexBuffer buffer;
        if (copyPoints(points, s_overlayLayout, buffer)) {
            bgfx::setVertexBuffer(0, &buffer);
            bgfx::setTexture(0, s_overlaySampler, s_glowTexture);
            bgfx::setState(BGFX_STATE_WRITE_RGB | kBlends[blend] | BGFX_STATE_DEPTH_TEST_LEQUAL);
            bgfx::submit(kModelView, s_overlayProgram);
        }
    }
    if (!s_glowRects.empty())
        drawRects(s_glowRects, true, s_glowTexture, BGFX_STATE_BLEND_ADD, sx, sy, offsetY);
    // Ours: the beam seen in the air, added (OpenGL keeps its image's bottom
    // row first)
    if (bgfx::isValid(air)) {
        const bool flip = bgfx::getCaps()->originBottomLeft;
        const std::vector<OverlayRect> haze = { { 0, 0, 640, 480, 0, flip ? 1.0f : 0.0f, 1, flip ? 0.0f : 1.0f, 0xFFFFFFFFu, true } };
        drawRects(haze, true, air, BGFX_STATE_BLEND_ADD, sx, sy, offsetY);
    }

    // The fade of the scene (FUN_004231a5): darkened (blend SRC_ALPHA,
    // SRC_ALPHA with black: the same as black over it) or white added
    if (s_fadeBlack > 0.0f) {
        const uint32_t alpha = uint32_t(s_fadeBlack * 255.0f + 0.5f) << 24;
        const std::vector<OverlayRect> fade = { { 0, 0, 640, 480, 0, 0, 1, 1, alpha, false } };
        drawRects(fade, false, s_whiteTexture, BGFX_STATE_BLEND_ALPHA, sx, sy, offsetY);
    }
    if (s_fadeWhite > 0.0f) {
        const uint32_t grey = uint32_t(s_fadeWhite * 255.0f + 0.5f);
        const std::vector<OverlayRect> fade = { { 0, 0, 640, 480, 0, 0, 1, 1, 0xFF000000u | grey * 0x010101u, false } };
        drawRects(fade, false, s_whiteTexture, BGFX_STATE_BLEND_ADD, sx, sy, offsetY);
    }

    // The cinema bands, over the scene and its glows
    if (s_bandHeight > 0.0f) {
        const std::vector<OverlayRect> bands = {
            { 0, 0, 640, s_bandHeight, 0, 0, 1, 1, 0xFF000000u, false },
            { 0, 480 - s_bandHeight, 640, s_bandHeight, 0, 0, 1, 1, 0xFF000000u, false },
        };
        drawRects(bands, false, s_whiteTexture, BGFX_STATE_BLEND_ALPHA, sx, sy, offsetY);
    }


    // The layer's triangles and lines, in runs of the same kind and blend
    // (under its rectangles, or over them)
    auto drawShapes = [&](bool overRects) {
        for (size_t first = 0; first < s_overlayShapes.size() && bgfx::isValid(s_whiteTexture);) {
            const OverlayShape& kind = s_overlayShapes[first];
            size_t end = first;
            std::vector<OverlayVertex> points;
            for (; end < s_overlayShapes.size() && s_overlayShapes[end].line == kind.line
                   && s_overlayShapes[end].blend == kind.blend && s_overlayShapes[end].overRects == kind.overRects;
                 end++)
                for (int k = 0; k < (kind.line ? 2 : 3); k++) {
                    const OverlayCorner& c = s_overlayShapes[end].corners[k];
                    const uint32_t colour = kind.blend == 2 ? (c.colour & 0xFFFFFFu) | 0x7F000000u : c.colour;
                    points.push_back({ -boxX + 2.0f * boxX * c.x / 640.0f, boxY - 2.0f * boxY * c.y / 480.0f, 0, 0.5f, 0.5f, colour });
                }
            first = end;
            if (kind.blend <= 0 || kind.overRects != overRects)
                continue;  // mode 0: not drawn
            static const uint64_t kBlends[5] = {
                0,
                0,
                BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_SRC_ALPHA),
                BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE),
                BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE),
            };
            bgfx::TransientVertexBuffer buffer;
            if (copyPoints(points, s_overlayLayout, buffer)) {
                bgfx::setVertexBuffer(0, &buffer);
                bgfx::setTexture(0, s_overlaySampler, s_whiteTexture);
                bgfx::setState(BGFX_STATE_WRITE_RGB | kBlends[std::clamp(kind.blend, 0, 4)]
                               | (kind.line ? BGFX_STATE_PT_LINES : 0));
                bgfx::submit(kModelView, s_overlayProgram);
            }
        }
    };
    drawShapes(false);

    // The layer over everything: the plain rectangles (boxes), then the
    // textured ones (letters)
    if (!s_overlayRects.empty()) {
        drawOverlay(false, false, boxX, boxY);
        drawOverlay(true, false, boxX, boxY);
        std::vector<OverlayRect> added;
        for (const OverlayRect& r : s_overlayRects)
            if (r.added)
                added.push_back(r);
        if (!added.empty())
            drawRects(added, false, s_whiteTexture, BGFX_STATE_BLEND_ADD, boxX, boxY);
    }
    drawShapes(true);

    // The image drawn at the chosen height, on the whole window (smoothed)
    if (scaled) {
        bgfx::setViewFrameBuffer(kScreenView, BGFX_INVALID_HANDLE);
        bgfx::setViewRect(kScreenView, 0, 0, uint16_t(s_width), uint16_t(s_height));
        bgfx::touch(kScreenView);
        const bool flip = bgfx::getCaps()->originBottomLeft;
        const float v0 = flip ? 1.0f : 0.0f, v1 = flip ? 0.0f : 1.0f;
        const uint32_t white = 0xFFFFFFFFu;
        const OverlayVertex c[4] = { { -1, 1, 0, 0, v0, white }, { 1, 1, 0, 1, v0, white },
                                     { -1, -1, 0, 0, v1, white }, { 1, -1, 0, 1, v1, white } };
        std::vector<OverlayVertex> points = { c[0], c[1], c[2], c[2], c[1], c[3] };
        bgfx::TransientVertexBuffer buffer;
        if (copyPoints(points, s_overlayLayout, buffer)) {
            bgfx::setVertexBuffer(0, &buffer);
            bgfx::setTexture(0, s_overlaySampler, bgfx::getTexture(s_scaled, 0));
            bgfx::setState(BGFX_STATE_WRITE_RGB);
            bgfx::submit(kScreenView, s_overlayProgram);
        }
    }
    drawFilmGrain();
    drawUiLayer();
    bgfx::frame();
}

void setUiLayer(const std::vector<UiPoint>& points, const std::vector<uint32_t>& indices,
                const std::vector<UiPart>& parts)
{
    s_uiPoints = points;
    s_uiIndices = indices;
    s_uiParts = parts;
}

void setUiTexture(int width, int height, const uint32_t* rgba)
{
    s_uiImage.assign(rgba, rgba + size_t(width) * height);
    s_uiImageWidth = width;
    s_uiImageHeight = height;
    s_uiImageChanged = true;
}

void requestScreenshot(const std::string& path)
{
    if (s_started)
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path.c_str());
}
