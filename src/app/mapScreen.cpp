#include "mapScreen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr int kAtlasWidth = 1024, kAtlasHeight = 1024;
constexpr const char* kTextFont = "BMP_C7_ING";
constexpr int kWidth = 640, kHeight = 480;
constexpr int kLastRoom = 0x97;  // FUN_00483067

// The game's colours of the map (0xBBGGRR, as its 2D triangles take them:
// FUN_00487feb gives the low byte as red)
uint32_t channel(uint32_t c, int shift)
{
    return c >> shift & 0xFF;
}

uint32_t pack(uint32_t r, uint32_t g, uint32_t b)
{
    return std::min(r, 255u) | std::min(g, 255u) << 8 | std::min(b, 255u) << 16;
}

// FUN_00481357: 20 more in each (_DAT_004c86ac)
uint32_t brighter(uint32_t c)
{
    return pack(channel(c, 0) + 20, channel(c, 8) + 20, channel(c, 16) + 20);
}

// FUN_004a59f0 (k up to 256) and FUN_004a5a72 (k up to 255, kept to 255)
uint32_t scaled(int k, uint32_t c)
{
    const uint32_t m = uint32_t(std::max(k, 0));
    return pack(channel(c, 0) * m >> 8, channel(c, 8) * m >> 8, channel(c, 16) * m >> 8);
}

// FUN_004812f0: its grey (the level the hero is in, blinking)
uint32_t grey(uint32_t c)
{
    const uint32_t g = (channel(c, 16) * 0x1D + channel(c, 8) * 0x96 + channel(c, 0) * 0x4D) >> 8;
    return pack(g, g, g);
}

// FUN_004a4d8e: twice as bright when drawn (0x80 is the full colour)
uint32_t drawn(uint32_t c)
{
    return 0xFF000000u | pack(channel(c, 0) * 2, channel(c, 8) * 2, channel(c, 16) * 2);
}

int room(int id)
{
    return id < 0 || id > kLastRoom ? 0 : id;
}

bool visited(const uint8_t levels[256], int id)
{
    return (levels[room(id)] & 0x40) != 0;
}

// A game bit of the scripts' variables (FUN_00432696)
bool gameBit(const std::vector<uint8_t>& variables, int bit)
{
    return bit >= 0 && size_t(bit >> 3) < variables.size() && (variables[size_t(bit >> 3)] >> (bit & 7) & 1) != 0;
}

// A world point in pixels from the centre of the screen (FUN_004815cc)
void inView(const MapScreen& s, int x, int y, int& outX, int& outY)
{
    outX = (x + s.offsetX) * (s.zoom * 2) >> 8;
    outY = (y + s.offsetY) * (s.zoom * 2) >> 8;
}

// ... and on the screen (FUN_00481615)
void onScreen(const MapScreen& s, int x, int y, float& outX, float& outY)
{
    int vx, vy;
    inView(s, x, y, vx, vy);
    outX = float(kWidth / 2 + vx);
    outY = float(kHeight / 2 - vy);
}

void addTriangle(std::vector<OverlayShape>& out, const float x[3], const float y[3], const uint32_t colour[3], int blend)
{
    OverlayShape t;
    for (int k = 0; k < 3; k++)
        t.corners[k] = { x[k], y[k], drawn(colour[k]) };
    t.blend = blend;
    out.push_back(t);
}

void addLine(std::vector<OverlayShape>& out, float x0, float y0, float x1, float y1, uint32_t c0, uint32_t c1, int blend)
{
    OverlayShape l;
    l.corners[0] = { x0, y0, drawn(c0) };
    l.corners[1] = { x1, y1, drawn(c1) };
    l.line = true;
    l.blend = blend;
    out.push_back(l);
}

// A shape of the plan (FUN_00481670): its triangles filled (if filled) in
// "fill" and their marked sides as lines in "edge", both darker away from
// the centre of the screen
void drawShape(std::vector<OverlayShape>& out, const MapScreen& s, const MapShape& shape, uint32_t fill, uint32_t edge,
               bool filled, int blend)
{
    const size_t n = shape.points.size();
    std::vector<float> xs(n), ys(n);
    std::vector<int> light(n);
    for (size_t p = 0; p < n; p++) {
        int vx, vy;
        inView(s, shape.points[p][0], shape.points[p][1], vx, vy);
        xs[p] = float(kWidth / 2 + vx);
        ys[p] = float(kHeight / 2 - vy);
        if (shape.kind == 0xB || shape.kind == 0x13)
            light[p] = 0;
        else {
            const float d = std::sqrt(float(vx) * float(vx) + float(vy) * float(vy));
            light[p] = d < float(0x200 - 0x40) ? (0x200 - int(d)) / 4 : 0;
        }
    }
    if (shape.kind == 0xB && n > 6)
        light[6] = 0xFF;  // its glowing point
    for (const MapTriangle& t : shape.triangles) {
        float x[3], y[3];
        int low = 0, high = 0, above = 0, below = 0;
        for (int k = 0; k < 3; k++) {
            x[k] = xs[t.corners[k]];
            y[k] = ys[t.corners[k]];
            low += x[k] < 10;
            above += y[k] < 10;
            high += x[k] > kWidth - 10;
            below += y[k] > kHeight - 10;
        }
        if (low == 3 || above == 3 || high == 3 || below == 3)
            continue;  // out of the screen
        uint32_t fills[3], edges[3];
        for (int k = 0; k < 3; k++) {
            const int p = t.corners[k];
            int l = light[size_t(p)];
            if (shape.kind == 0x13)
                l = 0xFF;
            else if (shape.kind == 9) {
                // A slow wave of light over it (DAT_0050a4d4)
                const float phase = (s.wave + float(p * 0x80)) * 6.2831853f / 4096.0f;
                l = (int(std::fabs(std::sin(phase)) * 128.0f) + 0xE0) >> 1;
            }
            fills[k] = shape.kind == 7 ? fill : scaled(l, fill);
            edges[k] = shape.kind == 7 ? edge : scaled(l, edge);
        }
        const bool outlined = (!s.underground || !filled) && shape.kind != 0x13 && shape.kind != 9 && shape.kind != 7
                              && shape.kind != 10 && shape.kind != 8 && shape.kind != 0x14;
        if (outlined && (!filled || edge != fill))
            for (int k = 0; k < 3; k++)
                if (t.edges >> k & 1)
                    addLine(out, x[k], y[k], x[(k + 1) % 3], y[(k + 1) % 3], edges[k], edges[(k + 1) % 3], 1);
        if (filled)
            addTriangle(out, x, y, fills, blend);
    }
}

// The page's black polygons in front of the plan (INT\MAP1's with the mark
// 2: left, top and bottom; the frame's picture hides the right)
void addMasks(std::vector<OverlayShape>& out)
{
    const float boxes[3][4] = { { 0, 0, 60, 460 }, { 0, 0, 640, 20 }, { 0, 456, 640, 480 } };
    const uint32_t black[3] = {};
    for (const auto& b : boxes) {
        const float x0[3] = { b[0], b[0], b[2] }, y0[3] = { b[1], b[3], b[3] };
        const float x1[3] = { b[0], b[2], b[2] }, y1[3] = { b[1], b[3], b[1] };
        addTriangle(out, x0, y0, black, 1);
        addTriangle(out, x1, y1, black, 1);
    }
}

// A disc of light fading to its edge (FUN_00482031), added
void drawDisc(std::vector<OverlayShape>& out, const MapScreen& s, int x, int y, int radius, uint32_t colour)
{
    const int pixels = radius * s.zoom >> 8;
    const int steps = std::min(((pixels >> 6) + 8) * 2, 20);
    float cx, cy;
    onScreen(s, x, y, cx, cy);
    float lastX = 0, lastY = 0;
    for (int k = 0; k <= steps; k++) {
        const float angle = float(k) * 6.2831853f / float(steps);
        float px, py;
        onScreen(s, x + int(float(radius) * std::cos(angle)), y + int(float(radius) * std::sin(angle)), px, py);
        if (k > 0) {
            const float xs[3] = { cx, lastX, px }, ys[3] = { cy, lastY, py };
            const uint32_t colours[3] = { colour, 0, 0 };
            addTriangle(out, xs, ys, colours, 3);
        }
        lastX = px;
        lastY = py;
    }
}

// The plan's limits, its nearest and farthest views and the level's place
// (FUN_00482b70)
void measurePlan(MapScreen& s)
{
    // The boxes of the shapes of kinds 0x32 (the whole plan) and 0x33 (as
    // near as it goes): left, bottom, right, top (0 without them)
    bool first[3] = { true, true, true };
    int box[3][4] = {};
    for (const MapShape& shape : s.plan.shapes) {
        const int b = shape.kind == 0x33 ? 2 : shape.kind == 0x32 ? 1 : 0;
        if (b == 0)
            continue;
        for (const auto& p : shape.points) {
            if (first[b]) {
                box[b][0] = box[b][2] = p[0];
                box[b][1] = box[b][3] = p[1];
                first[b] = false;
            }
            box[b][0] = std::min(box[b][0], int(p[0]));
            box[b][2] = std::max(box[b][2], int(p[0]));
            box[b][1] = std::min(box[b][1], int(p[1]));
            box[b][3] = std::max(box[b][3], int(p[1]));
        }
    }
    s.zoomMost = 0x3C;
    s.zoomLeast = 0x10;
    const int most = std::min(box[2][2] - box[2][0], box[2][3] - box[2][1]);
    if (most != 0)
        s.zoomMost = 0x14000 / most;
    const int least = std::min(box[1][2] - box[1][0], box[1][3] - box[1][1]);
    if (least != 0)
        s.zoomLeast = 0x14000 / least;
    s.left = box[1][0] - 0x50;
    s.bottom = box[1][1] - 0x3C;
    s.right = box[1][2] + 0x50;
    s.top = box[1][3] + 0x3C;
    // The level's rooms (kind 8 with its number), or all of it
    bool found = false;
    for (const MapShape& shape : s.plan.shapes)
        if (shape.kind == 8 && room(shape.id) == s.level)
            for (const auto& p : shape.points) {
                if (!found) {
                    s.levelLeft = s.levelRight = p[0];
                    s.levelBottom = s.levelTop = p[1];
                    found = true;
                }
                s.levelLeft = std::min(s.levelLeft, int(p[0]));
                s.levelRight = std::max(s.levelRight, int(p[0]));
                s.levelBottom = std::min(s.levelBottom, int(p[1]));
                s.levelTop = std::max(s.levelTop, int(p[1]));
            }
    if (!found) {
        s.levelLeft = s.left;
        s.levelBottom = s.bottom;
        s.levelRight = s.right;
        s.levelTop = s.top;
    }
}

// The level's place in the middle of the screen (FUN_00483090)
void centreOnLevel(MapScreen& s)
{
    s.offsetX = -((s.levelRight + s.levelLeft) >> 1);
    s.offsetY = -((s.levelTop + s.levelBottom) >> 1);
}

// The hero on this plan (FUN_0048505e)
bool heroShown(const MapScreen& s)
{
    return s.toScale && s.index == s.start;
}

// Centre on the hero, or on the level (FUN_00486374, without its sound)
void centre(MapScreen& s)
{
    if (heroShown(s)) {
        s.offsetX = -s.heroX;
        s.offsetY = -s.heroY;
    } else
        centreOnLevel(s);
}

// Loads the plan shown (FUN_00485aba): MAPC\<n> or MAPA\<n>, "b" after it
// where the story changed it, and its name
void loadPlan(MapScreen& s, const std::string& dataFolder, const std::vector<uint8_t>& variables)
{
    const bool carnby = s.hero == 0;
    std::string file = std::to_string(s.planNumber);
    bool later = false;
    if (carnby && s.planNumber == 0x91)
        later = gameBit(variables, 0x4EF);
    else if (carnby && s.planNumber == 0x66)
        later = !gameBit(variables, 0x463);
    else if (!carnby && s.planNumber == 0x66)
        later = !gameBit(variables, 0x363);
    if (later)
        file += "b";
    if (!loadMapPlan(dataFolder, carnby, file, s.plan))
        s.plan = MapPlan();
    s.name.clear();
    for (size_t k = 0; k < s.tables.planNumbers.size(); k++)
        if (s.tables.planNumbers[k] == s.planNumber) {
            if (k < s.file.texts.size())
                s.name = s.file.texts[k];
            break;
        }
    s.nameX = float(kWidth);
    // FUN_00481498: the plan's limits, as far as it goes, no frame
    measurePlan(s);
    s.zoom = s.zoomLeast;
    s.focus = 0;
    s.underground = s.planNumber == 0x1E || s.planNumber == 0x1F || s.planNumber == 0x21 || s.planNumber == 0x22
                    || s.planNumber == 0x8C || s.planNumber == 0x8D || s.planNumber == 0x83;
}

const MapScreen::Placed* placedPicture(const MapScreen& s, const std::string& name)
{
    for (const MapScreen::Placed& p : s.placed)
        if (p.name == name)
            return &p;
    return nullptr;
}

void addPicture(std::vector<OverlayRect>& out, const MapScreen& s, const std::string& name, float x, float y,
                uint32_t colour)
{
    const MapScreen::Placed* p = placedPicture(s, name);
    if (!p)
        return;
    const float w = float(s.atlasWidth), h = float(s.atlasHeight);
    out.push_back({ x, y, float(p->width), float(p->height), (float(p->x) + 0.5f) / w, (float(p->y) + 0.5f) / h,
                    (float(p->x + p->width) - 0.5f) / w, (float(p->y + p->height) - 0.5f) / h, colour, true });
}

float advance(const MenuFont& font, unsigned char c)
{
    const MenuGlyph& g = font.glyphs[c];
    return g.right > g.left ? float(g.right - g.left) : float(font.height) * 0.3f;
}

float textWidth(const MenuFont& font, const std::string& text)
{
    float width = 0;
    for (unsigned char c : text)
        width += advance(font, c);
    return width;
}

void addText(std::vector<OverlayRect>& out, const MapScreen& s, const std::string& text, float x, float y, uint32_t colour)
{
    const MapScreen::Placed* p = placedPicture(s, s.textFont.picture);
    if (!p)
        return;
    const float w = float(s.atlasWidth), h = float(s.atlasHeight);
    for (unsigned char c : text) {
        const MenuGlyph& g = s.textFont.glyphs[c];
        if (g.right > g.left)
            out.push_back({ std::round(x), y + float(g.top - g.rowTop), float(g.right - g.left), float(g.bottom - g.top),
                            float(p->x + g.left) / w, float(p->y + g.top) / h, float(p->x + g.right) / w,
                            float(p->y + g.bottom) / h, colour, true });
        x += advance(s.textFont, c);
    }
}

} // namespace

bool loadMapScreen(const std::string& dataFolder, int hero, const MenuFile& textFont, MapScreen& out)
{
    out = MapScreen();
    if (!loadMenuFile(dataFolder, hero == 1 ? "INT/MAP1" : "INT/MAP2", out.file))
        return false;
    out.hero = hero;
    out.tables = readMapTables(out.file);
    out.atlasWidth = kAtlasWidth;
    out.atlasHeight = kAtlasHeight;
    out.atlas.assign(size_t(kAtlasWidth) * kAtlasHeight, 0);
    int x = 0, y = 0, shelf = 0;
    auto copy = [&](const MenuPicture& picture) {
        if (x + picture.width > kAtlasWidth) {
            x = 0;
            y += shelf;
            shelf = 0;
        }
        if (y + picture.height > kAtlasHeight)
            return;
        for (int row = 0; row < picture.height; row++)
            std::copy_n(picture.rgba.begin() + size_t(row) * size_t(picture.width), size_t(picture.width),
                        out.atlas.begin() + size_t(y + row) * kAtlasWidth + size_t(x));
        out.placed.push_back({ picture.name, x, y, picture.usedWidth, picture.usedHeight });
        x += picture.width + 1;
        shelf = std::max(shelf, picture.height + 1);
    };
    for (const MenuPicture& picture : out.file.pictures)
        copy(picture);
    if (const MenuPicture* font = menuPicture(textFont, kTextFont))
        copy(*font);
    for (const MenuFont& f : textFont.fonts)
        if (f.picture == kTextFont)
            out.textFont = f;
    out.loaded = true;
    return true;
}

bool openMapScreen(MapScreen& s, const std::string& dataFolder, int level, int camera, float heroX, float heroY,
                   float heading, const std::vector<uint8_t>& variables)
{
    // FUN_00485418: the plans of the level (table 1), the one of the camera
    // (table 2), whether the hero is shown (not in table 3)
    s.level = level;
    s.plans.clear();
    for (const auto& p : s.tables.levelPlans)
        if (p[0] == level)
            s.plans.push_back(p[1]);
    s.planNumber = level;
    s.index = 0;
    for (const auto& p : s.tables.cameraPlans)
        if (p[0] == level && p[1] == camera) {
            s.planNumber = p[2];
            for (size_t k = 0; k < s.plans.size(); k++)
                if (s.plans[k] == p[2])
                    s.index = int(k);
        }
    s.start = s.index;
    s.toScale = std::find(s.tables.unscaledLevels.begin(), s.tables.unscaledLevels.end(), level)
                == s.tables.unscaledLevels.end();
    if (!s.plans.empty())
        s.planNumber = s.plans[size_t(s.index)];
    loadPlan(s, dataFolder, variables);
    s.heroX = int(heroX);
    s.heroY = int(heroY);
    s.heroDirX = int(-std::sin(heading) * 128.0f);
    s.heroDirY = int(std::cos(heading) * 128.0f);
    centreOnLevel(s);
    s.zoom = std::clamp(s.zoom, s.zoomLeast, std::max(s.zoomLeast, s.zoomMost));
    s.blink = 0x40;
    s.fade = 0;
    s.closing = false;
    s.open = true;
    return !s.plan.shapes.empty();
}

MapEvents stepMapScreen(MapScreen& s, const std::string& dataFolder, const MapInput& input, float milliseconds,
                        const std::vector<uint8_t>& variables)
{
    MapEvents events;
    s.frameTime = milliseconds;
    const float frames = milliseconds / 33.0f;  // the game's steps are of a frame of 30 a second
    // The page fades in (16 a frame) and out (32): then it is closed
    if (s.closing) {
        s.fade -= 32.0f * frames;
        if (s.fade <= 0) {
            s.fade = 0;
            s.open = false;
            events.closed = true;
        }
        return events;
    }
    s.fade = std::min(255.0f, s.fade + 16.0f * frames);
    if (input.close) {
        s.closing = true;
        return events;
    }
    auto changePlan = [&](int step) {
        const int n = int(s.plans.size());
        s.index = ((s.index + step) % n + n) % n;
        s.planNumber = s.plans[size_t(s.index)];
        loadPlan(s, dataFolder, variables);
        events.sounds.push_back(0);
        centre(s);
    };
    if (input.previous && !s.plans.empty())
        changePlan(-1);
    if (input.next && !s.plans.empty())
        changePlan(1);
    if (input.reset) {
        events.sounds.push_back(0);
        centre(s);
        if (s.focus < 1)
            s.focus = 0x100;
        s.zoom = heroShown(s) ? s.zoomMost : s.zoomLeast;
    }
    const int step = s.zoomMost != s.zoomLeast
                         ? int(float(0x82 - (s.zoom - s.zoomLeast) * 0x40 / (s.zoomMost - s.zoomLeast)) * frames)
                         : int(0x82 * frames);
    if (input.right)
        s.offsetX -= step;
    else if (input.left)
        s.offsetX += step;
    if (input.up)
        s.offsetY -= step;
    else if (input.down)
        s.offsetY += step;
    events.moving = input.left || input.right || input.up || input.down;
    s.offsetX = std::clamp(s.offsetX, -s.right, -s.left);
    s.offsetY = std::clamp(s.offsetY, -s.top, -s.bottom);
    const int zoomStep = int(frames * 256.0f) >> 7;
    if (input.farther)
        s.zoom = std::max(s.zoom - zoomStep, s.zoomLeast);
    if (input.nearer)
        s.zoom = std::min(s.zoom + zoomStep, s.zoomMost);
    // The level blinks once a second, with a sound on the plan with the hero
    s.blink -= milliseconds / 16.0f;
    if (s.blink < 0) {
        s.blink = 0x40;
        if (heroShown(s))
            events.sounds.push_back(5);
    }
    s.wave += milliseconds * 32.0f / 200.0f;
    s.pulse += milliseconds * s.pulseStep / 200.0f;
    if (s.pulse > 256) {
        s.pulse = 256;
        s.pulseStep = -16;
    }
    if (s.pulse < 200) {
        s.pulse = 200;
        s.pulseStep = 16;
    }
    if (s.focus > 0)
        s.focus -= int(16.0f * frames + 0.5f);
    // The name slides in to 20 pixels from the right
    const float to = float(kWidth - 20) - textWidth(s.textFont, s.name);
    s.nameX = (to + s.nameX * 3.0f) / 4.0f;
    return events;
}

std::vector<OverlayShape> mapShapes(const MapScreen& s, const uint8_t levels[256], const std::vector<uint8_t>& variables)
{
    std::vector<OverlayShape> out;
    const int fade = int(s.fade);
    // The page's backdrop: black around, a shade down to dark brown
    // (its polygons, INT\MAP1 +0x30)
    {
        const float bx0[3] = { 0, 0, 640 }, by0[3] = { 0, 480, 480 }, bx1[3] = { 0, 640, 640 }, by1[3] = { 0, 480, 0 };
        const uint32_t black[3] = {};
        addTriangle(out, bx0, by0, black, 1);
        addTriangle(out, bx1, by1, black, 1);
    }
    {
        const float xs[4] = { 60, 60, 640, 640 }, ys[4] = { 70, 460, 460, 70 };
        const uint32_t cs[4] = { 0, 0x0A1428, 0x0A1428, 0 };
        const float ax[3] = { xs[0], xs[1], xs[2] }, ay[3] = { ys[0], ys[1], ys[2] };
        const float bx[3] = { xs[0], xs[2], xs[3] }, by[3] = { ys[0], ys[2], ys[3] };
        const uint32_t ac[3] = { cs[0], cs[1], cs[2] }, bc[3] = { cs[0], cs[2], cs[3] };
        addTriangle(out, ax, ay, ac, 1);
        addTriangle(out, bx, by, bc, 1);
    }
    const int lum = int(s.blink * 255.0f) >> 6;
    // The hero (FUN_00482250), on its first plan if to scale: a red arrow
    // beating with the blink, a disc growing from it and the frame that
    // closes on it after use
    if (heroShown(s)) {
        const uint32_t c = scaled(fade, brighter(scaled(lum, 0xFF)));
        const int dx = s.heroDirX * 0x50 / 0x80, dy = s.heroDirY * 0x50 / 0x80;
        const int a = dx / 3, b = dy / 3;
        float tx, ty, cx, cy, px, py, qx, qy;
        onScreen(s, s.heroX + dx - a, s.heroY + dy - b, tx, ty);
        onScreen(s, s.heroX, s.heroY, cx, cy);
        onScreen(s, s.heroX - b - a, s.heroY + a - b, px, py);
        onScreen(s, s.heroX + b - a, s.heroY - a - b, qx, qy);
        const uint32_t cs[3] = { c, c, c };
        const float x1[3] = { tx, cx, px }, y1[3] = { ty, cy, py };
        const float x2[3] = { tx, cx, qx }, y2[3] = { ty, cy, qy };
        addTriangle(out, x1, y1, cs, 2);
        addTriangle(out, x2, y2, cs, 2);
        drawDisc(out, s, s.heroX, s.heroY, int((0x40 - s.blink) * 0x80) >> 6, c);
        if (s.focus > 0) {
            const int half = s.focus >> 1;
            int closing = 0x100 - s.focus + half;
            if (closing > 0) {
                closing = std::min(closing, 0xFF);
                float x0, y0, x1b, y1b;
                onScreen(s, s.heroX - half * 4, s.heroY - half * 4, x0, y0);  // bottom left
                onScreen(s, s.heroX + half * 4, s.heroY + half * 4, x1b, y1b);  // top right
                const float len = float(half * 2 * s.zoom >> 8);
                const uint32_t e = scaled(fade, uint32_t(closing / 2) | uint32_t(closing / 2) << 8);
                addLine(out, x0, y0, x0 + len, y0, e, e, 3);
                addLine(out, x0, y0, x0, y0 - len, e, e, 3);
                addLine(out, x0, y1b, x0 + len, y1b, e, e, 3);
                addLine(out, x0, y1b, x0, y1b + len, e, e, 3);
                addLine(out, x1b, y0, x1b - len, y0, e, e, 3);
                addLine(out, x1b, y0, x1b, y0 - len, e, e, 3);
                addLine(out, x1b, y1b, x1b - len, y1b, e, e, 3);
                addLine(out, x1b, y1b, x1b, y1b + len, e, e, 3);
                const float mx = (x1b + x0) / 2, my = (y1b + y0) / 2;
                addLine(out, mx, y0, mx, y0 + len, e, e, 3);
                addLine(out, mx, y1b, mx, y1b - len, e, e, 3);
                addLine(out, x0, my, x0 - len, my, e, e, 3);
                addLine(out, x1b, my, x1b + len, my, e, e, 3);
            }
        }
    }

    // FUN_0048397f
    const uint32_t roomEdge = brighter(scaled(0xC0, 0x393737));
    const uint32_t roomEdgeLit = s.underground ? roomEdge : brighter(0x94B5AD);
    const uint32_t wall = brighter(scaled(0xC0, 0x4A5A56));
    const uint32_t floor = brighter(0x2A59), floorDeep = brighter(0x152C);
    const uint32_t blue = brighter(0x3488FA), dim = brighter(0x404040);
    // How many rooms are shown, and how many of other levels
    int shown = 0, others = 0;
    auto isRoom = [](const MapShape& shape) {
        return shape.kind < 0x32 && shape.id != 0 && (shape.kind < 2 || shape.kind == 8);
    };
    for (const MapShape& shape : s.plan.shapes)
        if (isRoom(shape)) {
            const int id = (shape.kind & 7) == 0 ? shape.id : -1;
            if (visited(levels, id)) {
                if (room(id) != s.level)
                    others++;
                shown++;
            }
        }
    if (shown == 0) {
        addMasks(out);
        return out;
    }
    const bool blinking = s.blink < 0x20 && others > 1;
    auto blinked = [&](uint32_t c, int id) { return blinking && room(id) == s.level ? grey(c) : c; };

    // The plan's mark in the corner (kind 200)
    for (const MapShape& shape : s.plan.shapes)
        if (shape.kind == 200) {
            static const uint32_t kColours[7] = { 0, 0x51F, 0x43C, 0x152E3F, 0xA80, 0x3B4C53, 0x808080 };
            const int k = shape.id % 7;
            const uint32_t c = scaled(fade / 2, k == 0 ? 0 : brighter(kColours[k]));
            for (const MapTriangle& t : shape.triangles) {
                float x[3], y[3];
                for (int i = 0; i < 3; i++) {
                    x[i] = float(0x230 + (shape.points[t.corners[i]][0] * 24 >> 8));
                    y[i] = float(100 - (shape.points[t.corners[i]][1] * 24 >> 8));
                }
                const uint32_t cs[3] = { c, c, c };
                addTriangle(out, x, y, cs, 1);
            }
        }
    // The doors (kinds 2, 0x16, 0xDE; FUN_004830c6): shown from a level
    // visited, open green, locked red (the game bits of table 0)
    for (const MapShape& shape : s.plan.shapes) {
        if (shape.kind != 2 && shape.kind != 0x16 && shape.kind != 0xDE)
            continue;
        const int a = room(shape.id & 0xFF), b = room(shape.id >> 8 & 0xFF);
        const bool aSeen = visited(levels, a), bSeen = visited(levels, b);
        uint32_t c = brighter(0xB5BDA5);
        const uint32_t locked = brighter(shape.kind == 0xDE ? 0x80FF : 0x831FF), open = brighter(0xFF00);
        bool show = (aSeen || bSeen) && (aSeen || b == s.level) && (bSeen || a == s.level);
        if (show) {
            int state = 0;
            for (const MapDoor& door : s.tables.doors) {
                const int hi = door.levels >> 8, lo = door.levels & 0xFF;
                if (((hi == a && lo == b) || (lo == a && hi == b)) && door.secondBit != 0) {
                    auto bitOf = [&](int v) { return gameBit(variables, (v >> 12 & 7) + (v & 0xFFF) * 8); };
                    const bool second = bitOf(door.secondBit);
                    if (door.firstBit == 0)
                        state = second ? 2 : 3;
                    else
                        state = !second ? 3 : !bitOf(door.firstBit) ? 1 : 2;
                    break;
                }
            }
            if (state == 1)
                c = locked;
            else if (state == 2)
                c = shape.kind == 0xDE ? locked : open;
            else if (state == 3) {
                if (shape.kind == 0x16)
                    show = false;
                c = locked;
            } else if (aSeen && bSeen)
                c = shape.kind == 0xDE ? locked : open;
        }
        if (blinking)
            c = grey(c);
        c = scaled(fade, c);
        if (show)
            drawShape(out, s, shape, c, c, true, 1);
    }
    // The marks (0xB: a glow), and the kinds 0x11 and 0x15
    for (const MapShape& shape : s.plan.shapes) {
        if (shape.kind >= 0x32)
            continue;
        if (shape.kind == 0xB && visited(levels, shape.id)) {
            const uint32_t c = blinked(scaled(fade / 2, brighter(0x3CFFFF)), shape.id);
            drawShape(out, s, shape, c, c, true, 3);
            if (shape.points.size() > 6)
                drawDisc(out, s, shape.points[6][0], shape.points[6][1], 0x100,
                         scaled(int(float(fade) * s.pulse) >> 10, brighter(0x3CFFFF)));
        } else if (shape.kind == 0x11)
            drawShape(out, s, shape, scaled(fade, floor), scaled(fade, floorDeep), true, 1);
        else if (shape.kind == 0x15)
            drawShape(out, s, shape, scaled(fade, floorDeep), scaled(fade, floor), true, 1);
    }
    // Kind 0x14, of the levels visited
    for (const MapShape& shape : s.plan.shapes)
        if (shape.kind == 0x14 && visited(levels, shape.id))
            drawShape(out, s, shape, blinked(scaled(fade, roomEdge), shape.id), scaled(fade, floor), true, 2);
    // The walls and the rest (FUN_00484e5b)
    for (const MapShape& shape : s.plan.shapes) {
        const int k = shape.kind;
        const bool plain = k < 0x32 && ((k != 3 && k > 2) || shape.id == 0) && k != 8 && k != 7 && k != 9 && k != 0x13
                           && k != 0xB && k != 0xD && k != 0xF && k != 0x11 && k != 0x15 && k != 0x14 && k != 0x16
                           && k != 0xDE;
        if (!plain)
            continue;
        uint32_t c = k == 0x10 ? scaled(fade / 3, blue) : k < 4 ? scaled(fade, dim) : scaled(fade, wall);
        if (k == 3)
            c = scaled(fade, wall);
        const int id = k < 5 ? -1 : shape.id;
        if (k >= 5 && !visited(levels, id))
            continue;
        c = blinked(c, id);
        const int blend = k == 4 || k == 6 || k == 10 ? 1 : 2;
        const bool filled = k == 3 || k == 4 || k == 6 || k == 10 || k == 0xC || k == 0x14 || k == 0x10;
        const uint32_t fill = k == 0xC || k == 0x10 ? scaled(fade, floor) : c;
        drawShape(out, s, shape, fill, c, filled, blend);
    }
    // The rooms (kinds 0, 1, 8): the levels visited, brown
    for (const MapShape& shape : s.plan.shapes) {
        if (!isRoom(shape))
            continue;
        const int id = (shape.kind & 7) == 0 ? shape.id : -1;
        if (!visited(levels, id))
            continue;
        uint32_t fill = scaled(fade, floor);
        uint32_t edge = scaled(fade, shape.kind == 0 ? wall : roomEdgeLit);
        fill = blinked(fill, id);
        edge = blinked(edge, id);
        drawShape(out, s, shape, fill, edge, true, (shape.kind & 7) != 0 ? 1 : 2);
    }
    // Grass, water and fire (kinds 7, 9, 0x13)
    for (const MapShape& shape : s.plan.shapes) {
        if ((shape.kind != 7 && shape.kind != 9 && shape.kind != 0x13) || !visited(levels, shape.id))
            continue;
        const uint32_t c = shape.kind == 7   ? scaled(fade >> 3, brighter(0x53A81C))
                           : shape.kind == 9 ? scaled(fade * 3 >> 2, brighter(0x7D8350))
                                             : scaled(fade, brighter(0x84CF9));
        const uint32_t b = blinked(c, shape.id);
        drawShape(out, s, shape, b, b, true, 2);
    }
    // Kinds 0xD and 0xF
    for (const MapShape& shape : s.plan.shapes) {
        if (shape.kind == 0xD)
            drawShape(out, s, shape, scaled(fade / 2, floor), scaled(fade / 2, floor), true, 1);
        else if (shape.kind == 0xF)
            drawShape(out, s, shape, scaled(fade / 2, roomEdge), scaled(fade / 2, roomEdge), true, 1);
    }
    addMasks(out);
    // The grid, every 800 units inside the frame (FUN_00482a09; drawn half
    // over again and again: its own colour)
    const uint32_t gridColour = scaled(fade >> 1, 0x2B3D42);
    for (int x = s.left - 5000; x < s.right + 5000; x += 800) {
        float sx, sy;
        onScreen(s, x, 0, sx, sy);
        if (sx > 60 && sx < 636)
            addLine(out, sx, 16, sx, 440, gridColour, gridColour, 1);
    }
    for (int y = s.bottom - 5000; y < s.top + 5000; y += 800) {
        float sx, sy;
        onScreen(s, 0, y, sx, sy);
        if (sy > 16 && sy < 440)
            addLine(out, 60, sy, 636, sy, gridColour, gridColour, 1);
    }
    return out;
}

std::vector<OverlayRect> mapRects(const MapScreen& s)
{
    std::vector<OverlayRect> out;
    // The frame over the plan: the page's two pictures (0x404040)
    addPicture(out, s, "Layer1", 60, 12, 0xFF808080u);
    addPicture(out, s, "Layer1bis", 512, 12, 0xFF808080u);
    const uint32_t text = drawn(scaled(int(s.fade), 0x808080));
    if (!s.name.empty())
        addText(out, s, s.name, s.nameX, 0x1B8, text);
    if (!s.plans.empty()) {
        char counter[32];
        std::snprintf(counter, sizeof(counter), "%d / %d", s.index + 1, int(s.plans.size()));
        addText(out, s, counter, 20, 20, text);
    }
    return out;
}
