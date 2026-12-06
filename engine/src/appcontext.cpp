/*
 *  ReSyndicated - a modernized game engine and full map/mission editor for the
 *  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
 *  project, FreeSynd.
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2013, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "rs-engine/appcontext.h"

#include <algorithm>
#include <cmath>
#include <locale>
#include <format>

#include "rs-utils/io/file.h"
#include "rs-utils/io/resyndconfig.h"
#include "rs-utils/log/log.h"
#include "rs-engine/system/system.h"

namespace rs_eng {

AppContext::AppContext() {
    time_for_click_ = 80;
    playIntro_ = true;
    language_ = NULL;
    curr_language_ = ENGLISH;
    soundVolume_ = 100;
    musicVolume_ = 100;
    soundMuted_ = false;
    musicMuted_ = false;
    menu_animation_speed_ = 1.5;
    pause_panning_ = false;
    window_width_ = 0;
    window_height_ = 0;
    map_zoom_ = 1.0;
}

AppContext::~AppContext() {
    if (language_) {
        delete language_;
        language_ = NULL;
    }
}

/*!
 * Read configuration in resynd.conf
 * @param confFolder Directory containing resynd.conf (empty for default ~/.resynd)
 * @throw InitializationFailedException if any problem during reading config file
 */
void AppContext::readConfiguration(const std::string& confFolder) {
    // ReSyndicated data files are bundled with the executable build
    rs_utl::File::setResyndDataFolder("");

    readOrCreateResyndConf(confFolder);
}

/*!
 * \param confFolder const std::string& Only set if there was a CLI param
 * @throw InitializationFailedException if any problem during reading config file
 */
void AppContext::readOrCreateResyndConf(const std::string& confFolder) {
    if (!rs_utl::File::getOrCreateUserConfFolder(confFolder)) {
        throw InitializationFailedException(
                std::format("Failed to read configuration in folder: {}", confFolder));
    }

    fs::path confFullpath;
    const bool confExist = rs_utl::File::getResyndConfFullPath(confFullpath);

    rs_utl::ResyndConfig cfg;
    if (confExist) {
        RSINFO(Log::k_FLG_IO, "AppContext", "readOrCreateResyndConf", ("Reading configuration from existing file: %s", confFullpath.string().c_str()));
        if (!cfg.load(confFullpath)) {
            throw InitializationFailedException("Failed to read resynd.conf");
        }
    }

    const bool needsGameInit = !confExist
        || !cfg.hasSection("Game")
        || !cfg.hasKey("Game", "play_intro")
        || !cfg.hasKey("Game", "time_for_click");

    playIntro_ = cfg.getBool("Game", "play_intro", true);
    test_files_ = cfg.getBool("Game", "test_data", true);
    soundVolume_ = std::clamp(cfg.getInt("Game", "sound_volume", 100), 0, 128);
    musicVolume_ = std::clamp(cfg.getInt("Game", "music_volume", 100), 0, 128);
    soundMuted_ = cfg.getBool("Game", "sound_muted", false);
    musicMuted_ = cfg.getBool("Game", "music_muted", false);
    const int languageID = cfg.getInt("Game", "language", 0);
    time_for_click_ = cfg.getUInt("Game", "time_for_click", 80u);
    menu_animation_speed_ = cfg.getDouble("Game", "menu_animation_speed", 1.5);
    window_width_ = cfg.getInt("Game", "window_width", 0);
    window_height_ = cfg.getInt("Game", "window_height", 0);
    map_zoom_ = cfg.getDouble("Game", "map_zoom", 1.0);
    if (!std::isfinite(map_zoom_) || map_zoom_ < 0.5 || map_zoom_ > 4.0) {
        map_zoom_ = 1.0;
    }

    std::string defaultSaveDir;
    rs_utl::File::getDefaultSaveFolder(defaultSaveDir);
    std::string saveDataDir = cfg.getString("Game", "save_data_dir", defaultSaveDir);
    if (saveDataDir.empty()) {
        saveDataDir = defaultSaveDir;
    }
    rs_utl::File::upsertSaveDataFolder(saveDataDir);

    std::string confDataDir = cfg.getString("Paths", "data_dir", "");
    if (!confDataDir.empty()) {
        rs_utl::File::setOriginalDataFolder(confDataDir);
    }
    data_signature_ = cfg.getString("Paths", "data_signature", "");

    if (needsGameInit) {
        RSINFO(Log::k_FLG_IO, "AppContext", "readOrCreateResyndConf", ("Initializing configuration file in %s\n", confFullpath.string().c_str()));
        if (!cfg.hasKey("Paths", "data_dir")) {
            cfg.setString("Paths", "data_dir", confDataDir);
        }
        if (!data_signature_.empty() && !cfg.hasKey("Paths", "data_signature")) {
            cfg.setString("Paths", "data_signature", data_signature_);
        }
        cfg.setBool("Game", "play_intro", playIntro_);
        cfg.setBool("Game", "test_data", test_files_);
        cfg.setInt("Game", "language", languageID);
        cfg.setString("Game", "save_data_dir", saveDataDir);
        cfg.setInt("Game", "sound_volume", soundVolume_);
        cfg.setInt("Game", "music_volume", musicVolume_);
        cfg.setBool("Game", "sound_muted", soundMuted_);
        cfg.setBool("Game", "music_muted", musicMuted_);
        cfg.setUInt("Game", "time_for_click", time_for_click_);
        cfg.setDouble("Game", "menu_animation_speed", menu_animation_speed_);
        cfg.setInt("Game", "window_width", window_width_ > 0 ? window_width_ : rs_eng::kScreenWidth);
        cfg.setInt("Game", "window_height", window_height_ > 0 ? window_height_ : rs_eng::kScreenHeight);
        cfg.setDouble("Game", "map_zoom", map_zoom_);

        if (!cfg.save(confFullpath)) {
            throw InitializationFailedException(std::format("Failed to update configuration in file: {}", confFullpath.string()));
        }
    }

    readLanguage(languageID);
}

/*!
 * Loads the right language file based on the given language id.
 * If id is 0, then look in the CTYPE category of the system Locale,
 * to find the language. By default, the language is English.
 * @param languageId const int
 * @throw InitializationFailedException if any problem during reading language file
 *
 */
void AppContext::readLanguage(const int languageId) {
    std::string filename;
        
    switch (languageId) {
    case 1:
        curr_language_ = rs_eng::FRENCH;
        break;
    case 2:
        curr_language_ = rs_eng::ITALIAN;
        break;
    case 3:
        curr_language_ = rs_eng::GERMAN;
        break;
    case 4:
        curr_language_ = rs_eng::ENGLISH;
        break;
    default: // In this case, we use the OS locale to define the language
        curr_language_ = g_System.getLanguageFromSystem();
        break;
    }

    switch (curr_language_) {
        case rs_eng::FRENCH:
            filename = "lang/french.lng";
            break;
        case rs_eng::ITALIAN:
            filename = "lang/italian.lng";
            break;
        case rs_eng::GERMAN:
            filename = "lang/german.lng";
            break;
        default:
            filename = "lang/english.lng";
            break;
    }

    try {
        language_ = new ConfigFile(rs_utl::File::getResyndDataFullPath(filename));
    } catch (...) {
        language_ = NULL;
        throw InitializationFailedException(std::format("Unable to load language file : {}", filename));
    }
}

std::string AppContext::getMessage(const std::string & id) {
    std::string msg;
    getMessage(id, msg);
    return msg;
}

void AppContext::getMessage(const std::string & id, std::string & msg) {
    if (!language_ || !language_->readInto(msg, id)) {
        msg = "?";
    }
}

/*!
 * Set the play intro parameter in the config file.
 * \param files
 */
void AppContext::updateIntroFlag() {
    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    LOG(Log::k_FLG_IO, "AppContext", "updateIntroFlag", ("Setting play_intro to false in %s", confPath.c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setBool("Game", "play_intro", false);
    cfg.save(confPath);
}

void AppContext::deactivateTestFlag() {
    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    LOG(Log::k_FLG_IO, "AppContext", "deactivateTestFlag", ("Setting test_data to false in %s", confPath.c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setBool("Game", "test_data", false);
    cfg.save(confPath);
}

/*!
 * Update the sound_volume parameter in the config file 
 * @param volume new volume. Clamped to [0, 128]
 */
void AppContext::updateSoundVolume(int volume) {
    if (volume < 0) {
        return;
    }
    volume = std::clamp(volume, 0, 128);
    soundVolume_ = volume;

    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    if (confPath.empty()) {
        return;
    }
    LOG(Log::k_FLG_IO, "AppContext", "updateSoundVolume", ("Updating sound volume to %d in %s", volume, confPath.string().c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setInt("Game", "sound_volume", volume);
    cfg.save(confPath);
}

/*!
 * Update the music_volume parameter in the config file 
 * @param volume new volume. Clamped to [0, 128]
 */
void AppContext::updateMusicVolume(int volume) {
    if (volume < 0) {
        return;
    }
    volume = std::clamp(volume, 0, 128);
    musicVolume_ = volume;

    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    if (confPath.empty()) {
        return;
    }
    LOG(Log::k_FLG_IO, "AppContext", "updateMusicVolume", ("Updating music volume to %d in %s", volume, confPath.string().c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setInt("Game", "music_volume", volume);
    cfg.save(confPath);
}

/*!
 * Update the sound_muted parameter in the config file
 * @param muted true if sound effects are muted
 */
void AppContext::updateSoundMuted(bool muted) {
    soundMuted_ = muted;

    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    if (confPath.empty()) {
        return;
    }
    LOG(Log::k_FLG_IO, "AppContext", "updateSoundMuted", ("Updating sound_muted to %d in %s", muted ? 1 : 0, confPath.string().c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setBool("Game", "sound_muted", muted);
    cfg.save(confPath);
}

/*!
 * Update the music_muted parameter in the config file
 * @param muted true if music is muted
 */
void AppContext::updateMusicMuted(bool muted) {
    musicMuted_ = muted;

    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    if (confPath.empty()) {
        return;
    }
    LOG(Log::k_FLG_IO, "AppContext", "updateMusicMuted", ("Updating music_muted to %d in %s", muted ? 1 : 0, confPath.string().c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setBool("Game", "music_muted", muted);
    cfg.save(confPath);
}

void AppContext::updateWindowSize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    window_width_ = width;
    window_height_ = height;

    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    if (confPath.empty()) {
        return;
    }
    LOG(Log::k_FLG_IO, "AppContext", "updateWindowSize", ("Updating window size to %dx%d in %s", width, height, confPath.string().c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setInt("Game", "window_width", width);
    cfg.setInt("Game", "window_height", height);
    cfg.save(confPath);
}

void AppContext::updateMapZoom(double zoom) {
    if (!std::isfinite(zoom) || zoom <= 0.0) {
        return;
    }
    zoom = std::clamp(zoom, 0.5, 4.0);
    map_zoom_ = zoom;

    std::filesystem::path confPath;
    rs_utl::File::getResyndConfFullPath(confPath);
    if (confPath.empty()) {
        return;
    }
    LOG(Log::k_FLG_IO, "AppContext", "updateMapZoom", ("Updating map zoom to %.2f in %s", zoom, confPath.string().c_str()))
    rs_utl::ResyndConfig cfg;
    cfg.load(confPath);
    cfg.setDouble("Game", "map_zoom", zoom);
    cfg.save(confPath);
}

}
