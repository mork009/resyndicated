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

#include "rs-kernel/model/ped.h"
#include "rs-kernel/model/mission.h"
#include "rs-kernel/model/weapon.h"
#include "rs-kernel/model/vehicle.h"
#include "rs-kernel/mgr/pedmanager.h"
#include "rs-kernel/mgr/missionmanager.h"
#include "rs-kernel/ia/actions.h"
#include "rs-engine/events/event.h"
#include "rs-engine/gfx/animationmanager.h"
#include "rs-engine/appcontext.h"
#include "testcase.h"

namespace {

/*! Test-only action that always fails and records whether it was executed.*/
class FakeFailingAction : public rs_knl::MovementAction {
public:
    FakeFailingAction(bool blocking, bool &executed) :
        rs_knl::MovementAction(rs_knl::Action::kActTypeUndefined, false, false, blocking), executed_(executed) {}

private:
    bool &executed_;

protected:
    bool doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] rs_knl::Mission *pMission,
            [[maybe_unused]] rs_knl::PedInstance *pPed) override {
        executed_ = true;
        setFailed();
        return true;
    }
};

/*! Test-only action that always succeeds and records whether it was executed.*/
class FakeSpyAction : public rs_knl::MovementAction {
public:
    explicit FakeSpyAction(bool &executed) : rs_knl::MovementAction(rs_knl::Action::kActTypeUndefined), executed_(executed) {}

private:
    bool &executed_;

protected:
    bool doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] rs_knl::Mission *pMission,
            [[maybe_unused]] rs_knl::PedInstance *pPed) override {
        executed_ = true;
        setSucceeded();
        return true;
    }
};

}  // namespace

TEST_CASE( "PedAction", "[kernel][ped]" ) {
    rs_knl::PedInstance cut(1, nullptr, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    cut.setStartHealth(10);
    cut.goToState(rs_knl::kPedActionStateStanding);

    SECTION( "can take hit action") {
        // Reject cause health is zero
        REQUIRE_FALSE( cut.canTakeAction(rs_knl::Action::kActTypeHit) );

        // Should accept
        cut.resetHealth();
        REQUIRE( cut.canTakeAction(rs_knl::Action::kActTypeHit) );

        // Reject cause state is already hit
        cut.goToState(rs_knl::kPedActionStateHit);
        REQUIRE_FALSE( cut.canTakeAction(rs_knl::Action::kActTypeHit) );
    }

    bool failExecuted = false;
    bool spyExecuted = false;

    SECTION( "a blocking action failure stops the rest of the chain") {
        cut.resetHealth();
        FakeFailingAction *pFail = new FakeFailingAction(true, failExecuted);
        FakeSpyAction *pSpy = new FakeSpyAction(spyExecuted);
        pFail->link(pSpy);
        cut.addMovementAction(pFail, false);

        cut.executeAction(100, nullptr);

        REQUIRE( failExecuted );
        REQUIRE_FALSE( spyExecuted );
        REQUIRE( cut.currentAction() == nullptr );
    }

    SECTION( "a non-blocking action failure lets the chain continue") {
        cut.resetHealth();
        FakeFailingAction *pFail = new FakeFailingAction(false, failExecuted);
        FakeSpyAction *pSpy = new FakeSpyAction(spyExecuted);
        pFail->link(pSpy);
        cut.addMovementAction(pFail, false);

        cut.executeAction(100, nullptr);

        REQUIRE( failExecuted );
        REQUIRE( spyExecuted );
    }
}

TEST_CASE( "PersuadedWeaponPickup", "[kernel][ped][behaviour]" ) {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    ConfigFile config;
    initWeaponConfigFile(config);

    MemoryTileManager tileMgr;
    rs_knl::Map map(&tileMgr, 1);
    const int kTestMapMaxTx = 32;
    const int kTestMapMaxTy = 32;
    const int kTestMapMaxTz = 3;
    int nbTiles = kTestMapMaxTx * kTestMapMaxTy * kTestMapMaxTz;
    rs_eng::Tile **tiles = new rs_eng::Tile*[nbTiles];
    for (int i=0; i<nbTiles; i++) {
        tiles[i] = tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile);
    }
    map.setTiles(kTestMapMaxTx, kTestMapMaxTy, kTestMapMaxTz, tiles);
    delete[] tiles;

    rs_knl::Mission mission;
    REQUIRE( mission.init(&map) );

    rs_knl::PedInstance *pAgent = new rs_knl::PedInstance(1, &map, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    pAgent->setStartHealth(10, true);
    pAgent->setPosition(10, 10, 1, 0, 0, 0);
    mission.addPed(pAgent);
    mission.getSquad()->setMember(rs_knl::Squad::kSlot1, pAgent);

    rs_knl::PedInstance *pPersuaded = new rs_knl::PedInstance(2, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    pPersuaded->setStartHealth(10, true);
    pPersuaded->setPosition(10, 10, 1, 0, 0, 0);
    mission.addPed(pPersuaded);
    pPersuaded->handlePersuadedBy(pAgent);

    SECTION( "Unarmed persuaded NPC picks up nearby dropped weapon" ) {
        // Add a dropped pistol on the ground 2 tiles away (approx 512 units, < 768 units)
        rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);
        rs_knl::WeaponInstance *pGroundWeap = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
        pGroundWeap->setPosition(12, 10, 1, 0, 0, 0);
        mission.addWeaponToGround(pGroundWeap);

        pPersuaded->behaviour().execute(600, &mission);

        // Persuaded ped should now have alternative action to go pick up the weapon
        REQUIRE( pPersuaded->altAction() != nullptr );
        REQUIRE( pPersuaded->altAction()->type() == rs_knl::Action::kActTypeWalk );
    }

    SECTION( "Persuaded NPC with depleted weapon picks up nearby dropped weapon" ) {
        rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);
        rs_knl::WeaponInstance *pEmptyWeap = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr, 0);
        pPersuaded->addWeapon(pEmptyWeap);
        pPersuaded->selectWeapon((size_t) 0);

        rs_knl::WeaponInstance *pGroundWeap = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
        pGroundWeap->setPosition(12, 10, 1, 0, 0, 0);
        mission.addWeaponToGround(pGroundWeap);

        pPersuaded->behaviour().execute(600, &mission);

        REQUIRE( pPersuaded->altAction() != nullptr );
        REQUIRE( pPersuaded->altAction()->type() == rs_knl::Action::kActTypeWalk );
    }
}

TEST_CASE( "CivilianPanicBehavior", "[kernel][ped][behaviour]" ) {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    ConfigFile config;
    initWeaponConfigFile(config);

    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    rs_knl::Map map(&tileMgr, 1);
    const int kTestMapMaxTx = 32;
    const int kTestMapMaxTy = 32;
    const int kTestMapMaxTz = 3;
    int nbTiles = kTestMapMaxTx * kTestMapMaxTy * kTestMapMaxTz;
    rs_eng::Tile **tiles = new rs_eng::Tile*[nbTiles];
    for (int i = 0; i < nbTiles; i++) {
        tiles[i] = tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile);
    }
    map.setTiles(kTestMapMaxTx, kTestMapMaxTy, kTestMapMaxTz, tiles);
    delete[] tiles;

    rs_knl::Mission mission;
    REQUIRE( mission.init(&map) );
    misMgr.setMission(&mission);

    rs_knl::PedInstance *pAgent = new rs_knl::PedInstance(1, &map, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    pAgent->setStartHealth(10, true);
    pAgent->setPosition(10, 10, 1, 0, 0, 0);
    mission.addPed(pAgent);
    mission.getSquad()->setMember(rs_knl::Squad::kSlot1, pAgent);

    rs_knl::PedInstance *pCiv = new rs_knl::PedInstance(2, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    pCiv->setStartHealth(2, true);
    pCiv->initAllLevelsForIPAType(IPAStim::Perception, 208, 80, 208);
    pCiv->setPosition(10, 12, 1, 0, 0, 0);
    mission.addPed(pCiv);
    rs_knl::PedManager::initCivilian(pCiv, 2);
    pCiv->addToDefaultActions(new rs_knl::WalkToDirectionAction());
    pCiv->addMovementAction(pCiv->defaultAction(), false);

    SECTION( "Civilian panics when armed hostile is nearby, and calms down when threat is eliminated" ) {
        CHECK_FALSE( pCiv->isInPanic() );

        // Agent arms weapon
        rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);
        rs_knl::WeaponInstance *pPistol = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
        pAgent->addWeapon(pPistol);
        pAgent->selectWeapon((size_t) 0);
        mission.addArmedPed(pAgent);
        pCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);

        // Update civilian behaviour: armed threat in range -> panics!
        pCiv->behaviour().execute(600, &mission);
        CHECK( pCiv->isInPanic() );
        CHECK( pCiv->altAction() != nullptr );

        // Now remove armed threat (agent holsters weapon or dies)
        pAgent->deselectWeapon();
        mission.removeArmedPed(pAgent);

        // Update civilian behaviour: threat gone -> calms down immediately!
        pCiv->behaviour().execute(600, &mission);
        CHECK_FALSE( pCiv->isInPanic() );
        CHECK( pCiv->altAction() == nullptr );
        CHECK( pCiv->isCurrentActionFromSource(rs_knl::Action::kActionDefault) );
    }

    SECTION( "Civilian blocked against barrier does not get stuck in perpetual panic" ) {
        // Arm weapon to trigger panic
        rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);
        rs_knl::WeaponInstance *pPistol = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
        pAgent->addWeapon(pPistol);
        pAgent->selectWeapon((size_t) 0);
        mission.addArmedPed(pAgent);
        pCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);

        pCiv->behaviour().execute(600, &mission);
        CHECK( pCiv->isInPanic() );
        CHECK( pCiv->altAction() != nullptr );

        // Simulate blocked panic walk: executing frames where no distance is covered
        // Execute for 1200ms total (> kMaxBlockedTime 1000ms)
        pCiv->executeAction(600, &mission);
        pCiv->executeAction(600, &mission);

        // Remove armed threat
        pAgent->deselectWeapon();
        mission.removeArmedPed(pAgent);
        pCiv->behaviour().execute(600, &mission);

        CHECK_FALSE( pCiv->isInPanic() );
        CHECK( pCiv->altAction() == nullptr );
        CHECK( pCiv->isCurrentActionFromSource(rs_knl::Action::kActionDefault) );
    }

    SECTION( "cancelAltActions cleanly restores default action chain" ) {
        rs_knl::WalkToDirectionAction *pAlt = new rs_knl::WalkToDirectionAction();
        pAlt->setMaxDistanceToWalk(1000);
        pCiv->addToAltActions(pAlt);
        pCiv->setCurrentActionWithSource(rs_knl::Action::kActionAlt);

        CHECK( pCiv->isCurrentActionFromSource(rs_knl::Action::kActionAlt) );
        CHECK( pCiv->altAction() != nullptr );

        pCiv->cancelAltActions();

        CHECK_FALSE( pCiv->isCurrentActionFromSource(rs_knl::Action::kActionAlt) );
        CHECK( pCiv->altAction() == nullptr );
        CHECK( pCiv->isCurrentActionFromSource(rs_knl::Action::kActionDefault) );
    }

    SECTION( "Civilian boarding a vehicle ignores panic (DOS Status 5 parity)" ) {
        rs_knl::GenericCar car(10, rs_knl::Vehicle::kVehicleTypeRegularCar, &map, 100);
        car.setPosition(10, 15, 1, 0, 0, 0);

        // Assign civilian to enter vehicle
        pCiv->addMovementAction(pCiv->createActionEnterVehicle(&car), false);

        CHECK( pCiv->isEnteringVehicle() );
        CHECK( pCiv->isImmunedToPanic() );

        // Hostile agent draws weapon nearby
        rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);
        rs_knl::WeaponInstance *pPistol = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
        pAgent->addWeapon(pPistol);
        pAgent->selectWeapon((size_t) 0);
        mission.addArmedPed(pAgent);
        pCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);

        // Behaviour execution does NOT trigger panic because ped is boarding vehicle
        pCiv->behaviour().execute(600, &mission);
        CHECK_FALSE( pCiv->isInPanic() );
        CHECK( pCiv->altAction() == nullptr );

        // Clean up
        pAgent->deselectWeapon();
        mission.removeArmedPed(pAgent);
    }

    SECTION( "Civilian inside vehicle or persuaded is immune to panic" ) {
        rs_knl::GenericCar car(10, rs_knl::Vehicle::kVehicleTypeRegularCar, &map, 100);
        pCiv->putInVehicle(&car);

        CHECK( pCiv->isInVehicle() );
        CHECK( pCiv->isImmunedToPanic() );

        pCiv->leaveVehicle();
        CHECK_FALSE( pCiv->isInVehicle() );
        CHECK_FALSE( pCiv->isImmunedToPanic() );

        // Persuading civilian grants panic immunity
        pCiv->handlePersuadedBy(pAgent);
        CHECK( pCiv->isPersuaded() );
        CHECK( pCiv->isImmunedToPanic() );
    }

    misMgr.setMission(nullptr);
}

TEST_CASE("PoliceWarningAudioTriggers", "[ped][police][sound]") {
    rs_eng::AppContext appCtx;
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::PedInstance playerAgent(1, nullptr, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    playerAgent.setStartHealth(100, true);
    rs_knl::WeaponInstance pistol1(&pistolDef, 0, nullptr);
    playerAgent.addWeapon(&pistol1);
    playerAgent.selectWeapon((size_t)0);

    rs_knl::PedInstance enemyAgent(2, nullptr, rs_knl::PedInstance::kPedTypeAgent, false, 128);
    enemyAgent.setStartHealth(100, true);
    rs_knl::WeaponInstance pistol2(&pistolDef, 0, nullptr);
    enemyAgent.addWeapon(&pistol2);
    enemyAgent.selectWeapon((size_t)0);

    rs_knl::PedInstance police(3, nullptr, rs_knl::PedInstance::kPedTypePolice, false, 128);
    police.setStartHealth(50, true);
    rs_knl::WeaponInstance pistol3(&pistolDef, 0, nullptr);
    police.addWeapon(&pistol3);
    police.selectWeapon((size_t)0);

    int warningCount = 0;
    ListenerHandle handle = EventManager::listen<rs_knl::PoliceWarningEmittedEvent>(
        [&](rs_knl::PoliceWarningEmittedEvent *) {
            warningCount++;
        });

    SECTION("Police confronting player agent emits warning") {
        warningCount = 0;
        rs_knl::WaitBeforeShootingAction waitAction(&playerAgent);
        waitAction.execute(100, nullptr, &police);
        CHECK(warningCount == 1);
        waitAction.execute(100, nullptr, &police);
        CHECK(warningCount == 1); // Only once per target engagement
    }

    SECTION("Enemy agent confronting player agent does NOT emit police warning") {
        warningCount = 0;
        rs_knl::WaitBeforeShootingAction waitAction(&playerAgent);
        waitAction.execute(100, nullptr, &enemyAgent);
        CHECK(warningCount == 0);
        waitAction.execute(100, nullptr, &enemyAgent);
        CHECK(warningCount == 0);
    }

    SECTION("Police confronting enemy agent does NOT emit player warning") {
        warningCount = 0;
        rs_knl::WaitBeforeShootingAction waitAction(&enemyAgent);
        waitAction.execute(100, nullptr, &police);
        CHECK(warningCount == 0);
        waitAction.execute(100, nullptr, &police);
        CHECK(warningCount == 0);
    }

    SECTION("Persuaded police confronting player agent does NOT emit warning") {
        warningCount = 0;
        police.handlePersuadedBy(&playerAgent);
        rs_knl::WaitBeforeShootingAction waitAction(&playerAgent);
        waitAction.execute(100, nullptr, &police);
        CHECK(warningCount == 0);
        waitAction.execute(100, nullptr, &police);
        CHECK(warningCount == 0);
    }

    EventManager::remove_listener(handle);
}

TEST_CASE("EnemyAgentDelayedWeaponWielding", "[ped][agent][ai]") {
    rs_eng::AppContext appCtx;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    // Create player agent at distant position (15, 0, 0) -> 3840 world units
    rs_knl::TilePoint playerPos(15, 0, 0, 128, 128, 0);
    rs_knl::PedInstance playerAgent(1, nullptr, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    playerAgent.setPosition(playerPos);
    playerAgent.setStartHealth(100, true);

    // Create enemy agent at (0, 0, 0) with a loaded pistol in inventory
    rs_knl::TilePoint enemyPos(0, 0, 0, 128, 128, 0);
    rs_knl::PedInstance enemyAgent(2, nullptr, rs_knl::PedInstance::kPedTypeAgent, false, 128);
    enemyAgent.setPosition(enemyPos);
    enemyAgent.setStartHealth(100, true);
    rs_knl::WeaponInstance pistol(&pistolDef, 0, nullptr);
    enemyAgent.addWeapon(&pistol);
    enemyAgent.deselectWeapon();

    CHECK(enemyAgent.selectedWeapon() == nullptr);

    auto *pHostile = new rs_knl::PlayerHostileBehaviourComponent();
    pHostile->setHunter(true);
    enemyAgent.behaviour().addComponent(pHostile);

    SECTION("Enemy agent does NOT wield weapon when engaging distant player") {
        pHostile->followAndShootTarget(&enemyAgent, &playerAgent);
        CHECK(enemyAgent.selectedWeapon() == nullptr);

        rs_knl::FollowToShootAction followAction(&playerAgent);
        followAction.execute(100, nullptr, &enemyAgent);
        CHECK(enemyAgent.selectedWeapon() == nullptr);

        // Advance while still beyond wield threshold (e.g. at 10 tiles = 2560 units > 2048)
        rs_knl::TilePoint farPos(10, 0, 0, 128, 128, 0);
        playerAgent.setPosition(farPos);
        followAction.execute(100, nullptr, &enemyAgent);
        CHECK(enemyAgent.selectedWeapon() == nullptr);

        // Move within wield threshold (5 tiles = 1280 units <= 1536)
        rs_knl::TilePoint closePos(5, 0, 0, 128, 128, 0);
        playerAgent.setPosition(closePos);
        followAction.execute(100, nullptr, &enemyAgent);
        CHECK(enemyAgent.selectedWeapon() != nullptr);
    }

    SECTION("Enemy agent holsters weapon when target is eliminated") {
        // Force weapon drawn
        enemyAgent.selectShootingWeaponWithAmmo();
        CHECK(enemyAgent.selectedWeapon() != nullptr);

        pHostile->followAndShootTarget(&enemyAgent, &playerAgent);
        playerAgent.setHealth(0);

        rs_knl::Behaviour::BehaviourParam param;
        param.elapsed = 100;
        param.pMission = nullptr;
        param.pPed = &enemyAgent;
        pHostile->execute(param);

        CHECK(enemyAgent.selectedWeapon() == nullptr);
    }
}

TEST_CASE("CornerBounceDoesNotSpinForever", "[ped][pathfinding][bounce]") {
    rs_eng::AppContext appCtx;
    MemoryTileManager tileMgr;
    rs_knl::Map map(&tileMgr, 1);

    // 5x5x2 map where tile (2,2,1) has open neighbors North (2,1,1), East (3,2,1), NE (3,1,1)
    // and blocked neighbors West (1,2,1) and South (2,3,1) (matching Mission 5 Ped #47 corner at (27,33)).
    const int kMaxX = 5, kMaxY = 5, kMaxZ = 2;
    std::vector<rs_eng::Tile *> tiles(kMaxX * kMaxY * kMaxZ,
        tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    auto setFloor = [&](int tx, int ty) {
        tiles[(ty * kMaxX + tx) * kMaxZ + 0] = tileMgr.getTile(225);
    };
    setFloor(2, 1);
    setFloor(3, 1);
    setFloor(2, 2);
    setFloor(3, 2);
    setFloor(3, 3);
    setFloor(4, 2);
    setFloor(4, 1);
    map.setTiles(kMaxX, kMaxY, kMaxZ, tiles.data());

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));

    auto *pGuard = new rs_knl::PedInstance(47, &map, rs_knl::PedInstance::kPedTypePolice, false, 128);
    pGuard->setStartHealth(1, true);
    pGuard->setPosition(rs_knl::TilePoint(2, 2, 1, 0, 82, 0));
    pGuard->setDirection(1);
    pGuard->addToDefaultActions(new rs_knl::WalkToDirectionAction());
    pGuard->setCurrentActionWithSource(rs_knl::Action::kActionDefault);
    mission.addPed(pGuard);

    for (int tick = 0; tick < 120; ++tick) {
        pGuard->executeAction(40, &mission);
    }

    rs_knl::TilePoint endPos = pGuard->position();
    bool escapedCorner = (endPos.tx != 2 || endPos.ty != 2 || endPos.ox > 32 || endPos.oy < 200);
    CHECK(escapedCorner);
}

TEST_CASE("PolicePerceptionScaledDetectionRange", "[ped][police][perception]") {
    rs_eng::AppContext appCtx;
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::Mission mission;

    auto *pArmedAgent = new rs_knl::PedInstance(0, nullptr, rs_knl::PedInstance::kPedTypeAgent, true, 178);
    pArmedAgent->setStartHealth(16, true);
    pArmedAgent->setPosition(rs_knl::TilePoint(0, 0, 0, 128, 128, 0));
    auto *pWpn = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
    pArmedAgent->addWeapon(pWpn);
    pArmedAgent->selectWeapon((size_t)0);
    mission.addPed(pArmedAgent);
    mission.addArmedPed(pArmedAgent);

    // Distance = 2048 units (8 tiles):
    // Far East Police (dep=80, amt=208 -> ~1855 range) should NOT spot armed agent at 2048;
    // California Police (dep=110, amt=238 -> ~2207 range) SHOULD spot armed agent at 2048.
    auto *pFarEastCop = new rs_knl::PedInstance(10, nullptr, rs_knl::PedInstance::kPedTypePolice, false, 128);
    pFarEastCop->setStartHealth(1, true);
    pFarEastCop->setSightRange(1500);
    pFarEastCop->initAllLevelsForIPAType(IPAStim::Perception, 208, 80, 0);
    pFarEastCop->setPosition(rs_knl::TilePoint(8, 0, 0, 128, 128, 0));
    auto *pFeBehv = new rs_knl::PoliceBehaviourComponent();
    pFarEastCop->behaviour().addComponent(pFeBehv);
    mission.addPed(pFarEastCop);

    auto *pCaliCop = new rs_knl::PedInstance(11, nullptr, rs_knl::PedInstance::kPedTypePolice, false, 128);
    pCaliCop->setStartHealth(1, true);
    pCaliCop->setSightRange(1500);
    pCaliCop->initAllLevelsForIPAType(IPAStim::Perception, 238, 110, 0);
    pCaliCop->setPosition(rs_knl::TilePoint(8, 0, 0, 128, 128, 0));
    auto *pCaBehv = new rs_knl::PoliceBehaviourComponent();
    pCaliCop->behaviour().addComponent(pCaBehv);
    mission.addPed(pCaliCop);

    pFarEastCop->behaviour().execute(250, &mission);
    pCaliCop->behaviour().execute(250, &mission);

    CHECK(pFarEastCop->currentAction() == nullptr);
    CHECK(pCaliCop->currentAction() != nullptr);

    SECTION("Neutral perception (amount == dependency) yields zero passive detection range for Police, Civilians, and Guards") {
        // Place armed player right next to NPCs (distance 0)
        auto *pNeutralCop = new rs_knl::PedInstance(12, nullptr, rs_knl::PedInstance::kPedTypePolice, false, 128);
        pNeutralCop->setStartHealth(1, true);
        pNeutralCop->setSightRange(1500);
        pNeutralCop->initAllLevelsForIPAType(IPAStim::Perception, 128, 128, 128);
        pNeutralCop->setPosition(rs_knl::TilePoint(0, 0, 0, 128, 128, 0));
        pNeutralCop->behaviour().addComponent(new rs_knl::PoliceBehaviourComponent());
        mission.addPed(pNeutralCop);

        auto *pNeutralCiv = new rs_knl::PedInstance(13, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pNeutralCiv->setStartHealth(1, true);
        pNeutralCiv->setSightRange(1500);
        pNeutralCiv->initAllLevelsForIPAType(IPAStim::Perception, 128, 128, 128);
        pNeutralCiv->setPosition(rs_knl::TilePoint(0, 0, 0, 128, 128, 0));
        rs_knl::PedManager::initCivilian(pNeutralCiv, 1);
        mission.addPed(pNeutralCiv);

        auto *pNeutralGuard = new rs_knl::PedInstance(14, nullptr, rs_knl::PedInstance::kPedTypeGuard, false, 128);
        pNeutralGuard->setStartHealth(1, true);
        pNeutralGuard->setSightRange(1500);
        pNeutralGuard->initAllLevelsForIPAType(IPAStim::Perception, 128, 128, 128);
        pNeutralGuard->setPosition(rs_knl::TilePoint(0, 0, 0, 128, 128, 0));
        pNeutralGuard->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        auto *pGuardBehv = new rs_knl::PlayerHostileBehaviourComponent();
        pNeutralGuard->behaviour().addComponent(pGuardBehv);
        mission.addPed(pNeutralGuard);

        pNeutralCop->behaviour().execute(250, &mission);
        pNeutralCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pArmedAgent);
        pNeutralCiv->behaviour().execute(600, &mission);
        pNeutralGuard->behaviour().execute(100, &mission);

        CHECK(pNeutralCop->currentAction() == nullptr);
        CHECK_FALSE(pNeutralCiv->isInPanic());
        CHECK(pGuardBehv->status() == rs_knl::PlayerHostileBehaviourComponent::kHostileStatusDefault);
    }
}

namespace {
void initTransparentTestMap(MemoryTileManager &tileMgr, rs_knl::Map &map, int maxTx, int maxTy, int maxTz) {
    int nbTiles = maxTx * maxTy * maxTz;
    std::vector<rs_eng::Tile *> tiles(nbTiles, tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    map.setTiles(maxTx, maxTy, maxTz, tiles.data());
}
} // namespace

TEST_CASE("NpcDosIpaDetectionAndPanicRanges", "[ped][perception][ipa]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::Map map(&tileMgr, 1);
    initTransparentTestMap(tileMgr, map, 20, 20, 3);

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));
    misMgr.setMission(&mission);

    auto makeNpcRecord = [](uint8_t typePed, uint8_t dep, uint8_t eff, uint8_t lock) {
        LevelData::People ppl{};
        ppl.type_ped = typePed;
        ppl.location = LevelData::kPeopleLocAboveWalkSurf;
        ppl.mapposx[1] = 0;
        ppl.mapposx[0] = 128;
        ppl.mapposy[1] = 0;
        ppl.mapposy[0] = 128;
        ppl.mapposz[0] = 128; // z=1, oz=0
        ppl.health[0] = 4;
        ppl.adrena_amount = 128;
        ppl.adrena_dependency = dep;
        ppl.adrena_effect = eff;
        ppl.unkn11 = lock;
        ppl.inteli_amount = 128;
        ppl.inteli_dependency = dep;
        ppl.inteli_effect = eff;
        ppl.unkn12 = lock;
        ppl.percep_amount = 128;
        ppl.percep_dependency = dep;
        ppl.percep_effect = eff;
        ppl.unkn13 = lock;
        return ppl;
    };

    rs_knl::PedManager pedMgr;

    auto *pAgent = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
    pAgent->setStartHealth(16, true);
    pAgent->setPosition(rs_knl::TilePoint(0, 0, 1, 128, 128, 0));
    auto *pAgentPistol = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
    pAgent->addWeapon(pAgentPistol);
    pAgent->selectWeapon((size_t)0);
    mission.addPed(pAgent);
    mission.addArmedPed(pAgent);
    mission.getSquad()->setMember(rs_knl::Squad::kSlot1, pAgent);

    SECTION("GAMEXX.DAT Police IPA effect/lock scales range to 1855 (mid) and 2207 (high)") {
        // Mid-tier cop: amount=128, dep=80, eff=208, lock=80 -> ~1855 range
        LevelData::People midRec = makeNpcRecord(0x04, 80, 208, 80);
        rs_knl::PedInstance *pMidCop = pedMgr.loadInstance(midRec, 64, &map, 1, false);
        REQUIRE(pMidCop != nullptr);
        CHECK(pMidCop->perception().amount() == 81);
        CHECK(pMidCop->perception().dependency() == 31);

        // Lock-only override (file has 128/128/128, lock=110 -> MAIN.EXE forces 238/110 -> ~2207 range)
        LevelData::People highRec = makeNpcRecord(0x04, 128, 128, 110);
        rs_knl::PedInstance *pHighCop = pedMgr.loadInstance(highRec, 65, &map, 1, false);
        REQUIRE(pHighCop != nullptr);
        CHECK(pHighCop->perception().amount() == 92);
        CHECK(pHighCop->perception().dependency() == 42);

        pMidCop->setPosition(rs_knl::TilePoint(7, 0, 1, 128, 128, 0)); // 1792 < 1855
        pHighCop->setPosition(rs_knl::TilePoint(8, 0, 1, 128, 128, 0)); // 2048 < 2207
        mission.addPed(pMidCop);
        mission.addPed(pHighCop);

        pMidCop->behaviour().execute(250, &mission);
        pHighCop->behaviour().execute(250, &mission);

        CHECK(pMidCop->currentAction() != nullptr);
        CHECK(pHighCop->currentAction() != nullptr);
    }

    SECTION("GAMEXX.DAT Guard IPA uses 2048 max range -> 1484 (mid) and 1765 (high)") {
        LevelData::People midGuardRec = makeNpcRecord(0x08, 80, 208, 80);
        rs_knl::PedInstance *pMidGuard = pedMgr.loadInstance(midGuardRec, 66, &map, 1, false);
        REQUIRE(pMidGuard != nullptr);
        pMidGuard->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));

        LevelData::People highGuardRec = makeNpcRecord(0x08, 110, 238, 110);
        rs_knl::PedInstance *pHighGuard = pedMgr.loadInstance(highGuardRec, 67, &map, 1, false);
        REQUIRE(pHighGuard != nullptr);
        pHighGuard->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));

        // 1600 units: beyond mid-guard (1484), inside high-guard (1765)
        pMidGuard->setPosition(rs_knl::TilePoint(6, 0, 1, 192, 128, 0)); // 6*256 + 64 = 1600
        pHighGuard->setPosition(rs_knl::TilePoint(6, 0, 1, 192, 128, 0));
        mission.addPed(pMidGuard);
        mission.addPed(pHighGuard);

        pMidGuard->behaviour().execute(100, &mission);
        pHighGuard->behaviour().execute(100, &mission);

        CHECK(pMidGuard->currentAction() == nullptr);
        CHECK(pHighGuard->currentAction() != nullptr);
    }

    SECTION("GAMEXX.DAT Civilian IPA uses 2560 max range -> 2207 (high)") {
        LevelData::People highCivRec = makeNpcRecord(0x01, 110, 238, 110);
        rs_knl::PedInstance *pCiv = pedMgr.loadInstance(highCivRec, 68, &map, 1, false);
        REQUIRE(pCiv != nullptr);
        pCiv->addToDefaultActions(new rs_knl::WalkToDirectionAction());
        pCiv->addMovementAction(pCiv->defaultAction(), false);
        pCiv->setPosition(rs_knl::TilePoint(8, 0, 1, 128, 128, 0)); // 2048 < 2207
        mission.addPed(pCiv);

        pCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);
        pCiv->behaviour().execute(600, &mission);
        CHECK(pCiv->isInPanic());
    }
}

TEST_CASE("PoliceVariableDisengagementCooldown", "[ped][police][cooldown]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::Map map(&tileMgr, 1);
    initTransparentTestMap(tileMgr, map, 12, 12, 3);

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));
    misMgr.setMission(&mission);

    auto *pAgent = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
    pAgent->setStartHealth(16, true);
    pAgent->setPosition(rs_knl::TilePoint(2, 2, 1, 128, 128, 0));
    pAgent->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
    pAgent->selectWeapon((size_t)0);
    mission.addPed(pAgent);
    mission.addArmedPed(pAgent);

    auto *pCop = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypePolice, false, 128);
    pCop->setStartHealth(1, true);
    pCop->setSightRange(1500);
    pCop->initAllLevelsForIPAType(IPAStim::Adrenaline, 208, 80, 208);
    pCop->initAllLevelsForIPAType(IPAStim::Perception, 208, 80, 208);
    pCop->setPosition(rs_knl::TilePoint(4, 2, 1, 128, 128, 0)); // 512 units away
    auto *pCopPistol = new rs_knl::WeaponInstance(&pistolDef, 0, nullptr);
    pCop->addWeapon(pCopPistol);
    pCop->addToDefaultActions(new rs_knl::WalkToDirectionAction());
    pCop->addMovementAction(pCop->defaultAction(), false);
    auto *pCopBehv = new rs_knl::PoliceBehaviourComponent();
    pCop->behaviour().addComponent(pCopBehv);
    mission.addPed(pCop);

    // Engage armed agent
    pCop->behaviour().execute(250, &mission);
    REQUIRE(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));

    SECTION("Unwielding weapon starts cooldown rather than disengaging instantaneously, and cop can still shoot") {
        const int initialAmmo = pCopPistol->ammoRemaining();

        // Advance near end of WaitBeforeShootingAction (2000ms) so cop hasn't fired yet
        for (int i = 0; i < 19; ++i) {
            pCop->behaviour().execute(100, &mission);
            pCop->executeAction(100, &mission);
            pCop->executeUseWeaponAction(100, &mission);
        }
        REQUIRE(pCopPistol->ammoRemaining() == initialAmmo);

        // Player unwields weapon right before shot
        pAgent->deselectWeapon();
        mission.removeArmedPed(pAgent);
        pCop->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponCleared, pAgent);

        // Immediately and after a short 300ms step (< 750ms minimum cooldown), cop is STILL engaged
        // and finishes WaitBeforeShootingAction -> FollowToShootAction -> FireWeaponAction, firing a shot
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
        for (int i = 0; i < 3; ++i) {
            pCop->behaviour().execute(100, &mission);
            pCop->executeAction(100, &mission);
            pCop->executeUseWeaponAction(100, &mission);
        }
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
        CHECK(pCopPistol->ammoRemaining() < initialAmmo);

        // Advance well past maximum cooldown (2600ms) and weapon reload -> cop disengages to patrol
        for (int i = 0; i < 45; ++i) {
            pCop->behaviour().execute(100, &mission);
            pCop->executeAction(100, &mission);
            pCop->executeUseWeaponAction(100, &mission);
        }
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionDefault));
        CHECK(pCop->selectedWeapon() == nullptr);
    }

    SECTION("Re-arming during cooldown cancels disengagement") {
        pAgent->deselectWeapon();
        mission.removeArmedPed(pAgent);
        pCop->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponCleared, pAgent);

        pCop->behaviour().execute(400, &mission);
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));

        // Re-arm before cooldown expires
        pAgent->selectWeapon((size_t)0);
        mission.addArmedPed(pAgent);
        pCop->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);

        // Advance 3000ms — cop must remain engaged because target is armed again
        for (int i = 0; i < 30; ++i) {
            pCop->behaviour().execute(100, &mission);
        }
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
    }

    SECTION("Killing target still disengages immediately") {
        pAgent->setHealth(0);
        pAgent->deselectWeapon();
        mission.removeArmedPed(pAgent);
        pCop->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponCleared, pAgent);

        pCop->behaviour().execute(100, &mission);
        pCop->executeAction(100, &mission);
        pCop->behaviour().execute(100, &mission);
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionDefault));
    }
}

TEST_CASE("PoliceDirectBearingPursuitAndAttentionTimer", "[ped][police][cooldown]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::Map map(&tileMgr, 1);
    const int kMaxX = 20, kMaxY = 12, kMaxZ = 5;
    std::vector<rs_eng::Tile *> tiles(kMaxX * kMaxY * kMaxZ,
        tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    for (int ty = 0; ty < kMaxY; ++ty) {
        for (int tx = 0; tx < kMaxX; ++tx) {
            tiles[(ty * kMaxX + tx) * kMaxZ + 0] = tileMgr.getTile(225);
        }
    }
    map.setTiles(kMaxX, kMaxY, kMaxZ, tiles.data());

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));
    misMgr.setMission(&mission);

    // Armed Player Agent at (9, 5, 1) — 6 tiles (1536 units) east of officer, beyond pistol followDistance (853)
    auto *pAgent = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
    pAgent->setStartHealth(16, true);
    pAgent->setPosition(rs_knl::TilePoint(9, 5, 1, 128, 128, 0));
    pAgent->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
    pAgent->selectWeapon((size_t)0);
    mission.addPed(pAgent);
    mission.addArmedPed(pAgent);

    // Police officer at (3, 5, 1) with neutral Adrenaline (128/128 -> ~800ms minimum attention timer)
    auto *pCop = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypePolice, false, 128);
    pCop->setStartHealth(1, true);
    pCop->setSightRange(1500);
    pCop->initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
    pCop->initAllLevelsForIPAType(IPAStim::Intelligence, 128, 128, 128);
    pCop->initAllLevelsForIPAType(IPAStim::Perception, 208, 80, 208);
    pCop->setPosition(rs_knl::TilePoint(3, 5, 1, 128, 128, 0));
    pCop->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
    pCop->addToDefaultActions(new rs_knl::WalkToDirectionAction());
    pCop->addMovementAction(pCop->defaultAction(), false);
    pCop->behaviour().addComponent(new rs_knl::PoliceBehaviourComponent());
    mission.addPed(pCop);
    REQUIRE(mission.buildNavigationGraph());

    // Trigger initial Police engagement (WaitBeforeShootingAction)
    pCop->behaviour().execute(250, &mission);
    REQUIRE(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));

    // Finish WaitBeforeShootingAction (2000ms) and advance into FollowToShootAction
    for (int i = 0; i < 22; ++i) {
        pCop->behaviour().execute(100, &mission);
        pCop->executeAction(100, &mission);
    }
    REQUIRE(pCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
    REQUIRE(pCop->currentAction() != nullptr);
    CHECK(pCop->currentAction()->type() == rs_knl::Action::kActTypeFollowToShoot);

    // Step direct-bearing pursuit while agent stays at (9, 5, 1): Police do NOT populate A* destPath
    // and move closer eastward toward the target.
    const int startX = pCop->position().tx * 256 + pCop->position().ox;
    for (int i = 0; i < 5; ++i) {
        pCop->behaviour().execute(100, &mission);
        pCop->executeAction(100, &mission);
    }
    const int movedX = pCop->position().tx * 256 + pCop->position().ox;
    CHECK(pCop->destPath().empty());
    CHECK(movedX > startX);

    SECTION("Police disengage and holster after combat attention expires when target pulls away") {
        // Move armed agent 12 tiles further east, beyond pistol range / close engagement
        pAgent->setPosition(rs_knl::TilePoint(18, 5, 1, 128, 128, 0));

        // Advance past max Police attention timer (<= 4500ms)
        for (int i = 0; i < 50; ++i) {
            pCop->behaviour().execute(100, &mission);
            pCop->executeAction(100, &mission);
        }
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionDefault));
        CHECK(pCop->selectedWeapon() == nullptr);
    }

    SECTION("Police disengage immediately when vertical elevation difference reaches 2+ floors (dz >= 256)") {
        // Move armed agent onto floor Z=3 (dz = 256 units above cop on Z=1)
        pAgent->setPosition(rs_knl::TilePoint(7, 5, 3, 128, 128, 0));

        pCop->behaviour().execute(100, &mission);
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionDefault));
        CHECK(pCop->selectedWeapon() == nullptr);

        // Next scout tick does NOT ping-pong re-engage across dz >= 256
        pCop->behaviour().execute(250, &mission);
        CHECK(pCop->isCurrentActionFromSource(rs_knl::Action::kActionDefault));
    }
}

TEST_CASE("ScriptedCivilianPanicsAndResumesRoute", "[ped][panic][script]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::Map map(&tileMgr, 1);
    const int kMaxX = 32, kMaxY = 32, kMaxZ = 3;
    std::vector<rs_eng::Tile *> tiles(kMaxX * kMaxY * kMaxZ,
        tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    for (int ty = 0; ty < kMaxY; ++ty) {
        for (int tx = 0; tx < kMaxX; ++tx) {
            tiles[(ty * kMaxX + tx) * kMaxZ + 0] = tileMgr.getTile(225);
        }
    }
    map.setTiles(kMaxX, kMaxY, kMaxZ, tiles.data());

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));
    misMgr.setMission(&mission);

    auto *pAgent = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
    pAgent->setStartHealth(16, true);
    pAgent->setPosition(rs_knl::TilePoint(14, 14, 1, 128, 128, 0));
    pAgent->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
    mission.addPed(pAgent);

    auto *pCiv = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    pCiv->setStartHealth(2, true);
    pCiv->setIpaPresetLock(IPAStim::Adrenaline, 0x50);
    pCiv->setIpaPresetLock(IPAStim::Perception, 0x50);
    pCiv->setPosition(rs_knl::TilePoint(10, 14, 1, 128, 128, 0));
    rs_knl::PedManager::initCivilian(pCiv, 2);

    const rs_knl::TilePoint wp0(11, 14, 1, 128, 128, 0);
    const rs_knl::TilePoint wp1(20, 14, 1, 128, 128, 0);
    auto *pWalkWp0 = new rs_knl::WalkAction(wp0);
    auto *pWalkWp1 = new rs_knl::WalkAction(wp1);
    pCiv->addToDefaultActions(pWalkWp0);
    pCiv->addToDefaultActions(pWalkWp1);
    pCiv->addToDefaultActions(new rs_knl::ResetScriptedAction(rs_knl::Action::kActionDefault));
    pCiv->resetActions(rs_knl::Action::kActionDefault);
    mission.addPed(pCiv);
    REQUIRE(mission.buildNavigationGraph());

    // 1. Walk until wp0 completes and the civilian is actively heading toward wp1
    for (int i = 0; i < 60 && pCiv->currentAction() == pWalkWp0; ++i) {
        pCiv->executeAction(100, &mission);
        pCiv->behaviour().execute(100, &mission);
    }
    REQUIRE(pCiv->currentAction() == pWalkWp1);

    // 2. Arm the player agent nearby -> scripted civilian panics and flees away
    pAgent->setPosition(rs_knl::TilePoint(pCiv->tileX() + 2, pCiv->tileY(), 1, 128, 128, 0));
    pAgent->selectWeapon((size_t)0);
    mission.addArmedPed(pAgent);
    pCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);

    const int beforeFleeX = pCiv->position().tx * 256 + pCiv->position().ox;
    pCiv->behaviour().execute(600, &mission);
    REQUIRE(pCiv->isInPanic());
    CHECK(pCiv->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
    for (int i = 0; i < 15; ++i) {
        pCiv->executeAction(100, &mission);
        pCiv->behaviour().execute(100, &mission);
    }
    const int duringFleeX = pCiv->position().tx * 256 + pCiv->position().ox;
    CHECK(duringFleeX < beforeFleeX);

    // 3. Unwield weapon -> civilian calms down, resumes directly at wp1 (NOT wp0), and reaches wp1
    pAgent->deselectWeapon();
    mission.removeArmedPed(pAgent);
    pCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponCleared, pAgent);
    pCiv->behaviour().execute(600, &mission);
    REQUIRE_FALSE(pCiv->isInPanic());
    REQUIRE(pCiv->currentAction() == pWalkWp1);

    bool reachedWp1 = false;
    for (int i = 0; i < 250; ++i) {
        pCiv->executeAction(100, &mission);
        if (pCiv->tileX() == wp1.tx && pCiv->tileY() == wp1.ty) {
            reachedWp1 = true;
            break;
        }
    }
    CHECK(reachedWp1);

    // 4. Panic again, then move armed player far out of range (> kDistanceToRun) -> calms down and resumes route
    pAgent->setPosition(rs_knl::TilePoint(pCiv->tileX() + 1, pCiv->tileY(), 1, 128, 128, 0));
    pAgent->selectWeapon((size_t)0);
    mission.addArmedPed(pAgent);
    pCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);
    pCiv->behaviour().execute(600, &mission);
    REQUIRE(pCiv->isInPanic());

    pAgent->setPosition(rs_knl::TilePoint(0, 0, 1, 128, 128, 0));
    pCiv->behaviour().execute(600, &mission);
    CHECK_FALSE(pCiv->isInPanic());
    CHECK(pCiv->isCurrentActionFromSource(rs_knl::Action::kActionDefault));

    misMgr.setMission(nullptr);
}

TEST_CASE("NonAgentNpcIpaSpeedRangeCooldownAndPanicCalmDown", "[ped][ipa][npc]") {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    MemoryTileManager tileMgr;
    rs_knl::MissionManager misMgr(&tileMgr);
    ConfigFile config;
    initWeaponConfigFile(config);
    rs_knl::Weapon pistolDef(rs_knl::Weapon::Pistol, config);

    rs_knl::Map map(&tileMgr, 1);
    const int kMaxX = 32, kMaxY = 32, kMaxZ = 3;
    std::vector<rs_eng::Tile *> tiles(kMaxX * kMaxY * kMaxZ,
        tileMgr.getTile(rs_eng::TileManager::kIndexTransparentTile));
    for (int ty = 0; ty < kMaxY; ++ty) {
        for (int tx = 0; tx < kMaxX; ++tx) {
            tiles[(ty * kMaxX + tx) * kMaxZ + 0] = tileMgr.getTile(225);
        }
    }
    map.setTiles(kMaxX, kMaxY, kMaxZ, tiles.data());

    rs_knl::Mission mission;
    REQUIRE(mission.init(&map));
    misMgr.setMission(&mission);

    SECTION("Non-agent NPC speed scales with Adrenaline while Agents and persuaded followers stay isolated") {
        rs_knl::PedInstance npc(64, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        npc.setIpaPresetLock(IPAStim::Adrenaline, 0x00);
        int spdNone = npc.applySpeedModifier(128);
        npc.setIpaPresetLock(IPAStim::Adrenaline, 0x32);
        int spdLow = npc.applySpeedModifier(128);
        npc.setIpaPresetLock(IPAStim::Adrenaline, 0x50);
        int spdMed = npc.applySpeedModifier(128);
        npc.setIpaPresetLock(IPAStim::Adrenaline, 0x6E);
        int spdHigh = npc.applySpeedModifier(128);

        CHECK(spdNone < spdLow);
        CHECK(spdLow < spdMed);
        CHECK(spdMed == 128);
        CHECK(spdMed < spdHigh);

        // Player & Enemy Agents remain governed by agent Adrenaline (unchanged)
        rs_knl::PedInstance playerAgent(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
        playerAgent.setObjGroupDef(rs_knl::PedInstance::og_dmAgent);
        playerAgent.adrenaline().setAmount(50);
        CHECK(playerAgent.applySpeedModifier(178) == 178);

        rs_knl::PedInstance enemyAgent(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 178);
        enemyAgent.setObjGroupDef(rs_knl::PedInstance::og_dmAgent);
        enemyAgent.adrenaline().setAmount(50);
        CHECK(enemyAgent.applySpeedModifier(178) == 178);

        // Persuaded NPC uses owner speed multiplier, ignoring its own NPC preset lock
        npc.setIpaPresetLock(IPAStim::Adrenaline, 0x00);
        npc.setNewOwner(&playerAgent);
        playerAgent.adrenaline().setAmount(50);
        CHECK(npc.applySpeedModifier(128) == 128);
    }

    SECTION("Perception scales effective weapon range for NPCs only") {
        const int rawRange = 1600;
        rs_knl::PedInstance guard(64, &map, rs_knl::PedInstance::kPedTypeGuard, false, 128);
        guard.setIpaPresetLock(IPAStim::Perception, 0x00);
        int rNone = guard.calcEffectiveWeaponRange(rawRange);
        guard.setIpaPresetLock(IPAStim::Perception, 0x32);
        int rLow = guard.calcEffectiveWeaponRange(rawRange);
        guard.setIpaPresetLock(IPAStim::Perception, 0x50);
        int rMed = guard.calcEffectiveWeaponRange(rawRange);
        guard.setIpaPresetLock(IPAStim::Perception, 0x6E);
        int rHigh = guard.calcEffectiveWeaponRange(rawRange);

        CHECK(rNone == 256);
        CHECK(rNone < rLow);
        CHECK(rLow < rMed);
        CHECK(rMed < rHigh);
        CHECK(rHigh <= rawRange);

        rs_knl::PedInstance agent(8, &map, rs_knl::PedInstance::kPedTypeAgent, false, 178);
        agent.setIpaPresetLock(IPAStim::Perception, 0x00);
        CHECK(agent.calcEffectiveWeaponRange(rawRange) == rawRange);
    }

    SECTION("Adrenaline scales post-shot FireWeaponAction cooldown for NPCs only") {
        auto *pTarget = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
        pTarget->setStartHealth(100, true);
        pTarget->setPosition(rs_knl::TilePoint(10, 10, 1, 128, 128, 0));
        mission.addPed(pTarget);

        auto measureCooldownTicks = [&](rs_knl::PedInstance::PedType t, uint8_t adrLock) -> int {
            auto *pShooter = new rs_knl::PedInstance(t == rs_knl::PedInstance::kPedTypeAgent ? 8 : 64,
                                                     &map, t, false, 128);
            pShooter->setStartHealth(16, true);
            pShooter->setIpaPresetLock(IPAStim::Adrenaline, adrLock);
            pShooter->setIpaPresetLock(IPAStim::Perception, 0x6E);
            pShooter->setPosition(rs_knl::TilePoint(11, 10, 1, 128, 128, 0));
            pShooter->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
            pShooter->selectWeapon((size_t)0);
            mission.addPed(pShooter);

            rs_knl::FireWeaponAction fireAct(pTarget);
            // Execute start + wait until weapon finishes firing/reloading
            fireAct.execute(50, &mission, pShooter);
            REQUIRE_FALSE(fireAct.hasFailed());
            for (int w = 0; w < 60 && pShooter->isUsingWeapon(); ++w) {
                pShooter->executeUseWeaponAction(50, &mission);
                if (pShooter->isUsingWeapon()) {
                    fireAct.execute(50, &mission, pShooter);
                }
            }
            REQUIRE_FALSE(pShooter->isUsingWeapon());
            int cooldownTicks = 0;
            while (!fireAct.isFinished() && cooldownTicks < 60) {
                fireAct.execute(50, &mission, pShooter);
                if (!fireAct.isFinished()) cooldownTicks++;
            }
            return cooldownTicks;
        };

        int ticksNone = measureCooldownTicks(rs_knl::PedInstance::kPedTypePolice, 0x00);
        int ticksHigh = measureCooldownTicks(rs_knl::PedInstance::kPedTypePolice, 0x6E);
        int ticksAgent = measureCooldownTicks(rs_knl::PedInstance::kPedTypeAgent, 0x00);

        CHECK(ticksAgent == 0);
        CHECK(ticksHigh > 0);
        CHECK(ticksHigh < ticksNone);
    }

    SECTION("Panic calm-down distance scales with Perception (Low calms at 7 tiles, High stays panicked)") {
        auto *pAgent = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
        pAgent->setStartHealth(16, true);
        pAgent->setPosition(rs_knl::TilePoint(10, 10, 1, 128, 128, 0));
        pAgent->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pAgent->selectWeapon((size_t)0);
        mission.addPed(pAgent);
        mission.addArmedPed(pAgent);

        auto *pLowCiv = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pLowCiv->setStartHealth(2, true);
        pLowCiv->setIpaPresetLock(IPAStim::Perception, 0x32); // ~1575 range (~6.15 tiles)
        pLowCiv->setPosition(rs_knl::TilePoint(11, 10, 1, 128, 128, 0));
        rs_knl::PedManager::initCivilian(pLowCiv, 2);
        mission.addPed(pLowCiv);

        auto *pHighCiv = new rs_knl::PedInstance(65, &map, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pHighCiv->setStartHealth(2, true);
        pHighCiv->setIpaPresetLock(IPAStim::Perception, 0x6E); // ~2207 range (~8.62 tiles)
        pHighCiv->setPosition(rs_knl::TilePoint(11, 10, 1, 128, 128, 0));
        rs_knl::PedManager::initCivilian(pHighCiv, 2);
        mission.addPed(pHighCiv);

        pLowCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);
        pHighCiv->behaviour().handleBehaviourEvent(rs_knl::Behaviour::kBehvEvtWeaponOut, pAgent);
        pLowCiv->behaviour().execute(600, &mission);
        pHighCiv->behaviour().execute(600, &mission);
        REQUIRE(pLowCiv->isInPanic());
        REQUIRE(pHighCiv->isInPanic());

        // Move armed player 7 tiles (1792 units) away: beyond Low (1575), inside High (2207)
        pAgent->setPosition(rs_knl::TilePoint(18, 10, 1, 128, 128, 0));
        pLowCiv->behaviour().execute(600, &mission);
        pHighCiv->behaviour().execute(600, &mission);

        CHECK_FALSE(pLowCiv->isInPanic());
        CHECK(pHighCiv->isInPanic());
    }

    SECTION("Police combat attention timeout is longer with High Adrenaline than None") {
        auto *pAgent = new rs_knl::PedInstance(0, &map, rs_knl::PedInstance::kPedTypeAgent, true, 178);
        pAgent->setStartHealth(16, true);
        pAgent->setPosition(rs_knl::TilePoint(10, 10, 1, 128, 128, 0));
        pAgent->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pAgent->selectWeapon((size_t)0);
        mission.addPed(pAgent);
        mission.addArmedPed(pAgent);

        auto *pLowCop = new rs_knl::PedInstance(64, &map, rs_knl::PedInstance::kPedTypePolice, false, 128);
        pLowCop->setStartHealth(1, true);
        pLowCop->setIpaPresetLock(IPAStim::Adrenaline, 0x00);
        pLowCop->setIpaPresetLock(IPAStim::Perception, 0x6E);
        pLowCop->setPosition(rs_knl::TilePoint(16, 10, 1, 128, 128, 0));
        pLowCop->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pLowCop->addToDefaultActions(new rs_knl::WalkToDirectionAction());
        pLowCop->addMovementAction(pLowCop->defaultAction(), false);
        pLowCop->behaviour().addComponent(new rs_knl::PoliceBehaviourComponent());
        mission.addPed(pLowCop);

        auto *pHighCop = new rs_knl::PedInstance(65, &map, rs_knl::PedInstance::kPedTypePolice, false, 128);
        pHighCop->setStartHealth(1, true);
        pHighCop->setIpaPresetLock(IPAStim::Adrenaline, 0x6E);
        pHighCop->setIpaPresetLock(IPAStim::Perception, 0x6E);
        pHighCop->setPosition(rs_knl::TilePoint(16, 10, 1, 128, 128, 0));
        pHighCop->addWeapon(new rs_knl::WeaponInstance(&pistolDef, 0, nullptr));
        pHighCop->addToDefaultActions(new rs_knl::WalkToDirectionAction());
        pHighCop->addMovementAction(pHighCop->defaultAction(), false);
        pHighCop->behaviour().addComponent(new rs_knl::PoliceBehaviourComponent());
        mission.addPed(pHighCop);

        pLowCop->behaviour().execute(250, &mission);
        pHighCop->behaviour().execute(250, &mission);
        REQUIRE(pLowCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
        REQUIRE(pHighCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));

        // Finish warning wait so combat attention counts down
        for (int i = 0; i < 22; ++i) {
            pLowCop->executeAction(100, &mission);
            pHighCop->executeAction(100, &mission);
            pLowCop->executeUseWeaponAction(100, &mission);
            pHighCop->executeUseWeaponAction(100, &mission);
        }
        // Pull player far away (18 tiles) and advance weapon/behaviour 1500ms: past Low (~800ms), inside High (~3730ms)
        pAgent->setPosition(rs_knl::TilePoint(28, 10, 1, 128, 128, 0));
        for (int i = 0; i < 15; ++i) {
            pLowCop->executeUseWeaponAction(100, &mission);
            pHighCop->executeUseWeaponAction(100, &mission);
            pLowCop->behaviour().execute(100, &mission);
            pHighCop->behaviour().execute(100, &mission);
        }
        CHECK(pLowCop->isCurrentActionFromSource(rs_knl::Action::kActionDefault));
        CHECK(pHighCop->isCurrentActionFromSource(rs_knl::Action::kActionAlt));
    }

    misMgr.setMission(nullptr);
}
