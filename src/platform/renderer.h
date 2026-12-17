#pragma once

// Drawing with bgfx: Direct3D 11, Direct3D 12 or Vulkan on Windows; Vulkan
// or OpenGL on Linux; Metal on macOS; Vulkan or OpenGL ES on Android.

#include <cstdint>
#include <string>
#include <vector>

enum class RendererChoice {
    Auto,        // the system's first (defaultRendererChoice)
    Direct3D11,
    Direct3D12,
    Vulkan,
    OpenGL,
    Metal,
    OpenGLES,
};

// The system's first choice: Direct3D 11 on Windows, Vulkan on Linux and
// Android, Metal on macOS
RendererChoice defaultRendererChoice();

// Renderer named on the command line or in settings.ini: d3d11, d3d12,
// vulkan, opengl, metal, opengles. One this system does not have (or anything else): Auto
RendererChoice parseRendererChoice(const char* name);

// The one after this one among this system's, for switching while the
// program runs (F2, Video)
RendererChoice nextRendererChoice(RendererChoice choice);

// The one before this one (Video's left)
RendererChoice previousRendererChoice(RendererChoice choice);

// Its short name, as the command line takes it ("d3d11"...; Auto: the
// system's first)
const char* rendererChoiceKey(RendererChoice choice);

// Its name shown in the menus ("Direct3D 11"...; Auto: the system's first)
const char* rendererChoiceName(RendererChoice choice);

// Starts bgfx on the window with that renderer. False if it cannot
bool initRenderer(RendererChoice choice, int width, int height);

// Stops bgfx and frees what it had
void shutdownRenderer();

// Name of the renderer in use ("Direct3D 11"...)
const char* rendererName();

// The picture shown, in two versions of width x height colours 0xAABBGGRR:
// in the dark and lit. They are kept until changed
void setPictures(int width, int height, const uint32_t* dark, const uint32_t* lit);

// How much the lit version shows over the dark one everywhere (0 none, 1 all)
void setLight(float everywhere);

// A flash over the whole picture (0 none, 1 all): the lit version added to
// the dark one everywhere, as the flashlight adds it where it lights (ours:
// the lightning, which the game puts on the scene's mesh only)
void setFlash(float strength);

// The flashlight's beam, in camera space (x right, y depth, z up): where it
// is, where it points (a unit vector), how far it reaches (cm), how wide its
// cone is (the square of the offset at its edge at a focal of 128) and its
// colour (0..1 each; none: white). Off: no beam
void setFlashlight(bool on, const float place[3], const float aim[3], float reach, float coneSquared = 10000.0f,
                   const float* colour = nullptr);

// Ours: the light of the flashlight (and of the scene's lights) on the
// picture worked out at each pixel, in an image 4 times the game's, instead
// of at the points of the scene's mesh as the game does: a round, clean edge
void setFineFlashlight(bool on);

// Ours: a fine film grain over the game (not over our menus)
void setFilmGrain(bool on);

// Ours: the flashlight's beam seen in the air (a soft haze in its cone, up
// to the scene's mesh and the models), from the lamp's lens (camera space;
// the light on the scene starts at the wrist, as the game's)
void setBeamInAir(bool on, const float lens[3]);

// Ours: the models' textures with mipmaps and anisotropic filtering (sharp
// seen from the side, no shimmer far away); they are made again
void setAnisotropicFiltering(bool on);

// A light of type 2 over the camera's scene (FUN_00419e50): where it is in
// camera space, how far it reaches (cm) and its colour (0..1 each)
struct SceneLight {
    float place[3] = {};
    float reach = 0;
    float colour[3] = {};
};
constexpr size_t kMaxSceneLights = 4;

// The lights of type 2 that light the camera's scene this frame (the first
// kMaxSceneLights): each point of its mesh gets colour x 2 x (reach^2 -
// distance^2) / reach^2, as the flashlight's beam shows the lit picture
void setSceneLights(const std::vector<SceneLight>& lights);

// A point of a 3D mesh in camera space (x right, y depth, z up) and where it
// is on the mesh's textures (0..1)
struct MeshVertex {
    float x, y, z;
    float u, v;
};

// A point of a model in camera space, its normal (also in camera space),
// where it is on its texture (0..1) and the light the lights near it give it
// (red, green, blue, 0..: the game's lights of the level's set, worked out by
// bone, added to the ambient)
struct ModelPoint {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float lightRed = 0, lightGreen = 0, lightBlue = 0;
};

// Triangles of a model drawn with one of its textures (-1: none, plain grey);
// a glow (a weapon's flash: its material's flag 0x04) is added as light,
// unlit, without hiding what is behind it
struct ModelPart {
    int texture;
    std::vector<uint32_t> triangles;  // three point numbers each
    bool glow = false;
    // Lit only by its points' light (the game's flag 4 of a model: a flat
    // colour, FUN_00426070)
    bool flat = false;
    // Drawn over what is behind it, as the game's flag 8 of a model
    // (drawSkeletonModel, FUN_004891e0): 0 half, 1 added, 2 darkening, 3 a
    // quarter added; -1 not
    int blend = -1;
    // Its copy in the camera's mirror: drawn only inside the mirror's
    // rectangle (and on its glass, setMirrorGlass) and lit by the flashlight
    // seen in it (setMirror)
    bool mirrored = false;
    // Both its sides drawn (its material's flag 0x01); else, as the game
    // (drawSkeletonModel, 0x4896E0: GL_CULL_FACE), only the side facing the
    // eye: a flat thing's back does not show through its front
    bool bothSides = true;
};

// The camera's mirror (FUN_00426070, FUN_00489280): the rectangle of the
// 640x480 picture where the mirrored parts of the model are seen (x, y,
// width, height) and the flashlight's beam seen in the mirror (camera space)
void setMirror(bool on, const float rect[4], const float spotPlace[3], const float spotAim[3]);

// The glass of the camera's mirror (ours, core/viewScene.h mirrorGlass): a
// mask of the mirror's rectangle, width x height, 255 the glass; the
// mirrored parts are drawn only on it. Null: the whole rectangle (the game)
void setMirrorGlass(const uint8_t* mask, int width, int height);

// A square texture of a model: size x size colours 0xAABBGGRR; alpha 0 is a hole
struct ModelImage {
    int size;
    std::vector<uint32_t> rgba;
};

// Focal length of the camera of the 3D meshes, in pixels of the picture
void setCameraFocal(float focal);

// The mesh of the scene: its points, its triangles (three point numbers
// each; the first roomCount numbers are the room's, the rest the objects of
// the foreground) and a mask of width x height bytes, 255 where an object
// really is and 0 elsewhere. It is drawn twice: right over the picture for
// the flashlight's beam (the room, and the objects only where the mask says),
// and over everything for the foreground (where the mask says). Its colours
// are those of the picture at the same place (lit by the same light).
// smoothMask (ours, for the player's masks): its edge read smoothly and
// blended over what is behind, instead of the game's hard cut
void setForegroundMesh(const std::vector<MeshVertex>& points, const std::vector<uint32_t>& triangles,
                       size_t roomCount, int width, int height, const uint8_t* mask, bool smoothMask = false);

// Textures of the model, kept until changed
void setModelTextures(const std::vector<ModelImage>& textures);

// Model drawn between the picture and the foreground, lit by the same light
// (no parts: none)
void setModel(const std::vector<ModelPoint>& points, const std::vector<ModelPart>& parts);

// The layer of our own menus (F1), drawn last over the whole window at its
// own pixels (sharp at any size): triangles of points in window pixels with
// a place on the layer's texture and a colour 0xAABBGGRR, in parts each with
// its clip rectangle (left, top, right, bottom). Empty: none
struct UiPoint {
    float x, y, u, v;
    uint32_t colour;
};
struct UiPart {
    uint32_t firstIndex = 0, indexCount = 0;
    float clip[4] = {};
};
void setUiLayer(const std::vector<UiPoint>& points, const std::vector<uint32_t>& indices,
                const std::vector<UiPart>& parts);
// The texture of that layer (its letters), width x height colours 0xAABBGGRR
void setUiTexture(int width, int height, const uint32_t* rgba);

// Tints the foreground in red, to see where it is
void setForegroundHighlight(bool on);

// The image of the layer drawn over everything (the letters of a font, the
// pictures of a menu): width x height colours 0xAABBGGRR, read pixel by pixel
// (sharp letters of a small font made bigger) or, smooth, blending the
// nearest pixels (pictures drawn at other sizes). Kept until changed
void setOverlayImage(int width, int height, const uint32_t* rgba, bool smooth = false);

// A rectangle of that layer, placed in pixels of the 640x480 picture: a part
// of the layer's image (u, v: 0..1) or, not textured, a plain one, in a colour
// 0xAABBGGRR (its alpha blends it over what is below)
struct OverlayRect {
    float x, y, width, height;
    float u0, v0, u1, v1;
    uint32_t colour;
    bool textured;
    // Drawn under the glows (the title's backdrop: the shafts of light of its
    // logo over it)
    bool underGlows = false;
    // A shade from left to right: the right side in this colour (the left in
    // "colour"); 0: the same colour everywhere
    uint32_t colourRight = 0;
    // Added to what is under it (a flash of light), after the rest of the
    // layer; only plain rectangles
    bool added = false;
    // One pixel of the window wide whatever its size (a line of the game,
    // drawn as GL_LINES: at high resolutions they leave gaps between them)
    bool hairline = false;
};

// What the layer shows this frame, drawn in this order (none: nothing)
void setOverlay(const std::vector<OverlayRect>& rects);

// A triangle or a line of the layer, under its rectangles (the game's map):
// its corners in pixels of the 640x480 picture, each with its colour
// 0xAABBGGRR, blended in the ways of the game's 2D triangles (FUN_00487feb):
// 1 over what is below, 2 half over it (its alpha 0x7F), 3 and 4 added
struct OverlayCorner {
    float x, y;
    uint32_t colour;
};
struct OverlayShape {
    OverlayCorner corners[3];
    bool line = false;  // the first two corners
    int blend = 1;
    bool overRects = false;  // ours: drawn over the rectangles (lines over a picture)
};

// The triangles and lines of the layer this frame, drawn in this order
void setOverlayShapes(const std::vector<OverlayShape>& shapes);

// The ambient light of the models (FUN_00426070): the level's colour (0..1
// each; +0x24 or +0x28 of its DRAM). Each point adds its own (ModelPoint)
void setModelLight(const float ambient[3]);

// The shadows on the floor: triangles in pixels of the 640 x 480 picture (x,
// y, three points each), darkened that much (0..1) once wherever they lie,
// under the models and the foreground
void setShadows(const std::vector<float>& triangles, float darkness);

// The shadow volumes of the models (FUN_00423dc0, FUN_00489e00): triangles
// in camera space (x, y, z, three points each), all facing out of their
// volume. Where the room's mesh is inside one, the picture is darkened to
// 0.65 (FUN_00497509), but not the models
void setShadowVolumes(const std::vector<float>& triangles);

// The shadows with soft edges (ours: the same shadows, drawn apart and
// blurred before darkening the scene) or hard, as the game's
void setSoftShadows(bool on);

// The black bands of the scenes (cinema): that many pixels of the 640 x 480
// picture at its top and at its bottom (0: none)
void setCinemaBands(float height);

// The scene (the picture, the models, the foreground, the glows) moved by
// so many pixels of the 640 x 480 picture: the screen shaking
void setSceneShake(float x, float y);

// The fade of the scene, over it and its glows: darkened to black by
// `black` and whitened by `white` (0..1 each; 0: nothing)
void setSceneFade(float black, float white);

// The glows: rectangles like the layer's, of their own image, added to what
// is below as light (the flare of a flashlight), drawn before the layer
void setGlowImage(int width, int height, const uint32_t* rgba);
void setGlows(const std::vector<OverlayRect>& rects);

// A free four-sided piece of the glows (particles: rain, lightning...):
// its corners in pixels of the 640 x 480 picture, in the order top left, top
// right, bottom left, bottom right, with their places in the glows' image
// (0..1), in a colour 0xAABBGGRR, added as light
struct GlowQuad {
    float x[4], y[4];
    float u[4], v[4];
    uint32_t colour;
    // Its depth in camera space: hidden behind the models and the foreground
    // nearer than it (FUN_0041e6df draws with the depth test); 0, over all
    float depth = 0;
    // Each corner's own depth, for the flat ones lying on the ground (a ring
    // on the water: its far side behind the hero); 0, the depth above
    float cornerDepth[4] = {};
    // How it is blended, the game's ways (FUN_0048a9f0, the table of
    // FUN_004891e0): 0 half over what is behind (alpha of the colour), 1
    // added, 2 darkening what is behind by its colour, 3 added by its alpha
    int blend = 1;
};
void setGlowQuads(const std::vector<GlowQuad>& quads);

// Point of the picture (0..1 of its width and height) under a point of the
// window in pixels, in the 4:3 box of our layer (menus). False if it is
// outside the picture
bool pictureFromWindow(float windowX, float windowY, float& x, float& y);

// The same in the scene's picture as it is drawn now (enlarged while
// playing in 16:9, setWideView)
bool sceneFromWindow(float windowX, float windowY, float& x, float& y);

// How the 640 x 480 picture fills a window wider than 4:3 (ours, Video's
// 16:9): Off as the game, in the middle with black at the sides; Zoomed
// while playing, enlarged to the width of the window (up to 16:9; wider, the
// blurred sides beyond) with part of it out of the window above and below, its row centerY (of the 640 x 480) in the
// middle as far as the picture lets; Sides in the middle with the picture
// itself, blurred and darkened, at the sides (the inventory, books,
// puzzles, videos). Our layer (setOverlay: texts, menus) always keeps the
// 4:3 box in the middle
enum class WideView { Off, Zoomed, Sides };
void setWideView(WideView view, float centerY = 240.0f);

// Draws one frame: the picture at 4:3 in the middle, black bands at the sides,
// then the model, the foreground and the layer over everything
void drawFrame(int windowWidth, int windowHeight);

// Waits for the screen's refresh before showing each frame (vertical sync);
// on by default. Takes effect on the next frame
void setVerticalSync(bool on);

// At most this many frames a second (drawFrame waits for the rest of the
// frame's time); 0: no limit
void setFrameLimit(int framesPerSecond);

// The height of the image everything is drawn into, then scaled to the
// window (its width: the window's shape at that height); 0: the window's
// own size
void setRenderHeight(int height);

// Smooths the edges of the 3D (models, their shadows) with that many samples
// a pixel (multisampling: 2, 4 or 8; 0 off); takes effect on the next frame
void setAntialiasing(int samples);

// Saves the next frame drawn, as the window shows it, to a .bmp file (the
// tests of development builds)
void requestScreenshot(const std::string& path);
