// SPDX-License-Identifier: GPL-3.0-or-later
// Linux counterpart of file_dialog_macos.mm and game_menu_macos.mm, built on
// SDL's own dialogs (XDG desktop portal, or zenity as a fallback).
#include "game_menu_linux.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "sdl/system_sdl.h"
#include "rs-engine/ui/settings_dialog.h"
#include "rs-utils/log/log.h"
#include "rs-utils/version.h"

namespace fs = std::filesystem;

namespace rs_eng {

namespace {

enum class DialogResult { Selected, Cancelled, Failed };

//! Everything a dialog needs until it closes. Shared with the SDL callback, which may
//! run on another thread and may outlive the caller if the game is asked to quit.
struct DialogState {
    std::string filterDesc;
    std::string filterPattern;
    std::vector<SDL_DialogFileFilter> filters;
    std::string startDir;

    DialogResult result = DialogResult::Cancelled;
    std::string path;
    std::string error;
    std::atomic<bool> done{false};  //!< Set last: publishes the three fields above
};

void SDLCALL onDialogClosed(void *userdata, const char *const *filelist, int) {
    std::unique_ptr<std::shared_ptr<DialogState>> holder(static_cast<std::shared_ptr<DialogState> *>(userdata));
    DialogState &state = **holder;
    if (!filelist) {
        state.result = DialogResult::Failed;
        state.error = SDL_GetError();
    } else if (*filelist) {
        state.result = DialogResult::Selected;
        state.path = *filelist;
    }
    state.done.store(true, std::memory_order_release);
}

//! Shows the system cursor while a dialog is open (the game draws its own).
class ScopedSystemCursor {
public:
    ScopedSystemCursor() : wasVisible_(SDL_CursorVisible()) { SDL_ShowCursor(); }
    ~ScopedSystemCursor() { if (!wasVisible_) SDL_HideCursor(); }
    ScopedSystemCursor(const ScopedSystemCursor &) = delete;
    ScopedSystemCursor &operator=(const ScopedSystemCursor &) = delete;
private:
    bool wasVisible_;
};

//! SDL dialogs are asynchronous: pumps events until the user answers.
DialogResult waitForDialog(const std::shared_ptr<DialogState> &state) {
    while (!state->done.load(std::memory_order_acquire)) {
        SDL_PumpEvents(); // the XDG portal answers through D-Bus, serviced here
        if (SDL_HasEvent(SDL_EVENT_QUIT)) {
            return DialogResult::Cancelled; // the event stays queued for the main loop
        }
        SDL_Delay(10);
    }
    // Drop input made on the game window meanwhile. Key releases are kept so
    // that the state of modifier keys stays right.
    SDL_FlushEvent(SDL_EVENT_KEY_DOWN);
    SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
    SDL_FlushEvent(SDL_EVENT_MOUSE_BUTTON_DOWN);
    SDL_FlushEvent(SDL_EVENT_MOUSE_BUTTON_UP);
    return state->result;
}

//! Restores default SIGINT/SIGTERM delivery while blocked in a synchronous SDL
//! message box, whose modal loop never pumps SDL_EVENT_QUIT.
class ScopedDefaultSignals {
public:
    ScopedDefaultSignals() {
        restoreDefault(SIGINT, oldInt_, restoredInt_);
        restoreDefault(SIGTERM, oldTerm_, restoredTerm_);
    }
    ~ScopedDefaultSignals() {
        if (restoredInt_) sigaction(SIGINT, &oldInt_, nullptr);
        if (restoredTerm_) sigaction(SIGTERM, &oldTerm_, nullptr);
    }
    ScopedDefaultSignals(const ScopedDefaultSignals &) = delete;
    ScopedDefaultSignals &operator=(const ScopedDefaultSignals &) = delete;
private:
    static void restoreDefault(int sig, struct sigaction &oldAction, bool &restored) {
        if (sigaction(sig, nullptr, &oldAction) == 0 && oldAction.sa_handler != SIG_IGN) {
            struct sigaction dfl{};
            dfl.sa_handler = SIG_DFL;
            sigemptyset(&dfl.sa_mask);
            restored = (sigaction(sig, &dfl, nullptr) == 0);
        }
    }
    struct sigaction oldInt_{};
    struct sigaction oldTerm_{};
    bool restoredInt_ = false;
    bool restoredTerm_ = false;
};

//! Shows a message box, or prints the message if there is no way to display one.
void showMessage(SDL_MessageBoxFlags flags, const std::string &title, const std::string &text, SDL_Window *window) {
    ScopedDefaultSignals defaultSignals;
    if (!SDL_ShowSimpleMessageBox(flags, title.c_str(), text.c_str(), window)) {
        std::fprintf(stderr, "%s\n%s\n", title.c_str(), text.c_str());
    }
}

void showNoDialogError(const std::string &error, const std::string &hint, SDL_Window *window) {
    const std::string message =
        "The file dialog could not be opened (" + error + ").\n"
        "Install an XDG desktop portal or zenity" + hint;
    RSERR(Log::k_FLG_IO, "SystemSDL", "showNoDialogError", ("%s", message.c_str()));
    ScopedDefaultSignals defaultSignals;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ReSyndicated", message.c_str(), window);
}

std::string describeProblems(const DataValidationResult &result) {
    if (!result.bundledDataValid) {
        return "The bundled ReSyndicated data folder is missing or incomplete.";
    }
    std::string text;
    for (const auto &check : result.originalChecks) {
        if (!check.isPresent) {
            text += check.filename + ": " + check.detail + "\n";
        }
    }
    return text;
}

//! Asks for a folder until it holds valid game data or the user gives up.
bool pickDataFolder(SDL_Window *window, const std::string &initialPath, std::string &selectedPath) {
    std::string startDir = initialPath;
    while (true) {
        auto state = std::make_shared<DialogState>();
        std::error_code ec;
        if (!startDir.empty() && fs::is_directory(startDir, ec)) {
            state->startDir = fs::absolute(startDir, ec).string();
        }
        SDL_ShowOpenFolderDialog(onDialogClosed, new std::shared_ptr<DialogState>(state), window,
                                 state->startDir.empty() ? nullptr : state->startDir.c_str(), false);
        switch (waitForDialog(state)) {
        case DialogResult::Cancelled:
            return false;
        case DialogResult::Failed:
            showNoDialogError(state->error, ", or start the game with --data /path/to/DATA.", window);
            return false;
        case DialogResult::Selected:
            break;
        }

        const DataValidationResult result = verifyDataDirectories(state->path);
        if (result.isValid) {
            selectedPath = state->path;
            return true;
        }
        showMessage(SDL_MESSAGEBOX_ERROR, "Could not load game data", describeProblems(result), window);
        startDir = state->path;
    }
}

} // namespace

void showLinuxMessageBox(SDL_MessageBoxFlags flags, const std::string &title, const std::string &text, SDL_Window *window) {
    showMessage(flags, title, text, window);
}

bool showGameDataSetup(const std::string &initialPath, std::string &selectedPath) {
    // First-run setup runs before SystemSDL::initialize(). SDL counts
    // initializations, and SystemSDL's destructor calls SDL_Quit().
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL could not be initialized: %s\nUse --data /path/to/DATA to set the game data folder.\n",
                     SDL_GetError());
        return false;
    }
    showMessage(SDL_MESSAGEBOX_INFORMATION, "ReSyndicated",
                "Please choose the DATA folder from your original copy of Syndicate.", nullptr);
    return pickDataFolder(nullptr, initialPath, selectedPath);
}

bool chooseLinuxDataFolder(SDL_Window *window, const std::string &current, std::string &selected) {
    ScopedSystemCursor cursor;
    if (!pickDataFolder(window, current, selected)) {
        return false;
    }
    std::error_code ec;
    if (fs::equivalent(current, selected, ec)) {
        return false;
    }

    // Reloading drops the current game, so ask first
    const std::string text = "Reload game data from this folder?\n" + selected;
    const SDL_MessageBoxButtonData buttons[] = {
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel" },
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Reload" },
    };
    const SDL_MessageBoxData box = {
        SDL_MESSAGEBOX_INFORMATION, window, "ReSyndicated", text.c_str(), 2, buttons, nullptr
    };
    int button = 0;
    ScopedDefaultSignals defaultSignals;
    return SDL_ShowMessageBox(&box, &button) && button == 1;
}

std::string toSdlFilterPattern(const char *filterPattern) {
    const std::string patterns = filterPattern ? filterPattern : "";
    std::vector<std::string> extensions;
    for (size_t pos = 0; pos < patterns.size();) {
        const size_t end = std::min(patterns.find(';', pos), patterns.size());
        std::string ext = fs::path(patterns.substr(pos, end - pos)).extension().string();
        pos = end + 1;
        if (ext.size() < 2 || ext.find('*') != std::string::npos) continue;
        ext.erase(0, 1);
        // Both cases: the filter is case-sensitive and original files are uppercase
        std::string lower = ext;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::string upper = ext;
        std::transform(upper.begin(), upper.end(), upper.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        for (const auto &e : {lower, upper}) {
            if (std::find(extensions.begin(), extensions.end(), e) == extensions.end()) extensions.push_back(e);
        }
    }

    std::string joined;
    for (const auto &ext : extensions) {
        if (!joined.empty()) joined += ';';
        joined += ext;
    }
    return joined;
}

bool SystemSDL::browseFile(const char *title, const char *filterDesc, const char *filterPattern, fs::path &outPath) {
    auto state = std::make_shared<DialogState>();
    state->filterPattern = toSdlFilterPattern(filterPattern);
    if (!state->filterPattern.empty()) {
        state->filterDesc = filterDesc ? filterDesc : state->filterPattern;
        state->filters.push_back({ state->filterDesc.c_str(), state->filterPattern.c_str() });
    }
    state->filters.push_back({ "All files", "*" });

    ScopedSystemCursor cursor;
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, state->filters.data());
    SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, static_cast<Sint64>(state->filters.size()));
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, pWindow_);
    if (title) SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, title);
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, onDialogClosed,
                                     new std::shared_ptr<DialogState>(state), props);
    const DialogResult result = waitForDialog(state);
    SDL_DestroyProperties(props);

    if (result == DialogResult::Failed) {
        showNoDialogError(state->error, ".", pWindow_);
    }
    if (result != DialogResult::Selected) {
        return false;
    }
    outPath = state->path;
    return true;
}

int getLinuxShortcutCommand(const SDL_KeyboardEvent &keyEvt) {
    // Only the left Alt key: the right one is AltGr on many layouts.
    const bool ctrl = (keyEvt.mod & SDL_KMOD_CTRL) != 0;
    const bool alt = (keyEvt.mod & SDL_KMOD_LALT) != 0;
    const bool shift = (keyEvt.mod & SDL_KMOD_SHIFT) != 0;
    const SDL_Keycode key = keyEvt.key;

    if (ctrl && !alt && !shift) {
        if (key == SDLK_COMMA) return 1002;                                    // Settings
        if (key == SDLK_Q) return 1001;                                        // Quit
    } else if (alt && !ctrl && !shift) {
        if (key >= SDLK_1 && key <= SDLK_4) return 2001 + static_cast<int>(key - SDLK_1); // Window size
        switch (key) {
        case SDLK_Z: // Cycles through the menu's zoom levels: 0.5x, 1x, 1.5x and 2x
            if (g_mapZoom < 0.99) return 4001;
            if (g_mapZoom < 1.49) return 4002;
            if (g_mapZoom < 1.99) return 4003;
            return 4005;
        case SDLK_C: return 5001;                                              // Tile coordinates
        case SDLK_P: return 5002;                                              // Agent paths
        case SDLK_S: return 5003;                                              // Stats
        case SDLK_O: return 5004;                                              // Panning while paused
        case SDLK_H: return 6001;                                              // About
        default: break;
        }
    } else if (alt && shift && !ctrl) {
        if (key >= SDLK_1 && key <= SDLK_6) return 3001 + static_cast<int>(key - SDLK_1); // Campaign cheats
        if (key == SDLK_I) return 3007;                                        // Invulnerability
    }
    return 0;
}

void showGameAboutDialog(SDL_Window *window) {
    ScopedSystemCursor cursor;
    showMessage(SDL_MESSAGEBOX_INFORMATION, "About ReSyndicated",
        "ReSyndicated " RS_VERSION_STRING "\n\n"
        "Ctrl+,\tChange the DATA folder\n"
        "Ctrl+Q\tQuit\n"
        "F11\tFullscreen\n"
        "Alt+1 to Alt+4\tWindow size 1x to 4x\n"
        "Alt+Z\tCycle map zoom\n"
        "+ / -\tSound volume (with Shift: music)\n"
        "F9 / F10\tMute music / sound\n"
        "Alt+C / P / S\tShow coordinates / paths / stats\n"
        "Alt+O\tAllow panning while paused\n"
        "Alt+H\tThis help", window);
}

} // namespace rs_eng
