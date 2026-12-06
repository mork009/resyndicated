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
#include <cstddef>
#include <cstdio>

#include "rs-kernel/model/leveldata.h"
#include "rs-kernel/model/mission.h"
#include "rs-kernel/model/ped.h"
#include "rs-kernel/model/vehicle.h"
#include "rs-kernel/model/train.h"
#include "rs-kernel/ia/behaviour.h"
#include "rs-kernel/ia/actions.h"
#include "rs-kernel/mgr/missionmanager.h"
#include "rs-kernel/mgr/weaponmanager.h"
#include "rs-kernel/mgr/modmanager.h"
#include "rs-kernel/mgr/agentmanager.h"
#include "rs-kernel/mgr/pedmanager.h"
#include "rs-engine/gfx/animationmanager.h"
#include "rs-engine/gfx/animationloader.h"
#include "rs-engine/gfx/tilemanager.h"
#include "rs-engine/system/system.h"
#include "rs-engine/appcontext.h"
#include "rs-utils/common.h"
#include "rs-utils/io/file.h"
#include "testcase.h"

TEST_CASE("AI Tactics Binary Layout & Sizing", "[aitactics]") {
    // 15-byte packed tactic entry
    CHECK(sizeof(LevelData::AITactic) == 15);

    // 1952-byte AI tactics block at file offset 114058
    CHECK(sizeof(LevelData::AITacticsBlock) == 1952);

    // Total level data structure size must match original Bullfrog Syndicate 116010 bytes
    CHECK(sizeof(LevelData::LevelDataAll) == 116010);

    // Offset in LevelDataAll must be exactly 114058
    CHECK(offsetof(LevelData::LevelDataAll, tactics) == 114058);
}

TEST_CASE("AI Tactics Mission Model API", "[aitactics]") {
    rs_knl::Mission mission;

    SECTION("Default tactics block is initialized correctly") {
        mission.initDefaultTactics();
        CHECK_FALSE(mission.hasCustomTactics());
        CHECK(mission.numTactics() == 0);
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionBlue) == -1);

        const auto &tactics = mission.tactics();
        CHECK(tactics.header.num_squads == 5);
        CHECK(tactics.header.peds_per_squad == 8);
        CHECK((tactics.entries[0].sub_filter & LevelData::kAITacticFlagDisabled) != 0);
    }

    SECTION("Adding and chaining tactics nodes") {
        mission.initDefaultTactics();

        // Node 1: Blue faction Proximity Tripwire at range 50 tiles
        int n1 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeProximityTripwire, 50, 0, 0, 0);
        REQUIRE(n1 > 0);
        CHECK(mission.hasCustomTactics());
        CHECK(mission.numTactics() == 1);
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionBlue) == n1);

        // Node 2: Blue faction Eliminate Faction linked after Node 1
        int n2 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, n1);
        REQUIRE(n2 > 0);
        CHECK(mission.numTactics() == 2);

        // Verify chain
        auto chain = mission.getTacticChain(LevelData::kAIFactionBlue);
        REQUIRE(chain.size() == 2);
        CHECK(chain[0] == n1);
        CHECK(chain[1] == n2);

        // Verify linkages
        const auto &e1 = mission.tactics().entries[n1];
        const auto &e2 = mission.tactics().entries[n2];
        CHECK(rs_utl::READ_LE_UINT16(e1.prev_tactic) == 0);
        CHECK(rs_utl::READ_LE_UINT16(e1.next_tactic) == n2);
        CHECK(rs_utl::READ_LE_UINT16(e2.prev_tactic) == n1);
        CHECK(rs_utl::READ_LE_UINT16(e2.next_tactic) == 0);

        // Add Node 3: Plant Time Bomb after Node 2
        int n3 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModePlantTimeBomb, 0, 0, 0, n2);
        REQUIRE(n3 > 0);
        chain = mission.getTacticChain(LevelData::kAIFactionBlue);
        REQUIRE(chain.size() == 3);
        CHECK(chain[0] == n1);
        CHECK(chain[1] == n2);
        CHECK(chain[2] == n3);

        // Delete middle Node 2: n1 should link directly to n3
        CHECK(mission.deleteTactic(n2));
        chain = mission.getTacticChain(LevelData::kAIFactionBlue);
        REQUIRE(chain.size() == 2);
        CHECK(chain[0] == n1);
        CHECK(chain[1] == n3);
        CHECK(rs_utl::READ_LE_UINT16(mission.tactics().entries[n1].next_tactic) == n3);
        CHECK(rs_utl::READ_LE_UINT16(mission.tactics().entries[n3].prev_tactic) == n1);

        // Clear Blue faction tactics
        mission.clearTactics(LevelData::kAIFactionBlue);
        CHECK(mission.getTacticChain(LevelData::kAIFactionBlue).empty());
        CHECK(mission.numTactics() == 0);
    }

    SECTION("Disabled tactic nodes are retained in chain and bypassed at runtime") {
        mission.initDefaultTactics();

        // Node 1: Timed Wait / Proximity Trigger
        int n1 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 50, 0, 0, 0);
        // Node 2: Eliminate Faction
        int n2 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, n1);
        REQUIRE(n1 > 0);
        REQUIRE(n2 > 0);

        // Case 1: Disable Node 1 (Root). Chain should still contain both nodes, but getRootTacticIndex bypasses n1 to n2
        mission.tactics().entries[n1].sub_filter |= LevelData::kAITacticFlagDisabled;
        auto chain = mission.getTacticChain(LevelData::kAIFactionBlue);
        REQUIRE(chain.size() == 2);
        CHECK(chain[0] == n1);
        CHECK(chain[1] == n2);
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionBlue) == n2);

        // Case 2: Re-enable Node 1, disable Node 2. Chain contains both nodes, getRootTacticIndex returns n1
        mission.tactics().entries[n1].sub_filter &= ~LevelData::kAITacticFlagDisabled;
        mission.tactics().entries[n2].sub_filter |= LevelData::kAITacticFlagDisabled;
        chain = mission.getTacticChain(LevelData::kAIFactionBlue);
        REQUIRE(chain.size() == 2);
        CHECK(chain[0] == n1);
        CHECK(chain[1] == n2);
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionBlue) == n1);
    }
}

TEST_CASE("PlayerHostileBehaviourComponent AI Tactics FSM Integration", "[aitactics]") {
    rs_knl::Mission mission;
    mission.initDefaultTactics();

    // Create a 2-node FSM: Tripwire (n1) -> Objective / Combat Sweep (n2)
    int n1 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeProximityTripwire, 30, 0, 0, 0);
    int n2 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeObjectiveSweep, 0, 0, 0, n1);
    REQUIRE(n1 > 0);
    REQUIRE(n2 > 0);

    // Heap-allocate ped so Mission takes ownership cleanly
    auto *enemyPed = new rs_knl::PedInstance(10, nullptr, rs_knl::PedInstance::kPedTypeAgent, false, 128);
    auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
    enemyPed->behaviour().addComponent(pHos);
    mission.addPed(enemyPed);

    SECTION("Initialization from tactic node configures correct state and mode") {
        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, n1);

        CHECK(pHos->currentTacticIndex() == n1);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeProximityTripwire);
        CHECK(pHos->tacticParam1() == 30);
        CHECK_FALSE(pHos->isHunter());
    }

    SECTION("Hunter mode activation from Objective / Combat Sweep tactic") {
        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, n2);

        CHECK(pHos->currentTacticIndex() == n2);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
        CHECK(pHos->isHunter());
    }

    SECTION("FSM Advancement follows node transitions") {
        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, n1);
        CHECK(pHos->currentTacticIndex() == n1);

        // Trigger advance
        pHos->advanceTactic(&mission);

        // Since updateSquadTactic updates all members of faction, enemyPed advances to n2
        CHECK(pHos->currentTacticIndex() == n2);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
        CHECK(pHos->isHunter());
    }

    SECTION("Agent Command (Mode 1) IPA Boost and Exit Vehicle advance cleanly into Mode 3") {
        enemyPed->setStartHealth(16, true);

        // Node A: Mode 1 sub_mode=12 (Set Adrenaline) -> Node B: Mode 1 sub_mode=25 (Exit Vehicle) -> Node C: Mode 3 (Eliminate Faction)
        int nA = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand, 0, 255, 0, 0);
        int nB = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand, 0, 0, 0, nA);
        int nC = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nB);
        REQUIRE(nA > 0);
        REQUIRE(nB > 0);
        REQUIRE(nC > 0);
        mission.tactics().entries[nA].sub_mode = LevelData::kAITacticCmdSetAdrenaline;
        mission.tactics().entries[nB].sub_mode = LevelData::kAITacticCmdExitVehicle;

        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, nA);
        pHos->setStartupDelayTicks(0);
        CHECK_FALSE(pHos->isHunter());

        // Mode 1 IPA boost sets Adrenaline to 100 and advances to Exit Vehicle step
        enemyPed->behaviour().execute(50, &mission);
        CHECK(enemyPed->adrenaline().amount() == 100);
        CHECK(pHos->currentTacticIndex() == nB);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeAgentCommand);
        CHECK_FALSE(pHos->isHunter());

        // Mode 1 sub_mode=25 (not riding any vehicle) advances immediately to Mode 3
        enemyPed->behaviour().execute(50, &mission);
        CHECK(pHos->currentTacticIndex() == nC);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeEliminateFaction);
        CHECK(pHos->isHunter());
    }

    SECTION("Objective Sweep (Mode 3) activates hunter unconditionally unless self-targeted") {
        int nObj = mission.addTactic(LevelData::kAIFactionOrange, LevelData::kAITacticModeObjectiveSweep, 0, 0, 0, 0);
        int nSelf = mission.addTactic(LevelData::kAIFactionOrange, LevelData::kAITacticModeObjectiveSweep, LevelData::kAIFactionOrange, 0, 0, 0);
        REQUIRE(nObj > 0);
        REQUIRE(nSelf > 0);

        // Even in a non-combat-sweep mission (e.g. Persuade/Assassinate), Mode 3 targeting Player sweeps immediately
        pHos->setHunter(false);
        pHos->setFactionId(LevelData::kAIFactionOrange);
        pHos->initFromTactic(&mission, nObj);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
        CHECK(pHos->isHunter());

        // Self-targeted Mode 3 (param1 == factionId) suppresses hunter sweep (Bullfrog 0x14724)
        pHos->setHunter(true);
        pHos->initFromTactic(&mission, nSelf);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
        CHECK_FALSE(pHos->isHunter());

        // Combat Sweep mission also activates hunter on Mode 3 targeting Player
        rs_utl::WRITE_LE_UINT16(mission.getRawLevelData().objectives[0].type, LevelData::kObjectiveTypeCombatSweep);
        CHECK(mission.isCombatSweep());

        pHos->setHunter(false);
        pHos->initFromTactic(&mission, nObj);
        CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
        CHECK(pHos->isHunter());
    }
}

TEST_CASE("AI Tactics Wildcard and Multi-Faction Sweep Resolution", "[aitactics]") {
    rs_knl::Mission mission;
    mission.initDefaultTactics();

    // Set mission objective to Combat Sweep
    rs_utl::WRITE_LE_UINT16(mission.getRawLevelData().objectives[0].type, LevelData::kObjectiveTypeCombatSweep);
    REQUIRE(mission.isCombatSweep());

    // 1. Add Wildcard tactic (faction 255) with Mode 3 (Objective Sweep)
    int nWild = mission.addTactic(LevelData::kAIFactionWildcard, LevelData::kAITacticModeObjectiveSweep, 0, 0, 0, 0);
    REQUIRE(nWild > 0);

    // 2. Add specific tactic for Faction 3 with Mode 7 (Tripwire)
    int nF3 = mission.addTactic(LevelData::kAIFactionYellow1, LevelData::kAITacticModeProximityTripwire, 50, 0, 0, 0);
    REQUIRE(nF3 > 0);

    SECTION("Specific faction tactic takes precedence over wildcard") {
        // Faction 3 has explicit Mode 7 tactic
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionYellow1) == nF3);
        // Factions 1, 2, 4, 5, 6, 7 fall back to Wildcard
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionBlue) == nWild);
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionOrange) == nWild);
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionYellow2) == nWild);
        CHECK(mission.getRootTacticIndex(5) == nWild);
        CHECK(mission.getRootTacticIndex(6) == nWild);
        CHECK(mission.getRootTacticIndex(7) == nWild);
    }

    SECTION("Combat Sweep activates Wildcard Objective Sweep as hunters while preserving sentry tripwire") {
        auto *pedWild = new rs_knl::PedInstance(16, nullptr, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        auto *pHosWild = new rs_knl::PlayerHostileBehaviourComponent();
        pedWild->behaviour().addComponent(pHosWild);
        mission.addPed(pedWild);

        // Faction 2 inherits Wildcard Mode 3 in Combat Sweep -> becomes hunter!
        int rootF2 = mission.getRootTacticIndex(LevelData::kAIFactionOrange);
        REQUIRE(rootF2 == nWild);
        pHosWild->setFactionId(LevelData::kAIFactionOrange);
        pHosWild->initFromTactic(&mission, rootF2);
        CHECK(pHosWild->isHunter());

        // Faction 3 has explicit Mode 7 Tripwire -> stays sentry non-hunter!
        auto *pedF3 = new rs_knl::PedInstance(24, nullptr, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        auto *pHosF3 = new rs_knl::PlayerHostileBehaviourComponent();
        pedF3->behaviour().addComponent(pHosF3);
        mission.addPed(pedF3);

        int rootF3 = mission.getRootTacticIndex(LevelData::kAIFactionYellow1);
        REQUIRE(rootF3 == nF3);
        pHosF3->setFactionId(LevelData::kAIFactionYellow1);
        pHosF3->initFromTactic(&mission, rootF3);
        CHECK_FALSE(pHosF3->isHunter());
    }
}

TEST_CASE("Mission 2 AI Tactics Far East Sentry Verification", "[aitactics][m2][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    rs_eng::TileManager tileMgr;
    REQUIRE(tileMgr.loadTiles());
    rs_knl::MissionManager misMgr(&tileMgr);
    LevelData::LevelDataAll levelData2;
    REQUIRE(misMgr.load_level_data(2, levelData2));

    rs_knl::Mission *pMission2 = misMgr.create_mission(levelData2);
    REQUIRE(pMission2 != nullptr);
    pMission2->buildNavigationGraph();
    misMgr.setMission(pMission2);

    // In Mission 2 (Far East):
    // Only Faction 1 (Blue, peds 8..15) rushes the player squad
    // Faction 2 (Orange, peds 16..23) is capped by maxActive (param1[1] == 1) and remains sentry
    // Faction 3 & 4 (Yellow, peds 24..39) have Mode 7 (Tripwire range 200) and remain sentries
    for (size_t i = 0; i < pMission2->numPeds(); ++i) {
        auto *p = pMission2->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            if (p->factionId() == LevelData::kAIFactionBlue) {
                CHECK(p->isHunter());
            } else {
                CHECK_FALSE(p->isHunter());
            }
        }
    }

    // Sentry Engagement on Walkway (Mission 2):
    // Find a Yellow sentry agent (e.g. Ped 24)
    rs_knl::PedInstance *sentryPed = nullptr;
    for (size_t i = 0; i < pMission2->numPeds(); ++i) {
        auto *p = pMission2->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && p->factionId() == LevelData::kAIFactionYellow1) {
            sentryPed = p;
            break;
        }
    }
    REQUIRE(sentryPed != nullptr);
    auto *pHos = sentryPed->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
    REQUIRE(pHos != nullptr);
    CHECK_FALSE(sentryPed->isHunter());

    // Initially player squad is distant at southwest spawn (~7000 units away), sentry holds position
    pMission2->handleTick(100, 100);
    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusDefault);

    // Moving only ONE of four living player agents in front of sentryPed must NOT trigger Mode 7 proximity
    auto *playerPed = pMission2->getSquad()->member(0);
    REQUIRE(playerPed != nullptr);
    playerPed->deselectWeapon();
    CHECK_FALSE(playerPed->isArmed());
    playerPed->setPosition(sentryPed->tileX() + 2, sentryPed->tileY(), sentryPed->tileZ(),
                           sentryPed->offX(), sentryPed->offY(), sentryPed->offZ());

    for (int t = 0; t < 35; ++t) {
        pMission2->handleTick(100, 100);
    }
    CHECK_FALSE(sentryPed->isHunter());
    CHECK(pHos->tacticMode() == LevelData::kAITacticModeWaitProximity);

    // Move all living player agents within 15 tiles of sentryPed -> Mode 7 triggers and advances to Tactic 0 (Mode 3 Hunter)
    for (size_t si = 0; si < pMission2->getSquad()->size(); ++si) {
        auto *m = pMission2->getSquad()->member(si);
        if (m) {
            m->setPosition(sentryPed->tileX() + 2, sentryPed->tileY(), sentryPed->tileZ(),
                           sentryPed->offX(), sentryPed->offY(), sentryPed->offZ());
        }
    }
    for (int t = 0; t < 10; ++t) {
        pMission2->handleTick(100, 100);
        if (sentryPed->isHunter()) break;
    }
    CHECK(sentryPed->isHunter());

    // Sentry Engagement on Street Level (Mission 2 Faction 2 - Ped 18):
    // Approaching Ped 18 with all living player agents triggers the tripwire for Faction 2
    // and mobilizes all surviving Faction 2 agents (including Ped 16 on roof).
    rs_knl::PedInstance *ped18 = pMission2->ped(18);
    REQUIRE(ped18 != nullptr);
    CHECK(ped18->factionId() == LevelData::kAIFactionOrange);
    CHECK_FALSE(ped18->isHunter());

    // Move all 4 player agents within 3 tiles of Ped 18
    for (size_t si = 0; si < pMission2->getSquad()->size(); ++si) {
        auto *m = pMission2->getSquad()->member(si);
        if (m) {
            m->setPosition(ped18->tileX() + 3, ped18->tileY(), ped18->tileZ(),
                           ped18->offX(), ped18->offY(), ped18->offZ());
        }
    }

    for (int t = 0; t < 10; ++t) {
        pMission2->handleTick(100, 100);
        if (ped18->isHunter()) break;
    }
    CHECK(ped18->isHunter());

    // Check that other Faction 2 agents (e.g. Ped 16 on roof) also mobilized into Combat Sweep
    rs_knl::PedInstance *ped16 = pMission2->ped(16);
    REQUIRE(ped16 != nullptr);
    CHECK(ped16->isHunter());

    misMgr.setMission(nullptr);
    delete pMission2;
}

TEST_CASE("Mission 9 AI Tactics Kazakhstan Verification", "[aitactics][m9][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    rs_eng::TileManager tileMgr;
    REQUIRE(tileMgr.loadTiles());
    rs_knl::MissionManager misMgr(&tileMgr);
    LevelData::LevelDataAll levelData;
    REQUIRE(misMgr.load_level_data(9, levelData));

    rs_knl::Mission *pMission = misMgr.create_mission(levelData);
    REQUIRE(pMission != nullptr);
    pMission->buildNavigationGraph();
    misMgr.setMission(pMission);
    pMission->start(weaponMgr);

    // Verify initial roles in Mission 9 (Kazakhstan):
    // Faction 1 (Blue, 8..15): Sentry holding southwest (Tactic 7: Mode 7 Proximity Tripwire 50 tiles)
    // Faction 2 (Orange, 16..23): Sentry holding northwest (Tactic 4: Mode 7 Proximity Tripwire 10 tiles)
    // Faction 3 (Yellow 1, 24..31): Sentry holding central area (Tactic 2: Mode 7 Proximity Tripwire 10 tiles)
    // Faction 4 (Yellow 2, 32..39): Active Hunter targeting Faction 3 (Tactic 1: Mode 3 Objective Sweep, p1=3)
    CHECK(pMission->tactics().header.num_squads == 5);

    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        auto *p = pMission->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            auto *pHos = p->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
            REQUIRE(pHos != nullptr);
            if (p->factionId() == LevelData::kAIFactionBlue) {
                CHECK_FALSE(p->isHunter());
                CHECK(pHos->tacticMode() == LevelData::kAITacticModeProximityTripwire);
            } else if (p->factionId() == LevelData::kAIFactionOrange) {
                CHECK_FALSE(p->isHunter());
                CHECK(pHos->tacticMode() == LevelData::kAITacticModeProximityTripwire);
            } else if (p->factionId() == LevelData::kAIFactionYellow1) {
                CHECK_FALSE(p->isHunter());
                CHECK(pHos->tacticMode() == LevelData::kAITacticModeProximityTripwire);
            } else if (p->factionId() == LevelData::kAIFactionYellow2) {
                CHECK(p->isHunter());
                CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
                CHECK(pHos->targetFactionId() == LevelData::kAIFactionYellow1);
            }
        }
    }

    struct Pos { int x, y; };
    std::map<int, Pos> startPos;
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        auto *p = pMission->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            startPos[p->id()] = { p->position().tx, p->position().ty };
        }
    }

    // Simulate 350 ticks (35 seconds)
    int f2ActivateTick = -1;
    bool f3Activated = false;
    int f3ActivateTick = -1;

    for (int t = 0; t < 350; ++t) {
        pMission->handleTick(100, 100);

        // At t = 80 (8.0s):
        // Faction 4 is in transit moving west towards Faction 3 with weapons holstered
        // Faction 3 is still holding position in Mode 7 Proximity Tripwire with weapons holstered
        if (t == 80) {
            for (size_t i = 0; i < pMission->numPeds(); ++i) {
                auto *p = pMission->ped(i);
                if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
                    auto *pHos = p->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
                    if (p->factionId() == LevelData::kAIFactionYellow2) {
                        // In transit: weapon holstered
                        CHECK_FALSE(p->isArmed());
                    } else if (p->factionId() == LevelData::kAIFactionYellow1) {
                        // Holding in tripwire: weapon holstered, not engaged
                        CHECK_FALSE(p->isArmed());
                        CHECK(pHos->tacticMode() == LevelData::kAITacticModeProximityTripwire);
                    }
                }
            }
        }

        // Track Faction 3 tripwire breach activation
        if (!f3Activated) {
            for (size_t i = 0; i < pMission->numPeds(); ++i) {
                auto *p = pMission->ped(i);
                if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && p->factionId() == LevelData::kAIFactionYellow1) {
                    auto *pHos = p->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
                    if (pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep) {
                        f3Activated = true;
                        f3ActivateTick = t;
                        break;
                    }
                }
            }
        }

        if (f2ActivateTick < 0) {
            for (size_t i = 0; i < pMission->numPeds(); ++i) {
                auto *p = pMission->ped(i);
                if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && p->factionId() == LevelData::kAIFactionOrange) {
                    if (p->isHunter()) {
                        f2ActivateTick = t;
                        break;
                    }
                }
            }
        }
    }

    // Faction 3 trips tripwire and engages Faction 4 at ~10-22s when Faction 4 (V1 Legs from header cyber_tier=1) arrives near Ped 24
    CHECK(f3Activated);
    CHECK(f3ActivateTick >= 95);
    CHECK(f3ActivateTick <= 220);

    // Faction 2 holds northwest for ~30s before sweeping player
    CHECK(f2ActivateTick >= 280);
    CHECK(f2ActivateTick <= 360);

    // Verify movement after 60 ticks:
    // Faction 4 (Yellow 2) rushes west toward Faction 3 (X decreasing from start at X=82 towards ~60)
    // Faction 1 (Blue) remained in the southwest (sentry, no rush toward player at southeast)
    // Faction 3 (Yellow 1) remained in place until Faction 4 arrives
    bool f4MovedWest = false;
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        auto *p = pMission->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            int sx = startPos[p->id()].x;
            int cx = p->position().tx;
            if (p->factionId() == LevelData::kAIFactionYellow2 && cx < sx) {
                f4MovedWest = true;
            }
            if (p->factionId() == LevelData::kAIFactionBlue) {
                // Faction 1 does not run east toward the player
                CHECK(std::abs(p->position().tx - sx) <= 2);
            }
        }
    }
    CHECK(f4MovedWest);

    delete pMission;
}

TEST_CASE("Mission 2 AI Tactics Elevated Sentry LoS and Proximity Breach", "[aitactics][m2][elevation][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    rs_eng::TileManager tileMgr;
    REQUIRE(tileMgr.loadTiles());
    rs_knl::MissionManager misMgr(&tileMgr);
    LevelData::LevelDataAll levelData2;
    REQUIRE(misMgr.load_level_data(2, levelData2));

    rs_knl::Mission *pMission2 = misMgr.create_mission(levelData2);
    REQUIRE(pMission2 != nullptr);
    pMission2->buildNavigationGraph();
    misMgr.setMission(pMission2);

    // 1. Verify 64-bit non-overflow guarantee in isCloseTo with large distance (e.g. 51200)
    auto *playerPed0 = pMission2->getSquad()->member(0);
    REQUIRE(playerPed0 != nullptr);
    rs_knl::WorldPoint playerW0(playerPed0->position());
    rs_knl::WorldPoint farPoint(playerW0.x + 1000, playerW0.y + 1000, playerW0.z);
    CHECK(playerPed0->isCloseTo(farPoint, 51200));

    // 2. Elevated sentry line of sight from walkway (Faction 4, Ped 32 at Z=8)
    // Ped 32 is on walkway at (64, 68, Z=8 / 1024)
    rs_knl::PedInstance *sentryWalkway = nullptr;
    for (size_t i = 0; i < pMission2->numPeds(); ++i) {
        auto *p = pMission2->ped(i);
        if (p && p->id() == 32) {
            sentryWalkway = p;
            break;
        }
    }
    REQUIRE(sentryWalkway != nullptr);
    CHECK(sentryWalkway->tileZ() == 8);

    // Place a player agent along the walkway approach (3 tiles away)
    auto *playerPed = pMission2->getSquad()->member(0);
    REQUIRE(playerPed != nullptr);
    playerPed->setPosition(sentryWalkway->tileX(), sentryWalkway->tileY() - 3, sentryWalkway->tileZ(),
                           sentryWalkway->offX(), sentryWalkway->offY(), sentryWalkway->offZ());

    // Test line-of-sight with torso-height offset (+64):
    rs_knl::WorldPoint sentryEye(sentryWalkway->position());
    sentryEye.z += 64;
    rs_knl::WorldPoint playerEye(playerPed->position());
    playerEye.z += 64;

    uint8_t losRes = pMission2->checkBlockedByTile(sentryEye, &playerEye, false, 2560.0);
    CHECK(losRes == 1);

    // 3. Proximity trigger of Mode 7 requires all living player agents within 15 tiles
    for (size_t si = 0; si < pMission2->getSquad()->size(); ++si) {
        auto *m = pMission2->getSquad()->member(si);
        if (m) {
            m->setPosition(sentryWalkway->tileX(), sentryWalkway->tileY() - 3, sentryWalkway->tileZ(),
                           sentryWalkway->offX(), sentryWalkway->offY(), sentryWalkway->offZ());
        }
    }
    auto *pHos = sentryWalkway->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
    REQUIRE(pHos != nullptr);
    CHECK(pHos->tacticMode() == LevelData::kAITacticModeProximityTripwire);

    for (int t = 0; t < 35; ++t) {
        pMission2->handleTick(100, 100);
        if (pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep) break;
    }
    CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
    CHECK(sentryWalkway->isHunter());

    delete pMission2;
}

TEST_CASE("Mission 5 AI Tactics Persuade Immediate Orange Engagement & Yellow Sentry Verification", "[aitactics][m5][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    rs_eng::TileManager tileMgr;
    REQUIRE(tileMgr.loadTiles());
    rs_knl::MissionManager misMgr(&tileMgr);
    LevelData::LevelDataAll levelData5;
    REQUIRE(misMgr.load_level_data(5, levelData5));

    rs_knl::Mission *pMission5 = misMgr.create_mission(levelData5);
    REQUIRE(pMission5 != nullptr);
    pMission5->buildNavigationGraph();
    misMgr.setMission(pMission5);

    // Mission 5 is Persuade + Evacuate (non-combat-sweep)
    CHECK_FALSE(pMission5->isCombatSweep());

    // Multi-squad wildcard assignment (Bullfrog MAIN.EXE 0x14588):
    // Squad 1 claims Wildcard Tactic 1 (Mode 7 tripwire),
    // Squad 2 (Orange, peds 16..23) claims Wildcard Tactic 2 (Mode 3 Objective Sweep Player),
    // Squad 3 (Yellow, peds 24..31) wraps around in Pass 2 to Wildcard Tactic 1 (Mode 7 tripwire).
    CHECK(pMission5->getRootTacticIndex(LevelData::kAIFactionOrange) == 2);
    CHECK(pMission5->getRootTacticIndex(LevelData::kAIFactionYellow1) == 1);

    struct StartPos { int tx, ty; };
    std::map<int, StartPos> orangeStart, yellowStart;

    for (size_t i = 0; i < pMission5->numPeds(); ++i) {
        auto *p = pMission5->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            auto *pHos = p->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
            REQUIRE(pHos != nullptr);
            if (p->factionId() == LevelData::kAIFactionOrange) {
                CHECK(p->isHunter());
                CHECK(pHos->currentTacticIndex() == 2);
                CHECK(pHos->tacticMode() == LevelData::kAITacticModeObjectiveSweep);
                CHECK(pHos->targetFactionId() == LevelData::kAIFactionPlayer);
                orangeStart[p->id()] = { p->position().tx, p->position().ty };
            } else if (p->factionId() == LevelData::kAIFactionYellow1) {
                CHECK_FALSE(p->isHunter());
                CHECK(pHos->currentTacticIndex() == 1);
                CHECK(pHos->tacticMode() == LevelData::kAITacticModeProximityTripwire);
                yellowStart[p->id()] = { p->position().tx, p->position().ty };
            }
        }
    }
    REQUIRE(orangeStart.size() == 8);
    REQUIRE(yellowStart.size() == 8);

    // Simulate 60 ticks (6.0 seconds, past 3.0s initial reaction latency)
    for (int t = 0; t < 60; ++t) {
        pMission5->handleTick(100, 100);
    }

    // Verify Orange agents moved toward Player Squad (with weapon drawn only when within weapon range of Player),
    // while Yellow agents remained stationary at their sentry posts with weapons holstered.
    int orangeMovedCount = 0;
    for (size_t i = 0; i < pMission5->numPeds(); ++i) {
        auto *p = pMission5->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            if (p->factionId() == LevelData::kAIFactionOrange) {
                auto sp = orangeStart[p->id()];
                auto *pHos = p->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
                if (p->position().tx != sp.tx || p->position().ty != sp.ty) {
                    orangeMovedCount++;
                }
                if (p->isArmed()) {
                    REQUIRE(pHos != nullptr);
                    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusFollowAndShoot);
                }
            } else if (p->factionId() == LevelData::kAIFactionYellow1) {
                auto sp = yellowStart[p->id()];
                CHECK(p->position().tx == sp.tx);
                CHECK(p->position().ty == sp.ty);
                CHECK_FALSE(p->isArmed());
            }
        }
    }
    CHECK(orangeMovedCount >= 6);

    misMgr.setMission(nullptr);
    delete pMission5;
}

TEST_CASE("AIMissionHeader enemy_target_mask and ai_tick_interval control AI target filtering and cadence", "[aitactics][header][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    rs_eng::TileManager tileMgr;
    REQUIRE(tileMgr.loadTiles());
    rs_knl::MissionManager misMgr(&tileMgr);
    LevelData::LevelDataAll levelData;
    REQUIRE(misMgr.load_level_data(2, levelData));

    levelData.tactics.header.ai_tick_interval = 10; // 10 * 96ms = 960ms interval
    levelData.tactics.header.enemy_target_mask = LevelData::kAITargetPolice;

    rs_knl::Mission *pMission = misMgr.create_mission(levelData);
    REQUIRE(pMission != nullptr);
    pMission->buildNavigationGraph();
    misMgr.setMission(pMission);
    pMission->start(weaponMgr);

    // Find an enemy agent, police ped, civilian ped, and player agent
    rs_knl::PedInstance *pEnemy = nullptr;
    rs_knl::PedInstance *pPolice = nullptr;
    rs_knl::PedInstance *pCivilian = nullptr;
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        auto *p = pMission->ped(i);
        if (!p) continue;
        if (!pEnemy && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            pEnemy = p;
        } else if (!pPolice && p->type() == rs_knl::PedInstance::kPedTypePolice && !p->inVehicle()) {
            pPolice = p;
        } else if (!pCivilian && p->type() == rs_knl::PedInstance::kPedTypeCivilian &&
                   !p->inVehicle() && p->isAlive() && !p->isDead()) {
            pCivilian = p;
        }
    }
    rs_knl::PedInstance *pPlayer = pMission->getSquad()->member(0);
    REQUIRE(pEnemy != nullptr);
    REQUIRE(pPolice != nullptr);
    REQUIRE(pCivilian != nullptr);
    REQUIRE(pPlayer != nullptr);

    auto *pHos = pEnemy->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
    REQUIRE(pHos != nullptr);
    pHos->setHunter(false);
    pHos->setStartupDelayTicks(0);
    pHos->setTargetFactionId(LevelData::kAIFactionPlayer);

    // 1. Primary hunting follows tactic target (Player) regardless of enemy_target_mask,
    // and respects ai_tick_interval cadence.
    rs_knl::TilePoint origPlayerPos = pPlayer->position();
    rs_knl::TilePoint enemyPos = pEnemy->position();
    pPolice->setPosition(enemyPos.tx, enemyPos.ty, enemyPos.tz, enemyPos.ox, enemyPos.oy, enemyPos.oz);

    // Non-hunter evaluates with Player far away: misses Player (stays Default) and arms 500ms cooldown;
    // Police on same tile is NOT targeted even though enemy_target_mask == kAITargetPolice.
    pHos->execute({ 100, pMission, pEnemy });
    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusDefault);
    CHECK(pHos->target() == nullptr);

    // Switch to hunter with Player moved onto same tile while inside 500ms cooldown -> stays Default
    pPlayer->setPosition(enemyPos.tx, enemyPos.ty, enemyPos.tz, enemyPos.ox, enemyPos.oy, enemyPos.oz);
    pHos->setHunter(true);
    pHos->execute({ 100, pMission, pEnemy });
    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusDefault);

    // Advance past remaining 860ms of the 960ms cooldown -> picks up Player Agent (still ignoring Police)
    pHos->execute({ 900, pMission, pEnemy });
    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusFollowAndShoot);
    CHECK(pHos->target() == pPlayer);

    // 2. Retaliation when hit (kBehvEvtHit) is gated by enemy_target_mask
    pPlayer->setPosition(origPlayerPos.tx, origPlayerPos.ty, origPlayerPos.tz,
                         origPlayerPos.ox, origPlayerPos.oy, origPlayerPos.oz);
    pHos->setHunter(false);
    pHos->execute({ 1000, pMission, pEnemy });
    REQUIRE(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusDefault);
    REQUIRE(pHos->target() == nullptr);

    rs_knl::DamageToInflict policeHit;
    policeHit.dtype = rs_knl::kDmgTypeBullet;
    policeHit.d_owner = pPolice;
    policeHit.dvalue = 1;

    pMission->tactics().header.enemy_target_mask = 0;
    pEnemy->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtHit, &policeHit);
    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusDefault);
    CHECK(pHos->target() == nullptr);

    pMission->tactics().header.enemy_target_mask = LevelData::kAITargetPolice;
    pEnemy->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtHit, &policeHit);
    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusFollowAndShoot);
    CHECK(pHos->target() == pPolice);

    // 3. Line-of-fire obstruction holds fire when an intervening ped is outside enemy_target_mask
    pEnemy->stopShooting();
    pEnemy->destroyAllActions(true);
    pEnemy->setPosition(enemyPos.tx, enemyPos.ty, enemyPos.tz, 40, 128, enemyPos.oz);
    pCivilian->setPosition(enemyPos.tx, enemyPos.ty, enemyPos.tz, 140, 128, enemyPos.oz);
    pPlayer->setPosition(enemyPos.tx, enemyPos.ty, enemyPos.tz, 240, 128, enemyPos.oz);
    pEnemy->selectShootingWeaponWithAmmo();
    REQUIRE(pEnemy->selectedWeapon() != nullptr);

    pMission->tactics().header.enemy_target_mask = 0;
    rs_knl::FireWeaponAction fireBlocked(pPlayer);
    fireBlocked.execute(100, pMission, pEnemy);
    CHECK(fireBlocked.hasFailed());

    pEnemy->stopShooting();
    pEnemy->destroyAllActions(true);
    pMission->tactics().header.enemy_target_mask = LevelData::kAITargetCivilians;
    rs_knl::FireWeaponAction fireAllowed(pPlayer);
    fireAllowed.execute(100, pMission, pEnemy);
    CHECK_FALSE(fireAllowed.hasFailed());

    pEnemy->stopShooting();
    pEnemy->destroyAllActions(true);
    misMgr.setMission(nullptr);
    delete pMission;
}

TEST_CASE("Enemy Agent Energy Shield Activation, Damage Blocking, and Recharge", "[aitactics][shield][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);

    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    rs_eng::TileManager tileMgr;
    REQUIRE(tileMgr.loadTiles());
    rs_knl::MissionManager misMgr(&tileMgr);

    LevelData::LevelDataAll levelData;
    REQUIRE(misMgr.load_level_data(2, levelData));
    levelData.tactics.header.num_squads = 5;
    levelData.tactics.header.peds_per_squad = 8;
    levelData.tactics.header.has_time_bomb = 0;
    levelData.tactics.header.wpn = 5; // Uzi
    levelData.tactics.header.enemy_target_mask = LevelData::kAITargetPlayer;

    rs_knl::Mission *pMission = misMgr.create_mission(levelData);
    REQUIRE(pMission != nullptr);
    pMission->buildNavigationGraph();
    misMgr.setMission(pMission);
    pMission->start(weaponMgr);

    rs_knl::PedInstance *pEnemy = nullptr;
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        auto *p = pMission->ped(i);
        if (p && p->type() == rs_knl::PedInstance::kPedTypeAgent && !p->isOurAgent()) {
            pEnemy = p;
            break;
        }
    }
    rs_knl::PedInstance *pPlayer = pMission->getSquad()->member(0);
    REQUIRE(pEnemy != nullptr);
    REQUIRE(pPlayer != nullptr);
    auto *pShieldDef = weaponMgr.getWeapon(rs_knl::Weapon::EnergyShield);
    REQUIRE(pShieldDef != nullptr);
    pEnemy->addWeapon(rs_knl::WeaponInstance::createInstance(pShieldDef));
    REQUIRE(pEnemy->hasWeapon(rs_knl::Weapon::EnergyShield));
    REQUIRE(pEnemy->hasWeapon(rs_knl::Weapon::Uzi));

    auto *pHos = pEnemy->behaviour().getComponent<rs_knl::PlayerHostileBehaviourComponent>();
    REQUIRE(pHos != nullptr);
    pHos->setHunter(true);
    pHos->setStartupDelayTicks(0);
    pHos->setTargetFactionId(LevelData::kAIFactionPlayer);

    // Move Player Agent well outside Uzi wieldThreshold (range 1280 + 256) so enemy approaches shielded
    rs_knl::TilePoint ePos = pEnemy->position();
    pPlayer->setPosition(ePos.tx + 12, ePos.ty, ePos.tz, 128, 128, 0);

    pHos->execute({ 50, pMission, pEnemy });
    CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusFollowAndShoot);
    CHECK(pEnemy->isEnergyShieldActivated());

    // First UseEnergyShieldAction tick activates the shield; bullet & laser hits deal 0 damage while active
    pEnemy->animate(50);
    int hpBefore = pEnemy->health();
    rs_knl::DamageToInflict bulletDmg;
    bulletDmg.dtype = rs_knl::kDmgTypeBullet;
    bulletDmg.dvalue = 4;
    bulletDmg.d_owner = pPlayer;
    pEnemy->handleHit(bulletDmg);
    CHECK(pEnemy->health() == hpBefore);
    CHECK_FALSE(pEnemy->isHitByBullet());

    rs_knl::DamageToInflict laserDmg;
    laserDmg.dtype = rs_knl::kDmgTypeLaser;
    laserDmg.dvalue = 16;
    laserDmg.d_owner = pPlayer;
    pEnemy->handleHit(laserDmg);
    CHECK(pEnemy->health() == hpBefore);
    CHECK_FALSE(pEnemy->isVaporizing());

    // Drain shield slightly, then deselect and verify progressive recharge when unequipped (ammo > 0)
    pEnemy->animate(80);
    rs_knl::WeaponInstance *pShield = pEnemy->selectedWeapon();
    REQUIRE(pShield != nullptr);
    REQUIRE(pShield->isInstanceOf(rs_knl::Weapon::EnergyShield));
    int drainedAmmo = pShield->ammoRemaining();
    CHECK(drainedAmmo < pShield->getClass()->ammoCapacity());

    // When within firing range, FireWeaponAction swaps off Energy Shield to fire its Uzi
    pPlayer->setPosition(ePos.tx, ePos.ty, ePos.tz, ePos.ox, ePos.oy, ePos.oz);
    rs_knl::FireWeaponAction fireAct(pPlayer);
    fireAct.execute(50, pMission, pEnemy);
    CHECK(pEnemy->selectedWeapon() != nullptr);
    CHECK(pEnemy->selectedWeapon()->isInstanceOf(rs_knl::Weapon::Uzi));
    CHECK_FALSE(pEnemy->isEnergyShieldActivated());

    // Unequipped non-depleted Energy Shield recharges back toward capacity over time
    pEnemy->animate(100);
    CHECK(pShield->ammoRemaining() > drainedAmmo);

    // Permanently dead battery (0 ammo) does NOT recharge
    pShield->setAmmoRemaining(0);
    pEnemy->animate(200);
    CHECK(pShield->ammoRemaining() == 0);

    misMgr.setMission(nullptr);
    delete pMission;
}

TEST_CASE("NPC engagement rules match DOS Police Guard and Criminal behaviors", "[aitactics][npc]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::Map map(&tileMgr, 1);
    int nbTiles = 20 * 20 * 3;
    std::vector<rs_eng::Tile *> tiles(nbTiles, tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    map.setTiles(20, 20, 3, tiles.data());

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));
    misMgr.setMission(&mission);

    auto makeNpc = [&](int id, rs_knl::PedInstance::PedType type, bool ourAgent, int tx, int ty) {
        auto *p = new rs_knl::PedInstance(id, &map, type, ourAgent, 128);
        p->setStartHealth(16, true);
        p->setSightRange(1500);
        p->initAllLevelsForIPAType(IPAStim::Perception, 208, 80, 208);
        p->initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
        p->setPosition(rs_knl::TilePoint(tx, ty, 1, 128, 128, 0));
        mission.addPed(p);
        return p;
    };

    SECTION("Guards engage both Player Agents and Enemy Syndicate Agents while respecting CloneShield") {
        auto *pGuard = makeNpc(64, rs_knl::PedInstance::kPedTypeGuard, false, 5, 5);
        pGuard->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        auto *pGuardBehv = new rs_knl::PlayerHostileBehaviourComponent();
        pGuard->behaviour().addComponent(pGuardBehv);

        auto *pEnemyAgent = makeNpc(8, rs_knl::PedInstance::kPedTypeAgent, false, 6, 5);
        pEnemyAgent->setFactionId(LevelData::kAIFactionBlue);

        pGuard->behaviour().execute(100, &mission);
        CHECK(pGuardBehv->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusFollowAndShoot);

        // CloneShield disguises Enemy Agents from Guards cleanly
        rs_knl::Weapon shieldDef(rs_knl::Weapon::CloneShield, config);
        pEnemyAgent->addWeapon(new rs_knl::WeaponInstance(&shieldDef, 0, nullptr));
        pEnemyAgent->selectMedikitOrShield(rs_knl::Weapon::CloneShield);
        REQUIRE(pEnemyAgent->isCloneShieldActivated());
        pGuard->behaviour().execute(100, &mission);
        CHECK(pGuardBehv->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusPendingEndFollow);
    }

    SECTION("Police autonomously engage armed Agents only and ignore armed Guards, Criminals, and persuaded NPCs") {
        auto *pCop = makeNpc(65, rs_knl::PedInstance::kPedTypePolice, false, 5, 5);
        pCop->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pCop->addToDefaultActions(new rs_knl::WalkToDirectionAction());
        pCop->addMovementAction(pCop->defaultAction(), false);
        pCop->behaviour().addComponent(new rs_knl::PoliceBehaviourComponent());

        auto *pPlayer = makeNpc(0, rs_knl::PedInstance::kPedTypeAgent, true, 1, 1);
        mission.getSquad()->setMember(rs_knl::Squad::kSlot1, pPlayer);

        // Armed Guard nearby -> Police ignore
        auto *pArmedGuard = makeNpc(66, rs_knl::PedInstance::kPedTypeGuard, false, 6, 5);
        pArmedGuard->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pArmedGuard->selectWeapon((size_t)0);
        mission.addArmedPed(pArmedGuard);

        // Armed Criminal nearby -> Police ignore
        auto *pArmedCrim = makeNpc(67, rs_knl::PedInstance::kPedTypeCriminal, false, 6, 5);
        pArmedCrim->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pArmedCrim->selectWeapon((size_t)0);
        mission.addArmedPed(pArmedCrim);

        // Armed persuaded Civilian nearby -> Police ignore
        auto *pPersCiv = makeNpc(68, rs_knl::PedInstance::kPedTypeCivilian, false, 6, 5);
        pPersCiv->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pPersCiv->selectWeapon((size_t)0);
        pPersCiv->setNewOwner(pPlayer);
        mission.addArmedPed(pPersCiv);

        pCop->behaviour().execute(250, &mission);
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionDefault));

        // Direct hit on Police from a non-agent STILL triggers Police retaliation
        rs_knl::DamageToInflict directHit;
        directHit.dtype = rs_knl::kDmgTypeBullet;
        directHit.dvalue = 1;
        directHit.d_owner = pArmedCrim;
        directHit.originLocW = pArmedCrim->position();
        pCop->handleHit(directHit);
        REQUIRE(pCop->altAction() != nullptr);
        pCop->executeAction(50, &mission);
        pCop->handleAnimationEnded();
        pCop->executeAction(500, &mission);
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));

        // Second Police officer autonomously engages an armed Enemy Syndicate Agent
        auto *pCop2 = makeNpc(69, rs_knl::PedInstance::kPedTypePolice, false, 12, 12);
        pCop2->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pCop2->addToDefaultActions(new rs_knl::WalkToDirectionAction());
        pCop2->addMovementAction(pCop2->defaultAction(), false);
        pCop2->behaviour().addComponent(new rs_knl::PoliceBehaviourComponent());

        auto *pEnemyAgent = makeNpc(8, rs_knl::PedInstance::kPedTypeAgent, false, 13, 12);
        pEnemyAgent->setFactionId(LevelData::kAIFactionBlue);
        pEnemyAgent->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pEnemyAgent->selectWeapon((size_t)0);
        mission.addArmedPed(pEnemyAgent);

        pCop2->behaviour().execute(250, &mission);
        CHECK(pCop2->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
    }

    SECTION("Criminals are peaceful until attacked, retaliating if armed or fleeing if unarmed") {
        rs_knl::PedManager pedMgr;

        auto *pPlayer = makeNpc(0, rs_knl::PedInstance::kPedTypeAgent, true, 5, 5);
        mission.getSquad()->setMember(rs_knl::Squad::kSlot1, pPlayer);
        pPlayer->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pPlayer->selectWeapon((size_t)0);
        mission.addArmedPed(pPlayer);

        LevelData::People crimRec{};
        crimRec.type_ped = 0x10;
        crimRec.location = LevelData::kPeopleLocAboveWalkSurf;
        crimRec.mapposx[1] = 6;
        crimRec.mapposx[0] = 128;
        crimRec.mapposy[1] = 5;
        crimRec.mapposy[0] = 128;
        crimRec.mapposz[0] = 128;
        crimRec.health[0] = 16;

        rs_knl::PedInstance *pArmedCrim = pedMgr.loadInstance(crimRec, 70, &map, 1, false);
        REQUIRE(pArmedCrim != nullptr);
        pArmedCrim->setPosition(rs_knl::TilePoint(6, 5, 1, 128, 128, 0));
        pArmedCrim->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pArmedCrim->addToDefaultActions(new rs_knl::WalkToDirectionAction());
        pArmedCrim->addMovementAction(pArmedCrim->defaultAction(), false);
        mission.addPed(pArmedCrim);

        rs_knl::PedInstance *pUnarmedCrim = pedMgr.loadInstance(crimRec, 71, &map, 1, false);
        REQUIRE(pUnarmedCrim != nullptr);
        pUnarmedCrim->setPosition(rs_knl::TilePoint(6, 6, 1, 128, 128, 0));
        pUnarmedCrim->addToDefaultActions(new rs_knl::WalkToDirectionAction());
        pUnarmedCrim->addMovementAction(pUnarmedCrim->defaultAction(), false);
        mission.addPed(pUnarmedCrim);

        auto *pArmedComp = pArmedCrim->behaviour().getComponent<rs_knl::CriminalBehaviourComponent>();
        auto *pUnarmedComp = pUnarmedCrim->behaviour().getComponent<rs_knl::CriminalBehaviourComponent>();
        REQUIRE(pArmedComp != nullptr);
        REQUIRE(pUnarmedComp != nullptr);

        // Unprovoked: neither criminal attacks or panics just because an agent drew a weapon nearby
        pArmedCrim->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pPlayer);
        pUnarmedCrim->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pPlayer);
        pArmedCrim->behaviour().execute(500, &mission);
        pUnarmedCrim->behaviour().execute(500, &mission);
        CHECK(pArmedComp->status() == rs_knl::CriminalBehaviourComponent::kCrimStatusDefault);
        CHECK(pUnarmedComp->status() == rs_knl::CriminalBehaviourComponent::kCrimStatusDefault);
        CHECK_FALSE(pUnarmedCrim->isInPanic());

        // Provoked by bullet hit: armed criminal retaliates, unarmed criminal flees
        rs_knl::DamageToInflict hit;
        hit.dtype = rs_knl::kDmgTypeBullet;
        hit.dvalue = 2;
        hit.d_owner = pPlayer;
        pArmedCrim->handleHit(hit);
        pUnarmedCrim->handleHit(hit);

        CHECK(pArmedComp->status() == rs_knl::CriminalBehaviourComponent::kCrimStatusRetaliate);
        CHECK(pArmedCrim->isArmed());
        CHECK(pUnarmedComp->status() == rs_knl::CriminalBehaviourComponent::kCrimStatusFlee);
        CHECK(pUnarmedCrim->isInPanic());
    }

    misMgr.setMission(nullptr);
}

TEST_CASE("Mode 1 Agent Commands, TrainHead Driving, and Vehicle Disembark Execution", "[aitactics][modes]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);

    rs_knl::Map map(&tileMgr, 1);
    const int maxX = 20, maxY = 20, maxZ = 3;
    std::vector<rs_eng::Tile *> tiles(maxX * maxY * maxZ, tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    for (int y = 0; y < maxY; ++y) {
        for (int x = 0; x < maxX; ++x) {
            tiles[(y * maxX + x) * maxZ + 0] = tileMgr.getTile(225); // Walkable crossing surface for Z=1
        }
    }
    map.setTiles(maxX, maxY, maxZ, tiles.data());

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));
    mission.initDefaultTactics();
    misMgr.setMission(&mission);

    // Enemy Blue agent starting on walkable surface at (5, 5, 1)
    auto *pEnemy = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
    pEnemy->setStartHealth(16, true);
    pEnemy->setFactionId(LevelData::kAIFactionBlue);
    pEnemy->setPosition(rs_knl::TilePoint(5, 5, 1, 128, 128, 0));
    auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
    pEnemy->behaviour().addComponent(pHos);
    mission.addPed(pEnemy);

    // Vehicle at slot 0 (offset 0x5C02) parked at (8, 5, 1)
    auto *pCar = new rs_knl::GenericCar(0, rs_knl::Vehicle::kVehicleTypeRegularCar, &map, 100);
    pCar->setStartHealth(30);
    pCar->resetHealth();
    pCar->setPosition(rs_knl::TilePoint(8, 5, 1, 128, 128, 0));
    mission.addVehicle(pCar);

    mission.buildNavigationGraph();

    // Tactic chain:
    // n1: Mode 1 sub_mode=3 (Move / Drive to Coords (7, 5, 1))
    // -> n2: Mode 1 sub_mode=9 (Board vehicle at offset 0x5C02)
    // -> n3: Mode 1 sub_mode=25 (Exit Vehicle)
    // -> n4: Mode 3 (Eliminate Faction)
    int n1 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand,
                               static_cast<uint16_t>(7 * 256 + 128),
                               static_cast<uint16_t>(5 * 256 + 128),
                               static_cast<uint16_t>(1 * 128), 0);
    int n2 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand,
                               0x5C02, 0, 0, n1);
    int n3 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand,
                               0, 0, 0, n2);
    int n4 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction,
                               0, 0, 0, n3);
    REQUIRE(n1 > 0);
    REQUIRE(n2 > 0);
    REQUIRE(n3 > 0);
    REQUIRE(n4 > 0);
    mission.tactics().entries[n1].sub_mode = LevelData::kAITacticCmdGoto;
    mission.tactics().entries[n2].sub_mode = LevelData::kAITacticCmdBoardVehicle;
    mission.tactics().entries[n3].sub_mode = LevelData::kAITacticCmdExitVehicle;

    pHos->setFactionId(LevelData::kAIFactionBlue);
    pHos->initFromTactic(&mission, n1);
    pHos->setStartupDelayTicks(0);

    // 1. Mode 1 sub_mode=3 walks to (7, 5, 1) and advances to n2 (Board Vehicle)
    for (int t = 0; t < 80 && pHos->currentTacticIndex() == n1; ++t) {
        mission.handleTick(100, 100);
    }
    REQUIRE(pHos->currentTacticIndex() == n2);
    CHECK(pEnemy->position().tx == 7);
    CHECK(pEnemy->position().ty == 5);
    CHECK_FALSE(pHos->isHunter());

    // 2. Mode 1 sub_mode=9 boards vehicle slot 0 (0x5C02) and advances to n3 (Exit Vehicle)
    bool wasInVehicle = false;
    for (int t = 0; t < 80 && pHos->currentTacticIndex() == n2; ++t) {
        mission.handleTick(100, 100);
        if (pEnemy->inVehicle() == pCar) {
            wasInVehicle = true;
        }
    }
    REQUIRE(wasInVehicle);
    REQUIRE(pHos->currentTacticIndex() == n3);
    CHECK_FALSE(pHos->isHunter());

    // 3. Mode 1 sub_mode=25 disembarks the vehicle and advances to n4 (Mode 3 Eliminate Faction)
    for (int t = 0; t < 40 && pHos->currentTacticIndex() == n3; ++t) {
        mission.handleTick(100, 100);
    }
    REQUIRE(pHos->currentTacticIndex() == n4);
    CHECK(pEnemy->inVehicle() == nullptr);
    CHECK(pHos->tacticMode() == LevelData::kAITacticModeEliminateFaction);
    CHECK(pHos->isHunter());

    misMgr.setMission(nullptr);
}

TEST_CASE("All AI Tactic Modes (1 TrainHead/Follow, 2 TimeBomb, 5 Split/Regroup, 6 SelfDestruct, 7 Timed/Prox, 8 Assassinate, 9 Persuade, 10 DestroyVeh)", "[aitactics][modes][all][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);

    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);

    auto buildWalkableMission = [&](rs_knl::Map &map, rs_knl::Mission &mission) {
        const int maxX = 24, maxY = 24, maxZ = 3;
        std::vector<rs_eng::Tile *> tiles(maxX * maxY * maxZ, tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
        for (int y = 0; y < maxY; ++y) {
            for (int x = 0; x < maxX; ++x) {
                tiles[(y * maxX + x) * maxZ + 0] = tileMgr.getTile(225);
            }
        }
        map.setTiles(maxX, maxY, maxZ, tiles.data());
        REQUIRE(mission.init(&map));
        mission.initDefaultTactics();
        misMgr.setMission(&mission);
    };

    SECTION("Mode 1 sub_mode=3 drives TrainHead and Mode 1 sub_mode=4 follows target ped") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        auto *pTrain = new rs_knl::TrainHead(0, rs_knl::Vehicle::kVehicleTypeTrainHead, &map, 100, true, 1280);
        pTrain->setPosition(rs_knl::TilePoint(4, 10, 1, 128, 128, 0));
        mission.addVehicle(pTrain);

        auto *pDriver = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 256);
        pDriver->setStartHealth(16, true);
        pDriver->setFactionId(LevelData::kAIFactionBlue);
        pDriver->setPosition(rs_knl::TilePoint(4, 10, 1, 128, 128, 0));
        auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
        pDriver->behaviour().addComponent(pHos);
        mission.addPed(pDriver);
        pTrain->addPassenger(pDriver);
        pTrain->setDriver(pDriver);

        auto *pEscortTarget = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pEscortTarget->setStartHealth(8, true);
        pEscortTarget->setPosition(rs_knl::TilePoint(16, 10, 1, 128, 128, 0));
        mission.addPed(pEscortTarget);

        mission.buildNavigationGraph();

        int nDrive = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand,
                                       static_cast<uint16_t>(12 * 256 + 128),
                                       static_cast<uint16_t>(10 * 256 + 128),
                                       static_cast<uint16_t>(1 * 128), 0);
        int nExit = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand, 0, 0, 0, nDrive);
        int nFollow = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand,
                                        static_cast<uint16_t>(2 + 64 * 92), 0, 0, nExit);
        int nFinal = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nFollow);
        mission.tactics().entries[nDrive].sub_mode = LevelData::kAITacticCmdGoto;
        mission.tactics().entries[nExit].sub_mode = LevelData::kAITacticCmdExitVehicle;
        mission.tactics().entries[nFollow].sub_mode = LevelData::kAITacticCmdFollowEntity;

        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, nDrive);
        pHos->setStartupDelayTicks(0);

        for (int t = 0; t < 120 && pHos->currentTacticIndex() == nDrive; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pTrain->position().tx >= 10);
        CHECK(pHos->currentTacticIndex() != nDrive);

        for (int t = 0; t < 200 && pHos->currentTacticIndex() != nFinal; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pHos->currentTacticIndex() == nFinal);
        CHECK(pDriver->isCloseTo(pEscortTarget, 512));
        misMgr.setMission(nullptr);
    }

    SECTION("Mode 2 plants and activates TimeBomb from inventory") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        auto *pBomb = rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::TimeBomb));
        REQUIRE(pBomb != nullptr);
        auto *pEnemy = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pEnemy->setStartHealth(16, true);
        pEnemy->setFactionId(LevelData::kAIFactionBlue);
        pEnemy->setPosition(rs_knl::TilePoint(8, 8, 1, 128, 128, 0));
        pEnemy->addWeapon(pBomb);
        auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
        pEnemy->behaviour().addComponent(pHos);
        mission.addPed(pEnemy);
        mission.buildNavigationGraph();

        int nPlant = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModePlantTimeBomb, 0, 0, 0, 0);
        int nNext = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nPlant);

        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, nPlant);
        pHos->setStartupDelayTicks(0);

        mission.handleTick(50, 50);
        CHECK_FALSE(pEnemy->hasWeapon(rs_knl::Weapon::TimeBomb));
        CHECK(mission.numWeaponsOnGround() == 1);
        CHECK(mission.weaponOnGround(0) == pBomb);
        CHECK_FALSE(pBomb->hasOwner());
        CHECK(pHos->currentTacticIndex() == nNext);
        for (int t = 0; t < 250 && !pBomb->isDead(); ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pBomb->isDead());
        misMgr.setMission(nullptr);
    }

    SECTION("Mode 5 splits squad across separate root chains and regroups") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        auto *pA1 = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pA1->setStartHealth(16, true);
        pA1->setFactionId(LevelData::kAIFactionBlue);
        pA1->setPosition(rs_knl::TilePoint(6, 6, 1, 128, 128, 0));
        auto *pH1 = new rs_knl::PlayerHostileBehaviourComponent();
        pA1->behaviour().addComponent(pH1);
        mission.addPed(pA1);

        auto *pA2 = new rs_knl::PedInstance(9, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pA2->setStartHealth(16, true);
        pA2->setFactionId(LevelData::kAIFactionBlue);
        pA2->setPosition(rs_knl::TilePoint(7, 6, 1, 128, 128, 0));
        auto *pH2 = new rs_knl::PlayerHostileBehaviourComponent();
        pA2->behaviour().addComponent(pH2);
        mission.addPed(pA2);
        auto *pOrangeTarget = new rs_knl::PedInstance(16, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pOrangeTarget->setStartHealth(16, true);
        pOrangeTarget->setFactionId(LevelData::kAIFactionOrange);
        pOrangeTarget->setPosition(rs_knl::TilePoint(18, 6, 1, 128, 128, 0));
        mission.addPed(pOrangeTarget);

        auto *pYellowTarget = new rs_knl::PedInstance(24, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pYellowTarget->setStartHealth(16, true);
        pYellowTarget->setFactionId(LevelData::kAIFactionYellow1);
        pYellowTarget->setPosition(rs_knl::TilePoint(18, 12, 1, 128, 128, 0));
        mission.addPed(pYellowTarget);
        mission.buildNavigationGraph();

        int nSplit = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeSquadSplitRegroup, 0, 0, 0, 0);
        int nRootB = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, LevelData::kAIFactionOrange, 0, 0, 0);
        int nRootC = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, LevelData::kAIFactionYellow1, 0, 0, 0);

        pH1->setFactionId(LevelData::kAIFactionBlue);
        pH1->initFromTactic(&mission, nSplit);
        pH1->setStartupDelayTicks(0);
        pH2->setFactionId(LevelData::kAIFactionBlue);
        pH2->initFromTactic(&mission, nSplit);
        pH2->setStartupDelayTicks(0);

        mission.handleTick(50, 50);
        CHECK_FALSE(mission.isSquadGrouped(LevelData::kAIFactionBlue));
        CHECK(pH1->currentTacticIndex() == nRootB);
        CHECK(pH2->currentTacticIndex() == nRootC);

        int nRegroup = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeSquadSplitRegroup, 1, 0, 0, nRootB);
        int nSharedEnd = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nRegroup);
        pH1->initFromTactic(&mission, nRegroup);
        pH1->setStartupDelayTicks(0);
        mission.handleTick(50, 50);
        CHECK(mission.isSquadGrouped(LevelData::kAIFactionBlue));
        CHECK(pH1->currentTacticIndex() == nSharedEnd);
        CHECK(pH2->currentTacticIndex() == nSharedEnd);
        misMgr.setMission(nullptr);
    }

    SECTION("Mode 6 self-destructs with Chest cyberware and destroys ridden vehicle") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        auto *pCar = new rs_knl::GenericCar(0, rs_knl::Vehicle::kVehicleTypeRegularCar, &map, 100);
        pCar->setStartHealth(30);
        pCar->resetHealth();
        pCar->setPosition(rs_knl::TilePoint(10, 10, 1, 128, 128, 0));
        mission.addVehicle(pCar);

        auto *pEnemy = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pEnemy->setStartHealth(16, true);
        pEnemy->setFactionId(LevelData::kAIFactionBlue);
        pEnemy->setPosition(rs_knl::TilePoint(10, 10, 1, 128, 128, 0));
        pEnemy->addMod(modMgr.getMod(rs_knl::Mod::MOD_CHEST, rs_knl::Mod::MOD_V2));
        auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
        pEnemy->behaviour().addComponent(pHos);
        mission.addPed(pEnemy);
        pCar->addPassenger(pEnemy);
        mission.buildNavigationGraph();

        int nBoom = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeSelfDestruct, 0, 0, 0, 0);
        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, nBoom);
        pHos->setStartupDelayTicks(0);

        mission.handleTick(50, 50);
        CHECK(pCar->isDead());
        CHECK(pEnemy->isDead());
        CHECK(pHos->currentTacticIndex() == nBoom);
        misMgr.setMission(nullptr);
    }

    SECTION("Mode 7 distinguishes timed (p1<=100, including terminal -> Tactic 0) from strict proximity-only (p1>100)") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        // Configure Tactic 0 fallback (Mode 3 Eliminate Player) and ai_tick_interval = 14
        mission.tactics().entries[0].faction_id = LevelData::kAIFactionWildcard;
        mission.tactics().entries[0].mode = LevelData::kAITacticModeEliminateFaction;
        mission.tactics().entries[0].sub_filter = 0;
        rs_utl::WRITE_LE_UINT16(mission.tactics().entries[0].param1, LevelData::kAIFactionPlayer);
        mission.tactics().header.ai_tick_interval = 14;

        auto *pEnemy = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pEnemy->setStartHealth(16, true);
        pEnemy->setFactionId(LevelData::kAIFactionBlue);
        pEnemy->setPosition(rs_knl::TilePoint(5, 5, 1, 128, 128, 0));
        auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
        pEnemy->behaviour().addComponent(pHos);
        mission.addPed(pEnemy);
        mission.buildNavigationGraph();

        int nTimed = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 2, 0, 0, 0);
        int nProxOnly = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 200, 0, 0, nTimed);
        int nEnd = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nProxOnly);

        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, nTimed);
        pHos->setStartupDelayTicks(0);

        // With ai_tick_interval = 14, initial Mode 7 timer=2 lasts (2 + 1) * 14 * 96 = 4032ms
        for (int t = 0; t < 30; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pHos->currentTacticIndex() == nTimed);

        for (int t = 0; t < 11; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pHos->currentTacticIndex() == nProxOnly);

        // Proximity-only (p1=200) must NOT advance from time alone
        for (int t = 0; t < 60; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pHos->currentTacticIndex() == nProxOnly);
        CHECK_FALSE(pHos->currentTacticIndex() == nEnd);

        // Terminal Mode 7 (next==0) with ai_tick_interval=0 and timer=3 expires in ~288ms -> falls back to Tactic 0
        mission.clearTactics(LevelData::kAIFactionBlue);
        mission.tactics().header.ai_tick_interval = 0;
        int nTermTimed = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 3, 0, 0, 0);
        pHos->initFromTactic(&mission, nTermTimed);
        pHos->setStartupDelayTicks(0);
        for (int t = 0; t < 5; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pHos->currentTacticIndex() == 0);
        CHECK(pHos->isHunter());

        // Fixed 15-tile alert perimeter requires ALL living player agents within 15 tiles
        int nProxRange = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 200, 0, 0, 0);
        pHos->initFromTactic(&mission, nProxRange);
        pHos->setStartupDelayTicks(0);
        auto *pPlayer0 = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 128);
        pPlayer0->setStartHealth(16, true);
        pPlayer0->setPosition(rs_knl::TilePoint(15, 5, 1, 128, 128, 0)); // 10 tiles (< 15)
        mission.addPed(pPlayer0);
        mission.getSquad()->setMember(0, pPlayer0);

        auto *pPlayer1 = new rs_knl::PedInstance(1, &map, rs_knl::PedInstance::kPedTypeAgent, true, 128);
        pPlayer1->setStartHealth(16, true);
        pPlayer1->setPosition(rs_knl::TilePoint(22, 5, 1, 128, 128, 0)); // 17 tiles (> 15)
        mission.addPed(pPlayer1);
        mission.getSquad()->setMember(1, pPlayer1);

        // One close player + one distant living player -> must NOT trigger
        mission.handleTick(50, 50);
        CHECK(pHos->currentTacticIndex() == nProxRange);
        CHECK_FALSE(pHos->isHunter());

        // Move second living player within 15 tiles -> triggers immediately
        pPlayer1->setPosition(rs_knl::TilePoint(15, 6, 1, 128, 128, 0));
        mission.handleTick(50, 50);
        CHECK(pHos->currentTacticIndex() == 0);
        CHECK(pHos->isHunter());

        misMgr.setMission(nullptr);
    }

    SECTION("Mode 8 hunts specific target ped and Mode 9 persuades specific target ped") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        auto *pPersuaderWpn = rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Persuadatron));
        auto *pPistolWpn = rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Pistol));
        REQUIRE(pPersuaderWpn != nullptr);
        REQUIRE(pPistolWpn != nullptr);

        auto *pEnemy = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pEnemy->setStartHealth(16, true);
        pEnemy->setFactionId(LevelData::kAIFactionBlue);
        pEnemy->setPosition(rs_knl::TilePoint(5, 5, 1, 128, 128, 0));
        pEnemy->addWeapon(pPistolWpn);
        pEnemy->addWeapon(pPersuaderWpn);
        auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
        pEnemy->behaviour().addComponent(pHos);
        mission.addPed(pEnemy);

        auto *pVictim = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pVictim->setStartHealth(8, true);
        pVictim->setPosition(rs_knl::TilePoint(6, 5, 1, 128, 128, 0));
        mission.addPed(pVictim);

        auto *pConvertTarget = new rs_knl::PedInstance(65, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pConvertTarget->setStartHealth(8, true);
        pConvertTarget->setPosition(rs_knl::TilePoint(6, 5, 1, 128, 128, 0));
        mission.addPed(pConvertTarget);

        mission.buildNavigationGraph();

        int nAssassinate = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAssassinatePed,
                                             static_cast<uint16_t>(2 + 64 * 92), 0, 0, 0);
        int nPersuade = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModePersuadePed,
                                          static_cast<uint16_t>(2 + 65 * 92), 0, 0, nAssassinate);
        int nDone = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nPersuade);

        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, nAssassinate);
        pHos->setStartupDelayTicks(0);

        mission.handleTick(50, 50);
        CHECK(pHos->isHunter());
        CHECK(pHos->target() == pVictim);

        // Killing the target advances Mode 8 -> Mode 9 Persuade
        pVictim->setHealth(0);
        mission.handleTick(50, 50);
        REQUIRE(pHos->currentTacticIndex() == nPersuade);

        // Mode 9 approaches within 1 tile, triggers real Persuadertron hit, and advances to Mode 3
        for (int t = 0; t < 40 && pHos->currentTacticIndex() == nPersuade; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pConvertTarget->isPersuaded());
        CHECK(pConvertTarget->owner() == pEnemy);
        CHECK(pHos->currentTacticIndex() == nDone);
        misMgr.setMission(nullptr);
    }

    SECTION("Mode 10 destroys target vehicle and advances") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        auto *pMinigun = rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Minigun));
        REQUIRE(pMinigun != nullptr);

        auto *pEnemy = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pEnemy->setSize(32, 32, 256);
        pEnemy->setStartHealth(16, true);
        pEnemy->setFactionId(LevelData::kAIFactionBlue);
        pEnemy->setPosition(rs_knl::TilePoint(5, 5, 1, 128, 128, 0));
        pEnemy->addWeapon(pMinigun);
        auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
        pEnemy->behaviour().addComponent(pHos);
        mission.addPed(pEnemy);

        auto *pCar = new rs_knl::GenericCar(0, rs_knl::Vehicle::kVehicleTypeRegularCar, &map, 100);
        pCar->setSize(256, 256, 192);
        pCar->setStartHealth(8);
        pCar->resetHealth();
        pCar->setPosition(rs_knl::TilePoint(7, 5, 1, 128, 128, 0));
        mission.addVehicle(pCar);
        mission.buildNavigationGraph();

        int nDestroyVeh = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeDestroyVehicle, 0x5C02, 0, 0, 0);
        int nAfter = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nDestroyVeh);

        pHos->setFactionId(LevelData::kAIFactionBlue);
        pHos->initFromTactic(&mission, nDestroyVeh);
        pHos->setStartupDelayTicks(0);

        for (int t = 0; t < 100 && pHos->currentTacticIndex() == nDestroyVeh; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pCar->isDead());
        CHECK(pEnemy->perception().amount() == 100);
        CHECK(pHos->currentTacticIndex() == nAfter);
        misMgr.setMission(nullptr);
    }

    SECTION("Strict original parity: Op20 All IPA, Op9 per-agent Board, Mode 2 in vehicle, Mode 6 no Chest, grouped chains, Mode 3 weakest & wipeout, Mode 9 owner") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        buildWalkableMission(map, mission);

        // 1. Mode 1 Op 20 reads param1/param2/param3 independently (0xFFFF = unchanged)
        auto *pAgent0 = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pAgent0->setStartHealth(16, true);
        pAgent0->setFactionId(LevelData::kAIFactionBlue);
        pAgent0->setPosition(rs_knl::TilePoint(5, 5, 1, 128, 128, 0));
        pAgent0->setIPAAmount(IPAStim::Perception, 40);
        auto *pHos0 = new rs_knl::PlayerHostileBehaviourComponent();
        pAgent0->behaviour().addComponent(pHos0);
        mission.addPed(pAgent0);

        auto *pAgent1 = new rs_knl::PedInstance(9, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pAgent1->setStartHealth(16, true);
        pAgent1->setFactionId(LevelData::kAIFactionBlue);
        pAgent1->setPosition(rs_knl::TilePoint(16, 16, 1, 128, 128, 0));
        auto *pHos1 = new rs_knl::PlayerHostileBehaviourComponent();
        pAgent1->behaviour().addComponent(pHos1);
        mission.addPed(pAgent1);

        auto *pCar = new rs_knl::GenericCar(0, rs_knl::Vehicle::kVehicleTypeRegularCar, &map, 100);
        pCar->setStartHealth(30);
        pCar->resetHealth();
        pCar->setPosition(rs_knl::TilePoint(6, 5, 1, 128, 128, 0));
        mission.addVehicle(pCar);
        mission.buildNavigationGraph();

        int nIpa = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand, 255, 0, 0xFFFF, 0);
        mission.tactics().entries[nIpa].sub_mode = LevelData::kAITacticCmdSetAllIPA;
        pHos0->setFactionId(LevelData::kAIFactionBlue);
        pHos0->initFromTactic(&mission, nIpa);
        pHos0->setStartupDelayTicks(0);
        pHos1->setFactionId(LevelData::kAIFactionBlue);
        pHos1->initFromTactic(&mission, nIpa);
        pHos1->setStartupDelayTicks(5000);

        mission.handleTick(50, 50);
        CHECK(pAgent0->adrenaline().amount() == 100);
        CHECK(pAgent0->intelligence().amount() == 0);
        CHECK(pAgent0->perception().amount() == 40);

        // 2. Mode 1 Op 9 Board Vehicle advances per-agent without waiting for distant squadmate
        mission.clearTactics(LevelData::kAIFactionBlue);
        int nBoard = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand, 0x5C02, 0, 0, 0);
        int nPostBoard = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeAgentCommand,
                                           static_cast<uint16_t>(10 * 256 + 128),
                                           static_cast<uint16_t>(5 * 256 + 128),
                                           static_cast<uint16_t>(1 * 128), nBoard);
        mission.tactics().entries[nBoard].sub_mode = LevelData::kAITacticCmdBoardVehicle;
        mission.tactics().entries[nPostBoard].sub_mode = LevelData::kAITacticCmdGoto;
        pHos0->initFromTactic(&mission, nBoard);
        pHos0->setStartupDelayTicks(0);
        pHos1->initFromTactic(&mission, nBoard);
        pHos1->setStartupDelayTicks(5000);
        for (int t = 0; t < 40 && pHos0->currentTacticIndex() == nBoard; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pAgent0->inVehicle() == pCar);
        CHECK(pHos0->currentTacticIndex() == nPostBoard);
        CHECK(pHos1->currentTacticIndex() == nBoard);

        // 3. Mode 2 skips dropping Time Bomb while inside vehicle and advances
        mission.clearTactics(LevelData::kAIFactionBlue);
        auto *pBomb = rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::TimeBomb));
        REQUIRE(pBomb != nullptr);
        pAgent0->addWeapon(pBomb);
        int nBomb = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModePlantTimeBomb, 0, 0, 0, 0);
        int nAfterBomb = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nBomb);
        pHos0->initFromTactic(&mission, nBomb);
        pHos0->setStartupDelayTicks(0);
        mission.handleTick(50, 50);
        CHECK(pAgent0->hasWeapon(rs_knl::Weapon::TimeBomb));
        CHECK(mission.numWeaponsOnGround() == 0);
        CHECK(pHos0->currentTacticIndex() == nAfterBomb);

        // 4. Mode 6 without Chest cyberware aborts safely (no death, no vehicle damage)
        mission.clearTactics(LevelData::kAIFactionBlue);
        int nSelfDestruct = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeSelfDestruct, 0, 0, 0, 0);
        pHos0->initFromTactic(&mission, nSelfDestruct);
        pHos0->setStartupDelayTicks(0);
        mission.handleTick(50, 50);
        CHECK(pAgent0->isAlive());
        CHECK_FALSE(pCar->isDead());

        // Eject pAgent0 cleanly before foot tests
        pCar->dropPassenger(pAgent0);

        // 5. Grouped multi-chain progression + self-targeted root skip + Mode 3 periodic wipeout
        mission.clearTactics(LevelData::kAIFactionBlue);
        mission.resetSquadTacticState();
        // Configure Tactic 0 as enabled fallback (Mode 3 vs Player)
        mission.tactics().entries[0].faction_id = LevelData::kAIFactionWildcard;
        mission.tactics().entries[0].mode = LevelData::kAITacticModeEliminateFaction;
        mission.tactics().entries[0].sub_filter = 0;
        rs_utl::WRITE_LE_UINT16(mission.tactics().entries[0].param1, LevelData::kAIFactionPlayer);

        int nSelfSkip = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, LevelData::kAIFactionBlue, 0, 0, 0);
        int nChain1 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, LevelData::kAIFactionOrange, 0, 0, 0);
        int nChain2 = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, LevelData::kAIFactionYellow1, 0, 0, 0);
        (void)nSelfSkip;
        CHECK(mission.getRootTacticIndex(LevelData::kAIFactionBlue) == nChain1);

        pHos0->initFromTactic(&mission, nChain1);
        pHos0->setStartupDelayTicks(0);
        // Orange (target 2) and Yellow1 (target 3) have 0 living agents -> Mode 3 periodic wipeout advances Chain 1 -> Chain 2 -> Tactic 0 without looping
        mission.handleTick(50, 50);
        CHECK(pHos0->currentTacticIndex() == nChain2);
        mission.handleTick(50, 50);
        CHECK(pHos0->currentTacticIndex() == 0);

        // 6. Mode 3 weakest-target selection (0x31CD8): picks Pistol player even if Laser + Chest V3 player is closer
        pAgent0->addWeapon(rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Pistol)));
        auto *pStrongPlayer = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 128);
        pStrongPlayer->setStartHealth(16, true);
        pStrongPlayer->setPosition(rs_knl::TilePoint(6, 5, 1, 128, 128, 0)); // 1 tile away
        pStrongPlayer->addMod(modMgr.getMod(rs_knl::Mod::MOD_CHEST, rs_knl::Mod::MOD_V3));
        pStrongPlayer->addWeapon(rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Laser)));
        mission.addPed(pStrongPlayer);
        mission.getSquad()->setMember(0, pStrongPlayer);

        auto *pWeakPlayer = new rs_knl::PedInstance(1, &map, rs_knl::PedInstance::kPedTypeAgent, true, 128);
        pWeakPlayer->setStartHealth(16, true);
        pWeakPlayer->setPosition(rs_knl::TilePoint(14, 5, 1, 128, 128, 0)); // 9 tiles away
        pWeakPlayer->addWeapon(rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Pistol)));
        mission.addPed(pWeakPlayer);
        mission.getSquad()->setMember(1, pWeakPlayer);

        pHos0->initFromTactic(&mission, 0);
        pHos0->setStartupDelayTicks(0);
        mission.handleTick(50, 50);
        CHECK(pHos0->target() == pWeakPlayer);

        // 7. Mode 9 Persuade Target does not complete if target is persuaded by someone else (Player)
        auto *pPersTarget = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pPersTarget->setStartHealth(8, true);
        pPersTarget->setPosition(rs_knl::TilePoint(5, 6, 1, 128, 128, 0));
        mission.addPed(pPersTarget);
        pAgent0->addWeapon(rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Persuadatron)));
        int nPers = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModePersuadePed,
                                      static_cast<uint16_t>(2 + 64 * 92), 0, 0, 0);
        pHos0->initFromTactic(&mission, nPers);
        pHos0->setStartupDelayTicks(0);
        pPersTarget->handlePersuadedBy(pStrongPlayer); // persuaded by player, not pAgent0
        mission.handleTick(50, 50);
        CHECK(pHos0->currentTacticIndex() == nPers);

        // 8. Scenario Type 8 (5x6 box trigger) and Scenario Type 9 (ReleaseToWanderAction)
        auto *pGuard = new rs_knl::PedInstance(75, &map, rs_knl::PedInstance::kPedTypeGuard, false, 128);
        pGuard->setStartHealth(8, true);
        pGuard->setPosition(rs_knl::TilePoint(4, 4, 1, 128, 128, 0));
        pGuard->setDirection(0xA0);
        pGuard->addWeapon(rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Pistol)));
        pGuard->behaviour().addComponent(new rs_knl::PlayerHostileBehaviourComponent());
        mission.addPed(pGuard);
        pGuard->addToDefaultActions(new rs_knl::TriggerAction(6 * 256, rs_knl::WorldPoint(20 * 256, 20 * 256, 1 * 128)));
        pGuard->addToDefaultActions(new rs_knl::ReleaseToWanderAction());
        pGuard->addMovementAction(pGuard->defaultAction(), false);

        // Civilian inside the 5x6 box does NOT trigger Type 8
        auto *pCivInBox = new rs_knl::PedInstance(76, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pCivInBox->setStartHealth(2, true);
        pCivInBox->setPosition(rs_knl::TilePoint(22, 23, 1, 128, 128, 0));
        mission.addPed(pCivInBox);
        pGuard->executeAction(50, &mission);
        CHECK_FALSE(pGuard->isScriptReleasedToWander());

        // Agent outside the 5x6 box (X = 25 > 20 + 4) does NOT trigger
        pStrongPlayer->setPosition(rs_knl::TilePoint(25, 22, 1, 128, 128, 0));
        pGuard->executeAction(50, &mission);
        CHECK_FALSE(pGuard->isScriptReleasedToWander());

        // Agent on wrong Z inside XY does NOT trigger
        pStrongPlayer->setPosition(rs_knl::TilePoint(22, 23, 2, 128, 128, 0));
        pGuard->executeAction(50, &mission);
        CHECK_FALSE(pGuard->isScriptReleasedToWander());

        // Agent inside [20..24]x[20..25] at Z=1 triggers Type 8 and advances into ReleaseToWanderAction (Type 9),
        // without forcing immediate combat at >15 tiles and preserving initial heading 0xA0.
        pStrongPlayer->setPosition(rs_knl::TilePoint(24, 25, 1, 128, 128, 0));
        pGuard->executeAction(50, &mission);
        CHECK(pGuard->isScriptReleasedToWander());
        CHECK((pGuard->initialLevelState() & LevelData::kPeopleStateWalking) != 0);
        CHECK(pGuard->direction() == 0xA0);
        CHECK(dynamic_cast<rs_knl::WalkToDirectionAction *>(pGuard->defaultAction()) != nullptr);
        CHECK_FALSE(pGuard->behaviour().hasHostileEngaged());

        misMgr.setMission(nullptr);
    }
}

TEST_CASE("Enemy Agent Individual Route Override Latency and Mode 7 Wait Protection", "[aitactics][routes]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();

    auto setupMission = [&](rs_knl::Map &map, rs_knl::Mission &mission,
                            rs_knl::PedInstance *&pEnemy, rs_knl::PedInstance *&pPlayer,
                            rs_knl::PlayerHostileBehaviourComponent *&pHos) {
        const int maxX = 24, maxY = 24, maxZ = 3;
        std::vector<rs_eng::Tile *> tiles(maxX * maxY * maxZ,
            tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
        for (int y = 0; y < maxY; ++y) {
            for (int x = 0; x < maxX; ++x) {
                tiles[(y * maxX + x) * maxZ + 0] = tileMgr.getTile(225);
            }
        }
        map.setTiles(maxX, maxY, maxZ, tiles.data());
        REQUIRE(mission.init(&map));
        mission.initDefaultTactics();
        misMgr.setMission(&mission);

        pPlayer = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 128);
        pPlayer->setStartHealth(16, true);
        pPlayer->setPosition(rs_knl::TilePoint(22, 22, 1, 128, 128, 0));
        mission.addPed(pPlayer);
        mission.getSquad()->setMember(0, pPlayer);

        pEnemy = new rs_knl::PedInstance(14, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
        pEnemy->setStartHealth(16, true);
        pEnemy->setFactionId(LevelData::kAIFactionBlue);
        pEnemy->setPosition(rs_knl::TilePoint(2, 2, 1, 128, 128, 0));
        pEnemy->addWeapon(rs_knl::WeaponInstance::createInstance(weaponMgr.getWeapon(rs_knl::Weapon::Pistol)));
        pHos = new rs_knl::PlayerHostileBehaviourComponent();
        pHos->setFactionId(LevelData::kAIFactionBlue);
        pEnemy->behaviour().addComponent(pHos);
        mission.addPed(pEnemy);

        // Looping 2-waypoint individual route
        auto *pWalk1 = new rs_knl::WalkAction(rs_knl::TilePoint(5, 2, 1, 128, 128, 0));
        auto *pWalk2 = new rs_knl::WalkAction(rs_knl::TilePoint(2, 2, 1, 128, 128, 0));
        auto *pReset = new rs_knl::ResetScriptedAction(rs_knl::Action::kActionDefault);
        pEnemy->addToDefaultActions(pWalk1);
        pEnemy->addToDefaultActions(pWalk2);
        pEnemy->addToDefaultActions(pReset);
        pEnemy->addMovementAction(pEnemy->defaultAction(), false);

        mission.buildNavigationGraph();
    };

    SECTION("Tactic[0] fallback overrides individual route on first tick when ai_tick_interval == 0") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        rs_knl::PedInstance *pEnemy = nullptr;
        rs_knl::PedInstance *pPlayer = nullptr;
        rs_knl::PlayerHostileBehaviourComponent *pHos = nullptr;
        setupMission(map, mission, pEnemy, pPlayer, pHos);

        mission.tactics().header.ai_tick_interval = 0;
        mission.tactics().entries[0].faction_id = LevelData::kAIFactionWildcard;
        mission.tactics().entries[0].mode = LevelData::kAITacticModeEliminateFaction;
        mission.tactics().entries[0].sub_filter = 0;
        rs_utl::WRITE_LE_UINT16(mission.tactics().entries[0].param1, LevelData::kAIFactionPlayer);

        int rootIdx = mission.getRootTacticIndex(LevelData::kAIFactionBlue);
        REQUIRE(rootIdx == 0);
        pHos->initFromTactic(&mission, rootIdx);
        pEnemy->setHunter(pHos->isHunter());
        CHECK(pHos->startupDelayTicks() == 0);

        mission.handleTick(50, 50);
        CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusFollowAndShoot);
        CHECK(pHos->target() == pPlayer);
        misMgr.setMission(nullptr);
    }

    SECTION("Mode 7 Wait/Proximity Trigger keeps header-controlled Enemy Agent stationary despite unused Scenarios[]") {
        rs_knl::Map map(&tileMgr, 1);
        rs_knl::Mission mission;
        rs_knl::PedInstance *pEnemy = nullptr;
        rs_knl::PedInstance *pPlayer = nullptr;
        rs_knl::PlayerHostileBehaviourComponent *pHos = nullptr;
        setupMission(map, mission, pEnemy, pPlayer, pHos);

        mission.tactics().header.num_squads = 2;
        mission.tactics().header.peds_per_squad = 8;
        mission.tactics().header.ai_tick_interval = 0;

        rs_knl::ScriptStep wp1;
        wp1.type = LevelData::kScenarioTypeGoto;
        wp1.targetPos = rs_knl::TilePoint(5, 2, 1, 128, 128, 0);
        rs_knl::ScriptStep wp2;
        wp2.type = LevelData::kScenarioTypeGoto;
        wp2.targetPos = rs_knl::TilePoint(2, 2, 1, 128, 128, 0);
        pEnemy->setScriptSteps({ wp1, wp2 });
        pEnemy->setScriptLooping(true);
        REQUIRE(mission.isHeaderControlledEnemyAgent(pEnemy));

        rs_knl::MissionManager::buildScriptedActionsForPed(&mission, pEnemy);
        CHECK(pEnemy->scriptSteps().size() == 2);
        CHECK(pEnemy->defaultAction() == nullptr);

        int nWait = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 200, 0, 0, 0);
        int nHunt = mission.addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nWait);
        REQUIRE(nWait > 0);
        REQUIRE(nHunt > 0);

        int rootIdx = mission.getRootTacticIndex(LevelData::kAIFactionBlue);
        REQUIRE(rootIdx == nWait);
        pHos->initFromTactic(&mission, rootIdx);
        pEnemy->setHunter(pHos->isHunter());

        for (int t = 0; t < 20; ++t) {
            mission.handleTick(100, 100);
        }
        CHECK(pHos->currentTacticIndex() == nWait);
        CHECK(pHos->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusDefault);
        CHECK(pHos->target() == nullptr);
        CHECK(pEnemy->position().tx == 2);
        CHECK(pEnemy->position().ty == 2);
        misMgr.setMission(nullptr);
    }
}

TEST_CASE("Stairs-Spawn Navigation Fix for Siberia (M22) and Mission 6", "[aitactics][pathfinding][stairs][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);
    rs_knl::ModManager modMgr;
    modMgr.reset();
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);
    agentMgr.reset();
    rs_eng::TileManager tileMgr;
    REQUIRE(tileMgr.loadTiles());
    rs_knl::MissionManager misMgr(&tileMgr);

    SECTION("Siberia (M22) Peds 9 and 11 resolve stair FloodNodes while preserving pre-start editor coordinates") {
        LevelData::LevelDataAll levelData22;
        REQUIRE(misMgr.load_level_data(22, levelData22));

        rs_knl::Mission *pMission22 = misMgr.create_mission(levelData22);
        REQUIRE(pMission22 != nullptr);
        REQUIRE(pMission22->buildNavigationGraph());
        misMgr.setMission(pMission22);

        auto findPedBySlot = [&](uint16_t slotId) -> rs_knl::PedInstance * {
            for (size_t i = 0; i < pMission22->numPeds(); ++i) {
                if (auto *p = pMission22->ped(i); p && p->id() == slotId) {
                    return p;
                }
            }
            return nullptr;
        };

        rs_knl::PedInstance *ped9 = findPedBySlot(9);
        rs_knl::PedInstance *ped11 = findPedBySlot(11);
        REQUIRE(ped9 != nullptr);
        REQUIRE(ped11 != nullptr);

        // Before Mission::start(), raw coordinates at tz=3 must stay intact for bit-identical editor saving
        CHECK(ped9->tileX() == 92);
        CHECK(ped9->tileY() == 83);
        CHECK(ped9->tileZ() == 3);
        CHECK(ped11->tileX() == 88);
        CHECK(ped11->tileY() == 77);
        CHECK(ped11->tileZ() == 3);

        // Stair FloodNodes live at z=2 (walkable with outgoing edges), while z=3 above stairs is non-walkable
        const int maxX = pMission22->mmax_x_;
        const int maxXY = pMission22->mmax_m_xy;
        const auto &node9Air    = pMission22->mdpoints_[92 + 83 * maxX + 3 * maxXY];
        const auto &node9Stair  = pMission22->mdpoints_[92 + 83 * maxX + 2 * maxXY];
        const auto &node11Air   = pMission22->mdpoints_[88 + 77 * maxX + 3 * maxXY];
        const auto &node11Stair = pMission22->mdpoints_[88 + 77 * maxX + 2 * maxXY];
        CHECK((node9Air.flags & rs_knl::kWalkable) == 0);
        CHECK((node9Stair.flags & rs_knl::kWalkable) != 0);
        CHECK((node9Stair.dirsSame | node9Stair.dirsAbove | node9Stair.dirsBelow) != 0);
        CHECK((node11Air.flags & rs_knl::kWalkable) == 0);
        CHECK((node11Stair.flags & rs_knl::kWalkable) != 0);
        CHECK((node11Stair.dirsSame | node11Stair.dirsAbove | node11Stair.dirsBelow) != 0);

        // Mission::start() normalizes Peds 9 and 11 onto z=2 with slope-adjusted oz and valid pathing to Ped 0's spawn
        pMission22->start(weaponMgr);
        CHECK(ped9->tileZ() == 2);
        CHECK(ped9->offZ() > 0);
        CHECK(ped11->tileZ() == 2);
        CHECK(ped11->offZ() > 0);

        const rs_knl::TilePoint destPt = pMission22->getSquadSpawnPoint(0);
        for (uint16_t slotId = 8; slotId <= 15; ++slotId) {
            rs_knl::PedInstance *pBlue = findPedBySlot(slotId);
            REQUIRE(pBlue != nullptr);
            CHECK(pBlue->initMovementToDestination(pMission22, destPt));
        }

        misMgr.setMission(nullptr);
        delete pMission22;
    }

    SECTION("Mission 6 (M06) stairs-spawned Blue agents navigate cleanly after start()") {
        LevelData::LevelDataAll levelData6;
        REQUIRE(misMgr.load_level_data(6, levelData6));

        rs_knl::Mission *pMission6 = misMgr.create_mission(levelData6);
        REQUIRE(pMission6 != nullptr);
        REQUIRE(pMission6->buildNavigationGraph());
        misMgr.setMission(pMission6);
        pMission6->start(weaponMgr);

        const rs_knl::TilePoint destPt = pMission6->getSquadSpawnPoint(0);
        for (uint16_t slotId = 8; slotId <= 15; ++slotId) {
            rs_knl::PedInstance *pBlue = nullptr;
            for (size_t i = 0; i < pMission6->numPeds(); ++i) {
                if (auto *p = pMission6->ped(i); p && p->id() == slotId) {
                    pBlue = p;
                    break;
                }
            }
            REQUIRE(pBlue != nullptr);
            CHECK(pBlue->initMovementToDestination(pMission6, destPt));
        }

        misMgr.setMission(nullptr);
        delete pMission6;
    }
}

TEST_CASE("Mode 7 chained wait timer matches MAIN.EXE cadence count (Siberia: 484 ticks / 46.464s)", "[aitactics][mode7][requires-data]") {
    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    initTestDataFolders();
    rs_knl::WeaponManager weaponMgr;
    weaponMgr.reset();
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);

    rs_knl::Map map(&tileMgr, 1);
    auto pMission = std::make_unique<rs_knl::Mission>();
    const int maxX = 24, maxY = 24, maxZ = 3;
    std::vector<rs_eng::Tile *> tiles(maxX * maxY * maxZ, tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    for (int y = 0; y < maxY; ++y) {
        for (int x = 0; x < maxX; ++x) {
            tiles[(y * maxX + x) * maxZ + 0] = tileMgr.getTile(225);
        }
    }
    map.setTiles(maxX, maxY, maxZ, tiles.data());
    REQUIRE(pMission->init(&map));
    pMission->initDefaultTactics();
    misMgr.setMission(pMission.get());

    // Siberia (GAME22.DAT): ai_tick_interval=22; Faction 1: Tactic 1 (Mode 7, p1=10) -> Tactic 2 (Mode 7, p1=10) -> Tactic 3 (Mode 3)
    pMission->tactics().header.ai_tick_interval = 22;
    int nWait1 = pMission->addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 10, 0, 0, 0);
    int nWait2 = pMission->addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeWaitProximity, 10, 0, 0, nWait1);
    int nHunt  = pMission->addTactic(LevelData::kAIFactionBlue, LevelData::kAITacticModeEliminateFaction, 0, 0, 0, nWait2);

    auto *pEnemy = new rs_knl::PedInstance(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 128);
    pEnemy->setStartHealth(16, true);
    pEnemy->setFactionId(LevelData::kAIFactionBlue);
    pEnemy->setPosition(rs_knl::TilePoint(5, 5, 1, 128, 128, 0));
    auto *pHos = new rs_knl::PlayerHostileBehaviourComponent();
    pEnemy->behaviour().addComponent(pHos);
    pMission->addPed(pEnemy);
    pMission->buildNavigationGraph();

    pHos->setFactionId(LevelData::kAIFactionBlue);
    pHos->initFromTactic(pMission.get(), nWait1);
    CHECK(pHos->startupDelayTicks() == 2112);

    // 1 cadence startup (2112ms) + 11 cadences for initial Wait1 (11 * 2112 = 23232ms) = 25344ms (1584 * 16ms)
    for (int t = 0; t < 1583; ++t) {
        pMission->handleTick(16, 16); // 25328ms
    }
    CHECK(pHos->currentTacticIndex() == nWait1);

    pMission->handleTick(16, 16); // 25344ms exact
    CHECK(pHos->currentTacticIndex() == nWait2);
    CHECK_FALSE(pHos->isHunter());

    // Chained Wait2 runs 10 cadences (10 * 2112 = 21120ms = 1320 * 16ms) -> total 22 cadences (484 ticks) = 46464ms
    for (int t = 0; t < 1319; ++t) {
        pMission->handleTick(16, 16); // 46448ms
    }
    CHECK(pHos->currentTacticIndex() == nWait2);

    pMission->handleTick(16, 16); // 46464ms exact
    CHECK(pHos->currentTacticIndex() == nHunt);
    CHECK(pHos->isHunter());
    misMgr.setMission(nullptr);
}




