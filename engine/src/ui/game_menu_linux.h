// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_video.h>
#include <string>

namespace rs_eng {
//! Maps a key press to the equivalent menu command, as SDL has no native menu bar on Linux.
//! Returns 0 if there is none. See SystemSDL::handleMenuCommand() for the command ids.
int getLinuxShortcutCommand(const SDL_KeyboardEvent &keyEvt);
//! Converts Windows file patterns ("game*.dat;*.dat") to the extension list SDL expects ("dat;DAT").
//! Returns an empty string if the patterns don't restrict the extension.
std::string toSdlFilterPattern(const char *filterPattern);
//! Shows a blocking SDL message box while keeping Ctrl+C / SIGTERM responsive,
//! falling back to stderr if no display is available.
void showLinuxMessageBox(SDL_MessageBoxFlags flags, const std::string &title, const std::string &text, SDL_Window *window);
//! Lets the user pick another DATA folder. Returns true if it is valid and differs from current.
bool chooseLinuxDataFolder(SDL_Window *window, const std::string &current, std::string &selected);
//! SDL has no text prompt and no shortcut runs these commands: resize the window or cycle the zoom instead.
inline bool showCustomSizeDialog(SDL_Window *, int &, int &, int, int, int, int) { return false; }
inline bool showCustomZoomDialog(SDL_Window *, double &) { return false; }
//! Shows the version and the list of keyboard shortcuts.
void showGameAboutDialog(SDL_Window *window);
}
