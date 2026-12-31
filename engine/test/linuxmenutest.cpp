/*
 *  ReSyndicated - a modernized game engine and full map/mission editor for the
 *  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
 *  project, FreeSynd.
 *
 *   Copyright (C) 2026  mork009 <mork009resynd@gmail.com>
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as 
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of 
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *  See the GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <https://www.gnu.org/licenses/>. 
 * 
 */

#include <catch2/catch_test_macros.hpp>

#include "rs-engine/enginecommon.h"
#include "ui/game_menu_linux.h"
#include "ui/linux_menu_bar.h"

using rs_eng::computeLinuxGameRect;
using rs_eng::getLinuxShortcutCommand;
using rs_eng::LinuxMenuBar;
using rs_eng::LinuxMenuState;
using rs_eng::toSdlFilterPattern;
using rs_eng::windowToLinuxGameCoords;

namespace {

int commandFor(SDL_Keycode key, SDL_Keymod mod = SDL_KMOD_NONE) {
    SDL_KeyboardEvent evt{};
    evt.key = key;
    evt.mod = mod;
    return getLinuxShortcutCommand(evt);
}

//! Restores the map zoom, which is global to the process.
struct MapZoomGuard {
    double previous = rs_eng::g_mapZoom;
    ~MapZoomGuard() { rs_eng::g_mapZoom = previous; }
};

constexpr SDL_Keymod kAltShift = SDL_KMOD_LALT | SDL_KMOD_LSHIFT;

} // namespace

TEST_CASE("Windows file patterns are converted for SDL", "[engine][linux]") {
    // Pattern of the mission file dialog in game/menus/mainmenu.cpp
    REQUIRE(toSdlFilterPattern("game*.dat;map*.dat;miss*.dat;*.dat") == "dat;DAT");

    REQUIRE(toSdlFilterPattern("*.dat;*.tab") == "dat;DAT;tab;TAB");
    REQUIRE(toSdlFilterPattern("*.DAT") == "dat;DAT");
    REQUIRE(toSdlFilterPattern("*.Dat") == "dat;DAT");
    REQUIRE(toSdlFilterPattern("*.dat;;*.dat;") == "dat;DAT");

    // No restriction on the extension
    REQUIRE(toSdlFilterPattern(nullptr).empty());
    REQUIRE(toSdlFilterPattern("").empty());
    REQUIRE(toSdlFilterPattern("*.*").empty());
    REQUIRE(toSdlFilterPattern("*").empty());
}

TEST_CASE("Keyboard shortcuts run the menu commands", "[engine][linux]") {
    SECTION("Ctrl: application") {
        for (const SDL_Keymod ctrl : {SDL_KMOD_LCTRL, SDL_KMOD_RCTRL}) {
            REQUIRE(commandFor(SDLK_COMMA, ctrl) == 1002);
            REQUIRE(commandFor(SDLK_Q, ctrl) == 1001);
        }
    }

    SECTION("Alt: window size and view options") {
        REQUIRE(commandFor(SDLK_1, SDL_KMOD_LALT) == 2001);
        REQUIRE(commandFor(SDLK_2, SDL_KMOD_LALT) == 2002);
        REQUIRE(commandFor(SDLK_3, SDL_KMOD_LALT) == 2003);
        REQUIRE(commandFor(SDLK_4, SDL_KMOD_LALT) == 2004);
        REQUIRE(commandFor(SDLK_5, SDL_KMOD_LALT) == 0);
        REQUIRE(commandFor(SDLK_C, SDL_KMOD_LALT) == 5001);
        REQUIRE(commandFor(SDLK_P, SDL_KMOD_LALT) == 5002);
        REQUIRE(commandFor(SDLK_S, SDL_KMOD_LALT) == 5003);
        REQUIRE(commandFor(SDLK_O, SDL_KMOD_LALT) == 5004);
        REQUIRE(commandFor(SDLK_H, SDL_KMOD_LALT) == 6001);
    }

    SECTION("Alt+Shift: cheats") {
        REQUIRE(commandFor(SDLK_1, kAltShift) == 3001);
        REQUIRE(commandFor(SDLK_2, kAltShift) == 3002);
        REQUIRE(commandFor(SDLK_3, kAltShift) == 3003);
        REQUIRE(commandFor(SDLK_4, kAltShift) == 3004);
        REQUIRE(commandFor(SDLK_5, kAltShift) == 3005);
        REQUIRE(commandFor(SDLK_6, kAltShift) == 3006);
        REQUIRE(commandFor(SDLK_7, kAltShift) == 0);
        REQUIRE(commandFor(SDLK_I, kAltShift) == 3007);
    }

    SECTION("Num Lock and Caps Lock don't disable shortcuts") {
        const SDL_Keymod locks = SDL_KMOD_NUM | SDL_KMOD_CAPS;
        REQUIRE(commandFor(SDLK_Q, SDL_KMOD_LCTRL | locks) == 1001);
        REQUIRE(commandFor(SDLK_H, SDL_KMOD_LALT | locks) == 6001);
        REQUIRE(commandFor(SDLK_I, kAltShift | locks) == 3007);
    }
}

TEST_CASE("Other key presses are left to the game", "[engine][linux]") {
    SECTION("Keys used by the game") {
        for (const SDL_Keycode key : {SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_P, SDLK_F9}) {
            REQUIRE(commandFor(key) == 0);
        }
        REQUIRE(commandFor(SDLK_D, SDL_KMOD_LCTRL) == 0);
    }

    SECTION("AltGr types characters on many layouts") {
        for (const SDL_Keymod altGr : {SDL_KMOD_RALT, SDL_KMOD_MODE}) {
            for (const SDL_Keycode key : {SDLK_1, SDLK_Z, SDLK_C, SDLK_H}) {
                REQUIRE(commandFor(key, altGr) == 0);
            }
            REQUIRE(commandFor(SDLK_1, altGr | SDL_KMOD_LSHIFT) == 0);
        }
    }

    SECTION("Missing or extra modifiers") {
        REQUIRE(commandFor(SDLK_Q) == 0);
        REQUIRE(commandFor(SDLK_Q, SDL_KMOD_LALT) == 0);
        REQUIRE(commandFor(SDLK_Q, SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT) == 0);
        REQUIRE(commandFor(SDLK_Q, SDL_KMOD_LCTRL | SDL_KMOD_LALT) == 0);
        REQUIRE(commandFor(SDLK_H, SDL_KMOD_LCTRL) == 0);
        REQUIRE(commandFor(SDLK_H, kAltShift) == 0);
        REQUIRE(commandFor(SDLK_I, SDL_KMOD_LALT) == 0);
        REQUIRE(commandFor(SDLK_I, SDL_KMOD_LSHIFT) == 0);
        REQUIRE(commandFor(SDLK_I, kAltShift | SDL_KMOD_LCTRL) == 0);
    }
}

TEST_CASE("Alt+Z cycles through the zoom levels", "[engine][linux]") {
    MapZoomGuard zoom;

    // Current zoom and the command of the next level: 1x, 1.5x, 2x, then back to 0.5x
    const struct { double current; int command; } steps[] = {
        {0.5, 4001}, {1.0, 4002}, {1.5, 4003}, {2.0, 4005},
        {0.75, 4001}, {3.0, 4005}, // custom zooms go to the next level, or to the first one
    };
    for (const auto &step : steps) {
        CAPTURE(step.current);
        rs_eng::g_mapZoom = step.current;
        REQUIRE(commandFor(SDLK_Z, SDL_KMOD_LALT) == step.command);
    }
}

namespace {

SDL_Event makeMotion(float x, float y) {
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.x = x;
    e.motion.y = y;
    return e;
}

SDL_Event makeButton(Uint32 type, float x, float y, Uint8 button = SDL_BUTTON_LEFT) {
    SDL_Event e{};
    e.type = type;
    e.button.x = x;
    e.button.y = y;
    e.button.button = button;
    return e;
}

SDL_Event makeKey(SDL_Keycode key) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = key;
    return e;
}

void rectCenter(const SDL_FRect &r, float &cx, float &cy) {
    cx = r.x + r.w * 0.5f;
    cy = r.y + r.h * 0.5f;
}

} // namespace

TEST_CASE("Linux game viewport geometry and coordinate mapping", "[engine][linux]") {
    constexpr int kW = rs_eng::kScreenWidth;
    constexpr int kH = rs_eng::kScreenHeight;
    constexpr int kBar = LinuxMenuBar::kBarHeight;

    SECTION("1x windowed (640x424)") {
        const SDL_FRect r = computeLinuxGameRect(kW, kH + kBar, kBar);
        REQUIRE(r.x == 0.0f);
        REQUIRE(r.y == static_cast<float>(kBar));
        REQUIRE(r.w == static_cast<float>(kW));
        REQUIRE(r.h == static_cast<float>(kH));

        float gx = -1.0f, gy = -1.0f;
        REQUIRE_FALSE(windowToLinuxGameCoords(10.0f, static_cast<float>(kBar - 1), kW, kH + kBar, kBar, gx, gy));
        REQUIRE(windowToLinuxGameCoords(0.0f, static_cast<float>(kBar), kW, kH + kBar, kBar, gx, gy));
        REQUIRE(gx == 0.0f);
        REQUIRE(gy == 0.0f);
        REQUIRE(windowToLinuxGameCoords(static_cast<float>(kW / 2), static_cast<float>(kBar + kH / 2), kW, kH + kBar, kBar, gx, gy));
        REQUIRE(gx == static_cast<float>(kW / 2));
        REQUIRE(gy == static_cast<float>(kH / 2));
    }

    SECTION("2x windowed (1280x824)") {
        const SDL_FRect r = computeLinuxGameRect(kW * 2, kH * 2 + kBar, kBar);
        REQUIRE(r.x == 0.0f);
        REQUIRE(r.y == static_cast<float>(kBar));
        REQUIRE(r.w == static_cast<float>(kW * 2));
        REQUIRE(r.h == static_cast<float>(kH * 2));

        float gx = 0.0f, gy = 0.0f;
        REQUIRE(windowToLinuxGameCoords(static_cast<float>(kW * 2), static_cast<float>(kH * 2 + kBar), kW * 2, kH * 2 + kBar, kBar, gx, gy));
        REQUIRE(gx == static_cast<float>(kW));
        REQUIRE(gy == static_cast<float>(kH));
    }

    SECTION("16:9 fullscreen (1920x1080) preserves 16:10 pillarbox below menu bar") {
        const SDL_FRect r = computeLinuxGameRect(1920, 1080, kBar);
        REQUIRE(r.y == static_cast<float>(kBar));
        REQUIRE(r.h == static_cast<float>(1080 - kBar));
        REQUIRE(r.w == static_cast<float>(1080 - kBar) * (static_cast<float>(kW) / static_cast<float>(kH)));
        REQUIRE(r.x > 0.0f);

        float gx = 0.0f, gy = 0.0f;
        REQUIRE(windowToLinuxGameCoords(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 1920, 1080, kBar, gx, gy));
        REQUIRE(gx == static_cast<float>(kW / 2));
        REQUIRE(gy == static_cast<float>(kH / 2));
    }
}

TEST_CASE("LinuxMenuBar navigation, commands, and event swallowing", "[engine][linux]") {
    constexpr int kWinW = rs_eng::kScreenWidth;
    constexpr int kWinH = rs_eng::kScreenHeight + LinuxMenuBar::kBarHeight;
    LinuxMenuBar bar;
    LinuxMenuState state;
    state.scaleAllowed[1] = true;
    state.scaleAllowed[2] = true;
    state.scaleAllowed[3] = false;
    state.scaleAllowed[4] = false;
    int cmd = 0;

    SECTION("Open File menu, hover to View, switch headers, dismiss with Escape") {
        float hx = 0.0f, hy = 0.0f;
        rectCenter(bar.headerRect(0), hx, hy);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, hx, hy), kWinW, kWinH, state, cmd));
        REQUIRE(bar.isOpen());
        REQUIRE(cmd == 0);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, hx, hy), kWinW, kWinH, state, cmd));

        // Hover over View header switches dropdown
        rectCenter(bar.headerRect(1), hx, hy);
        REQUIRE(bar.handleEvent(makeMotion(hx, hy), kWinW, kWinH, state, cmd));
        REQUIRE(bar.isOpen());

        // Escape closes and consumes event
        REQUIRE(bar.handleEvent(makeKey(SDLK_ESCAPE), kWinW, kWinH, state, cmd));
        REQUIRE_FALSE(bar.isOpen());
    }

    SECTION("File -> Quit emits 1001, closes menu, and swallows matching mouse-up") {
        float x = 0.0f, y = 0.0f;
        rectCenter(bar.headerRect(0), x, y);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd));
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, x, y), kWinW, kWinH, state, cmd));

        // File items: 0=Settings, 1=sep, 2=Quit
        rectCenter(bar.dropdownItemRect(0, 2, kWinW, kWinH), x, y);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd));
        REQUIRE(cmd == 1001);
        REQUIRE_FALSE(bar.isOpen());
        // Matching mouse-up must be swallowed so it never clicks the game beneath
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, x, y), kWinW, kWinH, state, cmd));
        // Subsequent game clicks pass through normally
        REQUIRE_FALSE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, 320.0f, 300.0f), kWinW, kWinH, state, cmd));
    }

    SECTION("View -> Size ignores disabled 4x and emits 2002 for enabled 2x") {
        float x = 0.0f, y = 0.0f;
        rectCenter(bar.headerRect(1), x, y);
        bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd);
        bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, x, y), kWinW, kWinH, state, cmd);

        // Hover View item 0 ("Size") to open submenu
        rectCenter(bar.dropdownItemRect(1, 0, kWinW, kWinH), x, y);
        bar.handleEvent(makeMotion(x, y), kWinW, kWinH, state, cmd);

        // Size submenu item 3 is 4x (disabled)
        rectCenter(bar.submenuItemRect(1, 0, 3, kWinW, kWinH), x, y);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd));
        REQUIRE(cmd == 0);
        REQUIRE(bar.isOpen());
        bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, x, y), kWinW, kWinH, state, cmd);

        // Size submenu item 1 is 2x (enabled)
        rectCenter(bar.submenuItemRect(1, 0, 1, kWinW, kWinH), x, y);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd));
        REQUIRE(cmd == 2002);
        REQUIRE_FALSE(bar.isOpen());
    }

    SECTION("Debug -> Cheats -> Invulnerability stays inside 640x424 via left-flip") {
        float x = 0.0f, y = 0.0f;
        rectCenter(bar.headerRect(3), x, y);
        bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd);
        bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, x, y), kWinW, kWinH, state, cmd);

        // Debug item 5 is "Cheats"
        rectCenter(bar.dropdownItemRect(3, 5, kWinW, kWinH), x, y);
        bar.handleEvent(makeMotion(x, y), kWinW, kWinH, state, cmd);

        const SDL_FRect subRect = bar.submenuRect(3, 5, kWinW, kWinH);
        REQUIRE(subRect.x >= 0.0f);
        REQUIRE(subRect.x + subRect.w <= static_cast<float>(kWinW));
        REQUIRE(subRect.y + subRect.h <= static_cast<float>(kWinH));

        // Cheats item 0 is Invulnerability (3007)
        rectCenter(bar.submenuItemRect(3, 5, 0, kWinW, kWinH), x, y);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd));
        REQUIRE(cmd == 3007);
        REQUIRE_FALSE(bar.isOpen());
    }

    SECTION("Clicking outside open menu dismisses and swallows click") {
        float x = 0.0f, y = 0.0f;
        rectCenter(bar.headerRect(0), x, y);
        bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), kWinW, kWinH, state, cmd);
        bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, x, y), kWinW, kWinH, state, cmd);
        REQUIRE(bar.isOpen());

        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_DOWN, 500.0f, 350.0f), kWinW, kWinH, state, cmd));
        REQUIRE_FALSE(bar.isOpen());
        REQUIRE(cmd == 0);
        REQUIRE(bar.handleEvent(makeButton(SDL_EVENT_MOUSE_BUTTON_UP, 500.0f, 350.0f), kWinW, kWinH, state, cmd));
    }
}
