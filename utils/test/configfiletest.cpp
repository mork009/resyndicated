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
#include <catch2/catch_approx.hpp>
#include <filesystem>
#include <sstream>
#include <string>

#include "rs-utils/io/configfile.h"
#include "rs-utils/io/resyndconfig.h"

TEST_CASE("ConfigFile Multisection INI Parsing", "[utils][config]") {
    SECTION("Consecutive sections do not swallow section headers as multiline continuation") {
        std::string iniContent =
            "[Window]\n"
            "width = 1600\n"
            "height = 960\n"
            "[Paths]\n"
            "data_dir = C:/Games/Syndicate/Data\n"
            "[Loadout]\n"
            "squad_size = 4\n";

        std::istringstream iss(iniContent);
        ConfigFile cf;
        iss >> cf;

        REQUIRE(cf.keyExists("width"));
        REQUIRE(cf.read<int>("width") == 1600);
        REQUIRE(cf.keyExists("height"));
        REQUIRE(cf.read<int>("height") == 960);
        REQUIRE(cf.keyExists("data_dir"));
        REQUIRE(cf.read<std::string>("data_dir") == "C:/Games/Syndicate/Data");
        REQUIRE(cf.keyExists("squad_size"));
        REQUIRE(cf.read<int>("squad_size") == 4);
    }
}

TEST_CASE("ResyndConfig section and typed value round-trip", "[utils][config]") {
    namespace fs = std::filesystem;

    struct TempDirGuard {
        fs::path dir;
        TempDirGuard() {
            dir = fs::temp_directory_path() / "resynd_utils_config_test";
            std::error_code ec;
            fs::remove_all(dir, ec);
            fs::create_directories(dir, ec);
        }
        ~TempDirGuard() {
            std::error_code ec;
            fs::remove_all(dir, ec);
        }
    } temp;

    fs::path confPath = temp.dir / "resynd.conf";

    {
        rs_utl::ResyndConfig cfg;
        cfg.setString("Paths", "data_dir", "C:/Syndicate/DATA");
        cfg.setBool("Game", "play_intro", false);
        cfg.setInt("Game", "window_width", 1280);
        cfg.setUInt("Game", "time_for_click", 80u);
        cfg.setDouble("Game", "map_zoom", 1.5);
        cfg.setInt("EditorWindow", "tile_grid_height", 224);
        REQUIRE(cfg.save(confPath));
    }

    {
        rs_utl::ResyndConfig reloaded;
        REQUIRE(reloaded.load(confPath));
        REQUIRE(reloaded.hasSection("Paths"));
        REQUIRE(reloaded.hasSection("Game"));
        REQUIRE(reloaded.hasSection("EditorWindow"));
        REQUIRE(reloaded.hasKey("Game", "map_zoom"));
        REQUIRE(reloaded.getString("Paths", "data_dir") == "C:/Syndicate/DATA");
        REQUIRE_FALSE(reloaded.getBool("Game", "play_intro", true));
        REQUIRE(reloaded.getInt("Game", "window_width", 0) == 1280);
        REQUIRE(reloaded.getUInt("Game", "time_for_click", 0u) == 80u);
        REQUIRE(reloaded.getDouble("Game", "map_zoom", 1.0) == Catch::Approx(1.5));
        REQUIRE(reloaded.getInt("EditorWindow", "tile_grid_height", 0) == 224);

        // Modifying one section preserves all other sections
        reloaded.setInt("Game", "window_width", 1920);
        reloaded.removeKey("EditorWindow", "tile_grid_height");
        REQUIRE(reloaded.save(confPath));
    }

    rs_utl::ResyndConfig finalCfg;
    REQUIRE(finalCfg.load(confPath));
    REQUIRE(finalCfg.getString("Paths", "data_dir") == "C:/Syndicate/DATA");
    REQUIRE(finalCfg.getInt("Game", "window_width", 0) == 1920);
    REQUIRE_FALSE(finalCfg.hasKey("EditorWindow", "tile_grid_height"));
}
