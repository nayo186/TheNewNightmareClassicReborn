#include "titleMenu.h"

#include "gameControls.h"
#include "ownTexts.h"
#include "pictureFile.h"
#include "texturePack.h"
#include "toolsAssets.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace {

// The pictures used and where they go in the image (its left 2048 x 1024;
// the right half is for the player's own, ours)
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
constexpr int kAtlasWidth = 4096, kAtlasHeight = 2048;
// Ours: the pad's picture of Controller Setup (assets/controller.png, in
// the program) under the game's pictures
constexpr int kControllerX = 0, kControllerY = 1024;
constexpr const char* kController = "CONTROLLER";
constexpr int kOwnLeft = 2048;  // where the player's own pictures start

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
// Where its texts go: the title at 160, 30 (the big font), each action's name
// at x 100 and its keys at x 360 from y 100 (a line of the small font each),
// Restore Defaults two lines under the last at x 160 (the big font)
constexpr float kControlsTitleX = 160, kControlsTitleY = 30, kControlsTop = 100;
constexpr float kControlNameX = 100, kControlKeysX = 360, kRestoreX = 160;

// Where Restore Defaults goes: as the game, unless its text does not fit on
// the screen (Spanish: "Restaurar configuración predeterminada"); then
// smaller, in the middle, above the screen's bottom (ours)
float textWidth(const MenuFont& font, const std::string& text);
struct RestoreArea {
    float x, y, width, height, scale;
};
RestoreArea restoreArea(const MenuFont& big, const std::string& text, float smallLine)
{
    const float width = textWidth(big, text), height = float(big.height);
    RestoreArea a = { kRestoreX, kControlsTop + float(kControlRows) * smallLine, width, height, 1.0f };
    if (a.x + width <= 620 && a.y + height <= 476)
        return a;
    a.scale = std::min(1.0f, 560 / width);
    a.width = width * a.scale;
    a.height = height * a.scale;
    a.x = std::round((640 - a.width) / 2);
    a.y = std::min(a.y, 476 - a.height);
    return a;
}
// Ours: the two pages' tabs, under the title (the small font, smaller)
constexpr float kControlTabsY = 74, kControlTabsScale = 0.8f;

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

// A text of the menu file by its number (the edition's language), or the
// English one if the file has no such text
std::string menuText(const MenuFile& file, size_t number, const std::string& english)
{
    return number < file.texts.size() && !file.texts[number].empty() ? file.texts[number] : english;
}

// One of our own texts in the edition's language
std::string own(const TitleMenu& menu, OwnText text)
{
    return ownText(menu.language, text);
}

// The card of a hero (0 Carnby, 1 Aline) in the texts of select2: by its
// place, as "Choose a character" (text 2): 0 Aline's, 1 Carnby's, each
// starting with the name in capitals (in the edition's language), its lines
// split by line breaks
std::vector<std::string> heroCard(const MenuFile& file, int hero)
{
    std::vector<std::string> card;
    const size_t place = hero == 0 ? 1 : 0;
    if (file.texts.size() > 2 && !file.texts[place].empty()) {
        std::string line;
        for (char c : file.texts[place] + "\n") {
            if (c == '\n') {
                card.push_back(line);
                line.clear();
            } else if (c != '\r')
                line += c;
        }
    }
    if (card.empty())
        card.push_back(hero == 0 ? "Edward Carnby" : "Aline Cedrac");
    return card;
}

// The text of a row of a wheel: menu2's texts (by number), the game's own
// (in its executable: "Quit", "Confirm Quit", "Continue Playing") or ours
std::string itemName(const TitleMenu& menu, int item)
{
    const std::string colon = ": ";
    switch (item) {
    case kTitleNewGame: return menu.playing ? own(menu, OwnText::ResumeGame) : menuText(menu.title, 1, "New Game");
    case kTitleLoadGame: return menuText(menu.title, 2, "Load Saved Game");
    case kTitleOptions: return menuText(menu.title, 3, "Options");
    case kTitleCredits: return menuText(menu.title, 4, "Credits");
    case kConfirmQuit: return exeText(menu.dataFolder, ExeText::ConfirmQuit);
    case kContinuePlaying: return exeText(menu.dataFolder, ExeText::ContinuePlaying);
    case kEffectsVolume: return menuText(menu.title, 6, "Effects Volume");
    case kMusicVolume: return menuText(menu.title, 7, "Music Volume");
    case kDialogueVolume: return menuText(menu.title, 8, "Dialogue Volume");
    case kStereo:
        return menu.stereo == 0 ? menuText(menu.title, 29, "Mono")
               : menu.stereo == 1 ? menuText(menu.title, 30, "Stereo L/R")
                                  : menuText(menu.title, 31, "Stereo R/L");
    case kControllerConfiguration: return menuText(menu.title, 10, "Controller Configuration");
    case kVideo: return own(menu, OwnText::Video);
    case kFrameRate:
        return own(menu, OwnText::FrameRate) + colon
               + (menu.frameRate > 0 ? std::to_string(menu.frameRate) + " FPS" : own(menu, OwnText::Unlimited));
    case kVerticalSync:
        return own(menu, OwnText::VerticalSync) + colon + own(menu, menu.verticalSync ? OwnText::On : OwnText::Off);
    case kDisplayMode:
        return own(menu, OwnText::Display) + colon + own(menu, menu.fullscreen ? OwnText::Fullscreen : OwnText::Window);
    case kResolution: return own(menu, OwnText::Resolution) + colon + menu.resolution;
    case kAntialiasing:
        return own(menu, OwnText::Antialiasing) + colon
               + (menu.antialiasing > 0 ? std::to_string(menu.antialiasing) + "x" : own(menu, OwnText::Off));
    case kSoftShadows:
        return own(menu, OwnText::Shadows) + colon + own(menu, menu.softShadows ? OwnText::Soft : OwnText::Original);
    case kRenderer: return own(menu, OwnText::GraphicsApi) + colon + menu.renderer;
    case kAspect: return own(menu, OwnText::Aspect) + colon + (menu.widescreen ? "16:9" : "4:3");
    case kTitleQuit: return exeText(menu.dataFolder, ExeText::Quit);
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

namespace {

// The logo and the glow are light on black: their black becomes see through
// (alpha = the brightest of the colour), so that what is behind (the rays)
// shows
bool isLightPicture(const std::string& name)
{
    return name == "LOGO_FRONT" || name == "SPRITE_GLOW";
}

uint32_t seeThroughBlack(uint32_t c)
{
    if ((c >> 24) == 0)
        return c;
    const uint32_t r = c & 0xFF, g = c >> 8 & 0xFF, b = c >> 16 & 0xFF;
    const uint32_t a = std::max({ r, g, b });
    return a == 0 ? 0 : a << 24 | (b * 255 / a) << 16 | (g * 255 / a) << 8 | (r * 255 / a);
}

} // namespace

bool loadTitleMenu(const std::string& dataFolder, TitleMenu& out)
{
    out = TitleMenu();
    out.dataFolder = dataFolder;
    out.language = gameLanguage(dataFolder);
    if (!loadMenuFile(dataFolder, "menu/menu2", out.title) || !loadMenuFile(dataFolder, "menu/select2", out.heroes))
        return false;
    out.atlasWidth = kAtlasWidth;
    out.atlasHeight = kAtlasHeight;
    out.atlas.assign(size_t(kAtlasWidth) * kAtlasHeight, 0);
    for (const Wanted& wanted : kWanted) {
        const MenuPicture* picture = menuPicture(wanted.heroes ? out.heroes : out.title, wanted.name);
        if (!picture)
            continue;
        const bool light = isLightPicture(picture->name);
        for (int y = 0; y < picture->height && wanted.y + y < kAtlasHeight; y++)
            for (int x = 0; x < picture->width && wanted.x + x < kAtlasWidth; x++) {
                const uint32_t c = picture->rgba[size_t(y) * picture->width + size_t(x)];
                out.atlas[size_t(wanted.y + y) * kAtlasWidth + size_t(wanted.x + x)] = light ? seeThroughBlack(c) : c;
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
    // Ours: the pad's picture
    const ToolsAsset controller = toolsAsset("controller.png");
    std::vector<uint32_t> rgba;
    int width = 0, height = 0;
    if (controller.data
        && decodePicture(std::vector<uint8_t>(controller.data, controller.data + controller.size), width, height, rgba, true))
        for (int y = 0; y < height && kControllerY + y < kAtlasHeight; y++)
            for (int x = 0; x < width && kControllerX + x < kOwnLeft; x++)
                out.atlas[size_t(kControllerY + y) * kAtlasWidth + size_t(kControllerX + x)] =
                    rgba[size_t(y) * width + size_t(x)];
    if (width > 0)
        out.placed.push_back({ kController, kControllerX, kControllerY, width, height });
    out.gamePlaced = out.ownPlaced = out.placed;
    return true;
}

namespace {

// The menu files' picture of that name, if it is one the menus use (not a font)
const MenuPicture* exportedPicture(const TitleMenu& menu, const Wanted& wanted)
{
    if (std::string(wanted.name).rfind("BMP_COURIER", 0) == 0)
        return nullptr;
    return menuPicture(wanted.heroes ? menu.heroes : menu.title, wanted.name);
}

} // namespace

int exportMenuPictures(const TitleMenu& menu, const std::string& folder)
{
    int written = 0;
    for (const Wanted& wanted : kWanted) {
        const MenuPicture* picture = exportedPicture(menu, wanted);
        if (!picture || picture->usedWidth <= 0 || picture->usedHeight <= 0)
            continue;
        std::vector<uint32_t> used(size_t(picture->usedWidth) * picture->usedHeight);
        for (int y = 0; y < picture->usedHeight; y++)
            for (int x = 0; x < picture->usedWidth; x++)
                used[size_t(y) * picture->usedWidth + size_t(x)] = picture->rgba[size_t(y) * picture->width + size_t(x)];
        if (writePicturePng(folder + "\\" + picture->name + ".png", picture->usedWidth, picture->usedHeight, used.data()))
            written++;
    }
    return written;
}

int loadOwnMenuPictures(TitleMenu& menu)
{
    if (menu.atlas.empty())
        return 0;
    menu.ownPlaced = menu.gamePlaced;
    // Side by side in rows in the right half; one larger than it is made
    // smaller to fit
    int x = kOwnLeft, y = 0, rowHeight = 0, found = 0;
    for (const Wanted& wanted : kWanted) {
        const MenuPicture* picture = exportedPicture(menu, wanted);
        if (!picture)
            continue;
        int width = 0, height = 0;
        std::vector<uint32_t> rgba;
        if (!readUserPicture("Menus", picture->name, width, height, rgba) || width <= 0 || height <= 0)
            continue;
        const int room = kAtlasWidth - kOwnLeft;
        if (width > room || height > kAtlasHeight) {
            const float scale = std::min(float(room) / float(width), float(kAtlasHeight) / float(height));
            const int w = std::max(1, int(float(width) * scale)), h = std::max(1, int(float(height) * scale));
            rgba = resizePicture(rgba, width, height, w, h);
            width = w;
            height = h;
        }
        if (x + width > kAtlasWidth) {
            x = kOwnLeft;
            y += rowHeight;
            rowHeight = 0;
        }
        if (y + height > kAtlasHeight)
            continue;  // no room left
        const bool light = isLightPicture(picture->name);
        for (int py = 0; py < height; py++)
            for (int px = 0; px < width; px++) {
                const uint32_t c = rgba[size_t(py) * width + size_t(px)];
                menu.atlas[size_t(y + py) * kAtlasWidth + size_t(x + px)] = light ? seeThroughBlack(c) : c;
            }
        for (TitleMenu::Placed& p : menu.ownPlaced)
            if (p.name == picture->name) {
                p.x = x;
                p.y = y;
                p.width = width;
                p.height = height;
            }
        x += width + 2;
        rowHeight = std::max(rowHeight, height + 2);
        found++;
    }
    return found;
}

void showOwnMenuPictures(TitleMenu& menu, bool on)
{
    menu.placed = on ? menu.ownPlaced : menu.gamePlaced;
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
        // (ours: Video after Controller Configuration)
        menu.wheel = { { kControllerConfiguration, true }, { kVideo, true },   { kEffectsVolume, false },
                       { kMusicVolume, false },            { kDialogueVolume, false }, { kStereo, false },
                       { kControllerConfiguration, false }, { kVideo, false },  { kEffectsVolume, true },
                       { kMusicVolume, true } };
        break;
    case MenuScreen::Video:
        // Ours: fullscreen or a window, its resolution, the aspect, the edges
        // smoothed, the shadows, the frame rate, the vertical sync and the
        // graphics API
        menu.wheel = { { kDisplayMode, false }, { kResolution, false }, { kAspect, false }, { kAntialiasing, false },
                       { kSoftShadows, false }, { kFrameRate, false },   { kVerticalSync, false },
                       { kRenderer, false } };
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

namespace {

// Ours, Controller Setup: its two pages' tabs ("KEYBOARD   CONTROLLER" in the
// middle, under the title), the one shown lit
struct ControlTab {
    std::string text;
    float x, width;
    bool shown;
};
std::vector<ControlTab> controlTabs(const TitleMenu& menu, const MenuFont& font)
{
    const std::string keyboard = latin1Upper(own(menu, OwnText::Keyboard));
    const std::string controller = latin1Upper(own(menu, OwnText::Controller));
    const float gap = 40;
    const float w1 = textWidth(font, keyboard) * kControlTabsScale, w2 = textWidth(font, controller) * kControlTabsScale;
    const float left = std::round(320 - (w1 + gap + w2) / 2);
    return { { keyboard, left, w1, !menu.padPage }, { controller, left + w1 + gap, w2, menu.padPage } };
}

// The page of the pad: its picture in the middle, a label at each side for
// each of its parts (the button and what it does), a line from the label to
// the part; the player's buttons can be chosen
struct PadSpot {
    int part;    // 0..7 a button of PadActions' order, or a fixed part
    float x, y;  // in the picture (1024 x 720)
    bool left;   // its label at the left
};
enum { kLeftStick = 8, kDirectionalPad, kBackButton, kStartButton, kRightStick };
constexpr PadSpot kPadSpots[] = {
    // At the left, from the top
    { 6, 228, 24, true }, { 4, 318, 58, true }, { kLeftStick, 240, 232, true }, { kBackButton, 438, 233, true },
    { kDirectionalPad, 378, 408, true },
    // At the right, from the top
    { 7, 796, 24, false }, { 5, 706, 58, false }, { 3, 778, 165, false }, { kStartButton, 586, 233, false },
    { 2, 707, 235, false }, { 1, 850, 235, false }, { 0, 778, 305, false }, { kRightStick, 645, 385, false },
};
constexpr float kPadPictureWidth = 1024, kPadPictureHeight = 720;
// The rows: LT, LB, RT, RB, Y, X, B, A, the left stick
constexpr int kPadRowButtons[kPadPageRows] = { 6, 4, 7, 5, 3, 2, 1, 0, kLeftStick };

// A part's label: its name on the pad and what it does
std::string padPartText(const TitleMenu& menu, int part)
{
    static const char* const names[] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "D-PAD", "BACK", "START", "RS" };
    auto action = [&](int a) { return exeText(menu.dataFolder, ExeText(int(ExeText::FirstAction) + 2 * a)); };
    std::string what;
    switch (part) {
    case kLeftStick: what = latin1Upper(own(menu, menu.classicStick ? OwnText::PadWalkTurn : OwnText::PadMove)); break;
    case kDirectionalPad: what = latin1Upper(own(menu, OwnText::PadWalkTurn)); break;
    case kBackButton: what = latin1Upper(own(menu, OwnText::PadTools)); break;
    case kStartButton: what = latin1Upper(own(menu, OwnText::TouchPause)); break;
    case kRightStick: what = action(kActionFreeLook); break;
    default: {
        const int a = menu.padActions[size_t(part)];
        if (menu.padCapture >= 0 && menu.padCapture < kPadPageRows && kPadRowButtons[menu.padCapture] == part)
            what = "???  " + std::to_string(menu.padCaptureSeconds);  // waiting for the button
        else
            what = a >= 0 && a < kGameActions ? action(a) : "-";
    }
    }
    return std::string(names[part]) + "  " + what;
}

// Where a page of the pad goes: the picture's left, top and width, the
// labels from "top" to "bottom", their letters that much of the font's
struct PadPageArea {
    float pictureX, pictureY, pictureWidth, top, bottom, scale;
};
struct PadPageOut {
    std::vector<OverlayRect> rects;
    std::vector<OverlayShape> lines;
    struct Hit {
        int row;
        float left, top, right, bottom;
    };
    std::vector<Hit> hits;  // the labels of the rows
};

// The colours of the labels: of a row not chosen, of the chosen one, of a
// fixed part; and of the lines (not chosen, chosen)
struct PadPageColours {
    uint32_t row, chosen, fixed, line, chosenLine;
};

OverlayShape padLine(float x0, float y0, float x1, float y1, uint32_t colour)
{
    OverlayShape s;
    s.corners[0] = { x0, y0, colour };
    s.corners[1] = { x1, y1, colour };
    s.corners[2] = { x1, y1, colour };
    s.line = true;
    s.overRects = true;
    return s;
}

void padPage(const TitleMenu& menu, const MenuFont& font, const PadPageArea& a, int chosenRow, const PadPageColours& c,
             float fade, PadPageOut& out)
{
    const float pictureHeight = a.pictureWidth * kPadPictureHeight / kPadPictureWidth;
    addPicture(out.rects, menu, kController, a.pictureX, a.pictureY, a.pictureWidth, pictureHeight,
               faded(0xFFFFFFFFu, fade));
    const int chosenButton = chosenRow >= 0 && chosenRow < kPadPageRows ? kPadRowButtons[chosenRow] : -1;
    const float lineHeight = float(font.height) * a.scale;
    // The labels stay inside the menu's box (8 from its edges, 32 and 608)
    constexpr float kLabelsLeft = 40, kLabelsRight = 600;
    for (int side = 0; side < 2; side++) {
        // Each label at the height of its part, from the top (of two at the
        // same height, the farther one first: their lines do not cross),
        // then pushed apart to a line and a bit between them
        std::vector<const PadSpot*> spots;
        for (const PadSpot& spot : kPadSpots)
            if (spot.left == (side == 0))
                spots.push_back(&spot);
        std::sort(spots.begin(), spots.end(), [&](const PadSpot* p, const PadSpot* q) {
            if (std::fabs(p->y - q->y) > 8)
                return p->y < q->y;
            return side == 0 ? p->x > q->x : p->x < q->x;
        });
        const float gap = lineHeight * 1.35f;
        std::vector<float> tops(spots.size());
        for (size_t k = 0; k < spots.size(); k++) {
            const float wanted = a.pictureY + spots[k]->y / kPadPictureHeight * pictureHeight - lineHeight / 2;
            tops[k] = std::max(k == 0 ? a.top : tops[k - 1] + gap, wanted);
        }
        for (size_t k = spots.size(); k-- > 0;)
            tops[k] = std::max(std::min(tops[k], k + 1 == spots.size() ? a.bottom - lineHeight : tops[k + 1] - gap), a.top);
        // A side whose longest label does not fit (long words, as in Russian)
        // is drawn that much smaller, in the middle of its line
        const float room = side == 0 ? a.pictureX - 14 - kLabelsLeft : kLabelsRight - (a.pictureX + a.pictureWidth + 14);
        float widest = 0;
        for (const PadSpot* spot : spots)
            widest = std::max(widest, textWidth(font, padPartText(menu, spot->part)) * a.scale);
        const float scale = widest > room ? a.scale * room / widest : a.scale;
        const float raise = (lineHeight - float(font.height) * scale) / 2;
        for (size_t k = 0; k < spots.size(); k++) {
            const PadSpot& spot = *spots[k];
            const std::string text = padPartText(menu, spot.part);
            const float width = textWidth(font, text) * scale;
            const float y = std::round(tops[k]);
            const float x = side == 0 ? a.pictureX - 14 - width : a.pictureX + a.pictureWidth + 14;
            const bool chosen = spot.part == chosenButton, fixed = spot.part >= kPadPageRows;
            addText(out.rects, menu, font, text, x, y + raise, chosen ? c.chosen : fixed ? c.fixed : c.row, scale);
            // The line from the label to its part
            const float partX = a.pictureX + spot.x / kPadPictureWidth * a.pictureWidth;
            const float partY = a.pictureY + spot.y / kPadPictureHeight * pictureHeight;
            const float lineX = side == 0 ? a.pictureX - 8 : a.pictureX + a.pictureWidth + 8;
            const uint32_t lineColour = faded(chosen ? c.chosenLine : c.line, fade);
            out.lines.push_back(padLine(lineX, y + lineHeight / 2, partX, partY, lineColour));
            if (chosen)  // a small diamond round the part
                for (int d = 0; d < 4; d++) {
                    const float r = 4, ax = d % 2 ? r : -r, by = d < 2 ? r : -r;
                    out.lines.push_back(padLine(partX + ax, partY, partX, partY + by, lineColour));
                }
            for (int row = 0; row < kPadPageRows; row++)
                if (kPadRowButtons[row] == spot.part)
                    out.hits.push_back({ row, x, y, x + width, y + lineHeight });
        }
    }
}

// The page of the pad of Configure Controls (the title's)
void titlePadPage(const TitleMenu& menu, const MenuFont& small, float fade, PadPageOut& out)
{
    const PadPageColours colours = { labelColour(menu, false, 0xB4B4B4, fade), labelColour(menu, true, 0xFFFFFF, fade),
                                     labelColour(menu, false, 0x707070, fade), 0xFF505050u, 0xFFE0E0E0u };
    padPage(menu, small, { 200, 165, 240, 110, 420, 0.75f }, menu.padRow, colours, fade, out);
}

} // namespace

int padRowButton(int row)
{
    return row >= 0 && row < kPadPageRows ? kPadRowButtons[row] : -1;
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
        // Ours: the pages' tabs, and the pad's page
        const std::vector<ControlTab> tabs = controlTabs(menu, *small);
        for (size_t k = 0; k < tabs.size(); k++)
            if (y >= kControlTabsY && y < kControlTabsY + line * kControlTabsScale && x >= tabs[k].x
                && x < tabs[k].x + tabs[k].width)
                return k == 0 ? kKeyboardTab : kControllerTab;
        if (menu.padPage) {
            PadPageOut page;
            titlePadPage(menu, *small, 1.0f, page);
            for (const PadPageOut::Hit& hit : page.hits)
                if (x >= hit.left && x < hit.right && y >= hit.top && y < hit.bottom)
                    return hit.row;
            const RestoreArea r = restoreArea(*big, exeText(menu.dataFolder, ExeText::RestoreDefaults), line);
            if (y >= r.y && y < r.y + r.height && x >= r.x && x < r.x + r.width)
                return kPadPageRows;
            return -1;
        }
        for (int row = 0; row < kControlRows - 1; row++) {
            const float top = kControlsTop + float(row) * line;
            if (y >= top && y < top + line && x >= kControlNameX && x < 600)
                return row;
        }
        const RestoreArea r = restoreArea(*big, exeText(menu.dataFolder, ExeText::RestoreDefaults), line);
        if (y >= r.y && y < r.y + r.height && x >= r.x && x < r.x + r.width)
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

bool stepHeroLeaving(TitleMenu& menu, float milliseconds)
{
    menu.leaving = std::max(menu.leaving - milliseconds * 0.06f, 0.0f);
    return menu.leaving <= 0;
}

std::vector<OverlayRect> titleMenuRects(const TitleMenu& menu, float seconds)
{
    std::vector<OverlayRect> rects;
    // It appears in 0.8 s; the title and what it opens at once, as the game's
    const bool atOnce = menu.screen != MenuScreen::ChooseHero;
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
                             || menu.screen == MenuScreen::Controls || menu.screen == MenuScreen::LoadList
                             || menu.screen == MenuScreen::Video;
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
            const std::string title = exeText(menu.dataFolder, ExeText::ConfigureControls);
            addText(rects, menu, *big, title, kControlsTitleX, kControlsTitleY, labelColour(menu, false, 0xFFFFFF, fade));
            const float line = float(small->height);
            // Ours: the keyboard's and the pad's pages
            for (const ControlTab& tab : controlTabs(menu, *small))
                addText(rects, menu, *small, tab.text, tab.x, kControlTabsY,
                        labelColour(menu, false, tab.shown ? 0xFFFFFF : 0x606060, fade), kControlTabsScale);
            if (menu.padPage) {
                PadPageOut page;
                titlePadPage(menu, *small, fade, page);
                rects.insert(rects.end(), page.rects.begin(), page.rects.end());
                const std::string restore = exeText(menu.dataFolder, ExeText::RestoreDefaults);
                const RestoreArea r = restoreArea(*big, restore, line);
                addText(rects, menu, *big, restore, r.x, r.y, labelColour(menu, menu.padRow == kPadPageRows, 0xB4B4B4, fade),
                        r.scale);
                return rects;
            }
            for (int k = 0; k < kControlRows - 1; k++) {
                const float y = kControlsTop + float(k) * line;
                const std::string name = exeText(menu.dataFolder, ExeText(int(ExeText::FirstAction) + 2 * k));
                addText(rects, menu, *small, name, kControlNameX, y, labelColour(menu, false, 0xB4B4B4, fade));
                const bool chosen = menu.controlRow == k;
                const std::string keys = chosen && menu.waitingKey ? "???"
                                         : size_t(k) < menu.controlKeys.size() ? menu.controlKeys[size_t(k)]
                                                                                : "";
                addText(rects, menu, *small, keys, kControlKeysX, y, labelColour(menu, chosen, 0xB4B4B4, fade));
            }
            // Ours: the turn round, which has no key of its own
            addText(rects, menu, *small, own(menu, OwnText::TurnAround), kControlNameX,
                    kControlsTop + float(kControlRows - 1) * line + 2, labelColour(menu, false, 0x808080, fade));
            const std::string restore = exeText(menu.dataFolder, ExeText::RestoreDefaults);
            const RestoreArea r = restoreArea(*big, restore, line);
            addText(rects, menu, *big, restore, r.x, r.y, labelColour(menu, menu.controlRow == kControlRows - 1, 0xB4B4B4, fade),
                    r.scale);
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
        // Once chosen, the other's picture is the rest of the chosen one's
        // scene (select2's pictures 2 and 3: FUN_0046e0bf on its picture)
        const bool chosen = menu.leaving >= 0;
        addPicture(rects, menu, chosen && menu.hero == 0 ? "BMP_CARNBY2" : "BMP_ALINE", 0, 0, 320, 480, faded(0xFFFFFFFFu, fade));
        addPicture(rects, menu, chosen && menu.hero == 1 ? "BMP_ALINE2" : "BMP_CARNBY", 320, 0, 320, 480, faded(0xFFFFFFFFu, fade));
        if (chosen) {
            // The white flash, added over the whole screen: 16 x (frames left
            // - 112) in each colour (FUN_0047fc4b; at 16 it spills out of the
            // byte and is nearly nothing)
            const int flash = int(std::ceil(menu.leaving)) - 0x70;
            if (flash > 0 && flash < 16) {
                OverlayRect r = { 0, 0, 640, 480, 0, 0, 0, 0, 0xFF000000u | uint32_t(flash * 16) * 0x010101u, false };
                r.added = true;
                rects.push_back(r);
            }
        } else if (small) {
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
            const std::string choose = menuText(menu.heroes, 2, "Choose a character");
            addText(rects, menu, *small, choose, 320 - textWidth(*small, choose) / 2, 400, faded(kNotChosen, fade));
        }
    }
    return rects;
}

namespace {

const MenuFont* playFont(const TitleMenu& menu)
{
    const MenuFont* font = fontNamed(menu.inGame, "BMP_C7_ING");
    return font ? font : fontNamed(menu.title, "BMP_COURIER7");
}

} // namespace

std::vector<OverlayRect> loadingRects(const TitleMenu& menu)
{
    std::vector<OverlayRect> rects;
    rects.push_back({ 0, 0, 640, 480, 0, 0, 0, 0, 0xFF000000u, false });
    if (const MenuFont* font = playFont(menu))
        addText(rects, menu, *font, pauseText(menu, 0x28), 0x19, 0x1A4, 0xFF808080u);
    return rects;
}

namespace {

// The lines of a text with only its first "shown" letters (the spaces
// where the lines break count as letters)
std::vector<std::string> shownLines(const std::vector<std::string>& lines, size_t shown)
{
    std::vector<std::string> out;
    for (const std::string& l : lines) {
        if (shown == 0)
            break;
        out.push_back(l.substr(0, std::min(shown, l.size())));
        shown -= std::min(shown, l.size() + 1);
    }
    return out;
}

constexpr float kScreenWidth = 640, kScreenHeight = 480;

} // namespace

int gameTextBoxLines(const TitleMenu& menu, const std::string& text)
{
    const MenuFont* font = playFont(menu);
    return font ? int(wrapLines(*font, text, kScreenWidth * 3 / 4).size()) : 1;
}

std::vector<OverlayRect> gameTextBoxRects(const TitleMenu& menu, const GameTextBox& box)
{
    std::vector<OverlayRect> rects;
    const MenuFont* font = playFont(menu);
    if (!font)
        return rects;
    // The line's step: the font's height and its spacing of 1 (FUN_0043cc23)
    const float line = float(font->height) + 1;
    const float width = kScreenWidth * 3 / 4, left = (kScreenWidth - width) / 2;
    const float top = kScreenHeight - 45 - (2 * line + 10);
    // One line for a short text, two for a longer one: the answers go under
    const float reserved = float(std::min<size_t>(box.text.size() / 30 + 1, 2));
    const float answersY = top + line * reserved;
    if (box.band)
        rects.push_back({ 0, top - 5, kScreenWidth, kScreenHeight - top + 5, 0, 0, 0, 0, 0x40121110u, false });
    constexpr uint32_t kText = 0xFFD4D0C4u;  // 0x62686A twice
    const std::vector<std::string> lines = wrapLines(*font, box.text, width);
    const std::vector<std::string> shown = shownLines(lines, box.shown);
    for (int k = box.firstLine; k < box.firstLine + 2 && size_t(k) < shown.size(); k++)
        addText(rects, menu, *font, shown[size_t(k)], left, top + line * float(k - box.firstLine), kText);
    const bool all = box.shown >= box.text.size();
    // More lines below: a blinking arrow (letter 0xA4) in the middle
    if (all && size_t(box.firstLine + 2) < lines.size() && (box.frame & 31) < 15)
        addText(rects, menu, *font, std::string("\xA4"), kScreenWidth / 2, answersY, 0xFFB4B4B4u);
    if (all && !box.answers.empty()) {
        const float step = kScreenWidth / float(box.answers.size() + 1);
        for (size_t k = 0; k < box.answers.size(); k++) {
            const bool chosen = int(k) == box.chosen;
            const float w = textWidth(*font, box.answers[k]);
            const float x = step * float(k + 1) - w / 2;
            if (chosen)  // FUN_0043d723: a white light behind it
                addPicture(rects, menu, "SPRITE_GLOW", x - 12, answersY - 3, w + 24, float(font->height) + 6, 0x60FFFFFFu);
            addText(rects, menu, *font, box.answers[k], x, answersY, chosen ? 0xFFFFFFFFu : 0xFF808080u);
        }
    }
    return rects;
}

std::vector<OverlayRect> gameSubtitleRects(const TitleMenu& menu, const std::string& text, size_t shown)
{
    std::vector<OverlayRect> rects;
    const MenuFont* font = playFont(menu);
    if (!font || text.empty())
        return rects;
    const float left = kScreenWidth / 16, width = kScreenWidth - 2 * left;
    const float line = float(font->height) + 1;
    const float top = kScreenHeight - 15 - float(font->height) * 5;
    const std::vector<std::string> lines = shownLines(wrapLines(*font, text, width), shown);
    for (size_t k = 0; k < lines.size(); k++) {
        addText(rects, menu, *font, lines[k], left + 1, top + line * float(k) + 1, 0x80000000u);
        addText(rects, menu, *font, lines[k], left, top + line * float(k), 0xFFFFFFFFu);
    }
    return rects;
}

// ---- The pause of the game (FUN_0045bd1f)

namespace {

constexpr float kPauseTop = 64;   // the panel's top (FUN_0045baac)
constexpr float kPauseFrame = 1000.0f / 30.0f;

// A colour the game draws added twice (its way 3): the grey or blue it says,
// doubled
uint32_t doubled(uint32_t bgr)
{
    const auto twice = [](uint32_t c) { return std::min<uint32_t>(c * 2, 255); };
    const uint32_t r = twice(bgr & 0xFF), g = twice(bgr >> 8 & 0xFF), b = twice(bgr >> 16 & 0xFF);
    return 0xFF000000u | b << 16 | g << 8 | r;
}

// A grey of the game (0..255) as a colour drawn added twice
uint32_t doubledGrey(int grey)
{
    const uint32_t g = uint32_t(std::clamp(grey, 0, 255));
    return doubled(g | g << 8 | g << 16);
}

// A text in the middle of the screen at a height (FUN_004a9d68)
void centred(std::vector<OverlayRect>& out, const TitleMenu& menu, const MenuFont& font, const std::string& text,
             float y, uint32_t colour)
{
    addText(out, menu, font, text, std::round((kScreenWidth - textWidth(font, text)) / 2), y, colour);
}

// The rows of a screen of the pause
std::vector<std::string> pauseItems(const TitleMenu& menu)
{
    switch (menu.pause.screen) {
    case PauseScreen::Main:  // FUN_00459620 list 0
        return { pauseText(menu, 0x12), pauseText(menu, 0x13), pauseText(menu, 0x15) };
    case PauseScreen::Options:  // list 4: three volumes, Controller Setup, Back
        return { pauseText(menu, 0x17), pauseText(menu, 0x18), pauseText(menu, 0x19),
                 menu.controlNames.empty() ? std::string("CONTROLLER SETUP") : menu.controlNames[0],
                 latin1Upper(own(menu, OwnText::Video)), pauseText(menu, 0x1C) };
    case PauseScreen::Video:  // ours: display, window size, aspect, antialiasing, shadows, frame rate, vertical sync, graphics API, Back
        return { latin1Upper(own(menu, OwnText::Display)), latin1Upper(own(menu, OwnText::Resolution)),
                 latin1Upper(own(menu, OwnText::Aspect)),
                 latin1Upper(own(menu, OwnText::Antialiasing)), latin1Upper(own(menu, OwnText::Shadows)),
                 latin1Upper(own(menu, OwnText::FrameRate)), latin1Upper(own(menu, OwnText::VerticalSync)),
                 latin1Upper(own(menu, OwnText::GraphicsApi)), pauseText(menu, 0x1C) };
    case PauseScreen::Quit:  // No, Yes (FUN_0045bd1f case 8)
        return { pauseText(menu, 0x1F), pauseText(menu, 0x1E) };
    case PauseScreen::Controls: {  // list 9: the actions, Restore Defaults, Back
        std::vector<std::string> items;
        if (menu.padPage) {  // ours: the pad's buttons (drawn apart), Restore Defaults, Back
            items.assign(kPadPageRows, std::string());
            items.push_back(menu.controlNames.empty() ? std::string("RESTORE DEFAULTS") : menu.controlNames.back());
            items.push_back(pauseText(menu, 0x1C));
            return items;
        }
        for (size_t k = 1; k < menu.controlNames.size(); k++)
            items.push_back(menu.controlNames[k]);
        items.push_back(pauseText(menu, 0x1C));
        return items;
    }
    }
    return {};
}

// The chosen row's grey, beating, or a dimmer one a row lower
int pauseGrey(const TitleMenu& menu, int row)
{
    return row == menu.pause.chosen ? 0xFF - menu.pause.glow : 0x50 - 2 * row;
}

} // namespace

std::string pauseText(const TitleMenu& menu, int number)
{
    const size_t k = size_t(number - 1);
    return number >= 1 && k < menu.inGame.texts.size() ? menu.inGame.texts[k] : std::string();
}

void openPause(TitleMenu& menu)
{
    menu.pause = PauseMenu();
    menu.pause.open = true;
    menu.pause.header = pauseText(menu, 5);  // "PAUSE" (FUN_004598ad)
}

int pauseRows(const TitleMenu& menu)
{
    return int(pauseItems(menu).size());
}

void stepPause(TitleMenu& menu, float milliseconds)
{
    PauseMenu& p = menu.pause;
    p.clock += milliseconds;
    for (; p.clock >= kPauseFrame; p.clock -= kPauseFrame) {
        // The panel opens to 64 pixels less than the screen, or closes when
        // another screen is asked for, which then opens from the first row
        const float widest = kScreenWidth - 64;
        if (p.target == p.screen)
            p.panel = std::min(p.panel + 128, widest);
        else {
            p.panel = std::max(p.panel - 128, 0.0f);
            if (p.panel <= 0) {
                p.screen = p.target;
                p.chosen = 0;
            }
        }
        // The title, a letter more a frame
        const size_t title = pauseText(menu, 8).size();
        if (p.titleLetters < title)
            p.titleLetters++;
        // The chosen row's beat (FUN_0045b4ed): 8 a frame between 0x40 and 0xFF
        p.glow += p.glowStep;
        if (p.glow > 0xFF) {
            p.glow = 0xFF;
            p.glowStep = -p.glowStep;
        }
        if (p.glow < 0x40) {
            p.glow = 0x40;
            p.glowStep = -p.glowStep;
        }
    }
}

namespace {

// Where Controller Setup's rows start in the pause (FUN_0045ac32: its 14
// rows in the middle)
float pauseControlsTop(float line)
{
    return std::round((kScreenHeight - line * float(kGameActions + 2)) / 2);
}

// The page of the pad of the pause's Controller Setup
void pausePadPage(const TitleMenu& menu, const MenuFont& font, PadPageOut& out)
{
    const int chosen = menu.pause.chosen;
    const PadPageColours colours = { doubledGrey(0x60), doubledGrey(pauseGrey(menu, chosen)), doubledGrey(0x40),
                                     0xFF808080u, 0xFFFFFFFFu };
    padPage(menu, font, { 220, 150, 200, 100, 340, 0.64f }, chosen, colours, 1.0f, out);
}

} // namespace

int pausePadItemAt(const TitleMenu& menu, float x, float y)
{
    const PauseMenu& p = menu.pause;
    const MenuFont* font = playFont(menu);
    if (!font || !menu.padPage || menu.screen != MenuScreen::Pause || p.screen != PauseScreen::Controls
        || p.target != p.screen || p.panel < kScreenWidth - 128)
        return -1;
    PadPageOut page;
    pausePadPage(menu, *font, page);
    for (const PadPageOut::Hit& hit : page.hits)
        if (x >= hit.left && x < hit.right && y >= hit.top && y < hit.bottom)
            return hit.row;
    // Restore Defaults and Back, in the middle (as pauseRects draws them)
    const std::vector<std::string> items = pauseItems(menu);
    const float line = float(font->height), top = pauseControlsTop(line);
    for (int k = 0; k < 2; k++) {
        const float rowTop = top + float(12 + k) * line + 35;
        const float half = textWidth(*font, items[size_t(kPadPageRows + k)]) / 2;
        if (y >= rowTop && y < rowTop + line && std::fabs(x - kScreenWidth / 2.0f) <= half)
            return kPadPageRows + k;
    }
    return -1;
}

std::vector<OverlayShape> controlsPadLines(const TitleMenu& menu)
{
    PadPageOut out;
    if (!menu.padPage)
        return {};
    if (menu.screen == MenuScreen::Controls) {
        if (const MenuFont* small = fontNamed(menu.title, "BMP_COURIER7"))
            titlePadPage(menu, *small, 1.0f, out);
    } else if (menu.screen == MenuScreen::Pause && menu.pause.screen == PauseScreen::Controls
               && menu.pause.target == menu.pause.screen && menu.pause.panel >= kScreenWidth - 128) {
        if (const MenuFont* font = playFont(menu))
            pausePadPage(menu, *font, out);
    }
    return out.lines;
}

std::vector<OverlayRect> pauseRects(const TitleMenu& menu, const int volumes[3],
                                    const std::vector<std::string>& controlKeys)
{
    std::vector<OverlayRect> rects;
    const MenuFont* font = playFont(menu);
    if (!font)
        return rects;
    const PauseMenu& p = menu.pause;
    // The panel (FUN_0045baac): two halves shaded from 0x101010 to 0x141414,
    // added to the game, and a grey frame (0x404040) round it
    if (p.panel > 0) {
        const float left = std::round((kScreenWidth - p.panel) / 2), half = (kScreenHeight - 88) / 2;
        rects.push_back({ left, kPauseTop, p.panel, half, 0, 0, 0, 0, 0x10FFFFFFu, false, false, 0x14FFFFFFu });
        rects.push_back({ left, kPauseTop + half, p.panel, half, 0, 0, 0, 0, 0x14FFFFFFu, false, false, 0x10FFFFFFu });
        const float height = kScreenHeight + 40 - 2 * kPauseTop;
        for (const OverlayRect& edge : { OverlayRect{ left, kPauseTop, p.panel, 1, 0, 0, 0, 0, 0x40FFFFFFu, false },
                                         OverlayRect{ left, kPauseTop + height - 1, p.panel, 1, 0, 0, 0, 0, 0x40FFFFFFu, false },
                                         OverlayRect{ left, kPauseTop, 1, height, 0, 0, 0, 0, 0x40FFFFFFu, false },
                                         OverlayRect{ left + p.panel - 1, kPauseTop, 1, height, 0, 0, 0, 0, 0x40FFFFFFu, false } })
            rects.push_back(edge);
    }
    // The game's title, typed (0x4A5A56 at the top)
    const std::string title = pauseText(menu, 8).substr(0, p.titleLetters);
    centred(rects, menu, *font, title, 30, doubled(0x4A5A56));
    // The screen's rows, once the panel is open
    if (p.panel < kScreenWidth - 128 || p.target != p.screen)
        return rects;
    const std::vector<std::string> items = pauseItems(menu);
    const float line = float(font->height);
    if (p.screen == PauseScreen::Controls) {
        // FUN_0045ac32: the header higher, the actions at the left with
        // their keys in green, the last two rows in the middle (ours: the
        // page shown after the header)
        const std::string page = latin1Upper(own(menu, menu.padPage ? OwnText::Controller : OwnText::Keyboard));
        centred(rects, menu, *font, p.header + "  < " + page + " >", 70, doubled(0x806040));
        if (menu.padPage) {
            PadPageOut out;
            pausePadPage(menu, *font, out);
            rects.insert(rects.end(), out.rects.begin(), out.rects.end());
            const float y = pauseControlsTop(line);
            centred(rects, menu, *font, items[kPadPageRows], y + 12 * line + 35, doubledGrey(pauseGrey(menu, kPadPageRows)));
            centred(rects, menu, *font, items[kPadPageRows + 1], y + 13 * line + 35,
                    doubledGrey(pauseGrey(menu, kPadPageRows + 1)));
            return rects;
        }
        // The actions (ours: from under the header, a little closer, to
        // Restore Defaults where the game has it; the game's start at the
        // header's height and fell on it), then the last two in the middle
        const float top = pauseControlsTop(line), restore = top + float(kGameActions) * line + 35;
        const float first = std::max(top + 30, 100.0f), step = (restore - first) / float(kGameActions);
        float y = top + float(kGameActions) * line;
        for (size_t k = 0; k < items.size(); k++) {
            const uint32_t colour = doubledGrey(pauseGrey(menu, int(k)));
            const float row = first + float(k) * step;
            if (k + 2 >= items.size()) {
                centred(rects, menu, *font, items[k], y + 35, colour);
                y += line;
            } else {
                addText(rects, menu, *font, items[k], 48, row, colour);
                const std::string keys = p.waitingKey && int(k) == p.chosen ? "???"
                                         : k < controlKeys.size()               ? controlKeys[k]
                                                                                 : "";
                addText(rects, menu, *font, keys, 48 + 320, row, doubled(0x408040));
            }
        }
        // No help line under it (FUN_0045ac32 draws none: it fell on the rows)
        return rects;
    }
    centred(rects, menu, *font, p.header, 80, doubled(0x806040));
    if (p.screen == PauseScreen::Video) {
        // Ours, as Controller Setup: the rows at the left, their values in
        // green, Back in the middle; a row higher than the middle, so that Back
        // stays above the help line (nine rows since the aspect)
        float y = std::floor((kScreenHeight - line * float(items.size())) / 2) - line;
        const std::string values[8] = {
            latin1Upper(own(menu, menu.fullscreen ? OwnText::Fullscreen : OwnText::Window)),
            latin1Upper(menu.resolution),
            menu.widescreen ? "16:9" : "4:3",
            menu.antialiasing > 0 ? std::to_string(menu.antialiasing) + "X" : latin1Upper(own(menu, OwnText::Off)),
            latin1Upper(own(menu, menu.softShadows ? OwnText::Soft : OwnText::Original)),
            menu.frameRate > 0 ? std::to_string(menu.frameRate) + " FPS" : latin1Upper(own(menu, OwnText::Unlimited)),
            latin1Upper(own(menu, menu.verticalSync ? OwnText::On : OwnText::Off)),
            latin1Upper(menu.renderer) };
        for (size_t k = 0; k < items.size(); k++) {
            const uint32_t colour = doubledGrey(pauseGrey(menu, int(k)));
            if (k + 1 == items.size())
                centred(rects, menu, *font, items[k], y + 10, colour);
            else {
                addText(rects, menu, *font, items[k], 120, y, colour);
                addText(rects, menu, *font, values[k], 120 + 260, y, doubled(0x408040));
            }
            y += line;
        }
        centred(rects, menu, *font, pauseText(menu, 0xB), 360, doubled(0x404040));
        return rects;
    }
    if (p.screen == PauseScreen::Options) {
        // FUN_00459f51: the rows at the left of a column, the volumes' bars
        // after them (FUN_0045aa13: nine bars 6 wide, 8 apart, growing)
        float widest = 0;
        for (const std::string& item : items)
            widest = std::max(widest, textWidth(*font, item));
        const float left = std::max(std::floor((kScreenWidth - widest - 120 - 40) / 2), 10.0f);
        const float bars = left + widest + 40;
        float y = std::floor((kScreenHeight - line * float(items.size())) / 2);
        for (size_t k = 0; k < items.size(); k++) {
            addText(rects, menu, *font, items[k], left, y, doubledGrey(pauseGrey(menu, int(k))));
            if (k < 3) {
                const int lit = volumes[k] * 9 >> 7;
                for (int b = 0; b < 9; b++)
                    rects.push_back({ bars + 8 * float(b), y + float(9 - b) * 2, 6, float(b) * 2, 0, 0, 0, 0,
                                      lit < b ? 0xFF040404u : 0xFFB4B4B4u, false });
            }
            y += line;
        }
        centred(rects, menu, *font, pauseText(menu, 0xB), 360, doubled(0x404040));
        return rects;
    }
    // FUN_0045b4ed: the rows in the middle, two pixels closer than the font's
    // line, and the help at the bottom
    float y = std::floor((kScreenHeight - (line - 2) * float(items.size())) / 2);
    for (size_t k = 0; k < items.size(); k++) {
        centred(rects, menu, *font, items[k], y, doubledGrey(pauseGrey(menu, int(k))));
        y += line - 2;
    }
    centred(rects, menu, *font, pauseText(menu, p.screen == PauseScreen::Main ? 10 : 0xB), 360, doubled(0x404040));
    return rects;
}
