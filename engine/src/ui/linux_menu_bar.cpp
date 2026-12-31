// SPDX-License-Identifier: GPL-3.0-or-later
#include "linux_menu_bar.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "rs-engine/ui/settings_dialog.h"
#include "rs-utils/version.h"

namespace fs = std::filesystem;

namespace rs_eng {

namespace {

// Dark Syndicate color palette matching the Windows dialogs.
constexpr SDL_Color kColBarBg        { 0x1C, 0x1E, 0x22, 0xFF };
constexpr SDL_Color kColPopupBg      { 0x20, 0x23, 0x29, 0xFF };
constexpr SDL_Color kColCardBg       { 0x1C, 0x1E, 0x22, 0xFF };
constexpr SDL_Color kColInputBg      { 0x24, 0x28, 0x2E, 0xFF };
constexpr SDL_Color kColBtnBg        { 0x2A, 0x2F, 0x37, 0xFF };
constexpr SDL_Color kColBtnHover     { 0x34, 0x42, 0x4D, 0xFF };
constexpr SDL_Color kColBtnPressed   { 0x18, 0x4B, 0x5C, 0xFF };
constexpr SDL_Color kColBorder       { 0x3A, 0x40, 0x4A, 0xFF };
constexpr SDL_Color kColSeparator    { 0x32, 0x37, 0x41, 0xFF };
constexpr SDL_Color kColHover        { 0x00, 0x69, 0x82, 0xFF };
constexpr SDL_Color kColAccentCyan   { 0x00, 0xDC, 0xF5, 0xFF };
constexpr SDL_Color kColText         { 0xE1, 0xE6, 0xEC, 0xFF };
constexpr SDL_Color kColTextMuted    { 0x9B, 0xA5, 0xB2, 0xFF };
constexpr SDL_Color kColTextDisabled { 0x6E, 0x76, 0x80, 0xFF };
constexpr SDL_Color kColValidGreen   { 0x4A, 0xD9, 0x83, 0xFF };
constexpr SDL_Color kColInvalidRed   { 0xF0, 0x64, 0x64, 0xFF };
constexpr SDL_Color kColWarnYellow   { 0xF0, 0xC8, 0x50, 0xFF };
constexpr SDL_Color kColScrim        { 0x00, 0x00, 0x00, 0xA5 };

constexpr int kCharW = 8;
constexpr int kCharH = 8;
constexpr float kHeaderPadX = 10.0f;
constexpr float kPopupPadY = 4.0f;
constexpr float kPopupCheckColW = 22.0f;
constexpr float kPopupShortcutGap = 18.0f;
constexpr float kPopupRightColW = 18.0f;

// Command ids mirrored from SystemSDL::handleMenuCommand / GameMenuAudioCommand.
constexpr int kCmdQuit           = 1001;
constexpr int kCmdSettings       = 1002;
constexpr int kCmdScale1         = 2001;
constexpr int kCmdScale2         = 2002;
constexpr int kCmdScale3         = 2003;
constexpr int kCmdScale4         = 2004;
constexpr int kCmdFullscreen     = 2005;
constexpr int kCmdCustomSize     = 2006;
constexpr int kCmdCheatAll       = 3001;
constexpr int kCmdCheatMission   = 3002;
constexpr int kCmdCheatFunds     = 3003;
constexpr int kCmdCheatUnlock    = 3004;
constexpr int kCmdCheatV3        = 3005;
constexpr int kCmdCheatWeapons   = 3006;
constexpr int kCmdCheatInvuln    = 3007;
constexpr int kCmdZoom10         = 4001;
constexpr int kCmdZoom15         = 4002;
constexpr int kCmdZoom20         = 4003;
constexpr int kCmdCustomZoom     = 4004;
constexpr int kCmdZoom05         = 4005;
constexpr int kCmdShowCoords     = 5001;
constexpr int kCmdShowPaths      = 5002;
constexpr int kCmdShowStats      = 5003;
constexpr int kCmdPausePanning   = 5004;
constexpr int kCmdAbout          = 6001;
constexpr int kCmdSoundVolUp     = 7001;
constexpr int kCmdSoundVolDown   = 7002;
constexpr int kCmdSoundMute      = 7003;
constexpr int kCmdMusicVolUp     = 7004;
constexpr int kCmdMusicVolDown   = 7005;
constexpr int kCmdMusicMute      = 7006;
constexpr int kCmdSoundPreset0   = 7010;
constexpr int kCmdSoundPreset25  = 7011;
constexpr int kCmdSoundPreset50  = 7012;
constexpr int kCmdSoundPreset75  = 7013;
constexpr int kCmdSoundPreset100 = 7014;
constexpr int kCmdMusicPreset0   = 7020;
constexpr int kCmdMusicPreset25  = 7021;
constexpr int kCmdMusicPreset50  = 7022;
constexpr int kCmdMusicPreset75  = 7023;
constexpr int kCmdMusicPreset100 = 7024;

struct MenuItemDef {
    const char *label;
    const char *shortcut;
    int commandId;
    bool isSeparator;
    const MenuItemDef *subItems;
    size_t subCount;
};

struct TopMenuDef {
    const char *title;
    const MenuItemDef *items;
    size_t itemCount;
};

constexpr MenuItemDef kFileItems[] = {
    { "Settings...", "Ctrl+,", kCmdSettings, false, nullptr, 0 },
    { nullptr,       nullptr,  0,            true,  nullptr, 0 },
    { "Quit",        "Ctrl+Q", kCmdQuit,     false, nullptr, 0 },
};

constexpr MenuItemDef kSizeItems[] = {
    { "1x (640x400)",   "Alt+1", kCmdScale1,     false, nullptr, 0 },
    { "2x (1280x800)",  "Alt+2", kCmdScale2,     false, nullptr, 0 },
    { "3x (1920x1200)", "Alt+3", kCmdScale3,     false, nullptr, 0 },
    { "4x (2560x1600)", "Alt+4", kCmdScale4,     false, nullptr, 0 },
    { nullptr,          nullptr, 0,              true,  nullptr, 0 },
    { "Custom Size...", nullptr, kCmdCustomSize, false, nullptr, 0 },
};

constexpr MenuItemDef kZoomItems[] = {
    { "0.5x (Close)",   nullptr, kCmdZoom05,     false, nullptr, 0 },
    { "1.0x (Default)", nullptr, kCmdZoom10,     false, nullptr, 0 },
    { "1.5x (Medium)",  nullptr, kCmdZoom15,     false, nullptr, 0 },
    { "2.0x (Double)",  nullptr, kCmdZoom20,     false, nullptr, 0 },
    { nullptr,          nullptr, 0,              true,  nullptr, 0 },
    { "Custom Zoom...", nullptr, kCmdCustomZoom, false, nullptr, 0 },
};

constexpr MenuItemDef kViewItems[] = {
    { "Size",        nullptr, 0,              false, kSizeItems, std::size(kSizeItems) },
    { "Zoom",        nullptr, 0,              false, kZoomItems, std::size(kZoomItems) },
    { nullptr,       nullptr, 0,              true,  nullptr,    0 },
    { "Full Screen", "F11",   kCmdFullscreen, false, nullptr,    0 },
};

constexpr MenuItemDef kSoundVolItems[] = {
    { "Increase (+10%)", "+",     kCmdSoundVolUp,     false, nullptr, 0 },
    { "Decrease (-10%)", "-",     kCmdSoundVolDown,   false, nullptr, 0 },
    { nullptr,           nullptr, 0,                  true,  nullptr, 0 },
    { "100%",            nullptr, kCmdSoundPreset100, false, nullptr, 0 },
    { "75%",             nullptr, kCmdSoundPreset75,  false, nullptr, 0 },
    { "50%",             nullptr, kCmdSoundPreset50,  false, nullptr, 0 },
    { "25%",             nullptr, kCmdSoundPreset25,  false, nullptr, 0 },
    { "0%",              nullptr, kCmdSoundPreset0,   false, nullptr, 0 },
};

constexpr MenuItemDef kMusicVolItems[] = {
    { "Increase (+10%)", "Shift++", kCmdMusicVolUp,     false, nullptr, 0 },
    { "Decrease (-10%)", "Shift+-", kCmdMusicVolDown,   false, nullptr, 0 },
    { nullptr,           nullptr,   0,                  true,  nullptr, 0 },
    { "100%",            nullptr,   kCmdMusicPreset100, false, nullptr, 0 },
    { "75%",             nullptr,   kCmdMusicPreset75,  false, nullptr, 0 },
    { "50%",             nullptr,   kCmdMusicPreset50,  false, nullptr, 0 },
    { "25%",             nullptr,   kCmdMusicPreset25,  false, nullptr, 0 },
    { "0%",              nullptr,   kCmdMusicPreset0,   false, nullptr, 0 },
};

constexpr MenuItemDef kAudioItems[] = {
    { "Sound Volume", nullptr, 0,             false, kSoundVolItems, std::size(kSoundVolItems) },
    { "Mute Sound",   "F10",   kCmdSoundMute, false, nullptr,        0 },
    { nullptr,        nullptr, 0,             true,  nullptr,        0 },
    { "Music Volume", nullptr, 0,             false, kMusicVolItems, std::size(kMusicVolItems) },
    { "Mute Music",   "F9",    kCmdMusicMute, false, nullptr,        0 },
};

constexpr MenuItemDef kCheatsItems[] = {
    { "Invulnerability",               "Alt+Shift+I", kCmdCheatInvuln,  false, nullptr, 0 },
    { nullptr,                         nullptr,       0,                true,  nullptr, 0 },
    { "Apply All Campaign Cheats",     "Alt+Shift+1", kCmdCheatAll,     false, nullptr, 0 },
    { "Play Any Mission",              "Alt+Shift+2", kCmdCheatMission, false, nullptr, 0 },
    { "Add Max Funds ($100M)",         "Alt+Shift+3", kCmdCheatFunds,   false, nullptr, 0 },
    { "Unlock All Weapons & Upgrades", "Alt+Shift+4", kCmdCheatUnlock,  false, nullptr, 0 },
    { "Equip All V3 Upgrades",         "Alt+Shift+5", kCmdCheatV3,      false, nullptr, 0 },
    { "Equip Top Weapons & Items",     "Alt+Shift+6", kCmdCheatWeapons, false, nullptr, 0 },
};

constexpr MenuItemDef kDebugItems[] = {
    { "Show Tile Coordinates",      "Alt+C", kCmdShowCoords,   false, nullptr,      0 },
    { "Show Agent Paths",           "Alt+P", kCmdShowPaths,    false, nullptr,      0 },
    { "Show Stats",                 "Alt+S", kCmdShowStats,    false, nullptr,      0 },
    { "Allow Panning While Paused", "Alt+O", kCmdPausePanning, false, nullptr,      0 },
    { nullptr,                      nullptr, 0,                true,  nullptr,      0 },
    { "Cheats",                     nullptr, 0,                false, kCheatsItems, std::size(kCheatsItems) },
};

constexpr MenuItemDef kHelpItems[] = {
    { "About", "Alt+H", kCmdAbout, false, nullptr, 0 },
};

constexpr TopMenuDef kTopMenus[] = {
    { "File",  kFileItems,  std::size(kFileItems) },
    { "View",  kViewItems,  std::size(kViewItems) },
    { "Audio", kAudioItems, std::size(kAudioItems) },
    { "Debug", kDebugItems, std::size(kDebugItems) },
    { "Help",  kHelpItems,  std::size(kHelpItems) },
};

struct ResolvedItemState {
    bool enabled = true;
    bool checked = false;
    bool isRadio = false;
};

int selectedScaleCmd(const LinuxMenuState &state) {
    for (int s = 1; s <= 4; ++s) {
        if (state.gameWidth == kScreenWidth * s && state.gameHeight == kScreenHeight * s) {
            return 2000 + s;
        }
    }
    return kCmdCustomSize;
}

int selectedZoomCmd(const LinuxMenuState &state) {
    if (std::abs(state.mapZoom - 0.5) < 0.01) return kCmdZoom05;
    if (std::abs(state.mapZoom - 1.0) < 0.01) return kCmdZoom10;
    if (std::abs(state.mapZoom - 1.5) < 0.01) return kCmdZoom15;
    if (std::abs(state.mapZoom - 2.0) < 0.01) return kCmdZoom20;
    return kCmdCustomZoom;
}

ResolvedItemState resolveItemState(const MenuItemDef &def, const LinuxMenuState &state) {
    ResolvedItemState out;
    if (def.isSeparator || def.subItems) {
        return out;
    }

    const int id = def.commandId;
    if (id >= kCmdScale1 && id <= kCmdScale4) {
        const int scale = id - 2000;
        out.enabled = state.scaleAllowed[scale];
        out.checked = (selectedScaleCmd(state) == id);
        out.isRadio = true;
    } else if (id == kCmdCustomSize) {
        out.checked = (selectedScaleCmd(state) == kCmdCustomSize);
        out.isRadio = true;
    } else if (id == kCmdZoom05 || (id >= kCmdZoom10 && id <= kCmdCustomZoom)) {
        out.checked = (selectedZoomCmd(state) == id);
        out.isRadio = true;
    } else if (id == kCmdFullscreen) {
        out.checked = state.isFullscreen;
    } else if (id == kCmdShowCoords) {
        out.checked = state.showCoords;
    } else if (id == kCmdShowPaths) {
        out.checked = state.showPaths;
    } else if (id == kCmdShowStats) {
        out.checked = state.showStats;
    } else if (id == kCmdPausePanning) {
        out.checked = state.allowPausePanning;
    } else if (id == kCmdCheatInvuln) {
        out.checked = state.invulnerability;
    } else if (id == kCmdSoundVolUp || id == kCmdSoundVolDown || id == kCmdSoundMute ||
               (id >= kCmdSoundPreset0 && id <= kCmdSoundPreset100)) {
        out.enabled = state.soundEnabled;
        if (state.soundEnabled) {
            if (id == kCmdSoundMute) {
                out.checked = state.soundMuted;
            } else if (id >= kCmdSoundPreset0 && id <= kCmdSoundPreset100) {
                const int pct = (id - kCmdSoundPreset0) * 25;
                out.checked = !state.soundMuted && (state.soundVolPct == pct);
                out.isRadio = true;
            }
        }
    } else if (id == kCmdMusicVolUp || id == kCmdMusicVolDown || id == kCmdMusicMute ||
               (id >= kCmdMusicPreset0 && id <= kCmdMusicPreset100)) {
        out.enabled = state.musicEnabled;
        if (state.musicEnabled) {
            if (id == kCmdMusicMute) {
                out.checked = state.musicMuted;
            } else if (id >= kCmdMusicPreset0 && id <= kCmdMusicPreset100) {
                const int pct = (id - kCmdMusicPreset0) * 25;
                out.checked = !state.musicMuted && (state.musicVolPct == pct);
                out.isRadio = true;
            }
        }
    }
    return out;
}

bool pointInRect(float x, float y, const SDL_FRect &r) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

void setColor(SDL_Renderer *renderer, SDL_Color c) {
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
}

void fillRect(SDL_Renderer *renderer, const SDL_FRect &r, SDL_Color c) {
    setColor(renderer, c);
    SDL_RenderFillRect(renderer, &r);
}

void strokeRect(SDL_Renderer *renderer, const SDL_FRect &r, SDL_Color c) {
    setColor(renderer, c);
    SDL_RenderRect(renderer, &r);
}

void drawText(SDL_Renderer *renderer, float x, float y, const char *text, SDL_Color c) {
    if (!text || !*text) return;
    setColor(renderer, c);
    SDL_RenderDebugText(renderer, std::floor(x), std::floor(y), text);
}

void drawCheckmark(SDL_Renderer *renderer, float x, float y, SDL_Color c) {
    setColor(renderer, c);
    const float px = std::floor(x);
    const float py = std::floor(y);
    SDL_RenderLine(renderer, px, py + 4.0f, px + 3.0f, py + 7.0f);
    SDL_RenderLine(renderer, px + 3.0f, py + 7.0f, px + 8.0f, py + 1.0f);
    SDL_RenderLine(renderer, px, py + 5.0f, px + 3.0f, py + 8.0f);
    SDL_RenderLine(renderer, px + 3.0f, py + 8.0f, px + 8.0f, py + 2.0f);
}

void drawRadioDot(SDL_Renderer *renderer, float cx, float cy, SDL_Color c) {
    SDL_FRect dot { std::floor(cx) - 2.0f, std::floor(cy) - 2.0f, 5.0f, 5.0f };
    fillRect(renderer, dot, c);
}

void drawSubmenuArrow(SDL_Renderer *renderer, float x, float cy, SDL_Color c) {
    setColor(renderer, c);
    const float bx = std::floor(x);
    const float by = std::floor(cy);
    for (int i = 0; i < 4; ++i) {
        const float px = bx + static_cast<float>(i);
        SDL_RenderLine(renderer, px, by - static_cast<float>(3 - i), px, by + static_cast<float>(3 - i));
    }
}

float computePopupWidth(const MenuItemDef *items, size_t count) {
    float maxLabelW = 0.0f;
    float maxShortcutW = 0.0f;
    bool hasShortcut = false;
    bool hasSub = false;
    for (size_t i = 0; i < count; ++i) {
        const MenuItemDef &it = items[i];
        if (it.isSeparator) continue;
        maxLabelW = std::max(maxLabelW, static_cast<float>(std::strlen(it.label) * kCharW));
        if (it.shortcut) {
            hasShortcut = true;
            maxShortcutW = std::max(maxShortcutW, static_cast<float>(std::strlen(it.shortcut) * kCharW));
        }
        if (it.subItems) {
            hasSub = true;
        }
    }
    float w = kPopupCheckColW + maxLabelW + kPopupRightColW;
    if (hasShortcut) {
        w += kPopupShortcutGap + maxShortcutW;
    } else if (!hasSub) {
        w += 6.0f;
    }
    return w;
}

float computePopupHeight(const MenuItemDef *items, size_t count) {
    float h = kPopupPadY * 2.0f;
    for (size_t i = 0; i < count; ++i) {
        h += items[i].isSeparator
            ? static_cast<float>(LinuxMenuBar::kSeparatorHeight)
            : static_cast<float>(LinuxMenuBar::kItemHeight);
    }
    return h;
}

SDL_FRect computeItemRectInPanel(const SDL_FRect &panel, const MenuItemDef *items, size_t itemIndex) {
    float y = panel.y + kPopupPadY;
    for (size_t i = 0; i < itemIndex; ++i) {
        y += items[i].isSeparator
            ? static_cast<float>(LinuxMenuBar::kSeparatorHeight)
            : static_cast<float>(LinuxMenuBar::kItemHeight);
    }
    const float h = items[itemIndex].isSeparator
        ? static_cast<float>(LinuxMenuBar::kSeparatorHeight)
        : static_cast<float>(LinuxMenuBar::kItemHeight);
    return { panel.x + 2.0f, y, panel.w - 4.0f, h };
}

void drawPopup(SDL_Renderer *renderer, const SDL_FRect &panel, const MenuItemDef *items, size_t count,
               int hoverIndex, int openSubIndex, const LinuxMenuState &state) {
    fillRect(renderer, panel, kColPopupBg);
    strokeRect(renderer, panel, kColBorder);

    for (size_t i = 0; i < count; ++i) {
        const MenuItemDef &def = items[i];
        const SDL_FRect r = computeItemRectInPanel(panel, items, i);
        if (def.isSeparator) {
            const float sy = std::floor(r.y + r.h * 0.5f);
            setColor(renderer, kColSeparator);
            SDL_RenderLine(renderer, panel.x + 8.0f, sy, panel.x + panel.w - 8.0f, sy);
            continue;
        }

        const ResolvedItemState st = resolveItemState(def, state);
        const bool isHighlighted = (static_cast<int>(i) == hoverIndex) || (static_cast<int>(i) == openSubIndex);
        if (isHighlighted && st.enabled) {
            fillRect(renderer, r, kColHover);
        }

        const SDL_Color textCol = st.enabled ? kColText : kColTextDisabled;
        const SDL_Color markCol = st.enabled ? kColAccentCyan : kColTextDisabled;
        const SDL_Color scCol = st.enabled ? (isHighlighted ? kColText : kColTextMuted) : kColTextDisabled;

        if (st.checked) {
            if (st.isRadio) {
                drawRadioDot(renderer, r.x + 9.0f, r.y + r.h * 0.5f, markCol);
            } else {
                drawCheckmark(renderer, r.x + 5.0f, r.y + (r.h - 9.0f) * 0.5f, markCol);
            }
        }

        const float ty = r.y + (r.h - static_cast<float>(kCharH)) * 0.5f;
        drawText(renderer, r.x + kPopupCheckColW - 2.0f, ty, def.label, textCol);

        if (def.subItems) {
            drawSubmenuArrow(renderer, r.x + r.w - 11.0f, r.y + r.h * 0.5f, textCol);
        } else if (def.shortcut) {
            const float sw = static_cast<float>(std::strlen(def.shortcut) * kCharW);
            drawText(renderer, r.x + r.w - sw - 8.0f, ty, def.shortcut, scCol);
        }
    }
}

void syncHiDpiScale(SDL_Window *window, SDL_Renderer *renderer, int &winW, int &winH) {
    winW = kScreenWidth;
    winH = kScreenHeight + LinuxMenuBar::kBarHeight;
    if (window) {
        SDL_GetWindowSize(window, &winW, &winH);
    }
    if (winW < 1) winW = 1;
    if (winH < 1) winH = 1;
    int outW = winW;
    int outH = winH;
    if (renderer) {
        SDL_GetRenderOutputSize(renderer, &outW, &outH);
        const float sx = static_cast<float>(outW) / static_cast<float>(winW);
        const float sy = static_cast<float>(outH) / static_cast<float>(winH);
        SDL_SetRenderScale(renderer, sx > 0.0f ? sx : 1.0f, sy > 0.0f ? sy : 1.0f);
    }
}

// ---------- Modal Dialog Helpers ----------

class ScopedSystemCursor {
public:
    ScopedSystemCursor() : wasVisible_(SDL_CursorVisible()) { SDL_ShowCursor(); }
    ~ScopedSystemCursor() { if (!wasVisible_) SDL_HideCursor(); }
    ScopedSystemCursor(const ScopedSystemCursor &) = delete;
    ScopedSystemCursor &operator=(const ScopedSystemCursor &) = delete;
private:
    bool wasVisible_;
};

class ScopedTextInput {
public:
    explicit ScopedTextInput(SDL_Window *window) : window_(window) {
        if (window_) SDL_StartTextInput(window_);
    }
    ~ScopedTextInput() {
        if (window_) SDL_StopTextInput(window_);
    }
    ScopedTextInput(const ScopedTextInput &) = delete;
    ScopedTextInput &operator=(const ScopedTextInput &) = delete;
private:
    SDL_Window *window_;
};

struct TextField {
    std::string text;
    size_t cursor = 0;
    size_t scroll = 0;
    bool numericOnly = false;
    bool allowDecimal = false;
    size_t maxLen = 512;

    void setText(const std::string &t) {
        text = t;
        cursor = text.size();
        scroll = 0;
    }

    void insert(const char *utf8) {
        if (!utf8) return;
        for (const char *p = utf8; *p; ++p) {
            const unsigned char ch = static_cast<unsigned char>(*p);
            if (ch < 32 || ch == 127) continue;
            if (numericOnly) {
                const bool isDigit = (ch >= '0' && ch <= '9');
                const bool isDot = (allowDecimal && ch == '.' && text.find('.') == std::string::npos);
                if (!isDigit && !isDot) continue;
            }
            if (text.size() >= maxLen) break;
            text.insert(cursor, 1, static_cast<char>(ch));
            ++cursor;
        }
    }

    bool handleKey(const SDL_KeyboardEvent &key) {
        const bool ctrl = (key.mod & SDL_KMOD_CTRL) != 0;
        if (ctrl && key.key == SDLK_A) {
            text.clear();
            cursor = 0;
            scroll = 0;
            return true;
        }
        if (ctrl && key.key == SDLK_V) {
            if (char *clip = SDL_GetClipboardText()) {
                insert(clip);
                SDL_free(clip);
            }
            return true;
        }
        switch (key.key) {
        case SDLK_BACKSPACE:
            if (cursor > 0) {
                text.erase(cursor - 1, 1);
                --cursor;
            }
            return true;
        case SDLK_DELETE:
            if (cursor < text.size()) {
                text.erase(cursor, 1);
            }
            return true;
        case SDLK_LEFT:
            if (cursor > 0) --cursor;
            return true;
        case SDLK_RIGHT:
            if (cursor < text.size()) ++cursor;
            return true;
        case SDLK_HOME:
            cursor = 0;
            return true;
        case SDLK_END:
            cursor = text.size();
            return true;
        default:
            return false;
        }
    }

    void draw(SDL_Renderer *renderer, const SDL_FRect &rect, bool focused, uint64_t nowMs) {
        fillRect(renderer, rect, kColInputBg);
        strokeRect(renderer, rect, focused ? kColAccentCyan : kColBorder);

        const float padX = 6.0f;
        const size_t maxChars = std::max<size_t>(1, static_cast<size_t>((rect.w - padX * 2.0f) / static_cast<float>(kCharW)));
        if (cursor < scroll) {
            scroll = cursor;
        } else if (cursor > scroll + maxChars) {
            scroll = cursor - maxChars;
        }
        if (scroll > text.size()) scroll = text.size();
        const std::string visible = text.substr(scroll, maxChars);

        const float ty = rect.y + (rect.h - static_cast<float>(kCharH)) * 0.5f;
        drawText(renderer, rect.x + padX, ty, visible.c_str(), kColText);

        if (focused && ((nowMs / 500) % 2 == 0)) {
            const float cx = rect.x + padX + static_cast<float>(cursor - scroll) * static_cast<float>(kCharW);
            setColor(renderer, kColAccentCyan);
            SDL_RenderLine(renderer, cx, rect.y + 4.0f, cx, rect.y + rect.h - 4.0f);
        }
    }
};

void drawButton(SDL_Renderer *renderer, const SDL_FRect &rect, const char *label,
                bool hovered, bool pressed, bool enabled, bool primary) {
    SDL_Color bg = kColBtnBg;
    SDL_Color border = primary ? kColAccentCyan : kColBorder;
    SDL_Color fg = kColText;
    if (!enabled) {
        bg = { 0x1E, 0x20, 0x24, 0xFF };
        border = { 0x2E, 0x32, 0x38, 0xFF };
        fg = kColTextDisabled;
    } else if (pressed) {
        bg = kColBtnPressed;
        border = kColAccentCyan;
    } else if (hovered) {
        bg = kColBtnHover;
        border = kColAccentCyan;
    }
    fillRect(renderer, rect, bg);
    strokeRect(renderer, rect, border);
    const float lw = static_cast<float>(std::strlen(label) * kCharW);
    drawText(renderer,
             rect.x + (rect.w - lw) * 0.5f,
             rect.y + (rect.h - static_cast<float>(kCharH)) * 0.5f,
             label, fg);
}

void drawWrappedText(SDL_Renderer *renderer, float x, float y, float maxW, float lineH,
                     const std::string &text, SDL_Color color) {
    const size_t maxChars = std::max<size_t>(1, static_cast<size_t>(maxW / static_cast<float>(kCharW)));
    float curY = y;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find('\n', pos);
        const bool hasNl = (nl != std::string::npos);
        const std::string para = hasNl ? text.substr(pos, nl - pos) : text.substr(pos);
        if (para.empty()) {
            curY += lineH;
        } else {
            size_t lp = 0;
            while (lp < para.size()) {
                size_t take = std::min(maxChars, para.size() - lp);
                if (lp + take < para.size()) {
                    const size_t sp = para.rfind(' ', lp + take);
                    if (sp != std::string::npos && sp > lp) {
                        take = sp - lp;
                    }
                }
                std::string line = para.substr(lp, take);
                drawText(renderer, x, curY, line.c_str(), color);
                curY += lineH;
                lp += take;
                while (lp < para.size() && para[lp] == ' ') ++lp;
            }
        }
        if (!hasNl) break;
        pos = nl + 1;
    }
}

void drawModalBegin(SDL_Renderer *renderer, SDL_Window *window,
                    const LinuxBackdropRenderer &drawBackdrop,
                    int &winW, int &winH) {
    SDL_SetRenderTarget(renderer, nullptr);
    if (drawBackdrop) {
        SDL_GetWindowSize(window, &winW, &winH);
        drawBackdrop(winW, winH);
    } else {
        syncHiDpiScale(window, renderer, winW, winH);
        setColor(renderer, { 0, 0, 0, 255 });
        SDL_RenderClear(renderer);
    }
    syncHiDpiScale(window, renderer, winW, winH);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    fillRect(renderer, { 0.0f, 0.0f, static_cast<float>(winW), static_cast<float>(winH) }, kColScrim);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

void drawCardFrame(SDL_Renderer *renderer, const SDL_FRect &card, const char *title) {
    fillRect(renderer, card, kColCardBg);
    strokeRect(renderer, card, kColBorder);
    // Title bar accent stripe
    SDL_FRect header { card.x + 1.0f, card.y + 1.0f, card.w - 2.0f, 26.0f };
    fillRect(renderer, header, { 0x15, 0x18, 0x1D, 0xFF });
    setColor(renderer, kColAccentCyan);
    SDL_RenderLine(renderer, card.x + 1.0f, card.y + 27.0f, card.x + card.w - 1.0f, card.y + 27.0f);
    drawText(renderer, card.x + 12.0f, card.y + 10.0f, title, kColAccentCyan);
}

void pushQuitBack(const SDL_Event &quitEvt) {
    SDL_Event copy = quitEvt;
    SDL_PushEvent(&copy);
}

struct FolderPickState {
    bool finished = false;
    bool failed = false;
    std::string path;
    std::string error;
    std::atomic<bool> done{false};
};

void SDLCALL onSettingsFolderPicked(void *userdata, const char *const *filelist, int) {
    std::unique_ptr<std::shared_ptr<FolderPickState>> holder(
        static_cast<std::shared_ptr<FolderPickState> *>(userdata));
    FolderPickState &st = **holder;
    if (!filelist) {
        st.failed = true;
        st.error = SDL_GetError();
    } else if (*filelist) {
        st.path = *filelist;
    }
    st.done.store(true, std::memory_order_release);
}

bool pathsDiffer(const std::string &a, const std::string &b) {
    std::error_code ec;
    if (fs::equivalent(a, b, ec) && !ec) {
        return false;
    }
    return a != b;
}

std::string buildValidationSummary(const DataValidationResult &val) {
    if (!val.bundledDataValid) {
        return "Bundled ReSyndicated data folder is missing or incomplete.";
    }
    if (val.isValid) {
        return "Valid Syndicate DATA folder (" + std::to_string(val.missionCount) + " missions found).";
    }
    std::string msg = "Missing required files:";
    int shown = 0;
    for (const auto &chk : val.originalChecks) {
        if (!chk.isPresent) {
            msg += (shown == 0 ? " " : ", ") + chk.filename;
            ++shown;
            if (shown >= 5) {
                if (val.missingCount > shown) {
                    msg += " (+" + std::to_string(val.missingCount - shown) + " more)";
                }
                break;
            }
        }
    }
    return msg;
}

} // namespace

SDL_FRect computeLinuxGameRect(int winW, int winH, int barHeight) {
    const float availW = static_cast<float>(std::max(1, winW));
    const float availY = static_cast<float>(std::max(0, barHeight));
    const float availH = static_cast<float>(std::max(1, winH - std::max(0, barHeight)));

    const float targetAspect = static_cast<float>(kScreenWidth) / static_cast<float>(kScreenHeight);
    const float availAspect = availW / availH;

    float dstW = availW;
    float dstH = availH;
    if (availAspect > targetAspect) {
        dstH = availH;
        dstW = dstH * targetAspect;
    } else {
        dstW = availW;
        dstH = dstW / targetAspect;
    }
    const float dstX = (availW - dstW) * 0.5f;
    const float dstY = availY + (availH - dstH) * 0.5f;
    return { dstX, dstY, dstW, dstH };
}

bool windowToLinuxGameCoords(float wx, float wy, int winW, int winH, int barHeight, float &gx, float &gy) {
    if (wy < static_cast<float>(barHeight)) {
        return false;
    }
    const SDL_FRect gameRect = computeLinuxGameRect(winW, winH, barHeight);
    if (gameRect.w <= 0.0f || gameRect.h <= 0.0f) {
        return false;
    }
    gx = (wx - gameRect.x) * (static_cast<float>(kScreenWidth) / gameRect.w);
    gy = (wy - gameRect.y) * (static_cast<float>(kScreenHeight) / gameRect.h);
    return true;
}

int LinuxMenuBar::topMenuCount() const {
    return static_cast<int>(std::size(kTopMenus));
}

SDL_FRect LinuxMenuBar::headerRect(int topIndex) const {
    if (topIndex < 0 || topIndex >= topMenuCount()) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    float x = 4.0f;
    for (int i = 0; i <= topIndex; ++i) {
        const float w = static_cast<float>(std::strlen(kTopMenus[i].title) * kCharW) + kHeaderPadX * 2.0f;
        if (i == topIndex) {
            return { x, 0.0f, w, static_cast<float>(kBarHeight) };
        }
        x += w + 2.0f;
    }
    return { 0.0f, 0.0f, 0.0f, 0.0f };
}

SDL_FRect LinuxMenuBar::dropdownRect(int topIndex, int winW, int winH) const {
    if (topIndex < 0 || topIndex >= topMenuCount()) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    const SDL_FRect hr = headerRect(topIndex);
    const float w = computePopupWidth(kTopMenus[topIndex].items, kTopMenus[topIndex].itemCount);
    const float h = computePopupHeight(kTopMenus[topIndex].items, kTopMenus[topIndex].itemCount);
    float x = hr.x;
    float y = static_cast<float>(kBarHeight);
    if (x + w > static_cast<float>(winW)) {
        x = std::max(0.0f, static_cast<float>(winW) - w);
    }
    if (y + h > static_cast<float>(winH)) {
        y = std::max(static_cast<float>(kBarHeight), static_cast<float>(winH) - h);
    }
    return { x, y, w, h };
}

SDL_FRect LinuxMenuBar::dropdownItemRect(int topIndex, int itemIndex, int winW, int winH) const {
    if (topIndex < 0 || topIndex >= topMenuCount()) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    const TopMenuDef &top = kTopMenus[topIndex];
    if (itemIndex < 0 || static_cast<size_t>(itemIndex) >= top.itemCount) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    return computeItemRectInPanel(dropdownRect(topIndex, winW, winH), top.items, static_cast<size_t>(itemIndex));
}

SDL_FRect LinuxMenuBar::submenuRect(int topIndex, int parentItemIndex, int winW, int winH) const {
    if (topIndex < 0 || topIndex >= topMenuCount()) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    const TopMenuDef &top = kTopMenus[topIndex];
    if (parentItemIndex < 0 || static_cast<size_t>(parentItemIndex) >= top.itemCount) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    const MenuItemDef &parent = top.items[parentItemIndex];
    if (!parent.subItems || parent.subCount == 0) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    const SDL_FRect parentPanel = dropdownRect(topIndex, winW, winH);
    const SDL_FRect parentRow = computeItemRectInPanel(parentPanel, top.items, static_cast<size_t>(parentItemIndex));
    const float w = computePopupWidth(parent.subItems, parent.subCount);
    const float h = computePopupHeight(parent.subItems, parent.subCount);

    float x = parentPanel.x + parentPanel.w - 2.0f;
    if (x + w > static_cast<float>(winW)) {
        // Flip to the left side of the parent popup (e.g. at 1x 640x424).
        x = parentPanel.x - w + 2.0f;
        if (x < 0.0f) {
            x = std::max(0.0f, static_cast<float>(winW) - w);
        }
    }
    float y = parentRow.y - kPopupPadY;
    if (y + h > static_cast<float>(winH)) {
        y = std::max(static_cast<float>(kBarHeight), static_cast<float>(winH) - h);
    }
    return { x, y, w, h };
}

SDL_FRect LinuxMenuBar::submenuItemRect(int topIndex, int parentItemIndex, int subItemIndex, int winW, int winH) const {
    if (topIndex < 0 || topIndex >= topMenuCount()) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    const TopMenuDef &top = kTopMenus[topIndex];
    if (parentItemIndex < 0 || static_cast<size_t>(parentItemIndex) >= top.itemCount) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    const MenuItemDef &parent = top.items[parentItemIndex];
    if (!parent.subItems || subItemIndex < 0 || static_cast<size_t>(subItemIndex) >= parent.subCount) {
        return { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    return computeItemRectInPanel(submenuRect(topIndex, parentItemIndex, winW, winH),
                                  parent.subItems, static_cast<size_t>(subItemIndex));
}

void LinuxMenuBar::close() {
    openTop_ = -1;
    hoverItem_ = -1;
    openSubParent_ = -1;
    hoverSubItem_ = -1;
}

int LinuxMenuBar::hitTestHeader(float x, float y) const {
    if (y < 0.0f || y >= static_cast<float>(kBarHeight)) {
        return -1;
    }
    for (int i = 0; i < topMenuCount(); ++i) {
        if (pointInRect(x, y, headerRect(i))) {
            return i;
        }
    }
    return -1;
}

int LinuxMenuBar::hitTestItem(const SDL_FRect &panelRect, int topIndex, int parentItemIndex, float x, float y) const {
    if (!pointInRect(x, y, panelRect)) {
        return -1;
    }
    const TopMenuDef &top = kTopMenus[topIndex];
    const MenuItemDef *items = top.items;
    size_t count = top.itemCount;
    if (parentItemIndex >= 0) {
        items = top.items[parentItemIndex].subItems;
        count = top.items[parentItemIndex].subCount;
    }
    for (size_t i = 0; i < count; ++i) {
        if (items[i].isSeparator) continue;
        if (pointInRect(x, y, computeItemRectInPanel(panelRect, items, i))) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool LinuxMenuBar::handleEvent(const SDL_Event &evt, int winW, int winH,
                               const LinuxMenuState &state, int &outCommand) {
    outCommand = 0;

    switch (evt.type) {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        close();
        pointerInBar_ = false;
        hoverTop_ = -1;
        swallowNextMouseUp_ = false;
        return false;

    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        pointerInBar_ = false;
        hoverTop_ = -1;
        return false;

    case SDL_EVENT_MOUSE_MOTION: {
        const float x = evt.motion.x;
        const float y = evt.motion.y;
        pointerInBar_ = (y >= 0.0f && y < static_cast<float>(kBarHeight));
        const int hdr = hitTestHeader(x, y);
        hoverTop_ = hdr;

        if (!isOpen()) {
            return pointerInBar_;
        }

        if (hdr >= 0 && hdr != openTop_) {
            openTop_ = hdr;
            hoverItem_ = -1;
            openSubParent_ = -1;
            hoverSubItem_ = -1;
            return true;
        }

        if (openSubParent_ >= 0) {
            const SDL_FRect subRect = submenuRect(openTop_, openSubParent_, winW, winH);
            const int subHit = hitTestItem(subRect, openTop_, openSubParent_, x, y);
            if (pointInRect(x, y, subRect)) {
                hoverSubItem_ = subHit;
                hoverItem_ = openSubParent_;
                return true;
            }
            hoverSubItem_ = -1;
        }

        const SDL_FRect dropRect = dropdownRect(openTop_, winW, winH);
        const int itemHit = hitTestItem(dropRect, openTop_, -1, x, y);
        hoverItem_ = itemHit;
        if (itemHit >= 0 && kTopMenus[openTop_].items[itemHit].subItems) {
            openSubParent_ = itemHit;
        } else if (pointInRect(x, y, dropRect)) {
            openSubParent_ = -1;
            hoverSubItem_ = -1;
        }
        return true;
    }

    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        const float x = evt.button.x;
        const float y = evt.button.y;
        const bool inBar = (y >= 0.0f && y < static_cast<float>(kBarHeight));
        pointerInBar_ = inBar;

        if (evt.button.button != SDL_BUTTON_LEFT) {
            if (isOpen()) {
                close();
                swallowNextMouseUp_ = true;
                return true;
            }
            return inBar;
        }

        const int hdr = hitTestHeader(x, y);
        if (hdr >= 0) {
            if (openTop_ == hdr) {
                close();
            } else {
                openTop_ = hdr;
                hoverItem_ = -1;
                openSubParent_ = -1;
                hoverSubItem_ = -1;
            }
            swallowNextMouseUp_ = true;
            return true;
        }

        if (isOpen()) {
            if (openSubParent_ >= 0) {
                const SDL_FRect subRect = submenuRect(openTop_, openSubParent_, winW, winH);
                if (pointInRect(x, y, subRect)) {
                    const int subHit = hitTestItem(subRect, openTop_, openSubParent_, x, y);
                    if (subHit >= 0) {
                        const MenuItemDef &def = kTopMenus[openTop_].items[openSubParent_].subItems[subHit];
                        if (resolveItemState(def, state).enabled && def.commandId > 0) {
                            outCommand = def.commandId;
                            close();
                        }
                    }
                    swallowNextMouseUp_ = true;
                    return true;
                }
            }

            const SDL_FRect dropRect = dropdownRect(openTop_, winW, winH);
            if (pointInRect(x, y, dropRect)) {
                const int itemHit = hitTestItem(dropRect, openTop_, -1, x, y);
                if (itemHit >= 0) {
                    const MenuItemDef &def = kTopMenus[openTop_].items[itemHit];
                    if (def.subItems) {
                        openSubParent_ = itemHit;
                        hoverSubItem_ = -1;
                    } else if (resolveItemState(def, state).enabled && def.commandId > 0) {
                        outCommand = def.commandId;
                        close();
                    }
                }
                swallowNextMouseUp_ = true;
                return true;
            }

            close();
            swallowNextMouseUp_ = true;
            return true;
        }

        if (inBar) {
            swallowNextMouseUp_ = true;
            return true;
        }
        return false;
    }

    case SDL_EVENT_MOUSE_BUTTON_UP: {
        const bool inBar = (evt.button.y >= 0.0f && evt.button.y < static_cast<float>(kBarHeight));
        if (swallowNextMouseUp_) {
            swallowNextMouseUp_ = false;
            return true;
        }
        return isOpen() || inBar;
    }

    case SDL_EVENT_KEY_DOWN: {
        if (!isOpen()) {
            return false;
        }
        if (evt.key.key == SDLK_ESCAPE) {
            close();
            return true;
        }
        if (evt.key.key == SDLK_LEFT) {
            openTop_ = (openTop_ + topMenuCount() - 1) % topMenuCount();
            hoverItem_ = -1;
            openSubParent_ = -1;
            hoverSubItem_ = -1;
            return true;
        }
        if (evt.key.key == SDLK_RIGHT) {
            openTop_ = (openTop_ + 1) % topMenuCount();
            hoverItem_ = -1;
            openSubParent_ = -1;
            hoverSubItem_ = -1;
            return true;
        }
        return false;
    }

    default:
        return false;
    }
}

void LinuxMenuBar::render(SDL_Renderer *renderer, int winW, int winH, const LinuxMenuState &state) const {
    if (!renderer) return;

    const SDL_FRect barRect { 0.0f, 0.0f, static_cast<float>(winW), static_cast<float>(kBarHeight) };
    fillRect(renderer, barRect, kColBarBg);
    setColor(renderer, kColBorder);
    SDL_RenderLine(renderer, 0.0f, static_cast<float>(kBarHeight - 1),
                   static_cast<float>(winW), static_cast<float>(kBarHeight - 1));

    for (int i = 0; i < topMenuCount(); ++i) {
        const SDL_FRect hr = headerRect(i);
        const bool active = (i == openTop_);
        const bool hovered = (i == hoverTop_);
        if (active || hovered) {
            fillRect(renderer, { hr.x, 1.0f, hr.w, static_cast<float>(kBarHeight - 2) },
                     active ? kColHover : kColBtnHover);
        }
        const float ty = std::floor(static_cast<float>(kBarHeight - kCharH) * 0.5f);
        drawText(renderer, hr.x + kHeaderPadX, ty, kTopMenus[i].title,
                 active ? kColAccentCyan : kColText);
    }

    if (openTop_ < 0 || openTop_ >= topMenuCount()) {
        return;
    }

    const TopMenuDef &top = kTopMenus[openTop_];
    const SDL_FRect dropRect = dropdownRect(openTop_, winW, winH);
    drawPopup(renderer, dropRect, top.items, top.itemCount, hoverItem_, openSubParent_, state);

    if (openSubParent_ >= 0 && static_cast<size_t>(openSubParent_) < top.itemCount) {
        const MenuItemDef &parent = top.items[openSubParent_];
        if (parent.subItems && parent.subCount > 0) {
            const SDL_FRect subRect = submenuRect(openTop_, openSubParent_, winW, winH);
            drawPopup(renderer, subRect, parent.subItems, parent.subCount, hoverSubItem_, -1, state);
        }
    }
}

bool runLinuxCustomSizeDialog(SDL_Window *window, SDL_Renderer *renderer,
                              const LinuxBackdropRenderer &drawBackdrop,
                              int &ioW, int &ioH, int minW, int minH, int maxW, int maxH) {
    if (!window || !renderer) return false;
    ScopedSystemCursor cursor;
    ScopedTextInput textInput(window);

    TextField widthField;
    widthField.numericOnly = true;
    widthField.maxLen = 5;
    widthField.setText(std::to_string(ioW));

    TextField heightField;
    heightField.numericOnly = true;
    heightField.maxLen = 5;
    heightField.setText(std::to_string(ioH));

    int focusIdx = 0;
    bool accepted = false;
    bool done = false;
    float mx = -1.0f, my = -1.0f;
    int pressedBtn = -1;

    while (!done) {
        int winW = kScreenWidth;
        int winH = kScreenHeight + LinuxMenuBar::kBarHeight;
        SDL_GetWindowSize(window, &winW, &winH);
        const float cardW = 360.0f;
        const float cardH = 190.0f;
        const SDL_FRect card {
            std::floor((static_cast<float>(winW) - cardW) * 0.5f),
            std::floor((static_cast<float>(winH) - cardH) * 0.5f),
            cardW, cardH
        };
        const SDL_FRect wRect { card.x + 120.0f, card.y + 62.0f, 180.0f, 24.0f };
        const SDL_FRect hRect { card.x + 120.0f, card.y + 98.0f, 180.0f, 24.0f };
        const SDL_FRect okBtn { card.x + card.w - 204.0f, card.y + card.h - 40.0f, 90.0f, 26.0f };
        const SDL_FRect cancelBtn { card.x + card.w - 104.0f, card.y + card.h - 40.0f, 90.0f, 26.0f };

        SDL_Event evt;
        while (SDL_PollEvent(&evt)) {
            if (evt.type == SDL_EVENT_QUIT) {
                pushQuitBack(evt);
                done = true;
                break;
            }
            if (evt.type == SDL_EVENT_MOUSE_MOTION) {
                mx = evt.motion.x;
                my = evt.motion.y;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pointInRect(mx, my, wRect)) focusIdx = 0;
                else if (pointInRect(mx, my, hRect)) focusIdx = 1;
                else if (pointInRect(mx, my, okBtn)) pressedBtn = 0;
                else if (pointInRect(mx, my, cancelBtn)) pressedBtn = 1;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_UP && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pressedBtn == 0 && pointInRect(mx, my, okBtn)) {
                    accepted = true;
                    done = true;
                } else if (pressedBtn == 1 && pointInRect(mx, my, cancelBtn)) {
                    done = true;
                }
                pressedBtn = -1;
            } else if (evt.type == SDL_EVENT_TEXT_INPUT) {
                (focusIdx == 0 ? widthField : heightField).insert(evt.text.text);
            } else if (evt.type == SDL_EVENT_KEY_DOWN) {
                if (evt.key.key == SDLK_ESCAPE) {
                    done = true;
                } else if (evt.key.key == SDLK_RETURN || evt.key.key == SDLK_KP_ENTER) {
                    accepted = true;
                    done = true;
                } else if (evt.key.key == SDLK_TAB) {
                    focusIdx = 1 - focusIdx;
                } else {
                    (focusIdx == 0 ? widthField : heightField).handleKey(evt.key);
                }
            }
        }
        if (done) break;

        drawModalBegin(renderer, window, drawBackdrop, winW, winH);
        drawCardFrame(renderer, card, "Custom Window Size");
        const std::string rangeStr = "Range: " + std::to_string(minW) + "x" + std::to_string(minH) +
                                     " to " + std::to_string(maxW) + "x" + std::to_string(maxH);
        drawText(renderer, card.x + 16.0f, card.y + 40.0f, rangeStr.c_str(), kColTextMuted);
        drawText(renderer, card.x + 24.0f, wRect.y + 8.0f, "Width (px):", kColText);
        drawText(renderer, card.x + 24.0f, hRect.y + 8.0f, "Height (px):", kColText);
        const uint64_t nowMs = SDL_GetTicks();
        widthField.draw(renderer, wRect, focusIdx == 0, nowMs);
        heightField.draw(renderer, hRect, focusIdx == 1, nowMs);
        drawButton(renderer, okBtn, "Apply", pointInRect(mx, my, okBtn), pressedBtn == 0, true, true);
        drawButton(renderer, cancelBtn, "Cancel", pointInRect(mx, my, cancelBtn), pressedBtn == 1, true, false);
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (accepted) {
        const int parsedW = std::atoi(widthField.text.c_str());
        const int parsedH = std::atoi(heightField.text.c_str());
        const int safeMinW = std::min(minW, maxW);
        const int safeMinH = std::min(minH, maxH);
        ioW = std::clamp(parsedW > 0 ? parsedW : ioW, safeMinW, maxW);
        ioH = std::clamp(parsedH > 0 ? parsedH : ioH, safeMinH, maxH);
    }
    return accepted;
}

bool runLinuxCustomZoomDialog(SDL_Window *window, SDL_Renderer *renderer,
                              const LinuxBackdropRenderer &drawBackdrop,
                              double &ioZoom) {
    if (!window || !renderer) return false;
    ScopedSystemCursor cursor;
    ScopedTextInput textInput(window);

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", ioZoom);
    TextField zoomField;
    zoomField.numericOnly = true;
    zoomField.allowDecimal = true;
    zoomField.maxLen = 8;
    zoomField.setText(buf);

    bool accepted = false;
    bool done = false;
    float mx = -1.0f, my = -1.0f;
    int pressedBtn = -1;

    while (!done) {
        int winW = kScreenWidth;
        int winH = kScreenHeight + LinuxMenuBar::kBarHeight;
        SDL_GetWindowSize(window, &winW, &winH);
        const float cardW = 340.0f;
        const float cardH = 158.0f;
        const SDL_FRect card {
            std::floor((static_cast<float>(winW) - cardW) * 0.5f),
            std::floor((static_cast<float>(winH) - cardH) * 0.5f),
            cardW, cardH
        };
        const SDL_FRect zRect { card.x + 128.0f, card.y + 66.0f, 160.0f, 24.0f };
        const SDL_FRect okBtn { card.x + card.w - 204.0f, card.y + card.h - 40.0f, 90.0f, 26.0f };
        const SDL_FRect cancelBtn { card.x + card.w - 104.0f, card.y + card.h - 40.0f, 90.0f, 26.0f };

        SDL_Event evt;
        while (SDL_PollEvent(&evt)) {
            if (evt.type == SDL_EVENT_QUIT) {
                pushQuitBack(evt);
                done = true;
                break;
            }
            if (evt.type == SDL_EVENT_MOUSE_MOTION) {
                mx = evt.motion.x;
                my = evt.motion.y;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pointInRect(mx, my, okBtn)) pressedBtn = 0;
                else if (pointInRect(mx, my, cancelBtn)) pressedBtn = 1;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_UP && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pressedBtn == 0 && pointInRect(mx, my, okBtn)) {
                    accepted = true;
                    done = true;
                } else if (pressedBtn == 1 && pointInRect(mx, my, cancelBtn)) {
                    done = true;
                }
                pressedBtn = -1;
            } else if (evt.type == SDL_EVENT_TEXT_INPUT) {
                zoomField.insert(evt.text.text);
            } else if (evt.type == SDL_EVENT_KEY_DOWN) {
                if (evt.key.key == SDLK_ESCAPE) {
                    done = true;
                } else if (evt.key.key == SDLK_RETURN || evt.key.key == SDLK_KP_ENTER) {
                    accepted = true;
                    done = true;
                } else {
                    zoomField.handleKey(evt.key);
                }
            }
        }
        if (done) break;

        drawModalBegin(renderer, window, drawBackdrop, winW, winH);
        drawCardFrame(renderer, card, "Custom Map Zoom");
        drawText(renderer, card.x + 16.0f, card.y + 42.0f, "Enter zoom factor (0.50 to 4.00):", kColTextMuted);
        drawText(renderer, card.x + 24.0f, zRect.y + 8.0f, "Zoom Factor:", kColText);
        zoomField.draw(renderer, zRect, true, SDL_GetTicks());
        drawButton(renderer, okBtn, "Apply", pointInRect(mx, my, okBtn), pressedBtn == 0, true, true);
        drawButton(renderer, cancelBtn, "Cancel", pointInRect(mx, my, cancelBtn), pressedBtn == 1, true, false);
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (accepted) {
        char *endPtr = nullptr;
        const double val = std::strtod(zoomField.text.c_str(), &endPtr);
        if (endPtr != zoomField.text.c_str() && std::isfinite(val) && val > 0.0) {
            ioZoom = std::clamp(val, 0.5, 4.0);
        }
    }
    return accepted;
}

bool runLinuxSettingsDialog(SDL_Window *window, SDL_Renderer *renderer,
                            const LinuxBackdropRenderer &drawBackdrop,
                            const std::string &currentPath, std::string &outSelectedPath) {
    if (!window || !renderer) return false;
    ScopedSystemCursor cursor;
    ScopedTextInput textInput(window);

    TextField pathField;
    pathField.setText(currentPath);

    std::string lastValidated;
    DataValidationResult validation;
    std::string statusText;
    std::string browseNotice;
    std::shared_ptr<FolderPickState> activePick;

    auto refreshValidation = [&]() {
        if (pathField.text != lastValidated) {
            lastValidated = pathField.text;
            validation = verifyDataDirectories(lastValidated);
            statusText = buildValidationSummary(validation);
        }
    };
    refreshValidation();

    bool accepted = false;
    bool done = false;
    float mx = -1.0f, my = -1.0f;
    int pressedBtn = -1;

    while (!done) {
        if (activePick && activePick->done.load(std::memory_order_acquire)) {
            if (activePick->failed) {
                browseNotice = "Folder picker unavailable (install zenity or an XDG portal). Edit the path directly.";
            } else if (!activePick->path.empty()) {
                pathField.setText(activePick->path);
                browseNotice.clear();
                refreshValidation();
            }
            activePick.reset();
        }

        int winW = kScreenWidth;
        int winH = kScreenHeight + LinuxMenuBar::kBarHeight;
        SDL_GetWindowSize(window, &winW, &winH);
        const float cardW = std::min(580.0f, static_cast<float>(winW) - 24.0f);
        const float cardH = 230.0f;
        const SDL_FRect card {
            std::floor((static_cast<float>(winW) - cardW) * 0.5f),
            std::floor((static_cast<float>(winH) - cardH) * 0.5f),
            cardW, cardH
        };
        const SDL_FRect browseBtn { card.x + card.w - 102.0f, card.y + 62.0f, 86.0f, 24.0f };
        const SDL_FRect pRect { card.x + 16.0f, card.y + 62.0f, card.w - 126.0f, 24.0f };
        const SDL_FRect okBtn { card.x + card.w - 204.0f, card.y + card.h - 40.0f, 90.0f, 26.0f };
        const SDL_FRect cancelBtn { card.x + card.w - 104.0f, card.y + card.h - 40.0f, 90.0f, 26.0f };

        SDL_Event evt;
        while (SDL_PollEvent(&evt)) {
            if (evt.type == SDL_EVENT_QUIT) {
                pushQuitBack(evt);
                done = true;
                break;
            }
            if (evt.type == SDL_EVENT_MOUSE_MOTION) {
                mx = evt.motion.x;
                my = evt.motion.y;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pointInRect(mx, my, browseBtn) && !activePick) pressedBtn = 2;
                else if (pointInRect(mx, my, okBtn) && validation.isValid) pressedBtn = 0;
                else if (pointInRect(mx, my, cancelBtn)) pressedBtn = 1;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_UP && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pressedBtn == 2 && pointInRect(mx, my, browseBtn) && !activePick) {
                    browseNotice.clear();
                    activePick = std::make_shared<FolderPickState>();
                    std::error_code ec;
                    std::string startDir;
                    if (!pathField.text.empty() && fs::is_directory(pathField.text, ec)) {
                        startDir = fs::absolute(pathField.text, ec).string();
                    }
                    SDL_ShowOpenFolderDialog(onSettingsFolderPicked,
                                             new std::shared_ptr<FolderPickState>(activePick),
                                             window,
                                             startDir.empty() ? nullptr : startDir.c_str(),
                                             false);
                } else if (pressedBtn == 0 && pointInRect(mx, my, okBtn) && validation.isValid) {
                    accepted = true;
                    done = true;
                } else if (pressedBtn == 1 && pointInRect(mx, my, cancelBtn)) {
                    done = true;
                }
                pressedBtn = -1;
            } else if (evt.type == SDL_EVENT_TEXT_INPUT) {
                pathField.insert(evt.text.text);
                refreshValidation();
            } else if (evt.type == SDL_EVENT_KEY_DOWN) {
                if (evt.key.key == SDLK_ESCAPE) {
                    done = true;
                } else if (evt.key.key == SDLK_RETURN || evt.key.key == SDLK_KP_ENTER) {
                    if (validation.isValid) {
                        accepted = true;
                        done = true;
                    }
                } else if (pathField.handleKey(evt.key)) {
                    refreshValidation();
                }
            }
        }
        if (done) break;

        drawModalBegin(renderer, window, drawBackdrop, winW, winH);
        drawCardFrame(renderer, card, "Settings - Original Syndicate DATA Folder");
        drawText(renderer, card.x + 16.0f, card.y + 42.0f, "Path to original Syndicate DATA directory:", kColTextMuted);
        pathField.draw(renderer, pRect, true, SDL_GetTicks());
        drawButton(renderer, browseBtn, activePick ? "Open..." : "Browse...",
                   pointInRect(mx, my, browseBtn), pressedBtn == 2, !activePick, false);

        drawWrappedText(renderer, card.x + 16.0f, card.y + 100.0f, card.w - 32.0f, 13.0f,
                        statusText, validation.isValid ? kColValidGreen : kColInvalidRed);

        if (!browseNotice.empty()) {
            drawWrappedText(renderer, card.x + 16.0f, card.y + 144.0f, card.w - 32.0f, 13.0f,
                            browseNotice, kColWarnYellow);
        } else {
            drawText(renderer, card.x + 16.0f, card.y + 156.0f,
                     "Changing the folder reloads game assets immediately.", kColTextMuted);
        }

        drawButton(renderer, okBtn, "Apply", pointInRect(mx, my, okBtn), pressedBtn == 0, validation.isValid, true);
        drawButton(renderer, cancelBtn, "Cancel", pointInRect(mx, my, cancelBtn), pressedBtn == 1, true, false);
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (accepted && validation.isValid && pathsDiffer(currentPath, pathField.text)) {
        outSelectedPath = pathField.text;
        return true;
    }
    return false;
}

void runLinuxAboutDialog(SDL_Window *window, SDL_Renderer *renderer,
                         const LinuxBackdropRenderer &drawBackdrop) {
    if (!window || !renderer) return;
    ScopedSystemCursor cursor;

    bool done = false;
    float mx = -1.0f, my = -1.0f;
    bool pressed = false;

    while (!done) {
        int winW = kScreenWidth;
        int winH = kScreenHeight + LinuxMenuBar::kBarHeight;
        SDL_GetWindowSize(window, &winW, &winH);
        const float cardW = std::min(580.0f, static_cast<float>(winW) - 24.0f);
        const float cardH = std::min(430.0f, static_cast<float>(winH) - 24.0f);
        const SDL_FRect card {
            std::floor((static_cast<float>(winW) - cardW) * 0.5f),
            std::floor((static_cast<float>(winH) - cardH) * 0.5f),
            cardW, cardH
        };
        const SDL_FRect okBtn { card.x + (card.w - 96.0f) * 0.5f, card.y + card.h - 38.0f, 96.0f, 26.0f };

        SDL_Event evt;
        while (SDL_PollEvent(&evt)) {
            if (evt.type == SDL_EVENT_QUIT) {
                pushQuitBack(evt);
                done = true;
                break;
            }
            if (evt.type == SDL_EVENT_MOUSE_MOTION) {
                mx = evt.motion.x;
                my = evt.motion.y;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pointInRect(mx, my, okBtn)) pressed = true;
            } else if (evt.type == SDL_EVENT_MOUSE_BUTTON_UP && evt.button.button == SDL_BUTTON_LEFT) {
                mx = evt.button.x;
                my = evt.button.y;
                if (pressed && pointInRect(mx, my, okBtn)) done = true;
                pressed = false;
            } else if (evt.type == SDL_EVENT_KEY_DOWN) {
                if (evt.key.key == SDLK_ESCAPE || evt.key.key == SDLK_RETURN || evt.key.key == SDLK_KP_ENTER) {
                    done = true;
                }
            }
        }
        if (done) break;

        drawModalBegin(renderer, window, drawBackdrop, winW, winH);
        drawCardFrame(renderer, card, "About ReSyndicated");

        float cy = card.y + 40.0f;
        const float lx = card.x + 18.0f;
        const float maxW = card.w - 36.0f;
        drawText(renderer, lx, cy, "ReSyndicated v" RS_VERSION_STRING, kColText);
        cy += 18.0f;

        drawWrappedText(renderer, lx, cy, maxW, 12.0f,
                        "A modernized game engine for the classic Bullfrog strategy game, "
                        "Syndicate. Features real-time isometric squad combat, tactical AI, "
                        "vehicle transport dynamics, and cybernetic agent upgrades.",
                        kColTextMuted);
        cy += 46.0f;

        drawText(renderer, lx, cy, "Author & Acknowledgments", kColAccentCyan);
        cy += 15.0f;
        drawText(renderer, lx, cy, "Author: mork009 <mork009resynd@gmail.com>", kColText);
        cy += 13.0f;
        drawWrappedText(renderer, lx, cy, maxW, 12.0f,
                        "Forked from FreeSynd. Thanks to The FreeSynd Team.", kColTextMuted);
        cy += 22.0f;

        drawText(renderer, lx, cy, "License", kColAccentCyan);
        cy += 15.0f;
        drawWrappedText(renderer, lx, cy, maxW, 12.0f,
                        "GNU General Public License Version 3 (GPLv3).", kColTextMuted);
        cy += 22.0f;

        drawText(renderer, lx, cy, "Keyboard Shortcuts (Linux)", kColAccentCyan);
        cy += 15.0f;
        const char *const shortcuts[] = {
            "Ctrl+, / Ctrl+Q    Settings / Quit",
            "Alt+1..4 / F11     Window size 1x..4x / Fullscreen",
            "Alt+Z              Cycle map zoom (0.5x / 1x / 1.5x / 2x)",
            "+ / -  (+Shift)    Sound (or Music) volume",
            "F9 / F10           Mute music / Mute sound",
            "Alt+C / P / S / O  Coords / Paths / Stats / Pause pan",
            "Alt+Shift+1..6 / I Cheats / Invulnerability",
            "Alt+H              This About dialog",
        };
        for (const char *line : shortcuts) {
            if (cy + 14.0f > okBtn.y - 6.0f) break;
            drawText(renderer, lx, cy, line, kColTextMuted);
            cy += 13.0f;
        }

        drawButton(renderer, okBtn, "OK", pointInRect(mx, my, okBtn), pressed, true, true);
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}

} // namespace rs_eng
