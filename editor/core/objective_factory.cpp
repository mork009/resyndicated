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

#include "objective_dialog.h"

#include <vector>

#include "rs-kernel/model/mission.h"
#include "rs-kernel/model/objectivedesc.h"
#include "rs-kernel/model/ped.h"
#include "rs-kernel/model/vehicle.h"

namespace rs_win_editor {

ObjectiveDialogData ObjectiveDialog::extractDataFromObjective(rs_knl::Mission *pMission, rs_knl::ObjectiveDesc *pObj) {
    ObjectiveDialogData d;
    if (!pObj) return d;
    d.msg = pObj->msg;

    if (auto *op = dynamic_cast<rs_knl::ObjPersuade*>(pObj)) {
        d.type = 0x01;
        if (auto *p = dynamic_cast<rs_knl::PedInstance*>(op->target())) {
            d.targetPedId = p->id();
        }
    } else if (auto *oa = dynamic_cast<rs_knl::ObjAssassinate*>(pObj)) {
        d.type = 0x02;
        if (auto *p = dynamic_cast<rs_knl::PedInstance*>(oa->target())) {
            d.targetPedId = p->id();
        }
    } else if (auto *opr = dynamic_cast<rs_knl::ObjProtect*>(pObj)) {
        d.type = 0x03;
        if (auto *p = dynamic_cast<rs_knl::PedInstance*>(opr->target())) {
            d.targetPedId = p->id();
        }
    } else if (dynamic_cast<rs_knl::ObjEliminate*>(pObj)) {
        d.type = 0x0B;
    } else if (auto *odv = dynamic_cast<rs_knl::ObjDestroyVehicle*>(pObj)) {
        d.type = 0x0E;
        if (pMission) {
            for (size_t i = 0; i < pMission->numVehicles(); ++i) {
                if (pMission->vehicle(i) == odv->target()) {
                    d.targetVehicleIdx = static_cast<uint16_t>(i);
                    break;
                }
            }
        }
    } else if (auto *ouv = dynamic_cast<rs_knl::ObjUseVehicle*>(pObj)) {
        d.type = 0x0F;
        if (pMission) {
            for (size_t i = 0; i < pMission->numVehicles(); ++i) {
                if (pMission->vehicle(i) == ouv->target()) {
                    d.targetVehicleIdx = static_cast<uint16_t>(i);
                    break;
                }
            }
        }
    } else if (auto *oev = dynamic_cast<rs_knl::ObjEvacuate*>(pObj)) {
        d.type = 0x10;
        d.evacX = oev->location().x;
        d.evacY = oev->location().y;
        d.evacZ = oev->location().z;
    }

    return d;
}

rs_knl::ObjectiveDesc* ObjectiveDialog::createObjectiveFromData(rs_knl::Mission *pMission, const ObjectiveDialogData &data) {
    if (!pMission) return nullptr;

    rs_knl::ObjectiveDesc *res = nullptr;

    if (data.type == 0x01) { // Persuade
        for (size_t i = 0; i < pMission->numPeds(); ++i) {
            rs_knl::PedInstance *p = pMission->ped(i);
            if (p && p->id() == data.targetPedId) {
                res = new rs_knl::ObjPersuade(p);
                break;
            }
        }
    } else if (data.type == 0x02) { // Assassinate
        for (size_t i = 0; i < pMission->numPeds(); ++i) {
            rs_knl::PedInstance *p = pMission->ped(i);
            if (p && p->id() == data.targetPedId) {
                res = new rs_knl::ObjAssassinate(p);
                break;
            }
        }
    } else if (data.type == 0x03) { // Protect
        for (size_t i = 0; i < pMission->numPeds(); ++i) {
            rs_knl::PedInstance *p = pMission->ped(i);
            if (p && p->id() == data.targetPedId) {
                res = new rs_knl::ObjProtect(p);
                break;
            }
        }
    } else if (data.type == 0x0B) { // Combat sweep
        res = new rs_knl::ObjEliminate(rs_knl::PedInstance::og_dmAgent);
    } else if (data.type == 0x0E) { // Destroy vehicle
        if (data.targetVehicleIdx < pMission->numVehicles()) {
            res = new rs_knl::ObjDestroyVehicle(pMission->vehicle(data.targetVehicleIdx));
        }
    } else if (data.type == 0x0F) { // Use vehicle
        if (data.targetVehicleIdx < pMission->numVehicles()) {
            res = new rs_knl::ObjUseVehicle(pMission->vehicle(data.targetVehicleIdx));
        }
    } else if (data.type == 0x10) { // Evacuate
        std::vector<rs_knl::PedInstance*> peds;
        for (size_t i = 0; i < pMission->numObjectives(); ++i) {
            if (auto *op = dynamic_cast<rs_knl::ObjPersuade*>(pMission->objective(i))) {
                if (auto *p = dynamic_cast<rs_knl::PedInstance*>(op->target())) {
                    peds.push_back(p);
                }
            }
        }
        res = new rs_knl::ObjEvacuate(data.evacX, data.evacY, data.evacZ, peds);
    }

    if (res) {
        res->msg = data.msg;
    }
    return res;
}

} // namespace rs_win_editor
