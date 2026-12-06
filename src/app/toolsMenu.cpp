#include "toolsMenu.h"

#include <algorithm>
#include <cmath>

#include "imgui.h"
#include "renderer.h"
#include "toolsAssets.h"

namespace {

// The launcher's colours (launcher/main.cpp)
const ImU32 kAmber = IM_COL32(232, 160, 60, 255);
const ImU32 kAmberDark = IM_COL32(200, 120, 40, 255);
const ImU32 kAmberHover = IM_COL32(220, 140, 55, 255);
const ImU32 kText = IM_COL32(235, 230, 220, 255);
const ImU32 kDim = IM_COL32(150, 155, 165, 255);
const ImU32 kPanel = IM_COL32(26, 30, 40, 250);
const ImU32 kPanelBorder = IM_COL32(60, 64, 78, 255);
const ImU32 kButton = IM_COL32(34, 38, 48, 235);
const ImU32 kButtonHover = IM_COL32(48, 53, 66, 245);
const ImU32 kButtonBorder = IM_COL32(80, 85, 100, 255);
const ImU32 kBar = IM_COL32(50, 54, 66, 255);
const ImU32 kGreen = IM_COL32(90, 200, 110, 255);

// Sizes are given for a window 720 pixels high
constexpr float kReference = 720;

struct Fonts {
    ImFont* title = nullptr;
    ImFont* normal = nullptr;
    ImFont* bold = nullptr;
    ImFont* small = nullptr;
};

bool s_started = false;
float s_builtScale = 0;
Fonts s_fonts;

ImFont* addFont(const char* name, float size)
{
    const ToolsAsset asset = toolsAsset(name);
    if (!asset.data)
        return nullptr;
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;  // compiled in
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x2013, 0x2014, 0x2022, 0x2022, 0x2026, 0x2026, 0 };
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(asset.data), int(asset.size), size,
                                                      &config, ranges);
}

// ImGui, and its letters at the size of the window (again when it changes)
bool prepare(float scale)
{
    if (!s_started) {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        s_started = true;
    }
    if (std::fabs(scale - s_builtScale) < 0.01f)
        return s_fonts.normal != nullptr;
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    atlas->Clear();
    s_fonts.title = addFont("Inter-SemiBold.ttf", 30 * scale);
    s_fonts.bold = addFont("Inter-SemiBold.ttf", 17 * scale);
    s_fonts.normal = addFont("Inter-Regular.ttf", 17 * scale);
    s_fonts.small = addFont("Inter-Regular.ttf", 14 * scale);
    if (!s_fonts.title || !s_fonts.bold || !s_fonts.normal || !s_fonts.small) {
        s_fonts = Fonts();
        return false;
    }
    unsigned char* pixels = nullptr;
    int width = 0, height = 0;
    atlas->GetTexDataAsRGBA32(&pixels, &width, &height);
    setUiTexture(width, height, reinterpret_cast<const uint32_t*>(pixels));
    atlas->SetTexID(ImTextureID(1));
    s_builtScale = scale;
    return true;
}

// ImGui's drawing given to the renderer
void giveDrawData()
{
    std::vector<UiPoint> points;
    std::vector<uint32_t> indices;
    std::vector<UiPart> parts;
    const ImDrawData* data = ImGui::GetDrawData();
    for (int l = 0; data && l < data->CmdListsCount; l++) {
        const ImDrawList* list = data->CmdLists[l];
        const uint32_t base = uint32_t(points.size());
        for (const ImDrawVert& v : list->VtxBuffer)
            points.push_back({ v.pos.x, v.pos.y, v.uv.x, v.uv.y, v.col });
        const uint32_t first = uint32_t(indices.size());
        for (ImDrawIdx i : list->IdxBuffer)
            indices.push_back(base + i);
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback)
                continue;
            UiPart part;
            part.firstIndex = first + cmd.IdxOffset;
            part.indexCount = cmd.ElemCount;
            part.clip[0] = cmd.ClipRect.x;
            part.clip[1] = cmd.ClipRect.y;
            part.clip[2] = cmd.ClipRect.z;
            part.clip[3] = cmd.ClipRect.w;
            parts.push_back(part);
        }
    }
    setUiLayer(points, indices, parts);
}

} // namespace

std::string latin1ToUtf8(const std::string& text)
{
    std::string out;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x80)
            out += c;
        else {
            out += char(0xC0 | (u >> 6));
            out += char(0x80 | (u & 0x3F));
        }
    }
    return out;
}

void hideToolsMenu()
{
    setUiLayer({}, {}, {});
}

void drawToolsMenu(const ToolsMenuView& view, int windowWidth, int windowHeight, const ToolsMenuMouse& mouse,
                   int& hovered, int& clicked)
{
    hovered = clicked = -1;
    const float s = std::max(0.5f, float(windowHeight) / kReference);
    if (windowWidth <= 0 || windowHeight <= 0 || !prepare(s))
        return;
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(float(windowWidth), float(windowHeight));
    io.DeltaTime = 1.0f / 60.0f;
    ImGui::NewFrame();
    ImDrawList* d = ImGui::GetForegroundDrawList();

    // The game behind, darker
    d->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 150));

    // The panel's height from what it holds
    const float width = 600 * s, pad = 32 * s;
    const float wrap = width - 2 * pad;
    const ImVec2 helpSize = s_fonts.normal->CalcTextSizeA(s_fonts.normal->FontSize, FLT_MAX, wrap, view.help.c_str());
    const float buttonHeight = 46 * s, buttonGap = 12 * s;
    float height = pad + 36 * s + 22 * s + 26 * s;            // title, subtitle, line
    height += 26 * s + helpSize.y + 22 * s;                    // section and help
    height += float(view.buttons.size()) * (buttonHeight + buttonGap);
    if (view.progressShown)
        height += 18 * s + 26 * s;
    height += 8 * s + float(view.notes.size()) * 22 * s;
    height += 18 * s + 20 * s + pad;                           // the keys
    const float x0 = std::floor((float(windowWidth) - width) / 2), y0 = std::floor((float(windowHeight) - height) / 2);
    d->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + width, y0 + height), kPanel, 14 * s);
    d->AddRect(ImVec2(x0, y0), ImVec2(x0 + width, y0 + height), kPanelBorder, 14 * s, 0, 1.0f * s);

    float y = y0 + pad;
    const float left = x0 + pad;
    d->AddText(s_fonts.title, s_fonts.title->FontSize, ImVec2(left, y), kText, view.title.c_str());
    y += 36 * s;
    d->AddText(s_fonts.small, s_fonts.small->FontSize, ImVec2(left, y), kDim, view.subtitle.c_str());
    y += 22 * s;
    d->AddRectFilled(ImVec2(left, y + 6 * s), ImVec2(left + 48 * s, y + 9 * s), kAmber, 2 * s);
    y += 26 * s;

    d->AddText(s_fonts.bold, s_fonts.bold->FontSize, ImVec2(left, y), kAmber, view.section.c_str());
    y += 26 * s;
    d->AddText(s_fonts.normal, s_fonts.normal->FontSize, ImVec2(left, y), kDim, view.help.c_str(), nullptr, wrap);
    y += helpSize.y + 22 * s;

    for (size_t k = 0; k < view.buttons.size(); k++) {
        const ImVec2 a(left, y), b(left + wrap, y + buttonHeight);
        const bool over = mouse.x >= a.x && mouse.x < b.x && mouse.y >= a.y && mouse.y < b.y;
        if (over) {
            hovered = int(k);
            if (mouse.clicked)
                clicked = int(k);
        }
        const bool lit = over || int(k) == view.chosen;
        const bool primary = k == 0;
        const float r = 10 * s;
        if (primary) {
            d->AddRectFilled(a, b, lit ? kAmberHover : kAmberDark, r);
            d->AddRect(a, b, kAmber, r, 0, (lit ? 2.0f : 1.0f) * s);
        } else {
            d->AddRectFilled(a, b, lit ? kButtonHover : kButton, r);
            d->AddRect(a, b, lit ? kAmber : kButtonBorder, r, 0, (lit ? 2.0f : 1.0f) * s);
        }
        const ImVec2 size = s_fonts.bold->CalcTextSizeA(s_fonts.bold->FontSize, FLT_MAX, 0, view.buttons[k].c_str());
        d->AddText(s_fonts.bold, s_fonts.bold->FontSize,
                   ImVec2(std::floor((a.x + b.x - size.x) / 2), std::floor((a.y + b.y - size.y) / 2)),
                   primary ? IM_COL32(255, 255, 255, 255) : kText, view.buttons[k].c_str());
        y += buttonHeight + buttonGap;
    }

    if (view.progressShown) {
        y += 6 * s;
        const float barHeight = 10 * s;
        d->AddRectFilled(ImVec2(left, y), ImVec2(left + wrap, y + barHeight), kBar, barHeight / 2);
        const float done = std::clamp(view.progress, 0.0f, 1.0f);
        if (done > 0)
            d->AddRectFilled(ImVec2(left, y), ImVec2(left + std::max(barHeight, wrap * done), y + barHeight),
                             view.progressDone ? kGreen : kAmber, barHeight / 2);
        y += barHeight + 8 * s;
        d->AddText(s_fonts.small, s_fonts.small->FontSize, ImVec2(left, y), view.progressDone ? kGreen : kText,
                   view.progressText.c_str());
        y += 26 * s;
    }

    y += 8 * s;
    for (const std::string& note : view.notes) {
        d->AddText(s_fonts.small, s_fonts.small->FontSize, ImVec2(left, y), kDim, note.c_str());
        y += 22 * s;
    }
    y += 18 * s;
    d->AddLine(ImVec2(left, y - 10 * s), ImVec2(left + wrap, y - 10 * s), kPanelBorder, 1.0f * s);
    d->AddText(s_fonts.small, s_fonts.small->FontSize, ImVec2(left, y), kDim, view.keys.c_str());

    ImGui::Render();
    giveDrawData();
}
