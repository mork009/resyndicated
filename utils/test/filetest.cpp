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
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "rs-utils/io/file.h"

using rs_utl::File;

namespace {

//! Unique temporary directory, removed with its content at the end of the test.
struct TempDir {
    fs::path path;
    TempDir() {
        static std::atomic<uint64_t> counter{0};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto id = counter.fetch_add(1, std::memory_order_relaxed);
        path = fs::temp_directory_path() / ("resynd_file_test_" + std::to_string(stamp) + "_" + std::to_string(id));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir &) = delete;
    TempDir &operator=(const TempDir &) = delete;

    void addFile(const std::string &name, const std::string &content = "x") const {
        std::ofstream(path / name, std::ios::binary) << content;
    }

    //! Usually true on Windows and macOS, false on Linux.
    bool ignoresCase() const {
        addFile("case_probe");
        return fs::exists(path / "CASE_PROBE");
    }
};

//! Restores the current directory, which must be left before a TempDir is removed.
struct CurrentDirGuard {
    fs::path previous = fs::current_path();
    ~CurrentDirGuard() {
        std::error_code ec;
        fs::current_path(previous, ec);
    }
};

//! Restores the original data folder, which is global to the process.
struct DataFolderGuard {
    fs::path previous = File::getOriginalDataFolder();
    ~DataFolderGuard() { File::setOriginalDataFolder(previous.string()); }
};

//! Returns the content of the loaded file, or "<not found>".
std::string loadFrom(const fs::path &dir, const std::string &name) {
    size_t size = 0;
    const std::unique_ptr<uint8_t[]> data(File::loadFileFromDirToMem(dir, name, size));
    return data ? std::string(reinterpret_cast<const char *>(data.get()), size) : "<not found>";
}

} // namespace

TEST_CASE("File lookup ignores letter case", "[utils][file]") {
    TempDir temp;

    SECTION("Uppercase and mixed case files are found") {
        temp.addFile("GAME01.DAT");
        temp.addFile("Map01.Dat");

        const fs::path game = File::resolveIgnoreCase(temp.path, "game01.dat");
        const fs::path map = File::resolveIgnoreCase(temp.path, "mAP01.dAT");
        REQUIRE(fs::exists(game));
        REQUIRE(fs::exists(map));
        REQUIRE(fs::equivalent(game, temp.path / "GAME01.DAT"));
        REQUIRE(fs::equivalent(map, temp.path / "Map01.Dat"));
    }

    SECTION("The exact name wins over another letter case") {
        if (temp.ignoresCase()) {
            SKIP("Both files cannot coexist on this filesystem");
        }
        temp.addFile("GAME01.DAT");
        temp.addFile("Game01.dat");
        temp.addFile("game01.dat");

        for (const std::string name : {"GAME01.DAT", "Game01.dat", "game01.dat"}) {
            REQUIRE(File::resolveIgnoreCase(temp.path, name) == temp.path / name);
        }
    }

    SECTION("The path is unchanged when nothing matches") {
        // Names that only share a prefix must not match
        temp.addFile("GAME01.DAT.BAK");
        temp.addFile("GAME01");
        REQUIRE(File::resolveIgnoreCase(temp.path, "game01.dat") == temp.path / "game01.dat");

        const fs::path missingDir = temp.path / "missing";
        REQUIRE(File::resolveIgnoreCase(missingDir, "game01.dat") == missingDir / "game01.dat");
    }

    SECTION("An empty directory means the current one") {
        CurrentDirGuard cwd;
        temp.addFile("GAME01.DAT");
        fs::current_path(temp.path);

        const fs::path found = File::resolveIgnoreCase("", "game01.dat");
        REQUIRE_FALSE(found.has_parent_path());
        REQUIRE(fs::exists(found));
        REQUIRE(File::resolveIgnoreCase("", "missing.dat") == fs::path("missing.dat"));
    }

    SECTION("Broken symlink does not stop directory lookup") {
        std::error_code ec;
        fs::create_symlink(temp.path / "nonexistent", temp.path / "GAME01.DAT", ec);
        if (ec) {
            SKIP("Creating symlinks is not permitted in this environment");
        }
        temp.addFile("Map01.Dat");

        REQUIRE(File::resolveIgnoreCase(temp.path, "game01.dat") == temp.path / "game01.dat");
        const fs::path map = File::resolveIgnoreCase(temp.path, "map01.dat");
        REQUIRE(fs::exists(map));
        REQUIRE(fs::equivalent(map, temp.path / "Map01.Dat"));
    }
}

TEST_CASE("File loading ignores letter case", "[utils][file]") {
    TempDir temp;

    SECTION("Mixed case name") {
        temp.addFile("Col01.Dat", "palette");
        REQUIRE(loadFrom(temp.path, "col01.dat") == "palette");
        REQUIRE(loadFrom(temp.path, "COL01.DAT") == "palette");
        REQUIRE(loadFrom(temp.path, "col02.dat") == "<not found>");
    }

    SECTION("The Data Disk version is preferred") {
        temp.addFile("SOUND-0.DAT", "base");
        REQUIRE(loadFrom(temp.path, "sound-0.dat") == "base");

        temp.addFile("Sound-D.dat", "data disk");
        REQUIRE(loadFrom(temp.path, "sound-0.dat") == "data disk");
    }

    SECTION("The base version replaces a missing Data Disk one") {
        temp.addFile("Sound-0.dat", "base");
        REQUIRE(loadFrom(temp.path, "sound-d.dat") == "base");
    }

    SECTION("A directory is not a data file") {
        fs::create_directory(temp.path / "HBLK01.DAT");

        size_t size = 1;
        const std::unique_ptr<uint8_t[]> data(File::loadFileFromDirToMem(temp.path, "hblk01.dat", size));
        REQUIRE(data == nullptr);
        REQUIRE(size == 0);
        REQUIRE(File::resolveIgnoreCase(temp.path, "hblk01.dat") == temp.path / "hblk01.dat");
    }
}

TEST_CASE("Original data path ignores letter case", "[utils][file]") {
    TempDir temp;
    DataFolderGuard dataFolder;
    File::setOriginalDataFolder(temp.path.string());

    SECTION("An uppercase file is found from a lowercase name") {
        temp.addFile("GAME01.DAT");
        const fs::path found = File::getOriginalDataFullPath("game01.dat");
        REQUIRE(fs::exists(found));
        REQUIRE(fs::equivalent(found, temp.path / "GAME01.DAT"));
    }

    SECTION("A lowercase file is found when uppercase is requested") {
        temp.addFile("game01.dat");
        const fs::path found = File::getOriginalDataFullPath("game01.dat", true);
        REQUIRE(fs::exists(found));
        REQUIRE(fs::equivalent(found, temp.path / "game01.dat"));
    }

    SECTION("The uppercase flag sets the name of a missing file") {
        REQUIRE(fs::path(File::getOriginalDataFullPath("Game01.dat", true)) == temp.path / "GAME01.DAT");
        REQUIRE(fs::path(File::getOriginalDataFullPath("Game01.dat")) == temp.path / "game01.dat");
    }
}

TEST_CASE("Executable directory", "[utils][file]") {
    TempDir temp;
    CurrentDirGuard cwd;

    const fs::path dir = File::getExecutableDirectory();
    REQUIRE(fs::is_directory(dir));
#ifdef _WIN32
    REQUIRE(fs::exists(dir / "test-utils.exe"));
#else
    REQUIRE(fs::exists(dir / "test-utils"));
#endif

    // The bundled data must be found wherever the program is started from
    fs::current_path(temp.path);
    REQUIRE(fs::equivalent(File::getExecutableDirectory(), dir));
    REQUIRE_FALSE(fs::equivalent(File::getExecutableDirectory(), temp.path));
}
