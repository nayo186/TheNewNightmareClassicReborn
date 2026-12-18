#include "bookReader.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

constexpr int kAtlasWidth = 2048, kAtlasHeight = 1024;  // the paper (640 wide) and the font (512) side by side
constexpr const char* kWhite = "WHITE";
// The notebook's page before each note (FUN_00455afb, the game's text):
// <font hspacing= -1><window left=10 right=10 top=10 bottom=10>, then <br>
constexpr const char* kNotebookStart = "<font hspacing= -1><window left=10 right=10 top=10 bottom=10><br> ";

const BookReader::Placed* placedPicture(const BookReader& b, const std::string& name)
{
    for (const BookReader::Placed& p : b.placed)
        if (p.name == name)
            return &p;
    return nullptr;
}

const MenuFont* bookFont(const BookReader& b)
{
    return b.file.fonts.empty() ? nullptr : &b.file.fonts[0];  // BMP_OLDBOOK
}

float advance(const BookReader& b, const MenuFont& font, unsigned char c)
{
    const MenuGlyph& g = font.glyphs[c];
    return (g.right > g.left ? float(g.right - g.left) : float(font.height) * 0.3f) + float(b.hspacing);
}

float textWidth(const BookReader& b, const MenuFont& font, const std::string& text)
{
    float width = 0;
    for (unsigned char c : text)
        width += advance(b, font, c);
    return width;
}

// A number after "name=" in a tag (0 if none)
int tagValue(const std::string& tag, const std::string& name, int otherwise = 0)
{
    size_t at = tag.find(name + "=");
    if (at == std::string::npos)
        return otherwise;
    at += name.size() + 1;
    while (at < tag.size() && tag[at] == ' ')
        at++;
    return std::atoi(tag.c_str() + at);
}

std::string tagText(const std::string& tag, const std::string& name)
{
    size_t at = tag.find(name + "=\"");
    if (at == std::string::npos)
        return {};
    at += name.size() + 2;
    const size_t end = tag.find('"', at);
    return end == std::string::npos ? std::string() : tag.substr(at, end - at);
}

// Cuts a marked-up text into pages: words go on lines as wide as the window,
// lines on pages as high as it
void layOut(BookReader& b, const std::string& text, bool newPageEach)
{
    const MenuFont* font = bookFont(b);
    if (!font)
        return;
    // The window, in pixels of 640 x 480 (the file's are of 320 x 240)
    float left = 0, top = 0, right = 640, bottom = 480;
    float lineHeight = float(font->height);
    BookReader::Page page;
    float y = 0;
    std::string line, word;
    bool started = false;
    // The pen is at the top of its window: its line goes there even if the
    // window is lower than a line (FUN_004a9321 turns the page only when it
    // goes down to a line that does not fit)
    bool atTop = true;
    auto newPage = [&]() {
        if (!page.lines.empty() || !page.picture.empty())
            b.pages.push_back(page);
        page = BookReader::Page();
        y = top;
        atTop = true;
    };
    auto putLine = [&]() {
        if (!started) {
            y = top;
            started = true;
            atTop = true;
        }
        if (!atTop && y + lineHeight > bottom)
            newPage();
        if (!line.empty())
            page.lines.push_back({ left, y, line });
        y += lineHeight;
        atTop = false;
        line.clear();
    };
    auto putWord = [&]() {
        if (word.empty())
            return;
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && left + textWidth(b, *font, longer) > right)
            putLine();
        line = line.empty() ? word : line + " " + word;
        word.clear();
    };
    for (size_t k = 0; k < text.size(); k++) {
        const char c = text[k];
        if (c == '<') {
            const size_t end = text.find('>', k);
            if (end == std::string::npos)
                break;
            const std::string tag = text.substr(k + 1, end - k - 1);
            k = end;
            putWord();
            if (tag.rfind("bitmap", 0) == 0) {
                if (!line.empty())
                    putLine();
                newPage();
                page.picture = tagText(tag, "file");
            } else if (tag.rfind("eop", 0) == 0) {
                if (!line.empty())
                    putLine();
                newPage();
                started = false;
            } else if (tag.rfind("br", 0) == 0) {
                putLine();
            } else if (tag.rfind("window", 0) == 0) {
                // The words so far stay where they were: the window moves the
                // pen to its top left corner (FUN_004a8ce5), on the same page
                // (the Spanish mirror note, book\LECT049, one window a line)
                if (!line.empty())
                    putLine();
                if (tag.find("left=") != std::string::npos) {
                    left = 2.0f * float(tagValue(tag, "left"));
                    right = 640.0f - 2.0f * float(tagValue(tag, "right"));
                    top = 2.0f * float(tagValue(tag, "top"));
                    bottom = 480.0f - 2.0f * float(tagValue(tag, "bottom"));
                } else {
                    left = 2.0f * float(tagValue(tag, "x"));
                    top = 2.0f * float(tagValue(tag, "y"));
                    right = left + 2.0f * float(tagValue(tag, "w", 300));
                    bottom = top + 2.0f * float(tagValue(tag, "h", 220));
                }
                y = top;
                started = true;
                atTop = true;
            } else if (tag.rfind("font", 0) == 0) {
                if (tag.find("hspacing") != std::string::npos)
                    b.hspacing = tagValue(tag, "hspacing");
                lineHeight = float(font->height + tagValue(tag, "vspacing"));
            }
            continue;
        }
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t')
            putWord();
        else
            word += c;
    }
    putWord();
    if (!line.empty())
        putLine();
    if (newPageEach || !page.lines.empty() || !page.picture.empty())
        newPage();
}

void makeAtlas(BookReader& b)
{
    b.atlasWidth = kAtlasWidth;
    b.atlasHeight = kAtlasHeight;
    b.atlas.assign(size_t(kAtlasWidth) * kAtlasHeight, 0);
    int x = 0, y = 0, shelf = 0;
    auto put = [&](const std::string& name, int width, int height, const std::vector<uint32_t>& rgba, int usedW, int usedH) {
        if (x + width > kAtlasWidth) {
            x = 0;
            y += shelf;
            shelf = 0;
        }
        if (y + height > kAtlasHeight)
            return;
        for (int row = 0; row < height; row++)
            std::copy_n(rgba.begin() + size_t(row) * size_t(width), size_t(width),
                        b.atlas.begin() + size_t(y + row) * kAtlasWidth + size_t(x));
        b.placed.push_back({ name, x, y, usedW, usedH });
        x += width + 1;
        shelf = std::max(shelf, height + 1);
    };
    put(kWhite, 4, 4, std::vector<uint32_t>(16, 0xFFFFFFFFu), 4, 4);
    for (const MenuPicture& p : b.file.pictures) {
        if (!b.file.fonts.empty() && p.name == b.file.fonts[0].picture) {
            // The letters are taken away from the paper as bright as they are
            // (blitmode=sub): their soft edges are grey, not see-through. As
            // white with that brightness as its alpha, drawn dark they keep
            // their edges soft
            std::vector<uint32_t> letters(p.rgba.size());
            for (size_t k = 0; k < p.rgba.size(); k++) {
                const uint32_t c = p.rgba[k];
                const uint32_t light = (c >> 24) ? std::max({ c & 0xFF, c >> 8 & 0xFF, c >> 16 & 0xFF }) : 0;
                letters[k] = light << 24 | 0x00FFFFFFu;
            }
            put(p.name, p.width, p.height, letters, p.usedWidth, p.usedHeight);
        } else
            put(p.name, p.width, p.height, p.rgba, p.usedWidth, p.usedHeight);
    }
}

void addPicture(std::vector<OverlayRect>& out, const BookReader& b, const std::string& name, float x, float y,
                uint32_t colour = 0xFFFFFFFFu)
{
    const BookReader::Placed* p = placedPicture(b, name);
    if (!p)
        return;
    const float w = float(b.atlasWidth), h = float(b.atlasHeight);
    out.push_back({ x, y, float(p->width), float(p->height), (float(p->x) + 0.5f) / w, (float(p->y) + 0.5f) / h,
                    (float(p->x + p->width) - 0.5f) / w, (float(p->y + p->height) - 0.5f) / h, colour, true });
}

void addText(std::vector<OverlayRect>& out, const BookReader& b, const std::string& text, float x, float y,
             uint32_t colour)
{
    const MenuFont* font = bookFont(b);
    const BookReader::Placed* p = font ? placedPicture(b, font->picture) : nullptr;
    if (!p)
        return;
    const float w = float(b.atlasWidth), h = float(b.atlasHeight);
    for (unsigned char c : text) {
        const MenuGlyph& g = font->glyphs[c];
        if (g.right > g.left)
            out.push_back({ std::round(x), y + float(g.top - g.rowTop), float(g.right - g.left), float(g.bottom - g.top),
                            float(p->x + g.left) / w, float(p->y + g.top) / h, float(p->x + g.right) / w,
                            float(p->y + g.bottom) / h, colour, true });
        x += advance(b, *font, c);
    }
}

} // namespace

bool loadBook(const std::string& dataFolder, const std::string& path, BookReader& out)
{
    out = BookReader();
    if (!loadMenuFile(dataFolder, path, out.file) || out.file.texts.empty())
        return false;
    makeAtlas(out);
    layOut(out, out.file.texts[0], false);
    out.loaded = !out.pages.empty();
    return out.loaded;
}

bool loadNotebook(const std::string& dataFolder, int hero, const std::vector<int>& notes, BookReader& out)
{
    out = BookReader();
    if (!loadMenuFile(dataFolder, hero == 1 ? "INT/ntbk1" : "INT/ntbk2", out.file))
        return false;
    out.notebook = true;
    makeAtlas(out);
    for (int note : notes)
        if (note >= 0 && size_t(note) < out.file.texts.size())
            layOut(out, std::string(kNotebookStart) + out.file.texts[size_t(note)], true);
    if (out.pages.empty())
        out.pages.push_back(BookReader::Page());  // an empty page
    out.loaded = true;
    return true;
}

std::vector<OverlayRect> bookRects(const BookReader& b)
{
    std::vector<OverlayRect> out;
    if (!b.loaded || size_t(b.page) >= b.pages.size())
        return out;
    const BookReader::Page& page = b.pages[size_t(b.page)];
    // A page with its own picture (the cover, a photo with its caption) has
    // its paper in it: only its text goes over it, in its window
    if (!page.picture.empty()) {
        for (const BookReader::Line& line : page.lines)
            addText(out, b, line.text, line.x, line.y, 0xFF000000u);
        return out;
    }
    // The paper: BMP_LEFT (512 wide) and BMP_RIGHT next to it
    addPicture(out, b, "BMP_LEFT", 0, 0);
    addPicture(out, b, "BMP_RIGHT", 512, 0);
    // The letters, dark on the paper (blitmode=sub: taken away from it)
    for (const BookReader::Line& line : page.lines)
        addText(out, b, line.text, line.x, line.y, 0xFF000000u);
    // The arrows to the pages before and after, and its number
    if (b.page > 0)
        addPicture(out, b, "BMP_PREV", 8, 408, 0xFF404040u);
    if (b.page + 1 < int(b.pages.size()))
        addPicture(out, b, "BMP_NEXT", 568, 408, 0xFF404040u);
    if (!b.notebook && b.pages.size() > 1) {
        const std::string number = std::to_string(b.page + 1) + "/" + std::to_string(b.pages.size());
        if (const MenuFont* font = bookFont(b))
            addText(out, b, number, 320 - textWidth(b, *font, number) / 2, 436, 0x80000000u);
    }
    return out;
}
