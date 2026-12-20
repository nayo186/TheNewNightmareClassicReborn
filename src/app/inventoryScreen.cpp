#include "inventoryScreen.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int kAtlasWidth = 2048, kAtlasHeight = 2048;
constexpr const char* kWhite = "WHITE";
constexpr const char* kTextFont = "BMP_C7_ING";

// The file's texts (FUN_00466a86 of its page): the parts, the actions and,
// from 215, the items' names (FUN_0046e570 with n + 0xD7)
constexpr int kPartTexts[kInventoryParts] = { 2, 0, 3, 4 };
constexpr int kActionTexts[] = { 7, 8, 9, 11, 10, 12, 19 };
constexpr int kItemNames = 0xD7;

// Where things go (pixels of 640 x 480), from the file's page (its DRAM from
// +0x60: pictures, the name's line, the shades) and the functions that make
// the screen
constexpr float kMenuX = 0x1C8, kMenuTop = 200, kMenuStep = 40;  // FUN_004442a8
constexpr float kHeaderX = 0x1C0;                                 // FUN_00445eaa: the part's name, red
constexpr uint32_t kHeaderColour = 0xFF0000BDu;
constexpr float kItemsX = 0x3C, kItemsY = 0x14, kItemsRowStep = 0x42;  // FUN_00444647
constexpr float kNameX = 0x28, kNameY = 0x154;                          // the page's label
constexpr float kMessageX = 0x34, kMessageY = 0x118;                    // FUN_0044632b
constexpr float kLifeX = 0x1BB, kLifeTop = 0x20, kLifeBottom = 0x59;    // FUN_004481c0
constexpr int kLifeColumns = 0x9D;
// Ours: the rows of items inside the panel (the game draws a fifth one under
// it); past them the list scrolls, with a thin bar at the panel's right
constexpr int kShownRows = 4;
constexpr float kScrollX = 391, kScrollWidth = 2;

// A part's items in a row: from 60, a weapon's 132 apart and others 66, a new
// row past x 330 (FUN_004449e7, FUN_00444647)
float itemStep(int part)
{
    return part == kPartWeapons ? 132.0f : 66.0f;
}

int itemsPerRow(int part)
{
    int count = 1;
    for (float x = kItemsX + itemStep(part); x <= 0x18C - itemStep(part); x += itemStep(part))
        count++;
    return count;
}

uint32_t rgba(int r, int g, int b, int a = 255)
{
    return uint32_t(a) << 24 | uint32_t(b) << 16 | uint32_t(g) << 8 | uint32_t(r);
}

// A colour 0xBBGGRR of the game made that bright (0..1), opaque
uint32_t gameColour(uint32_t bgr, float light)
{
    light = std::clamp(light, 0.0f, 1.0f);
    const int r = int(float(bgr & 0xFF) * light), g = int(float(bgr >> 8 & 0xFF) * light),
              b = int(float(bgr >> 16 & 0xFF) * light);
    return rgba(r, g, b);
}

const InventoryScreen::Placed* placedPicture(const InventoryScreen& s, const std::string& name)
{
    for (const InventoryScreen::Placed& p : s.placed)
        if (p.name == name)
            return &p;
    return nullptr;
}

void addPicture(std::vector<OverlayRect>& out, const InventoryScreen& s, const std::string& name, float x, float y,
                uint32_t colour = 0xFFFFFFFFu, float width = -1, float height = -1)
{
    const InventoryScreen::Placed* p = placedPicture(s, name);
    if (!p)
        return;
    const float w = float(s.atlasWidth), h = float(s.atlasHeight);
    out.push_back({ x, y, width < 0 ? float(p->width) : width, height < 0 ? float(p->height) : height,
                    (float(p->x) + 0.5f) / w, (float(p->y) + 0.5f) / h, (float(p->x + p->width) - 0.5f) / w,
                    (float(p->y + p->height) - 0.5f) / h, colour, true });
}

void addBox(std::vector<OverlayRect>& out, const InventoryScreen& s, float x, float y, float width, float height,
            uint32_t colour, uint32_t colourRight = 0)
{
    addPicture(out, s, kWhite, x, y, colour, width, height);
    out.back().colourRight = colourRight;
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

void addText(std::vector<OverlayRect>& out, const InventoryScreen& s, const MenuFont& font, const std::string& text,
             float x, float y, uint32_t colour, float narrow = 1.0f)
{
    const InventoryScreen::Placed* p = placedPicture(s, font.picture);
    if (!p)
        return;
    const float w = float(s.atlasWidth), h = float(s.atlasHeight);
    for (unsigned char c : text) {
        const MenuGlyph& g = font.glyphs[c];
        if (g.right > g.left)
            out.push_back({ narrow < 1.0f ? x : std::round(x), y + float(g.top - g.rowTop),
                            float(g.right - g.left) * narrow, float(g.bottom - g.top), float(p->x + g.left) / w,
                            float(p->y + g.top) / h, float(p->x + g.right) / w, float(p->y + g.bottom) / h, colour,
                            true });
        x += advance(font, c) * narrow;
    }
}

// Ours: a big name wider than the room from its column (column, fixed in the
// game) to the screen's right edge is narrowed to fit, as tall as the others
// ("DOCUMENTOS" in Spanish went past it, as a tab and as the red title)
void addFittedText(std::vector<OverlayRect>& out, const InventoryScreen& s, const MenuFont& font,
                   const std::string& text, float x, float y, uint32_t colour, float column)
{
    const float room = 640.0f - 6.0f - column, width = textWidth(font, text);
    addText(out, s, font, text, x, y, colour, width > room ? room / width : 1.0f);
}

// A text cut into lines no wider than "width"
std::vector<std::string> wrapLines(const MenuFont& font, const std::string& text, float width)
{
    std::vector<std::string> lines;
    std::string line, word;
    auto flush = [&]() {
        if (word.empty())
            return;
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(font, longer) > width) {
            lines.push_back(line);
            line = word;
        } else
            line = longer;
        word.clear();
    };
    for (char c : text) {
        if (c == ' ' || c == '\n') {
            flush();
            if (c == '\n' && !line.empty()) {
                lines.push_back(line);
                line.clear();
            }
        } else
            word += c;
    }
    flush();
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

const MenuFont* bigFont(const InventoryScreen& s)
{
    return s.file.fonts.empty() ? nullptr : &s.file.fonts[0];  // BMP_OLDBOOK
}

std::string text(const InventoryScreen& s, int number)
{
    return number >= 0 && size_t(number) < s.file.texts.size() ? s.file.texts[size_t(number)] : std::string();
}

// The life's state (FUN_004481c0): 0 full, 1 hurt, 2 under 76, 3 under 26
int lifeState(int life)
{
    return life < 26 ? 3 : life < 76 ? 2 : life < 100 ? 1 : 0;
}

// Puts a picture in the image: on a shelf of the height of the tallest one
struct Packer {
    int x = 0, y = 0, shelf = 0;
    bool place(int width, int height, int& outX, int& outY)
    {
        if (x + width > kAtlasWidth) {
            x = 0;
            y += shelf;
            shelf = 0;
        }
        if (y + height > kAtlasHeight)
            return false;
        outX = x;
        outY = y;
        x += width + 1;
        shelf = std::max(shelf, height + 1);
        return true;
    }
};

void copyPicture(InventoryScreen& out, Packer& packer, const MenuPicture& picture)
{
    int x, y;
    if (!packer.place(picture.width, picture.height, x, y))
        return;
    for (int row = 0; row < picture.height; row++)
        std::copy_n(picture.rgba.begin() + size_t(row) * size_t(picture.width), size_t(picture.width),
                    out.atlas.begin() + size_t(y + row) * kAtlasWidth + size_t(x));
    out.placed.push_back({ picture.name, x, y, picture.usedWidth, picture.usedHeight });
}

// A picture of the file blended over the backdrop at x, y
void blendOnBackdrop(InventoryScreen& s, const std::string& name, int x, int y)
{
    const MenuPicture* p = menuPicture(s.file, name);
    if (!p)
        return;
    for (int row = 0; row < p->usedHeight; row++)
        for (int column = 0; column < p->usedWidth; column++) {
            const int px = x + column, py = y + row;
            if (px < 0 || py < 0 || px >= 640 || py >= 480)
                continue;
            const uint32_t c = p->rgba[size_t(row) * size_t(p->width) + size_t(column)];
            if ((c >> 24) != 0)
                s.backdrop[size_t(py) * 640 + size_t(px)] = c | 0xFF000000u;
        }
}

// The backdrop (FUN_004438e5's page, FUN_00447fd0): the shades of the page
// (the panel of the items from 0x0B0C0D at its top to 0x151519 at its
// bottom; around it from black), a grid of lines 0x2B2B33 every 40 pixels
// around the panel, and the panel's frame and the life's
void makeBackdrop(InventoryScreen& s)
{
    s.backdrop.assign(size_t(640) * 480, 0);
    for (int y = 0; y < 480; y++) {
        const float around = y < 304 ? float(y) / 304.0f : 1.0f - float(y - 304) / 176.0f;
        const float panel = float(y) / 320.0f;
        for (int x = 0; x < 640; x++) {
            const bool inPanel = x >= 40 && x < 400 && y < 320;
            const float t = inPanel ? panel : around;
            const int r = inPanel ? int(0x0B + (0x15 - 0x0B) * t) : int(1 + 0x14 * t);
            const int g = inPanel ? int(0x0C + (0x15 - 0x0C) * t) : int(1 + 0x14 * t);
            const int b = inPanel ? int(0x0D + (0x19 - 0x0D) * t) : int(1 + 0x18 * t);
            s.backdrop[size_t(y) * 640 + size_t(x)] = rgba(r, g, b);
        }
    }
    auto line = [&](int x0, int y0, int x1, int y1) {
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
                if (x >= 0 && y >= 0 && x < 640 && y < 480) {
                    uint32_t& c = s.backdrop[size_t(y) * 640 + size_t(x)];
                    const int r = std::min(255, int(c & 0xFF) + 0x2B), g = std::min(255, int(c >> 8 & 0xFF) + 0x2B),
                              b = std::min(255, int(c >> 16 & 0xFF) + 0x33);
                    c = rgba(r, g, b);
                }
    };
    for (int x = 0; x < 640; x += 40)
        line(x, x < 40 || x > 360 ? 0 : 0x130, x, 479);
    for (int y = 0; y < 480; y += 40) {
        if (y < 0x130) {
            line(0, y, 40, y);
            line(400, y, 639, y);
        } else
            line(0, y, 639, y);
    }
    blendOnBackdrop(s, "BMP_V", 32, 0);
    blendOnBackdrop(s, "BMP_V2", 396, 0);
    blendOnBackdrop(s, "BMP_COIN", 32, 270);
    blendOnBackdrop(s, "BMP_COIN2", 364, 270);
    blendOnBackdrop(s, "BMP_H", 86, 304);
    blendOnBackdrop(s, "BMP_H", 220, 304);
    blendOnBackdrop(s, "BMP_LIFEBAR", 440, 32);
}

// The corners of an item chosen (FUN_00442cf4: FUN_004a5c53 with -6): two
// brackets round it
void addBrackets(std::vector<OverlayRect>& out, const InventoryScreen& s, float x, float y, float width, float height,
                 uint32_t colour)
{
    addBox(out, s, x, y, 1, height, colour);
    addBox(out, s, x + width - 1, y, 1, height, colour);
    addBox(out, s, x, y, 6, 1, colour);
    addBox(out, s, x, y + height - 1, 6, 1, colour);
    addBox(out, s, x + width - 6, y, 6, 1, colour);
    addBox(out, s, x + width - 6, y + height - 1, 6, 1, colour);
}

// A row of the menu or of the actions (FUN_00442974): the line over it
// (BMP_LINE_SELECTION for the chosen one), a shade from it to the bottom
// right of the screen (light to the right for the chosen one) and its name,
// the chosen one sliding to the left
void addMenuRow(std::vector<OverlayRect>& out, const InventoryScreen& s, const std::string& name, int row,
                float y, bool chosen, bool active)
{
    const MenuFont* font = bigFont(s);
    if (!font)
        return;
    const float x = kMenuX - 2.0f * float(row >= 0 && row < 8 ? s.slides[row] : 0);
    const bool lit = chosen && active;
    addBox(out, s, x - 10, y - 1, 640 - (x - 10), 480 - (y - 1), rgba(0x0B, 0x0A, 0x09),
           lit ? rgba(0xC4, 0xC2, 0xB8) : rgba(0x0B, 0x0A, 0x09));
    addPicture(out, s, lit ? "BMP_LINE_SELECTION" : "BMP_LINE_NOSELECTION", x - 10, y - 4, gameColour(0xB4B4B4, 1));
    const uint32_t colour = lit ? gameColour(0xFFFFFF, float(s.labelLight) / 255.0f) : gameColour(0xB4B4B4, 1);
    addFittedText(out, s, *font, name, x, y, colour, kMenuX);
}

} // namespace

bool loadInventoryScreen(const std::string& dataFolder, int hero, const MenuFile& textFont, InventoryScreen& out)
{
    out = InventoryScreen();
    if (!loadMenuFile(dataFolder, hero == 1 ? "INT/invent1" : "INT/invent2", out.file) || out.file.fonts.empty())
        return false;
    out.hero = hero;
    out.tables = readInventoryTables(out.file.tables);
    out.atlasWidth = kAtlasWidth;
    out.atlasHeight = kAtlasHeight;
    out.atlas.assign(size_t(kAtlasWidth) * kAtlasHeight, 0);
    Packer packer;
    // A white square for the plain boxes
    {
        MenuPicture white;
        white.name = kWhite;
        white.width = white.height = white.usedWidth = white.usedHeight = 4;
        white.rgba.assign(16, 0xFFFFFFFFu);
        copyPicture(out, packer, white);
        InventoryScreen::Placed& p = out.placed.back();
        p.x += 1;
        p.y += 1;
        p.width = p.height = 2;
    }
    for (const MenuPicture& picture : out.file.pictures)
        copyPicture(out, packer, picture);
    if (const MenuPicture* font = menuPicture(textFont, kTextFont))
        copyPicture(out, packer, *font);
    for (const MenuFont& f : textFont.fonts)
        if (f.picture == kTextFont)
            out.textFont = f;
    makeBackdrop(out);
    // The life's lines from y 32 to 89, but not out of its frame's shape
    const MenuPicture* frame = menuPicture(out.file, "BMP_LIFEBAR");
    for (int k = 0; k < kLifeColumns; k++) {
        out.lifeTop[k] = kLifeTop;
        out.lifeBottom[k] = kLifeBottom;
        const int x = int(kLifeX) - 440 + k;
        if (!frame || x < 0 || x >= frame->usedWidth)
            continue;
        int top = -1, bottom = -1;
        for (int y = 0; y < frame->usedHeight; y++)
            if ((frame->rgba[size_t(y) * size_t(frame->width) + size_t(x)] >> 24) != 0) {
                if (top < 0)
                    top = y;
                bottom = y;
            }
        if (top >= 0) {
            out.lifeTop[k] = std::max(kLifeTop, 32.0f + float(top));
            out.lifeBottom[k] = std::min(kLifeBottom, 32.0f + float(bottom + 1));
        }
    }
    out.loaded = true;
    return true;
}

std::string inventoryItemName(const InventoryScreen& screen, int item)
{
    return text(screen, kItemNames + item);
}

std::string inventoryActionName(const InventoryScreen& screen, int action)
{
    return action >= 0 && action <= kDoConsult ? text(screen, kActionTexts[action]) : std::string();
}

std::vector<int> inventoryActions(const InventoryScreen& screen, int part, int item)
{
    switch (part) {
    case kPartWeapons:
        if (itemKind(screen.tables, item) == ItemKind::Ammunition)
            return { kDoExamine };
        return { kDoEquip, kDoExamine, kDoReload };
    case kPartObjects:
        return { kDoUse, kDoExamine, kDoCombine, kDoSplit };
    case kPartDocuments:
        return { kDoConsult, kDoExamine };
    default:
        return {};
    }
}

bool stepInventoryScreen(InventoryScreen& s, float milliseconds)
{
    bool heart = false;
    if (s.messageMilliseconds > 0 && (s.messageMilliseconds -= milliseconds) <= 0)
        s.message.clear();
    s.clock += milliseconds;
    // Ours: the list scrolls a row when the chosen item leaves the rows shown
    const int perRow = itemsPerRow(s.part), rows = (int(s.entries.size()) + perRow - 1) / perRow;
    const int chosenRow = s.entry / perRow;
    if (chosenRow < s.firstRow)
        s.firstRow = chosenRow;
    if (chosenRow >= s.firstRow + kShownRows)
        s.firstRow = chosenRow - kShownRows + 1;
    s.firstRow = std::clamp(s.firstRow, 0, std::max(rows - kShownRows, 0));
    for (; s.clock >= 1000.0f / 60.0f; s.clock -= 1000.0f / 60.0f) {
        // The rows of the menu (or of the actions): the chosen one at 8
        const bool onActions = s.step == InventoryStep::Actions;
        for (int k = 0; k < 8; k++) {
            const bool chosen = (s.step == InventoryStep::Menu && k == s.part) || (onActions && k == s.action);
            if (chosen)
                s.slides[k] = 8;
            else if (s.slides[k] > 0)
                s.slides[k]--;
        }
        s.labelLight += s.labelStep;
        if (s.labelLight > 0xFF) {
            s.labelStep = -s.labelStep;
            s.labelLight = 0xFF;
        }
        if (s.labelLight < 0x40) {
            s.labelStep = -s.labelStep;
            s.labelLight = 0x40;
        }
        // The beat: 2 columns a frame (3 under 76 of life, 4 under 26), again
        // after 314 with the heart's sound
        const int state = lifeState(s.life);
        s.beat += state == 3 ? 4 : state == 2 ? 3 : 2;
        if (s.beat > 0x13A) {
            s.beat = 0;
            heart = true;
        }
    }
    return heart;
}

std::vector<OverlayRect> inventoryRects(const InventoryScreen& s)
{
    std::vector<OverlayRect> out;
    if (!s.loaded)
        return out;
    const MenuFont* big = bigFont(s);
    const MenuFont& small = s.textFont;
    // The life (FUN_004481c0): a line from y 32 to 89 (FUN_004a55d9, one
    // pixel of the screen wide) per pixel from x 443, lit as the beat goes
    // by and fading behind it: the colour of its state (0xD7BC23, 0x8000,
    // 0x80FF, 0xFF: blue, green, orange, red) darkened by 256 - 4 x its
    // distance, half see-through (mode 2)
    static const uint32_t kLifeColours[4] = { 0xD7BC23, 0x008000, 0x0080FF, 0x0000FF };
    const int state = lifeState(s.life);
    for (int k = 0; k < kLifeColumns; k++) {
        if (k >= s.beat)
            break;
        const int light = std::min(0xFF, 0x100 - 4 * (s.beat - k));
        if (light <= 0)
            continue;
        const uint32_t colour = gameColour(kLifeColours[state], float(light) / 255.0f) & 0x00FFFFFFu;
        if (s.lifeBottom[k] <= s.lifeTop[k])
            continue;
        addBox(out, s, kLifeX + float(k), s.lifeTop[k], 1, s.lifeBottom[k] - s.lifeTop[k], colour | 0x80000000u);
        out.back().hairline = true;
    }
    // The portrait over it, and the life's state over the frame
    addPicture(out, s, s.hero == 1 ? "BMP_ALINE" : "BMP_CARNBY", 516, 2);
    addPicture(out, s, "BMP_LIFE_STATE_" + std::to_string(state + 1), 420, 20);

    if (!big)
        return out;
    // Saving with the charm (FUN_0044202b): the title at 0x1A0, 0xA0 in red
    // (0xBD), the rows from 0x3C, 0x14 a line apart (0x808080; the chosen one
    // white), the lines at 0x20, 0x14C and 0x20, 0x1A0 (0xB4A8A8)
    if (s.step == InventoryStep::Save) {
        const InventorySavePage& page = s.save;
        addText(out, s, *big, page.title, 0x1A0, 0xA0, gameColour(0x0000BD, 1));
        float y = 0x14;
        for (size_t k = 0; k < page.rows.size(); k++) {
            addText(out, s, small, page.rows[k], 0x3C, y,
                    gameColour(int(k) == page.chosen ? 0xFFFFFF : 0x808080, 1));
            y += float(small.height);
        }
        for (int k = 0; k < 2; k++) {
            float lineY = k == 0 ? float(0x14C) : float(0x1A0);
            for (const std::string& line : wrapLines(small, page.lines[k], 0x240)) {
                addText(out, s, small, line, 0x20, lineY, gameColour(0xB4A8A8, 1));
                lineY += float(small.height) + 2;
            }
        }
        return out;
    }
    // The menu, or the part's name and the actions of its items
    if (s.step == InventoryStep::Menu) {
        for (int k = 0; k < kInventoryParts; k++)
            addMenuRow(out, s, text(s, kPartTexts[k]), k, kMenuTop + kMenuStep * float(k), k == s.part, true);
    } else if (s.step == InventoryStep::Examine) {
        addFittedText(out, s, *big, inventoryActionName(s, kDoExamine), kHeaderX, kMenuTop, kHeaderColour, kHeaderX);
    } else {
        addFittedText(out, s, *big, text(s, kPartTexts[s.part]), kHeaderX, kMenuTop, kHeaderColour, kHeaderX);
        for (size_t k = 0; k < s.actions.size(); k++)
            addMenuRow(out, s, inventoryActionName(s, s.actions[k]), int(k), kMenuTop + kMenuStep * float(k + 1),
                       int(k) == s.action, s.step == InventoryStep::Actions);
    }

    // The items of the part (FUN_004449e7, FUN_00444647): from 60, 20, a
    // weapon's 132 apart, others 66, a row of 66 lower past x 330; the chosen
    // one in brackets (white while its actions are chosen), the others a
    // little darker; how many under its right side. Ours: only the rows
    // inside the panel, from the first one shown
    if (s.step != InventoryStep::Examine) {
        const float step = itemStep(s.part);
        const int perRow = itemsPerRow(s.part);
        float x = kItemsX, y = kItemsY;
        for (size_t k = size_t(s.firstRow) * size_t(perRow);
             k < s.entries.size() && k < size_t(s.firstRow + kShownRows) * size_t(perRow); k++) {
            const InventoryEntry& e = s.entries[k];
            std::string picture = "ITEM_" + std::to_string(e.item);
            if (!placedPicture(s, picture))
                picture = "DEFAULT";
            const InventoryScreen::Placed* p = placedPicture(s, picture);
            const float width = p ? float(p->width) : 64, height = p ? float(p->height) : 64;
            const bool chosen = int(k) == s.entry && s.step != InventoryStep::Menu;
            addPicture(out, s, picture, x + 1, y, gameColour(0xFFFFFF, chosen ? 1.0f : float(0x64) / float(0x80)));
            if (!e.label.empty())
                addText(out, s, small, e.label, x + width - textWidth(small, e.label) - 2, y + height - float(small.height) - 2,
                        gameColour(0xB4B4B4, 1));
            if (chosen)
                addBrackets(out, s, x - 1, y - 1, width + 2, height + 1,
                            s.step == InventoryStep::Actions ? rgba(255, 255, 255) : gameColour(0xB4B4B4, 1));
            x += step;
            if (x > 0x18C - step) {
                x = kItemsX;
                y += kItemsRowStep;
            }
        }
        // Ours: a thin bar at the panel's right when there are more rows,
        // in the game's colours (the grid's line, the labels' grey)
        const int rows = (int(s.entries.size()) + perRow - 1) / perRow;
        if (rows > kShownRows) {
            const float top = kItemsY, height = kItemsRowStep * kShownRows - 2;
            addBox(out, s, kScrollX, top, kScrollWidth, height, rgba(0x36, 0x37, 0x40));
            addBox(out, s, kScrollX, top + height * float(s.firstRow) / float(rows), kScrollWidth,
                   height * float(kShownRows) / float(rows), gameColour(0xB4B4B4, 1));
        }
    }

    // The chosen item's name at the bottom left, or the description of the
    // one looked at
    if (s.step == InventoryStep::Examine) {
        float y = kNameY;
        for (const std::string& line : wrapLines(small, s.description, 560)) {
            addText(out, s, small, line, kNameX, y, gameColour(0xFFFFFF, 1));
            y += float(small.height) + 2;
        }
    } else if (s.step != InventoryStep::Menu && size_t(s.entry) < s.entries.size()) {
        addText(out, s, small, inventoryItemName(s, s.entries[size_t(s.entry)].item), kNameX, kNameY, gameColour(0xFFFFFF, 1));
    }
    // A message for a while ("This object cannot be used here.")
    if (!s.message.empty()) {
        float y = kMessageY;
        for (const std::string& line : wrapLines(small, s.message, 0x154)) {
            addText(out, s, small, line, kMessageX, y, gameColour(0xFFFFFF, 1));
            y += float(small.height) + 2;
        }
    }
    return out;
}
