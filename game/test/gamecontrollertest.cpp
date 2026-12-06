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
#include <filesystem>
#include <fstream>
#include <string>

#include "core/gamecontroller.h"
#include "core/gamesession.h"
#include "rs-engine/appcontext.h"
#include "rs-engine/gfx/animationmanager.h"
#include "rs-engine/gfx/logomanager.h"
#include "rs-kernel/model/mod.h"
#include "rs-kernel/model/squad.h"
#include "rs-kernel/model/weapon.h"
#include "rs-utils/io/file.h"

namespace {

struct GameTestEnvGuard {
    std::filesystem::path tempDir;
    std::filesystem::path prevOrigDir;
    GameTestEnvGuard() {
        prevOrigDir = rs_utl::File::getOriginalDataFolder();
        tempDir = std::filesystem::temp_directory_path() / "resynd_game_test_env";
        std::error_code ec;
        std::filesystem::remove_all(tempDir, ec);
        std::filesystem::create_directories(tempDir, ec);
        rs_utl::File::setResyndDataFolder("");
        rs_utl::File::setOriginalDataFolder(tempDir.string());
    }
    ~GameTestEnvGuard() {
        rs_utl::File::setOriginalDataFolder(prevOrigDir.string());
        std::error_code ec;
        std::filesystem::remove_all(tempDir, ec);
    }
};

} // namespace

TEST_CASE("GameController reset and cheats", "[game][controller]") {
    GameTestEnvGuard env;
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    rs_eng::LogoManager logoMgr;
    GameController ctrl;

    REQUIRE(ctrl.reset());
    REQUIRE(g_Session.getMoney() == 30000);
    REQUIRE(g_Session.getSelectedBlockId() == 9); // Western Europe (Mission 1)
    REQUIRE(g_Session.getSelectedBlock().mis_id == 1);
    REQUIRE(g_Session.getSelectedBlock().status == BLK_AVAIL);
    REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Pistol) != nullptr);
    REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Minigun) == nullptr);

    SECTION("cheatFunds and ROB A BANK set funds to 100M") {
        ctrl.setCheatCode("  rob a bank  ");
        REQUIRE(g_Session.getMoney() == 100000000);
    }

    SECTION("cheatAnyMission unlocks all campaign blocks") {
        ctrl.cheatAnyMission();
        for (int i = 0; i < GameSession::NB_MISSION; ++i) {
            REQUIRE(g_Session.getBlock(i).status == BLK_AVAIL);
        }
    }

    SECTION("cheatWeaponsAndMods, cheatEquipAllMods, and cheatEquipFancyWeapons") {
        ctrl.cheatWeaponsAndMods();
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Minigun) != nullptr);
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::GaussGun) != nullptr);
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Laser) != nullptr);
        REQUIRE(ctrl.mods().getMod(rs_knl::Mod::MOD_CHEST, rs_knl::Mod::MOD_V3) != nullptr);

        ctrl.cheatEquipAllMods();
        ctrl.cheatEquipFancyWeapons();
        rs_knl::Agent *pFirst = ctrl.agents().squadMember(0);
        REQUIRE(pFirst != nullptr);
        REQUIRE(pFirst->hasMinimumVersionOfMod(rs_knl::Mod::MOD_CHEST, rs_knl::Mod::MOD_V3));
        REQUIRE(pFirst->numWeapons() >= 1);
    }
}

TEST_CASE("GameController loadSquadLoadoutFromFile", "[game][loadout]") {
    GameTestEnvGuard env;
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    rs_eng::LogoManager logoMgr;
    GameController ctrl;
    REQUIRE(ctrl.reset());

    SECTION("Missing loadout file returns false") {
        REQUIRE_FALSE(ctrl.loadSquadLoadoutFromFile((env.tempDir / "missing.conf").string()));
    }

    SECTION("Applies funds, company info, research level, mods, and weapons") {
        std::filesystem::path loadoutPath = env.tempDir / "loadout.conf";
        {
            std::ofstream out(loadoutPath);
            out << "funds = 250000\n"
                << "company_name = EUROCORP\n"
                << "color = 2\n"
                << "logo = 5\n"
                << "squad_size = 2\n"
                << "research_level = mid\n"
                << "agent.0.mods.chest = V3\n"
                << "agent.0.mods.legs = V2\n"
                << "agent.0.weapons = minigun, laser\n"
                << "agent.1.weapons = uzi, medikit\n";
        }

        REQUIRE(ctrl.loadSquadLoadoutFromFile(loadoutPath.string()));
        REQUIRE(g_Session.getMoney() == 250000);
        REQUIRE(std::string(g_Session.getCompanyName()) == "EUROCORP");
        REQUIRE(g_Session.getLogo() == 5);
        REQUIRE(g_Session.getLogoColour() == 2);
        REQUIRE(animMgr.playerFactionColor() == logoMgr.getColorAtIndex(2));

        // Mid research level unlocks Uzi but not Minigun
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Shotgun) != nullptr);
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Uzi) != nullptr);
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Minigun) == nullptr);

        REQUIRE(ctrl.agents().isSquadSlotActive(0));
        REQUIRE(ctrl.agents().isSquadSlotActive(1));
        REQUIRE_FALSE(ctrl.agents().isSquadSlotActive(2));
        REQUIRE_FALSE(ctrl.agents().isSquadSlotActive(3));

        rs_knl::Agent *a0 = ctrl.agents().squadMember(0);
        REQUIRE(a0 != nullptr);
        REQUIRE(a0->hasMinimumVersionOfMod(rs_knl::Mod::MOD_CHEST, rs_knl::Mod::MOD_V3));
        REQUIRE(a0->hasMinimumVersionOfMod(rs_knl::Mod::MOD_LEGS, rs_knl::Mod::MOD_V2));
        REQUIRE(a0->numWeapons() == 2);
        REQUIRE(a0->weapon(0)->getWeaponType() == rs_knl::Weapon::Minigun);
        REQUIRE(a0->weapon(1)->getWeaponType() == rs_knl::Weapon::Laser);

        rs_knl::Agent *a1 = ctrl.agents().squadMember(1);
        REQUIRE(a1 != nullptr);
        REQUIRE(a1->numWeapons() == 2);
        REQUIRE(a1->weapon(0)->getWeaponType() == rs_knl::Weapon::Uzi);
        REQUIRE(a1->weapon(1)->getWeaponType() == rs_knl::Weapon::MediKit);
    }

    SECTION("Research level none and max toggle Uzi and Minigun availability") {
        std::filesystem::path nonePath = env.tempDir / "none.conf";
        {
            std::ofstream out(nonePath);
            out << "research_level = none\n";
        }
        REQUIRE(ctrl.loadSquadLoadoutFromFile(nonePath.string()));
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Shotgun) != nullptr);
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Uzi) == nullptr);
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Minigun) == nullptr);

        std::filesystem::path maxPath = env.tempDir / "max.conf";
        {
            std::ofstream out(maxPath);
            out << "research_level = max\n";
        }
        REQUIRE(ctrl.loadSquadLoadoutFromFile(maxPath.string()));
        REQUIRE(ctrl.weaponManager().getAvailable(rs_knl::Weapon::Minigun) != nullptr);
    }
}

TEST_CASE("GameSession territory state and funds", "[game][session]") {
    GameTestEnvGuard env;
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    rs_eng::LogoManager logoMgr;
    GameController ctrl;

    REQUIRE(ctrl.reset());
    REQUIRE(g_Session.getBlock(9).mis_id == 1);
    REQUIRE(g_Session.getBlock(9).paletteId == 2);
    REQUIRE(g_Session.getBlock(6).mis_id == 22);
    REQUIRE(g_Session.getBlock(6).paletteId == 3);

    g_Session.increaseMoney(5000);
    REQUIRE(g_Session.getMoney() == 35000);
    REQUIRE(g_Session.canAfford(35000));
    g_Session.decreaseMoney(40000); // Clamped to zero
    REQUIRE(g_Session.getMoney() == 0);

    ctrl.change_user_infos("SYNDICATE", "PLAYER1", 3, 1);
    REQUIRE(std::string(g_Session.getCompanyName()) == "SYNDICATE");
    REQUIRE(std::string(g_Session.getUserName()) == "PLAYER1");
    REQUIRE(g_Session.getLogo() == 3);
    REQUIRE(g_Session.getLogoColour() == 1);
    REQUIRE(animMgr.playerFactionColor() == logoMgr.getColorAtIndex(1));
}
