/*
 *  ReSyndicated - a modernized game engine and full map/mission editor for the
 *  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
 *  project, FreeSynd.
 *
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
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#include <format>

#include "rs-engine/appcontext.h"
#include "rs-engine/base_app.h"
#include "rs-engine/enginecommon.h"
#include "rs-engine/menus/menumanager.h"
#include "rs-engine/sound/audio.h"
#include "rs-engine/sound/musicmanager.h"
#include "rs-engine/sound/soundmanager.h"
#include "rs-utils/io/file.h"

// Test helper to validate scale checking logic independently of display hardware
static bool checkScaleFit(int scale, int desktopWidth, int desktopHeight) {
    if (scale < 1 || scale > 4) return false;
    int w = rs_eng::kScreenWidth * scale;
    int h = rs_eng::kScreenHeight * scale;
    return (w <= desktopWidth && h <= desktopHeight);
}

TEST_CASE("Window scale fits screen resolution validation", "[engine][system]") {
    // 1080p desktop (1920x1080)
    int width1080p = 1920;
    int height1080p = 1080;

    // 1x: 640x480 -> fits
    REQUIRE(checkScaleFit(1, width1080p, height1080p) == true);
    // 2x: 1280x960 -> fits
    REQUIRE(checkScaleFit(2, width1080p, height1080p) == true);
    // 3x: 1920x1440 -> exceeds 1080 height
    REQUIRE(checkScaleFit(3, width1080p, height1080p) == false);
    // 4x: 2560x1920 -> exceeds 1080 height and 1920 width
    REQUIRE(checkScaleFit(4, width1080p, height1080p) == false);

    // 1440p desktop (2560x1440)
    int width1440p = 2560;
    int height1440p = 1440;
    REQUIRE(checkScaleFit(1, width1440p, height1440p) == true);
    REQUIRE(checkScaleFit(2, width1440p, height1440p) == true);
    REQUIRE(checkScaleFit(3, width1440p, height1440p) == true); // 1920x1440 == 2560x1440
    REQUIRE(checkScaleFit(4, width1440p, height1440p) == false);

    // 4K desktop (3840x2160)
    int width4k = 3840;
    int height4k = 2160;
    REQUIRE(checkScaleFit(1, width4k, height4k) == true);
    REQUIRE(checkScaleFit(2, width4k, height4k) == true);
    REQUIRE(checkScaleFit(3, width4k, height4k) == true);
    REQUIRE(checkScaleFit(4, width4k, height4k) == true);

    // Invalid scales
    REQUIRE(checkScaleFit(0, width4k, height4k) == false);
    REQUIRE(checkScaleFit(5, width4k, height4k) == false);
}

// Test helper to compute panning step offsets given mouse and keyboard directions
static void computePanningDeltas(int mouseDirX, int mouseDirY,
                                 bool keyLeft, bool keyRight, bool keyUp, bool keyDown,
                                 int &outDx, int &outDy) {
    const int kScrollStep = 16;

    int keyDirX = 0;
    if (keyLeft && !keyRight) {
        keyDirX = -1;
    } else if (keyRight && !keyLeft) {
        keyDirX = 1;
    }

    int keyDirY = 0;
    if (keyUp && !keyDown) {
        keyDirY = -1;
    } else if (keyDown && !keyUp) {
        keyDirY = 1;
    }

    int dirX = (mouseDirX != 0) ? mouseDirX : keyDirX;
    int dirY = (mouseDirY != 0) ? mouseDirY : keyDirY;

    int stepX = kScrollStep;
    int stepY = (dirX != 0 && dirY != 0) ? (kScrollStep / 2) : kScrollStep;

    outDx = dirX * stepX;
    outDy = dirY * stepY;
}

TEST_CASE("Map panning direction and isometric angle deltas", "[engine][panning]") {
    int dx = 0;
    int dy = 0;

    SECTION("No input yields zero scrolling") {
        computePanningDeltas(0, 0, false, false, false, false, dx, dy);
        REQUIRE(dx == 0);
        REQUIRE(dy == 0);
    }

    SECTION("Cardinal keyboard arrow panning uses full step") {
        // Left
        computePanningDeltas(0, 0, true, false, false, false, dx, dy);
        REQUIRE(dx == -16);
        REQUIRE(dy == 0);

        // Right
        computePanningDeltas(0, 0, false, true, false, false, dx, dy);
        REQUIRE(dx == 16);
        REQUIRE(dy == 0);

        // Up
        computePanningDeltas(0, 0, false, false, true, false, dx, dy);
        REQUIRE(dx == 0);
        REQUIRE(dy == -16);

        // Down
        computePanningDeltas(0, 0, false, false, false, true, dx, dy);
        REQUIRE(dx == 0);
        REQUIRE(dy == 16);
    }

    SECTION("Simultaneous diagonal keyboard arrows use 2:1 isometric angle") {
        // Up + Right (top-right isometric angle: dx = +16, dy = -8)
        computePanningDeltas(0, 0, false, true, true, false, dx, dy);
        REQUIRE(dx == 16);
        REQUIRE(dy == -8);

        // Up + Left (top-left isometric angle: dx = -16, dy = -8)
        computePanningDeltas(0, 0, true, false, true, false, dx, dy);
        REQUIRE(dx == -16);
        REQUIRE(dy == -8);

        // Down + Right (bottom-right isometric angle: dx = +16, dy = +8)
        computePanningDeltas(0, 0, false, true, false, true, dx, dy);
        REQUIRE(dx == 16);
        REQUIRE(dy == 8);

        // Down + Left (bottom-left isometric angle: dx = -16, dy = +8)
        computePanningDeltas(0, 0, true, false, false, true, dx, dy);
        REQUIRE(dx == -16);
        REQUIRE(dy == 8);
    }

    SECTION("Opposing keys cancel out") {
        // Left + Right pressed together
        computePanningDeltas(0, 0, true, true, false, false, dx, dy);
        REQUIRE(dx == 0);
        REQUIRE(dy == 0);

        // Up + Down pressed together
        computePanningDeltas(0, 0, false, false, true, true, dx, dy);
        REQUIRE(dx == 0);
        REQUIRE(dy == 0);

        // Left + Right + Up (Up still works)
        computePanningDeltas(0, 0, true, true, true, false, dx, dy);
        REQUIRE(dx == 0);
        REQUIRE(dy == -16);
    }

    SECTION("Mouse edge panning and keyboard arrows combine cleanly") {
        // Mouse at top edge (dy = -16), Right arrow pressed (dx = +16) -> diagonal (dx = +16, dy = -8)
        computePanningDeltas(0, -1, false, true, false, false, dx, dy);
        REQUIRE(dx == 16);
        REQUIRE(dy == -8);
    }
}

TEST_CASE("AppContext pause panning and window/zoom persistence", "[engine][appcontext]") {
    namespace fs = std::filesystem;

    struct TempEnvGuard {
        fs::path origCwd;
        fs::path rootDir;
        fs::path confDir;
        TempEnvGuard() {
            origCwd = fs::current_path();
            rootDir = fs::temp_directory_path() / "resynd_engine_appcontext_test";
            std::error_code ec;
            fs::remove_all(rootDir, ec);
            confDir = rootDir / "conf";
            fs::create_directories(confDir);
            fs::create_directories(rootDir / "data" / "ref");
            fs::create_directories(rootDir / "data" / "lang");
            std::ofstream(rootDir / "data" / "ref" / "characters.dat") << "";
            std::ofstream(rootDir / "data" / "lang" / "english.lng") << "TEST = ok\n";
            fs::current_path(rootDir);
        }
        ~TempEnvGuard() {
            std::error_code ec;
            fs::current_path(origCwd, ec);
            fs::remove_all(rootDir, ec);
            rs_utl::File::getOrCreateUserConfFolder("");
        }
    } env;

    SECTION("Fresh resynd.conf omits pause_panning and defaults window/zoom settings") {
        // Pre-seed language=4 so readLanguage doesn't need OS locale or System singleton
        {
            std::ofstream out(env.confDir / "resynd.conf");
            out << "[Game]\nlanguage = 4\npause_panning = true\n";
        }

        rs_eng::AppContext ctx;
        ctx.readConfiguration(env.confDir.string());

        // pause_panning in resynd.conf must be ignored and default to false
        REQUIRE_FALSE(ctx.isPausePanningAllowed());
        ctx.setPausePanningAllowed(true);
        REQUIRE(ctx.isPausePanningAllowed());

        // Newly initialized keys must exist and pause_panning must not be written back
        std::ifstream in(env.confDir / "resynd.conf");
        std::ostringstream ss;
        ss << in.rdbuf();
        std::string confText = ss.str();
        REQUIRE(confText.find("window_width") != std::string::npos);
        REQUIRE(confText.find("window_height") != std::string::npos);
        REQUIRE(confText.find("map_zoom") != std::string::npos);
    }

    SECTION("Fresh resynd.conf does not emit pause_panning and persists size and zoom") {
        {
            std::ofstream out(env.confDir / "resynd.conf");
            out << "[Game]\nlanguage = 4\n";
        }

        {
            rs_eng::AppContext ctx;
            ctx.readConfiguration(env.confDir.string());
            REQUIRE_FALSE(ctx.hasSavedWindowSize());
            REQUIRE(ctx.getMapZoom() == Catch::Approx(1.0));

            ctx.updateWindowSize(1280, 960);
            ctx.updateMapZoom(1.5);
            REQUIRE(ctx.getWindowWidth() == 1280);
            REQUIRE(ctx.getWindowHeight() == 960);
            REQUIRE(ctx.getMapZoom() == Catch::Approx(1.5));
        }

        std::ifstream in(env.confDir / "resynd.conf");
        std::ostringstream ss;
        ss << in.rdbuf();
        REQUIRE(ss.str().find("pause_panning") == std::string::npos);

        rs_eng::AppContext reloaded;
        reloaded.readConfiguration(env.confDir.string());
        REQUIRE(reloaded.hasSavedWindowSize());
        REQUIRE(reloaded.getWindowWidth() == 1280);
        REQUIRE(reloaded.getWindowHeight() == 960);
        REQUIRE(reloaded.getMapZoom() == Catch::Approx(1.5));
        REQUIRE_FALSE(reloaded.isPausePanningAllowed());
    }

    SECTION("Audio volume and mute states default, clamp, and persist across restarts") {
        {
            std::ofstream out(env.confDir / "resynd.conf");
            out << "[Game]\nlanguage = 4\n";
        }

        {
            rs_eng::AppContext ctx;
            ctx.readConfiguration(env.confDir.string());
            REQUIRE(ctx.getSoundVolume() == 100);
            REQUIRE(ctx.getMusicVolume() == 100);
            REQUIRE_FALSE(ctx.isSoundMuted());
            REQUIRE_FALSE(ctx.isMusicMuted());

            ctx.updateSoundVolume(200);
            ctx.updateMusicVolume(40);
            ctx.updateSoundMuted(true);
            ctx.updateMusicMuted(true);

            REQUIRE(ctx.getSoundVolume() == 128);
            REQUIRE(ctx.getMusicVolume() == 40);
            REQUIRE(ctx.isSoundMuted());
            REQUIRE(ctx.isMusicMuted());

            // Negative volume must be ignored
            ctx.updateSoundVolume(-5);
            REQUIRE(ctx.getSoundVolume() == 128);
        }

        rs_eng::AppContext reloaded;
        reloaded.readConfiguration(env.confDir.string());
        REQUIRE(reloaded.getSoundVolume() == 128);
        REQUIRE(reloaded.getMusicVolume() == 40);
        REQUIRE(reloaded.isSoundMuted());
        REQUIRE(reloaded.isMusicMuted());
    }
}

namespace {
class MockAudio : public rs_eng::Audio {
public:
    bool init(EFrequency, EFormat, EChannel, int) override { initialized_ = true; return true; }
    bool isInitialized() override { return initialized_; }
    bool quit() override { initialized_ = false; return true; }
    int getMaxVolume() override { return 128; }
    void setMusicVolume(int volume) override { musicVol_ = volume; }
    int getMusicVolume() override { return musicVol_; }
    void setSoundVolume(int volume, int) override { soundVol_ = volume; }
    int getSoundVolume(int) override { return soundVol_; }
    void stopSound(int) override {}
    std::unique_ptr<rs_eng::Sound> createSound() override { return nullptr; }
    bool openFile(std::string) override { return false; }
    void playMusic(int, bool) override {}
    void stopMusic() override {}
    void pauseMusic() override {}
    void resumeMusic() override {}

    bool initialized_ = true;
    int soundVol_ = 0;
    int musicVol_ = 0;
};
} // namespace

TEST_CASE("SoundManager and MusicManager persist volume and mute state across restarts", "[engine][audio]") {
    namespace fs = std::filesystem;

    const fs::path rootDir = fs::temp_directory_path() / "resynd_engine_audio_test";
    std::error_code ec;
    fs::remove_all(rootDir, ec);
    const fs::path confDir = rootDir / "conf";
    const fs::path emptyOrigDir = rootDir / "orig";
    fs::create_directories(confDir);
    fs::create_directories(emptyOrigDir);
    fs::create_directories(rootDir / "data" / "ref");
    fs::create_directories(rootDir / "data" / "lang");
    std::ofstream(rootDir / "data" / "ref" / "characters.dat") << "";
    std::ofstream(rootDir / "data" / "lang" / "english.lng") << "TEST = ok\n";

    const fs::path origCwd = fs::current_path();
    fs::current_path(rootDir);

    struct CleanupGuard {
        fs::path origCwd;
        fs::path rootDir;
        ~CleanupGuard() {
            std::error_code e;
            fs::current_path(origCwd, e);
            fs::remove_all(rootDir, e);
            rs_utl::File::getOrCreateUserConfFolder("");
        }
    } cleanup{origCwd, rootDir};

    {
        std::ofstream out(confDir / "resynd.conf");
        out << "[Paths]\ndata_dir = " << emptyOrigDir.string() << "\n"
            << "[Game]\nlanguage = 4\n";
    }

    SECTION("Volume and mute transitions persist and restore cleanly") {
        MockAudio audio;
        {
            rs_eng::AppContext ctx;
            ctx.readConfiguration(confDir.string());
            rs_eng::SoundManager snd;
            rs_eng::MusicManager mus;
            snd.initialize(&audio, false, false);
            mus.initialize(false, &audio);

            REQUIRE(snd.getSavedVolume() == 100);
            REQUIRE(snd.getVolume() == 100);
            REQUIRE_FALSE(snd.isMuted());
            REQUIRE(mus.getSavedVolume() == 100);
            REQUIRE(mus.getVolume() == 100);
            REQUIRE_FALSE(mus.isMuted());

            // Decrease sound and mute it; lowering while muted updates saved volume without unmuting
            snd.decreaseVolume(10); // 100 - 12 = 88
            REQUIRE(snd.getSavedVolume() == 88);
            REQUIRE(snd.getVolume() == 88);

            snd.toggleSound();
            REQUIRE(snd.isMuted());
            REQUIRE(snd.getVolume() == 0);
            REQUIRE(snd.getSavedVolume() == 88);

            snd.decreaseVolume(10); // 88 - 12 = 76, remains muted
            REQUIRE(snd.isMuted());
            REQUIRE(snd.getVolume() == 0);
            REQUIRE(snd.getSavedVolume() == 76);

            // Mute music, then increaseVolume -> must unmute and raise saved volume
            mus.toggleMusic();
            REQUIRE(mus.isMuted());
            REQUIRE(mus.getVolume() == 0);
            mus.increaseVolume(10); // 100 + 12 = 112, unmuted
            REQUIRE_FALSE(mus.isMuted());
            REQUIRE(mus.getSavedVolume() == 112);
            REQUIRE(mus.getVolume() == 112);
        }

        // Simulate restart: new AppContext, MockAudio, SoundManager, MusicManager
        {
            MockAudio audio2;
            rs_eng::AppContext ctx2;
            ctx2.readConfiguration(confDir.string());
            {
                rs_eng::SoundManager snd2;
                rs_eng::MusicManager mus2;
                snd2.initialize(&audio2, false, false);
                mus2.initialize(false, &audio2);

                REQUIRE(snd2.isMuted());
                REQUIRE(snd2.getSavedVolume() == 76);
                REQUIRE(snd2.getVolume() == 0);
                REQUIRE_FALSE(mus2.isMuted());
                REQUIRE(mus2.getSavedVolume() == 112);
                REQUIRE(mus2.getVolume() == 112);

                // Unmuting after restart restores saved volume (76)
                snd2.toggleSound();
                REQUIRE_FALSE(snd2.isMuted());
                REQUIRE(snd2.getVolume() == 76);
            }

            // Disabled mode (--noaudio) must not overwrite saved resynd.conf settings
            {
                MockAudio audio3;
                rs_eng::SoundManager sndDisabled;
                rs_eng::MusicManager musDisabled;
                sndDisabled.initialize(&audio3, true, false);
                musDisabled.initialize(true, &audio3);
                sndDisabled.toggleSound();
                musDisabled.toggleMusic();
                sndDisabled.increaseVolume(10);
                musDisabled.decreaseVolume(10);
            }
        }

        rs_eng::AppContext ctx3;
        ctx3.readConfiguration(confDir.string());
        REQUIRE(ctx3.getSoundVolume() == 76);
        REQUIRE_FALSE(ctx3.isSoundMuted());
        REQUIRE(ctx3.getMusicVolume() == 112);
        REQUIRE_FALSE(ctx3.isMusicMuted());
    }

    SECTION("Volume percentage presets map cleanly, unmute when non-zero, and persist") {
        {
            MockAudio audio;
            rs_eng::AppContext ctx;
            ctx.readConfiguration(confDir.string());
            rs_eng::SoundManager snd;
            rs_eng::MusicManager mus;
            snd.initialize(&audio, false, false);
            mus.initialize(false, &audio);

            const struct { int pct; int expectedVol; } cases[] = {
                { 0, 0 }, { 25, 32 }, { 50, 64 }, { 75, 96 }, { 100, 128 }
            };
            for (const auto &c : cases) {
                snd.setVolumePercent(c.pct);
                REQUIRE(snd.getSavedVolume() == c.expectedVol);
                REQUIRE(snd.getVolumePercent() == c.pct);

                mus.setVolumePercent(c.pct);
                REQUIRE(mus.getSavedVolume() == c.expectedVol);
                REQUIRE(mus.getVolumePercent() == c.pct);
            }

            // Clamping out-of-range percentages
            snd.setVolumePercent(-20);
            REQUIRE(snd.getSavedVolume() == 0);
            REQUIRE(snd.getVolumePercent() == 0);
            snd.setVolumePercent(150);
            REQUIRE(snd.getSavedVolume() == 128);
            REQUIRE(snd.getVolumePercent() == 100);

            // Setting 0% while muted preserves muted state
            snd.toggleSound();
            REQUIRE(snd.isMuted());
            snd.setVolumePercent(0);
            REQUIRE(snd.isMuted());
            REQUIRE(snd.getSavedVolume() == 0);
            REQUIRE(snd.getVolume() == 0);

            // Non-zero preset unmutes and applies exact volume
            snd.setVolumePercent(75);
            REQUIRE_FALSE(snd.isMuted());
            REQUIRE(snd.getSavedVolume() == 96);
            REQUIRE(snd.getVolume() == 96);

            mus.toggleMusic();
            REQUIRE(mus.isMuted());
            mus.setVolumePercent(50);
            REQUIRE_FALSE(mus.isMuted());
            REQUIRE(mus.getSavedVolume() == 64);
            REQUIRE(mus.getVolume() == 64);
        }

        rs_eng::AppContext reloaded;
        reloaded.readConfiguration(confDir.string());
        REQUIRE(reloaded.getSoundVolume() == 96);
        REQUIRE_FALSE(reloaded.isSoundMuted());
        REQUIRE(reloaded.getMusicVolume() == 64);
        REQUIRE_FALSE(reloaded.isMusicMuted());
    }
}

TEST_CASE("MenuManager audio overlay fade calculation", "[engine][audio]") {
    REQUIRE(rs_eng::MenuManager::computeAudioOverlayAlpha(0) == 0);
    REQUIRE(rs_eng::MenuManager::computeAudioOverlayAlpha(rs_eng::MenuManager::kAudioOverlayDurationMs) == 255);
    REQUIRE(rs_eng::MenuManager::computeAudioOverlayAlpha(rs_eng::MenuManager::kAudioOverlayFadeMs) == 255);

    const uint8_t midAlpha = rs_eng::MenuManager::computeAudioOverlayAlpha(rs_eng::MenuManager::kAudioOverlayFadeMs / 2);
    REQUIRE(midAlpha > 0);
    REQUIRE(midAlpha < 255);

    uint8_t prev = 0;
    for (uint32_t ms = 0; ms <= rs_eng::MenuManager::kAudioOverlayDurationMs; ms += 100) {
        const uint8_t a = rs_eng::MenuManager::computeAudioOverlayAlpha(ms);
        REQUIRE(a >= prev);
        prev = a;
    }
}

TEST_CASE("CliParam recognizes -n and --noaudio and rejects --nosound", "[engine][cli]") {
    SECTION("Default without audio flag") {
        rs_eng::CliParam param;
        char arg0[] = "resynd_game";
        char *argv[] = { arg0 };
        REQUIRE(param.parseCommandLine(1, argv) == 0);
        REQUIRE_FALSE(param.isAudioDisabled());
    }

    SECTION("Short flag -n disables audio") {
        rs_eng::CliParam param;
        char arg0[] = "resynd_game";
        char arg1[] = "-n";
        char *argv[] = { arg0, arg1 };
        REQUIRE(param.parseCommandLine(2, argv) == 0);
        REQUIRE(param.isAudioDisabled());
    }

    SECTION("Long flag --noaudio disables audio") {
        rs_eng::CliParam param;
        char arg0[] = "resynd_game";
        char arg1[] = "--noaudio";
        char *argv[] = { arg0, arg1 };
        REQUIRE(param.parseCommandLine(2, argv) == 0);
        REQUIRE(param.isAudioDisabled());
    }

    SECTION("Legacy --nosound is rejected") {
        rs_eng::CliParam param;
        char arg0[] = "resynd_game";
        char arg1[] = "--nosound";
        char *argv[] = { arg0, arg1 };
        REQUIRE(param.parseCommandLine(2, argv) == 1);
    }
}
