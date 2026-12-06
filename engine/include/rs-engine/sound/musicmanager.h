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

#ifndef MUSICMANAGER_H
#define MUSICMANAGER_H

#include <vector>
#include <memory>

#include "rs-utils/common.h"
#include "rs-utils/misc/singleton.h"
#include "rs-engine/sound/audio.h"

namespace rs_eng {

/*!
* Music manager class.
*/
class MusicManager : public Singleton < MusicManager > {
public:

    /*!
     * The different files used for music
     */
    enum MusicFile {
        kMusicFileIntro,
        kMusicFileGame,
        kMusicFileNoFile
    };

    /*!
     * This is the list of tracks throughout the game.
     */
    enum MusicSong {
        kMusicSongIntro,
        kMusicSongAssassinate,
        kMusicSongDanger,
        kMusicSongGameCompleted,
        kMusicSongMissionFailed,
        kMusicSongMissionCompleted,
        kMusicSongNoSong = -1
    };

    MusicManager();
    ~MusicManager();

    void initialize(bool disabled, Audio* audio);

    //! Plays the given song with possibility to loop
    void playSong(MusicSong song, bool loopForEver = false);
    //! Stop playing the current song
    void stopCurrentSong();
    //! Pause the current song
    void pause();
    //! Resume the song
    void resume();

    //! Sets the music volume to the given level
    void setVolume(int volume);
    //! Sets the music volume to the given percentage (0-100), unmuting if non-zero
    void setVolumePercent(int percentage);
    //! Returns the current effective volume
    int getVolume();
    //! Returns the configured unmuted volume level
    int getSavedVolume() const { return savedVolume_; }
    //! Returns the configured unmuted volume as a percentage (0-100)
    int getVolumePercent() const;
    //! Returns the maximum volume supported by the audio backend
    int getMaxVolume() const;
    //! Returns whether music is muted
    bool isMuted() const { return muted_; }
    //! Returns whether music playback is disabled
    bool isDisabled() const { return disabled_; }
    //! Increase volume with the given percentage (0-100)
    int increaseVolume(int percentage = 10);
    //! Decrease volume with the given percentage (0-100)
    int decreaseVolume(int percentage = 10);
    //! Mute / unmute the music
    void toggleMusic();

protected:
    bool isAudioInitialized();
    bool canUseAudio();

protected:
    //! store the current loaded file
    MusicFile currentFile_;
    //! store the currently playing song
    MusicSong currentSong_;
    /*!
    * Saves the configured music volume level so
    * we can restore it after an unmute or restart.
    */
    int savedVolume_;
    bool muted_;
    bool disabled_;
    Audio* audio_;
};

};

#define g_MusicMgr   rs_eng::MusicManager::singleton()

#endif
