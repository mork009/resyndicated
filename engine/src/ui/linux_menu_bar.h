// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>
#include <functional>
#include <string>

#include "rs-engine/enginecommon.h"

namespace rs_eng {

struct LinuxMenuState {
    int gameWidth = kScreenWidth;
    int gameHeight = kScreenHeight;
    bool isFullscreen = false;
    bool scaleAllowed[5] = {false, true, true, false, false}; // indices 1..4
    double mapZoom = 1.0;

    bool soundEnabled = false;
    bool soundMuted = false;
    int soundVolPct = 100;

    bool musicEnabled = false;
    bool musicMuted = false;
    int musicVolPct = 100;

    bool showCoords = false;
    bool showPaths = false;
    bool showStats = false;
    bool allowPausePanning = false;
    bool invulnerability = false;
};

//! Computes the centered letterbox rectangle for the game viewport below the menu bar.
SDL_FRect computeLinuxGameRect(int winW, int winH, int barHeight);

//! Maps window coordinates (wx, wy) to logical game coordinates (kScreenWidth x kScreenHeight).
//! Returns false if the point is inside the menu bar (wy < barHeight) or the game rect is degenerate.
bool windowToLinuxGameCoords(float wx, float wy, int winW, int winH, int barHeight, float &gx, float &gy);

using LinuxBackdropRenderer = std::function<void(int winW, int winH)>;

//! Pure-SDL3 dark-themed fixed top menu bar for Linux, mirroring the Windows HMENU hierarchy.
class LinuxMenuBar {
public:
    static constexpr int kBarHeight = 24;
    static constexpr int kItemHeight = 22;
    static constexpr int kSeparatorHeight = 9;

    LinuxMenuBar() = default;

    //! Processes an SDL event against the menu bar and any open dropdown/submenu.
    //! Returns true if the event was consumed and must not be forwarded to the game.
    //! Sets outCommand to a SystemSDL menu command id when a leaf item is activated, or 0 otherwise.
    bool handleEvent(const SDL_Event &evt, int winW, int winH, const LinuxMenuState &state, int &outCommand);

    //! Draws the menu bar and any open dropdown/submenu in logical window coordinates (winW x winH).
    void render(SDL_Renderer *renderer, int winW, int winH, const LinuxMenuState &state) const;

    bool isOpen() const { return openTop_ >= 0; }
    bool wantsSystemCursor() const { return pointerInBar_ || isOpen(); }
    void close();

    //! Layout helpers (exposed for deterministic hit-testing and unit tests).
    int topMenuCount() const;
    SDL_FRect headerRect(int topIndex) const;
    SDL_FRect dropdownRect(int topIndex, int winW, int winH) const;
    SDL_FRect dropdownItemRect(int topIndex, int itemIndex, int winW, int winH) const;
    SDL_FRect submenuRect(int topIndex, int parentItemIndex, int winW, int winH) const;
    SDL_FRect submenuItemRect(int topIndex, int parentItemIndex, int subItemIndex, int winW, int winH) const;

private:
    int hitTestHeader(float x, float y) const;
    int hitTestItem(const SDL_FRect &panelRect, int topIndex, int parentItemIndex, float x, float y) const;

    int openTop_ = -1;
    int hoverTop_ = -1;
    int hoverItem_ = -1;
    int openSubParent_ = -1;
    int hoverSubItem_ = -1;
    bool pointerInBar_ = false;
    bool swallowNextMouseUp_ = false;
};

//! In-window dark-themed SDL3 modal dialogs for Linux.
bool runLinuxCustomSizeDialog(SDL_Window *window, SDL_Renderer *renderer,
                              const LinuxBackdropRenderer &drawBackdrop,
                              int &ioW, int &ioH, int minW, int minH, int maxW, int maxH);

bool runLinuxCustomZoomDialog(SDL_Window *window, SDL_Renderer *renderer,
                              const LinuxBackdropRenderer &drawBackdrop,
                              double &ioZoom);

bool runLinuxSettingsDialog(SDL_Window *window, SDL_Renderer *renderer,
                            const LinuxBackdropRenderer &drawBackdrop,
                            const std::string &currentPath, std::string &outSelectedPath);

void runLinuxAboutDialog(SDL_Window *window, SDL_Renderer *renderer,
                         const LinuxBackdropRenderer &drawBackdrop);

} // namespace rs_eng
