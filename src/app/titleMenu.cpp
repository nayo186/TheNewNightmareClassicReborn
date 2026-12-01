#include "titleMenu.h"

#include <algorithm>
#include <cmath>

namespace {

// The pictures used and where they go in the image (2048 x 1024)
struct Wanted {
    bool heroes;  // of select2 (else menu2)
    const char* name;
    int x, y;
};
constexpr Wanted kWanted[] = {
    { false, "BMP_OLDBOOK", 0, 0 },      { true, "BMP_CARNBY", 512, 0 },     { true, "BMP_ALINE", 1024, 0 },
    { true, "BMP_CARNBY2", 1536, 0 },    { true, "BMP_ALINE2", 0, 512 },     { false, "LOGO_FRONT", 512, 512 },
    { false, "BMP_COURIER7", 512, 768 }, { false, "SPRITE_GLOW", 1024, 512 },
};
constexpr int kInGameFontX = 1024, kInGameFontY = 768;  // BMP_C7_ING of ingame2
constexpr int kAtlasWidth = 2048, kAtlasHeight = 1024;

// A white square, for plain rectangles drawn in turn with the pictures
constexpr int kWhiteX = 1408, kWhiteY = 512, kWhiteSize = 4;
constexpr const char* kWhite = "WHITE";

// Colours of the texts (the game's own grey 0xB4B4B4 for what is not chosen)
constexpr uint32_t kChosen = 0xFFFFFFFFu, kNotChosen = 0xFFB4B4B4u, kNotWorking = 0xFF505050u;

// The wheels (FUN_0047ae93): their rows one under the other, a line of the
// font each; the chosen one at y 336 (DAT_0050966c)
constexpr float kChosenTop = 336;

// The names of the actions in Configure Controls (FUN_0047d64b, the English
// game's), in the order of GameAction
const char* const kActionNames[] = { "FORWARDS/UP", "BACKWARDS/DOWN", "LEFT", "RIGHT", "ACTION/FIRE", "FLASHLIGHT",
                                     "RUN", "INVENTORY", "MAP", "RADIO", "FREELOOK", "AIM" };
// Where its texts go: the title at 160, 30 (the big font), each action's name
// at x 100 and its keys at x 360 from y 100 (a line of the small font each),
// Restore Defaults two lines under the last at x 160 (the big font)
constexpr float kControlsTitleX = 160, kControlsTitleY = 30, kControlsTop = 100;
constexpr float kControlNameX = 100, kControlKeysX = 360, kRestoreX = 160;

const TitleMenu::Placed* placedPicture(const TitleMenu& menu, const std::string& name)
{
    for (const TitleMenu::Placed& p : menu.placed)
        if (p.name == name)
            return &p;
    return nullptr;
}

// A colour with its alpha made "amount" (0..1) of what it was
uint32_t faded(uint32_t colour, float amount)
{
    const float a = float(colour >> 24) * std::clamp(amount, 0.0f, 1.0f);
    return (colour & 0x00FFFFFFu) | uint32_t(a) << 24;
}

// A picture of the image drawn at x, y (640 x 480) with that size
void addPicture(std::vector<OverlayRect>& out, const TitleMenu& menu, const std::string& name, float x, float y,
                float width, float height, uint32_t colour = 0xFFFFFFFFu)
{
    const TitleMenu::Placed* p = placedPicture(menu, name);
    if (!p)
        return;
    const float w = float(menu.atlasWidth), h = float(menu.atlasHeight);
    // Half a pixel in, so that the smooth reading does not take the neighbours
    out.push_back({ x, y, width, height, (float(p->x) + 0.5f) / w, (float(p->y) + 0.5f) / h,
                    (float(p->x + p->width) - 0.5f) / w, (float(p->y + p->height) - 0.5f) / h, colour, true });
}

// How far the pen moves after a letter
float advance(const MenuFont& font, unsigned char c)
{
    const MenuGlyph& g = font.glyphs[c];
    // Each letter's box starts where the one before ended: its gap is in it
    return g.right > g.left ? float(g.right - g.left) : float(font.height) * 0.3f;
}

float textWidth(const MenuFont& font, const std::string& text)
{
    float width = 0;
    for (unsigned char c : text)
        width += advance(font, c);
    return width;
}

// A text in a font of the menu at its own size (or scaled), its top left
// at x, y
void addText(std::vector<OverlayRect>& out, const TitleMenu& menu, const MenuFont& font, const std::string& text,
             float x, float y, uint32_t colour, float scale = 1.0f)
{
    const TitleMenu::Placed* p = placedPicture(menu, font.picture);
    if (!p)
        return;
    const float w = float(menu.atlasWidth), h = float(menu.atlasHeight);
    for (unsigned char c : text) {
        const MenuGlyph& g = font.glyphs[c];
        if (g.right > g.left)
            out.push_back({ std::round(x), y + float(g.top - g.rowTop) * scale, float(g.right - g.left) * scale,
                            float(g.bottom - g.top) * scale,
                            float(p->x + g.left) / w, float(p->y + g.top) / h, float(p->x + g.right) / w,
                            float(p->y + g.bottom) / h, colour, true });
        x += advance(font, c) * scale;
    }
}

const MenuFont* fontNamed(const MenuFile& file, const std::string& picture)
{
    for (const MenuFont& f : file.fonts)
        if (f.picture == picture)
            return &f;
    return nullptr;
}

// A text of the menu file, or the English one if the file has no such text
std::string menuText(const MenuFile& file, const std::string& english)
{
    for (const std::string& t : file.texts)
        if (t == english)
            return t;
    return english;
}

// The card of a hero (0 Carnby, 1 Aline) in the texts of select2: one text
// starting with its name in capitals, its lines split by line breaks
std::vector<std::string> heroCard(const MenuFile& file, int hero)
{
    const std::string name = hero == 0 ? "EDWARD CARNBY" : "ALINE CEDRAC";
    std::vector<std::string> card;
    for (const std::string& t : file.texts) {
        if (t.compare(0, name.size(), name) != 0)
            continue;
        std::string line;
        for (char c : t + "\n") {
            if (c == '\n') {
                card.push_back(line);
                line.clear();
            } else
                line += c;
        }
        break;
    }
    if (card.empty())
        card.push_back(hero == 0 ? "Edward Carnby" : "Aline Cedrac");
    return card;
}

// The text of a row of a wheel: menu2's texts, or the game's own (in its
// executable: "Quit", "Confirm Quit", "Continue Playing")
std::string itemName(const TitleMenu& menu, int item)
{
    switch (item) {
    case kTitleNewGame: return menuText(menu.title, menu.playing ? "Resume Game" : "New Game");
    case kTitleLoadGame: return menuText(menu.title, "Load Saved Game");
    case kTitleOptions: return menuText(menu.title, "Options");
    case kTitleCredits: return menuText(menu.title, "Credits");
    case kConfirmQuit: return "Confirm Quit";
    case kContinuePlaying: return "Continue Playing";
    case kEffectsVolume: return menuText(menu.title, "Effects Volume");
    case kMusicVolume: return menuText(menu.title, "Music Volume");
    case kDialogueVolume: return menuText(menu.title, "Dialogue Volume");
    case kStereo: return menuText(menu.title, menu.stereo == 0 ? "Mono" : menu.stereo == 1 ? "Stereo L/R" : "Stereo R/L");
    case kControllerConfiguration: return menuText(menu.title, "Controller Configuration");
    case kTitleQuit: return menuText(menu.title, "Quit");
    default:
        if (item >= kSavedGame && size_t(item - kSavedGame) < menu.savedGames.size())
            return menu.savedGames[size_t(item - kSavedGame)];
        return "";
    }
}

// How a wheel is laid out: where the chosen row goes, how far apart the rows
// are, over how many rows they fade (DAT_00509554) and where they start (-1:
// in the middle). The saved games' list (FUN_0047c875): the chosen one at y
// 200, the rows 3 pixels closer than the font's line, fading over 4 rows,
// from x 80
struct WheelLayout {
    float top, step, fadeRows, left;
};
WheelLayout wheelLayout(const TitleMenu& menu, float height)
{
    if (menu.screen == MenuScreen::LoadList)
        return { 200, height - 3, 4, 80 };
    return { kChosenTop, height, 2, -1 };
}

// Where a row of the wheel goes: the chosen one at its top, the others a
// step above or below
float wheelPlace(const TitleMenu& menu, int row, float height)
{
    const WheelLayout layout = wheelLayout(menu, height);
    return layout.top + float(row - menu.wheelChosen) * layout.step;
}

// The light of a label (FUN_004a6d39): the chosen one beating, the others at
// half of it
uint32_t labelColour(const TitleMenu& menu, bool chosen, uint32_t colour, float fade)
{
    const float light = chosen ? float(menu.labelLight) / 256.0f : 0.5f;
    const uint32_t r = uint32_t(float(colour & 0xFF) * light), g = uint32_t(float(colour >> 8 & 0xFF) * light),
                   b = uint32_t(float(colour >> 16 & 0xFF) * light);
    return faded(0xFF000000u | b << 16 | g << 8 | r, fade);
}

// The lines of a text as the credits cut it (FUN_0047aa79): at each line
// break (\n or \r, each one), the empty ones too
std::vector<std::string> creditLines(const std::string& text)
{
    std::vector<std::string> lines;
    std::string line;
    for (char c : text) {
        if (c == '\n' || c == '\r') {
            lines.push_back(line);
            line.clear();
        } else
            line += c;
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

// A white square in the image, for the plain rectangles
void makeWhite(TitleMenu& out)
{
    for (int y = 0; y < kWhiteSize; y++)
        for (int x = 0; x < kWhiteSize; x++)
            out.atlas[size_t(kWhiteY + y) * kAtlasWidth + size_t(kWhiteX + x)] = 0xFFFFFFFFu;
    out.placed.push_back({ kWhite, kWhiteX + 1, kWhiteY + 1, kWhiteSize - 2, kWhiteSize - 2 });
}

} // namespace

bool loadTitleMenu(const std::string& dataFolder, TitleMenu& out)
{
    out = TitleMenu();
    if (!loadMenuFile(dataFolder, "menu/menu2", out.title) || !loadMenuFile(dataFolder, "menu/select2", out.heroes))
        return false;
    out.atlasWidth = kAtlasWidth;
    out.atlasHeight = kAtlasHeight;
    out.atlas.assign(size_t(kAtlasWidth) * kAtlasHeight, 0);
    for (const Wanted& wanted : kWanted) {
        const MenuPicture* picture = menuPicture(wanted.heroes ? out.heroes : out.title, wanted.name);
        if (!picture)
            continue;
        // The logo and the glow are light on black: their black becomes see
        // through (alpha = the brightest of the colour), so that what is
        // behind (the rays) shows
        const bool light = picture->name == "LOGO_FRONT" || picture->name == "SPRITE_GLOW";
        for (int y = 0; y < picture->height && wanted.y + y < kAtlasHeight; y++)
            for (int x = 0; x < picture->width && wanted.x + x < kAtlasWidth; x++) {
                uint32_t c = picture->rgba[size_t(y) * picture->width + size_t(x)];
                if (light && (c >> 24) != 0) {
                    const uint32_t r = c & 0xFF, g = c >> 8 & 0xFF, b = c >> 16 & 0xFF;
                    const uint32_t a = std::max({ r, g, b });
                    c = a == 0 ? 0 : a << 24 | (b * 255 / a) << 16 | (g * 255 / a) << 8 | (r * 255 / a);
                }
                out.atlas[size_t(wanted.y + y) * kAtlasWidth + size_t(wanted.x + x)] = c;
            }
        out.placed.push_back({ picture->name, wanted.x, wanted.y, picture->usedWidth, picture->usedHeight });
    }
    makeWhite(out);
    if (loadMenuFile(dataFolder, "menu/ingame2", out.inGame))
        if (const MenuPicture* font = menuPicture(out.inGame, "BMP_C7_ING")) {
            for (int y = 0; y < font->height && kInGameFontY + y < kAtlasHeight; y++)
                for (int x = 0; x < font->width && kInGameFontX + x < kAtlasWidth; x++)
                    out.atlas[size_t(kInGameFontY + y) * kAtlasWidth + size_t(kInGameFontX + x)] =
                        font->rgba[size_t(y) * font->width + size_t(x)];
            out.placed.push_back({ font->name, kInGameFontX, kInGameFontY, font->usedWidth, font->usedHeight });
        }
    return true;
}

void buildWheel(TitleMenu& menu, int chosenItem)
{
    using Row = TitleMenu::WheelRow;
    switch (menu.screen) {
    case MenuScreen::Title:
        // Quit, New Game, Load, Options, Credits, Quit, New Game, Load
        // (FUN_0047ae93)
        menu.wheel = { { kTitleQuit, true },     { kTitleNewGame, false }, { kTitleLoadGame, false },
                       { kTitleOptions, false }, { kTitleCredits, false }, { kTitleQuit, false },
                       { kTitleNewGame, true },  { kTitleLoadGame, true } };
        break;
    case MenuScreen::QuitConfirm:
        menu.wheel = { { kConfirmQuit, false }, { kContinuePlaying, false } };  // FUN_0047d2c9
        break;
    case MenuScreen::Options:
        // FUN_0047cc00: the last two above, the first two below
        menu.wheel = { { kDialogueVolume, true }, { kControllerConfiguration, true }, { kEffectsVolume, false },
                       { kMusicVolume, false },   { kDialogueVolume, false },         { kStereo, false },
                       { kControllerConfiguration, false }, { kEffectsVolume, true }, { kMusicVolume, true } };
        break;
    case MenuScreen::LoadList:
        menu.wheel.clear();
        for (size_t k = 0; k < menu.savedGames.size() && k < 16; k++)
            menu.wheel.push_back({ kSavedGame + int(k), false });
        break;
    default:
        menu.wheel.clear();
        break;
    }
    menu.wheelChosen = 0;
    for (size_t row = 0; row < menu.wheel.size(); row++)
        if (!menu.wheel[row].copy && menu.wheel[row].item == chosenItem)
            menu.wheelChosen = int(row);
    menu.wheelY.assign(menu.wheel.size(), 0.0f);
    menu.wheelShown = -1;  // placed at once
}

int wheelItem(const TitleMenu& menu)
{
    return size_t(menu.wheelChosen) < menu.wheel.size() ? menu.wheel[size_t(menu.wheelChosen)].item : -1;
}

void turnWheel(TitleMenu& menu, int step)
{
    const int n = int(menu.wheel.size());
    for (int k = 1; k <= n; k++) {
        const int row = ((menu.wheelChosen + step * k) % n + n) % n;
        if (!menu.wheel[size_t(row)].copy) {
            menu.wheelChosen = row;
            return;
        }
    }
}

bool chooseWheelItem(TitleMenu& menu, int item)
{
    for (size_t row = 0; row < menu.wheel.size(); row++)
        if (!menu.wheel[row].copy && menu.wheel[row].item == item) {
            menu.wheelChosen = int(row);
            return true;
        }
    return false;
}

int titleMenuItemAt(const TitleMenu& menu, float x, float y)
{
    if (menu.screen == MenuScreen::ChooseHero)
        return x < 320 ? 1 : 0;  // Aline on the left (FUN_0047f8b9)
    const MenuFont* big = fontNamed(menu.title, "BMP_OLDBOOK");
    const MenuFont* small = fontNamed(menu.title, "BMP_COURIER7");
    if (!big || !small)
        return -1;
    if (menu.screen == MenuScreen::Controls) {
        const float line = float(small->height);
        for (int row = 0; row < kControlRows - 1; row++) {
            const float top = kControlsTop + float(row) * line;
            if (y >= top && y < top + line && x >= kControlNameX && x < 600)
                return row;
        }
        const float top = kControlsTop + float(kControlRows) * line;
        if (y >= top && y < top + float(big->height) && x >= kRestoreX && x < 600)
            return kControlRows - 1;
        return -1;
    }
    // A row of the wheel that can be chosen, near the middle
    const WheelLayout layout = wheelLayout(menu, float(big->height));
    for (size_t row = 0; row < menu.wheel.size() && row < menu.wheelY.size(); row++) {
        if (menu.wheel[row].copy)
            continue;
        const float top = menu.wheelY[row];
        if (std::fabs(top - layout.top) > layout.step * 1.5f)
            continue;
        const float width = textWidth(*big, itemName(menu, menu.wheel[row].item));
        const float left = layout.left >= 0 ? layout.left : 320 - width / 2;
        if (x >= left - 10 && x <= left + width + 10 && y >= top && y < top + layout.step)
            return menu.wheel[row].item;
    }
    return -1;
}

namespace {

// A text cut into lines no wider than "width" in that font (at its spaces)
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
        if (c == ' ')
            flush();
        else
            word += c;
    }
    flush();
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

} // namespace

std::vector<OverlayRect> textBoxRects(const TitleMenu& menu, const std::string& text,
                                      const std::vector<std::string>& answers, int chosen)
{
    std::vector<OverlayRect> rects;
    const MenuFont* font = fontNamed(menu.inGame, "BMP_C7_ING");
    if (!font)
        font = fontNamed(menu.title, "BMP_COURIER7");
    if (!font)
        return rects;
    constexpr float kLeft = 40, kWidth = 560, kMargin = 14;
    const float line = float(font->height) + 4;
    const std::vector<std::string> lines = wrapLines(*font, text, kWidth - 2 * kMargin);
    const float height = line * float(lines.size() + (answers.empty() ? 0 : 1)) + 2 * kMargin;
    const float top = 466 - height;
    rects.push_back({ kLeft, top, kWidth, height, 0, 0, 0, 0, 0xB0000000u, false });
    // A thin frame
    for (const OverlayRect& edge : { OverlayRect{ kLeft, top, kWidth, 1, 0, 0, 0, 0, 0x80B4B4B4u, false },
                                     OverlayRect{ kLeft, top + height - 1, kWidth, 1, 0, 0, 0, 0, 0x80B4B4B4u, false },
                                     OverlayRect{ kLeft, top, 1, height, 0, 0, 0, 0, 0x80B4B4B4u, false },
                                     OverlayRect{ kLeft + kWidth - 1, top, 1, height, 0, 0, 0, 0, 0x80B4B4B4u, false } })
        rects.push_back(edge);
    float y = top + kMargin;
    for (const std::string& l : lines) {
        addText(rects, menu, *font, l, kLeft + kMargin, y, kChosen);
        y += line;
    }
    // The answers side by side, centred
    float total = 0;
    for (const std::string& a : answers)
        total += textWidth(*font, a) + 40;
    float x = 320 - (total - 40) / 2;
    for (size_t k = 0; k < answers.size(); k++) {
        if (int(k) == chosen)
            addPicture(rects, menu, "SPRITE_GLOW", x - 16, y - 4, textWidth(*font, answers[k]) + 32,
                       float(font->height) + 8, 0x90FFFFFFu);
        addText(rects, menu, *font, answers[k], x, y, int(k) == chosen ? kChosen : kNotWorking);
        x += textWidth(*font, answers[k]) + 40;
    }
    return rects;
}

void stepMenuWheel(TitleMenu& menu, float milliseconds)
{
    const MenuFont* big = fontNamed(menu.title, "BMP_OLDBOOK");
    const float fontHeight = float(big ? big->height : 30);
    const int height = int(wheelLayout(menu, fontHeight).step);  // a row's step
    const int rows = int(menu.wheel.size());
    menu.wheelY.resize(menu.wheel.size());
    auto place = [&](int row) { return int(wheelPlace(menu, row, fontHeight)); };
    if (menu.wheelShown < 0) {
        for (int row = 0; row < rows; row++)
            menu.wheelY[size_t(row)] = float(place(row));
        menu.wheelClock = 0;
    } else if (menu.wheelShown != menu.wheelChosen) {
        menu.wheelGlow = 0;
    }
    menu.wheelShown = menu.wheelChosen;
    menu.wheelClock += milliseconds;
    for (; menu.wheelClock >= 1000.0f / 30.0f; menu.wheelClock -= 1000.0f / 30.0f) {
        for (int row = 0; row < rows; row++) {
            const int target = place(row);
            int y = int(menu.wheelY[size_t(row)]);
            y = std::clamp(y, target - height, target + height);
            if (std::abs(y - target) < 2)
                y = target;
            menu.wheelY[size_t(row)] = float((target + y) >> 1);
        }
        menu.wheelGlow = std::min(menu.wheelGlow + 8, 64);
    }
    // The chosen label's light (FUN_004a6d39): 8 a frame, between 0x40 and 0xFF
    menu.labelClock += milliseconds;
    for (; menu.labelClock >= 1000.0f / 30.0f; menu.labelClock -= 1000.0f / 30.0f) {
        menu.labelLight += menu.labelStep;
        if (menu.labelLight > 0xFF) {
            menu.labelStep = -menu.labelStep;
            menu.labelLight = 0xFF;
        }
        if (menu.labelLight < 0x40) {
            menu.labelStep = -menu.labelStep;
            menu.labelLight = 0x40;
        }
    }
}

bool stepCredits(TitleMenu& menu, float milliseconds)
{
    menu.creditsY -= milliseconds / 21.0f;  // FUN_0047fe80: (frame time << 8) / 21 in 1/256 pixels
    const MenuFont* small = fontNamed(menu.title, "BMP_COURIER7");
    const size_t lines = menu.title.texts.size() > 32 ? creditLines(menu.title.texts[32]).size() : 0;
    const float last = menu.creditsY + float(lines > 0 ? lines - 1 : 0) * float(small ? small->height : 16);
    return last > 0;  // over once no line starts below the top
}

int stepHeroCard(TitleMenu& menu, float milliseconds)
{
    const float target = menu.hero == 0 ? 0.0f : 320.0f;
    if (menu.cardLetters < 0) {
        // It comes from off the screen on its side (FUN_004803e0)
        menu.cardX = menu.hero == 0 ? -320.0f : 960.0f;  // half a screen off it (FUN_0047f633)
        menu.cardLetters = 0;
    }
    menu.cardX = target + (menu.cardX - target) * std::pow(0.5f, milliseconds * 0.03f);
    std::string all;
    for (const std::string& line : heroCard(menu.heroes, menu.hero))
        all += line + "\n";
    const int before = int(menu.cardLetters);
    menu.cardLetters = std::min(menu.cardLetters + milliseconds * 0.04f, float(all.size()));
    int typed = 0;
    for (int k = before; k < int(menu.cardLetters); k++)
        if (all[size_t(k)] != ' ' && all[size_t(k)] != '\n')
            typed++;
    return typed;
}

std::vector<OverlayRect> titleMenuRects(const TitleMenu& menu, float seconds)
{
    std::vector<OverlayRect> rects;
    // It appears in 0.8 s; the title and what it opens at once, as the game's
    const bool atOnce = menu.screen != MenuScreen::ChooseHero && menu.screen != MenuScreen::Loading;
    const float fade = atOnce ? 1.0f : std::clamp(seconds / 0.8f, 0.0f, 1.0f);
    rects.push_back({ 0, 0, 640, 480, 0, 0, 0, 0, 0xFF000000u, false });  // black under everything
    const MenuFont* big = fontNamed(menu.title, "BMP_OLDBOOK");
    const MenuFont* small = fontNamed(menu.title, "BMP_COURIER7");
    if (menu.screen == MenuScreen::Credits) {
        // FUN_0047fe80: menu2's text 32 a line under the other, in the middle,
        // brightest in the middle of the screen and dark at its top and bottom
        if (!small || menu.title.texts.size() <= 32)
            return rects;
        float y = menu.creditsY;
        for (const std::string& line : creditLines(menu.title.texts[32])) {
            if (y > 480)
                break;
            const float light = 1.0f - std::fabs(y - 240.0f) / 240.0f;
            if (light > 0 && !line.empty())
                addText(rects, menu, *small, line, 320 - textWidth(*small, line) / 2, std::floor(y),
                        faded(0xFFFFFFFFu, light));
            y += float(small->height);
        }
        return rects;
    }
    if (menu.screen == MenuScreen::LoadList && big) {
        // FUN_0047c875: its line at the top (y 20, white, in the middle) and
        // the saved games as a wheel
        addText(rects, menu, *big, menu.loadHeader, 320 - textWidth(*big, menu.loadHeader) / 2, 20,
                faded(0xFFFFFFFFu, fade));
    }
    const bool wheelScreen = menu.screen == MenuScreen::Title || menu.screen == MenuScreen::QuitConfirm
                             || menu.screen == MenuScreen::Options || menu.screen == MenuScreen::Volume
                             || menu.screen == MenuScreen::Controls || menu.screen == MenuScreen::LoadList;
    if (wheelScreen) {
        // A glow behind the logo, beating (the shafts of light of its 3D
        // model are drawn as glows, by the viewer). Not under Configure
        // Controls, whose texts fill the screen (ours: not seen in the game)
        const bool logo = menu.screen != MenuScreen::Controls && menu.screen != MenuScreen::LoadList;
        const float beat = 0.30f + 0.12f * std::sin(seconds * 2.0f);
        if (logo)
            addPicture(rects, menu, "SPRITE_GLOW", 130, 10, 380, 250, faded(0xFFFFFFFFu, beat * fade));
        for (OverlayRect& r : rects)
            r.underGlows = true;  // the black and that glow, under the shafts of light
        if (logo)
            addPicture(rects, menu, "LOGO_FRONT", 141, 30, 358, 226, faded(0xFFFFFFFFu, fade));
        if (!big)
            return rects;
        if (menu.screen == MenuScreen::Volume) {
            // FUN_0047a909: its name in the middle (a label, beating), and 16
            // bars side by side from x 240, 8 wide and 10 apart, the k-th k
            // high on a line 48 under the name's top; lit (the game's grey)
            // up to volume x 16 / 128, the others nearly black
            const std::string name = itemName(menu, menu.volumeItem);
            addText(rects, menu, *big, name, 320 - textWidth(*big, name) / 2, kChosenTop,
                    labelColour(menu, true, 0xB4B4B4, fade));
            const int lit = menu.volume * 16 / 128;
            for (int k = 0; k < 16; k++)
                addPicture(rects, menu, kWhite, float(240 + 10 * k), kChosenTop + 48 - float(k), 8, float(k),
                           faded(k > lit ? 0xFF080808u : 0xFFB4B4B4u, fade));
            return rects;
        }
        if (menu.screen == MenuScreen::Controls) {
            // FUN_0047d64b: labels (FUN_004a6888), the chosen one beating
            const std::string title = "Configure Controls";
            addText(rects, menu, *big, title, kControlsTitleX, kControlsTitleY, labelColour(menu, false, 0xFFFFFF, fade));
            const float line = float(small->height);
            for (int k = 0; k < kControlRows - 1; k++) {
                const float y = kControlsTop + float(k) * line;
                addText(rects, menu, *small, kActionNames[k], kControlNameX, y, labelColour(menu, false, 0xB4B4B4, fade));
                const bool chosen = menu.controlRow == k;
                const std::string keys = chosen && menu.waitingKey ? "???"
                                         : size_t(k) < menu.controlKeys.size() ? menu.controlKeys[size_t(k)]
                                                                                : "";
                addText(rects, menu, *small, keys, kControlKeysX, y, labelColour(menu, chosen, 0xB4B4B4, fade));
            }
            const std::string restore = "Restore Defaults";
            addText(rects, menu, *big, restore, kRestoreX, kControlsTop + float(kControlRows) * line,
                    labelColour(menu, menu.controlRow == kControlRows - 1, 0xB4B4B4, fade));
            return rects;
        }
        // The wheel (FUN_0047a48d): each row in the game's grey, fainter the
        // farther from the middle ((1 - distance / 2 rows) squared), the copies
        // in half of it; behind each letter of the chosen one, the glow
        const float height = float(big->height);
        const WheelLayout layout = wheelLayout(menu, height);
        const TitleMenu::Placed* glowPicture = placedPicture(menu, "SPRITE_GLOW");
        for (size_t row = 0; row < menu.wheel.size() && row < menu.wheelY.size(); row++) {
            const float y = menu.wheelY[row], away = std::fabs(y - layout.top);
            const float reach = layout.fadeRows * layout.step;
            if (away > reach)
                continue;
            float strength = std::max(1.0f - away / reach, 0.0f);
            strength *= strength;
            const std::string name = itemName(menu, menu.wheel[row].item);
            const float width = textWidth(*big, name), left = layout.left >= 0 ? layout.left : 320 - width / 2;
            const float grey = (menu.wheel[row].copy ? 0x5A : 0xB4) / 255.0f;
            if (int(row) == menu.wheelChosen && glowPicture && menu.wheelGlow > 0) {
                const float glow = grey * float(menu.wheelGlow) / 256.0f;
                float x = left;
                for (char letter : name) {
                    const float w = textWidth(*big, std::string(1, letter));
                    if (letter != ' ')
                        addPicture(rects, menu, "SPRITE_GLOW", x + w / 2 - float(glowPicture->width) / 2,
                                   y + 2 + height / 2 - float(glowPicture->height) / 2, float(glowPicture->width),
                                   float(glowPicture->height), faded(0xFFFFFFFFu, glow * fade));
                    x += w;
                }
            }
            addText(rects, menu, *big, name, left, y, faded(0xFFFFFFFFu, grey * strength * fade));
        }
    } else if (menu.screen == MenuScreen::ChooseHero) {
        // Aline on the left, Carnby on the right (the pictures of select2's
        // page). The chosen one's card (FUN_0047f633: Carnby's on the left,
        // Aline's on the right, from y 100) slides over the other's half from
        // off the screen, a panel that darkens what is under it by 200 - 32 x
        // its distance (FUN_004802c0, blended as GL_ZERO, GL_ONE_MINUS_SRC_COLOR:
        // what is under it keeps 255 - that of 255); its text is typed from 10 pixels in, in the game's grey
        addPicture(rects, menu, "BMP_ALINE", 0, 0, 320, 480, faded(0xFFFFFFFFu, fade));
        addPicture(rects, menu, "BMP_CARNBY", 320, 0, 320, 480, faded(0xFFFFFFFFu, fade));
        if (small) {
            const float target = menu.hero == 0 ? 0.0f : 320.0f;
            const float grey = std::clamp(200.0f - 32.0f * std::fabs(menu.cardX - target), 0.0f, 200.0f) / 255.0f;
            addPicture(rects, menu, kWhite, menu.cardX, 0, 321, 480, faded(0xFF000000u, grey * fade));
            int left = int(std::max(menu.cardLetters, 0.0f));
            float y = 100;
            for (const std::string& line : heroCard(menu.heroes, menu.hero)) {
                const std::string shown = line.substr(0, size_t(std::clamp(left, 0, int(line.size()))));
                left -= int(line.size()) + 1;
                addText(rects, menu, *small, shown, menu.cardX + 10, y, faded(kNotChosen, fade));
                y += float(small->height);
                if (left <= 0)
                    break;
            }
            // Under the pictures, in the middle (select2's page: y 400)
            const std::string choose = menuText(menu.heroes, "Choose a character");
            addText(rects, menu, *small, choose, 320 - textWidth(*small, choose) / 2, 400, faded(kNotChosen, fade));
        }
    } else if (menu.screen == MenuScreen::Loading && small) {
        const std::string loading = menuText(menu.heroes, "LOADING...");
        addText(rects, menu, *small, loading, 320 - textWidth(*small, loading) / 2, 230, faded(kChosen, fade));
    }
    return rects;
}
