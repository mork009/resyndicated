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
#include <cmath>
#include <vector>

#include "rs-engine/appcontext.h"
#include "rs-engine/system/system.h"
#include "rs-engine/gfx/animationmanager.h"
#include "rs-engine/gfx/animationloader.h"
#include "rs-kernel/model/mission.h"
#include "rs-kernel/model/vehicle.h"
#include "rs-kernel/model/train.h"
#include "rs-kernel/model/sfxobject.h"
#include "rs-kernel/model/shot.h"
#include "rs-kernel/ia/actions.h"
#include "rs-kernel/mgr/missionmanager.h"
#include "rs-kernel/mgr/vehiclemanager.h"
#include "rs-kernel/mgr/modmanager.h"
#include "rs-kernel/mgr/weaponmanager.h"
#include "rs-kernel/mgr/agentmanager.h"
#include "testcase.h"

TEST_CASE( "Vehicle", "[kernel][vehicle]" ) {
    rs_knl::GenericCar cut(1, rs_knl::Vehicle::kVehicleTypeRegularCar, nullptr, 100);

    SECTION( "Should set animations with right offset") {
        // Test is not complete
        cut.setAnimations(2);
        REQUIRE( cut.regularAnimation() == 0 );
        REQUIRE( cut.burntAnimation() == 2 );
    }
}

TEST_CASE( "Train Animations and Non-Combustion", "[kernel][vehicle][train]" ) {
    rs_knl::TrainHead head(1, rs_knl::Vehicle::kVehicleTypeTrainHead, nullptr, 100, true, 1280);
    rs_knl::TrainBody body(2, rs_knl::Vehicle::kVehicleTypeTrainBody, nullptr, 80, true);

    REQUIRE_FALSE( head.isCar() );
    REQUIRE_FALSE( body.isCar() );

    head.setAnimations(416);
    body.setAnimations(428);

    // TrainHead authentic animations: regular (416), burning (420), burnt wreckage (424)
    REQUIRE( head.regularAnimation() != head.burningAnimation() );
    REQUIRE( head.regularAnimation() != head.burntAnimation() );
    REQUIRE( head.burningAnimation() != head.burntAnimation() );

    // TrainBody authentic animations: regular (428), burning (430), burnt wreckage (432)
    REQUIRE( body.regularAnimation() != body.burningAnimation() );
    REQUIRE( body.regularAnimation() != body.burntAnimation() );
    REQUIRE( body.burningAnimation() != body.burntAnimation() );
}

TEST_CASE( "Vehicle Burning and Burnt Direction Animation Offsets", "[kernel][vehicle]" ) {
    const uint8_t dirs[4] = {0, 64, 128, 192};

    SECTION( "RegularCar uses stride 2 driving and stride 1 burning/burnt" ) {
        rs_knl::GenericCar car(1, rs_knl::Vehicle::kVehicleTypeRegularCar, nullptr, 100);
        car.setAnimations(446);

        for (uint16_t i = 0; i < 4; ++i) {
            car.setDirection(dirs[i]);

            car.playAnimation(car.regularAnimation());
            CHECK(car.getDrawAnimation() == static_cast<uint16_t>(446 + i * 2));

            car.playAnimation(car.burningAnimation());
            CHECK(car.getDrawAnimation() == static_cast<uint16_t>(454 + i));

            car.playAnimation(car.burntAnimation());
            CHECK(car.getDrawAnimation() == static_cast<uint16_t>(458 + i));
        }
    }

    SECTION( "Police uses stride 2 driving and stride 1 burning/burnt" ) {
        rs_knl::GenericCar police(2, rs_knl::Vehicle::kVehicleTypePolice, nullptr, 100);
        police.setAnimations(470);

        for (uint16_t i = 0; i < 4; ++i) {
            police.setDirection(dirs[i]);

            police.playAnimation(police.regularAnimation());
            CHECK(police.getDrawAnimation() == static_cast<uint16_t>(470 + i * 2));

            police.playAnimation(police.burningAnimation());
            CHECK(police.getDrawAnimation() == static_cast<uint16_t>(478 + i));

            police.playAnimation(police.burntAnimation());
            CHECK(police.getDrawAnimation() == static_cast<uint16_t>(482 + i));
        }
    }

    SECTION( "Lethal handleHit switches NE RegularCar to NE burning (456)" ) {
        rs_knl::GenericCar car(3, rs_knl::Vehicle::kVehicleTypeRegularCar, nullptr, 100);
        car.setAnimations(446);
        car.setStartHealth(100);
        car.setHealth(100);
        car.setDirection(128); // NE (offset 2)
        car.playAnimation(car.regularAnimation());
        REQUIRE(car.getDrawAnimation() == 450);

        rs_knl::DamageToInflict dmg{};
        dmg.dtype = rs_knl::kDmgTypeExplosion;
        dmg.dvalue = 100;
        car.handleHit(dmg);

        CHECK(car.health() == 0);
        CHECK(car.getDrawAnimation() == 456);
    }

    SECTION( "TrainHead and TrainBody preserve their native direction strides" ) {
        rs_knl::TrainHead head(4, rs_knl::Vehicle::kVehicleTypeTrainHead, nullptr, 100, true, 1280);
        rs_knl::TrainBody body(5, rs_knl::Vehicle::kVehicleTypeTrainBody, nullptr, 80, true);
        head.setAnimations(416);
        body.setAnimations(428);

        for (uint16_t i = 0; i < 4; ++i) {
            head.setDirection(dirs[i]);
            body.setDirection(dirs[i]);

            head.playAnimation(head.regularAnimation());
            CHECK(head.getDrawAnimation() == static_cast<uint16_t>(416 + i));
            head.playAnimation(head.burningAnimation());
            CHECK(head.getDrawAnimation() == static_cast<uint16_t>(420 + i));
            head.playAnimation(head.burntAnimation());
            CHECK(head.getDrawAnimation() == static_cast<uint16_t>(424 + i));

            const uint16_t bodyDirOff = (i % 2 == 1) ? 1 : 0;
            body.playAnimation(body.regularAnimation());
            CHECK(body.getDrawAnimation() == static_cast<uint16_t>(428 + bodyDirOff));
            body.playAnimation(body.burningAnimation());
            CHECK(body.getDrawAnimation() == static_cast<uint16_t>(430 + bodyDirOff));
            body.playAnimation(body.burntAnimation());
            CHECK(body.getDrawAnimation() == static_cast<uint16_t>(432 + bodyDirOff));
        }
    }
}

/*!
 * Test subclass that removes external dependencies from doMove():
 * - overrides checkForBlockers() so it never needs g_missionCtrl
 * - exposes addPathPoint() to push directly into the protected dest_path_
 */
class TestGenericCar : public rs_knl::GenericCar {
public:
    explicit TestGenericCar(int maxSpeed = 100)
        : rs_knl::GenericCar(1, rs_knl::Vehicle::kVehicleTypeRegularCar, nullptr, maxSpeed) {}

    void addPathPoint(const rs_knl::TilePoint &pt) {
        dest_path_.push_back(pt);
    }

    bool checkForBlockers([[maybe_unused]] bool checkForCrossings) override {
        return false;
    }

    void runAddIntraTileOffsetsToPath() {
        addIntraTileOffsetsToPath();
    }

    using rs_knl::GenericCar::isBlocked;
    using rs_knl::Vehicle::doUpdateState;
};

TEST_CASE( "GenericCar::doMove", "[kernel][vehicle]" ) {

    SECTION( "returns false when path is empty" ) {
        TestGenericCar cut;
        REQUIRE( !cut.doMove(100) );
        REQUIRE( !cut.hasDestination() );
    }

    SECTION( "snaps to waypoint when already within arrival threshold" ) {
        // diffx = 6, diffy = 0 — both below the 16-unit threshold,
        // so the movement branch is skipped and the car snaps directly.
        TestGenericCar cut;
        cut.setPosition(5, 5, 2, 128, 128, 0);
        cut.setSpeedToMax();
        cut.addPathPoint(rs_knl::TilePoint(5, 5, 2, 134, 128, 0));

        REQUIRE( cut.doMove(100) );
        REQUIRE( !cut.hasDestination() );
        REQUIRE( !cut.isMoving() );
        REQUIRE( cut.tileX() == 5 );
        REQUIRE( cut.tileY() == 5 );
        REQUIRE( cut.offX() == 134 );
        REQUIRE( cut.offY() == 128 );
    }

    SECTION( "moves toward distant waypoint within one tick" ) {
        // diffx = 256, speed = 100 units/s, elapsed = 100 ms
        // dx = (256 * 100 * 100 / 256) / 1000 = 10 units moved
        TestGenericCar cut(100);
        cut.setPosition(5, 5, 2, 128, 128, 0);
        cut.setSpeedToMax();
        cut.addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 128, 0));

        REQUIRE( cut.doMove(100) );
        REQUIRE( cut.hasDestination() );   // waypoint not yet reached
        REQUIRE( cut.tileX() == 5 );       // still on the same tile
        REQUIRE( cut.offX() == 138 );      // 128 + 10
    }

    SECTION( "reaches waypoint and clears path when elapsed time is sufficient" ) {
        // diffx = 256, speed = 100, full travel time = 2560 ms
        // elapsed 10000 ms covers it entirely: car lands exactly on the waypoint,
        // triggers the arrival check, snaps, pops the path, and stops.
        TestGenericCar cut(100);
        cut.setPosition(5, 5, 2, 128, 128, 0);
        cut.setSpeedToMax();
        cut.addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 128, 0));

        REQUIRE( cut.doMove(10000) );
        REQUIRE( !cut.hasDestination() );
        REQUIRE( !cut.isMoving() );
        REQUIRE( cut.tileX() == 6 );
        REQUIRE( cut.offX() == 128 );
    }

    SECTION( "traverses multiple waypoints when elapsed time covers the whole path" ) {
        TestGenericCar cut(100);
        cut.setPosition(5, 5, 2, 128, 128, 0);
        cut.setSpeedToMax();
        cut.addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 128, 0));
        cut.addPathPoint(rs_knl::TilePoint(7, 5, 2, 128, 128, 0));

        REQUIRE( cut.doMove(100000) );
        REQUIRE( !cut.hasDestination() );
        REQUIRE( !cut.isMoving() );
        REQUIRE( cut.tileX() == 7 );
        REQUIRE( cut.offX() == 128 );
    }

    SECTION( "car yielding to ped blocker in driving path and ignoring ped on sidewalk" ) {
        TestGenericCar car(100);
        car.setPosition(5, 5, 2, 128, 128, 0);
        car.addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 128, 0));

        rs_knl::PedInstance ped(2, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        ped.setStartHealth(10);
        ped.resetHealth();

        // Ped in center of road lane (128, 128) -> is in driving path
        ped.setPosition(6, 5, 2, 128, 128, 0);
        REQUIRE( car.isPedInDrivingPath(&ped, rs_knl::TilePoint(6, 5, 2, 128, 128, 0)) );

        car.blockPathWith(&ped, false, 6, 5, 2);
        REQUIRE( car.isBlocked() );

        // Ped on sidewalk (128, 280) -> lateral offset = 152 >= 144 -> not in driving path
        ped.setPosition(6, 5, 2, 128, 280, 0);
        REQUIRE_FALSE( car.isPedInDrivingPath(&ped, rs_knl::TilePoint(6, 5, 2, 128, 128, 0)) );
        REQUIRE_FALSE( car.isBlocked() );
    }

    SECTION( "smooth acceleration and cornering kinematics" ) {
        TestGenericCar car(1024);
        car.setPosition(5, 5, 2, 128, 32, 0); // Eastbound in right lane
        car.addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 32, 0));
        car.addPathPoint(rs_knl::TilePoint(6, 6, 2, 200, 128, 0)); // Turn South
        car.runAddIntraTileOffsetsToPath();

        // Should expand 90-degree turn into rounded curve points
        REQUIRE( car.destPath().size() > 2 );

        // Step through turn: starts at initial speed and ramps up/down smoothly
        REQUIRE( car.doMove(50) );
        REQUIRE( car.isMoving() );
    }

    SECTION( "90-degree cornering transitions sprite direction cleanly without flickering" ) {
        struct TurnCase {
            int inDx, inDy;
            int outDx, outDy;
            int startOx, startOy;
            int endOx, endOy;
        };
        const TurnCase turns[] = {
            { 1,  0,  0,  1, 128,  32, 200, 128}, // Right/Down (+X) -> Left/Down (+Y)
            { 0,  1,  1,  0, 200, 128, 128,  32}, // Left/Down (+Y)  -> Right/Down (+X)
            {-1,  0,  0, -1, 128, 200,  32, 128}, // Left/Up (-X)    -> Right/Up (-Y)
            { 0, -1, -1,  0,  32, 128, 128, 200}, // Right/Up (-Y)   -> Left/Up (-X)
            { 1,  0,  0, -1, 128,  32,  32, 128}, // +X -> -Y
            {-1,  0,  0,  1, 128, 200, 200, 128}, // -X -> +Y
            { 0,  1, -1,  0, 200, 128, 128, 200}, // +Y -> -X
            { 0, -1,  1,  0,  32, 128, 128,  32}, // -Y -> +X
        };
        for (const auto &tc : turns) {
            for (uint32_t dt : {16u, 33u, 46u}) {
                TestGenericCar car(480);
                car.setPosition(5 - tc.inDx, 5 - tc.inDy, 2, tc.startOx, tc.startOy, 0);
                car.addPathPoint(rs_knl::TilePoint(5, 5, 2, 128, 128, 0));
                car.addPathPoint(rs_knl::TilePoint(5 + tc.outDx, 5 + tc.outDy, 2, tc.endOx, tc.endOy, 0));
                car.runAddIntraTileOffsetsToPath();
                car.setSpeed(rs_knl::GenericCar::kMinCarMovingSpeed);

                std::vector<uint8_t> discSeq;
                std::vector<uint16_t> animSeq;
                for (int tick = 0; tick < 250 && !car.destPath().empty(); ++tick) {
                    car.doMove(dt);
                    uint8_t d4 = car.getDiscreteDirection(4);
                    uint16_t animOff = car.getDrawAnimation();
                    if (discSeq.empty() || discSeq.back() != d4) {
                        discSeq.push_back(d4);
                    }
                    if (animSeq.empty() || animSeq.back() != animOff) {
                        animSeq.push_back(animOff);
                    }
                }
                REQUIRE(car.destPath().empty());
                CHECK(discSeq.size() <= 2);
                CHECK(animSeq.size() <= 2);
            }
        }
    }
}

namespace {

void initMockAnimationManager(rs_eng::AnimationManager &animMgr, size_t animCount = 50) {
    rs_eng::GameSpriteFrameElement elem;
    elem.sprite = 0;
    elem.nextElement = 0;
    animMgr.addFrameElement(elem);
    for (size_t i = 0; i < animCount; ++i) {
        rs_eng::GameSpriteFrame frame;
        frame.flags = 0x0100;
        frame.firstElement = 0;
        frame.nextFrame = static_cast<uint16_t>(i);
        animMgr.addFrame(frame);
        animMgr.addFramesAnimation(static_cast<uint16_t>(i));
    }
}

} // namespace

TEST_CASE( "GenericCar::handleHit and Destruction", "[kernel][vehicle]" ) {
    rs_eng::AnimationManager animMgr;
    initMockAnimationManager(animMgr);
    rs_knl::GenericCar car(1, rs_knl::Vehicle::kVehicleTypeRegularCar, nullptr, 100);
    car.setStartHealth(50);
    car.resetHealth();
    car.setAnimations(10);

    rs_knl::PedInstance passenger(2, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    passenger.setStartHealth(10);
    passenger.resetHealth();
    car.addPassenger(&passenger);
    REQUIRE( car.containsPed(&passenger) );

    rs_knl::DamageToInflict dmg;
    dmg.dtype = rs_knl::kDmgTypeBullet;
    dmg.dvalue = 50;
    dmg.ddir = -1;
    dmg.d_owner = nullptr;

    car.handleHit(dmg);

    // Car health reached 0
    REQUIRE( car.health() == 0 );
    REQUIRE( car.isDead() );
    // Passengers were ejected / dropped
    REQUIRE_FALSE( car.containsPed(&passenger) );
}

TEST_CASE( "PedInstance::CollisionDeath", "[kernel][ped]" ) {
    rs_eng::AnimationManager animMgr;
    initMockAnimationManager(animMgr);

    rs_knl::PedInstance ped(1, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    ped.setStartHealth(10);
    ped.resetHealth();
    ped.goToState(rs_knl::kPedActionStateStanding);

    rs_knl::DamageToInflict collisionDmg;
    collisionDmg.dtype = rs_knl::kDmgTypeCollision;
    collisionDmg.dvalue = 1024;
    collisionDmg.ddir = -1;
    collisionDmg.d_owner = nullptr;

    ped.handleHit(collisionDmg);
    REQUIRE( ped.currentAction() != nullptr );

    ped.executeAction(100, nullptr);
    REQUIRE( ped.isState(rs_knl::kPedActionStateHit) );
}

TEST_CASE( "Vehicle::checkRunOverPeds", "[kernel][vehicle]" ) {
    rs_eng::AnimationManager animMgr;
    initMockAnimationManager(animMgr);

    rs_knl::Mission mission;
    rs_knl::GenericCar car(1, rs_knl::Vehicle::kVehicleTypeRegularCar, nullptr, 100);
    car.setPosition(5, 5, 2, 128, 128, 0);
    car.setStartHealth(50);
    car.resetHealth();

    rs_knl::PedInstance *pPed = new rs_knl::PedInstance(2, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    pPed->setPosition(5, 5, 2, 130, 128, 0);
    pPed->setStartHealth(10);
    pPed->resetHealth();
    pPed->goToState(rs_knl::kPedActionStateStanding);
    mission.addPed(pPed);

    car.checkRunOverPeds(&mission);

    // Ped in center received lethal hit action from collision
    REQUIRE( pPed->currentAction() != nullptr );

    // Ped on sidewalk (128, 280) is NOT hit by passing car
    rs_knl::PedInstance *pSidewalkPed = new rs_knl::PedInstance(3, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    pSidewalkPed->setPosition(5, 5, 2, 128, 280, 0);
    pSidewalkPed->setStartHealth(10);
    pSidewalkPed->resetHealth();
    pSidewalkPed->goToState(rs_knl::kPedActionStateStanding);
    mission.addPed(pSidewalkPed);

    car.checkRunOverPeds(&mission);
    REQUIRE( pSidewalkPed->currentAction() == nullptr );
}

TEST_CASE( "GenericCar::doMove stationary vs moving collision", "[kernel][vehicle]" ) {
    rs_eng::AnimationManager animMgr;
    initMockAnimationManager(animMgr);

    rs_knl::Mission mission;

    TestGenericCar car(100);
    car.setPosition(5, 5, 2, 128, 128, 0);
    car.setStartHealth(50);
    car.resetHealth();

    rs_knl::PedInstance *pPed = new rs_knl::PedInstance(2, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    pPed->setPosition(5, 5, 2, 130, 128, 0);
    pPed->setStartHealth(10);
    pPed->resetHealth();
    pPed->goToState(rs_knl::kPedActionStateStanding);
    mission.addPed(pPed);

    // Car is stationary without destination: doMove returns false
    REQUIRE_FALSE( car.doMove(50) );

    // Only when car actually moves does checkRunOverPeds get called
    car.addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 128, 0));
    REQUIRE( car.doMove(50) );
    car.checkRunOverPeds(&mission);
    REQUIRE( pPed->currentAction() != nullptr );
}

TEST_CASE( "GenericCar::addPassenger NPC driver alights when player enters", "[kernel][vehicle]" ) {
    rs_knl::GenericCar car(1, rs_knl::Vehicle::kVehicleTypeRegularCar, nullptr, 100);
    car.setPosition(5, 5, 2, 128, 128, 0);

    // Initial civilian driver
    rs_knl::PedInstance civilian(2, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    car.addPassenger(&civilian);
    REQUIRE( car.getDriver() == &civilian );
    REQUIRE( car.containsPed(&civilian) );
    REQUIRE( !civilian.isDrawable() );

    // Player agent enters car
    rs_knl::PedInstance agent(3, nullptr, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    car.addPassenger(&agent);

    // NPC driver alights and agent becomes new driver
    REQUIRE( car.getDriver() == &agent );
    REQUIRE( car.isDrivenByPlayer() );
    REQUIRE( car.containsPed(&agent) );
    REQUIRE_FALSE( car.containsPed(&civilian) );
    REQUIRE( civilian.isDrawable() );
}

TEST_CASE( "GenericCar player driven vehicle does not yield to peds", "[kernel][vehicle]" ) {
    TestGenericCar car(100);
    car.setPosition(5, 5, 2, 128, 128, 0);

    // Pedestrian in driving path
    rs_knl::PedInstance ped(2, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    ped.setStartHealth(10);
    ped.resetHealth();
    ped.setPosition(6, 5, 2, 128, 128, 0);

    car.addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 128, 0));

    // Block car with ped
    car.blockPathWith(&ped, false, 6, 5, 2);
    REQUIRE( car.isBlocked() );

    // Player agent takes driver seat
    rs_knl::PedInstance agent(3, nullptr, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    car.addPassenger(&agent);

    // Car is driven by player -> does not yield to ped blocker
    REQUIRE_FALSE( car.isBlocked() );
}

TEST_CASE( "Pedestrian Car Avoidance", "[kernel][ped][vehicle]" ) {
    rs_eng::AnimationManager animMgr;
    initMockAnimationManager(animMgr);

    rs_knl::Mission mission;

    // Moving car at (5, 5, 2, 128, 128) driving East (+X) toward tile 6
    TestGenericCar *pCar = new TestGenericCar(100);
    pCar->setPosition(5, 5, 2, 128, 128, 0);
    pCar->setStartHealth(50);
    pCar->resetHealth();
    pCar->setSpeed(100);
    pCar->addPathPoint(rs_knl::TilePoint(6, 5, 2, 128, 128, 0));
    mission.addVehicle(pCar);

    // Pedestrian standing in front of car at (5, 5, 2, 220, 138) — ahead and slightly right of centerline
    rs_knl::PedInstance ped(2, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    ped.setStartHealth(10);
    ped.resetHealth();
    ped.setPosition(5, 5, 2, 220, 138, 0);
    ped.goToState(rs_knl::kPedActionStateStanding);

    int startY = ped.offY();

    // Avoidance check triggered
    bool avoided = ped.checkAndAvoidMovingVehicles(&mission, 100);
    REQUIRE( avoided );
    // Pedestrian nudged laterally away from car's trajectory
    REQUIRE( ped.offY() != startY );

    // Yielding/stopped car with destination ahead also triggers avoidance
    pCar->setSpeed(0);
    int beforeY = ped.offY();
    bool avoidedYielding = ped.checkAndAvoidMovingVehicles(&mission, 100);
    REQUIRE( avoidedYielding );
    REQUIRE( ped.offY() != beforeY );

    // Player agent standing in front of car avoids
    rs_knl::PedInstance agent(4, nullptr, rs_knl::PedInstance::kPedTypeAgent, true, 128);
    agent.setStartHealth(10);
    agent.resetHealth();
    agent.setPosition(5, 5, 2, 220, 138, 0);
    agent.goToState(rs_knl::kPedActionStateStanding);
    REQUIRE( agent.checkAndAvoidMovingVehicles(&mission, 100) );

    // Player agent actively walking does NOT get interrupted
    agent.setSpeed(128);
    agent.addActionWalk(rs_knl::TilePoint(6, 5, 2, 128, 128, 0), false);
    REQUIRE_FALSE( agent.checkAndAvoidMovingVehicles(&mission, 100) );

    // Pedestrian standing far away at (10, 10) does NOT trigger avoidance
    rs_knl::PedInstance farPed(3, nullptr, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
    farPed.setPosition(10, 10, 2, 128, 128, 0);
    REQUIRE_FALSE( farPed.checkAndAvoidMovingVehicles(&mission, 100) );
}

TEST_CASE( "VehicleManager Configuration and Attributes", "[kernel][vehicle][config]" ) {
    rs_knl::VehicleManager::loadVehicleStats();

    SECTION( "Regular Car attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypeRegularCar);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypeRegularCar );
        REQUIRE( st.health == 30 );
        REQUIRE( st.speed == 1024 );
        REQUIRE( st.acceleration == 1400 );
        REQUIRE( st.base_anim == 446 );
    }

    SECTION( "Small Armored attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypeSmallArmored);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypeSmallArmored );
        REQUIRE( st.health == 10 );
        REQUIRE( st.speed == 768 );
        REQUIRE( st.acceleration == 1000 );
        REQUIRE( st.base_anim == 534 );
    }

    SECTION( "Large Armored attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypeLargeArmored);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypeLargeArmored );
        REQUIRE( st.health == 600 );
        REQUIRE( st.speed == 640 );
        REQUIRE( st.acceleration == 800 );
        REQUIRE( st.base_anim == 400 );
    }

    SECTION( "Police Car attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypePolice);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypePolice );
        REQUIRE( st.health == 120 );
        REQUIRE( st.speed == 1280 );
        REQUIRE( st.acceleration == 1800 );
        REQUIRE( st.base_anim == 470 );
    }

    SECTION( "Ambulance attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypeMedics);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypeMedics );
        REQUIRE( st.health == 115 );
        REQUIRE( st.speed == 1150 );
        REQUIRE( st.acceleration == 1400 );
        REQUIRE( st.base_anim == 494 );
    }

    SECTION( "Firetruck attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypeFireFighter);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypeFireFighter );
        REQUIRE( st.health == 40 );
        REQUIRE( st.speed == 1024 );
        REQUIRE( st.acceleration == 1000 );
        REQUIRE( st.base_anim == 518 );
    }

    SECTION( "Train Locomotive (Lead) attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypeTrainHead);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypeTrainHead );
        REQUIRE( st.health == 100 );
        REQUIRE( st.speed == 1280 );
        REQUIRE( st.acceleration == 1600 );
        REQUIRE( st.dwell_time == 10000 );
        REQUIRE( st.base_anim == 416 );
    }

    SECTION( "Train Carriage attributes" ) {
        const auto &st = rs_knl::VehicleManager::getStats(rs_knl::Vehicle::kVehicleTypeTrainBody);
        REQUIRE( st.type == rs_knl::Vehicle::kVehicleTypeTrainBody );
        REQUIRE( st.health == 80 );
        REQUIRE( st.dwell_time == 10000 );
        REQUIRE( st.base_anim == 428 );
    }
}

TEST_CASE( "Train Damage and Destruction Handling", "[kernel][vehicle][train][damage]" ) {
    rs_knl::TrainHead head(1, rs_knl::Vehicle::kVehicleTypeTrainHead, nullptr, 100, true, 1280);
    rs_knl::TrainBody body(2, rs_knl::Vehicle::kVehicleTypeTrainBody, nullptr, 80, true);
    head.appendTrainBody(&body);

    SECTION( "TrainHead takes partial damage" ) {
        rs_knl::DamageToInflict d;
        d.dvalue = 40;
        head.handleHit(d);
        REQUIRE( head.health() == 60 );
    }

    SECTION( "TrainHead destruction halts train" ) {
        rs_knl::DamageToInflict d;
        d.dvalue = 100;
        head.handleHit(d);
        REQUIRE( head.health() <= 0 );
        REQUIRE( head.speed() == 0 );
        REQUIRE( !head.hasDestination() );
        REQUIRE_FALSE( head.doMove(100) );
    }

    SECTION( "Carriage destruction halts linked train locomotive" ) {
        rs_knl::DamageToInflict d;
        d.dvalue = 80;
        body.handleHit(d);
        REQUIRE( body.health() <= 0 );
        REQUIRE_FALSE( head.doMove(100) );
    }
}

TEST_CASE( "Train Driver Assignment and Movement Inhibition", "[kernel][vehicle][train][driver]" ) {
    rs_knl::TrainHead head(1, rs_knl::Vehicle::kVehicleTypeTrainHead, nullptr, 100, true, 1280);
    rs_knl::TrainBody body(2, rs_knl::Vehicle::kVehicleTypeTrainBody, nullptr, 80, true);
    head.appendTrainBody(&body);

    rs_knl::PedInstance driver(10, nullptr, rs_knl::PedInstance::kPedTypePolice, false, 128);

    SECTION( "TrainHead supports driver assignment and detachment" ) {
        REQUIRE( head.getDriver() == nullptr );
        head.setDriver(&driver);
        REQUIRE( head.getDriver() == &driver );
        REQUIRE( head.isDriver(&driver) );
        REQUIRE( driver.inVehicle() == &head );

        // Clearing driver
        head.setDriver(nullptr);
        REQUIRE( head.getDriver() == nullptr );
        REQUIRE_FALSE( head.isDriver(&driver) );
        REQUIRE( driver.inVehicle() == nullptr );
    }

    SECTION( "Train movement fails when TrainHead is destroyed" ) {
        head.setStartHealth(0);
        head.setHealth(-1);
        REQUIRE_FALSE( head.isAlive() );
        REQUIRE_FALSE( head.initMovementToDestination(nullptr, rs_knl::TilePoint(10, 10, 2)) );
    }

    SECTION( "Train movement fails when Carriage is destroyed" ) {
        body.setStartHealth(0);
        body.setHealth(-1);
        REQUIRE_FALSE( body.isAlive() );
        REQUIRE_FALSE( head.initMovementToDestination(nullptr, rs_knl::TilePoint(10, 10, 2)) );
    }
}

TEST_CASE( "Mission 3 Off-Road Car Glides Into Correct Eastbound Lane", "[kernel][vehicle][mission3][requires-data]" ) {
    rs_eng::AppContext ctx;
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
    REQUIRE(misMgr.load_level_data(3, levelData));
    rs_knl::Mission *pMission = misMgr.create_mission(levelData);
    REQUIRE(pMission != nullptr);
    misMgr.setMission(pMission);

    auto *pCar = dynamic_cast<rs_knl::GenericCar *>(pMission->vehicle(0));
    REQUIRE(pCar != nullptr);
    REQUIRE(pCar->tileX() == 21);
    REQUIRE(pCar->tileY() == 31);

    SECTION( "Parked car at spawn (21, 31) glides smoothly into Eastbound lane without entering Westbound lane or cornering" ) {
        pMission->start(weaponMgr);
        // Navigate East toward the city gate along the two-lane street (y=31 Westbound, y=33 Eastbound)
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(36, 33, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());

        // Car must glide directly into the Eastbound lane (y=33, oy=kLaneOffsetLow),
        // NOT into the wrong-direction Westbound lane (y=31) or Southbound turnaround (23,32) followed by a corner/reversal.
        const rs_knl::TilePoint &firstWp = pCar->destPath().front();
        CHECK(firstWp.ty == 33);
        CHECK(firstWp.tx >= 24);
        CHECK(firstWp.ox == rs_knl::GenericCar::kLaneOffsetMiddle);
        CHECK(firstWp.oy == rs_knl::GenericCar::kLaneOffsetLow);

        // Every waypoint from parked position along the initial straightaway moves strictly East (no West reversal)
        int prevWorldX = pCar->tileX() * 256 + pCar->offX();
        for (const auto &wp : pCar->destPath()) {
            int curWorldX = wp.tx * 256 + wp.ox;
            CHECK(curWorldX >= prevWorldX);
            prevWorldX = curWorldX;
        }

        // Simulate ticks through the off-road -> on-road merge and verify facing direction stays SE/East (1..64), never flipping West (>128)
        for (int tick = 0; tick < 80 && !pCar->destPath().empty(); ++tick) {
            pCar->doMove(50);
            int dir = pCar->direction();
            CHECK(dir > 0);
            CHECK(dir <= 64);
        }
    }

    SECTION( "Off-road car North of Westbound lane crosses divided street cleanly to Eastbound or glides Westbound" ) {
        pCar->setPosition(28, 30, 2, 128, 128);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(35, 33, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        const rs_knl::TilePoint &eastEntry = pCar->destPath().front();
        CHECK(eastEntry.ty == 33);
        CHECK(eastEntry.tx >= 28);
        CHECK(eastEntry.oy == rs_knl::GenericCar::kLaneOffsetLow);

        pCar->setPosition(28, 30, 2, 128, 128);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(25, 31, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        const rs_knl::TilePoint &westEntry = pCar->destPath().front();
        CHECK(westEntry.ty == 31);
        CHECK(westEntry.tx <= 28);
        CHECK(westEntry.oy == rs_knl::GenericCar::kLaneOffsetHigh);
    }

    misMgr.destroyMission();
}

TEST_CASE( "Mission 1 Bidirectional Lanes And Off-Road Car Merge", "[kernel][vehicle][mission1][requires-data]" ) {
    rs_eng::AppContext ctx;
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
    REQUIRE(misMgr.load_level_data(1, levelData));
    rs_knl::Mission *pMission = misMgr.create_mission(levelData);
    REQUIRE(pMission != nullptr);
    misMgr.setMission(pMission);

    auto *pCar = dynamic_cast<rs_knl::GenericCar *>(pMission->vehicle(0));
    REQUIRE(pCar != nullptr);
    REQUIRE(pCar->tileX() == 60);
    REQUIRE(pCar->tileY() == 35);

    pMission->start(weaponMgr);

    SECTION( "On-road opposite lane click routes via U-turn loop instead of mid-road turnaround" ) {
        // Eastbound y=37 -> Westbound y=36 must drive to East U-turn loop (x >= 64)
        pCar->setPosition(58, 37, 2, rs_knl::GenericCar::kLaneOffsetMiddle, rs_knl::GenericCar::kLaneOffsetLow, 64);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(58, 36, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        int maxTx = 0;
        for (const auto &wp : pCar->destPath()) {
            if (wp.tx > maxTx) {
                maxTx = wp.tx;
            }
        }
        CHECK(maxTx >= 64);

        // Westbound y=36 -> Eastbound y=37 must not jump mid-road or cut (51,37)->(52,37);
        // must drive down Southbound lane around the South U-turn loop (y >= 78)
        pCar->setPosition(58, 36, 2, rs_knl::GenericCar::kLaneOffsetMiddle, rs_knl::GenericCar::kLaneOffsetHigh, 192);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(58, 37, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        int maxTy = 0;
        for (const auto &wp : pCar->destPath()) {
            if (wp.ty > maxTy) {
                maxTy = wp.ty;
            }
        }
        CHECK(maxTy >= 78);

        // Southbound x=51 near crosswalks at y=76 -> Northbound x=52 must loop through y >= 78,
        // not U-turn directly across the paired 225 crosswalk tiles at y=76
        pCar->setPosition(51, 75, 2, rs_knl::GenericCar::kLaneOffsetHigh, rs_knl::GenericCar::kLaneOffsetMiddle, 0);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(52, 75, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        maxTy = 0;
        for (const auto &wp : pCar->destPath()) {
            if (wp.ty > maxTy) {
                maxTy = wp.ty;
            }
        }
        CHECK(maxTy >= 78);
    }

    SECTION( "Parked car at spawn (60, 35) merges forward without perpendicular crabbing" ) {
        // Westbound click ahead along Westbound lane
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(56, 36, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        const rs_knl::TilePoint &westFirst = pCar->destPath().front();
        CHECK(westFirst.ty == 36);
        CHECK(westFirst.tx <= 58);
        CHECK(westFirst.oy == rs_knl::GenericCar::kLaneOffsetHigh);
        for (int tick = 0; tick < 40 && !pCar->destPath().empty(); ++tick) {
            pCar->doMove(50);
            CHECK(pCar->getDiscreteDirection(4) == 3); // West, never perpendicular SW (0)
        }

        // Eastbound click ahead along Eastbound lane
        pCar->setPosition(60, 35, 2, 136, 184, 0);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(64, 37, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        const rs_knl::TilePoint &eastFirst = pCar->destPath().front();
        CHECK(eastFirst.ty == 37);
        CHECK(eastFirst.tx >= 62);
        CHECK(eastFirst.oy == rs_knl::GenericCar::kLaneOffsetLow);
        for (int tick = 0; tick < 40 && !pCar->destPath().empty(); ++tick) {
            pCar->doMove(50);
            CHECK(pCar->getDiscreteDirection(4) == 1); // East, never perpendicular SW (0)
        }

        // Nearby click right next to parked car on Westbound (59, 36) avoids perpendicular crabbing
        pCar->setPosition(60, 35, 2, 136, 184, 0);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(59, 36, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        CHECK(pCar->destPath().front().tx != 59);
        for (int tick = 0; tick < 30 && !pCar->destPath().empty(); ++tick) {
            pCar->doMove(50);
            uint8_t quad = pCar->getDiscreteDirection(4);
            CHECK((quad == 1 || quad == 3)); // Strictly aligned with EW road, never SW (0) or NE (2)
        }

        // Nearby click across the road on Eastbound (59, 37) merges forward Westbound (tx <= 58) instead of cutting across SW
        pCar->setPosition(60, 35, 2, 136, 184, 0);
        REQUIRE(pCar->initMovementToDestination(pMission, rs_knl::TilePoint(59, 37, 2)));
        REQUIRE_FALSE(pCar->destPath().empty());
        CHECK(pCar->destPath().front().ty == 36);
        CHECK(pCar->destPath().front().tx <= 58);
        for (int tick = 0; tick < 30 && !pCar->destPath().empty(); ++tick) {
            pCar->doMove(50);
            CHECK(pCar->getDiscreteDirection(4) == 3); // Westbound merge, never SW perpendicular
        }
    }

    misMgr.destroyMission();
}

TEST_CASE( "Destroyed Vehicle Triggers Non-Incendiary Explosion", "[kernel][vehicle]" ) {
    rs_eng::AppContext appCtx;
    rs_eng::AnimationManager animMgr;
    initMockAnimationManager(animMgr, 1600);

    MemoryTileManager memTileMgr;
    rs_knl::Map testMap(&memTileMgr, 1);
    REQUIRE(loadMapFromCsv(TEST_DATA_DIR "/map-5x5x4.csv", memTileMgr, testMap));

    rs_knl::Mission testMission;
    REQUIRE(testMission.init(&testMap));
    rs_knl::MissionManager misMgr(&memTileMgr);
    misMgr.setMission(&testMission);

    SECTION( "Car destruction spawns centered explosion SFX and kills nearby NPC via RecoilHitAction" ) {
        auto *pCar = new rs_knl::GenericCar(1, rs_knl::Vehicle::kVehicleTypeRegularCar, &testMap, 100);
        pCar->setStartHealth(30, true);
        pCar->setAnimations(10);
        pCar->setPosition(2, 2, 1, 128, 128, 0);
        testMission.addVehicle(pCar);

        auto *pNearbyNpc = new rs_knl::PedInstance(2, &testMap, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pNearbyNpc->setAnimations(1);
        pNearbyNpc->setStartHealth(16, true);
        // ~150 world units away on open Z=1 surface (well within 320 blast range)
        pNearbyNpc->setPosition(2, 3, 1, 128, 20, 0);
        testMission.addPed(pNearbyNpc);

        auto *pDistantNpc = new rs_knl::PedInstance(3, &testMap, rs_knl::PedInstance::kPedTypeCivilian, false, 128);
        pDistantNpc->setAnimations(1);
        pDistantNpc->setStartHealth(16, true);
        // ~512 world units away on open Z=1 surface (outside 320 blast range)
        pDistantNpc->setPosition(0, 2, 1, 128, 128, 0);
        testMission.addPed(pDistantNpc);

        testMission.setWind(64, 16);
        const size_t initialSfxCount = testMission.numSfxObjects();

        rs_knl::DamageToInflict laserDmg{};
        laserDmg.dtype = rs_knl::kDmgTypeLaser;
        laserDmg.dvalue = 40;
        pCar->handleHit(laserDmg);

        CHECK(pCar->isDead());
        REQUIRE(pCar->animationPlayer() != nullptr);
        CHECK(pCar->animationPlayer()->isCurrentAnimation(pCar->burningAnimation()));

        // 2 central ExplosionFire bursts + 6 tightly centered vertically staggered ExplosionBalls = 8 total
        const size_t newSfxCount = testMission.numSfxObjects();
        REQUIRE(newSfxCount - initialSfxCount == 8);
        const int carX = pCar->position().tx * 256 + pCar->position().ox;
        const int carY = pCar->position().ty * 256 + pCar->position().oy;
        const int carZ = pCar->position().tz * 128 + pCar->position().oz;
        int ballCount = 0;
        int fireCount = 0;
        int largeFireCount = 0;
        struct BallSnapshot {
            rs_knl::SFXObject *sfx;
            int x;
            int y;
            int z;
        };
        std::vector<BallSnapshot> initialBalls;
        for (size_t i = initialSfxCount; i < newSfxCount; ++i) {
            rs_knl::SFXObject *sfx = testMission.sfxObjects(i);
            if (sfx->type() == rs_knl::SFXObject::sfxt_ExplosionBall) {
                ++ballCount;
                const int ballX = sfx->position().tx * 256 + sfx->position().ox;
                const int ballY = sfx->position().ty * 256 + sfx->position().oy;
                const int ballZ = sfx->position().tz * 128 + sfx->position().oz;
                CHECK(std::abs(ballX - carX) <= 40);
                CHECK(std::abs(ballY - carY) <= 40);
                CHECK(ballZ >= carZ);
                CHECK(ballZ <= carZ + 256);
                initialBalls.push_back({sfx, ballX, ballY, ballZ});
            } else if (sfx->type() == rs_knl::SFXObject::sfxt_ExplosionFire) {
                ++fireCount;
            } else if (sfx->type() == rs_knl::SFXObject::sfxt_LargeFire) {
                ++largeFireCount;
            }
        }
        CHECK(ballCount == 6);
        CHECK(fireCount == 2);
        CHECK(largeFireCount == 0);

        // Nearby unarmored NPC must recoil (non-incendiary) rather than walk-burn
        REQUIRE(pNearbyNpc->currentAction() != nullptr);
        CHECK(dynamic_cast<rs_knl::RecoilHitAction *>(pNearbyNpc->currentAction()) != nullptr);
        CHECK(dynamic_cast<rs_knl::WalkBurnHitAction *>(pNearbyNpc->currentAction()) == nullptr);

        // Advance 100ms (2 ticks, < 166ms single-frame mock lifetime) with active wind:
        // all 6 fireballs rise vertically in Z with zero horizontal weaving
        for (int tick = 0; tick < 2; ++tick) {
            testMission.handleTick(50, 50);
        }
        for (const auto &snap : initialBalls) {
            const int risenX = snap.sfx->position().tx * 256 + snap.sfx->position().ox;
            const int risenY = snap.sfx->position().ty * 256 + snap.sfx->position().oy;
            const int risenZ = snap.sfx->position().tz * 128 + snap.sfx->position().oz;
            CHECK(risenX == snap.x);
            CHECK(risenY == snap.y);
            CHECK(risenZ > snap.z);
        }

        for (int tick = 0; tick < 30 && pNearbyNpc->isAlive(); ++tick) {
            testMission.handleTick(50, 50);
        }
        CHECK(pNearbyNpc->isDead());
        CHECK(pNearbyNpc->health() == 0);

        // Distant NPC outside blast range must remain completely unharmed
        CHECK(pDistantNpc->isAlive());
        CHECK(pDistantNpc->health() == 16);
    }

    SECTION( "Car explosion chains to adjacent car without infinite recursion" ) {
        auto *pCar1 = new rs_knl::GenericCar(10, rs_knl::Vehicle::kVehicleTypeRegularCar, &testMap, 100);
        pCar1->setStartHealth(30, true);
        pCar1->setAnimations(10);
        pCar1->setPosition(2, 2, 1, 128, 128, 0);
        testMission.addVehicle(pCar1);

        auto *pCar2 = new rs_knl::GenericCar(11, rs_knl::Vehicle::kVehicleTypeRegularCar, &testMap, 100);
        pCar2->setStartHealth(30, true);
        pCar2->setAnimations(10);
        // ~180 world units away on open Z=1 surface (within 320 blast range)
        pCar2->setPosition(2, 3, 1, 128, 52, 0);
        testMission.addVehicle(pCar2);

        const size_t initialSfxCount = testMission.numSfxObjects();

        rs_knl::DamageToInflict dmg{};
        dmg.dtype = rs_knl::kDmgTypeLaser;
        dmg.dvalue = 40;
        pCar1->handleHit(dmg);

        CHECK(pCar1->isDead());
        CHECK(pCar2->isDead());
        CHECK(pCar1->animationPlayer()->isCurrentAnimation(pCar1->burningAnimation()));
        CHECK(pCar2->animationPlayer()->isCurrentAnimation(pCar2->burningAnimation()));
        // 8 SFX objects per destroyed car (2 ExplosionFire + 6 rising ExplosionBalls) = 16 total
        CHECK(testMission.numSfxObjects() - initialSfxCount == 16);
    }

    misMgr.setMission(nullptr);
}




