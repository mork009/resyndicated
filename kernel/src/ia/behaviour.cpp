/*
 *  ReSyndicated - a modernized game engine and full map/mission editor for the
 *  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
 *  project, FreeSynd.
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2014, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "rs-kernel/ia/behaviour.h"

#include "rs-kernel/model/ped.h"
#include "rs-kernel/model/squad.h"
#include "rs-kernel/model/vehicle.h"
#include "rs-kernel/model/train.h"
#include "rs-kernel/model/shot.h"
#include "rs-kernel/mgr/missionmanager.h"
#include "rs-kernel/mgr/weaponmanager.h"
#include "rs-kernel/ia/actions.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include "rs-utils/io/file.h"

namespace rs_knl {
namespace {
/*!
 * Compute perception-scaled detection range:
 * range * (amount - dependency) / (100 - dependency).
 * Returns 0 when amount <= dependency (neutral or depleted perception).
 */
double calcScaledPerceptionRange(PedInstance *pPed, int maxRange) {
    if (!pPed || maxRange <= 0) {
        return 0.0;
    }
    int amt = pPed->perception().amount();
    int dep = pPed->perception().dependency();
    if (amt > dep && dep < 100) {
        double ratio = static_cast<double>(amt - dep) / static_cast<double>(100 - dep);
        return static_cast<double>(maxRange) * ratio;
    }
    return 0.0;
}

uint32_t computeTargetThreatScore(PedInstance *pCand) {
    if (!pCand) return UINT32_MAX;
    uint32_t wpnWeight = 0;
    for (size_t i = 0; i < pCand->numWeapons(); ++i) {
        WeaponInstance *pWpn = pCand->weapon(i);
        if (!pWpn || pWpn->ammoRemaining() <= 0) continue;
        switch (pWpn->getClass()->getType()) {
        case Weapon::Pistol:      wpnWeight += 1u; break;
        case Weapon::GaussGun:    wpnWeight += 0x3e8u; break;
        case Weapon::Shotgun:     wpnWeight += 7u; break;
        case Weapon::Uzi:         wpnWeight += 3u; break;
        case Weapon::Minigun:     wpnWeight += 0xeu; break;
        case Weapon::Laser:       wpnWeight += 0x70u; break;
        case Weapon::Flamer:      wpnWeight += 2u; break;
        case Weapon::LongRange:   wpnWeight += 5u; break;
        default: break;
        }
    }
    Mod *pChest = pCand->slot(Mod::MOD_CHEST);
    const uint32_t chestMult = pChest ? (static_cast<uint32_t>(pChest->getVersion()) + 2u) : 1u;
    uint32_t score = wpnWeight * chestMult;
    if (pCand->health() > 4) {
        score *= 2u;
    }
    return score;
}

void resetAgentIpaNeutral(PedInstance *pPed) {
    if (!pPed || pPed->type() != PedInstance::kPedTypeAgent) return;
    pPed->setIPAAmount(IPAStim::Adrenaline, 50);
    pPed->setIPAAmount(IPAStim::Intelligence, 50);
    pPed->setIPAAmount(IPAStim::Perception, 50);
}

/*!
 * Compute Adrenaline-scaled combat attention timer (ms) matching original State 0x22 -> 0x20
 * ([ebx+0x42] = scale_adrenaline(0x32)): 800ms base up to ~4200ms (clamped 800..4500ms).
 * Used exclusively by Police and Guards.
 */
int32_t calcCombatAttentionMs(PedInstance *pPed) {
    if (!pPed) {
        return 3000;
    }
    int amt = pPed->adrenaline().amount();
    int dep = pPed->adrenaline().dependency();
    double ratio = (amt > dep && dep < 100)
        ? static_cast<double>(amt - dep) / static_cast<double>(100 - dep)
        : 0.0;
    int32_t attMs = static_cast<int32_t>(std::round(800.0 + 3400.0 * ratio));
    return std::clamp<int32_t>(attMs, 800, 4500);
}

/*!
 * Check whether pPed is actively firing or within 2/3 weapon range with clear LOS and same-floor
 * elevation (dz < 256). Used by both Guard and Police combat attention leashes.
 */
bool isCloseCombatEngaged(Mission *pMission, PedInstance *pPed, PedInstance *pTarget, int &outDz) {
    if (!pPed || !pTarget) {
        outDz = 0;
        return false;
    }
    outDz = std::abs((pTarget->tileZ() * 128 + pTarget->offZ()) -
                     (pPed->tileZ() * 128 + pPed->offZ()));
    if (outDz >= 256) {
        return false;
    }
    if (pPed->isUsingWeapon()) {
        return true;
    }
    WeaponInstance *pWpn = pPed->selectedWeapon();
    if (!pWpn) {
        pWpn = pPed->getBestRankedWeaponWithAmmo();
    }
    int followRange = pWpn ? ((pPed->type() == PedInstance::kPedTypeAgent) ? (pWpn->range() / 3) * 2 : pPed->calcEffectiveWeaponRange(pWpn->range())) : 853;
    if (pPed->isCloseTo(pTarget, followRange)) {
        WorldPoint pedPosW(pPed->position());
        pedPosW.z += 64;
        WorldPoint tgtPosW(pTarget->position());
        tgtPosW.z += 64;
        if (pMission && pMission->checkBlockedByTile(pedPosW, &tgtPosW, false, followRange) == 1) {
            return true;
        }
    }
    return false;
}

/*!
 * Variable Police disengagement cooldown (ms) after an engaged target holsters their weapon.
 * Scales inversely with Adrenaline (matching DOS MAIN.EXE 0x311d8 / 0x30028 timer behavior)
 * plus per-encounter variation so cops may still pursue and shoot briefly before disengaging.
 */
int calcPoliceDisengageCooldownMs(PedInstance *pPed) {
    float adrMult = pPed ? pPed->adrenaline().getMultiplier() : 1.0f;
    int baseMs = static_cast<int>(std::round(2400.0f - (adrMult - 0.5f) * 700.0f));
    int jitterMs = (std::rand() % 901) - 450;
    return std::clamp(baseMs + jitterMs, 750, 2600);
}

bool isDirectionWalkable(Mission *pMission, const WorldPoint &pos, int dir) {
    if (!pMission || !pMission->mdpoints_) return true;
    int tx = pos.x / 256;
    int ty = pos.y / 256;
    int tz = pos.z / 128;
    if (tx < 0 || ty < 0 || tz < 0 || tx >= pMission->mmax_x_ || ty >= pMission->mmax_y_ || tz >= pMission->mmax_z_) {
        return false;
    }
    int idx = tx + ty * pMission->mmax_x_ + tz * pMission->mmax_m_xy;
    const FloodNode *fn = &pMission->mdpoints_[idx];
    if (fn->flags == kNonWalkable) {
        return false;
    }
    int d8 = ((dir + 16) & 0x00FF) / 32;
    static const uint8_t bitmasks[8] = {
        0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80
    };
    uint8_t mask = bitmasks[d8 % 8];
    bool currentTileAllows = (fn->dirsSame & mask) != 0 || (fn->dirsAbove & mask) != 0 || (fn->dirsBelow & mask) != 0;
    if (!currentTileAllows) {
        return false;
    }

    static const int dxTable[8] = { 0,  1, 1,  1,  0, -1, -1, -1 };
    static const int dyTable[8] = { 1,  1, 0, -1, -1, -1,  0,  1 };
    int ntx = tx + dxTable[d8 % 8];
    int nty = ty + dyTable[d8 % 8];
    if (ntx < 0 || nty < 0 || ntx >= pMission->mmax_x_ || nty >= pMission->mmax_y_) {
        return false;
    }
    int targetZ = tz;
    if ((fn->dirsAbove & mask) != 0 && tz + 1 < pMission->mmax_z_) {
        targetZ = tz + 1;
    } else if ((fn->dirsBelow & mask) != 0 && tz > 0) {
        targetZ = tz - 1;
    }
    int nidx = ntx + nty * pMission->mmax_x_ + targetZ * pMission->mmax_m_xy;
    if (pMission->mdpoints_[nidx].flags == kNonWalkable) {
        return false;
    }

    return true;
}

bool isHeadingTowardThreat(PedInstance *pPed, PedInstance *pThreat) {
    if (!pPed || !pThreat) {
        return false;
    }
    WorldPoint thisPos(pPed->position());
    WorldPoint threatPos(pThreat->position());
    int toThreatX = threatPos.x - thisPos.x;
    int toThreatY = threatPos.y - thisPos.y;
    int curDir = pPed->direction();
    double cvx = std::sin((curDir / 128.0) * rs_utl::kPI);
    double cvy = std::cos((curDir / 128.0) * rs_utl::kPI);
    return (cvx * toThreatX + cvy * toThreatY) > 0;
}

void startFleeFromThreat(PedInstance *pPed, Mission *pMission, PedInstance *pThreat, int distanceToRun) {
    if (!pPed || !pThreat) {
        return;
    }
    WorldPoint thisPos(pPed->position());
    WorldPoint threatPos(pThreat->position());
    if (!pMission) {
        pMission = (rs_knl::MissionManager::singletonPtr() ? g_missionCtrl.mission() : nullptr);
    }

    int toThreatX = threatPos.x - thisPos.x;
    int toThreatY = threatPos.y - thisPos.y;
    int awayDx = thisPos.x - threatPos.x;
    int awayDy = thisPos.y - threatPos.y;
    if (awayDx == 0 && awayDy == 0) {
        awayDx = (rand() % 3) - 1;
        awayDy = (rand() % 3) - 1;
    }

    int idealDir = 0;
    pPed->setDirection(awayDx, awayDy, &idealDir);

    static const int offsets[5] = { 0, 32, -32, 64, -64 };
    int chosenDir = -1;

    for (int i = 0; i < 5; ++i) {
        int candDir = (idealDir + offsets[i] + 256) & 0x00FF;
        double cvx = std::sin((candDir / 128.0) * rs_utl::kPI);
        double cvy = std::cos((candDir / 128.0) * rs_utl::kPI);
        double cDot = cvx * toThreatX + cvy * toThreatY;

        if (cDot <= 0 && isDirectionWalkable(pMission, thisPos, candDir)) {
            chosenDir = candDir;
            break;
        }
    }

    if (chosenDir != -1) {
        pPed->setDirection(chosenDir);

        if (pPed->altAction() == NULL) {
            WalkToDirectionAction *pAction = new WalkToDirectionAction();
            pAction->setMaxDistanceToWalk(distanceToRun);
            pAction->setWarnBehaviour(true);
            pPed->addToAltActions(pAction);
            pPed->addToAltActions(new ResetScriptedAction(Action::kActionDefault));
        }
        pPed->setCurrentActionWithSource(Action::kActionAlt);
    } else {
        // Blocked in all candidate directions away from the threat:
        // stop walking into the obstacle and cancel flee action.
        pPed->setDirection(idealDir);
        pPed->stop();
        pPed->cancelAltActions();
    }
}

void setupFollowAndShootAltActions(PedInstance *pPed, PedInstance *pTarget, bool includeWarnWait) {
    if (!pPed || !pTarget) {
        return;
    }
    if (pPed->altAction() == NULL) {
        if (includeWarnWait) {
            pPed->addToAltActions(new WaitBeforeShootingAction(pTarget));
        }
        pPed->addToAltActions(new FollowToShootAction(pTarget));
        pPed->addToAltActions(new FireWeaponAction(pTarget));
        pPed->addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    } else {
        MovementAction *pAction = pPed->altAction();
        while (pAction != NULL) {
            switch (pAction->type()) {
            case Action::kActTypeWaitShoot:
                static_cast<WaitBeforeShootingAction *>(pAction)->setTarget(pTarget);
                break;
            case Action::kActTypeFollowToShoot:
                static_cast<FollowToShootAction *>(pAction)->setTarget(pTarget);
                break;
            case Action::kActTypeFire:
                static_cast<FireWeaponAction *>(pAction)->setTarget(pTarget);
                break;
            default:
                break;
            }
            pAction = pAction->next();
        }
    }
    pPed->setCurrentActionWithSource(Action::kActionAlt);
}
} // namespace
//*************************************
// Constant definition
//*************************************
const int CommonAgentBehaviourComponent::kRegeratesHealthStep = 1;
const int PanicComponent::kScoutDistance = 1500;
const int PanicComponent::kDistanceToRun = 3000;
const double PersuadedBehaviourComponent::kMaxRangeForSearchingWeapon = 768.0;
const int PoliceBehaviourComponent::kPoliceScoutDistance = 1500;
const int PoliceBehaviourComponent::kPolicePendingTime = 1500;
const int PlayerHostileBehaviourComponent::kEnemyScoutDistance = 1500;

Behaviour::~Behaviour() {
    destroyComponents();
}

void Behaviour::destroyComponents() {
    while(compLst_.size() != 0) {
        BehaviourComponent *pComp = compLst_.front();
        compLst_.pop_front();
        delete pComp;
    }
}

void Behaviour::handleBehaviourEvent(BehaviourEventType evtType, void *pCtxt) {
    if (pThisPed_ && pThisPed_->inVehicle() != nullptr && evtType != kBehvEvtEjectedFromVehicle) {
        return;
    }
    for (std::list < BehaviourComponent * >::iterator it = compLst_.begin();
            it != compLst_.end(); it++) {
        BehaviourEvent event {pThisPed_, evtType, pCtxt};
        (*it)->handleBehaviourEvent(event);
    }
}

void Behaviour::addComponent(BehaviourComponent *pComp) {
    compLst_.push_back(pComp);
}

/*!
 * Destroy existing components and set given one as new one
 */
void Behaviour::replaceAllcomponentsBy(BehaviourComponent *pComp) {
    destroyComponents();
    addComponent(pComp);
}

bool Behaviour::isInPanic() const {
    for (auto* comp : compLst_) {
        if (PanicComponent* pComp = dynamic_cast<PanicComponent*>(comp)) {
            if (pComp->isInPanic()) {
                return true;
            }
        } else if (CriminalBehaviourComponent* pCrim = dynamic_cast<CriminalBehaviourComponent*>(comp)) {
            if (pCrim->isInPanic()) {
                return true;
            }
        }
    }
    return false;
}

bool Behaviour::hasHostileEngaged() const {
    for (auto* comp : compLst_) {
        PlayerHostileBehaviourComponent* pHost = dynamic_cast<PlayerHostileBehaviourComponent*>(comp);
        if (pHost && pHost->status() == PlayerHostileBehaviourComponent::kHostileStatusFollowAndShoot) {
            return true;
        }
    }
    return false;
}

void Behaviour::engageHostileTarget(PedInstance *pTarget) {
    for (auto* comp : compLst_) {
        PlayerHostileBehaviourComponent* pHost = dynamic_cast<PlayerHostileBehaviourComponent*>(comp);
        if (pHost && pTarget) {
            pHost->followAndShootTarget(pThisPed_, pTarget);
        }
    }
}

/*!
 * Run the execute method  of each component listed in the behaviour.
 * Component must be enabled.
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 */
void Behaviour::execute(uint32_t elapsed, Mission *pMission) {
    if (pThisPed_->isDead() || !pThisPed_->isAlive() || pThisPed_->isDying() || pThisPed_->isState(kPedActionStateHit)) {
        return;
    }
    const bool inVehicle = (pThisPed_->inVehicle() != nullptr);

    for (std::list < BehaviourComponent * >::iterator it = compLst_.begin();
            it != compLst_.end(); it++) {
        BehaviourComponent *pComp = *it;
        if (pComp->isEnabled()) {
            // While inside a vehicle, only enemy tactic components execute (for drive/board/exit steps)
            if (inVehicle && (pThisPed_->isOurAgent() || dynamic_cast<PlayerHostileBehaviourComponent *>(pComp) == nullptr)) {
                if (pThisPed_->isOurAgent()) {
                    if (auto *pCommon = dynamic_cast<CommonAgentBehaviourComponent *>(pComp)) {
                        pCommon->clearAutonomousCombat(pThisPed_);
                    }
                }
                continue;
            }
            Behaviour::BehaviourParam param {elapsed, pMission, pThisPed_};
            pComp->execute(param);
        }
    }
}

CommonAgentBehaviourComponent::CommonAgentBehaviourComponent(PedInstance *pPed):
        BehaviourComponent(),
        healthTimer_(pPed->getHealthRegenerationPeriod()),
        pAutoTarget_(nullptr),
        reactionDelayRemaining_(0),
        inCombatEngaged_(false) {
    doRegenerates_ = false;
}

/*!
 *
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The owner of the behaviour
 */
void CommonAgentBehaviourComponent::clearAutonomousCombat(PedInstance *pPed) {
    if (pAutoTarget_ != nullptr && pPed) {
        pPed->stopShooting();
    }
    pAutoTarget_ = nullptr;
    reactionDelayRemaining_ = 0;
    inCombatEngaged_ = false;
}

void CommonAgentBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    if (!param.pPed || !param.pPed->isAlive() || param.pPed->isDead() || param.pPed->isDying()) {
        pAutoTarget_ = nullptr;
        reactionDelayRemaining_ = 0;
        inCombatEngaged_ = false;
        return;
    }

    // 1. Health Regeneration (Chest V1/V2/V3 fixed period above threshold; 800ms when Adrenaline < 4%)
    uint16_t period = param.pPed->getHealthRegenerationPeriod();
    if (period > 0) {
        if (!doRegenerates_ && param.pPed->health() < param.pPed->maxHealth()) {
            doRegenerates_ = true;
        }
        if (doRegenerates_) {
            // In original DOS Syndicate (0x2fae7..0x2fb65), when Adrenaline < 10/255 (< 4%),
            // the regeneration tick counter wraps mod 8, healing all Chest tiers (V1-V3) at 800ms.
            // Above that threshold, each Chest tier heals at its fixed period independent of Adrenaline.
            uint16_t effectivePeriod = (param.pPed->adrenaline().amount() < 4) ? 800 : period;
            healthTimer_.setMax(effectivePeriod);
            if (healthTimer_.update(param.elapsed)) {
                if (param.pPed->increaseHealth(kRegeratesHealthStep)) {
                    doRegenerates_ = false;
                }
            }
        }
    } else {
        doRegenerates_ = false;
    }

    // While inside a vehicle, autonomous on-foot combat is suspended
    if (param.pPed->isInVehicle()) {
        clearAutonomousCombat(param.pPed);
        return;
    }

    // 2. Intelligence: Tactical Autonomy (Only active when Intelligence > 55%)
    uint8_t inteliAmount = param.pPed->intelligence().amount();
    if (inteliAmount <= 55 || param.pPed->isCloneShieldActivated()) {
        // Intelligence <= 55%: No autonomous reaction / pure player manual control
        if (pAutoTarget_ != nullptr) {
            param.pPed->stopShooting();
            pAutoTarget_ = nullptr;
        }
        reactionDelayRemaining_ = 0;
        inCombatEngaged_ = false;
        return;
    }

    if (!param.pMission) {
        return;
    }

    // Check currently active autonomous shooting target
    if (pAutoTarget_ != nullptr) {
        bool targetDead = (!pAutoTarget_->isAlive() || pAutoTarget_->isDead() || pAutoTarget_->isDying());
        bool targetRecoiling = pAutoTarget_->isState(kPedActionStateHit);
        bool outOfReach = false;
        WeaponInstance *curWpn = param.pPed->selectedWeapon();
        if (curWpn) {
            double dist = param.pPed->distanceToPosition(pAutoTarget_->position());
            if (dist > static_cast<double>(curWpn->range())) {
                outOfReach = true;
            }
        } else {
            outOfReach = true;
        }

        if (targetDead || targetRecoiling || outOfReach) {
            // Target is dead, dying, recoiling from a hit, or out of reach:
            // Stop firing at this target immediately!
            param.pPed->stopShooting();
            pAutoTarget_ = nullptr;
        } else if (param.pPed->isUsingWeapon()) {
            // Target is alive, within reach, and NOT recoiling: continue aiming and firing
            WorldPoint curTargetLocW;
            curTargetLocW.convertFromTilePoint(pAutoTarget_->position());
            curTargetLocW.z += pAutoTarget_->sizeZ() >> 1;
            param.pPed->updateShootingTarget(curTargetLocW);
        }
    }

    // Threat Scanning:
    // Only detect actual hostile threats (enemy agents or NPCs with active weapons unholstered).
    struct ThreatInfo {
        double dist;
        PedInstance *pPed;
    };
    std::vector<ThreatInfo> threats;
    double threatRange = 1600.0 * static_cast<double>(param.pPed->perception().getMultiplier());

    for (size_t i = 0; i < param.pMission->numPeds(); ++i) {
        PedInstance *pOther = param.pMission->ped(i);
        if (!pOther || !pOther->isAlive() || pOther->isDead() || pOther->isDying() || pOther == param.pPed) {
            continue;
        }
        if (param.pPed->isFriendWith(pOther) || param.pPed->isFriendlyFireProtected(pOther)) {
            continue;
        }

        bool isHostile = false;
        bool otherDisguised = pOther->isCloneShieldActivated() && param.pPed->type() != PedInstance::kPedTypeAgent;
        if (pOther->type() == PedInstance::kPedTypeAgent && !otherDisguised) {
            // Rival syndicate agents are always active threats
            isHostile = true;
        } else if (pOther->isAnyWeaponSelected() && pOther->selectedWeapon()->canShoot()) {
            // Police, guards, criminals or other peds with an unholstered active weapon ready to fire
            isHostile = true;
        }

        if (!isHostile) {
            continue;
        }

        double dist = param.pPed->distanceToPosition(pOther->position());
        if (dist <= threatRange) {
            threats.push_back({dist, pOther});
        }
    }

    // Auto-Wield: Draw a loaded shooting weapon only when empty-handed or holding an empty gun;
    // never swap away from an intentionally equipped non-shooting tool (e.g., Persuadertron, Energy Shield)
    if (!threats.empty()) {
        WeaponInstance *curWpn = param.pPed->selectedWeapon();
        bool needsWield = (curWpn == nullptr ||
            (curWpn->canShoot() && curWpn->usesAmmo() && curWpn->ammoRemaining() <= 0));
        if (needsWield) {
            WeaponInstance *bestWpn = param.pPed->getBestDamagingWeaponWithAmmo();
            if (bestWpn && bestWpn != curWpn) {
                param.pPed->selectWeapon(bestWpn);
            }
        }
    }

    // Auto-Defense Firing (Intelligence > 55%)
    WeaponInstance *wpn = param.pPed->selectedWeapon();
    if (wpn && wpn->canShoot() && wpn->ammoRemaining() > 0 && param.pPed->canAddUseWeaponAction()) {
        struct ReachableThreat {
            double dist;
            bool isRecoiling;
            PedInstance *pPed;
            WorldPoint targetLocW;
        };
        std::vector<ReachableThreat> reachableThreats;

        WorldPoint originLocW;
        originLocW.convertFromTilePoint(param.pPed->position());
        originLocW.z += param.pPed->sizeZ() >> 1;

        Mission::BlockerCriteria crits;
        crits.setBlocker = true;
        crits.maxr = wpn->range();
        crits.pOrigin = param.pPed;

        for (auto &t : threats) {
            if (t.dist > static_cast<double>(wpn->range())) {
                continue;
            }
            WorldPoint targetLocW;
            targetLocW.convertFromTilePoint(t.pPed->position());
            targetLocW.z += t.pPed->sizeZ() >> 1;

            if (param.pMission->map() != nullptr) {
                ShootableMapObject *pTargetHit = nullptr;
                WorldPoint impactPosW = targetLocW;
                param.pMission->checkIfBlockersInShootingLine(originLocW, crits, &pTargetHit, &impactPosW);

                if (pTargetHit == t.pPed || (pTargetHit == nullptr && param.pPed->distanceToPosition(impactPosW) >= t.dist - 64.0)) {
                    bool recoiling = t.pPed->isState(kPedActionStateHit);
                    reachableThreats.push_back({t.dist, recoiling, t.pPed, targetLocW});
                }
            } else {
                bool recoiling = t.pPed->isState(kPedActionStateHit);
                reachableThreats.push_back({t.dist, recoiling, t.pPed, targetLocW});
            }
        }

        if (!reachableThreats.empty()) {
            // Find closest non-recoiling threat
            ReachableThreat *pChosen = nullptr;
            double bestDist = 1e9;
            for (auto &rt : reachableThreats) {
                if (!rt.isRecoiling && rt.dist < bestDist) {
                    bestDist = rt.dist;
                    pChosen = &rt;
                }
            }

            if (pChosen != nullptr) {
                PedInstance *chosenTarget = pChosen->pPed;
                WorldPoint chosenTargetLocW = pChosen->targetLocW;

                if (!inCombatEngaged_) {
                    // Initial entry into combat: calculate reaction delay
                    // At 60% Intelligence: 3000ms delay; at 100% Intelligence: 0ms delay
                    double factor = (100.0 - static_cast<double>(inteliAmount)) / 40.0;
                    if (factor < 0.0) factor = 0.0;
                    if (factor > 1.0) factor = 1.0;
                    double baseDelay = 3000.0 * factor;
                    double brainFactor = 1.0;
                    Mod *pBrainMod = param.pPed->slot(Mod::MOD_BRAIN);
                    if (pBrainMod) {
                        brainFactor = 1.0 - 0.10 * (pBrainMod->getVersion() + 1);
                        if (brainFactor < 0.3) brainFactor = 0.3;
                    }
                    reactionDelayRemaining_ = static_cast<int>(baseDelay * brainFactor);
                    inCombatEngaged_ = true;
                }

                if (param.pPed->canAddUseWeaponAction()) {
                    if (reactionDelayRemaining_ > 0) {
                        // Face the target while reacting / acquiring
                        param.pPed->setDirectionTowardPosition(chosenTargetLocW);
                        reactionDelayRemaining_ -= static_cast<int>(param.elapsed);
                    } else {
                        // Instant fire / immediate switch to non-recoiling target
                        pAutoTarget_ = chosenTarget;
                        param.pPed->addActionShootAt(chosenTargetLocW);
                    }
                } else {
                    // While reloading weapon, face the chosen target
                    param.pPed->setDirectionTowardPosition(chosenTargetLocW);
                }
            } else {
                // All reachable threats are currently recoiling: hold fire and face closest threat
                std::sort(reachableThreats.begin(), reachableThreats.end(),
                          [](const ReachableThreat &a, const ReachableThreat &b) {
                              return a.dist < b.dist;
                          });
                param.pPed->setDirectionTowardPosition(reachableThreats.front().targetLocW);
                if (pAutoTarget_ != nullptr) {
                    param.pPed->stopShooting();
                    pAutoTarget_ = nullptr;
                }
            }
        } else {
            // No reachable threats: make sure shooting is stopped and combat disengages
            if (pAutoTarget_ != nullptr) {
                param.pPed->stopShooting();
                pAutoTarget_ = nullptr;
            }
            reactionDelayRemaining_ = 0;
            inCombatEngaged_ = false;
        }
    }

    // Weapon Cycling on Ammo Depletion (shooting weapons that consume ammo only)
    if (param.pPed->isAnyWeaponSelected() &&
        param.pPed->selectedWeapon()->canShoot() &&
        param.pPed->selectedWeapon()->usesAmmo() &&
        param.pPed->selectedWeapon()->ammoRemaining() == 0) {
        if (pAutoTarget_ != nullptr) {
            param.pPed->stopShooting();
            pAutoTarget_ = nullptr;
        }
        WeaponInstance *nextWpn = param.pPed->getBestDamagingWeaponWithAmmo();
        if (nextWpn) {
            param.pPed->selectWeapon(nextWpn);
        } else {
            param.pPed->deselectWeapon();
        }
    }
}

void CommonAgentBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    switch(event.evtType) {
    case Behaviour::kBehvEvtHit:
        if (event.pPed->hasMinimumVersionOfMod(Mod::MOD_CHEST, Mod::MOD_V1)) {
            doRegenerates_ = true;
        }
        break;
    default:
        break;
    }
}

PersuaderBehaviourComponent::PersuaderBehaviourComponent():
        BehaviourComponent() {
    doUsePersuadotron_ = false;
    persuadotronRange_ = g_weaponMgr.getWeapon(Weapon::Persuadatron)->range();
}

void PersuaderBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    // Check if Agent has selected his Persuadotron
    if (doUsePersuadotron_) {
        int range = persuadotronRange_;
        Mod *pBrainMod = param.pPed->slot(Mod::MOD_BRAIN);
        if (pBrainMod) {
            double brainMult = 1.0 + 0.5 * (pBrainMod->getVersion() + 1);
            range = static_cast<int>(persuadotronRange_ * brainMult);
        }
        // iterate through all peds except our agents
        for (size_t i = param.pMission->getSquad()->size(); i < param.pMission->numPeds(); i++) {
            PedInstance *pOtherPed = param.pMission->ped(i);
            if (param.pPed->canPersuade(pOtherPed, range)) {
                DamageToInflict dmg;
                dmg.dtype = kDmgTypePersuasion;
                dmg.d_owner = param.pPed;
                pOtherPed->insertHitAction(dmg);
            }
        }
    }
}

void PersuaderBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    switch(event.evtType) {
    case Behaviour::kBehvEvtPersuadotronActivated:
        doUsePersuadotron_ = true;
        break;
    case Behaviour::kBehvEvtPersuadotronDeactivated:
        doUsePersuadotron_ = false;
        break;
    default:
        break;
    }
}

PersuadedBehaviourComponent::PersuadedBehaviourComponent():
        BehaviourComponent(), checkWeaponTimer_(500) {
    status_ = kPersuadStatusWaitForHitAction;
}

void PersuadedBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    if (status_ == kPersuadStatusWaitForHitAction) {
        if (param.pPed->currentAction() == nullptr) {
            status_ = kPersuadStatusInitializing;
        }
    }

    if (status_ == kPersuadStatusInitializing ||
        (status_ == kPersuadStatusFollow && param.pPed->currentAction() == nullptr)) {
        param.pPed->destroyAllActions(true);
        // set follow owner as new default action
        FollowAction *pAction = new FollowAction(param.pPed->owner());
        param.pPed->addToDefaultActions(pAction);
        param.pPed->addToDefaultActions(new ResetScriptedAction(Action::kActionDefault));
        param.pPed->addMovementAction(pAction, false);
        status_ = kPersuadStatusFollow;
    }

    // Check if ped needs a weapon:
    // 1) Not wielding a weapon (selectedWeapon is null or has no shooting weapon with ammo)
    // 2) Selected weapon has 0 ammo or cannot shoot
    bool needsWeapon = false;
    bool ownerArmed = (param.pPed->owner() && param.pPed->owner()->isAlive() && param.pPed->owner()->isArmed());

    if (param.pPed->selectedWeapon() == nullptr) {
        bool hasWeaponWithAmmo = false;
        for (size_t i = 0; i < param.pPed->numWeapons(); ++i) {
            WeaponInstance *wi = param.pPed->weapon(i);
            if (wi && wi->canShoot() && wi->ammoRemaining() > 0) {
                hasWeaponWithAmmo = true;
                break;
            }
        }
        if (!hasWeaponWithAmmo) {
            needsWeapon = true;
        } else if (ownerArmed) {
            param.pPed->selectShootingWeaponWithAmmo();
        }
    } else if (param.pPed->selectedWeapon()->ammoRemaining() == 0 || !param.pPed->selectedWeapon()->canShoot()) {
        needsWeapon = true;
    } else if (!ownerArmed) {
        param.pPed->deselectWeapon();
    }

    if (status_ == kPersuadStatusTakeWeapon) {
        if (param.pPed->currentAction() == nullptr) {
            status_ = kPersuadStatusFollow;
        }
    }

    if (needsWeapon && (status_ == kPersuadStatusFollow || status_ == kPersuadStatusLookForWeapon)) {
        if (checkWeaponTimer_.update(param.elapsed)) {
            WeaponInstance *pWeapon = findWeaponWithAmmo(param.pMission, param.pPed);
            if (pWeapon) {
                // If holding an empty weapon, drop it
                if (param.pPed->selectedWeapon() != nullptr && param.pPed->selectedWeapon()->ammoRemaining() == 0) {
                    param.pPed->dropWeapon(0);
                }

                // a weapon is found
                // initiate alternative actions : go to weapon and take it
                status_ = kPersuadStatusTakeWeapon;
                param.pPed->destroyAltActions();
                MovementAction *pActions = param.pPed->createActionPickup(pWeapon);
                // set a warning after picking up weapon so we know we can select it
                pActions->next()->setWarnBehaviour(true);
                // add a reset action to automatically go back to follow owner after picking up weapon
                pActions->next()->link(
                    new ResetScriptedAction(Action::kActionDefault));
                param.pPed->addToAltActions(pActions);
                // execute alternative actions
                param.pPed->setCurrentActionWithSource(Action::kActionAlt);
            }
        }
    }
}

void PersuadedBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (event.evtType == Behaviour::kBehvEvtWeaponOut) {
        PedInstance *pPedSource = static_cast<PedInstance *> (event.pCtxt);
        if (pPedSource == event.pPed->owner()) {
            // the ped who is armed is our owner so select weapon or look for one
            event.pPed->selectShootingWeaponWithAmmo();
            if (!event.pPed->isArmed()) {
                // ped has no weapon -> start looking for some
                status_ = kPersuadStatusLookForWeapon;
            }
        }
    } else if (event.evtType == Behaviour::kBehvEvtWeaponCleared) {
        PedInstance *pPedSource = static_cast<PedInstance *> (event.pCtxt);
        if (pPedSource == event.pPed->owner()) {
            // the ped who cleared his weapon is our owner so deselect weapon or
            // stop searching for one
            event.pPed->deselectWeapon();
            if (status_ == kPersuadStatusLookForWeapon) {
                status_ = kPersuadStatusFollow;
            }
        }
    } else if (event.evtType == Behaviour::kBehvEvtActionEnded) {
        if (status_ == kPersuadStatusWaitForHitAction) {
            status_ = kPersuadStatusInitializing;
        } else {
            Action::ActionType *pType = static_cast<Action::ActionType *> (event.pCtxt);
            if (*pType == Action::kActTypePickUp) {
                if (event.pPed->owner() && event.pPed->owner()->isAlive() && event.pPed->owner()->isArmed()) {
                    event.pPed->selectShootingWeaponWithAmmo();
                }
                // weapon found so back to normal
                status_ = kPersuadStatusFollow;
            } else if (*pType == Action::kActTypeDrop) {
                // weapon dropped so look for another
                status_ = kPersuadStatusLookForWeapon;
            }
        }
    } else if (event.evtType == Behaviour::kBehvEvtEnterVehicle) {
        Vehicle *pVehicle = static_cast<Vehicle *> (event.pCtxt);
        MovementAction *pAction =
                event.pPed->createActionEnterVehicle(pVehicle);
        event.pPed->addMovementAction(pAction, false);
        status_ = kPersuadStatusFollow;
    }
}

/*!
 * Look for weapon on the ground with ammo within 3 tiles (768 units).
 * The closest weapon within range will be returned.
 * \param pMission Mission data
 * \param pPed The ped searching for the weapon
 * \return NULL if no weapon is found.
 */
WeaponInstance * PersuadedBehaviourComponent::findWeaponWithAmmo(Mission *pMission, PedInstance *pPed) {
    if (!pMission || !pPed) return nullptr;

    WeaponInstance *pWeaponFound = nullptr;
    double currentDistance = kMaxRangeForSearchingWeapon;

    size_t numweapons = pMission->numWeaponsOnGround();
    for (size_t i = 0; i < numweapons; ++i) {
        WeaponInstance *w = pMission->weaponOnGround(i);
        if (w && !w->hasOwner() && !w->isDead() && w->canShoot() && w->ammoRemaining() > 0) {
            // Check vertical tile difference (within 1 z-level)
            if (std::abs(pPed->position().tz - w->position().tz) <= 1) {
                double dist = pPed->distanceToPosition(WorldPoint(w->position()));
                if (dist <= kMaxRangeForSearchingWeapon && dist < currentDistance) {
                    pWeaponFound = w;
                    currentDistance = dist;
                }
            }
        }
    }
    return pWeaponFound;
}

void PersuadedBehaviourComponent::changeTargetWeaponInAltActions(WeaponInstance *pWeapon, PedInstance *pPed) {
    MovementAction *pAction = pPed->altAction();
    while (pAction != NULL) {
        if (pAction->type() == Action::kActTypeWalk) {
            WalkAction *pWalk = static_cast<WalkAction *> (pAction);
            pWalk->setDestination(pWeapon);
        } else if (pAction->type() == Action::kActTypePickUp) {
            PickupWeaponAction *pWalk = static_cast<PickupWeaponAction *> (pAction);
            pWalk->setWeapon(pWeapon);
        }
        pAction = pAction->next();
    }
}

PanicComponent::PanicComponent():
        BehaviourComponent(), scoutTimer_(500) {
    backFromPanic_ = false;
    status_ = kPanicStatusCalm;
    // this component will be activated by event to
    // lower CPU consumption
    setEnabled(false);
}

void PanicComponent::calmDown(PedInstance *pPed) {
    status_ = kPanicStatusCalm;
    pArmedPed_ = nullptr;
    backFromPanic_ = true;
    scoutTimer_.setToMax();

    if (pPed) {
        pPed->cancelAltActions();
    }
}

void PanicComponent::execute(const Behaviour::BehaviourParam &param) {
    if (param.pPed->isImmunedToPanic()) {
        if (status_ == kPanicStatusInPanic) {
            calmDown(param.pPed);
        }
        return;
    }

    if (scoutTimer_.update(param.elapsed)) {
        PedInstance *pArmed = findNearbyArmedPed(param.pMission, param.pPed);
        if (!pArmed && status_ == kPanicStatusInPanic && pArmedPed_ != nullptr &&
            pArmedPed_->isAlive() && !pArmedPed_->isDead() && !pArmedPed_->isDying() &&
            pArmedPed_->isArmed()) {
            // Match original 0x33703: active-perception civilians calm down once beyond their
            // perception sight range; neutral-perception civilians panicked via direct hit/ejection
            // still flee to kDistanceToRun so they escape the attack.
            int perceptionRange = static_cast<int>(std::round(calcScaledPerceptionRange(param.pPed, 2560)));
            int calmDist = (perceptionRange > 0) ? perceptionRange : kDistanceToRun;
            if (param.pPed->isCloseTo(pArmedPed_, calmDist)) {
                pArmed = pArmedPed_;
            }
        }
        if (pArmed) {
            pArmedPed_ = pArmed;
            if (status_ == kPanicStatusCalm || param.pPed->altAction() == NULL ||
                isHeadingTowardThreat(param.pPed, pArmedPed_)) {
                runAway(param.pPed, param.pMission);
                status_ = kPanicStatusInPanic;
            }
        } else if (status_ == kPanicStatusInPanic) {
            // Threat is dead, holstered, or beyond flee distance: calm down
            calmDown(param.pPed);
        }
    }
}

void PanicComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (event.pPed->isImmunedToPanic()) {
        return;
    }

    switch(event.evtType) {
    case Behaviour::kBehvEvtHit:
        if (!isEnabled()) {
            setEnabled(true);
        }
        {
            Mission *pMission = (rs_knl::MissionManager::singletonPtr() ? g_missionCtrl.mission() : nullptr);
            if (pMission) {
                pArmedPed_ = findNearbyArmedPed(pMission, event.pPed);
                if (!pArmedPed_ && event.pCtxt != nullptr) {
                    const DamageToInflict *pDmg = static_cast<const DamageToInflict *>(event.pCtxt);
                    PedInstance *pAttacker = pDmg->d_owner ? dynamic_cast<PedInstance *>(pDmg->d_owner) : nullptr;
                    if (pAttacker && pAttacker != event.pPed && pAttacker->isAlive() && !pAttacker->isDead() && !pAttacker->isDying()) {
                        pArmedPed_ = pAttacker;
                    }
                }
                if (pArmedPed_) {
                    runAway(event.pPed, pMission);
                    status_ = kPanicStatusInPanic;
                }
            }
        }
        break;
    case Behaviour::kBehvEvtWeaponOut:
        // Someone has shown a gun, so activate panic behaviour for peds
        if (!isEnabled()) {
            setEnabled(true);
            status_ = kPanicStatusCalm;
        }
        break;
    case Behaviour::kBehvEvtWeaponCleared:
        {
            Mission *pMission = (rs_knl::MissionManager::singletonPtr() ? g_missionCtrl.mission() : nullptr);
            if (!pMission || pMission->numArmedPeds() == 0) {
                calmDown(event.pPed);
                setEnabled(false);
            }
        }
        break;
    case Behaviour::kBehvEvtActionEnded:
        {
            Mission *pMission = (rs_knl::MissionManager::singletonPtr() ? g_missionCtrl.mission() : nullptr);
            if (pMission) {
                pArmedPed_ = findNearbyArmedPed(pMission, event.pPed);
            } else {
                pArmedPed_ = nullptr;
            }
            if (pArmedPed_) {
                runAway(event.pPed, pMission);
                status_ = kPanicStatusInPanic;
            } else {
                calmDown(event.pPed);
            }
        }
        break;
    default:
        break;
    }
}

/*!
 * Return the closest armed ped that is close to the given ped.
 * \param pMission
 * \param pPed
 * \return NULL if no ped is found
 */
PedInstance * PanicComponent::findNearbyArmedPed(Mission *pMission, PedInstance *pPed) {
    if (!pMission) {
        return NULL;
    }
    PedInstance *pClosest = NULL;
    double closestDist = 0;

    int scoutRange = static_cast<int>(std::round(calcScaledPerceptionRange(pPed, 2560)));
    if (scoutRange <= 0) {
        return NULL;
    }
    for (size_t i = 0; i < pMission->numArmedPeds(); i++) {
        PedInstance *pOtherPed = pMission->armedPedAtIndex(i);
        if (pOtherPed && pOtherPed->isAlive() && !pOtherPed->isDead() && !pOtherPed->isDying()
            && pPed != pOtherPed && pPed->isCloseTo(pOtherPed, scoutRange)) {
            double dist = pPed->distanceToPosition(pOtherPed->position());
            if (pClosest == NULL || dist < closestDist) {
                pClosest = pOtherPed;
                closestDist = dist;
            }
        }
    }
    return pClosest;
}

/*!
 * Makes the ped run in the opposite way of the armed ped.
 * \param pPed The panicking ped
 * \param pMission Active mission
 */
void  PanicComponent::runAway(PedInstance *pPed, Mission *pMission) {
    int perceptionRange = static_cast<int>(std::round(calcScaledPerceptionRange(pPed, 2560)));
    int runDist = (perceptionRange > 0) ? perceptionRange : kDistanceToRun;
    startFleeFromThreat(pPed, pMission, pArmedPed_, runDist);
}

CriminalBehaviourComponent::CriminalBehaviourComponent():
        BehaviourComponent(), status_(kCrimStatusDefault), scoutTimer_(500), pTarget_(nullptr) {
}

void CriminalBehaviourComponent::calmDown(PedInstance *pPed) {
    status_ = kCrimStatusDefault;
    pTarget_ = nullptr;
    scoutTimer_.setToMax();

    if (pPed) {
        pPed->stopShooting();
        pPed->clearDestination();
        pPed->deselectWeapon();
        pPed->cancelAltActions();
        if (!pPed->isCurrentActionFromSource(Action::kActionDefault)) {
            pPed->setCurrentActionWithSource(Action::kActionDefault);
        }
    }
}

void CriminalBehaviourComponent::engageAttacker(PedInstance *pPed, PedInstance *pAttacker, Mission *pMission) {
    if (!pPed || !pAttacker) {
        return;
    }
    pTarget_ = pAttacker;

    WeaponInstance *pBestWpn = pPed->getBestRankedWeaponWithAmmo();
    if (pBestWpn != nullptr) {
        if (!pPed->selectedWeapon() || !pPed->selectedWeapon()->canShoot() ||
            pPed->selectedWeapon()->ammoRemaining() == 0) {
            pPed->deselectWeapon();
            pPed->selectShootingWeaponWithAmmo();
        }
        status_ = kCrimStatusRetaliate;
        setupFollowAndShootAltActions(pPed, pAttacker, true);
    } else {
        pPed->stopShooting();
        pPed->deselectWeapon();
        status_ = kCrimStatusFlee;
        scoutTimer_.setToMax();
        startFleeFromThreat(pPed, pMission, pAttacker, PanicComponent::kDistanceToRun);
    }
}

void CriminalBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    if (!param.pPed || param.pPed->isPersuaded()) {
        return;
    }

    if (status_ == kCrimStatusRetaliate) {
        if (!pTarget_ || !pTarget_->isAlive() || pTarget_->isDead() || pTarget_->isDying() ||
            !param.pPed->isCloseTo(pTarget_, 3200)) {
            calmDown(param.pPed);
            return;
        }
        if (!param.pPed->selectedWeapon() || !param.pPed->selectedWeapon()->canShoot() ||
            param.pPed->selectedWeapon()->ammoRemaining() == 0) {
            param.pPed->selectShootingWeaponWithAmmo();
            if (!param.pPed->isArmed()) {
                // Out of usable shooting ammo: drop into flee if threat is still nearby.
                param.pPed->stopShooting();
                param.pPed->deselectWeapon();
                param.pPed->cancelAltActions();
                status_ = kCrimStatusFlee;
                scoutTimer_.setToMax();
                startFleeFromThreat(param.pPed, param.pMission, pTarget_, PanicComponent::kDistanceToRun);
            }
        }
    } else if (status_ == kCrimStatusFlee) {
        if (scoutTimer_.update(param.elapsed)) {
            if (!pTarget_ || !pTarget_->isAlive() || pTarget_->isDead() || pTarget_->isDying() ||
                !param.pPed->isCloseTo(pTarget_, PanicComponent::kDistanceToRun)) {
                calmDown(param.pPed);
                return;
            }
            if (param.pPed->altAction() == nullptr || isHeadingTowardThreat(param.pPed, pTarget_)) {
                startFleeFromThreat(param.pPed, param.pMission, pTarget_, PanicComponent::kDistanceToRun);
            }
        }
    }
}

void CriminalBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (!event.pPed || event.pPed->isPersuaded()) {
        return;
    }

    Mission *pMission = (rs_knl::MissionManager::singletonPtr() ? g_missionCtrl.mission() : nullptr);

    switch (event.evtType) {
    case Behaviour::kBehvEvtHit:
        {
            const DamageToInflict *pDmg = static_cast<const DamageToInflict *>(event.pCtxt);
            PedInstance *pAttacker = (pDmg && pDmg->d_owner) ? dynamic_cast<PedInstance *>(pDmg->d_owner) : nullptr;
            if (pAttacker && pAttacker != event.pPed && pAttacker->isAlive() &&
                !pAttacker->isDead() && !pAttacker->isDying()) {
                engageAttacker(event.pPed, pAttacker, pMission);
            }
        }
        break;
    case Behaviour::kBehvEvtActionEnded:
        if (status_ == kCrimStatusFlee) {
            if (pTarget_ && pTarget_->isAlive() && !pTarget_->isDead() && !pTarget_->isDying() &&
                event.pPed->isCloseTo(pTarget_, PanicComponent::kDistanceToRun)) {
                startFleeFromThreat(event.pPed, pMission, pTarget_, PanicComponent::kDistanceToRun);
            } else {
                calmDown(event.pPed);
            }
        }
        break;
    default:
        break;
    }
}

PoliceBehaviourComponent::PoliceBehaviourComponent():
        BehaviourComponent(), scoutTimer_(200), disengageActive_(false), disengageRemainingMs_(0), combatAttentionMs_(0) {
    status_ = kPoliceStatusDefault;
    pTarget_ = NULL;
}

void PoliceBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    if ((status_ == kPoliceStatusAlert || (status_ == kPoliceStatusDefault && param.pMission && param.pMission->numArmedPeds() != 0)) && scoutTimer_.update(param.elapsed)) {
        findAndEngageNewTarget(param.pMission, param.pPed);
    } else if (status_ == kPoliceStatusFollowAndShootTarget && (pTarget_ == nullptr || pTarget_->isDead() || pTarget_->isDying())) {
        disengageActive_ = false;
        disengageRemainingMs_ = 0;
        combatAttentionMs_ = 0;
        status_ = kPoliceStatusPendingEndFollow;
        pTarget_ = nullptr;
        param.pPed->stopShooting();
        param.pPed->clearDestination();
        WaitAction *pWait = new WaitAction(WaitAction::kWaitWeapon, kPolicePendingTime);
        pWait->setWarnBehaviour(true);
        param.pPed->addMovementAction(pWait, false);
    } else if (status_ == kPoliceStatusFollowAndShootTarget) {
        if (disengageActive_) {
            if (pTarget_->selectedWeapon() != nullptr && pTarget_->selectedWeapon()->canShoot()) {
                // Target re-armed before cooldown finished: stay engaged
                disengageActive_ = false;
                disengageRemainingMs_ = 0;
            } else {
                disengageRemainingMs_ -= static_cast<int>(param.elapsed);
                if (disengageRemainingMs_ <= 0) {
                    disengageActive_ = false;
                    disengageRemainingMs_ = 0;
                    combatAttentionMs_ = 0;
                    status_ = kPoliceStatusPendingEndFollow;
                    pTarget_ = nullptr;
                    param.pPed->stopShooting();
                    param.pPed->clearDestination();
                    WaitAction *pWait = new WaitAction(WaitAction::kWaitWeapon, kPolicePendingTime);
                    pWait->setWarnBehaviour(true);
                    param.pPed->addMovementAction(pWait, false);
                    return;
                }
            }
        }

        int dz = 0;
        if (isCloseCombatEngaged(param.pMission, param.pPed, pTarget_, dz)) {
            combatAttentionMs_ = calcCombatAttentionMs(param.pPed);
        } else if (dz >= 256) {
            combatAttentionMs_ = 0;
        } else if (!(param.pPed->currentAction() && param.pPed->currentAction()->type() == Action::kActTypeWaitShoot)) {
            // Do not tick down combat attention during the initial State 0x22 warning wait
            combatAttentionMs_ -= static_cast<int32_t>(param.elapsed);
        }

        if (combatAttentionMs_ <= 0) {
            disengageActive_ = false;
            disengageRemainingMs_ = 0;
            pTarget_ = nullptr;
            param.pPed->stopShooting();
            param.pPed->clearDestination();
            param.pPed->deselectWeapon();
            param.pPed->setCurrentActionWithSource(Action::kActionDefault);
            status_ = (param.pMission && param.pMission->numArmedPeds() != 0)
                ? kPoliceStatusAlert
                : kPoliceStatusDefault;
        }
    } else if (status_ == kPoliceStatusCheckReengageOrDefault) {
        // check if there is a nearby enemy
        bool foundNewTarget = findAndEngageNewTarget(param.pMission, param.pPed);
        if (!foundNewTarget && !param.pPed->isCurrentActionFromSource(Action::kActionDefault)) {
            // there is no one around so go back to patrol if it's not already the case
            param.pPed->deselectWeapon();
            param.pPed->setCurrentActionWithSource(Action::kActionDefault);
            if (param.pMission && param.pMission->numArmedPeds() != 0) {
                // There are still some armed peds so keep on alert
                status_ = kPoliceStatusAlert;
            } else {
                status_ = kPoliceStatusDefault;
            }
        }
    }
}

void PoliceBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    switch(event.evtType) {
    case Behaviour::kBehvEvtHit:
        {
            if (!event.pPed || event.pPed->isDead() || event.pPed->isInVehicle()) {
                break;
            }
            const DamageToInflict *pDmg = static_cast<const DamageToInflict *>(event.pCtxt);
            PedInstance *pAttacker = (pDmg && pDmg->d_owner) ? dynamic_cast<PedInstance *>(pDmg->d_owner) : nullptr;
            if (pAttacker && pAttacker->isAlive() && !pAttacker->isDead() && pAttacker != event.pPed) {
                followAndShootTarget(event.pPed, pAttacker);
            } else if (status_ == kPoliceStatusDefault || status_ == kPoliceStatusCheckReengageOrDefault) {
                status_ = kPoliceStatusAlert;
            }
        }
        break;
    case Behaviour::kBehvEvtEjectedFromVehicle:
        handleEjectionFromVehicle(event.pPed, event.pCtxt);
        break;
    case Behaviour::kBehvEvtWeaponOut:
        if (status_ == kPoliceStatusFollowAndShootTarget && pTarget_ == event.pCtxt) {
            disengageActive_ = false;
            disengageRemainingMs_ = 0;
        } else if ((status_ == kPoliceStatusDefault || status_ == kPoliceStatusCheckReengageOrDefault) && !event.pPed->inVehicle()) {
            // When someone gets his weapon out, police is on alert
            status_ = kPoliceStatusAlert;
        }
        break;
    case Behaviour::kBehvEvtWeaponCleared:
        // Target has holstered/dropped his weapon (or died)
        if (status_ == kPoliceStatusFollowAndShootTarget && pTarget_ == event.pCtxt) {
            if (pTarget_->isDead() || pTarget_->isDying()) {
                disengageActive_ = false;
                disengageRemainingMs_ = 0;
                status_ = kPoliceStatusPendingEndFollow;
                pTarget_ = nullptr;
                event.pPed->stopShooting();

                WaitAction *pWait = new WaitAction(WaitAction::kWaitWeapon, kPolicePendingTime);
                pWait->setWarnBehaviour(true);
                event.pPed->addMovementAction(pWait, false);
            } else if (!disengageActive_) {
                // Keep pursuing/shooting during variable cooldown before disengaging
                disengageActive_ = true;
                disengageRemainingMs_ = calcPoliceDisengageCooldownMs(event.pPed);
            }
        } else if (status_ == kPoliceStatusAlert) {
            status_ = kPoliceStatusCheckReengageOrDefault;
        }
        break;
    case Behaviour::kBehvEvtActionEnded:
        {
            Action::ActionType *pType = static_cast<Action::ActionType *> (event.pCtxt);
            if (*pType == Action::kActTypeWait) {
                // We are at the end of waiting period so check if we need to engage right now
                // of if we can go back on patrol
                status_ = kPoliceStatusCheckReengageOrDefault;
            } else {
                status_ = kPoliceStatusAlert;
            }
        }

        break;
    default:
        break;
    }
}

void PoliceBehaviourComponent::handleEjectionFromVehicle(PedInstance *pPed, void *pCtxt) {
    pPed->destroyAllActions(true);
    pPed->addToDefaultActions(new WalkToDirectionAction());
    PedInstance *pShooter = static_cast<PedInstance *>(pCtxt);
    pPed->setDirectionTowardObject(*pShooter);
    // Add a walk action just to get away from the vehicle so that the ped can shoot
    // without being blocked by the vehicle
    WalkToDirectionAction *outOfCarAction = new WalkToDirectionAction();
    outOfCarAction->setMaxDistanceToWalk(20);
    outOfCarAction->setWarnBehaviour(true);
    pPed->addMovementAction(outOfCarAction, true);
    status_ = kPoliceStatusOutOfVehicle;
}

bool PoliceBehaviourComponent::findAndEngageNewTarget(Mission *pMission, PedInstance *pPed) {
    PedInstance *pArmedGuy = findArmedPedNotPolice(pMission, pPed);
    if (pArmedGuy != NULL) {
        followAndShootTarget(pPed, pArmedGuy);
    }
    return pArmedGuy != NULL;
}

/*!
 * Return an armed syndicate agent (Player or Enemy, strictly matching DOS MAIN.EXE
 * threat flags 0x11) who has a shooting weapon out and is within scout range.
 * Neutral Guards, Criminals, and persuaded followers are excluded from autonomous targeting.
 */
PedInstance * PoliceBehaviourComponent::findArmedPedNotPolice(Mission *pMission, PedInstance *pPed) {
    if (!pMission) {
        return NULL;
    }
    int scoutRange = static_cast<int>(std::round(calcScaledPerceptionRange(pPed, 2560)));
    if (scoutRange <= 0) {
        return NULL;
    }
    const int pedWorldZ = pPed->tileZ() * 128 + pPed->offZ();
    for (size_t i = 0; i < pMission->numArmedPeds(); i++) {
        PedInstance *pOtherPed = pMission->armedPedAtIndex(i);
        if (pPed != pOtherPed && pOtherPed->isAlive() && !pOtherPed->isDead() && !pOtherPed->isDying() &&
            pOtherPed->type() == PedInstance::kPedTypeAgent &&
            !pOtherPed->isPersuaded() &&
            !pOtherPed->isCloneShieldActivated() &&
            std::abs((pOtherPed->tileZ() * 128 + pOtherPed->offZ()) - pedWorldZ) < 256 &&
            pPed->isCloseTo(pOtherPed, scoutRange)) {
            return pOtherPed;
        }
    }
    return NULL;
}

void PoliceBehaviourComponent::followAndShootTarget(PedInstance *pPed, PedInstance *pArmedGuy) {
    pTarget_ = pArmedGuy;
    disengageActive_ = false;
    disengageRemainingMs_ = 0;
    combatAttentionMs_ = calcCombatAttentionMs(pPed);
    status_ = kPoliceStatusFollowAndShootTarget;

    setupFollowAndShootAltActions(pPed, pArmedGuy, true);
}

PlayerHostileBehaviourComponent::PlayerHostileBehaviourComponent():
        BehaviourComponent() {
    status_ = kHostileStatusDefault;
}

void PlayerHostileBehaviourComponent::initFromTactic(Mission *pMission, int tacticIdx) {
    if (!pMission || tacticIdx < 0 || tacticIdx >= 128) return;
    const auto &tactics = pMission->tactics();

    int effectiveIdx = tacticIdx;
    if (effectiveIdx > 0) {
        std::vector<bool> visited(128, false);
        while (effectiveIdx > 0 && effectiveIdx < 128 && !visited[effectiveIdx]) {
            visited[effectiveIdx] = true;
            const auto &e = tactics.entries[effectiveIdx];
            if (e.mode > 0 && !(e.sub_filter & LevelData::kAITacticFlagDisabled)) {
                break;
            }
            effectiveIdx = rs_utl::READ_LE_UINT16(e.next_tactic);
        }
    }
    if (effectiveIdx < 0 || effectiveIdx >= 128) return;
    const auto &entry = tactics.entries[effectiveIdx];
    if (entry.mode == 0 || (entry.sub_filter & LevelData::kAITacticFlagDisabled)) return;

    bool isInitialSetup = (currentTacticIndex_ < 0);
    currentTacticIndex_ = effectiveIdx;
    currentRootTacticIndex_ = effectiveIdx;
    if (effectiveIdx > 0) {
        int walker = effectiveIdx;
        std::vector<bool> prevVisited(128, false);
        while (walker > 0 && walker < 128 && !prevVisited[walker]) {
            prevVisited[walker] = true;
            uint16_t prev = rs_utl::READ_LE_UINT16(tactics.entries[walker].prev_tactic);
            if (prev == 0 || prev >= 128) {
                currentRootTacticIndex_ = walker;
                break;
            }
            walker = static_cast<int>(prev);
        }
        pMission->markRootTacticClaimed(currentRootTacticIndex_);
    }

    tacticMode_ = entry.mode;
    tacticSubMode_ = entry.sub_mode;
    tacticParam1_ = rs_utl::READ_LE_UINT16(entry.param1);
    tacticParam2_ = rs_utl::READ_LE_UINT16(entry.param2);
    tacticParam3_ = rs_utl::READ_LE_UINT16(entry.param3);
    tacticFlags_ = entry.sub_filter;
    scriptStepStarted_ = false;
    unreachableTargets_.clear();

    if (!isInitialSetup) {
        status_ = kHostileStatusDefault;
        pTarget_ = nullptr;
    }

    // Initial tactical evaluation cadence matching original MAIN.EXE (0x13258):
    // first AI evaluation fires after ai_tick_interval ticks (~96ms/tick; 0ms when interval is 0).
    if (isInitialSetup && startupDelayTicks_ == 0) {
        startupDelayTicks_ = static_cast<int32_t>(tactics.header.ai_tick_interval) * 96;
    }

    if (entry.faction_id != LevelData::kAIFactionWildcard) {
        factionId_ = entry.faction_id;
    }

    // Set targetFactionId_:
    // In Mode 3 (Eliminate Faction), param1 strictly specifies the target faction ID (0=Player, 1..7=Rival).
    // Mode 7 (Wait / Proximity Trigger) always monitors the Player Squad.
    if (tacticMode_ == LevelData::kAITacticModeEliminateFaction) {
        if (tacticParam1_ > 0 && tacticParam1_ <= 7) {
            targetFactionId_ = static_cast<uint8_t>(tacticParam1_);
        } else {
            targetFactionId_ = LevelData::kAIFactionPlayer;
        }
    } else {
        targetFactionId_ = LevelData::kAIFactionPlayer;
    }

    tacticTimerTicks_ = 0;
    switch (tacticMode_) {
    case LevelData::kAITacticModeEliminateFaction:
        // Self-sweep inhibit check:
        // If an Eliminate Faction entry targets its own faction (targetFactionId_ == faction_id),
        // it cannot sweep itself and remains an unactivated sentry holding ground.
        // Otherwise Mode 3 sweeps targetFactionId_ (0=Player, 1..7=Rival) unconditionally.
        isHunter_ = (targetFactionId_ != factionId_);
        break;
    case LevelData::kAITacticModeWaitProximity:
        isHunter_ = false;
        if (tacticParam1_ > 0 && tacticParam1_ <= 100) {
            uint32_t cadenceTicks = std::max<uint32_t>(1u, static_cast<uint32_t>(tactics.header.ai_tick_interval));
            // Original MAIN.EXE (0x134C4..0x135DA, 0x1400F, 0x141F8) checks completion (counter == 0)
            // BEFORE decrementing Mode 7 on each cadence:
            // - Initial tactic (isInitialSetup): param1 decrements + 1 completion-check cadence = (param1 + 1).
            // - Chained tactic (!isInitialSetup): its first decrement runs immediately on the transition cadence,
            //   leaving (param1 - 1) decrements + 1 completion-check cadence = param1.
            uint32_t totalCadences = static_cast<uint32_t>(tacticParam1_) + (isInitialSetup ? 1u : 0u);
            tacticTimerTicks_ = static_cast<int32_t>(totalCadences * cadenceTicks * 96u);
        }
        break;
    case LevelData::kAITacticModeAssassinatePed:
        isHunter_ = true;
        break;
    case LevelData::kAITacticModeAgentCommand:
    case LevelData::kAITacticModePlantTimeBomb:
    case LevelData::kAITacticModeSquadSplitRegroup:
    case LevelData::kAITacticModeSelfDestruct:
    case LevelData::kAITacticModePersuadePed:
    case LevelData::kAITacticModeDestroyVehicle:
    default:
        isHunter_ = false;
        break;
    }
}

void PlayerHostileBehaviourComponent::advanceTactic(Mission *pMission) {
    advanceAgentTactic(pMission, nullptr, true);
}

void PlayerHostileBehaviourComponent::advanceAgentTactic(Mission *pMission, PedInstance *pPed, bool squadWide) {
    if (!pMission || currentTacticIndex_ < 0 || currentTacticIndex_ >= 128) return;
    const auto &tactics = pMission->tactics();
    uint16_t nextIdx = rs_utl::READ_LE_UINT16(tactics.entries[currentTacticIndex_].next_tactic);

    // Follow chain past any disabled nodes
    std::vector<bool> visited(128, false);
    while (nextIdx > 0 && nextIdx < 128 && !visited[nextIdx]) {
        visited[nextIdx] = true;
        const auto &nextEntry = tactics.entries[nextIdx];
        if (nextEntry.mode > 0 && !(nextEntry.sub_filter & LevelData::kAITacticFlagDisabled)) {
            break;
        }
        nextIdx = rs_utl::READ_LE_UINT16(nextEntry.next_tactic);
    }

    if (nextIdx == 0 && currentTacticIndex_ > 0) {
        int nextRoot = pMission->claimNextRootTactic(factionId_, currentRootTacticIndex_);
        if (nextRoot > 0) {
            tripwireCooldownTicks_ = 12000;
            if (squadWide && pMission->isSquadGrouped(factionId_)) {
                pMission->updateSquadTactic(factionId_, nextRoot);
            } else {
                initFromTactic(pMission, nextRoot);
                if (pPed) pPed->setHunter(isHunter_);
            }
            return;
        }
    }

    if (nextIdx < 128) {
        if (nextIdx != currentTacticIndex_ || currentTacticIndex_ != 0) {
            const auto &nextEntry = tactics.entries[nextIdx];
            if (nextEntry.mode > 0 && !(nextEntry.sub_filter & LevelData::kAITacticFlagDisabled)) {
                tripwireCooldownTicks_ = 12000;
                if (squadWide && pMission->isSquadGrouped(factionId_)) {
                    pMission->updateSquadTactic(factionId_, nextIdx);
                } else {
                    initFromTactic(pMission, nextIdx);
                    if (pPed) pPed->setHunter(isHunter_);
                }
            }
        }
    }
}

void PlayerHostileBehaviourComponent::executeAgentCommand(const Behaviour::BehaviourParam &param) {
    PedInstance *pPed = param.pPed;
    if (!pPed || !param.pMission) return;

    const bool squadWide = param.pMission->isSquadGrouped(factionId_);

    // Holster weapon
    if (tacticSubMode_ == LevelData::kAITacticCmdHolsterWeapon) {
        pPed->stopShooting();
        pPed->deselectWeapon();
        advanceAgentTactic(param.pMission, pPed, squadWide);
        return;
    }

    // Set IPA Adrenaline / Intelligence / Perception (0..255 -> 0..100; 0xFFFF = unchanged for All IPA)
    if (tacticSubMode_ == LevelData::kAITacticCmdSetAdrenaline ||
        tacticSubMode_ == LevelData::kAITacticCmdSetIntelligence ||
        tacticSubMode_ == LevelData::kAITacticCmdSetPerception ||
        tacticSubMode_ == LevelData::kAITacticCmdSetAllIPA) {
        auto scaleIpa = [](uint16_t raw) -> uint8_t {
            return static_cast<uint8_t>(
                std::min<uint32_t>(100u, (static_cast<uint32_t>(raw) * 100u + 127u) / 255u));
        };
        if (tacticSubMode_ == LevelData::kAITacticCmdSetAdrenaline) {
            pPed->setIPAAmount(IPAStim::Adrenaline, scaleIpa(tacticParam2_));
        } else if (tacticSubMode_ == LevelData::kAITacticCmdSetIntelligence) {
            pPed->setIPAAmount(IPAStim::Intelligence, scaleIpa(tacticParam2_));
        } else if (tacticSubMode_ == LevelData::kAITacticCmdSetPerception) {
            pPed->setIPAAmount(IPAStim::Perception, scaleIpa(tacticParam2_));
        } else if (tacticSubMode_ == LevelData::kAITacticCmdSetAllIPA) {
            if (tacticParam1_ != 0xFFFFu) {
                pPed->setIPAAmount(IPAStim::Adrenaline, scaleIpa(tacticParam1_));
            }
            if (tacticParam2_ != 0xFFFFu) {
                pPed->setIPAAmount(IPAStim::Intelligence, scaleIpa(tacticParam2_));
            }
            if (tacticParam3_ != 0xFFFFu) {
                pPed->setIPAAmount(IPAStim::Perception, scaleIpa(tacticParam3_));
            }
        }
        advanceAgentTactic(param.pMission, pPed, squadWide);
        return;
    }

    // Exit Vehicle
    if (tacticSubMode_ == LevelData::kAITacticCmdExitVehicle) {
        if (pPed->inVehicle() != nullptr) {
            if (!scriptStepStarted_) {
                pPed->addMovementAction(new LeaveVehicleAction(), false);
                scriptStepStarted_ = true;
            }
            return;
        }
        advanceAgentTactic(param.pMission, pPed, squadWide);
        return;
    }

    auto startMoveToDest = [&](const TilePoint &dest) {
        if (auto *pTrain = dynamic_cast<TrainHead *>(pPed->inVehicle())) {
            pPed->addMovementAction(new DriveTrainAction(pTrain, dest), false);
        } else if (auto *pCar = dynamic_cast<GenericCar *>(pPed->inVehicle())) {
            pPed->addActionDriveVehicle(pCar, dest, false);
        } else {
            pPed->addActionWalk(dest, false);
        }
        scriptStepStarted_ = true;
    };

    auto hasReachedOrStopped = [&](const TilePoint &dest) -> bool {
        if (pPed->inVehicle() != nullptr) {
            return (!pPed->inVehicle()->hasDestination() && pPed->inVehicle()->sameTile(dest)) ||
                   pPed->currentAction() == nullptr;
        }
        return pPed->sameTile(dest) || pPed->currentAction() == nullptr;
    };

    if (tacticSubMode_ == LevelData::kAITacticCmdBoardVehicle) {
        Vehicle *pVeh = param.pMission->resolveTacticVehicle(tacticParam1_);
        if (!pVeh) {
            advanceAgentTactic(param.pMission, pPed, squadWide);
            return;
        }
        if (pVeh->isDead()) {
            if (!scriptStepStarted_) {
                startMoveToDest(pVeh->position());
            } else if (hasReachedOrStopped(pVeh->position())) {
                advanceAgentTactic(param.pMission, pPed, squadWide);
            }
            return;
        }
        if (pPed->inVehicle() == pVeh) {
            advanceAgentTactic(param.pMission, pPed, false);
            return;
        }
        if (!scriptStepStarted_) {
            bool appendEnter = false;
            if (pPed->isInVehicle()) {
                pPed->addMovementAction(new LeaveVehicleAction(), false);
                appendEnter = true;
            }
            pPed->addMovementAction(pPed->createActionEnterVehicle(pVeh), appendEnter);
            scriptStepStarted_ = true;
        } else if (pPed->currentAction() == nullptr) {
            advanceAgentTactic(param.pMission, pPed, squadWide);
        }
        return;
    }

    if (tacticSubMode_ == LevelData::kAITacticCmdGoto) {
        if (tacticParam1_ == 0 && tacticParam2_ == 0 && tacticParam3_ == 0) {
            advanceAgentTactic(param.pMission, pPed, squadWide);
            return;
        }
        TilePoint dest(tacticParam1_ / 256, tacticParam2_ / 256, tacticParam3_ / 128,
                       tacticParam1_ % 256, tacticParam2_ % 256, tacticParam3_ % 128);
        if (!scriptStepStarted_) {
            startMoveToDest(dest);
        } else if (hasReachedOrStopped(dest)) {
            advanceAgentTactic(param.pMission, pPed, squadWide);
        }
        return;
    }

    if (tacticSubMode_ == LevelData::kAITacticCmdFollowEntity) {
        TilePoint dest;
        bool hasDest = false;
        PedInstance *pFollowPed = param.pMission->resolveTacticPed(tacticParam1_);
        Vehicle *pFollowVeh = pFollowPed ? nullptr : param.pMission->resolveTacticVehicle(tacticParam1_);
        if (pFollowPed) {
            if (!pFollowPed->isAlive() || pFollowPed->isDead()) {
                advanceAgentTactic(param.pMission, pPed, squadWide);
                return;
            }
            if (pPed->isCloseTo(pFollowPed, 256)) {
                advanceAgentTactic(param.pMission, pPed, squadWide);
                return;
            }
            dest = pFollowPed->position();
            hasDest = true;
        } else if (pFollowVeh) {
            if (pPed->isCloseTo(pFollowVeh, 256)) {
                advanceAgentTactic(param.pMission, pPed, squadWide);
                return;
            }
            dest = pFollowVeh->position();
            hasDest = true;
        } else if (tacticParam2_ > 0 || tacticParam3_ > 0) {
            dest = TilePoint(tacticParam1_ / 256, tacticParam2_ / 256, tacticParam3_ / 128,
                             tacticParam1_ % 256, tacticParam2_ % 256, tacticParam3_ % 128);
            hasDest = true;
        }
        if (!hasDest) {
            advanceAgentTactic(param.pMission, pPed, squadWide);
            return;
        }
        if (!scriptStepStarted_) {
            startMoveToDest(dest);
        } else if (hasReachedOrStopped(dest)) {
            advanceAgentTactic(param.pMission, pPed, squadWide);
        }
        return;
    }

    // Unsupported/unknown sub_mode: hold ground
}

void PlayerHostileBehaviourComponent::executePlantTimeBomb(const Behaviour::BehaviourParam &param) {
    PedInstance *pPed = param.pPed;
    if (!pPed || !param.pMission) return;

    if (pPed->inVehicle() == nullptr) {
        for (size_t i = 0; i < pPed->numWeapons(); ++i) {
            if (pPed->weapon(i)->isInstanceOf(Weapon::TimeBomb)) {
                WeaponInstance *pBomb = pPed->dropWeapon(static_cast<uint8_t>(i));
                if (pBomb) {
                    pBomb->activate();
                }
                break;
            }
        }
    }

    advanceAgentTactic(param.pMission, pPed, param.pMission->isSquadGrouped(factionId_));
}

void PlayerHostileBehaviourComponent::executeSelfDestruct(const Behaviour::BehaviourParam &param) {
    PedInstance *pPed = param.pPed;
    if (!pPed || !param.pMission || !pPed->isAlive() || pPed->isDead()) return;

    Mod *pChest = pPed->slot(Mod::MOD_CHEST);
    if (!pChest) {
        return;
    }
    double range = 256.0 * (static_cast<int>(pChest->getVersion()) + 1);
    Explosion::createExplosion(param.pMission, pPed, range, 16);

    if (Vehicle *pVeh = pPed->inVehicle()) {
        if (!pVeh->isDead()) {
            DamageToInflict vehDmg;
            vehDmg.dtype = kDmgTypeExplosion;
            vehDmg.d_owner = pPed;
            vehDmg.dvalue = 10000;
            pVeh->handleHit(vehDmg);
        }
        if (pPed->inVehicle() == pVeh) {
            pVeh->dropPassenger(pPed);
        }
    }

    if (!pPed->isDead() && pPed->isAlive()) {
        DamageToInflict pedDmg;
        pedDmg.dtype = kDmgTypeExplosion;
        pedDmg.d_owner = pPed;
        pedDmg.dvalue = PedInstance::kAgentMaxHealth + 1000;
        pPed->setHealth(0);
        pPed->handleDeath(pedDmg);
    }
}

void PlayerHostileBehaviourComponent::executePersuadeTarget(const Behaviour::BehaviourParam &param) {
    PedInstance *pPed = param.pPed;
    if (!pPed || !param.pMission) return;

    const bool squadWide = param.pMission->isSquadGrouped(factionId_);
    PedInstance *pTarget = param.pMission->resolveTacticPed(tacticParam1_);
    if (!pTarget || !pTarget->isAlive() || pTarget->isDead()) {
        pPed->deselectWeapon();
        advanceAgentTactic(param.pMission, pPed, squadWide);
        return;
    }
    if (pTarget->isPersuaded() && pTarget->owner() == pPed) {
        pPed->deselectWeapon();
        advanceAgentTactic(param.pMission, pPed, squadWide);
        return;
    }

    WeaponInstance *pPersuader = nullptr;
    for (size_t i = 0; i < pPed->numWeapons(); ++i) {
        if (pPed->weapon(i)->isInstanceOf(Weapon::Persuadatron)) {
            pPersuader = pPed->weapon(i);
            break;
        }
    }
    if (!pPersuader) {
        advanceAgentTactic(param.pMission, pPed, squadWide);
        return;
    }

    constexpr int kPersuadeApproachRange = 256;
    if (pPed->isCloseTo(pTarget, kPersuadeApproachRange)) {
        pPed->clearDestination();
        if (pPed->selectedWeapon() != pPersuader) {
            pPed->selectWeapon(pPersuader);
        }
        if (pPed->canPersuade(pTarget, kPersuadeApproachRange)) {
            DamageToInflict dmg;
            dmg.dtype = kDmgTypePersuasion;
            dmg.d_owner = pPed;
            pTarget->insertHitAction(dmg);
        }
    } else if (!pPed->hasDestination() || pPed->currentAction() == nullptr) {
        pPed->addActionWalk(pTarget->position(), false);
    }
}

void PlayerHostileBehaviourComponent::executeDestroyVehicle(const Behaviour::BehaviourParam &param) {
    PedInstance *pPed = param.pPed;
    if (!pPed || !param.pMission) return;

    const bool squadWide = param.pMission->isSquadGrouped(factionId_);
    Vehicle *pVeh = param.pMission->resolveTacticVehicle(tacticParam1_);
    if (!pVeh || pVeh->isDead()) {
        pPed->stopShooting();
        pPed->clearDestination();
        pPed->deselectWeapon();
        advanceAgentTactic(param.pMission, pPed, squadWide);
        return;
    }

    WeaponInstance *pWpn = pPed->selectedWeapon();
    if (!pWpn || !pWpn->canShoot()) {
        pPed->selectShootingWeaponWithAmmo();
        pWpn = pPed->selectedWeapon();
    }
    if (!pWpn || !pWpn->canShoot()) {
        pPed->stopShooting();
        return;
    }

    const int range = (pWpn->range() * 9) / 10;
    if (pPed->isCloseTo(pVeh, range)) {
        WorldPoint vehPosW(pVeh->position());
        vehPosW.z += pVeh->sizeZ() / 2;
        WorldPoint pedEyeW(pPed->position());
        pedEyeW.z += pPed->sizeZ() >> 1;
        if (pPed->isCloseTo(pVeh, 512) ||
            param.pMission->checkBlockedByTile(pedEyeW, &vehPosW, false, range) == 1) {
            pPed->clearDestination();
            pPed->setIPAAmount(IPAStim::Perception, 100);
            pPed->setDirectionTowardObject(*pVeh);
            if (pPed->isUsingWeapon()) {
                pPed->updateShootingTarget(vehPosW);
            } else {
                pPed->addActionShootAt(vehPosW);
            }
            return;
        }
    }

    pPed->stopShooting();
    if (!pPed->hasDestination() || pPed->currentAction() == nullptr) {
        pPed->addActionWalk(pVeh->position(), false);
    }
}

void PlayerHostileBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    uint32_t effectiveElapsed = param.elapsed;
    if (startupDelayTicks_ > 0) {
        if (static_cast<int32_t>(effectiveElapsed) <= startupDelayTicks_) {
            startupDelayTicks_ -= static_cast<int32_t>(effectiveElapsed);
            return;
        }
        effectiveElapsed -= static_cast<uint32_t>(startupDelayTicks_);
        startupDelayTicks_ = 0;
    }
    if (tripwireCooldownTicks_ > 0) {
        tripwireCooldownTicks_ -= static_cast<int32_t>(param.elapsed);
    }
    tickUnreachableTargets(param.elapsed);

    // Unsupported Mode 4 (Execute Mission Objectives): remain stationary if encountered
    if (tacticMode_ == 4) {
        return;
    }

    // Mode 1: Agent Command (Move/Drive, Follow/Escort, Board/Exit Vehicle, Holster, IPA Boost)
    if (tacticMode_ == LevelData::kAITacticModeAgentCommand &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent) {
        executeAgentCommand(param);
        return;
    }

    // Mode 2: Plant Time Bomb
    if (tacticMode_ == LevelData::kAITacticModePlantTimeBomb &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent) {
        executePlantTimeBomb(param);
        return;
    }

    // Mode 5: Squad Split / Regroup
    if (tacticMode_ == LevelData::kAITacticModeSquadSplitRegroup &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent) {
        if (param.pMission) {
            if (tacticParam1_ == 0) {
                const int splitNodeIdx = currentTacticIndex_;
                const int splitRootIdx = currentRootTacticIndex_;
                const uint8_t fId = factionId_;
                param.pMission->setSquadGrouped(fId, false);
                advanceAgentTactic(param.pMission, param.pPed, false);
                for (size_t i = 0; i < param.pMission->numPeds(); ++i) {
                    PedInstance *pOther = param.pMission->ped(i);
                    if (!pOther || pOther == param.pPed || pOther->type() != PedInstance::kPedTypeAgent ||
                        pOther->factionId() != fId || !pOther->isAlive() || pOther->isDead()) {
                        continue;
                    }
                    auto *pOtherHos = pOther->behaviour().getComponent<PlayerHostileBehaviourComponent>();
                    if (pOtherHos && pOtherHos->currentTacticIndex() == splitNodeIdx) {
                        int nextRoot = param.pMission->claimNextRootTactic(fId, splitRootIdx);
                        if (nextRoot >= 0) {
                            pOtherHos->initFromTactic(param.pMission, nextRoot);
                            pOther->setHunter(pOtherHos->isHunter());
                        } else {
                            pOtherHos->advanceAgentTactic(param.pMission, pOther, false);
                        }
                    }
                }
            } else {
                param.pMission->setSquadGrouped(factionId_, true);
                advanceAgentTactic(param.pMission, param.pPed, true);
            }
        }
        return;
    }

    // Mode 6: Self-Destruct (Chest Cyberware)
    if (tacticMode_ == LevelData::kAITacticModeSelfDestruct &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent) {
        executeSelfDestruct(param);
        return;
    }

    // Mode 7: Wait / Proximity Trigger
    if (tacticMode_ == LevelData::kAITacticModeWaitProximity) {
        if (tacticParam1_ == 0) {
            advanceAgentTactic(param.pMission, param.pPed,
                               !param.pMission || param.pMission->isSquadGrouped(factionId_));
            return;
        }
        if (tacticTimerTicks_ > 0) {
            // Original MAIN.EXE (0x1400F..0x1401B) decrements param1 (1..100) unconditionally,
            // whether chained (next > 0) or terminal (next == 0 -> Tactic 0 fallback).
            tacticTimerTicks_ -= static_cast<int32_t>(effectiveElapsed);
            if (tacticTimerTicks_ <= 0) {
                advanceAgentTactic(param.pMission, param.pPed,
                                   !param.pMission || param.pMission->isSquadGrouped(factionId_));
                return;
            }
        }

        // Throttle periodic proximity checks via AIMissionHeader::ai_tick_interval (~96ms per unit)
        if (param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent &&
            param.pMission && status_ == kHostileStatusDefault) {
            int intervalMs = static_cast<int>(param.pMission->tactics().header.ai_tick_interval) * 96;
            if (intervalMs > 0) {
                tacticEvalCooldownMs_ -= static_cast<int32_t>(param.elapsed);
                if (tacticEvalCooldownMs_ > 0) {
                    return;
                }
                tacticEvalCooldownMs_ = intervalMs;
            }
        }

        // Original MAIN.EXE (0x14020 + 0x31f68): finds the furthest living Player Agent
        // and triggers once dist < 0xF00 (3840 = 15 tiles), i.e., ALL living Player Agents within 15 tiles.
        bool triggerProximity = false;
        if (param.pPed && param.pMission && param.pMission->getSquad()) {
            const WorldPoint pedW(param.pPed->position());
            bool anyLivingPlayer = false;
            double maxDist = 0.0;
            for (size_t i = 0; i < param.pMission->getSquad()->size(); ++i) {
                PedInstance *pPlayerPed = param.pMission->getSquad()->member(i);
                if (pPlayerPed && pPlayerPed->isAlive() && !pPlayerPed->isDead()) {
                    const WorldPoint plW(pPlayerPed->position());
                    double dx = static_cast<double>(plW.x - pedW.x);
                    double dy = static_cast<double>(plW.y - pedW.y);
                    double d = std::hypot(dx, dy);
                    if (!anyLivingPlayer || d > maxDist) {
                        maxDist = d;
                    }
                    anyLivingPlayer = true;
                }
            }
            triggerProximity = (anyLivingPlayer && maxDist < 3840.0);
        }
        if (triggerProximity) {
            advanceAgentTactic(param.pMission, param.pPed,
                               !param.pMission || param.pMission->isSquadGrouped(factionId_));
            return;
        }
        return;
    }

    // Do not perform foot target scans or combat shooting while inside a vehicle
    if (param.pPed && param.pPed->inVehicle() != nullptr) {
        return;
    }

    // Mode 9: Persuade Target
    if (tacticMode_ == LevelData::kAITacticModePersuadePed &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent) {
        executePersuadeTarget(param);
        return;
    }

    // Mode 10: Destroy Vehicle
    if (tacticMode_ == LevelData::kAITacticModeDestroyVehicle &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent) {
        executeDestroyVehicle(param);
        return;
    }

    // Throttle periodic target evaluations via AIMissionHeader::ai_tick_interval (~96ms per unit)
    if (param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent &&
        param.pMission && status_ == kHostileStatusDefault) {
        int intervalMs = static_cast<int>(param.pMission->tactics().header.ai_tick_interval) * 96;
        if (intervalMs > 0) {
            tacticEvalCooldownMs_ -= static_cast<int32_t>(param.elapsed);
            if (tacticEvalCooldownMs_ > 0) {
                return;
            }
            tacticEvalCooldownMs_ = intervalMs;
        }
    }

    // Mode 8: Assassinate Specific Pedestrian Target
    if (tacticMode_ == LevelData::kAITacticModeAssassinatePed &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent &&
        param.pMission) {
        PedInstance *pAssassinateTarget = param.pMission->resolveTacticPed(tacticParam1_);
        if (!pAssassinateTarget || !pAssassinateTarget->isAlive() ||
            pAssassinateTarget->isDead() || pAssassinateTarget->isDying()) {
            param.pPed->stopShooting();
            param.pPed->clearDestination();
            param.pPed->deselectWeapon();
            resetAgentIpaNeutral(param.pPed);
            pTarget_ = nullptr;
            status_ = kHostileStatusDefault;
            advanceAgentTactic(param.pMission, param.pPed, param.pMission->isSquadGrouped(factionId_));
            return;
        }
        if (status_ == kHostileStatusDefault && !isTargetUnreachable(pAssassinateTarget)) {
            followAndShootTarget(param.pPed, pAssassinateTarget);
            return;
        }
    }

    // Mode 3: Periodic wipeout completion check (0x142F6)
    if (tacticMode_ == LevelData::kAITacticModeEliminateFaction &&
        param.pPed && param.pPed->type() == PedInstance::kPedTypeAgent &&
        param.pMission && targetFactionId_ != factionId_) {
        bool targetWipedOut = false;
        if (targetFactionId_ == LevelData::kAIFactionPlayer) {
            if (param.pMission->getSquad()) {
                bool hasAny = false;
                bool anyAlive = false;
                for (size_t i = 0; i < param.pMission->getSquad()->size(); ++i) {
                    PedInstance *pMember = param.pMission->getSquad()->member(i);
                    if (pMember) {
                        hasAny = true;
                        if (pMember->isAlive() && !pMember->isDead()) {
                            anyAlive = true;
                            break;
                        }
                    }
                }
                targetWipedOut = (hasAny && !anyAlive);
            }
        } else if (targetFactionId_ >= 1 && targetFactionId_ <= 7) {
            bool anyAlive = false;
            for (size_t i = 0; i < param.pMission->numPeds(); ++i) {
                PedInstance *pOther = param.pMission->ped(i);
                if (pOther && pOther->type() == PedInstance::kPedTypeAgent &&
                    pOther->factionId() == targetFactionId_ && pOther->isAlive() && !pOther->isDead()) {
                    anyAlive = true;
                    break;
                }
            }
            targetWipedOut = !anyAlive;
        }
        if (targetWipedOut) {
            param.pPed->stopShooting();
            param.pPed->clearDestination();
            param.pPed->deselectWeapon();
            resetAgentIpaNeutral(param.pPed);
            pTarget_ = nullptr;
            status_ = kHostileStatusDefault;
            advanceAgentTactic(param.pMission, param.pPed, param.pMission->isSquadGrouped(factionId_));
            return;
        }
    }

    if (param.pPed && param.pPed->isInVehicle()) {
        if (pTarget_ != nullptr || status_ != kHostileStatusDefault) {
            pTarget_ = nullptr;
            status_ = kHostileStatusDefault;
            param.pPed->stopShooting();
            param.pPed->deselectWeapon();
        }
        return;
    }

    if (status_ == kHostileStatusDefault) {
        // Self-sweep inhibit: Mode 3 targeting its own faction holds ground
        if (param.pPed->type() == PedInstance::kPedTypeAgent &&
            tacticMode_ == LevelData::kAITacticModeEliminateFaction &&
            targetFactionId_ == factionId_) {
            return;
        }

        // For non-guard scripted NPCs on a waypoint route, do not break route unless approached in self-defense proximity.
        // Guards run full perception-scaled sight checks both while executing scripts and while wandering (0x2EEBC / 0x2F404).
        if (param.pPed->type() != PedInstance::kPedTypeGuard &&
            param.pPed->hasScript() && !param.pPed->isScriptReleasedToWander() &&
            param.pPed->currentAction() != nullptr && !isHunter_) {
            PedInstance *pArmedGuy = findTargetPed(param.pMission, param.pPed);
            if (pArmedGuy != nullptr && param.pPed->isCloseTo(pArmedGuy, 768)) {
                status_ = kHostileStatusFollowAndShoot;
                followAndShootTarget(param.pPed, pArmedGuy);
            }
            return;
        }

        // In this mode, ped (Hunter agent or Guard) is looking for an enemy
        PedInstance *pArmedGuy = findTargetPed(param.pMission, param.pPed);
        if (pArmedGuy != NULL) {
            status_ = kHostileStatusFollowAndShoot;
            followAndShootTarget(param.pPed, pArmedGuy);
        }
    } else if (status_ == kHostileStatusFollowAndShoot) {
        bool targetDisguised = pTarget_ && pTarget_->isCloneShieldActivated() && param.pPed->type() != PedInstance::kPedTypeAgent;
        if (!pTarget_ || pTarget_->isDead() || pTarget_->isDying() || targetDisguised) {
            status_ = kHostileStatusPendingEndFollow;
            pTarget_ = NULL;
            param.pPed->stopShooting();
            param.pPed->clearDestination();
            if (param.pPed->type() == PedInstance::kPedTypeAgent) {
                param.pPed->deselectWeapon();
            }

            if (tacticMode_ == LevelData::kAITacticModeAssassinatePed && param.pMission) {
                PedInstance *pAssassinateTarget = param.pMission->resolveTacticPed(tacticParam1_);
                if (!pAssassinateTarget || !pAssassinateTarget->isAlive() ||
                    pAssassinateTarget->isDead() || pAssassinateTarget->isDying()) {
                    resetAgentIpaNeutral(param.pPed);
                    advanceAgentTactic(param.pMission, param.pPed, param.pMission->isSquadGrouped(factionId_));
                }
            } else if (tacticMode_ == LevelData::kAITacticModeEliminateFaction && targetFactionId_ > 0 && param.pMission) {
                // Check if current target faction has any alive members remaining; if not, advance tactic
                bool factionAlive = false;
                for (size_t i = 0; i < param.pMission->numPeds(); ++i) {
                    PedInstance *pOther = param.pMission->ped(i);
                    if (pOther && pOther->type() == PedInstance::kPedTypeAgent &&
                        pOther->factionId() == targetFactionId_ && pOther->isAlive() && !pOther->isDead()) {
                        factionAlive = true;
                        break;
                    }
                }
                if (!factionAlive) {
                    resetAgentIpaNeutral(param.pPed);
                    advanceAgentTactic(param.pMission, param.pPed, param.pMission->isSquadGrouped(factionId_));
                }
            } else if (tacticMode_ == LevelData::kAITacticModeEliminateFaction) {
                resetAgentIpaNeutral(param.pPed);
            }

            // just wait a few time before engaging another target or simply
            // continue with default behavior
            WaitAction *pWait = new WaitAction(WaitAction::kWaitWeapon);
            pWait->setWarnBehaviour(true);
            param.pPed->addMovementAction(pWait, false);
        } else if (param.pPed->type() == PedInstance::kPedTypeGuard && !isHunter_) {
            int dz = 0;
            if (isCloseCombatEngaged(param.pMission, param.pPed, pTarget_, dz)) {
                guardCombatAttentionMs_ = calcCombatAttentionMs(param.pPed);
            } else if (dz >= 256) {
                guardCombatAttentionMs_ = 0;
            } else {
                guardCombatAttentionMs_ -= static_cast<int32_t>(param.elapsed);
            }
            if (guardCombatAttentionMs_ <= 0) {
                pTarget_ = NULL;
                param.pPed->stopShooting();
                param.pPed->clearDestination();
                param.pPed->deselectWeapon();
                param.pPed->setCurrentActionWithSource(Action::kActionDefault);
                status_ = kHostileStatusDefault;
            }
        } else if (!isHunter_) {
            double scoutDist = 3200.0 * param.pPed->perception().getMultiplier();
            // If target has escaped beyond pursuit distance (1.5x scout distance)
            if (!param.pPed->isCloseTo(pTarget_, static_cast<int>(scoutDist * 1.5))) {
                pTarget_ = NULL;
                param.pPed->stopShooting();
                param.pPed->clearDestination();
                param.pPed->deselectWeapon();
                param.pPed->setCurrentActionWithSource(Action::kActionDefault);
                status_ = kHostileStatusDefault;
            }
        }
    } else if (status_ == kHostileStatusCheckForDefault) {
        // check if there is a nearby enemy
        PedInstance *pArmedGuy = findTargetPed(param.pMission, param.pPed);
        if (pArmedGuy != NULL) {
            status_ = kHostileStatusFollowAndShoot;
            followAndShootTarget(param.pPed, pArmedGuy);
        } else {
            param.pPed->deselectWeapon();
            param.pPed->setCurrentActionWithSource(Action::kActionDefault);
            status_ = kHostileStatusDefault;
        }
    }
}

static bool activateEnemyEnergyShield(PedInstance *pPed) {
    if (!pPed || pPed->type() != PedInstance::kPedTypeAgent || pPed->isOurAgent()) {
        return false;
    }
    if (pPed->isEnergyShieldActivated()) {
        return true;
    }
    if (pPed->isUsingWeapon() || pPed->isState(kPedActionStateHit) ||
        (pPed->currentAction() && pPed->currentAction()->isExclusive())) {
        return false;
    }
    pPed->selectMedikitOrShield(Weapon::EnergyShield);
    return pPed->isEnergyShieldActivated();
}

bool PlayerHostileBehaviourComponent::isTargetUnreachable(const PedInstance *pTarget) const {
    for (const auto &entry : unreachableTargets_) {
        if (entry.first == pTarget && entry.second > 0) {
            return true;
        }
    }
    return false;
}

void PlayerHostileBehaviourComponent::markTargetUnreachable(PedInstance *pTarget, int32_t cooldownMs) {
    if (!pTarget) return;
    for (auto &entry : unreachableTargets_) {
        if (entry.first == pTarget) {
            entry.second = cooldownMs;
            return;
        }
    }
    unreachableTargets_.emplace_back(pTarget, cooldownMs);
}

void PlayerHostileBehaviourComponent::tickUnreachableTargets(uint32_t elapsed) {
    if (unreachableTargets_.empty()) return;
    const int32_t dt = static_cast<int32_t>(elapsed);
    for (auto it = unreachableTargets_.begin(); it != unreachableTargets_.end();) {
        it->second -= dt;
        if (it->second <= 0 || !it->first || it->first->isDead()) {
            it = unreachableTargets_.erase(it);
        } else {
            ++it;
        }
    }
}

void PlayerHostileBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (event.evtType == Behaviour::kBehvEvtActionEnded) {
        Action::ActionType *pType = static_cast<Action::ActionType *>(event.pCtxt);
        if (pType && *pType == Action::kActTypeFire && pTarget_ != nullptr) {
            markTargetUnreachable(pTarget_);
            pTarget_ = nullptr;
            if (event.pPed) {
                event.pPed->stopShooting();
                event.pPed->clearDestination();
            }
        }
        // We are at the end of waiting period or recovery so check if we need to engage right now
        // or go back to default
        status_ = kHostileStatusCheckForDefault;
    } else if (event.evtType == Behaviour::kBehvEvtHit) {
        if (!event.pPed || event.pPed->isDead() || event.pPed->isInVehicle()) {
            return;
        }
        const DamageToInflict *pDmg = static_cast<const DamageToInflict *>(event.pCtxt);
        PedInstance *pAttacker = (pDmg && pDmg->d_owner) ? dynamic_cast<PedInstance *>(pDmg->d_owner) : nullptr;
        if (pAttacker && pAttacker->isAlive() && !pAttacker->isDead() && pAttacker != event.pPed) {
            bool canRetaliate = true;
            if (event.pPed && event.pPed->type() == PedInstance::kPedTypeAgent) {
                Mission *pMission = (MissionManager::singletonPtr() ? g_missionCtrl.mission() : nullptr);
                canRetaliate = (!pMission || matchesTargetMask(pMission, event.pPed, pAttacker));
            }
            const bool shouldEngage = canRetaliate && !isTargetUnreachable(pAttacker) &&
                ((status_ == kHostileStatusDefault || status_ == kHostileStatusCheckForDefault) ||
                 (status_ == kHostileStatusFollowAndShoot && pTarget_ != pAttacker &&
                  event.pPed && event.pPed->isCloseTo(pAttacker, 1536)));
            if (shouldEngage) {
                status_ = kHostileStatusFollowAndShoot;
                followAndShootTarget(event.pPed, pAttacker);
            }
            if (event.pPed) {
                if (!event.pPed->isUsingWeapon()) {
                    activateEnemyEnergyShield(event.pPed);
                }
                if ((shouldEngage || status_ == kHostileStatusFollowAndShoot) &&
                    event.pPed->selectedWeapon() == nullptr) {
                    event.pPed->selectShootingWeaponWithAmmo();
                }
            }
        } else if (event.pPed && !event.pPed->isUsingWeapon()) {
            activateEnemyEnergyShield(event.pPed);
        }
    }
}

bool PlayerHostileBehaviourComponent::matchesTargetMask(const Mission *pMission,
                                                        const PedInstance *pSelf,
                                                        const PedInstance *pCand) {
    if (!pCand || pCand == pSelf) {
        return false;
    }
    const uint8_t mask = resolveTargetMask(pMission);
    switch (pCand->type()) {
    case PedInstance::kPedTypePolice:
        return (mask & LevelData::kAITargetPolice) != 0;
    case PedInstance::kPedTypeAgent:
        if (pCand->isOurAgent()) {
            return (mask & LevelData::kAITargetPlayer) != 0;
        }
        return (mask & LevelData::kAITargetRivals) != 0 &&
               (!pSelf || pCand->factionId() != pSelf->factionId());
    case PedInstance::kPedTypeCivilian:
        return (mask & LevelData::kAITargetCivilians) != 0;
    case PedInstance::kPedTypeGuard:
        return (mask & LevelData::kAITargetGuards) != 0;
    case PedInstance::kPedTypeCriminal:
        return (mask & LevelData::kAITargetCriminals) != 0;
    default:
        return false;
    }
}

uint8_t PlayerHostileBehaviourComponent::resolveTargetMask(const Mission *pMission) {
    if (!pMission) {
        return LevelData::kAITargetPlayer | LevelData::kAITargetRivals;
    }
    const auto &hdr = pMission->tactics().header;
    // If no AIMissionHeader has been initialized at all (e.g. bare unit test mission), allow Player targets
    if (hdr.num_squads == 0 && hdr.enemy_target_mask == 0) {
        return LevelData::kAITargetPlayer;
    }
    return hdr.enemy_target_mask;
}

PedInstance * PlayerHostileBehaviourComponent::findTargetPed(Mission *pMission, PedInstance *pPed) {
    if (!pMission || !pPed) return nullptr;

    double scoutDist = 1e9;
    if (!isHunter_) {
        WeaponInstance *pCurWpn = pPed->selectedWeapon();
        if (!pCurWpn) pCurWpn = pPed->getBestRankedWeaponWithAmmo();
        if (pPed->type() == PedInstance::kPedTypeGuard) {
            scoutDist = std::min(2560.0, calcScaledPerceptionRange(pPed, 2048));
        } else {
            int baseRange = pCurWpn ? pCurWpn->range() : pPed->sightRange();
            scoutDist = std::min(2560.0, calcScaledPerceptionRange(pPed, baseRange > 0 ? baseRange : kEnemyScoutDistance));
        }
        if (scoutDist <= 0.0) {
            return nullptr;
        }
    }
    PedInstance *pClosest = nullptr;
    double closestDist = scoutDist;

    auto evaluateTarget = [&](PedInstance *pCand) {
        if (!pCand || !pCand->isAlive() || pCand->isDead() || pCand == pPed) return;
        if (isTargetUnreachable(pCand)) return;
        bool targetDisguised = pCand->isCloneShieldActivated() && pPed->type() != PedInstance::kPedTypeAgent;
        if (targetDisguised) return;

        WorldPoint pedW(pPed->position());
        WorldPoint candW(pCand->position());
        double dx = (double)(pedW.x - candW.x);
        double dy = (double)(pedW.y - candW.y);
        double d = sqrt(dx * dx + dy * dy);

        if (d <= closestDist) {
            if (!isHunter_ && d > 512.0) {
                WorldPoint pedEyeW = pedW;
                pedEyeW.z += 64;
                WorldPoint candTargetW = candW;
                candTargetW.z += 64;
                if (pMission->checkBlockedByTile(pedEyeW, &candTargetW, false, scoutDist) != 1) {
                    return; // Blocked by wall
                }
            }
            closestDist = d;
            pClosest = pCand;
        }
    };

    auto isSameSyndicate = [](int f1, int f2) {
        return (f1 == f2);
    };

    if (pPed->type() != PedInstance::kPedTypeAgent) {
        // Guards target all non-disguised syndicate agents (Player and Enemy factions)
        for (size_t i = 0; i < pMission->numPeds(); ++i) {
            PedInstance *pCand = pMission->ped(i);
            if (pCand && pCand->type() == PedInstance::kPedTypeAgent) {
                evaluateTarget(pCand);
            }
        }
        if (pMission->getSquad()) {
            for (size_t i = 0; i < pMission->getSquad()->size(); ++i) {
                PedInstance *pCand = pMission->getSquad()->member(i);
                if (pCand && pCand != pClosest) {
                    evaluateTarget(pCand);
                }
            }
        }
        return pClosest;
    }

    if (pPed->type() == PedInstance::kPedTypeAgent &&
        tacticMode_ == LevelData::kAITacticModeEliminateFaction && isHunter_) {
        // Mode 3 weakest-target selection (0x31CD8): evaluate all living agents in the
        // target faction and pick the one with the lowest weapon/armor/health threat score.
        PedInstance *pWeakest = nullptr;
        uint32_t bestScore = UINT32_MAX;
        auto considerMode3Target = [&](PedInstance *pCand) {
            if (!pCand || !pCand->isAlive() || pCand->isDead() || pCand == pPed) return;
            if (isTargetUnreachable(pCand)) return;
            uint32_t score = computeTargetThreatScore(pCand);
            if (score < bestScore) {
                bestScore = score;
                pWeakest = pCand;
            }
        };

        if (targetFactionId_ == LevelData::kAIFactionPlayer) {
            if (pMission->getSquad()) {
                for (size_t i = 0; i < pMission->getSquad()->size(); i++) {
                    considerMode3Target(pMission->getSquad()->member(i));
                }
            }
        } else {
            for (size_t i = 0; i < pMission->numPeds(); i++) {
                PedInstance *pCand = pMission->ped(i);
                if (!pCand || pCand->type() != PedInstance::kPedTypeAgent || pCand->isOurAgent()) continue;
                if (targetFactionId_ == LevelData::kAIFactionWildcard) {
                    if (!isSameSyndicate(pCand->factionId(), factionId_)) {
                        considerMode3Target(pCand);
                    }
                } else if (pCand->factionId() == targetFactionId_) {
                    considerMode3Target(pCand);
                }
            }
        }
        return pWeakest;
    }

    if (targetFactionId_ == LevelData::kAIFactionPlayer) {
        if (pMission->getSquad()) {
            for (size_t i = 0; i < pMission->getSquad()->size(); i++) {
                evaluateTarget(pMission->getSquad()->member(i));
            }
        }
    } else {
        for (size_t i = 0; i < pMission->numPeds(); i++) {
            PedInstance *pCand = pMission->ped(i);
            if (!pCand || pCand->type() != PedInstance::kPedTypeAgent || pCand->isOurAgent()) continue;
            if (targetFactionId_ == LevelData::kAIFactionWildcard) {
                if (!isSameSyndicate(pCand->factionId(), factionId_)) {
                    evaluateTarget(pCand);
                }
            } else if (pCand->factionId() == targetFactionId_) {
                evaluateTarget(pCand);
            }
        }
    }

    return pClosest;
}

void PlayerHostileBehaviourComponent::followAndShootTarget(PedInstance *pPed, PedInstance *pArmedGuy) {
    pTarget_ = pArmedGuy;
    status_ = kHostileStatusFollowAndShoot;

    if (pPed && pPed->type() == PedInstance::kPedTypeGuard) {
        guardCombatAttentionMs_ = calcCombatAttentionMs(pPed);
    }

    if (pPed && pPed->type() == PedInstance::kPedTypeAgent) {
        pPed->setIPAAmount(IPAStim::Adrenaline, 100);
    }
    if (pPed) {
        if (pPed->type() == PedInstance::kPedTypeAgent) {
            // For enemy agents, only wield if already within weapon range + margin (1 tile / 256 units)
            WeaponInstance *pWeapon = pPed->selectedWeapon();
            if (!pWeapon) {
                pWeapon = pPed->getBestRankedWeaponWithAmmo();
            }
            int wpnRange = pWeapon ? pWeapon->range() : 1280;
            int wieldThreshold = wpnRange + 256;
            if (pPed->isCloseTo(pArmedGuy, wieldThreshold)) {
                if (!pPed->selectedWeapon() || !pPed->selectedWeapon()->canShoot()) {
                    pPed->deselectWeapon();
                    pPed->selectShootingWeaponWithAmmo();
                }
            } else if (!activateEnemyEnergyShield(pPed)) {
                pPed->deselectWeapon();
            }
        } else {
            pPed->selectShootingWeaponWithAmmo();
        }
    }

    setupFollowAndShootAltActions(pPed, pArmedGuy, !isHunter_);
}

}
