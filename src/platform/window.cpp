#include "window.h"

#include <algorithm>

#include "gamepad.h"
#include "playLog.h"
#include "touchControls.h"

#include <SDL3/SDL.h>

namespace {

SDL_Window* s_window = nullptr;
#if defined(__APPLE__)
SDL_MetalView s_metalView = nullptr;  // bgfx's Metal layer (nativeWindow)
#endif

// A test that plays its own keys (setTestInput): the player's keyboard and
// mouse are left out, the window takes no focus, and the keys held are these
// (by DirectInput code), pressed with pressTestKey
bool s_testing = false;
bool s_testHeld[0x200] = {};
struct TestPress {
    int code;
    bool down;
};
std::vector<TestPress> s_testPresses;

// The window brought to the front again (keepWindowInFront) until this time
// (ms) while it has never had the focus; 0 once it had it
uint64_t s_raiseUntil = 0;
uint64_t s_lastRaise = 0;
constexpr uint64_t kRaiseFor = 5000;
constexpr uint64_t kRaiseEvery = 500;

// Brings the window to the front even if Windows would rather not
void forceRaise()
{
    SDL_SetHint(SDL_HINT_FORCE_RAISEWINDOW, "1");
    SDL_RaiseWindow(s_window);
    SDL_SetHint(SDL_HINT_FORCE_RAISEWINDOW, "0");
    s_lastRaise = SDL_GetTicks();
}

// Shown without the focus (Windows refused the first raise: the pad does
// nothing then): tried again for a few seconds, until it has had it once.
// Later, Alt+Tab to another program is left alone
void keepWindowInFront()
{
    if (!s_raiseUntil || !s_window)
        return;
    const uint64_t now = SDL_GetTicks();
    if ((SDL_GetWindowFlags(s_window) & SDL_WINDOW_INPUT_FOCUS) || now >= s_raiseUntil) {
        s_raiseUntil = 0;
        return;
    }
    if (now - s_lastRaise >= kRaiseEvery) {
        forceRaise();
        playLogLine("window raised again: no focus");
    }
}

// DirectInput codes (the PC keyboard's scan codes, 0xE0 keys as 0x80 + code)
// and the keys of SDL
struct KeyCode {
    int directInput;
    SDL_Scancode sdl;
};
const KeyCode kKeyCodes[] = {
    { 0x01, SDL_SCANCODE_ESCAPE }, { 0x02, SDL_SCANCODE_1 }, { 0x03, SDL_SCANCODE_2 }, { 0x04, SDL_SCANCODE_3 },
    { 0x05, SDL_SCANCODE_4 }, { 0x06, SDL_SCANCODE_5 }, { 0x07, SDL_SCANCODE_6 }, { 0x08, SDL_SCANCODE_7 },
    { 0x09, SDL_SCANCODE_8 }, { 0x0A, SDL_SCANCODE_9 }, { 0x0B, SDL_SCANCODE_0 }, { 0x0C, SDL_SCANCODE_MINUS },
    { 0x0D, SDL_SCANCODE_EQUALS }, { 0x0E, SDL_SCANCODE_BACKSPACE }, { 0x0F, SDL_SCANCODE_TAB },
    { 0x10, SDL_SCANCODE_Q }, { 0x11, SDL_SCANCODE_W }, { 0x12, SDL_SCANCODE_E }, { 0x13, SDL_SCANCODE_R },
    { 0x14, SDL_SCANCODE_T }, { 0x15, SDL_SCANCODE_Y }, { 0x16, SDL_SCANCODE_U }, { 0x17, SDL_SCANCODE_I },
    { 0x18, SDL_SCANCODE_O }, { 0x19, SDL_SCANCODE_P }, { 0x1A, SDL_SCANCODE_LEFTBRACKET },
    { 0x1B, SDL_SCANCODE_RIGHTBRACKET }, { 0x1C, SDL_SCANCODE_RETURN }, { 0x1D, SDL_SCANCODE_LCTRL },
    { 0x1E, SDL_SCANCODE_A }, { 0x1F, SDL_SCANCODE_S }, { 0x20, SDL_SCANCODE_D }, { 0x21, SDL_SCANCODE_F },
    { 0x22, SDL_SCANCODE_G }, { 0x23, SDL_SCANCODE_H }, { 0x24, SDL_SCANCODE_J }, { 0x25, SDL_SCANCODE_K },
    { 0x26, SDL_SCANCODE_L }, { 0x27, SDL_SCANCODE_SEMICOLON }, { 0x28, SDL_SCANCODE_APOSTROPHE },
    { 0x29, SDL_SCANCODE_GRAVE }, { 0x2A, SDL_SCANCODE_LSHIFT }, { 0x2B, SDL_SCANCODE_BACKSLASH },
    { 0x2C, SDL_SCANCODE_Z }, { 0x2D, SDL_SCANCODE_X }, { 0x2E, SDL_SCANCODE_C }, { 0x2F, SDL_SCANCODE_V },
    { 0x30, SDL_SCANCODE_B }, { 0x31, SDL_SCANCODE_N }, { 0x32, SDL_SCANCODE_M }, { 0x33, SDL_SCANCODE_COMMA },
    { 0x34, SDL_SCANCODE_PERIOD }, { 0x35, SDL_SCANCODE_SLASH }, { 0x36, SDL_SCANCODE_RSHIFT },
    { 0x37, SDL_SCANCODE_KP_MULTIPLY }, { 0x38, SDL_SCANCODE_LALT }, { 0x39, SDL_SCANCODE_SPACE },
    { 0x3A, SDL_SCANCODE_CAPSLOCK }, { 0x3B, SDL_SCANCODE_F1 }, { 0x3C, SDL_SCANCODE_F2 }, { 0x3D, SDL_SCANCODE_F3 },
    { 0x3E, SDL_SCANCODE_F4 }, { 0x3F, SDL_SCANCODE_F5 }, { 0x40, SDL_SCANCODE_F6 }, { 0x41, SDL_SCANCODE_F7 },
    { 0x42, SDL_SCANCODE_F8 }, { 0x43, SDL_SCANCODE_F9 }, { 0x44, SDL_SCANCODE_F10 },
    { 0x47, SDL_SCANCODE_KP_7 }, { 0x48, SDL_SCANCODE_KP_8 }, { 0x49, SDL_SCANCODE_KP_9 },
    { 0x4A, SDL_SCANCODE_KP_MINUS }, { 0x4B, SDL_SCANCODE_KP_4 }, { 0x4C, SDL_SCANCODE_KP_5 },
    { 0x4D, SDL_SCANCODE_KP_6 }, { 0x4E, SDL_SCANCODE_KP_PLUS }, { 0x4F, SDL_SCANCODE_KP_1 },
    { 0x50, SDL_SCANCODE_KP_2 }, { 0x51, SDL_SCANCODE_KP_3 }, { 0x52, SDL_SCANCODE_KP_0 },
    { 0x53, SDL_SCANCODE_KP_PERIOD }, { 0x57, SDL_SCANCODE_F11 }, { 0x58, SDL_SCANCODE_F12 },
    { 0x9C, SDL_SCANCODE_KP_ENTER }, { 0x9D, SDL_SCANCODE_RCTRL }, { 0xB5, SDL_SCANCODE_KP_DIVIDE },
    { 0xB8, SDL_SCANCODE_RALT }, { 0xC7, SDL_SCANCODE_HOME }, { 0xC8, SDL_SCANCODE_UP },
    { 0xC9, SDL_SCANCODE_PAGEUP }, { 0xCB, SDL_SCANCODE_LEFT }, { 0xCD, SDL_SCANCODE_RIGHT },
    { 0xCF, SDL_SCANCODE_END }, { 0xD0, SDL_SCANCODE_DOWN }, { 0xD1, SDL_SCANCODE_PAGEDOWN },
    { 0xD2, SDL_SCANCODE_INSERT }, { 0xD3, SDL_SCANCODE_DELETE },
};

int directInputCode(SDL_Scancode sdl)
{
    for (const KeyCode& code : kKeyCodes)
        if (code.sdl == sdl)
            return code.directInput;
    return -1;
}

// The mouse's pointer hides while the pad is played (a button, a stick or a
// trigger pushed past a third) and shows again when the mouse moves or is
// clicked, or a key is pressed
void cursorFollowsInput(const SDL_Event& event)
{
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        SDL_HideCursor();
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (event.gaxis.value > 32767 / 3 || event.gaxis.value < -32767 / 3)
            SDL_HideCursor();
        break;
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
    case SDL_EVENT_KEY_DOWN:
        SDL_ShowCursor();
        break;
    default:
        break;
    }
}

} // namespace

bool openWindow(const std::string& title, int width, int height)
{
#if defined(__linux__) && !defined(__ANDROID__)
    // Wayland first, X11 if there is none: on Wayland desktops some libX11
    // fail inside SDL's X11 path (as in Alone in the Dark: Classic Reborn).
    // SDL_VIDEO_DRIVER, if the player sets it, still wins
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
        return false;
    // Hidden until its first frame is drawn (showWindow): not a blank
    // window while the game loads and goes fullscreen
    SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
    if (s_testing)
        flags |= SDL_WINDOW_NOT_FOCUSABLE;  // the player goes on using the computer
#if defined(__APPLE__)
    flags |= SDL_WINDOW_METAL;  // bgfx draws on its Metal layer (nativeWindow)
#elif defined(__ANDROID__)
    // Phones: the whole screen, always on its side, and the Back key is the
    // game's Esc (pollWindowEvents) instead of closing the app
    flags |= SDL_WINDOW_FULLSCREEN;
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
    s_window = SDL_CreateWindow(title.c_str(), width, height, flags);
    return s_window != nullptr;
}

void showWindow()
{
    if (!(SDL_GetWindowFlags(s_window) & SDL_WINDOW_HIDDEN))
        return;
    SDL_ShowWindow(s_window);
    if (!s_testing) {
        // Its first showing only: to the front even if Windows would rather
        // not (the launcher that started it has closed by now), else the
        // window may stay behind and the pad does nothing until a click.
        // If Windows still refuses, keepWindowInFront tries again
        forceRaise();
        s_raiseUntil = s_lastRaise + kRaiseFor;
    }
    SDL_SyncWindow(s_window);
}

void closeWindow()
{
#if defined(__APPLE__)
    if (s_metalView)
        SDL_Metal_DestroyView(s_metalView);
    s_metalView = nullptr;
#endif
    if (s_window)
        SDL_DestroyWindow(s_window);
    s_window = nullptr;
    SDL_Quit();
}

namespace {

// A key pressed down (the player's, or a test's): its DirectInput code to
// codes, and what it is to the viewer to keys
void keyDown(SDL_Scancode scancode, SDL_Keycode key, SDL_Keymod mod, bool repeat, std::vector<KeyPress>& keys,
             std::vector<int>& codes)
{
    const bool enter = key == SDLK_RETURN || key == SDLK_KP_ENTER;
    if (enter && (mod & SDL_KMOD_ALT)) {
        // Alt+Enter: fullscreen or a window, not the game's Enter
        if (!repeat)
            keys.push_back(KeyPress::ToggleFullscreen);
        return;
    }
    if (!repeat) {
        const int code = directInputCode(scancode);
        if (code >= 0)
            codes.push_back(code);
        if (enter)
            keys.push_back(KeyPress::Confirm);
        if (key == SDLK_F11)
            keys.push_back(KeyPress::ToggleFullscreen);
    }
    switch (key) {
#if NEWNIGHTMARE_DEV_TOOLS
        case SDLK_PAGEUP: keys.push_back(KeyPress::PreviousCamera); break;
        case SDLK_PAGEDOWN: keys.push_back(KeyPress::NextCamera); break;
        case SDLK_HOME: keys.push_back(KeyPress::PreviousLevel); break;
        case SDLK_END: keys.push_back(KeyPress::NextLevel); break;
        case SDLK_F3: keys.push_back(KeyPress::NextLight); break;
        case SDLK_C: keys.push_back(KeyPress::NextCharacter); break;
        case SDLK_F4: keys.push_back(KeyPress::ToggleForeground); break;
        case SDLK_J: keys.push_back(KeyPress::ToggleActors); break;
        case SDLK_P: keys.push_back(KeyPress::NextSound); break;
        case SDLK_N: keys.push_back(KeyPress::NextAnimation); break;
        case SDLK_B: keys.push_back(KeyPress::PreviousAnimation); break;
        case SDLK_H: keys.push_back(KeyPress::NextLeftHand); break;
        case SDLK_G: keys.push_back(KeyPress::NextRightHand); break;
        case SDLK_K: keys.push_back(KeyPress::NextAction); break;
        case SDLK_F2: keys.push_back(KeyPress::NextRenderer); break;
#endif
        case SDLK_F1:
            if (!repeat)
                keys.push_back(KeyPress::Tools);
            break;
        case SDLK_F5: keys.push_back(KeyPress::QuickSave); break;
        case SDLK_F8: keys.push_back(KeyPress::QuickLoad); break;
        case SDLK_ESCAPE: keys.push_back(KeyPress::Quit); break;
        default: break;
    }
}

} // namespace

bool pollWindowEvents(std::vector<KeyPress>& keys, std::vector<int>& codes)
{
    keepPadOpen();
    keepWindowInFront();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return false;
        // In a test, nothing of the player's keyboard, mouse nor pad
        if (s_testing)
            continue;
        // The pad only works with the focus: the play log notes it
        if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
            playLogLine("window focus gained");
        else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST)
            playLogLine("window focus lost");
        gamepadEvent(event);
        // The pad on a touch screen, and the clicks a finger makes
        touchControlsEvent(event);
        cursorFollowsInput(event);
#if NEWNIGHTMARE_DEV_TOOLS
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_MIDDLE)
            keys.push_back(KeyPress::PlaceCharacter);
#endif
#if defined(__ANDROID__)
        // The phone's Back key: Esc
        if ((event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP)
            && event.key.scancode == SDL_SCANCODE_AC_BACK) {
            event.key.scancode = SDL_SCANCODE_ESCAPE;
            event.key.key = SDLK_ESCAPE;
        }
#endif
        if (event.type == SDL_EVENT_KEY_DOWN)
            keyDown(event.key.scancode, event.key.key, event.key.mod, event.key.repeat, keys, codes);
    }
    touchControlsEventsDone();
    // The test's own keys, as the player's
    for (const TestPress& press : s_testPresses) {
        if (press.code < 0 || press.code >= int(sizeof(s_testHeld)))
            continue;
        const bool was = s_testHeld[press.code];
        s_testHeld[press.code] = press.down;
        if (!press.down)
            continue;
        for (const KeyCode& k : kKeyCodes)
            if (k.directInput == press.code)
                keyDown(k.sdl, SDL_GetKeyFromScancode(k.sdl, SDL_KMOD_NONE, false), SDL_KMOD_NONE, was, keys, codes);
    }
    s_testPresses.clear();
    return true;
}

void setTestInput(bool on)
{
    s_testing = on;
    ignorePads(on);
}

void pressTestKey(int directInputCode, bool down)
{
    s_testPresses.push_back({ directInputCode, down });
}

int directInputCodeOfName(const std::string& name)
{
    std::string spaced = name;  // "Left_Shift": SDL's "Left Shift"
    std::replace(spaced.begin(), spaced.end(), '_', ' ');
    const SDL_Scancode scancode = SDL_GetScancodeFromName(spaced.c_str());
    return scancode == SDL_SCANCODE_UNKNOWN ? -1 : directInputCode(scancode);
}

bool keyHeld(int code)
{
    if (code == kMouseRightCode)
        return mouseButtonHeld(true);
    if (s_testing)
        return code >= 0 && code < int(sizeof(s_testHeld)) && s_testHeld[code];
    const bool* state = SDL_GetKeyboardState(nullptr);
    for (const KeyCode& key : kKeyCodes)
        if (key.directInput == code)
            return state[key.sdl];
    return false;
}

void windowPixelSize(int& width, int& height)
{
    SDL_GetWindowSizeInPixels(s_window, &width, &height);
}

float windowDensity()
{
    return s_window ? SDL_GetWindowDisplayScale(s_window) : 1.0f;
}

uint64_t milliseconds()
{
    return SDL_GetTicks();
}

void mouseDesktopPosition(float& x, float& y)
{
    x = y = 0;
    SDL_GetGlobalMouseState(&x, &y);
}

bool mouseButtonHeld(bool right)
{
    if (s_testing)
        return false;
    const SDL_MouseButtonFlags held = SDL_GetMouseState(nullptr, nullptr);
    // A finger on a touch screen is the left button
    float touchX = 0, touchY = 0;
    bool touching = false;
    if (!right && touchMouse(touchX, touchY, touching) && touching)
        return true;
    return (held & (right ? SDL_BUTTON_RMASK : SDL_BUTTON_LMASK)) != 0;
}

void mousePixelPosition(float& x, float& y)
{
    // SDL gives it in window units; with a high pixel density they are not pixels
    // A test (--test-steps) ignores the user's mouse: far outside the window
    float mouseX = -1e6f, mouseY = -1e6f;
    bool touching = false;
    if (!s_testing && touchMouse(x, y, touching))
        return;  // where a finger touched, already in pixels
    if (!s_testing)
        SDL_GetMouseState(&mouseX, &mouseY);
    int units = 0, unitsHigh = 0, pixels = 0, pixelsHigh = 0;
    SDL_GetWindowSize(s_window, &units, &unitsHigh);
    SDL_GetWindowSizeInPixels(s_window, &pixels, &pixelsHigh);
    x = units > 0 ? mouseX * float(pixels) / float(units) : mouseX;
    y = unitsHigh > 0 ? mouseY * float(pixelsHigh) / float(unitsHigh) : mouseY;
}

void setWindowTitle(const std::string& title)
{
    SDL_SetWindowTitle(s_window, title.c_str());
}

NativeWindow nativeWindow()
{
    NativeWindow native;
    const SDL_PropertiesID properties = SDL_GetWindowProperties(s_window);
#if defined(_WIN32)
    native.window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#elif defined(__ANDROID__)
    native.window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr);
#elif defined(__linux__)
    const char* driver = SDL_GetCurrentVideoDriver();
    if (driver && SDL_strcmp(driver, "wayland") == 0) {
        native.display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
        native.window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
        native.wayland = true;
    } else {
        native.display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
        native.window = (void*)(uintptr_t)SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    }
#elif defined(__APPLE__)
    // A Metal layer on the window's view, made by SDL once and kept (also
    // when the renderer starts again): bgfx draws on it, at the window's
    // pixels on Retina screens
    (void)properties;
    if (!s_metalView)
        s_metalView = SDL_Metal_CreateView(s_window);
    native.window = s_metalView ? SDL_Metal_GetLayer(s_metalView) : nullptr;
#endif
    return native;
}

std::string lastWindowError()
{
    return SDL_GetError();
}

void showErrorMessage(const std::string& title, const std::string& message)
{
    // A test must not stop the player with a window: only the play log says it
    if (s_testing) {
        std::string line = message;
        std::replace(line.begin(), line.end(), '\n', ' ');
        playLogLine("error: " + line);
        return;
    }
    // Not over the window while it is still hidden
    SDL_Window* over = s_window && !(SDL_GetWindowFlags(s_window) & SDL_WINDOW_HIDDEN) ? s_window : nullptr;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message.c_str(), over);
}

void setFullscreen(bool on)
{
#if defined(__ANDROID__)
    on = true;  // a phone is always fullscreen
#endif
    // No mode given: SDL's fullscreen at the desktop's size, without changing
    // the screen's resolution
    SDL_SetWindowFullscreenMode(s_window, nullptr);
    SDL_SetWindowFullscreen(s_window, on);
    SDL_SyncWindow(s_window);
}

bool isFullscreen()
{
    return (SDL_GetWindowFlags(s_window) & SDL_WINDOW_FULLSCREEN) != 0;
}

void resizeWindow(int width, int height)
{
    if (isFullscreen())
        return;
    SDL_RestoreWindow(s_window);  // not maximized
    SDL_SetWindowSize(s_window, width, height);
    SDL_SetWindowPosition(s_window, SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetDisplayForWindow(s_window)),
                          SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetDisplayForWindow(s_window)));
    SDL_SyncWindow(s_window);
}

bool screenPixelSize(int& width, int& height)
{
    const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(s_window));
    if (!mode || mode->w <= 0 || mode->h <= 0)
        return false;
    const float density = mode->pixel_density > 0 ? mode->pixel_density : 1.0f;
    width = int(float(mode->w) * density + 0.5f);
    height = int(float(mode->h) * density + 0.5f);
    return true;
}

bool usableScreenSize(int& width, int& height)
{
    SDL_Rect bounds;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(s_window), &bounds))
        return false;
    width = bounds.w;
    height = bounds.h;
    return true;
}
