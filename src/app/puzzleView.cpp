#include "puzzleView.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int kWidth = 640, kHeight = 480;

// A colour of the screen's things (0x808080: as it is) on a pixel: each
// channel of the colour doubled, 0x80 and more 255 (FUN_00487357), times the
// pixel's
uint32_t tint(uint32_t pixel, uint32_t colour)
{
    uint32_t out = pixel & 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t c = (pixel >> shift) & 0xFF, t = (colour >> shift) & 0xFF;
        const uint32_t doubled = t < 0x80 ? t * 2 : 255;
        out |= (c * doubled / 255) << shift;
    }
    return out;
}

// A pixel blended over another as the game sets OpenGL for a picture
// (FUN_00487357): 1 over it by its alpha, 2 the same at half, 3 added by its
// alpha, 4 what is below times its opposite (GL_ONE_MINUS_SRC_COLOR: black
// leaves it, white darkens it; the telescope's sight)
uint32_t blendPixel(uint32_t below, uint32_t pixel, int blend)
{
    const uint32_t alpha = (pixel >> 24) * (blend == 2 ? 0x7F : 0xFF) / 255;
    uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t d = (below >> shift) & 0xFF, s = (pixel >> shift) & 0xFF;
        uint32_t v = 0;
        switch (blend) {
        case 3: v = std::min<uint32_t>(255, d + s * alpha / 255); break;
        case 4: v = d * (255 - s) / 255; break;
        default: v = (s * alpha + d * (255 - alpha)) / 255; break;
        }
        out |= v << shift;
    }
    return out;
}

// A picture of the file at (x, y), the part of it that is used; its holes
// (alpha 0) leave what is below
void drawPicture(std::vector<uint32_t>& rgba, const MenuPicture& p, int x, int y, uint32_t colour, int blend)
{
    if (blend == 0)
        return;
    const int width = p.usedWidth > 0 ? p.usedWidth : p.width;
    const int height = p.usedHeight > 0 ? p.usedHeight : p.height;
    for (int row = 0; row < height; row++) {
        const int ty = y + row;
        if (ty < 0 || ty >= kHeight)
            continue;
        for (int column = 0; column < width; column++) {
            const int tx = x + column;
            if (tx < 0 || tx >= kWidth)
                continue;
            const uint32_t pixel = p.rgba[size_t(row) * size_t(p.width) + size_t(column)];
            uint32_t& below = rgba[size_t(ty) * kWidth + size_t(tx)];
            below = blendPixel(below, tint(pixel, colour), blend);
        }
    }
}

// A polygon of four corners, in two triangles (0, 1, 2) and (0, 2, 3), its
// colours blended between the corners
void drawPolygon(std::vector<uint32_t>& rgba, const PuzzlePolygon& p)
{
    auto triangle = [&](int a, int b, int c) {
        const float ax = float(p.x[a]), ay = float(p.y[a]), bx = float(p.x[b]), by = float(p.y[b]);
        const float cx = float(p.x[c]), cy = float(p.y[c]);
        const float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
        if (area == 0)
            return;
        const int left = std::max(0, int(std::floor(std::min({ ax, bx, cx }))));
        const int right = std::min(kWidth, int(std::ceil(std::max({ ax, bx, cx }))));
        const int top = std::max(0, int(std::floor(std::min({ ay, by, cy }))));
        const int bottom = std::min(kHeight, int(std::ceil(std::max({ ay, by, cy }))));
        for (int y = top; y < bottom; y++)
            for (int x = left; x < right; x++) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float wa = ((bx - px) * (cy - py) - (cx - px) * (by - py)) / area;
                const float wb = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) / area;
                const float wc = 1.0f - wa - wb;
                if (wa < 0 || wb < 0 || wc < 0)
                    continue;
                uint32_t out = 0xFF000000u;
                for (int shift = 0; shift < 24; shift += 8) {
                    const float v = wa * float((p.colour[a] >> shift) & 0xFF) + wb * float((p.colour[b] >> shift) & 0xFF)
                                    + wc * float((p.colour[c] >> shift) & 0xFF);
                    out |= uint32_t(std::clamp(v, 0.0f, 255.0f)) << shift;
                }
                rgba[size_t(y) * kWidth + size_t(x)] = out;
            }
    };
    // The corners as the game hands them (FUN_004a5658): 0, 3, 1, 2 in a strip
    triangle(0, 3, 1);
    triangle(3, 1, 2);
}

float advance(const MenuFont& font, unsigned char c)
{
    const MenuGlyph& g = font.glyphs[c];
    return g.right > g.left ? float(g.right - g.left) : float(font.height) * 0.3f;
}

// A text of the file in one of its fonts (flags 1: centred across, 2: up
// and down; FUN_0046e33e)
void drawText(std::vector<uint32_t>& rgba, const MenuFile& file, const PuzzleText& t)
{
    if (t.font < 0 || size_t(t.font) >= file.fonts.size() || t.text < 0 || size_t(t.text) >= file.texts.size())
        return;
    const MenuFont& font = file.fonts[size_t(t.font)];
    const MenuPicture* picture = menuPicture(file, font.picture);
    if (!picture)
        return;
    const std::string& text = file.texts[size_t(t.text)];
    float width = 0;
    for (unsigned char c : text)
        width += advance(font, c);
    float x = (t.flags & 1) != 0 ? (kWidth - width) / 2 : float(t.x);
    const int y = (t.flags & 2) != 0 ? (kHeight - font.height) / 2 : t.y;
    for (unsigned char c : text) {
        const MenuGlyph& g = font.glyphs[c];
        for (int row = g.top; row < g.bottom; row++)
            for (int column = g.left; column < g.right; column++) {
                const int tx = int(std::round(x)) + column - g.left, ty = y + row - g.rowTop;
                if (tx < 0 || tx >= kWidth || ty < 0 || ty >= kHeight || column >= picture->width
                    || row >= picture->height)
                    continue;
                const uint32_t pixel = picture->rgba[size_t(row) * size_t(picture->width) + size_t(column)];
                if ((pixel >> 24) != 0)
                    rgba[size_t(ty) * kWidth + size_t(tx)] = tint(pixel, t.colour) | 0xFF000000u;
            }
        x += advance(font, c);
    }
}

} // namespace

bool openPuzzleView(const std::string& dataFolder, const std::string& name, int32_t value, int32_t secondValue,
                    PuzzleView& out)
{
    out = PuzzleView();
    out.name = name;
    std::string path = name;
    while (!path.empty() && (path[0] == '\\' || path[0] == '/'))
        path.erase(path.begin());
    if (!loadMenuFile(dataFolder, path, out.file) || !out.screen.load(out.file.block))
        return false;
    if (!out.screen.objects.empty() && !loadBankModels(dataFolder, path, out.models))
        out.models.clear();
    out.screen.open(value, secondValue);
    return true;
}

void drawPuzzleView(const PuzzleView& view, std::vector<uint32_t>& rgba)
{
    rgba.assign(size_t(kWidth) * kHeight, 0xFF000000u);
    const PuzzleScreen& s = view.screen;
    // By their place in the drawing; the same place: the one made later over
    // (pictures first, then polygons: FUN_00470b1f)
    struct Item {
        int priority;
        size_t order;
        const PuzzleImage* image;
        const PuzzlePolygon* polygon;
    };
    std::vector<Item> items;
    for (const PuzzleImage& i : s.images)
        items.push_back({ i.priority, items.size(), &i, nullptr });
    for (const PuzzlePolygon& p : s.polygons)
        items.push_back({ p.priority, items.size(), nullptr, &p });
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.priority < b.priority; });
    for (const Item& item : items) {
        if (item.image && item.image->shown && item.image->picture >= 0
            && size_t(item.image->picture) < view.file.pictures.size())
            drawPicture(rgba, view.file.pictures[size_t(item.image->picture)], item.image->x, item.image->y,
                        item.image->colour, item.image->blend);
        if (item.polygon && item.polygon->shown)
            drawPolygon(rgba, *item.polygon);
    }
    for (const PuzzleText& t : s.texts)
        if (t.shown)
            drawText(rgba, view.file, t);
}
