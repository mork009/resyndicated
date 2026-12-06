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

#ifndef SOUNDMANAGER_H
#define SOUNDMANAGER_H

#include <vector>
#include <memory>
#include <unordered_map>
#include <chrono>

#include "rs-utils/common.h"
#include "rs-utils/misc/singleton.h"
#include "rs-engine/sound/sound.h"
#include "rs-engine/sound/audio.h"

namespace rs_eng {

/*!
 * Sound manager class.
 */
class SoundManager : public Singleton < SoundManager > {
public:
    enum SampleSet {
        SAMPLES_INTRO,
        SAMPLES_GAME
    };

    SoundManager();
    ~SoundManager();

    //! Loads the sounds for the game and possibly for the intro
    void initialize(Audio* audio, bool disabled, bool doLoadIntroSounds);

    //! Return the number of sounds loaded for the intro
    size_t getNumberOfIntroSounds() { return introSounds_.size(); }
    //! Return the number of sounds loaded for the game
    size_t getNumberOfGameSounds() { return sounds_.size(); }

    //! Plays the sound a number a time on the given channel
    void play(size_t sample, int channel = -1, int loops = 0);
    //! Plays the sound a number a time on the given channel
    void playIntro(size_t sample, int channel = -1, int loops = 0);
    //! Stops a channel or all channel if -1
    void stop(int channel = -1);

    //! Sets the sound volume to the given level
    void setVolume(int volume);
    //! Sets the sound volume to the given percentage (0-100), unmuting if non-zero
    void setVolumePercent(int percentage);
    //! Returns the current effective volume
    int getVolume();
    //! Returns the configured unmuted volume level
    int getSavedVolume() const { return savedVolume_; }
    //! Returns the configured unmuted volume as a percentage (0-100)
    int getVolumePercent() const;
    //! Returns the maximum volume supported by the audio backend
    int getMaxVolume() const;
    //! Returns whether sound effects are muted
    bool isMuted() const { return muted_; }
    //! Returns whether sound playback is disabled
    bool isDisabled() const { return disabled_; }
    //! Increase volume with the given percentage (0-100)
    int increaseVolume(int percentage = 10);
    //! Decrease volume with the given percentage (0-100)
    int decreaseVolume(int percentage = 10);
    //! Mute / unmute the sound
    void toggleSound();

    //! Clear sound playback debouncing timestamps
    void clearPlayStats() { lastPlayedTime_.clear(); }

protected:
    Sound *soundFromInGame(size_t sample);
    Sound *soundFromIntro(size_t sample);

    void loadSounds(SampleSet set);

    void loadSounds(const std::string &tabFile, const std::string &datFile, std::vector<std::unique_ptr<Sound>> &sounds, std::unique_ptr<Sound> *pAirStrikeOut = nullptr);
    bool canUseAudio();

protected:
    const int tabentry_startoffset_;
    const int tabentry_offset_;
    //!Store the sounds that are used during the game
    std::vector<std::unique_ptr<Sound>> sounds_;
    //! Store the sounds used only for the intro
    std::vector<std::unique_ptr<Sound>> introSounds_;
    /*!
     * Saves the configured sound volume level so
     * we can restore it after an unmute or restart.
     */
    int savedVolume_{100};
    bool muted_{false};
    bool disabled_{false};
    Audio *audio_{nullptr};
    std::unordered_map<size_t, std::chrono::steady_clock::time_point> lastPlayedTime_;
};

}

#define g_SoundMgr   rs_eng::SoundManager::singleton()

#endif
