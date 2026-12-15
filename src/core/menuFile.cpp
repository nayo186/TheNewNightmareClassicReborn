#include "menuFile.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "dataFile.h"
#include "gameTexts.h"

namespace {

uint16_t u16(const std::vector<uint8_t>& d, size_t at)
{
    return at + 2 <= d.size() ? uint16_t(d[at] | d[at + 1] << 8) : 0;
}

uint32_t u32(const std::vector<uint8_t>& d, size_t at)
{
    return at + 4 <= d.size() ? uint32_t(u16(d, at) | uint32_t(u16(d, at + 2)) << 16) : 0;
}

size_t align32(size_t at)
{
    return (at + 31) & ~size_t(31);
}

std::string textAt(const std::vector<uint8_t>& d, size_t at, size_t most)
{
    std::string s;
    for (size_t k = at; k < d.size() && k < at + most && d[k] != 0; k++)
        s += char(d[k]);
    return s;
}

// The edition's letters of the menu fonts by character code (FUN_004a8870:
// three tables of 256 i16 in alone4.exe, each the letter of the font a code
// draws, -1 none; the game takes the second for fonts of more than 91
// letters, but in the English and French executables that one draws the
// letters with accents without them, so the third, the same in the other
// editions). The Russian one has the Cyrillic letters of Windows-1251 after
// the Latin ones. Found by its contents (codes 0x21..0x7E the letters
// 0..93): the last such table. Read once per data folder; empty if none
const std::vector<int>& executableFontTable(const std::string& dataFolder)
{
    static std::string folder;
    static std::vector<int> table;
    static bool read = false;
    if (read && folder == dataFolder)
        return table;
    read = true;
    folder = dataFolder;
    table.clear();
    std::vector<uint8_t> exe;
    if (!readDataFile((std::filesystem::path(dataFolder) / "alone4.exe").string(), exe))
        return table;
    uint8_t pattern[94 * 2];
    for (int k = 0; k < 94; k++) {
        pattern[2 * k] = uint8_t(k);
        pattern[2 * k + 1] = 0;
    }
    size_t last = 0;
    auto it = std::search(exe.begin(), exe.end(), pattern, pattern + sizeof(pattern));
    while (it != exe.end()) {
        const size_t at = size_t(it - exe.begin());
        if (at >= 0x21 * 2 && (at - 0x21 * 2) % 2 == 0 && at - 0x21 * 2 + 512 <= exe.size())
            last = at - 0x21 * 2;
        it = std::search(it + 1, exe.end(), pattern, pattern + sizeof(pattern));
    }
    if (last != 0)
        for (int c = 0; c < 256; c++)
            table.push_back(int16_t(u16(exe, last + 2 * size_t(c))));
    return table;
}

// The Latin-1 codes of the letters of the menu fonts, in the order they are
// drawn on their pictures (without the executable's table): the 161 both fonts share (from '!' up, the
// letters with accents of Western Europe), then a few of their own
// (BMP_COURIER7: ¡ © ®, an arrow and the buttons of a pad, °; BMP_OLDBOOK:
// three like ¡, © ® ÿ)
std::vector<int> fontCodes(size_t count)
{
    std::vector<int> codes;
    for (int c = 0x21; c <= 0x7E; c++)
        codes.push_back(c);
    for (int c : { 0x88, 0x8A, 0x8B, 0x98, 0x9A, 0x9B, 0x9F, 0xAB, 0xBB, 0xBF })
        codes.push_back(c);
    const int ranges[][2] = { { 0xC0, 0xC5 }, { 0xC7, 0xD6 }, { 0xD8, 0xDD }, { 0xDF, 0xE5 },
                              { 0xE7, 0xEF }, { 0xF1, 0xF6 }, { 0xF8, 0xFD } };
    for (const auto& r : ranges)
        for (int c = r[0]; c <= r[1]; c++)
            codes.push_back(c);
    if (count == 170) {
        codes.push_back(0xFF);
        for (int c : { 0xA1, 0xA9, 0xAE })
            codes.push_back(c);
    } else
        for (int c : { 0xA1, -1, -1, 0xA9, 0xAE, 0xFF })
            codes.push_back(c);
    codes.resize(count, -1);
    return codes;
}

// The DR2D chunk at "at" (its letters): the pictures
bool readPictures(const std::vector<uint8_t>& d, size_t at, std::vector<MenuPicture>& out)
{
    const size_t size = u32(d, at + 4);
    const size_t start = at + 8;
    if (start + size > d.size())
        return false;
    const uint32_t count = u32(d, start);
    size_t p = 4;
    for (uint32_t k = 0; k < count; k++) {
        p = align32(p);
        if (p + 0x2A > size)
            return false;
        MenuPicture picture;
        picture.name = textAt(d, start + p, 32);
        picture.width = u16(d, start + p + 0x20);
        picture.height = u16(d, start + p + 0x22);
        picture.usedWidth = u16(d, start + p + 0x26);
        picture.usedHeight = u16(d, start + p + 0x28);
        p = align32(p + 0x2A);
        const size_t pixels = size_t(picture.width) * size_t(picture.height);
        if (p + 2 * pixels > size)
            return false;
        picture.rgba.resize(pixels);
        for (size_t i = 0; i < pixels; i++) {
            const uint16_t v = u16(d, start + p + 2 * i);
            const uint32_t r = (v >> 10 & 31) * 255 / 31, g = (v >> 5 & 31) * 255 / 31, b = (v & 31) * 255 / 31;
            picture.rgba[i] = ((v & 0x8000) ? 0xFF000000u : 0u) | b << 16 | g << 8 | r;
        }
        p += 2 * pixels;
        out.push_back(std::move(picture));
    }
    return true;
}

// The fonts and texts of the DRAM block (block: where it starts, size)
void readFontsAndTexts(const std::vector<uint8_t>& d, size_t block, size_t size, const std::vector<int>& fontTable,
                       MenuFile& out)
{
    const int fonts = int16_t(u16(d, block + 0x12));
    const uint32_t fontList = u32(d, block + 0x48);
    for (int f = 0; f < fonts && fontList != 0; f++) {
        const size_t entry = block + fontList + 0x28 * size_t(f);
        const uint32_t letters = u32(d, entry);
        if (entry + 0x28 > block + size || letters == 0 || block + letters + 8 > block + size
            || std::memcmp(d.data() + block + letters, "SPC", 3) != 0)
            continue;
        MenuFont font;
        font.picture = textAt(d, entry + 4, 32);
        const size_t count = u16(d, block + letters + 4);
        const std::vector<int> codes = fontCodes(count);
        MenuGlyph byLetter[256];
        int rowTopOf[256];
        int left = 0;
        std::vector<int> row;  // the codes of the row so far
        int rowTop = 0x7FFF, rowBottom = -0x7FFF;
        for (size_t k = 0; k < count; k++) {
            const size_t e = block + letters + 8 + 8 * k;
            if (e + 8 > block + size)
                break;
            const int top = int16_t(u16(d, e)), right = int16_t(u16(d, e + 2));
            const int bottom = int16_t(u16(d, e + 4)), next = int16_t(u16(d, e + 6));
            // One not at the height of its row starts another (the Russian
            // edition's words drawn whole, as ПРИЦЕЛ and КАРТА, are on a row
            // of their own with a word of the row above after them)
            if (!row.empty() && (top >= rowBottom || bottom <= rowTop)) {
                for (int letter : row)
                    rowTopOf[letter] = rowTop;
                row.clear();
                rowTop = 0x7FFF;
                rowBottom = -0x7FFF;
            }
            if (k < 256) {
                byLetter[k] = { left, top, right, bottom, 0 };
                row.push_back(int(k));
            }
            rowTop = std::min(rowTop, top);
            rowBottom = std::max(rowBottom, bottom);
            font.height = std::max(font.height, bottom - top);
            // The next one back to the left starts a row (0 in GOG's fonts, 1
            // in the Russian edition's)
            const bool rowEnds = next <= left || k + 1 == count;
            left = next;
            if (rowEnds) {
                for (int letter : row)
                    rowTopOf[letter] = rowTop;
                row.clear();
                rowTop = 0x7FFF;
                rowBottom = -0x7FFF;
            }
        }
        const size_t drawn = std::min<size_t>(count, 256);
        for (size_t k = 0; k < drawn; k++)
            byLetter[k].rowTop = rowTopOf[k];
        if (fontTable.size() == 256) {
            for (int c = 0; c < 256; c++)
                if (fontTable[size_t(c)] >= 0 && size_t(fontTable[size_t(c)]) < drawn)
                    font.glyphs[c] = byLetter[fontTable[size_t(c)]];
        } else
            for (size_t k = 0; k < drawn; k++)
                if (codes[k] >= 0)
                    font.glyphs[codes[k]] = byLetter[k];
        out.fonts.push_back(font);
    }
    // The texts (+0x50): 0, how many, where their list of places is
    const uint32_t texts = u32(d, block + 0x50);
    if (texts != 0 && texts + 12 <= size) {
        const uint32_t count = u32(d, block + texts + 4), list = u32(d, block + texts + 8);
        for (uint32_t k = 0; k < count && list + 4 * k + 4 <= size; k++) {
            const uint32_t at = u32(d, block + list + 4 * k);
            out.texts.push_back(at != 0 && at < size ? textAt(d, block + at, size - at) : std::string());
        }
    }
    // The tables (+0x58): a list of places of texts, up to the first of them
    // (the inventory's: the kinds of the items, the combinations...)
    const uint32_t tables = u32(d, block + 0x58);
    if (tables != 0 && tables + 4 <= size) {
        const uint32_t first = u32(d, block + tables);
        for (uint32_t k = 0; tables + 4 * k + 4 <= std::min<size_t>(first, size); k++) {
            const uint32_t at = u32(d, block + tables + 4 * k);
            out.tables.push_back(at != 0 && at < size ? textAt(d, block + at, size - at) : std::string());
        }
    }
}

} // namespace

bool loadMenuFile(const std::string& dataFolder, const std::string& relativePath, MenuFile& out)
{
    out = MenuFile();
    std::vector<uint8_t> d;
    if (!readDataFile((std::filesystem::path(dataFolder) / relativePath).string(), d) || d.size() < 12
        || std::memcmp(d.data(), "DRAM", 4) != 0)
        return false;
    const size_t size = u32(d, 4), pointers = u32(d, 8);
    if (12 + size > d.size())
        return false;
    readFontsAndTexts(d, 12, size, executableFontTable(dataFolder), out);
    out.block.assign(d.begin() + 12, d.begin() + std::ptrdiff_t(12 + size));
    // The edition's own texts (translated ones), then the PC version's
    localizeTexts(dataFolder, relativePath, out.texts);
    if (!applyProviderTexts(dataFolder, out))
        namePcKeys(out);
    // The pictures: the DR2D chunk after the DRAM one (a G3DB may come between)
    const char tag[] = "DR2D";
    const auto found = std::search(d.begin() + std::min(d.size(), 12 + size + 4 * pointers), d.end(), tag, tag + 4);
    if (found != d.end() && !readPictures(d, size_t(found - d.begin()), out.pictures))
        return false;
    return true;
}

const MenuPicture* menuPicture(const MenuFile& menu, const std::string& name)
{
    for (const MenuPicture& p : menu.pictures)
        if (p.name == name)
            return &p;
    return nullptr;
}

namespace {

// Each text's console buttons as the PC's keys, where the edition has no
// Provider texts for its menus (GOG's French one: its executable looks for
// them, but they are not installed): the button codes 0xB2 (accept) and 0xB9
// (back) with the words around them, as the French executable names the keys
// in its own texts ("Appuyez sur ENTREE", "Echap")
void replaceAll(std::string& text, const std::string& from, const std::string& to)
{
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
}

}  // namespace

void namePcKeys(MenuFile& menu)
{
    for (std::string& text : menu.texts) {
        replaceAll(text, "Bouton '\xB2", "ENTREE");
        replaceAll(text, "Bouton \xB2", "ENTREE");
        replaceAll(text, "Bouton \xB9", "ECHAP");
        replaceAll(text, "touche \xB2", "touche ENTREE");
    }
}

bool applyProviderTexts(const std::string& dataFolder, MenuFile& menu)
{
    int32_t sum = 0;
    for (const std::string& text : menu.texts)
        for (char c : text)
            sum += int32_t(static_cast<signed char>(c));
    char name[32];
    std::snprintf(name, sizeof(name), "%x.txt", uint32_t(sum));
    std::vector<uint8_t> file;
    if (!readDataFile((std::filesystem::path(dataFolder) / "Provider" / name).string(), file))
        return false;
    const std::string all(file.begin(), file.end());
    const std::string start = "[START]", end = "[END]";
    size_t at = 0;
    for (size_t k = 0; k < menu.texts.size(); k++) {
        size_t from = all.find(start, at);
        if (from == std::string::npos)
            break;
        from += start.size();
        // The text starts on the next line and ends before the line of [END]
        if (all.compare(from, 2, "\r\n") == 0)
            from += 2;
        else if (from < all.size() && all[from] == '\n')
            from += 1;
        size_t to = all.find(end, from);
        if (to == std::string::npos)
            break;
        at = to + end.size();
        if (to >= 2 && all.compare(to - 2, 2, "\r\n") == 0)
            to -= 2;
        else if (to >= 1 && all[to - 1] == '\n')
            to -= 1;
        std::string text = all.substr(from, to > from ? to - from : 0);
        // Its lines as the file's own texts have them
        std::string lines;
        for (size_t i = 0; i < text.size(); i++)
            if (text[i] != '\r')
                lines += text[i];
        menu.texts[k] = lines;
    }
    return true;
}
