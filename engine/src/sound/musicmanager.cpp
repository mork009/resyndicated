/*
 *  ReSyndicated - a modernized game engine and full map/mission editor for the
 *  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
 *  project, FreeSynd.
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "rs-engine/sound/musicmanager.h"

#include <algorithm>

#include "rs-engine/appcontext.h"
#include "rs-engine/system/system.h"
#include "rs-utils/io/file.h"
#include "rs-utils/log/log.h"

namespace rs_eng {

MusicManager::MusicManager()
{
    savedVolume_ = 100;
    muted_ = false;
    audio_ = NULL;
    disabled_ = false;
    currentFile_ = kMusicFileNoFile;
    currentSong_ = kMusicSongNoSong;
}

MusicManager::~MusicManager()
{
}

bool MusicManager::isAudioInitialized() {
    return audio_ != NULL && audio_->isInitialized();
}

bool MusicManager::canUseAudio() {
    return !disabled_ && isAudioInitialized();
}

void MusicManager::initialize(bool disabled, Audio* audio)
{
    LOG(Log::k_FLG_SND, "MusicManager", "initialize", ("Initialize MusicManager..."))
    audio_ = audio;
    disabled_ = disabled;
    currentFile_ = kMusicFileNoFile;
    currentSong_ = kMusicSongNoSong;
    if (disabled_) {
        RSINFO(Log::k_FLG_SND, "MusicManager", "initialize", ("Music will be disabled\n"))
    }
    savedVolume_ = std::clamp(g_Ctx.getMusicVolume(), 0, getMaxVolume());
    muted_ = g_Ctx.isMusicMuted();
    if (canUseAudio()) {
        audio_->setMusicVolume(muted_ ? 0 : savedVolume_);
        LOG(Log::k_FLG_SND, "MusicManager", "initialize", ("Music initialized"))
    }
    if (System::singletonPtr()) {
        g_System.syncAudioMenuState();
    }
}

/*!
 * Play the given track.
 * @param song 
 * @param loops True to loop indefinetly
 */
void MusicManager::playSong(MusicSong song, bool loopForEver) {
    if (!disabled_) {
        if (currentSong_ == song) {
            return;
        }

        int songNb;

        MusicFile fileToOpen = (song == kMusicSongIntro) ? kMusicFileIntro : kMusicFileGame;
        std::string fullFilename = rs_utl::File::getOriginalDataFullPath(
                                                    (song == kMusicSongIntro) ? "INTRO.XMI" : "SYNGAME.XMI", 
                                                    true);

        if (currentFile_ != fileToOpen && !audio_->openFile(fullFilename)) {
            RSERR(Log::k_FLG_SND, "MusicManager", "playSong", ("Cannot open file %s\n", fullFilename.c_str()))
            return;
        }
        
        switch (song)
        {
        case kMusicSongIntro:
            songNb = 0;
            break;
        case kMusicSongAssassinate:
            songNb = 0;
            break;
        case kMusicSongDanger:
            songNb = 1;
            break;
        case kMusicSongGameCompleted:
            songNb = 2;
            break;
        case kMusicSongMissionCompleted:
            songNb = 4;
            break;
        case kMusicSongMissionFailed:
            songNb = 3;
            break;
        default:
            songNb = 0;
            break;
        }
        
        currentSong_ = song;
        currentFile_ = fileToOpen;
        audio_->playMusic(songNb, loopForEver);
    }
}

/*!
 * Stop the track that is playing
 */
void MusicManager::stopCurrentSong() {
    audio_->stopMusic();
    currentSong_ = kMusicSongNoSong;
}

/*!
 * @brief 
 */
void MusicManager::pause() {
    audio_->pauseMusic();
}

/*!
 * @brief 
 */
void MusicManager::resume() {
    audio_->resumeMusic();
}

int MusicManager::getMaxVolume() const {
    return audio_ ? audio_->getMaxVolume() : 128;
}

int MusicManager::getVolumePercent() const {
    const int safeMax = std::max(1, getMaxVolume());
    return std::clamp((savedVolume_ * 100 + safeMax / 2) / safeMax, 0, 100);
}

void MusicManager::setVolume(int volume) {
    if (canUseAudio()) {
        savedVolume_ = std::clamp(volume, 0, audio_->getMaxVolume());
        audio_->setMusicVolume(muted_ ? 0 : savedVolume_);
        g_Ctx.updateMusicVolume(savedVolume_);
        if (System::singletonPtr()) {
            g_System.syncAudioMenuState();
        }
    }
}

void MusicManager::setVolumePercent(int percentage) {
    if (!canUseAudio()) {
        return;
    }
    const int clampedPct = std::clamp(percentage, 0, 100);
    if (clampedPct > 0 && muted_) {
        muted_ = false;
        g_Ctx.updateMusicMuted(false);
    }
    const int vol = (clampedPct * audio_->getMaxVolume() + 50) / 100;
    setVolume(vol);
}

int MusicManager::getVolume() {
    if (canUseAudio()) {
        return audio_->getMusicVolume();
    } else {
        return 0;
    }
}

/*!
 * Increase volume with the given percentage (0-100).
 * Unmutes music if currently muted. Cannot be higher than max volume.
 * @param percentage 
 * @return the new volume
 */
int MusicManager::increaseVolume(int percentage) {
    if (!canUseAudio()) {
        return getVolume();
    }
    if (muted_) {
        muted_ = false;
        g_Ctx.updateMusicMuted(false);
    }
    int incr = percentage * audio_->getMaxVolume() / 100;
    if (incr <= 0 && percentage > 0) {
        incr = 1;
    }
    setVolume(savedVolume_ + incr);
    return getVolume();
}


/*!
 * Decrease volume with the given percentage (0-100).
 * Cannot be lower than zero.
 * @param percentage 
 * @return the new volume
 */
int MusicManager::decreaseVolume(int percentage) {
    if (!canUseAudio()) {
        return getVolume();
    }
    int decr = percentage * audio_->getMaxVolume() / 100;
    if (decr <= 0 && percentage > 0) {
        decr = 1;
    }
    setVolume(std::max(0, savedVolume_ - decr));
    return getVolume();
}

/*!
* Turns the music on/off and persists mute state.
*/
void MusicManager::toggleMusic() {
    if (canUseAudio()) {
        muted_ = !muted_;
        if (muted_) {
            LOG(Log::k_FLG_SND, "MusicManager", "toggleMusic", ("Turning music off (volume before was %d)", savedVolume_))
            audio_->setMusicVolume(0);
        } else {
            LOG(Log::k_FLG_SND, "MusicManager", "toggleMusic", ("Turning music on (volume is %d)", savedVolume_))
            audio_->setMusicVolume(savedVolume_);
        }
        g_Ctx.updateMusicMuted(muted_);
        g_Ctx.updateMusicVolume(savedVolume_);
        if (System::singletonPtr()) {
            g_System.syncAudioMenuState();
        }
    }
}
}