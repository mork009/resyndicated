/*
 *  ReSyndicated - a modernized game engine and full map/mission editor for the
 *  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
 *  project, FreeSynd.
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010, 2024-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "rs-engine/menus/menumanager.h"

#include <algorithm>
#include <cassert>
#include <format>

#ifdef TRACY_ENABLE
#include "tracy/Tracy.hpp"
#else
#define ZoneScoped ((void)0)
#endif

#include "rs-utils/io/configfile.h"
#include "rs-utils/io/file.h"
#include "rs-utils/log/log.h"
#include "rs-engine/enginecommon.h"
#include "rs-engine/appcontext.h"
#include "rs-engine/menus/fliplayer.h"
#include "rs-engine/menus/logoutmenu.h"
#include "rs-engine/menus/flimenu.h"
#include "rs-engine/sound/musicmanager.h"
#include "rs-engine/sound/soundmanager.h"
#include "rs-engine/system/system.h"

namespace rs_eng {

//! This defines the list of events for the transition show animation
const FrameEvent transition_show_event[] = {
    {-1, kNoSound, 0x0, NULL }
};

//! This defines the list of events for the transition leave animation
const FrameEvent transition_leave_event[] = {
    { 1, MENU_CHANGE,   0x1, NULL },
    {-1, kNoSound, 0x0, NULL }
};

/*!
 * First instanciate a default menu. If menuID is not a default menu,
 * then asked subclass to instanciate via createCustomMenu().
 * @param menuId Id of the menu
 * @return 
 */
Menu * MenuFactory::createMenu(const int menuId) {
    Menu *pMenu = nullptr;

    if (menuId == Menu::kMenuIdLogout) {
        pMenu = new LogoutMenu(pManager_);
    } else if (menuId == Menu::kMenuIdFliTransition) {
        pMenu = new FliMenu(pManager_, Menu::kMenuIdFliTransition, 0);
    } else {
        pMenu = createCustomMenu(menuId);
    }

    return pMenu;
}

/*!
 * Return true if there is an animation for the given menu.
 * @param menuId 
 * @return 
 */
bool MenuFactory::hasLeaveAnimation(int menuId) {
    std::string anim(getLeaveAnimation(menuId));

    return anim.length() != 0;
}

/*!
 * Return true if there is an animation for the given menu.
 * @param menuId 
 * @return 
 */
bool MenuFactory::hasShowAnimation(int menuId) {
    std::string anim(getShowAnimation(menuId));

    return anim.length() != 0;
}

/*!
 * Return the animation for the given menu.
 * For the menus under the default MenuFactory, there are no animations.
 * @param menuId 
 * @return 
 */
const char* MenuFactory::getShowAnimation([[maybe_unused]] int menuId) {
    return "";
}

/*!
 * Return the animation for the given menu.
 * For the menus under the default MenuFactory, there are no animations.
 * @param menuId 
 * @return 
 */
const char* MenuFactory::getLeaveAnimation([[maybe_unused]] int menuId) {
    return "";
}

/*!
 * @brief 
 * @param pFactory 
 * @param pGameSounds 
 */
MenuManager::MenuManager(MenuFactory *pFactory)
        : pFactory_(pFactory),
          menuSprites_(true, SpriteManager::kMenuSpritesTextureWidth), fonts_(), logoManager_() {
    pFactory_->setMenuManager(this);
    drop_events_ = false;

    current_ = NULL;
    nextMenuId_ = -1;

    since_mouse_down_ = 0;
    mouseup_was_ = false;
}

MenuManager::~MenuManager()
{
    delete pFactory_;
}

/*!
 * Initialize the menu manager.
 * \param loadIntroFont If true loads the intro sprites and font
 * \throw InitializationFailedException if any problem during reading initialization
 */
void MenuManager::initialize(bool loadIntroFont) {
    LOG(Log::k_FLG_INFO, "MenuManager", "initialize", ("initializing menus..."))

    loadMenuPalette();

    // Loads menu sprites
    LOG(Log::k_FLG_GFX, "MenuManager", "initialize", ("Loading menu sprites ..."))
    menuSprites_.loadSprites("mspr-0.tab", "mspr-0.dat", menuPalette_);

    // Load logos
    logoManager_.loadLogos(menuPalette_);

    // Loads fonts
    LOG(Log::k_FLG_GFX, "MenuManager", "initialize", ("Loading fonts ..."))
    fonts_.loadFonts(&menuSprites_, menuPalette_, loadIntroFont);

    pBackgroundTexture_ = g_System.createTexture();
    pBackgroundTexture_->createRenderTargetTexture(rs_eng::kScreenWidth, rs_eng::kScreenHeight);
}

/*!
 * Destroy all menus and resources.
 */
void MenuManager::destroy() {
    LOG(Log::k_FLG_MEM, "MenuManager", "~MenuManager", ("Destruction..."))

    // NOTE: this code was before in destructor, but it should be
    // here to avoid corruption, that will happen because
    // agentmanager is destroyed before menumanager and
    // removeModelListener will fail with critical error,
    // for unknown reason this happens only in WindowsOS
    // NOTE: it might be better to create our deallocator
    // of resource in App class to have correct sequence of destructors
    if (current_) {
        current_->leave();
        if (menus_.find(current_->getId()) == menus_.end()) {
            delete current_;
        }
        current_ = NULL;
    }

    for (std::map<int, Menu*>::iterator it = menus_.begin();
        it != menus_.end(); it++)
        delete it->second;
    menus_.clear();
    current_ = NULL;
    nextMenuId_ = -1;
}

/*!
 * Load the palette for menu widget from the mselect.pal file
 * @throw InitializationFailedException if any problem during reading initialization
 */
void MenuManager::loadMenuPalette() {
    size_t size;

    LOG(Log::k_FLG_GFX, "MenuManager", "loadMenuPalette", ("Loading menu palette"))

    uint8_t *paletteData = rs_utl::File::loadOriginalFile("mselect.pal", size);

    if (!paletteData) {
        throw InitializationFailedException("Could not read mselect.pal");
    }

    for (size_t i = 0; i < rs_eng::kPaletteMaxColor; ++i) {
        uint8_t r = paletteData[i * 3 + 0];
        uint8_t g = paletteData[i * 3 + 1];
        uint8_t b = paletteData[i * 3 + 2];

        // multiply by 255 divide by 63 isn't good enough?
        menuPalette_[i].r = (r << 2) | (r >> 4);
        menuPalette_[i].g = (g << 2) | (g >> 4);
        menuPalette_[i].b = (b << 2) | (b >> 4);

    }

    getColorFromMenuPalette(rs_eng::kMenuPaletteColorDarkGreen, kMenuColorDarkGreen);
    getColorFromMenuPalette(rs_eng::kMenuPaletteColorLightGreen, kMenuColorLightGreen);
    getColorFromMenuPalette(rs_eng::kMenuPaletteColorWhite, kMenuColorWhite);
    getColorFromMenuPalette(rs_eng::kMenuPaletteColorGrey, kMenuColorGrey);
    getColorFromMenuPalette(rs_eng::kMenuPaletteColorWhiteBlue, kMenuColorWhiteBlue);
    getColorFromMenuPalette(0, kMenuColorBlack);
    getColorFromMenuPalette(rs_eng::kMenuPaletteColorYellow, kMenuColorYellow);
    delete[] paletteData;
}

/*!
 * Find the color with given index in the palette used for menus.
 * @param colorIndex 
 * @param color 
 */
void MenuManager::getColorFromMenuPalette(const int colorIndex, rs_eng::RSColor &color) {
    if (colorIndex < rs_eng::kPaletteMaxColor) {
        rs_eng::RSColor tmp = menuPalette_[colorIndex];
        color.r = tmp.r;
        color.g = tmp.g;
        color.b = tmp.b;
        color.a = tmp.a;
    }
}

Menu * MenuManager::getMenu(int menuId) {
    // look in the cache
    if (menus_.find(menuId) != menus_.end()) {
        return menus_[menuId];
    }

    // menu is not in cache so create it
    // some menus are not saved in cache as they are not accessed many times
    Menu *pMenu = pFactory_->createMenu(menuId);

    if (pMenu && pMenu->isCachable()) {
        menus_[menuId] = pMenu;
    }

    return pMenu;
}

/*!
 * Method to search for the FliMenu used for transitions.
 * If no menu is found in cache, the menu is created and added to cache.
 * @return 
 */
FliMenu *MenuManager::getFliTransitionMenu() {
    Menu *pMenu = getMenu(Menu::kMenuIdFliTransition);
    return dynamic_cast<FliMenu *>(pMenu);
}

void MenuManager::handleTick(uint32_t elapsed) {
    ZoneScoped;
    if (audioOverlayRemainingMs_ > elapsed) {
        audioOverlayRemainingMs_ -= elapsed;
    } else {
        audioOverlayRemainingMs_ = 0;
    }

    if (current_) {
        if (!current_->handleTick(elapsed)) {
            g_System.showError(rs_utl::Error::getError().c_str());
            gotoMenu(Menu::kMenuIdLogout);
        }
    }

    if (nextMenuId_ != -1) {
        changeCurrentMenu();
    }
}

/*!
 * Change the current menu with the one with the given name.
 * Plays the transition animations between the two menus.
 */
void MenuManager::changeCurrentMenu()
{
    leaveCurrentMenu();

    showNextMenu();
}

void MenuManager::gotoMenu(int menuId) {
    nextMenuId_ = menuId;
    // stop listening for events until window changed
    drop_events_ = true;
}

/*!
 * Open the menu with the id defined in nextMenuId field.
 * Calls handleShow() on this instance.
 */
void MenuManager::showNextMenu() {
    // Get the next menu
    current_ = getMenu(nextMenuId_);
    if (current_ == nullptr) {
        return;
    }

    nextMenuId_ = -1;

    if (!current_->handleBeforeShow()) {
        // There was a problem during initialization
        // Display the error to the player
        g_System.showError(rs_utl::Error::getError().c_str());
        // Delete current menu
        if (current_->isCachable()) {
            // Remove from cache first
            menus_.erase(current_->getId());
        }
        delete current_;
        current_ = nullptr;
        // then go to logout before quiting
        gotoMenu(Menu::kMenuIdLogout);
        return;
    }

    // After showing the window, check to see if a cursor must be display
    if (current_->cursorWhenShown() == Menu::kNoCursor) {
        g_System.hideCursor();
    } else {
        if (current_->cursorWhenShown() == Menu::kGameplayCursor) {
            g_System.usePointerCursor();
        } else {
            g_System.useMenuCursor();
        }
        g_System.showCursor();

        // then plot the mouse to draw the button
        // that could be highlighted because the mouse is upon it
        Point2D point;
        uint32_t state = g_System.getMousePos(point);
        current_->mouseMotionEvent(point, state);
    }

    // reopen the event processing
    drop_events_ = false;
}

/*!
 * Close the current menu if it exists.
 * Calls handleLeave() on this instance.
 * Adds transitions between this menu and the next one by
 * inserting an instance of FliMenu with one or two animations.
 * If current is not in cache, destroys it.
 */
void MenuManager::leaveCurrentMenu() {
    if (current_) {
        bool currentIsNotTransitionFli = (current_->getId() != Menu::kMenuIdFliTransition);
        int currentId = current_->getId();
        // hide cursor to display transition
        g_System.hideCursor();
        // Give the possibility to the old menu
        // to clean before leaving
        current_->leave();

        if (currentIsNotTransitionFli && (pFactory_->hasLeaveAnimation(currentId) || pFactory_->hasShowAnimation(nextMenuId_))) {
            FliMenu *pTransitionFliMenu = getFliTransitionMenu();
            // save next menu for after transition
            pTransitionFliMenu->setNextMenu(nextMenuId_);
            pTransitionFliMenu->clearFliDescList();

            if (pFactory_->hasLeaveAnimation(currentId)) {
                pTransitionFliMenu->addFliDesc(pFactory_->getLeaveAnimation(currentId), 66, false, false, false, transition_leave_event);
            }

            if (pFactory_->hasShowAnimation(nextMenuId_)) {
                pTransitionFliMenu->addFliDesc(pFactory_->getShowAnimation(nextMenuId_), 66, false, false, false, transition_show_event);
            }
            // set next menu to be the transition menu
            nextMenuId_ = Menu::kMenuIdFliTransition;
        }

        // If menu is not in cache, it means it must be destroyed
        if (!current_->isCachable()) {
            delete current_;
            current_ = nullptr;
        }
    } else if (nextMenuId_ != -1 && nextMenuId_ != Menu::kMenuIdFliTransition && pFactory_->hasShowAnimation(nextMenuId_)) {
        FliMenu *pTransitionFliMenu = getFliTransitionMenu();
        pTransitionFliMenu->setNextMenu(nextMenuId_);
        pTransitionFliMenu->clearFliDescList();
        pTransitionFliMenu->addFliDesc(pFactory_->getShowAnimation(nextMenuId_), 66, false, false, false, transition_show_event);
        nextMenuId_ = Menu::kMenuIdFliTransition;
    }
}

void MenuManager::preSaveBackground() {
    pBackgroundTexture_->setAsRenderTarget();
}

//! Called after background is saved
void MenuManager::postSaveBackground() {
    g_System.resetRenderTarget();
}

void MenuManager::copyFromBackground(Point2D pos, int width, int height) {
    pBackgroundTexture_->render(pos, pos, width, height);
}


uint8_t MenuManager::computeAudioOverlayAlpha(uint32_t remainingMs) {
    if (remainingMs == 0) {
        return 0;
    }
    if (remainingMs >= kAudioOverlayFadeMs) {
        return 255;
    }
    return static_cast<uint8_t>((remainingMs * 255u) / kAudioOverlayFadeMs);
}

void MenuManager::showAudioOverlay(bool highlightMusic) {
    audioOverlayRemainingMs_ = kAudioOverlayDurationMs;
    audioOverlayHighlightMusic_ = highlightMusic;
}

void MenuManager::renderAudioOverlay() {
    if (audioOverlayRemainingMs_ == 0) {
        return;
    }

    const uint8_t alpha = computeAudioOverlayAlpha(audioOverlayRemainingMs_);
    if (alpha == 0) {
        return;
    }

    GameFont *pFont = fonts_.gameFont();
    if (!pFont) {
        return;
    }

    auto scaleAlpha = [alpha](uint8_t baseA) -> uint8_t {
        return static_cast<uint8_t>((static_cast<uint32_t>(baseA) * alpha) / 255u);
    };

    const int boxW = 228;
    const int boxH = 52;
    const int margin = 12;
    const int boxX = rs_eng::kScreenWidth - boxW - margin;
    const int boxY = margin;

    g_System.drawFillRect({boxX, boxY}, boxW, boxH, {10, 20, 14, scaleAlpha(210)});
    g_System.drawRect({boxX, boxY}, boxW, boxH,
                      {kMenuColorLightGreen.r, kMenuColorLightGreen.g, kMenuColorLightGreen.b, scaleAlpha(235)});

    auto drawRow = [&](int rowY, const std::string &label, int savedVol, int maxVol,
                       bool muted, bool disabled, bool highlighted) {
        const RSColor labelColor = highlighted
            ? RSColor{kMenuColorYellow.r, kMenuColorYellow.g, kMenuColorYellow.b, alpha}
            : RSColor{kMenuColorWhite.r, kMenuColorWhite.g, kMenuColorWhite.b, alpha};
        pFont->drawText(boxX + 10, rowY, label, labelColor);

        const int barX = boxX + 72;
        const int barY = rowY + 3;
        const int barW = 84;
        const int barH = 9;
        g_System.drawFillRect({barX, barY}, barW, barH, {28, 36, 32, scaleAlpha(220)});
        g_System.drawRect({barX, barY}, barW, barH, {80, 110, 90, scaleAlpha(220)});

        const int safeMax = std::max(1, maxVol);
        const int clampedVol = std::clamp(savedVol, 0, safeMax);
        const int fillW = (muted || disabled)
            ? 0
            : std::clamp((clampedVol * (barW - 2) + safeMax / 2) / safeMax, 0, barW - 2);
        if (fillW > 0) {
            const RSColor fillColor = highlighted
                ? RSColor{kMenuColorLightGreen.r, kMenuColorLightGreen.g, kMenuColorLightGreen.b, alpha}
                : RSColor{48, 150, 92, alpha};
            g_System.drawFillRect({barX + 1, barY + 1}, fillW, barH - 2, fillColor);
        }

        const int pct = std::clamp((clampedVol * 100 + safeMax / 2) / safeMax, 0, 100);
        const std::string statusText = disabled ? "OFF" : (muted ? "MUTED" : std::format("{}%", pct));
        const RSColor statusColor = (disabled || muted)
            ? RSColor{220, 90, 90, alpha}
            : labelColor;
        pFont->drawText(barX + barW + 8, rowY, statusText, statusColor);
    };

    drawRow(boxY + 9, "SOUND", g_SoundMgr.getSavedVolume(), g_SoundMgr.getMaxVolume(),
            g_SoundMgr.isMuted(), g_SoundMgr.isDisabled(), !audioOverlayHighlightMusic_);
    drawRow(boxY + 30, "MUSIC", g_MusicMgr.getSavedVolume(), g_MusicMgr.getMaxVolume(),
            g_MusicMgr.isMuted(), g_MusicMgr.isDisabled(), audioOverlayHighlightMusic_);
}

/*!
 * Renders the current menu if there is one
 * and if it needs to be refreshed.
 */
void MenuManager::renderMenu() {
    ZoneScoped;
    if (current_) {
        if (current_->doNeedBackground()) {
           pBackgroundTexture_->renderFullTextureStrech(rs_eng::kScreenWidth, rs_eng::kScreenHeight);
        }
        current_->render();
    }
    renderAudioOverlay();
}

void MenuManager::handleEvent(const RS_Event& evt) {

    switch(evt.type) {
    case EVT_QUIT:
        gotoMenu(Menu::kMenuIdLogout);
        break;
    case EVT_MSE_MOTION:
        if (current_ && !drop_events_)
            current_->mouseMotionEvent({evt.motion.x, evt.motion.y}, evt.motion.state);
        break;
    case EVT_MSE_DOWN:
        since_mouse_down_ = 0;
        mouseup_was_ = false;
#ifdef _DEBUG
            // Display mouse coordinate
            if (evt.button.keyMods & KMD_SHIFT) {
                printf("Mouse is at %d, %d\n", evt.motion.x, evt.motion.y);
            }
#endif

        if (current_ && !drop_events_) {
            current_->mouseDownEvent({evt.button.x, evt.button.y}, evt.button.button);
        }
        break;
    case EVT_MSE_UP:
        mouseup_was_ = true;
        if (current_ && !drop_events_) {
            current_->mouseUpEvent({evt.button.x, evt.button.y}, evt.button.button);
        }
        break;
    case EVT_KEY_DOWN:
        if (current_ && !drop_events_) {
            current_->keyEvent(evt.key.key);
        }
        break;
    case EVT_CHEAT:
        if (cheatCallback) {
            cheatCallback(evt.cheat.cheatId);
        }
        break;
    case EVT_ZOOM:
        if (zoomCallback) {
            zoomCallback(evt.zoom.zoomFactor);
        }
        break;
    case EVT_RELOAD_ASSETS:
        if (reloadAssetsCallback) {
            reloadAssetsCallback();
        }
        break;
    case EVT_AUDIO_CHANGED:
        showAudioOverlay(evt.audio.forMusic);
        break;
    case EVT_NONE:
        break;
    }
}

bool MenuManager::simpleMouseDown() {
    return g_Ctx.getTimeForClick() < since_mouse_down_;
}

}
