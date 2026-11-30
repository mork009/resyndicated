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

#include "ai_tactics_dialog.h"
#include "dialog_theme.h"
#include "map_viewport.h"
#include "mission_validator.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <algorithm>
#include <format>
#include <vector>
#include <string>

#include "rs-kernel/model/leveldata.h"
#include "rs-kernel/model/vehicle.h"
#include "rs-utils/io/file.h"

namespace rs_win_editor {

namespace {

static const int IDC_BTN_TAB_MISSION_WIDE     = 1098;
static const int IDC_BTN_TAB_FACTION_SPECIFIC = 1099;

static const int IDC_COMBO_TECH_LEVEL         = 1120;
static const int IDC_COMBO_ENEMY_WEAPON       = 1121;
static const int IDC_CHECK_TIME_BOMB          = 1122;
static const int IDC_EDIT_AI_TICK_INTERVAL    = 1123;
static const int IDC_CHECK_TARGET_PLAYER      = 1124;
static const int IDC_CHECK_TARGET_RIVALS      = 1125;
static const int IDC_CHECK_TARGET_POLICE      = 1126;
static const int IDC_CHECK_TARGET_GUARDS      = 1127;
static const int IDC_CHECK_TARGET_CIVILIANS   = 1128;
static const int IDC_CHECK_TARGET_CRIMINALS   = 1129;
static const int IDC_CHECK_PERSUADERTRON      = 1130;

static const int IDC_COMBO_FACTION     = 1101;
static const int IDC_LIST_TACTICS      = 1102;
static const int IDC_BTN_ADD_NODE      = 1103;
static const int IDC_BTN_DEL_NODE      = 1104;
static const int IDC_BTN_MOVE_UP       = 1105;
static const int IDC_BTN_MOVE_DOWN     = 1106;
static const int IDC_BTN_CLEAR_FACTION = 1107;
static const int IDC_BTN_NEW_CHAIN     = 1108;

static const int IDC_COMBO_MODE        = 1110;
static const int IDC_COMBO_TARGET      = 1111;
static const int IDC_EDIT_P1           = 1112;
static const int IDC_EDIT_P2           = 1113;
static const int IDC_EDIT_P3           = 1114;
static const int IDC_BTN_PICK_MAP      = 1115;
static const int IDC_COMBO_ENTITY      = 1119;
static const int IDC_BTN_PICK_VEHICLE  = 1131;

static const int IDC_BTN_OK             = IDOK;
static const int IDC_BTN_CANCEL         = IDCANCEL;

static HBRUSH s_hbrDlgBg = nullptr;
static bool s_classRegistered = false;

struct FactionOption {
    uint8_t id;
    const wchar_t *name;
};

static const FactionOption kFactions[] = {
    { 1, L"Faction 1: Blue Syndicate" },
    { 2, L"Faction 2: Orange Syndicate" },
    { 3, L"Faction 3: Yellow Syndicate A" },
    { 4, L"Faction 4: Yellow Syndicate B" },
    { 5, L"Faction 5: Purple Syndicate" },
    { 6, L"Faction 6: Grey Syndicate" },
    { 7, L"Faction 7: Cyan Syndicate" },
    { 255, L"Wildcard: Global / All Hostile Factions" }
};

enum class TacticUiKind {
    EliminateFaction,
    WaitProximity,
    MoveToLocation,
    FollowTarget,
    BoardVehicle,
    ExitVehicle,
    PlantTimeBomb,
    AssassinateTarget,
    PersuadeTarget,
    DestroyVehicle,
    BoostIpa,
    SplitRegroup,
    SelfDestruct,
    Unsupported
};

struct TacticTypeOption {
    TacticUiKind kind;
    uint8_t mode;
    uint8_t defaultSubMode;
    const wchar_t *title;
    const wchar_t *description;
};

static const TacticTypeOption kTacticTypes[] = {
    { TacticUiKind::SplitRegroup, LevelData::kAITacticModeSquadSplitRegroup, 0,
      L"Split / Regroup Squad",
      L"Split surviving agents across separate root chains (0) or regroup them onto the next shared step (1)." },

    { TacticUiKind::EliminateFaction, LevelData::kAITacticModeEliminateFaction, 0,
      L"Eliminate Faction",
      L"Sweep Target Faction across the map, prioritizing the weakest enemy agent first, and advance once eliminated." },

    { TacticUiKind::WaitProximity, LevelData::kAITacticModeWaitProximity, 0,
      L"Wait / Proximity Trigger",
      L"Hold position until all living player agents enter the 15-tile alert perimeter or the timer expires (scaled by AI Eval Cadence)." },

    { TacticUiKind::MoveToLocation, LevelData::kAITacticModeAgentCommand, LevelData::kAITacticCmdGoto,
      L"Move / Drive to Location",
      L"Walk (or drive current car/train) to the designated world coordinates, then advance." },

    { TacticUiKind::FollowTarget, LevelData::kAITacticModeAgentCommand, LevelData::kAITacticCmdFollowEntity,
      L"Follow / Escort Target",
      L"Approach or escort the selected pedestrian or vehicle entity, then advance." },

    { TacticUiKind::BoardVehicle, LevelData::kAITacticModeAgentCommand, LevelData::kAITacticCmdBoardVehicle,
      L"Board Vehicle",
      L"Walk to and enter the selected vehicle, then advance immediately once boarded." },

    { TacticUiKind::ExitVehicle, LevelData::kAITacticModeAgentCommand, LevelData::kAITacticCmdExitVehicle,
      L"Exit Vehicle",
      L"Disembark from the current vehicle and advance to the next step." },

    { TacticUiKind::PlantTimeBomb, LevelData::kAITacticModePlantTimeBomb, 0,
      L"Plant Time Bomb",
      L"Drop and arm a carried Time Bomb at the current location while on foot, then advance. Skips planting if inside a vehicle." },

    { TacticUiKind::AssassinateTarget, LevelData::kAITacticModeAssassinatePed, 0,
      L"Assassinate Target",
      L"Pursue and eliminate the designated pedestrian target across the map, then advance." },

    { TacticUiKind::PersuadeTarget, LevelData::kAITacticModePersuadePed, 0,
      L"Persuade Target",
      L"Approach within 1 tile and persuade the designated pedestrian using the Persuadertron. Requires Equip Persuadertron enabled." },

    { TacticUiKind::DestroyVehicle, LevelData::kAITacticModeDestroyVehicle, 0,
      L"Destroy Vehicle",
      L"Approach and fire weapons at the selected vehicle until it is destroyed, then advance." },

    { TacticUiKind::BoostIpa, LevelData::kAITacticModeAgentCommand, LevelData::kAITacticCmdSetAdrenaline,
      L"Boost IPA Level",
      L"Set agent Adrenaline, Intelligence, Perception, or all three IPA levels (0..255 raw scale), then advance." },

    { TacticUiKind::SelfDestruct, LevelData::kAITacticModeSelfDestruct, 0,
      L"Self-Destruct",
      L"Detonate chest cyberware (V1-V3) and destroy any ridden vehicle. Requires Chest V1-V3; terminal step." }
};

static int findTacticTypeIndex(const LevelData::AITactic &e) {
    TacticUiKind targetKind = TacticUiKind::Unsupported;
    if (e.mode == LevelData::kAITacticModeEliminateFaction) {
        targetKind = TacticUiKind::EliminateFaction;
    } else if (e.mode == LevelData::kAITacticModeWaitProximity) {
        targetKind = TacticUiKind::WaitProximity;
    } else if (e.mode == LevelData::kAITacticModeAgentCommand) {
        if (e.sub_mode == LevelData::kAITacticCmdGoto) {
            targetKind = TacticUiKind::MoveToLocation;
        } else if (e.sub_mode == LevelData::kAITacticCmdFollowEntity) {
            targetKind = TacticUiKind::FollowTarget;
        } else if (e.sub_mode == LevelData::kAITacticCmdBoardVehicle) {
            targetKind = TacticUiKind::BoardVehicle;
        } else if (e.sub_mode == LevelData::kAITacticCmdExitVehicle) {
            targetKind = TacticUiKind::ExitVehicle;
        } else if (e.sub_mode == LevelData::kAITacticCmdSetAdrenaline ||
                   e.sub_mode == LevelData::kAITacticCmdSetIntelligence ||
                   e.sub_mode == LevelData::kAITacticCmdSetPerception ||
                   e.sub_mode == LevelData::kAITacticCmdSetAllIPA) {
            targetKind = TacticUiKind::BoostIpa;
        }
    } else if (e.mode == LevelData::kAITacticModePlantTimeBomb) {
        targetKind = TacticUiKind::PlantTimeBomb;
    } else if (e.mode == LevelData::kAITacticModeAssassinatePed) {
        targetKind = TacticUiKind::AssassinateTarget;
    } else if (e.mode == LevelData::kAITacticModePersuadePed) {
        targetKind = TacticUiKind::PersuadeTarget;
    } else if (e.mode == LevelData::kAITacticModeDestroyVehicle) {
        targetKind = TacticUiKind::DestroyVehicle;
    } else if (e.mode == LevelData::kAITacticModeSquadSplitRegroup) {
        targetKind = TacticUiKind::SplitRegroup;
    } else if (e.mode == LevelData::kAITacticModeSelfDestruct) {
        targetKind = TacticUiKind::SelfDestruct;
    }

    if (targetKind == TacticUiKind::Unsupported) return -1;

    constexpr int count = static_cast<int>(sizeof(kTacticTypes) / sizeof(kTacticTypes[0]));
    for (int i = 0; i < count; ++i) {
        if (kTacticTypes[i].kind == targetKind) {
            return i;
        }
    }
    return -1;
}

struct TargetOption {
    uint8_t id;
    const wchar_t *name;
};

static const TargetOption kTargets[] = {
    { 0, L"Faction 0: Player's Squad" },
    { 1, L"Faction 1: Blue Syndicate" },
    { 2, L"Faction 2: Orange Syndicate" },
    { 3, L"Faction 3: Yellow Syndicate A" },
    { 4, L"Faction 4: Yellow Syndicate B" },
    { 5, L"Faction 5: Purple Syndicate" },
    { 6, L"Faction 6: Grey Syndicate" },
    { 7, L"Faction 7: Cyan Syndicate" }
};

static const wchar_t* getVehicleTypeName(uint8_t type) {
    if (type == rs_knl::Vehicle::kVehicleTypeRegularCar) return L"Car";
    if (type == rs_knl::Vehicle::kVehicleTypePolice) return L"Police Car";
    if (type == rs_knl::Vehicle::kVehicleTypeMedics) return L"Ambulance";
    if (type == rs_knl::Vehicle::kVehicleTypeFireFighter) return L"Firetruck";
    if (type == rs_knl::Vehicle::kVehicleTypeSmallArmored) return L"Small Armored";
    if (type == rs_knl::Vehicle::kVehicleTypeLargeArmored) return L"Large Armored";
    if (type == rs_knl::Vehicle::kVehicleTypeLargeArmoredDamaged) return L"Damaged Armored";
    if (type == rs_knl::Vehicle::kVehicleTypeTrainHead) return L"Train Engine";
    if (type == rs_knl::Vehicle::kVehicleTypeTrainBody) return L"Train Carriage";
    return L"Vehicle";
}

static const wchar_t* getPedTypeName(rs_knl::PedInstance::PedType type) {
    switch (type) {
    case rs_knl::PedInstance::kPedTypeAgent: return L"Agent";
    case rs_knl::PedInstance::kPedTypeGuard: return L"Guard";
    case rs_knl::PedInstance::kPedTypePolice: return L"Police";
    case rs_knl::PedInstance::kPedTypeCriminal: return L"Criminal";
    case rs_knl::PedInstance::kPedTypeCivilian: return L"Civilian";
    default: return L"Ped";
    }
}

static uint16_t decodeVehicleSlotFromParam(uint16_t p1) {
    if (p1 >= 0x5C02 && p1 < 0x5C02 + 64 * 42 && ((p1 - 0x5C02) % 42) == 0) {
        return static_cast<uint16_t>((p1 - 0x5C02) / 42);
    }
    return p1;
}

static uint16_t decodePedSlotFromParam(uint16_t p1) {
    if (p1 >= 2 && p1 < 2 + 256 * 92 && ((p1 - 2) % 92) == 0) {
        return static_cast<uint16_t>((p1 - 2) / 92);
    }
    return 0xFFFFu;
}

struct AiDlgState {
    HWND hTopLevel = nullptr;
    HWND hParent = nullptr;
    HWND hDlg = nullptr;
    WinMapViewport *pViewport = nullptr;
    rs_knl::Mission *pMission = nullptr;
    EditorCommandStack *pCommandStack = nullptr;

    LevelData::AITacticsBlock workingTactics{};
    uint8_t currentFactionId = 1;
    int selectedNodeSlot = -1;
    int activeTab = 0; // 0 = Global Faction Properties, 1 = Faction-Specific Properties
    bool isPopulating = false;
    bool accepted = false;

    // Tab bar buttons
    HWND hBtnTabMissionWide = nullptr;
    HWND hBtnTabFactionSpecific = nullptr;

    // Tab 0: Global Faction Properties controls
    HWND hGroupLoadout = nullptr;
    HWND hStaticCyberLabel = nullptr;
    HWND hComboTechLevel = nullptr;
    HWND hStaticTechDesc = nullptr;
    HWND hStaticWeaponLabel = nullptr;
    HWND hComboEnemyWeapon = nullptr;
    HWND hStaticWeaponNote = nullptr;
    HWND hCheckTimeBomb = nullptr;
    HWND hCheckPersuadertron = nullptr;
    HWND hStaticLoadoutInfo = nullptr;

    HWND hGroupTargeting = nullptr;
    HWND hStaticCadenceLabel = nullptr;
    HWND hEditAiTickInterval = nullptr;
    HWND hStaticCadenceUnit = nullptr;
    HWND hStaticTargetsLabel = nullptr;
    HWND hCheckTargetPlayer = nullptr;
    HWND hCheckTargetRivals = nullptr;
    HWND hCheckTargetPolice = nullptr;
    HWND hCheckTargetGuards = nullptr;
    HWND hCheckTargetCivilians = nullptr;
    HWND hCheckTargetCriminals = nullptr;
    HWND hStaticTargetingInfo = nullptr;

    // Tab 1: Faction-Specific Properties controls
    HWND hStaticFactionLabel = nullptr;
    HWND hComboFaction = nullptr;
    HWND hStaticChainLabel = nullptr;
    HWND hListTactics = nullptr;
    HWND hBtnAddNode = nullptr;
    HWND hBtnNewChain = nullptr;
    HWND hBtnDelNode = nullptr;
    HWND hBtnMoveUp = nullptr;
    HWND hBtnMoveDown = nullptr;
    HWND hBtnClearFaction = nullptr;

    HWND hGroupInspector = nullptr;
    HWND hStaticSlot = nullptr;
    HWND hStaticMode = nullptr;
    HWND hComboMode = nullptr;
    HWND hStaticModeDesc = nullptr;
    HWND hStaticTarget = nullptr;
    HWND hComboTarget = nullptr;
    HWND hStaticP1 = nullptr;
    HWND hEditP1 = nullptr;
    HWND hComboEntity = nullptr;
    HWND hStaticP2 = nullptr;
    HWND hEditP2 = nullptr;
    HWND hStaticP3 = nullptr;
    HWND hEditP3 = nullptr;
    HWND hBtnPickMap = nullptr;
    HWND hBtnPickVehicle = nullptr;
    HWND hStaticWildcardInfo = nullptr;

    HWND hStaticStatus = nullptr;
    HWND hBtnOk = nullptr;
    HWND hBtnCancel = nullptr;
};

static LRESULT CALLBACK StaticLabelSubclass(
    HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    if (uMsg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rc;
        GetClientRect(hWnd, &rc);
        HBRUSH hbr = CreateSolidBrush(kColorDlgBg);
        FillRect(hdc, &rc, hbr);
        DeleteObject(hbr);

        wchar_t text[512] = {};
        GetWindowTextW(hWnd, text, 512);
        if (text[0] != L'\0') {
            HFONT hFont = (HFONT)SendMessageW(hWnd, WM_GETFONT, 0, 0);
            HFONT oldFont = hFont ? (HFONT)SelectObject(hdc, hFont) : nullptr;
            SetBkMode(hdc, TRANSPARENT);
            COLORREF col = (dwRefData != 0) ? static_cast<COLORREF>(dwRefData) : kColorText;
            SetTextColor(hdc, col);
            DrawTextW(hdc, text, -1, &rc, DT_LEFT | DT_WORDBREAK);
            if (oldFont) SelectObject(hdc, oldFont);
        }
        EndPaint(hWnd, &ps);
        return 0;
    }
    if (uMsg == WM_ERASEBKGND) {
        return 1;
    }
    if (uMsg == WM_NCDESTROY) {
        RemoveWindowSubclass(hWnd, StaticLabelSubclass, uIdSubclass);
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

static void ensureClassRegistered(HINSTANCE hInst, WNDPROC proc) {
    if (!s_classRegistered) {
        s_hbrDlgBg = CreateSolidBrush(kColorDlgBg);
        WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
        wc.lpfnWndProc = proc;
        wc.hInstance = hInst;
        wc.hbrBackground = s_hbrDlgBg;
        wc.lpszClassName = L"ReSyndicatedAiTacticsDlgClass";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassExW(&wc);
        s_classRegistered = true;
    }
}

static void populateEntityComboBox(HWND hCombo, rs_knl::Mission *pMission,
                                   bool includePeds, bool includeVehicles,
                                   uint16_t selectedRawParam) {
    if (!hCombo) return;
    ComboBox_ResetContent(hCombo);

    int selectedIdx = -1;
    if (pMission) {
        if (includePeds) {
            for (size_t i = 0; i < pMission->numPeds(); ++i) {
                auto *p = pMission->ped(i);
                if (!p) continue;
                uint16_t raw = static_cast<uint16_t>(2u + p->id() * 92u);
                std::wstring item = std::format(L"Ped #{:03} [{}] at ({}, {}, {})",
                    p->id(), getPedTypeName(p->type()), p->tileX(), p->tileY(), p->tileZ());
                int idx = ComboBox_AddString(hCombo, item.c_str());
                ComboBox_SetItemData(hCombo, idx, static_cast<LPARAM>(raw));
                if (raw == selectedRawParam) {
                    selectedIdx = idx;
                }
            }
        }
        if (includeVehicles) {
            for (size_t i = 0; i < pMission->numVehicles(); ++i) {
                auto *v = pMission->vehicle(i);
                if (!v) continue;
                uint16_t raw = static_cast<uint16_t>(0x5C02u + v->id() * 42u);
                std::wstring item = std::format(L"Vehicle #{:02} [{}] at ({}, {}, {})",
                    v->id(), getVehicleTypeName(v->getType()), v->tileX(), v->tileY(), v->tileZ());
                int idx = ComboBox_AddString(hCombo, item.c_str());
                ComboBox_SetItemData(hCombo, idx, static_cast<LPARAM>(raw));
                if (raw == selectedRawParam || selectedRawParam == v->id()) {
                    selectedIdx = idx;
                }
            }
        }
    }

    if (ComboBox_GetCount(hCombo) == 0) {
        int idx = ComboBox_AddString(hCombo, L"(No matching entities on map)");
        ComboBox_SetItemData(hCombo, idx, 0);
        ComboBox_SetCurSel(hCombo, idx);
        return;
    }

    if (selectedIdx < 0 && selectedRawParam != 0) {
        std::wstring custom = std::format(L"(Unresolved ref #{})", selectedRawParam);
        selectedIdx = ComboBox_AddString(hCombo, custom.c_str());
        ComboBox_SetItemData(hCombo, selectedIdx, static_cast<LPARAM>(selectedRawParam));
    }
    ComboBox_SetCurSel(hCombo, (selectedIdx >= 0) ? selectedIdx : 0);
}

static std::wstring formatNodeLabel(const LevelData::AITactic &e,
                                    int chainNumber, int stepNumber,
                                    uint8_t aiTickInterval) {
    int typeIdx = findTacticTypeIndex(e);
    std::wstring typeTitle;
    if (typeIdx >= 0) {
        typeTitle = kTacticTypes[typeIdx].title;
    } else if (e.mode == 4) {
        typeTitle = L"Unsupported (Mode 4)";
    } else if (e.mode == 1 && e.sub_mode == LevelData::kAITacticCmdHolsterWeapon) {
        typeTitle = L"Holster Weapon";
    } else if (e.mode == 0) {
        typeTitle = L"None";
    } else {
        typeTitle = std::format(L"Unsupported (Mode {})", e.mode);
    }

    uint16_t p1 = rs_utl::READ_LE_UINT16(e.param1);
    uint16_t p2 = rs_utl::READ_LE_UINT16(e.param2);
    uint16_t p3 = rs_utl::READ_LE_UINT16(e.param3);

    std::wstring detail;
    if (e.mode == LevelData::kAITacticModeEliminateFaction) {
        uint16_t tf = (p1 <= 7) ? p1 : 0;
        detail = (tf == 0) ? L" (Player)" : std::format(L" (F{})", tf);
    } else if (e.mode == LevelData::kAITacticModeWaitProximity) {
        if (p1 == 0 || p1 > 100) {
            detail = L" (Proximity, 15t)";
        } else {
            double estSec = static_cast<double>(p1) * std::max<int>(1, aiTickInterval) * 0.096;
            detail = std::format(L" (Timer={}, ~{:.1f}s)", p1, estSec);
        }
    } else if (e.mode == LevelData::kAITacticModeAgentCommand) {
        if (e.sub_mode == LevelData::kAITacticCmdGoto) {
            detail = std::format(L" ({}, {}, {})", p1 / 256, p2 / 256, p3 / 128);
        } else if (e.sub_mode == LevelData::kAITacticCmdFollowEntity) {
            uint16_t pedSlot = decodePedSlotFromParam(p1);
            if (pedSlot != 0xFFFFu) {
                detail = std::format(L" (Ped #{})", pedSlot);
            } else {
                detail = std::format(L" (Veh #{})", decodeVehicleSlotFromParam(p1));
            }
        } else if (e.sub_mode == LevelData::kAITacticCmdBoardVehicle) {
            detail = std::format(L" (Veh #{})", decodeVehicleSlotFromParam(p1));
        } else if (e.sub_mode == LevelData::kAITacticCmdSetAdrenaline) {
            detail = std::format(L" (Adr={})", p2);
        } else if (e.sub_mode == LevelData::kAITacticCmdSetIntelligence) {
            detail = std::format(L" (Int={})", p2);
        } else if (e.sub_mode == LevelData::kAITacticCmdSetPerception) {
            detail = std::format(L" (Perc={})", p2);
        } else if (e.sub_mode == LevelData::kAITacticCmdSetAllIPA) {
            if (p1 == p2 && p2 == p3) {
                detail = std::format(L" (All={})", p2);
            } else {
                detail = std::format(L" (A={}, I={}, P={})", p1, p2, p3);
            }
        }
    } else if (e.mode == LevelData::kAITacticModeAssassinatePed || e.mode == LevelData::kAITacticModePersuadePed) {
        uint16_t pedSlot = decodePedSlotFromParam(p1);
        detail = (pedSlot != 0xFFFFu) ? std::format(L" (Ped #{})", pedSlot) : L" (No Ped)";
    } else if (e.mode == LevelData::kAITacticModeDestroyVehicle) {
        detail = std::format(L" (Veh #{})", decodeVehicleSlotFromParam(p1));
    } else if (e.mode == LevelData::kAITacticModeSquadSplitRegroup) {
        detail = (p1 == 0) ? L" (Split)" : L" (Regroup)";
    }

    if (chainNumber > 0 && stepNumber == 1) {
        return std::format(L"Chain {}: \U0001F6A9 [{}]{}", chainNumber, typeTitle, detail);
    }
    return std::format(L"   \u21B3 [{}]{}", typeTitle, detail);
}

struct FactionListEntry {
    int slot = -1;
    int chainNumber = 0; // 1-based chain index within current faction
    int stepNumber = 0;  // 1-based step index within its chain (1 = chain root)
};

static std::vector<FactionListEntry> getFactionEntries(const LevelData::AITacticsBlock &tactics, uint8_t factionId) {
    std::vector<FactionListEntry> result;
    std::vector<bool> visited(128, false);
    int chainCounter = 0;

    for (int i = 1; i < 128; ++i) {
        const auto &e = tactics.entries[i];
        if (!visited[i] && e.mode > 0 &&
            rs_utl::READ_LE_UINT16(e.prev_tactic) == 0 &&
            (e.faction_id == factionId || (factionId == 255 && e.faction_id == 255))) {
            ++chainCounter;
            int stepCounter = 0;
            int cur = i;
            while (cur > 0 && cur < 128 && !visited[cur] && tactics.entries[cur].mode > 0) {
                visited[cur] = true;
                FactionListEntry entry;
                entry.slot = cur;
                entry.chainNumber = chainCounter;
                entry.stepNumber = ++stepCounter;
                result.push_back(entry);
                cur = rs_utl::READ_LE_UINT16(tactics.entries[cur].next_tactic);
            }
        }
    }

    for (int i = 1; i < 128; ++i) {
        const auto &e = tactics.entries[i];
        if (!visited[i] && e.mode > 0 &&
            (e.faction_id == factionId || (factionId == 255 && e.faction_id == 255))) {
            result.push_back({ i, 0, 0 });
        }
    }
    return result;
}

static std::pair<int, int> findChainStepForSlot(const LevelData::AITacticsBlock &tactics,
                                                uint8_t factionId, int slot) {
    auto entries = getFactionEntries(tactics, factionId);
    for (const auto &entry : entries) {
        if (entry.slot == slot) {
            return { entry.chainNumber, entry.stepNumber };
        }
    }
    return { 0, 0 };
}

static std::vector<int> getSubChainForSlot(const LevelData::AITacticsBlock &tactics, int slot) {
    std::vector<int> subChain;
    if (slot <= 0 || slot >= 128 || tactics.entries[slot].mode == 0) return subChain;

    int root = slot;
    std::vector<bool> backVisited(128, false);
    while (root > 0 && root < 128 && !backVisited[root]) {
        backVisited[root] = true;
        uint16_t prev = rs_utl::READ_LE_UINT16(tactics.entries[root].prev_tactic);
        if (prev == 0 || prev >= 128 || tactics.entries[prev].mode == 0) {
            break;
        }
        root = static_cast<int>(prev);
    }

    int cur = root;
    std::vector<bool> fwdVisited(128, false);
    while (cur > 0 && cur < 128 && !fwdVisited[cur]) {
        fwdVisited[cur] = true;
        subChain.push_back(cur);
        cur = rs_utl::READ_LE_UINT16(tactics.entries[cur].next_tactic);
    }
    return subChain;
}

namespace {

constexpr int kInspectorX = 420;
constexpr int kInspectorW = 384;
constexpr int kParamLabelY = 286;
constexpr int kParamEditY = 304;
constexpr int kPickMapY = 338;
constexpr int kWildcardInfoY = 378;
constexpr int kWildcardInfoH = 140;

static std::wstring utf8ToWide(const std::string &utf8) {
    if (utf8.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) {
        return std::wstring(utf8.begin(), utf8.end());
    }
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), out.data(), len);
    return out;
}

} // namespace

static void updateTechLevelDescription(AiDlgState *pState) {
    if (!pState || !pState->hStaticTechDesc || !pState->hComboTechLevel) return;
    int tier = ComboBox_GetCurSel(pState->hComboTechLevel);
    const wchar_t *desc = L"";
    switch (tier) {
        case 0: desc = L"(No cyberware mods)"; break;
        case 1: desc = L"(All V1 mods across enemy squads)"; break;
        case 2: desc = L"(All V2 mods across enemy squads)"; break;
        case 3: desc = L"(All V3 mods across enemy squads)"; break;
        default: break;
    }
    SetWindowTextW(pState->hStaticTechDesc, desc);
    InvalidateRect(pState->hStaticTechDesc, nullptr, TRUE);
}

static void populateMissionWideFields(AiDlgState *pState) {
    if (!pState) return;
    pState->isPopulating = true;
    const auto &hdr = pState->workingTactics.header;

    int tier = std::clamp<int>(hdr.cyber_tier, 0, 3);
    ComboBox_SetCurSel(pState->hComboTechLevel, tier);
    updateTechLevelDescription(pState);

    if (pState->hComboEnemyWeapon) {
        int count = ComboBox_GetCount(pState->hComboEnemyWeapon);
        int matchedIdx = -1;
        for (int i = 0; i < count; ++i) {
            if (static_cast<int>(ComboBox_GetItemData(pState->hComboEnemyWeapon, i)) == hdr.wpn) {
                matchedIdx = i;
                break;
            }
        }
        if (matchedIdx < 0) {
            std::wstring label = std::format(L"Custom Weapon ID ({})", hdr.wpn);
            matchedIdx = ComboBox_AddString(pState->hComboEnemyWeapon, label.c_str());
            ComboBox_SetItemData(pState->hComboEnemyWeapon, matchedIdx, hdr.wpn);
        }
        ComboBox_SetCurSel(pState->hComboEnemyWeapon, matchedIdx);
    }

    if (pState->hCheckTimeBomb) {
        SendMessageW(pState->hCheckTimeBomb, BM_SETCHECK, (hdr.has_time_bomb != 0) ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    if (pState->hCheckPersuadertron) {
        SendMessageW(pState->hCheckPersuadertron, BM_SETCHECK, (hdr.has_persuadertron != 0) ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    if (pState->hEditAiTickInterval) {
        SetWindowTextW(pState->hEditAiTickInterval, std::to_wstring(hdr.ai_tick_interval).c_str());
    }
    auto setTargetCheck = [](HWND hChk, uint8_t mask, uint8_t bit) {
        if (hChk) SendMessageW(hChk, BM_SETCHECK, (mask & bit) ? BST_CHECKED : BST_UNCHECKED, 0);
    };
    setTargetCheck(pState->hCheckTargetPlayer, hdr.enemy_target_mask, LevelData::kAITargetPlayer);
    setTargetCheck(pState->hCheckTargetRivals, hdr.enemy_target_mask, LevelData::kAITargetRivals);
    setTargetCheck(pState->hCheckTargetPolice, hdr.enemy_target_mask, LevelData::kAITargetPolice);
    setTargetCheck(pState->hCheckTargetGuards, hdr.enemy_target_mask, LevelData::kAITargetGuards);
    setTargetCheck(pState->hCheckTargetCivilians, hdr.enemy_target_mask, LevelData::kAITargetCivilians);
    setTargetCheck(pState->hCheckTargetCriminals, hdr.enemy_target_mask, LevelData::kAITargetCriminals);

    pState->isPopulating = false;
}

static void saveMissionWideToHeader(AiDlgState *pState) {
    if (!pState || pState->isPopulating) return;
    auto &hdr = pState->workingTactics.header;
    hdr.peds_per_squad = 8;

    int tier = ComboBox_GetCurSel(pState->hComboTechLevel);
    hdr.cyber_tier = static_cast<uint8_t>(std::clamp(tier, 0, 3));

    if (pState->hComboEnemyWeapon) {
        int sel = ComboBox_GetCurSel(pState->hComboEnemyWeapon);
        int wpnCode = (sel >= 0) ? static_cast<int>(ComboBox_GetItemData(pState->hComboEnemyWeapon, sel)) : 0;
        hdr.wpn = static_cast<uint8_t>(std::clamp(wpnCode, 0, 255));
    }
    if (pState->hCheckTimeBomb) {
        hdr.has_time_bomb = (SendMessageW(pState->hCheckTimeBomb, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
    }
    if (pState->hCheckPersuadertron) {
        hdr.has_persuadertron = (SendMessageW(pState->hCheckPersuadertron, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
    }
    if (pState->hEditAiTickInterval) {
        wchar_t buf[64] = {};
        GetWindowTextW(pState->hEditAiTickInterval, buf, 64);
        hdr.ai_tick_interval = static_cast<uint8_t>(std::clamp(_wtoi(buf), 0, 255));
    }
    uint8_t mask = 0;
    auto readTargetBit = [&](HWND hChk, uint8_t bit) {
        if (hChk && SendMessageW(hChk, BM_GETCHECK, 0, 0) == BST_CHECKED) {
            mask |= bit;
        }
    };
    readTargetBit(pState->hCheckTargetPlayer, LevelData::kAITargetPlayer);
    readTargetBit(pState->hCheckTargetRivals, LevelData::kAITargetRivals);
    readTargetBit(pState->hCheckTargetPolice, LevelData::kAITargetPolice);
    readTargetBit(pState->hCheckTargetGuards, LevelData::kAITargetGuards);
    readTargetBit(pState->hCheckTargetCivilians, LevelData::kAITargetCivilians);
    readTargetBit(pState->hCheckTargetCriminals, LevelData::kAITargetCriminals);
    hdr.enemy_target_mask = mask;
}

static void rebuildModeCombo(HWND hComboMode, const LevelData::AITactic *pEntry) {
    if (!hComboMode) return;
    ComboBox_ResetContent(hComboMode);
    int baseCount = static_cast<int>(sizeof(kTacticTypes) / sizeof(kTacticTypes[0]));
    for (int i = 0; i < baseCount; ++i) {
        int idx = ComboBox_AddString(hComboMode, kTacticTypes[i].title);
        ComboBox_SetItemData(hComboMode, idx, static_cast<LPARAM>(i));
    }
    int selIdx = 0;
    if (pEntry) {
        int match = findTacticTypeIndex(*pEntry);
        if (match >= 0) {
            selIdx = match;
        } else {
            std::wstring unsupportedLabel = (pEntry->mode == 4)
                ? L"Unsupported (Mode 4 - Objectives)"
                : ((pEntry->mode == 1 && pEntry->sub_mode == LevelData::kAITacticCmdHolsterWeapon)
                    ? L"Holster Weapon (Mode 1, Op 11)"
                    : std::format(L"Unsupported (Mode {}, Op {})", pEntry->mode, pEntry->sub_mode));
            selIdx = ComboBox_AddString(hComboMode, unsupportedLabel.c_str());
            ComboBox_SetItemData(hComboMode, selIdx, static_cast<LPARAM>(-1));
        }
    }
    ComboBox_SetCurSel(hComboMode, selIdx);
}

static void updateInspectorFromNode(AiDlgState *pState, int slot) {
    if (!pState || !pState->hGroupInspector) return;
    pState->isPopulating = true;

    bool showWildcardInfo = (pState->currentFactionId == LevelData::kAIFactionWildcard);
    if (pState->hStaticWildcardInfo) {
        ShowWindow(pState->hStaticWildcardInfo, showWildcardInfo ? SW_SHOW : SW_HIDE);
        if (showWildcardInfo) {
            InvalidateRect(pState->hStaticWildcardInfo, nullptr, TRUE);
        }
    }

    auto hideAllParamControls = [&]() {
        ShowWindow(pState->hStaticTarget, SW_HIDE);
        ShowWindow(pState->hComboTarget, SW_HIDE);
        ShowWindow(pState->hStaticP1, SW_HIDE);
        ShowWindow(pState->hEditP1, SW_HIDE);
        ShowWindow(pState->hComboEntity, SW_HIDE);
        ShowWindow(pState->hStaticP2, SW_HIDE);
        ShowWindow(pState->hEditP2, SW_HIDE);
        ShowWindow(pState->hStaticP3, SW_HIDE);
        ShowWindow(pState->hEditP3, SW_HIDE);
        ShowWindow(pState->hBtnPickMap, SW_HIDE);
        ShowWindow(pState->hBtnPickVehicle, SW_HIDE);
    };

    if (slot <= 0 || slot >= 128) {
        SetWindowTextW(pState->hStaticSlot, L"No Tactic Step Selected");
        SetWindowTextW(pState->hStaticModeDesc, L"");

        ShowWindow(pState->hStaticMode, SW_HIDE);
        ShowWindow(pState->hComboMode, SW_HIDE);
        ShowWindow(pState->hStaticModeDesc, SW_HIDE);
        hideAllParamControls();

        RECT rcInspector = { 404, 90, 822, 572 };
        InvalidateRect(pState->hDlg, &rcInspector, TRUE);
        pState->isPopulating = false;
        return;
    }

    const auto &e = pState->workingTactics.entries[slot];
    std::wstring facLabel = (e.faction_id == LevelData::kAIFactionWildcard)
        ? L"Wildcard 255"
        : std::format(L"Faction {}", e.faction_id);
    auto [chainNum, stepNum] = findChainStepForSlot(pState->workingTactics, pState->currentFactionId, slot);
    std::wstring headerText;
    if (chainNum > 0 && stepNum == 1) {
        headerText = std::format(L"Chain {}, Step {} ({}) \U0001F6A9 Chain Start", chainNum, stepNum, facLabel);
    } else if (chainNum > 0) {
        headerText = std::format(L"Chain {}, Step {} ({})", chainNum, stepNum, facLabel);
    } else {
        headerText = std::format(L"Unlinked Tactic Step ({})", facLabel);
    }
    SetWindowTextW(pState->hStaticSlot, headerText.c_str());

    ShowWindow(pState->hStaticSlot, SW_SHOW);
    ShowWindow(pState->hStaticMode, SW_SHOW);
    ShowWindow(pState->hComboMode, SW_SHOW);
    ShowWindow(pState->hStaticModeDesc, SW_SHOW);

    EnableWindow(pState->hComboMode, TRUE);

    rebuildModeCombo(pState->hComboMode, &e);
    int typeIdx = findTacticTypeIndex(e);
    TacticUiKind kind = (typeIdx >= 0) ? kTacticTypes[typeIdx].kind : TacticUiKind::Unsupported;

    uint16_t p1 = rs_utl::READ_LE_UINT16(e.param1);
    uint16_t p2 = rs_utl::READ_LE_UINT16(e.param2);
    uint16_t p3 = rs_utl::READ_LE_UINT16(e.param3);

    if (typeIdx >= 0) {
        SetWindowTextW(pState->hStaticModeDesc, kTacticTypes[typeIdx].description);
    } else if (e.mode == 4) {
        SetWindowTextW(pState->hStaticModeDesc, L"Unsupported Mode 4 node (agents hold ground). Select a supported Tactic Type to replace.");
    } else {
        SetWindowTextW(pState->hStaticModeDesc, L"Unsupported legacy tactic step. Raw bytes are preserved unless Tactic Type is changed.");
    }
    InvalidateRect(pState->hStaticModeDesc, nullptr, TRUE);
    UpdateWindow(pState->hStaticModeDesc);

    hideAllParamControls();

    switch (kind) {
    case TacticUiKind::EliminateFaction: {
        SetWindowTextW(pState->hStaticTarget, L"Target Faction:");
        ShowWindow(pState->hStaticTarget, SW_SHOW);
        ShowWindow(pState->hComboTarget, SW_SHOW);
        EnableWindow(pState->hComboTarget, TRUE);

        uint8_t activeTarget = (p1 <= 7) ? static_cast<uint8_t>(p1) : 0;
        ComboBox_ResetContent(pState->hComboTarget);
        int targetSel = 0;
        for (const auto &t : kTargets) {
            int idx = ComboBox_AddString(pState->hComboTarget, t.name);
            ComboBox_SetItemData(pState->hComboTarget, idx, t.id);
            if (t.id == activeTarget) targetSel = idx;
        }
        ComboBox_SetCurSel(pState->hComboTarget, targetSel);
        break;
    }

    case TacticUiKind::WaitProximity: {
        SetWindowTextW(pState->hStaticTarget, L"Wait Behavior:");
        ShowWindow(pState->hStaticTarget, SW_SHOW);
        ShowWindow(pState->hComboTarget, SW_SHOW);
        EnableWindow(pState->hComboTarget, TRUE);

        bool timed = (p1 >= 1 && p1 <= 100);
        ComboBox_ResetContent(pState->hComboTarget);
        int iProx = ComboBox_AddString(pState->hComboTarget, L"Proximity Only (15-tile alert perimeter)");
        ComboBox_SetItemData(pState->hComboTarget, iProx, 0);
        int iTimed = ComboBox_AddString(pState->hComboTarget, L"Timed + Proximity (timer or 15-tile breach)");
        ComboBox_SetItemData(pState->hComboTarget, iTimed, 1);
        ComboBox_SetCurSel(pState->hComboTarget, timed ? iTimed : iProx);

        if (timed) {
            uint8_t cadence = pState->workingTactics.header.ai_tick_interval;
            double estSec = static_cast<double>(p1) * std::max<int>(1, cadence) * 0.096;

            SetWindowTextW(pState->hStaticP1, L"Timer (1-100):");
            SetWindowPos(pState->hStaticP1, nullptr, kInspectorX, kParamLabelY, 200, 16, SWP_NOZORDER);
            ShowWindow(pState->hStaticP1, SW_SHOW);
            SetWindowPos(pState->hEditP1, nullptr, kInspectorX, kParamEditY, 120, 24, SWP_NOZORDER);
            SetWindowTextW(pState->hEditP1, std::to_wstring(p1).c_str());
            ShowWindow(pState->hEditP1, SW_SHOW);

            SetWindowTextW(pState->hStaticP2,
                std::format(L"~{:.1f}s at Eval Cadence {} (fixed 15t perimeter)", estSec, cadence).c_str());
            SetWindowPos(pState->hStaticP2, nullptr, kInspectorX + 132, kParamEditY, kInspectorW - 132, 34, SWP_NOZORDER);
            ShowWindow(pState->hStaticP2, SW_SHOW);
        } else {
            SetWindowTextW(pState->hStaticP2,
                L"Waits indefinitely until all living player agents enter the fixed 15-tile alert perimeter.");
            SetWindowPos(pState->hStaticP2, nullptr, kInspectorX, kParamLabelY, kInspectorW, 34, SWP_NOZORDER);
            ShowWindow(pState->hStaticP2, SW_SHOW);
        }
        break;
    }

    case TacticUiKind::MoveToLocation: {
        SetWindowTextW(pState->hStaticP1, L"X Coord:");
        SetWindowPos(pState->hStaticP1, nullptr, kInspectorX, kParamLabelY, 122, 16, SWP_NOZORDER);
        ShowWindow(pState->hStaticP1, SW_SHOW);
        SetWindowPos(pState->hEditP1, nullptr, kInspectorX, kParamEditY, 118, 24, SWP_NOZORDER);
        SetWindowTextW(pState->hEditP1, std::to_wstring(p1).c_str());
        ShowWindow(pState->hEditP1, SW_SHOW);

        SetWindowTextW(pState->hStaticP2, L"Y Coord:");
        SetWindowPos(pState->hStaticP2, nullptr, kInspectorX + 132, kParamLabelY, 122, 16, SWP_NOZORDER);
        ShowWindow(pState->hStaticP2, SW_SHOW);
        SetWindowPos(pState->hEditP2, nullptr, kInspectorX + 132, kParamEditY, 118, 24, SWP_NOZORDER);
        SetWindowTextW(pState->hEditP2, std::to_wstring(p2).c_str());
        ShowWindow(pState->hEditP2, SW_SHOW);

        SetWindowTextW(pState->hStaticP3, L"Z Coord:");
        SetWindowPos(pState->hStaticP3, nullptr, kInspectorX + 264, kParamLabelY, 120, 16, SWP_NOZORDER);
        ShowWindow(pState->hStaticP3, SW_SHOW);
        SetWindowPos(pState->hEditP3, nullptr, kInspectorX + 264, kParamEditY, 120, 24, SWP_NOZORDER);
        SetWindowTextW(pState->hEditP3, std::to_wstring(p3).c_str());
        ShowWindow(pState->hEditP3, SW_SHOW);

        SetWindowTextW(pState->hBtnPickMap, L"\U0001F3AF Pick Destination Coords from Map Viewport");
        SetWindowPos(pState->hBtnPickMap, nullptr, kInspectorX, kPickMapY, kInspectorW, 26, SWP_NOZORDER);
        ShowWindow(pState->hBtnPickMap, SW_SHOW);
        break;
    }

    case TacticUiKind::FollowTarget: {
        SetWindowTextW(pState->hStaticP1, L"Target Ped or Vehicle:");
        SetWindowPos(pState->hStaticP1, nullptr, kInspectorX, kParamLabelY, kInspectorW, 16, SWP_NOZORDER);
        ShowWindow(pState->hStaticP1, SW_SHOW);
        SetWindowPos(pState->hComboEntity, nullptr, kInspectorX, kParamEditY, kInspectorW, 220, SWP_NOZORDER);
        populateEntityComboBox(pState->hComboEntity, pState->pMission, true, true, p1);
        ShowWindow(pState->hComboEntity, SW_SHOW);

        SetWindowTextW(pState->hBtnPickMap, L"\U0001F3AF Pick Ped from Map");
        SetWindowPos(pState->hBtnPickMap, nullptr, kInspectorX, kPickMapY, 188, 26, SWP_NOZORDER);
        ShowWindow(pState->hBtnPickMap, SW_SHOW);

        SetWindowTextW(pState->hBtnPickVehicle, L"\U0001F3AF Pick Vehicle from Map");
        SetWindowPos(pState->hBtnPickVehicle, nullptr, kInspectorX + 196, kPickMapY, 188, 26, SWP_NOZORDER);
        ShowWindow(pState->hBtnPickVehicle, SW_SHOW);
        break;
    }

    case TacticUiKind::BoardVehicle:
    case TacticUiKind::DestroyVehicle: {
        SetWindowTextW(pState->hStaticP1, L"Target Vehicle:");
        SetWindowPos(pState->hStaticP1, nullptr, kInspectorX, kParamLabelY, kInspectorW, 16, SWP_NOZORDER);
        ShowWindow(pState->hStaticP1, SW_SHOW);
        SetWindowPos(pState->hComboEntity, nullptr, kInspectorX, kParamEditY, kInspectorW, 220, SWP_NOZORDER);
        populateEntityComboBox(pState->hComboEntity, pState->pMission, false, true, p1);
        ShowWindow(pState->hComboEntity, SW_SHOW);

        SetWindowTextW(pState->hBtnPickVehicle, L"\U0001F3AF Pick Target Vehicle from Map Viewport");
        SetWindowPos(pState->hBtnPickVehicle, nullptr, kInspectorX, kPickMapY, kInspectorW, 26, SWP_NOZORDER);
        ShowWindow(pState->hBtnPickVehicle, SW_SHOW);
        break;
    }

    case TacticUiKind::AssassinateTarget:
    case TacticUiKind::PersuadeTarget: {
        SetWindowTextW(pState->hStaticP1, L"Target Pedestrian:");
        SetWindowPos(pState->hStaticP1, nullptr, kInspectorX, kParamLabelY, kInspectorW, 16, SWP_NOZORDER);
        ShowWindow(pState->hStaticP1, SW_SHOW);
        SetWindowPos(pState->hComboEntity, nullptr, kInspectorX, kParamEditY, kInspectorW, 220, SWP_NOZORDER);
        populateEntityComboBox(pState->hComboEntity, pState->pMission, true, false, p1);
        ShowWindow(pState->hComboEntity, SW_SHOW);

        SetWindowTextW(pState->hBtnPickMap, L"\U0001F3AF Pick Target Pedestrian from Map Viewport");
        SetWindowPos(pState->hBtnPickMap, nullptr, kInspectorX, kPickMapY, kInspectorW, 26, SWP_NOZORDER);
        ShowWindow(pState->hBtnPickMap, SW_SHOW);
        break;
    }

    case TacticUiKind::BoostIpa: {
        SetWindowTextW(pState->hStaticTarget, L"IPA Attribute:");
        ShowWindow(pState->hStaticTarget, SW_SHOW);
        ShowWindow(pState->hComboTarget, SW_SHOW);
        EnableWindow(pState->hComboTarget, TRUE);

        ComboBox_ResetContent(pState->hComboTarget);
        struct StimOpt { uint8_t sub; const wchar_t *name; };
        const StimOpt stims[] = {
            { LevelData::kAITacticCmdSetAdrenaline,   L"Adrenaline Boost" },
            { LevelData::kAITacticCmdSetIntelligence, L"Intelligence Boost" },
            { LevelData::kAITacticCmdSetPerception,   L"Perception Boost" },
            { LevelData::kAITacticCmdSetAllIPA,       L"Boost All Three IPA Attributes" }
        };
        int selStim = 0;
        for (int i = 0; i < 4; ++i) {
            int idx = ComboBox_AddString(pState->hComboTarget, stims[i].name);
            ComboBox_SetItemData(pState->hComboTarget, idx, stims[i].sub);
            if (e.sub_mode == stims[i].sub) selStim = idx;
        }
        ComboBox_SetCurSel(pState->hComboTarget, selStim);

        if (e.sub_mode == LevelData::kAITacticCmdSetAllIPA) {
            SetWindowTextW(pState->hStaticP1, L"Adrenaline (0-255):");
            SetWindowPos(pState->hStaticP1, nullptr, kInspectorX, kParamLabelY, 122, 16, SWP_NOZORDER);
            ShowWindow(pState->hStaticP1, SW_SHOW);
            SetWindowPos(pState->hEditP1, nullptr, kInspectorX, kParamEditY, 118, 24, SWP_NOZORDER);
            SetWindowTextW(pState->hEditP1, std::to_wstring(p1).c_str());
            ShowWindow(pState->hEditP1, SW_SHOW);

            SetWindowTextW(pState->hStaticP2, L"Intelligence (0-255):");
            SetWindowPos(pState->hStaticP2, nullptr, kInspectorX + 132, kParamLabelY, 122, 16, SWP_NOZORDER);
            ShowWindow(pState->hStaticP2, SW_SHOW);
            SetWindowPos(pState->hEditP2, nullptr, kInspectorX + 132, kParamEditY, 118, 24, SWP_NOZORDER);
            SetWindowTextW(pState->hEditP2, std::to_wstring(p2).c_str());
            ShowWindow(pState->hEditP2, SW_SHOW);

            SetWindowTextW(pState->hStaticP3, L"Perception (0-255):");
            SetWindowPos(pState->hStaticP3, nullptr, kInspectorX + 264, kParamLabelY, 120, 16, SWP_NOZORDER);
            ShowWindow(pState->hStaticP3, SW_SHOW);
            SetWindowPos(pState->hEditP3, nullptr, kInspectorX + 264, kParamEditY, 120, 24, SWP_NOZORDER);
            SetWindowTextW(pState->hEditP3, std::to_wstring(p3).c_str());
            ShowWindow(pState->hEditP3, SW_SHOW);
        } else {
            SetWindowTextW(pState->hStaticP2, L"Target Level (0-255):");
            SetWindowPos(pState->hStaticP2, nullptr, kInspectorX, kParamLabelY, kInspectorW, 16, SWP_NOZORDER);
            ShowWindow(pState->hStaticP2, SW_SHOW);
            SetWindowPos(pState->hEditP2, nullptr, kInspectorX, kParamEditY, 140, 24, SWP_NOZORDER);
            SetWindowTextW(pState->hEditP2, std::to_wstring(p2).c_str());
            ShowWindow(pState->hEditP2, SW_SHOW);
        }
        break;
    }

    case TacticUiKind::SplitRegroup: {
        SetWindowTextW(pState->hStaticTarget, L"Squad Control Mode:");
        ShowWindow(pState->hStaticTarget, SW_SHOW);
        ShowWindow(pState->hComboTarget, SW_SHOW);
        EnableWindow(pState->hComboTarget, TRUE);

        ComboBox_ResetContent(pState->hComboTarget);
        int iSplit = ComboBox_AddString(pState->hComboTarget, L"Split Squad (each surviving agent claims an unused chain)");
        ComboBox_SetItemData(pState->hComboTarget, iSplit, 0);
        int iRegroup = ComboBox_AddString(pState->hComboTarget, L"Regroup Squad (reunite onto shared chain)");
        ComboBox_SetItemData(pState->hComboTarget, iRegroup, 1);
        ComboBox_SetCurSel(pState->hComboTarget, (p1 == 0) ? iSplit : iRegroup);
        break;
    }

    case TacticUiKind::ExitVehicle:
    case TacticUiKind::PlantTimeBomb:
    case TacticUiKind::SelfDestruct:
    case TacticUiKind::Unsupported:
        break;
    }

    RECT rcInspector = { 404, 90, 822, 572 };
    InvalidateRect(pState->hDlg, &rcInspector, TRUE);

    pState->isPopulating = false;
}

static void saveInspectorToNode(AiDlgState *pState);
static void refreshTacticsList(AiDlgState *pState, int preferredSelectSlot);

static void switchTab(AiDlgState *pState, int newTab) {
    if (!pState) return;
    if (pState->activeTab == 0) {
        saveMissionWideToHeader(pState);
    } else if (pState->activeTab == 1) {
        saveInspectorToNode(pState);
    }
    pState->activeTab = newTab;

    const int swTab0 = (newTab == 0) ? SW_SHOW : SW_HIDE;
    const int swTab1 = (newTab == 1) ? SW_SHOW : SW_HIDE;

    HWND tab0Ctrls[] = {
        pState->hGroupLoadout, pState->hStaticCyberLabel, pState->hComboTechLevel, pState->hStaticTechDesc,
        pState->hStaticWeaponLabel, pState->hComboEnemyWeapon, pState->hStaticWeaponNote,
        pState->hCheckTimeBomb, pState->hCheckPersuadertron, pState->hStaticLoadoutInfo,
        pState->hGroupTargeting, pState->hStaticCadenceLabel, pState->hEditAiTickInterval,
        pState->hStaticCadenceUnit, pState->hStaticTargetsLabel,
        pState->hCheckTargetPlayer, pState->hCheckTargetRivals, pState->hCheckTargetPolice,
        pState->hCheckTargetGuards, pState->hCheckTargetCivilians, pState->hCheckTargetCriminals,
        pState->hStaticTargetingInfo
    };
    for (HWND h : tab0Ctrls) {
        if (h) ShowWindow(h, swTab0);
    }

    HWND tab1Ctrls[] = {
        pState->hStaticFactionLabel, pState->hComboFaction, pState->hStaticChainLabel, pState->hListTactics,
        pState->hBtnAddNode, pState->hBtnNewChain, pState->hBtnDelNode,
        pState->hBtnMoveUp, pState->hBtnMoveDown, pState->hBtnClearFaction,
        pState->hGroupInspector, pState->hStaticSlot
    };
    for (HWND h : tab1Ctrls) {
        if (h) ShowWindow(h, swTab1);
    }

    if (newTab == 1) {
        refreshTacticsList(pState, pState->selectedNodeSlot);
    } else {
        HWND inspCtrls[] = {
            pState->hStaticMode, pState->hComboMode, pState->hStaticModeDesc,
            pState->hStaticTarget, pState->hComboTarget,
            pState->hStaticP1, pState->hEditP1, pState->hComboEntity,
            pState->hStaticP2, pState->hEditP2,
            pState->hStaticP3, pState->hEditP3,
            pState->hBtnPickMap, pState->hBtnPickVehicle,
            pState->hStaticWildcardInfo
        };
        for (HWND h : inspCtrls) {
            if (h) ShowWindow(h, SW_HIDE);
        }
    }

    if (pState->hBtnTabMissionWide) InvalidateRect(pState->hBtnTabMissionWide, nullptr, TRUE);
    if (pState->hBtnTabFactionSpecific) InvalidateRect(pState->hBtnTabFactionSpecific, nullptr, TRUE);
    InvalidateRect(pState->hDlg, nullptr, TRUE);
    UpdateWindow(pState->hDlg);
}

static void updateTacticsListHorizontalExtent(HWND hList) {
    if (!hList) return;
    HDC hdc = GetDC(hList);
    if (!hdc) return;
    HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hList, WM_GETFONT, 0, 0));
    HFONT oldFont = hFont ? static_cast<HFONT>(SelectObject(hdc, hFont)) : nullptr;

    int maxW = 0;
    int count = ListBox_GetCount(hList);
    for (int i = 0; i < count; ++i) {
        int len = ListBox_GetTextLen(hList, i);
        if (len <= 0) continue;
        std::wstring text(static_cast<size_t>(len), L'\0');
        ListBox_GetText(hList, i, &text[0]);
        SIZE sz{};
        if (GetTextExtentPoint32W(hdc, text.c_str(), len, &sz) && sz.cx > maxW) {
            maxW = sz.cx;
        }
    }
    if (oldFont) SelectObject(hdc, oldFont);
    ReleaseDC(hList, hdc);

    SendMessageW(hList, LB_SETHORIZONTALEXTENT, static_cast<WPARAM>(maxW + 12), 0);
}

static void updateSelectedChainLabel(AiDlgState *pState) {
    if (!pState || !pState->hListTactics || pState->isPopulating ||
        pState->selectedNodeSlot <= 0 || pState->selectedNodeSlot >= 128) {
        return;
    }
    int curSel = ListBox_GetCurSel(pState->hListTactics);
    if (curSel < 0) return;

    auto [chainNumber, stepNumber] = findChainStepForSlot(pState->workingTactics, pState->currentFactionId, pState->selectedNodeSlot);

    const auto &e = pState->workingTactics.entries[pState->selectedNodeSlot];
    std::wstring label = formatNodeLabel(e, chainNumber, stepNumber,
                                         pState->workingTactics.header.ai_tick_interval);
    pState->isPopulating = true;
    ListBox_DeleteString(pState->hListTactics, curSel);
    int idx = ListBox_InsertString(pState->hListTactics, curSel, label.c_str());
    ListBox_SetItemData(pState->hListTactics, idx, pState->selectedNodeSlot);
    ListBox_SetCurSel(pState->hListTactics, idx);
    updateTacticsListHorizontalExtent(pState->hListTactics);
    pState->isPopulating = false;
}

static void updateChainButtonsState(AiDlgState *pState) {
    if (!pState) return;
    bool hasChains = (pState->hListTactics && ListBox_GetCount(pState->hListTactics) > 0);
    bool hasSelection = (hasChains && pState->selectedNodeSlot > 0 && pState->selectedNodeSlot < 128);

    if (pState->hBtnAddNode) EnableWindow(pState->hBtnAddNode, hasSelection ? TRUE : FALSE);
    if (pState->hBtnDelNode) EnableWindow(pState->hBtnDelNode, hasSelection ? TRUE : FALSE);
    if (pState->hBtnClearFaction) EnableWindow(pState->hBtnClearFaction, hasChains ? TRUE : FALSE);

    bool canMoveUp = false;
    bool canMoveDown = false;
    if (hasSelection) {
        auto subChain = getSubChainForSlot(pState->workingTactics, pState->selectedNodeSlot);
        for (size_t i = 0; i < subChain.size(); ++i) {
            if (subChain[i] == pState->selectedNodeSlot) {
                canMoveUp = (i > 0);
                canMoveDown = (i + 1 < subChain.size());
                break;
            }
        }
    }
    if (pState->hBtnMoveUp) EnableWindow(pState->hBtnMoveUp, canMoveUp ? TRUE : FALSE);
    if (pState->hBtnMoveDown) EnableWindow(pState->hBtnMoveDown, canMoveDown ? TRUE : FALSE);
}

static void refreshTacticsList(AiDlgState *pState, int preferredSelectSlot = -1) {
    if (!pState || !pState->hListTactics) return;
    pState->isPopulating = true;
    ListBox_ResetContent(pState->hListTactics);

    auto entries = getFactionEntries(pState->workingTactics, pState->currentFactionId);
    int selectIdx = -1;

    for (size_t i = 0; i < entries.size(); ++i) {
        int slot = entries[i].slot;
        const auto &e = pState->workingTactics.entries[slot];
        std::wstring label = formatNodeLabel(e, entries[i].chainNumber, entries[i].stepNumber,
                                             pState->workingTactics.header.ai_tick_interval);
        int idx = ListBox_AddString(pState->hListTactics, label.c_str());
        ListBox_SetItemData(pState->hListTactics, idx, slot);

        if (slot == preferredSelectSlot || (preferredSelectSlot == -1 && i == 0)) {
            selectIdx = idx;
        }
    }

    if (selectIdx >= 0) {
        ListBox_SetCurSel(pState->hListTactics, selectIdx);
        pState->selectedNodeSlot = static_cast<int>(ListBox_GetItemData(pState->hListTactics, selectIdx));
    } else {
        pState->selectedNodeSlot = -1;
    }
    updateTacticsListHorizontalExtent(pState->hListTactics);

    size_t totalActive = 0;
    for (int i = 1; i < 128; ++i) {
        if (pState->workingTactics.entries[i].mode > 0) {
            totalActive++;
        }
    }
    std::wstring statusStr;
    if (pState->currentFactionId == 255) {
        statusStr = std::format(L"Total Mission Tactics: {} / 127", totalActive);
    } else {
        int agentCount = pState->pMission ? pState->pMission->countFactionAgents(pState->currentFactionId) : 0;
        statusStr = std::format(L"Placed Agents: {} / 8    Total Mission Tactics: {} / 127",
                                agentCount, totalActive);
    }
    SetWindowTextW(pState->hStaticStatus, statusStr.c_str());

    pState->isPopulating = false;
    updateInspectorFromNode(pState, pState->selectedNodeSlot);
    updateChainButtonsState(pState);
}

static void saveInspectorToNode(AiDlgState *pState) {
    if (!pState || pState->isPopulating || pState->selectedNodeSlot <= 0 || pState->selectedNodeSlot >= 128) return;

    auto &e = pState->workingTactics.entries[pState->selectedNodeSlot];

    int modeSel = ComboBox_GetCurSel(pState->hComboMode);
    int typeIdx = (modeSel >= 0) ? static_cast<int>(ComboBox_GetItemData(pState->hComboMode, modeSel)) : -1;

    if (typeIdx >= 0 && typeIdx < static_cast<int>(sizeof(kTacticTypes) / sizeof(kTacticTypes[0]))) {
        const auto &tOpt = kTacticTypes[typeIdx];
        e.mode = tOpt.mode;
        e.sub_mode = tOpt.defaultSubMode;
        e.sub_filter = 0;

        auto readEditU16 = [](HWND hEdit, int minVal = 0, int maxVal = 65535) -> uint16_t {
            wchar_t buf[64] = {};
            GetWindowTextW(hEdit, buf, 64);
            return static_cast<uint16_t>(std::clamp(_wtoi(buf), minVal, maxVal));
        };

        auto readTargetData = [&]() -> uint16_t {
            int sel = ComboBox_GetCurSel(pState->hComboTarget);
            return (sel >= 0) ? static_cast<uint16_t>(ComboBox_GetItemData(pState->hComboTarget, sel)) : 0;
        };

        auto readEntityData = [&]() -> uint16_t {
            int sel = ComboBox_GetCurSel(pState->hComboEntity);
            return (sel >= 0) ? static_cast<uint16_t>(ComboBox_GetItemData(pState->hComboEntity, sel)) : 0;
        };

        uint16_t p1 = 0, p2 = 0, p3 = 0;
        switch (tOpt.kind) {
        case TacticUiKind::EliminateFaction:
            p1 = std::min<uint16_t>(readTargetData(), 7);
            break;

        case TacticUiKind::WaitProximity: {
            bool timed = (readTargetData() == 1);
            if (timed) {
                p1 = readEditU16(pState->hEditP1, 1, 100);
                uint8_t cadence = pState->workingTactics.header.ai_tick_interval;
                double estSec = static_cast<double>(p1) * std::max<int>(1, cadence) * 0.096;
                SetWindowTextW(pState->hStaticP2,
                    std::format(L"~{:.1f}s at Eval Cadence {} (fixed 15t perimeter)", estSec, cadence).c_str());
                InvalidateRect(pState->hStaticP2, nullptr, TRUE);
            } else {
                p1 = 200;
            }
            p2 = 0;
            break;
        }

        case TacticUiKind::MoveToLocation:
            p1 = readEditU16(pState->hEditP1, 0, 32767);
            p2 = readEditU16(pState->hEditP2, 0, 32767);
            p3 = readEditU16(pState->hEditP3, 0, 32767);
            break;

        case TacticUiKind::FollowTarget:
        case TacticUiKind::BoardVehicle:
        case TacticUiKind::AssassinateTarget:
        case TacticUiKind::PersuadeTarget:
        case TacticUiKind::DestroyVehicle:
            p1 = readEntityData();
            break;

        case TacticUiKind::BoostIpa:
            e.sub_mode = static_cast<uint8_t>(readTargetData());
            if (e.sub_mode == LevelData::kAITacticCmdSetAllIPA) {
                p1 = readEditU16(pState->hEditP1, 0, 255);
                p2 = readEditU16(pState->hEditP2, 0, 255);
                p3 = readEditU16(pState->hEditP3, 0, 255);
            } else {
                p2 = readEditU16(pState->hEditP2, 0, 255);
            }
            break;

        case TacticUiKind::SplitRegroup:
            p1 = (readTargetData() != 0) ? 1 : 0;
            break;

        case TacticUiKind::ExitVehicle:
        case TacticUiKind::PlantTimeBomb:
        case TacticUiKind::SelfDestruct:
        case TacticUiKind::Unsupported:
            break;
        }

        rs_utl::WRITE_LE_UINT16(e.param1, p1);
        rs_utl::WRITE_LE_UINT16(e.param2, p2);
        rs_utl::WRITE_LE_UINT16(e.param3, p3);
    }

    updateSelectedChainLabel(pState);
}

static int findFreeSlot(const LevelData::AITacticsBlock &tactics) {
    for (int i = 1; i < 128; ++i) {
        if (tactics.entries[i].mode == 0) {
            return i;
        }
    }
    return -1;
}

static void addNewStep(AiDlgState *pState) {
    if (!pState) return;
    auto existingEntries = getFactionEntries(pState->workingTactics, pState->currentFactionId);
    if (existingEntries.empty()) {
        return;
    }

    int slot = findFreeSlot(pState->workingTactics);
    if (slot == -1) {
        showEditorMessageBox(pState->hDlg, L"Cannot add step: Maximum AI tactic capacity (127 steps) reached.",
                             L"AI Tactics Limit", MB_ICONWARNING | MB_OK);
        return;
    }

    auto &e = pState->workingTactics.entries[slot];
    memset(&e, 0, sizeof(e));
    e.mode = LevelData::kAITacticModeEliminateFaction;
    e.sub_mode = 0;
    e.faction_id = pState->currentFactionId;
    e.sub_filter = 0;
    rs_utl::WRITE_LE_UINT16(e.param1, LevelData::kAIFactionPlayer);

    int anchorSlot = pState->selectedNodeSlot;
    if (anchorSlot <= 0 || anchorSlot >= 128 || pState->workingTactics.entries[anchorSlot].mode == 0) {
        anchorSlot = existingEntries.back().slot;
    }

    if (anchorSlot > 0 && anchorSlot < 128) {
        uint16_t oldNext = rs_utl::READ_LE_UINT16(pState->workingTactics.entries[anchorSlot].next_tactic);
        rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[anchorSlot].next_tactic, static_cast<uint16_t>(slot));
        rs_utl::WRITE_LE_UINT16(e.prev_tactic, static_cast<uint16_t>(anchorSlot));
        rs_utl::WRITE_LE_UINT16(e.next_tactic, oldNext);
        if (oldNext > 0 && oldNext < 128) {
            rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[oldNext].prev_tactic, static_cast<uint16_t>(slot));
        }
    } else {
        rs_utl::WRITE_LE_UINT16(e.prev_tactic, 0);
        rs_utl::WRITE_LE_UINT16(e.next_tactic, 0);
    }

    refreshTacticsList(pState, slot);
}

static void addNewChain(AiDlgState *pState) {
    int slot = findFreeSlot(pState->workingTactics);
    if (slot == -1) {
        showEditorMessageBox(pState->hDlg, L"Cannot create chain: Maximum AI tactic capacity (127 steps) reached.",
                             L"AI Tactics Limit", MB_ICONWARNING | MB_OK);
        return;
    }

    auto &e = pState->workingTactics.entries[slot];
    memset(&e, 0, sizeof(e));
    e.mode = LevelData::kAITacticModeEliminateFaction;
    e.sub_mode = 0;
    e.faction_id = pState->currentFactionId;
    e.sub_filter = 0;
    rs_utl::WRITE_LE_UINT16(e.param1, LevelData::kAIFactionPlayer);
    rs_utl::WRITE_LE_UINT16(e.prev_tactic, 0);
    rs_utl::WRITE_LE_UINT16(e.next_tactic, 0);

    refreshTacticsList(pState, slot);
}

static void deleteSelectedNode(AiDlgState *pState) {
    int slot = pState->selectedNodeSlot;
    if (slot <= 0 || slot >= 128) return;

    auto &e = pState->workingTactics.entries[slot];
    uint16_t prev = rs_utl::READ_LE_UINT16(e.prev_tactic);
    uint16_t next = rs_utl::READ_LE_UINT16(e.next_tactic);

    if (prev > 0 && prev < 128) {
        rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[prev].next_tactic, next);
    }
    if (next > 0 && next < 128) {
        rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[next].prev_tactic, prev);
    }

    memset(&e, 0, sizeof(e));

    refreshTacticsList(pState, prev > 0 ? prev : (next > 0 ? next : -1));
}

static void moveNode(AiDlgState *pState, bool up) {
    int slot = pState->selectedNodeSlot;
    if (slot <= 0 || slot >= 128) return;

    auto subChain = getSubChainForSlot(pState->workingTactics, slot);
    if (subChain.size() < 2) return;

    int idx = -1;
    for (size_t i = 0; i < subChain.size(); ++i) {
        if (subChain[i] == slot) {
            idx = static_cast<int>(i);
            break;
        }
    }
    if (idx == -1) return;

    int targetIdx = up ? (idx - 1) : (idx + 1);
    if (targetIdx < 0 || targetIdx >= static_cast<int>(subChain.size())) return;

    int otherSlot = subChain[targetIdx];
    auto &cur = pState->workingTactics.entries[slot];
    auto &oth = pState->workingTactics.entries[otherSlot];

    uint16_t curPrev = rs_utl::READ_LE_UINT16(cur.prev_tactic);
    uint16_t curNext = rs_utl::READ_LE_UINT16(cur.next_tactic);
    uint16_t othPrev = rs_utl::READ_LE_UINT16(oth.prev_tactic);
    uint16_t othNext = rs_utl::READ_LE_UINT16(oth.next_tactic);

    if (up) {
        if (othPrev > 0 && othPrev < 128) {
            rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[othPrev].next_tactic, static_cast<uint16_t>(slot));
        }
        if (curNext > 0 && curNext < 128) {
            rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[curNext].prev_tactic, static_cast<uint16_t>(otherSlot));
        }
        rs_utl::WRITE_LE_UINT16(cur.prev_tactic, othPrev);
        rs_utl::WRITE_LE_UINT16(cur.next_tactic, static_cast<uint16_t>(otherSlot));
        rs_utl::WRITE_LE_UINT16(oth.prev_tactic, static_cast<uint16_t>(slot));
        rs_utl::WRITE_LE_UINT16(oth.next_tactic, curNext);
    } else {
        if (curPrev > 0 && curPrev < 128) {
            rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[curPrev].next_tactic, static_cast<uint16_t>(otherSlot));
        }
        if (othNext > 0 && othNext < 128) {
            rs_utl::WRITE_LE_UINT16(pState->workingTactics.entries[othNext].prev_tactic, static_cast<uint16_t>(slot));
        }
        rs_utl::WRITE_LE_UINT16(oth.prev_tactic, curPrev);
        rs_utl::WRITE_LE_UINT16(oth.next_tactic, static_cast<uint16_t>(slot));
        rs_utl::WRITE_LE_UINT16(cur.prev_tactic, static_cast<uint16_t>(otherSlot));
        rs_utl::WRITE_LE_UINT16(cur.next_tactic, othNext);
    }

    refreshTacticsList(pState, slot);
}

static void clearCurrentFaction(AiDlgState *pState) {
    if (showEditorMessageBox(pState->hDlg,
                             L"Are you sure you want to clear all tactic steps for this faction?",
                             L"Clear Faction Tactics", MB_ICONQUESTION | MB_YESNO) != IDYES) {
        return;
    }

    for (int i = 1; i < 128; ++i) {
        if (pState->workingTactics.entries[i].faction_id == pState->currentFactionId) {
            memset(&pState->workingTactics.entries[i], 0, sizeof(LevelData::AITactic));
        }
    }
    refreshTacticsList(pState, -1);
}

static void launchMapPicker(HWND hWnd, AiDlgState *pState, ObjectivePickMode pickMode, const std::wstring &prompt) {
    if (!pState || !pState->pViewport) return;

    ShowWindow(hWnd, SW_HIDE);
    if (pState->hTopLevel) {
        EnableWindow(pState->hTopLevel, TRUE);
        SetForegroundWindow(pState->hTopLevel);
    }
    SetFocus(pState->pViewport->hwnd());

    pState->pViewport->beginObjectivePicking(pickMode, [hWnd, pState, pickMode](const ObjectivePickResult &res) {
        if (pState->hTopLevel) {
            EnableWindow(pState->hTopLevel, FALSE);
        }
        ShowWindow(hWnd, SW_SHOW);
        SetForegroundWindow(hWnd);
        SetFocus(hWnd);

        if (res.accepted && pState->selectedNodeSlot > 0 && pState->selectedNodeSlot < 128) {
            auto &e = pState->workingTactics.entries[pState->selectedNodeSlot];
            if (pickMode == ObjectivePickMode::Ped) {
                uint16_t raw = static_cast<uint16_t>(2u + res.pedId * 92u);
                rs_utl::WRITE_LE_UINT16(e.param1, raw);
            } else if (pickMode == ObjectivePickMode::Vehicle) {
                uint16_t vSlot = res.vehicleIdx;
                if (pState->pMission && res.vehicleIdx < pState->pMission->numVehicles() && pState->pMission->vehicle(res.vehicleIdx)) {
                    vSlot = static_cast<uint16_t>(pState->pMission->vehicle(res.vehicleIdx)->id());
                }
                uint16_t raw = static_cast<uint16_t>(0x5C02u + vSlot * 42u);
                rs_utl::WRITE_LE_UINT16(e.param1, raw);
            } else if (pickMode == ObjectivePickMode::Coordinate) {
                uint16_t wx = static_cast<uint16_t>(res.tilePos.tx * 256 + 128);
                uint16_t wy = static_cast<uint16_t>(res.tilePos.ty * 256 + 128);
                uint16_t wz = static_cast<uint16_t>(res.tilePos.tz * 128);
                rs_utl::WRITE_LE_UINT16(e.param1, wx);
                rs_utl::WRITE_LE_UINT16(e.param2, wy);
                rs_utl::WRITE_LE_UINT16(e.param3, wz);
            }
            updateInspectorFromNode(pState, pState->selectedNodeSlot);
            updateSelectedChainLabel(pState);
        }
    }, prompt);
}

static LRESULT CALLBACK AiDlgProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto *pState = reinterpret_cast<AiDlgState*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));

    if (msg == WM_ERASEBKGND) {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        RECT rc;
        GetClientRect(hWnd, &rc);
        FillRect(hdc, &rc, s_hbrDlgBg ? s_hbrDlgBg : static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return 1;
    }

    if (msg == WM_DRAWITEM && pState) {
        auto *pDIS = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (pDIS && pDIS->CtlType == ODT_BUTTON &&
            (pDIS->CtlID == static_cast<UINT>(IDC_BTN_TAB_MISSION_WIDE) ||
             pDIS->CtlID == static_cast<UINT>(IDC_BTN_TAB_FACTION_SPECIFIC))) {
            bool isMissionWide = (pDIS->CtlID == static_cast<UINT>(IDC_BTN_TAB_MISSION_WIDE));
            bool isSelected = isMissionWide ? (pState->activeTab == 0) : (pState->activeTab == 1);
            const wchar_t *label = isMissionWide ? L"Global Faction Properties" : L"Faction-Specific Properties";

            HDC hdc = pDIS->hDC;
            RECT rc = pDIS->rcItem;

            HBRUSH hDlgBr = CreateSolidBrush(kColorDlgBg);
            FillRect(hdc, &rc, hDlgBr);
            DeleteObject(hDlgBr);

            RECT rcTab = rc;
            if (!isSelected) {
                rcTab.top += 3;
            }

            COLORREF bg = isSelected ? kColorDlgBg : kColorControlBg;
            HBRUSH hbr = CreateSolidBrush(bg);
            FillRect(hdc, &rcTab, hbr);
            DeleteObject(hbr);

            HPEN hPen = CreatePen(PS_SOLID, 1, isSelected ? kColorBorderHighlight : kColorBorder);
            HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, hPen));

            MoveToEx(hdc, rcTab.left, rcTab.bottom - 1, nullptr);
            LineTo(hdc, rcTab.left, rcTab.top + 2);
            LineTo(hdc, rcTab.left + 2, rcTab.top);
            LineTo(hdc, rcTab.right - 3, rcTab.top);
            LineTo(hdc, rcTab.right - 1, rcTab.top + 2);
            LineTo(hdc, rcTab.right - 1, rcTab.bottom);

            if (!isSelected) {
                MoveToEx(hdc, rcTab.left, rcTab.bottom - 1, nullptr);
                LineTo(hdc, rcTab.right, rcTab.bottom - 1);
            }

            SelectObject(hdc, oldPen);
            DeleteObject(hPen);

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, isSelected ? kColorAccentCyan : kColorTextMuted);
            DrawTextW(hdc, label, -1, &rcTab, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return TRUE;
        }
    }

    if (msg == WM_PAINT && pState) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        HPEN hPen = CreatePen(PS_SOLID, 1, kColorBorder);
        HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, hPen));
        MoveToEx(hdc, 220, 41, nullptr);
        LineTo(hdc, 222, 41);
        MoveToEx(hdc, 432, 41, nullptr);
        LineTo(hdc, 822, 41);
        SelectObject(hdc, oldPen);
        DeleteObject(hPen);
        EndPaint(hWnd, &ps);
        return 0;
    }

    bool handled = false;
    LRESULT lr = handleDialogColorMessages(hWnd, msg, wParam, lParam, handled);
    if (handled) return lr;

    switch (msg) {
    case WM_INITDIALOG:
        return TRUE;

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);

        if (!pState) break;

        if (id == IDC_BTN_TAB_MISSION_WIDE) {
            if (pState->activeTab != 0) switchTab(pState, 0);
            return 0;
        }
        if (id == IDC_BTN_TAB_FACTION_SPECIFIC) {
            if (pState->activeTab != 1) switchTab(pState, 1);
            return 0;
        }
        if (id == IDC_COMBO_TECH_LEVEL && code == CBN_SELCHANGE) {
            updateTechLevelDescription(pState);
            saveMissionWideToHeader(pState);
            return 0;
        }
        if ((id == IDC_COMBO_ENEMY_WEAPON && code == CBN_SELCHANGE) ||
            (id == IDC_EDIT_AI_TICK_INTERVAL && code == EN_CHANGE) ||
            ((id == IDC_CHECK_TIME_BOMB ||
              id == IDC_CHECK_PERSUADERTRON ||
              id == IDC_CHECK_TARGET_PLAYER || id == IDC_CHECK_TARGET_RIVALS ||
              id == IDC_CHECK_TARGET_POLICE || id == IDC_CHECK_TARGET_GUARDS ||
              id == IDC_CHECK_TARGET_CIVILIANS || id == IDC_CHECK_TARGET_CRIMINALS) &&
             code == BN_CLICKED)) {
            saveMissionWideToHeader(pState);
            return 0;
        }

        if (id == IDC_COMBO_FACTION && code == CBN_SELCHANGE) {
            int sel = ComboBox_GetCurSel(pState->hComboFaction);
            if (sel >= 0 && sel < static_cast<int>(sizeof(kFactions)/sizeof(kFactions[0]))) {
                pState->currentFactionId = kFactions[sel].id;
                refreshTacticsList(pState, -1);
            }
            return 0;
        }

        if (id == IDC_LIST_TACTICS && code == LBN_SELCHANGE) {
            int sel = ListBox_GetCurSel(pState->hListTactics);
            if (sel >= 0) {
                pState->selectedNodeSlot = static_cast<int>(ListBox_GetItemData(pState->hListTactics, sel));
                updateInspectorFromNode(pState, pState->selectedNodeSlot);
            }
            updateChainButtonsState(pState);
            return 0;
        }

        if (id == IDC_BTN_ADD_NODE) {
            addNewStep(pState);
            return 0;
        }

        if (id == IDC_BTN_NEW_CHAIN) {
            addNewChain(pState);
            return 0;
        }

        if (id == IDC_BTN_DEL_NODE) {
            deleteSelectedNode(pState);
            return 0;
        }

        if (id == IDC_BTN_MOVE_UP) {
            moveNode(pState, true);
            return 0;
        }

        if (id == IDC_BTN_MOVE_DOWN) {
            moveNode(pState, false);
            return 0;
        }

        if (id == IDC_BTN_CLEAR_FACTION) {
            clearCurrentFaction(pState);
            return 0;
        }

        if (id == IDC_COMBO_MODE && code == CBN_SELCHANGE) {
            int sel = ComboBox_GetCurSel(pState->hComboMode);
            int newTypeIdx = (sel >= 0) ? static_cast<int>(ComboBox_GetItemData(pState->hComboMode, sel)) : -1;
            if (newTypeIdx >= 0 && newTypeIdx < static_cast<int>(sizeof(kTacticTypes) / sizeof(kTacticTypes[0])) &&
                pState->selectedNodeSlot > 0 && pState->selectedNodeSlot < 128) {
                auto &e = pState->workingTactics.entries[pState->selectedNodeSlot];
                const auto &newOpt = kTacticTypes[newTypeIdx];
                e.mode = newOpt.mode;
                e.sub_mode = newOpt.defaultSubMode;
                e.sub_filter = 0;

                uint16_t defP1 = (newOpt.kind == TacticUiKind::WaitProximity) ? 200 : 0;
                uint16_t defP2 = (newOpt.kind == TacticUiKind::BoostIpa) ? 100 : 0;
                rs_utl::WRITE_LE_UINT16(e.param1, defP1);
                rs_utl::WRITE_LE_UINT16(e.param2, defP2);
                rs_utl::WRITE_LE_UINT16(e.param3, 0);

                updateInspectorFromNode(pState, pState->selectedNodeSlot);
                updateSelectedChainLabel(pState);
            }
            return 0;
        }

        if (id == IDC_COMBO_TARGET && code == CBN_SELCHANGE) {
            if (pState->selectedNodeSlot > 0 && pState->selectedNodeSlot < 128) {
                auto &e = pState->workingTactics.entries[pState->selectedNodeSlot];
                int tIdx = findTacticTypeIndex(e);
                TacticUiKind kind = (tIdx >= 0) ? kTacticTypes[tIdx].kind : TacticUiKind::Unsupported;
                if (kind == TacticUiKind::BoostIpa) {
                    int cSel = ComboBox_GetCurSel(pState->hComboTarget);
                    uint8_t newSub = (cSel >= 0)
                        ? static_cast<uint8_t>(ComboBox_GetItemData(pState->hComboTarget, cSel))
                        : e.sub_mode;
                    uint16_t curP1 = rs_utl::READ_LE_UINT16(e.param1);
                    uint16_t curP2 = rs_utl::READ_LE_UINT16(e.param2);
                    uint16_t curP3 = rs_utl::READ_LE_UINT16(e.param3);
                    e.sub_mode = newSub;
                    if (newSub == LevelData::kAITacticCmdSetAllIPA && curP1 == 0 && curP3 == 0 && curP2 > 0) {
                        rs_utl::WRITE_LE_UINT16(e.param1, curP2);
                        rs_utl::WRITE_LE_UINT16(e.param3, curP2);
                    } else if (newSub != LevelData::kAITacticCmdSetAllIPA) {
                        rs_utl::WRITE_LE_UINT16(e.param1, 0);
                        rs_utl::WRITE_LE_UINT16(e.param3, 0);
                    }
                    updateInspectorFromNode(pState, pState->selectedNodeSlot);
                    updateSelectedChainLabel(pState);
                    return 0;
                }
                saveInspectorToNode(pState);
                if (kind == TacticUiKind::WaitProximity) {
                    int cSel = ComboBox_GetCurSel(pState->hComboTarget);
                    bool timed = (cSel >= 0 && ComboBox_GetItemData(pState->hComboTarget, cSel) == 1);
                    uint16_t curP1 = rs_utl::READ_LE_UINT16(e.param1);
                    if (timed && (curP1 == 0 || curP1 > 100)) {
                        rs_utl::WRITE_LE_UINT16(e.param1, 10);
                    } else if (!timed) {
                        rs_utl::WRITE_LE_UINT16(e.param1, 200);
                    }
                    updateInspectorFromNode(pState, pState->selectedNodeSlot);
                    updateSelectedChainLabel(pState);
                }
            }
            return 0;
        }

        if (id == IDC_COMBO_ENTITY && code == CBN_SELCHANGE) {
            saveInspectorToNode(pState);
            return 0;
        }

        if ((id == IDC_EDIT_P1 || id == IDC_EDIT_P2 || id == IDC_EDIT_P3) && code == EN_CHANGE) {
            saveInspectorToNode(pState);
            return 0;
        }

        if (id == IDC_BTN_PICK_MAP && pState->pViewport &&
            pState->selectedNodeSlot > 0 && pState->selectedNodeSlot < 128) {
            const auto &e = pState->workingTactics.entries[pState->selectedNodeSlot];
            int tIdx = findTacticTypeIndex(e);
            TacticUiKind kind = (tIdx >= 0) ? kTacticTypes[tIdx].kind : TacticUiKind::Unsupported;
            if (kind == TacticUiKind::MoveToLocation) {
                launchMapPicker(hWnd, pState, ObjectivePickMode::Coordinate,
                    L"\U0001F3AF PICK DESTINATION COORDS  \u2014  Click destination tile on map (Middle/Right drag to pan)");
            } else if (kind == TacticUiKind::AssassinateTarget || kind == TacticUiKind::PersuadeTarget ||
                       kind == TacticUiKind::FollowTarget) {
                launchMapPicker(hWnd, pState, ObjectivePickMode::Ped,
                    L"\U0001F3AF PICK TARGET PEDESTRIAN  \u2014  Click pedestrian on map (Middle/Right drag to pan)");
            }
            return 0;
        }

        if (id == IDC_BTN_PICK_VEHICLE && pState->pViewport &&
            pState->selectedNodeSlot > 0 && pState->selectedNodeSlot < 128) {
            launchMapPicker(hWnd, pState, ObjectivePickMode::Vehicle,
                L"\U0001F3AF PICK TARGET VEHICLE  \u2014  Click vehicle on map (Middle/Right drag to pan)");
            return 0;
        }

        if (id == IDC_BTN_OK) {
            saveInspectorToNode(pState);
            saveMissionWideToHeader(pState);

            bool usesTimeBomb = false;
            bool usesPersuade = false;
            bool usesSelfDestruct = false;
            for (int i = 1; i < 128; ++i) {
                const auto &e = pState->workingTactics.entries[i];
                if (e.mode == 0 || (e.sub_filter & LevelData::kAITacticFlagDisabled)) continue;
                if (e.mode == LevelData::kAITacticModePlantTimeBomb) usesTimeBomb = true;
                else if (e.mode == LevelData::kAITacticModePersuadePed) usesPersuade = true;
                else if (e.mode == LevelData::kAITacticModeSelfDestruct) usesSelfDestruct = true;
            }

            auto &hdr = pState->workingTactics.header;
            const bool missingTimeBomb = usesTimeBomb && (hdr.has_time_bomb == 0);
            const bool missingPersuadertron = usesPersuade && (hdr.has_persuadertron == 0);
            const bool missingCyberware = usesSelfDestruct && (hdr.cyber_tier == 0);
            bool choseSaveAnywayForPrereqs = false;

            if (missingTimeBomb || missingPersuadertron || missingCyberware) {
                std::wstring choiceMsg = L"One or more enabled AI tactics require equipment or cyberware that is not currently configured in Global Faction Properties:\n\n";
                if (missingTimeBomb) {
                    choiceMsg += L"\u2022 Plant Time Bomb tactic is used, but Equip Time Bomb is unchecked.\n";
                }
                if (missingPersuadertron) {
                    choiceMsg += L"\u2022 Persuade Target tactic is used, but Equip Persuadertron is unchecked.\n";
                }
                if (missingCyberware) {
                    choiceMsg += L"\u2022 Self-Destruct tactic is used, but Enemy Cyberware is Tier 0 (requires at least Tier 1: V1).\n";
                }
                choiceMsg += L"\nChoose \"Equip && Save\" to automatically enable the missing equipment or cyberware, \"Save Anyway\" to save as-is, or \"Cancel\" to keep editing.";

                int choice = showEditorChoiceBox(
                    hWnd, choiceMsg, L"Missing Tactic Prerequisites",
                    MB_ICONWARNING, L"Equip && Save", L"Save Anyway", L"Cancel");
                if (choice == IDCANCEL) {
                    return 0;
                }
                if (choice == IDYES) {
                    if (missingTimeBomb) hdr.has_time_bomb = 1;
                    if (missingPersuadertron) hdr.has_persuadertron = 1;
                    if (missingCyberware) hdr.cyber_tier = 1;
                    populateMissionWideFields(pState);
                } else if (choice == IDNO) {
                    choseSaveAnywayForPrereqs = true;
                }
            }

            if (pState->pMission) {
                ValidationReport tacticReport =
                    MissionValidator::validateAITacticsBlock(*pState->pMission, pState->workingTactics);
                std::vector<const ValidationIssue *> remainingIssues;
                for (const auto &iss : tacticReport.issues) {
                    if (choseSaveAnywayForPrereqs &&
                        (iss.message.find("requires Equip Time Bomb") != std::string::npos ||
                         iss.message.find("requires Equip Persuadertron") != std::string::npos ||
                         iss.message.find("requires Enemy Cyberware Tier >= V1") != std::string::npos)) {
                        continue;
                    }
                    remainingIssues.push_back(&iss);
                }
                if (!remainingIssues.empty()) {
                    std::wstring warnMsg = L"The configured AI tactics contain the following validation warning(s):\n\n";
                    for (const ValidationIssue *pIss : remainingIssues) {
                        warnMsg += L"\u2022 " + utf8ToWide(pIss->entityDesc + ": " + pIss->message) + L"\n";
                    }
                    warnMsg += L"\nDo you want to save these tactics anyway?";
                    int res = showEditorMessageBox(
                        hWnd, warnMsg.c_str(), L"AI Tactics Validation Warnings",
                        MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2);
                    if (res != IDYES) {
                        return 0;
                    }
                }
            }

            pState->workingTactics.header.peds_per_squad = 8;
            if (pState->pCommandStack && pState->pMission) {
                pState->pCommandStack->pushAndExecute(
                    std::make_unique<EditAITacticsCommand>(pState->pMission,
                                                          pState->pMission->tactics(),
                                                          pState->workingTactics));
            } else if (pState->pMission) {
                pState->pMission->tactics() = pState->workingTactics;
                int tier = std::clamp<int>(pState->workingTactics.header.cyber_tier, 0, 3);
                pState->pMission->setTechLevel(tier);
                for (size_t i = 0; i < pState->pMission->numPeds(); ++i) {
                    auto *pPed = pState->pMission->ped(i);
                    if (pPed && pPed->type() == rs_knl::PedInstance::kPedTypeAgent && !pPed->isOurAgent()) {
                        pPed->applyCyberwareTier(pState->pMission->isHeaderControlledEnemyAgent(pPed) ? tier : 0);
                    }
                }
            }
            pState->accepted = true;
            DestroyWindow(hWnd);
            return 0;
        }

        if (id == IDC_BTN_CANCEL) {
            DestroyWindow(hWnd);
            return 0;
        }

        break;
    }

    case WM_CLOSE:
        DestroyWindow(hWnd);
        return 0;

    case WM_DESTROY:
        return 0;

    default:
        break;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

} // anonymous namespace

bool AiTacticsDialog::show(HWND hParent, WinMapViewport *pViewport, rs_knl::Mission *pMission,
                          EditorCommandStack *pCommandStack, int preselectedFaction) {
    if (!pMission) return false;

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    ensureClassRegistered(hInst, AiDlgProc);

    AiDlgState state;
    state.hParent = hParent;
    state.hTopLevel = GetAncestor(hParent, GA_ROOT);
    state.pViewport = pViewport;
    state.pMission = pMission;
    state.pCommandStack = pCommandStack;
    state.workingTactics = pMission->tactics();
    state.isPopulating = true;

    if ((preselectedFaction >= 1 && preselectedFaction <= 7) ||
        preselectedFaction == LevelData::kAIFactionWildcard) {
        state.currentFactionId = static_cast<uint8_t>(preselectedFaction);
        state.activeTab = 1;
    } else {
        state.currentFactionId = 1; // Default to Blue Syndicate
        state.activeTab = 0;
    }

    HWND hOwner = state.hTopLevel ? state.hTopLevel : hParent;
    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"ReSyndicatedAiTacticsDlgClass",
        L"Enemy Faction Properties",
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 846, 674,
        hOwner, nullptr, hInst, nullptr
    );
    if (!hDlg) return false;

    state.hDlg = hDlg;
    SetWindowLongPtr(hDlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state));

    HFONT hFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT hFontBold = CreateFontW(-12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT hFontSmall = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    // Top Tab Strip
    state.hBtnTabMissionWide = CreateWindowExW(
        0, L"BUTTON", L"Global Faction Properties",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
        20, 12, 200, 30, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_TAB_MISSION_WIDE)),
        hInst, nullptr);
    state.hBtnTabFactionSpecific = CreateWindowExW(
        0, L"BUTTON", L"Faction-Specific Properties",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
        222, 12, 210, 30, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_TAB_FACTION_SPECIFIC)),
        hInst, nullptr);

    // ==================== TAB 0: GLOBAL FACTION PROPERTIES ====================
    state.hGroupLoadout = CreateWindowExW(
        0, L"BUTTON", L"Global Augmentations && Loadout",
        WS_CHILD | BS_GROUPBOX | WS_CLIPSIBLINGS,
        20, 56, 800, 200, hDlg, nullptr, hInst, nullptr);

    state.hStaticCyberLabel = CreateWindowExW(0, L"STATIC", L"Enemy Cyberware:",
        WS_CHILD, 40, 91, 140, 20, hDlg, nullptr, hInst, nullptr);
    state.hComboTechLevel = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
        188, 88, 270, 160, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_TECH_LEVEL)),
        hInst, nullptr);
    applyComboBoxTheme(state.hComboTechLevel);
    ComboBox_AddString(state.hComboTechLevel, L"Tier 0: Unaugmented (No Cyberware)");
    ComboBox_AddString(state.hComboTechLevel, L"Tier 1: Basic Cybernetics (V1)");
    ComboBox_AddString(state.hComboTechLevel, L"Tier 2: Advanced Cybernetics (V2)");
    ComboBox_AddString(state.hComboTechLevel, L"Tier 3: Apex Cybernetics (V3)");
    state.hStaticTechDesc = CreateWindowExW(0, L"STATIC", L"",
        WS_CHILD, 472, 91, 320, 22, hDlg, nullptr, hInst, nullptr);

    state.hStaticWeaponLabel = CreateWindowExW(0, L"STATIC", L"Enemy Weapon:",
        WS_CHILD, 40, 129, 140, 20, hDlg, nullptr, hInst, nullptr);
    state.hComboEnemyWeapon = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
        188, 126, 270, 240, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_ENEMY_WEAPON)),
        hInst, nullptr);
    applyComboBoxTheme(state.hComboEnemyWeapon);
    {
        bool isAR = rs_utl::File::hasAmericanRevoltData();
        struct WpnOpt { int code; const wchar_t *label; };
        const WpnOpt opts[] = {
            { 0, L"Research-Scaled" },
            { 7, isAR ? L"Random Heavy [American Revolt only]" : L"Laser Gun" },
            { 2, L"Pistol" },
            { 9, L"Long Range" },
            { 4, L"Shotgun" },
            { 5, L"Uzi" },
            { 6, L"Minigun" },
            { 3, L"Gauss Gun" },
            { 8, L"Flamer" },
            { 1, L"Persuadertron" }
        };
        for (const auto &o : opts) {
            int idx = ComboBox_AddString(state.hComboEnemyWeapon, o.label);
            ComboBox_SetItemData(state.hComboEnemyWeapon, idx, o.code);
        }
    }
    state.hStaticWeaponNote = CreateWindowExW(
        0, L"STATIC", L"(Applied to all active enemy agents across factions)",
        WS_CHILD, 472, 129, 320, 22, hDlg, nullptr, hInst, nullptr);

    state.hCheckTimeBomb = CreateWindowExW(
        0, L"BUTTON", L"Equip Time Bomb",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP,
        188, 166, 180, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_TIME_BOMB)),
        hInst, nullptr);
    applyCheckBoxTheme(state.hCheckTimeBomb);

    state.hCheckPersuadertron = CreateWindowExW(
        0, L"BUTTON", L"Equip Persuadertron",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP,
        390, 166, 200, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_PERSUADERTRON)),
        hInst, nullptr);
    applyCheckBoxTheme(state.hCheckPersuadertron);

    state.hStaticLoadoutInfo = CreateWindowExW(
        0, L"STATIC",
        L"All enemy factions/agents share this mission-wide cyberware tier, primary weapon, and optional Time Bomb or Persuadertron.",
        WS_CHILD, 40, 206, 756, 36, hDlg, nullptr, hInst, nullptr);

    state.hGroupTargeting = CreateWindowExW(
        0, L"BUTTON", L"Global AI Execution && Targeting",
        WS_CHILD | BS_GROUPBOX | WS_CLIPSIBLINGS,
        20, 272, 800, 178, hDlg, nullptr, hInst, nullptr);

    state.hStaticCadenceLabel = CreateWindowExW(0, L"STATIC", L"AI Eval Cadence:",
        WS_CHILD, 40, 307, 140, 20, hDlg, nullptr, hInst, nullptr);
    state.hEditAiTickInterval = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"0",
        WS_CHILD | ES_NUMBER | WS_TABSTOP,
        188, 304, 70, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_EDIT_AI_TICK_INTERVAL)),
        hInst, nullptr);
    state.hStaticCadenceUnit = CreateWindowExW(
        0, L"STATIC", L"ticks (0 = every tick; also scales Wait / Proximity timers)",
        WS_CHILD, 270, 307, 480, 20, hDlg, nullptr, hInst, nullptr);

    state.hStaticTargetsLabel = CreateWindowExW(0, L"STATIC", L"Enemy Targets:",
        WS_CHILD, 40, 349, 140, 20, hDlg, nullptr, hInst, nullptr);
    state.hCheckTargetPlayer = CreateWindowExW(0, L"BUTTON", L"Player",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP, 188, 347, 82, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_TARGET_PLAYER)), hInst, nullptr);
    state.hCheckTargetRivals = CreateWindowExW(0, L"BUTTON", L"Rivals",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP, 278, 347, 82, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_TARGET_RIVALS)), hInst, nullptr);
    state.hCheckTargetPolice = CreateWindowExW(0, L"BUTTON", L"Police",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP, 368, 347, 82, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_TARGET_POLICE)), hInst, nullptr);
    state.hCheckTargetGuards = CreateWindowExW(0, L"BUTTON", L"Guards",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP, 458, 347, 86, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_TARGET_GUARDS)), hInst, nullptr);
    state.hCheckTargetCivilians = CreateWindowExW(0, L"BUTTON", L"Civilians",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP, 552, 347, 94, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_TARGET_CIVILIANS)), hInst, nullptr);
    state.hCheckTargetCriminals = CreateWindowExW(0, L"BUTTON", L"Criminals",
        WS_CHILD | BS_AUTOCHECKBOX | WS_TABSTOP, 654, 347, 102, 22, hDlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CHECK_TARGET_CRIMINALS)), hInst, nullptr);
    applyCheckBoxTheme(state.hCheckTargetPlayer);
    applyCheckBoxTheme(state.hCheckTargetRivals);
    applyCheckBoxTheme(state.hCheckTargetPolice);
    applyCheckBoxTheme(state.hCheckTargetGuards);
    applyCheckBoxTheme(state.hCheckTargetCivilians);
    applyCheckBoxTheme(state.hCheckTargetCriminals);

    state.hStaticTargetingInfo = CreateWindowExW(
        0, L"STATIC",
        L"AI Eval Cadence controls how frequently tactical logic re-evaluates. Enemy Targets controls which entity types enemy agents retaliate against when attacked or fire through when blocking line of sight.",
        WS_CHILD, 40, 390, 756, 40, hDlg, nullptr, hInst, nullptr);

    // ==================== TAB 1: FACTION-SPECIFIC PROPERTIES ====================
    state.hStaticFactionLabel = CreateWindowExW(0, L"STATIC", L"Select Syndicate Faction:", WS_CHILD,
                    20, 56, 180, 20, hDlg, nullptr, hInst, nullptr);

    state.hComboFaction = CreateWindowExW(0, L"COMBOBOX", L"",
                                         WS_CHILD | CBS_DROPDOWNLIST | WS_TABSTOP,
                                         200, 54, 420, 240, hDlg,
                                         reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_FACTION)),
                                         hInst, nullptr);
    applyComboBoxTheme(state.hComboFaction);

    int initialFactionSel = 0;
    for (size_t i = 0; i < sizeof(kFactions)/sizeof(kFactions[0]); ++i) {
        int idx = ComboBox_AddString(state.hComboFaction, kFactions[i].name);
        if (kFactions[i].id == state.currentFactionId) {
            initialFactionSel = idx;
        }
    }
    ComboBox_SetCurSel(state.hComboFaction, initialFactionSel);

    // Left Side: Tactics Execution Chains
    state.hStaticChainLabel = CreateWindowExW(0, L"STATIC", L"Tactics Execution Chains:", WS_CHILD,
                    20, 88, 300, 20, hDlg, nullptr, hInst, nullptr);

    state.hListTactics = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                        WS_CHILD | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY | WS_TABSTOP,
                                        20, 110, 372, 420, hDlg,
                                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LIST_TACTICS)),
                                        hInst, nullptr);

    // Left Side Buttons (372px total span)
    state.hBtnAddNode = CreateWindowExW(0, L"BUTTON", L"+ Add Step", WS_CHILD | WS_TABSTOP,
                                       20, 540, 74, 26, hDlg,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_ADD_NODE)),
                                       hInst, nullptr);
    state.hBtnNewChain = CreateWindowExW(0, L"BUTTON", L"+ New Chain", WS_CHILD | WS_TABSTOP,
                                        97, 540, 82, 26, hDlg,
                                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_NEW_CHAIN)),
                                        hInst, nullptr);
    state.hBtnDelNode = CreateWindowExW(0, L"BUTTON", L"- Delete", WS_CHILD | WS_TABSTOP,
                                       182, 540, 60, 26, hDlg,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_DEL_NODE)),
                                       hInst, nullptr);
    state.hBtnMoveUp = CreateWindowExW(0, L"BUTTON", L"\u25B2 Up", WS_CHILD | WS_TABSTOP,
                                      245, 540, 44, 26, hDlg,
                                      reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_MOVE_UP)),
                                      hInst, nullptr);
    state.hBtnMoveDown = CreateWindowExW(0, L"BUTTON", L"\u25BC Down", WS_CHILD | WS_TABSTOP,
                                        292, 540, 54, 26, hDlg,
                                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_MOVE_DOWN)),
                                        hInst, nullptr);
    state.hBtnClearFaction = CreateWindowExW(0, L"BUTTON", L"Clear", WS_CHILD | WS_TABSTOP,
                                            349, 540, 43, 26, hDlg,
                                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_CLEAR_FACTION)),
                                            hInst, nullptr);

    // Right Side: Current Tactic Step Inspector
    state.hGroupInspector = CreateWindowExW(0, L"BUTTON", L"Current Tactic Step",
                                           WS_CHILD | BS_GROUPBOX | WS_CLIPSIBLINGS,
                                           404, 90, 416, 480, hDlg, nullptr, hInst, nullptr);

    state.hStaticSlot = CreateWindowExW(0, L"STATIC", L"No Tactic Step Selected", WS_CHILD,
                                       kInspectorX, 115, kInspectorW, 18, hDlg, nullptr, hInst, nullptr);

    state.hStaticMode = CreateWindowExW(0, L"STATIC", L"Tactic Type:", WS_CHILD,
                                       kInspectorX, 140, 120, 16, hDlg, nullptr, hInst, nullptr);
    state.hComboMode = CreateWindowExW(0, L"COMBOBOX", L"",
                                      WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                                      kInspectorX, 158, kInspectorW, 280, hDlg,
                                      reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_MODE)),
                                      hInst, nullptr);
    applyComboBoxTheme(state.hComboMode);
    rebuildModeCombo(state.hComboMode, nullptr);

    state.hStaticModeDesc = CreateWindowExW(0, L"STATIC", L"", WS_CHILD,
                                           kInspectorX, 186, kInspectorW, 42, hDlg, nullptr, hInst, nullptr);

    state.hStaticTarget = CreateWindowExW(0, L"STATIC", L"Target Faction:", WS_CHILD,
                                         kInspectorX, 232, kInspectorW, 16, hDlg, nullptr, hInst, nullptr);
    state.hComboTarget = CreateWindowExW(0, L"COMBOBOX", L"",
                                        WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                                        kInspectorX, 250, kInspectorW, 200, hDlg,
                                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_TARGET)),
                                        hInst, nullptr);
    applyComboBoxTheme(state.hComboTarget);

    state.hStaticP1 = CreateWindowExW(0, L"STATIC", L"Parameter 1:", WS_CHILD,
                                     kInspectorX, kParamLabelY, kInspectorW, 16, hDlg, nullptr, hInst, nullptr);
    state.hEditP1 = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"0",
                                   WS_CHILD | ES_AUTOHSCROLL | ES_NUMBER | WS_TABSTOP,
                                   kInspectorX, kParamEditY, 120, 24, hDlg,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_EDIT_P1)),
                                   hInst, nullptr);

    state.hComboEntity = CreateWindowExW(0, L"COMBOBOX", L"",
                                         WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                                         kInspectorX, kParamEditY, kInspectorW, 220, hDlg,
                                         reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_ENTITY)),
                                         hInst, nullptr);
    applyComboBoxTheme(state.hComboEntity);

    state.hStaticP2 = CreateWindowExW(0, L"STATIC", L"Parameter 2:", WS_CHILD,
                                     kInspectorX + 132, kParamLabelY, 120, 16, hDlg, nullptr, hInst, nullptr);
    state.hEditP2 = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"0",
                                   WS_CHILD | ES_AUTOHSCROLL | ES_NUMBER | WS_TABSTOP,
                                   kInspectorX + 132, kParamEditY, 118, 24, hDlg,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_EDIT_P2)),
                                   hInst, nullptr);

    state.hStaticP3 = CreateWindowExW(0, L"STATIC", L"Parameter 3:", WS_CHILD,
                                     kInspectorX + 264, kParamLabelY, 120, 16, hDlg, nullptr, hInst, nullptr);
    state.hEditP3 = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"0",
                                   WS_CHILD | ES_AUTOHSCROLL | ES_NUMBER | WS_TABSTOP,
                                   kInspectorX + 264, kParamEditY, 120, 24, hDlg,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_EDIT_P3)),
                                   hInst, nullptr);

    state.hBtnPickMap = CreateWindowExW(0, L"BUTTON", L"Pick Target / Coords from Map Viewport",
                                       WS_CHILD | WS_TABSTOP,
                                       kInspectorX, kPickMapY, kInspectorW, 26, hDlg,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_PICK_MAP)),
                                       hInst, nullptr);
    state.hBtnPickVehicle = CreateWindowExW(0, L"BUTTON", L"Pick Vehicle from Map Viewport",
                                           WS_CHILD | WS_TABSTOP,
                                           kInspectorX, kPickMapY, kInspectorW, 26, hDlg,
                                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_PICK_VEHICLE)),
                                           hInst, nullptr);

    state.hStaticWildcardInfo = CreateWindowExW(
        0, L"STATIC",
        L"Wildcard Cycling Claim System:\r\n"
        L"Factions without their own tactics chain claim Wildcard root tactics sequentially in chain order. "
        L"Once all Wildcard roots are claimed, remaining factions wrap around and reuse them in order. "
        L"Multiple Wildcard chains distribute distinct behaviors across factions rather than duplicating them.",
        WS_CHILD,
        kInspectorX, kWildcardInfoY, kInspectorW, kWildcardInfoH, hDlg, nullptr, hInst, nullptr);

    // Status bar at bottom
    state.hStaticStatus = CreateWindowExW(0, L"STATIC", L"Ready", WS_CHILD | WS_VISIBLE,
                                         20, 598, 560, 20, hDlg, nullptr, hInst, nullptr);

    state.hBtnOk = CreateWindowExW(0, L"BUTTON", L"Save", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
                                  610, 594, 100, 28, hDlg,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_OK)),
                                  hInst, nullptr);

    state.hBtnCancel = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                      720, 594, 100, 28, hDlg,
                                      reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_CANCEL)),
                                      hInst, nullptr);

    // Apply fonts to all controls
    HWND hChild = GetWindow(hDlg, GW_CHILD);
    while (hChild) {
        SendMessageW(hChild, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }
    SendMessageW(state.hBtnTabMissionWide, WM_SETFONT, reinterpret_cast<WPARAM>(hFontBold), TRUE);
    SendMessageW(state.hBtnTabFactionSpecific, WM_SETFONT, reinterpret_cast<WPARAM>(hFontBold), TRUE);
    SendMessageW(state.hStaticSlot, WM_SETFONT, reinterpret_cast<WPARAM>(hFontBold), TRUE);
    SendMessageW(state.hStaticModeDesc, WM_SETFONT, reinterpret_cast<WPARAM>(hFontSmall), TRUE);
    SendMessageW(state.hStaticWildcardInfo, WM_SETFONT, reinterpret_cast<WPARAM>(hFontSmall), TRUE);
    SendMessageW(state.hStaticLoadoutInfo, WM_SETFONT, reinterpret_cast<WPARAM>(hFontSmall), TRUE);
    SendMessageW(state.hStaticTargetingInfo, WM_SETFONT, reinterpret_cast<WPARAM>(hFontSmall), TRUE);

    applyDialogTheme(hDlg);
    enableDarkModeForWindow(hDlg);

    SetWindowSubclass(state.hStaticModeDesc, StaticLabelSubclass, 201, RGB(56, 189, 248));
    SetWindowSubclass(state.hStaticP1, StaticLabelSubclass, 202, kColorText);
    SetWindowSubclass(state.hStaticP2, StaticLabelSubclass, 203, kColorText);
    SetWindowSubclass(state.hStaticP3, StaticLabelSubclass, 204, kColorText);
    SetWindowSubclass(state.hStaticSlot, StaticLabelSubclass, 205, kColorAccentCyan);
    SetWindowSubclass(state.hStaticWildcardInfo, StaticLabelSubclass, 206, RGB(148, 163, 184));
    SetWindowSubclass(state.hStaticLoadoutInfo, StaticLabelSubclass, 207, RGB(148, 163, 184));
    SetWindowSubclass(state.hStaticTargetingInfo, StaticLabelSubclass, 208, RGB(148, 163, 184));
    SetWindowSubclass(state.hStaticTechDesc, StaticLabelSubclass, 209, RGB(148, 163, 184));
    SetWindowSubclass(state.hStaticWeaponNote, StaticLabelSubclass, 210, RGB(148, 163, 184));

    SetWindowPos(state.hGroupLoadout, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    SetWindowPos(state.hGroupTargeting, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    SetWindowPos(state.hGroupInspector, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

    // Center dialog over top-level window
    RECT rcParent, rcDlg;
    HWND hCenter = state.hTopLevel ? state.hTopLevel : hParent;
    GetWindowRect(hCenter, &rcParent);
    GetWindowRect(hDlg, &rcDlg);
    int dlgW = rcDlg.right - rcDlg.left;
    int dlgH = rcDlg.bottom - rcDlg.top;
    int x = rcParent.left + ((rcParent.right - rcParent.left) - dlgW) / 2;
    int y = rcParent.top + ((rcParent.bottom - rcParent.top) - dlgH) / 2;
    SetWindowPos(hDlg, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    populateMissionWideFields(&state);
    refreshTacticsList(&state, -1);
    state.isPopulating = true;
    switchTab(&state, state.activeTab);
    state.isPopulating = false;

    // Run modal message loop
    HWND hDisableTarget = state.hTopLevel ? state.hTopLevel : hParent;
    EnableWindow(hDisableTarget, FALSE);
    ShowWindow(hDlg, SW_SHOW);
    SetForegroundWindow(hDlg);
    SetFocus(state.activeTab == 1 ? state.hListTactics : state.hComboTechLevel);

    MSG msg;
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            if (state.pViewport && state.pViewport->isObjectivePicking()) {
                state.pViewport->cancelObjectivePicking();
                continue;
            }
            if (IsWindowVisible(hDlg)) {
                DestroyWindow(hDlg);
                break;
            }
        }
        if (state.pViewport && state.pViewport->isObjectivePicking()) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }
        if (!IsDialogMessageW(hDlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    MSG quitMsg;
    while (PeekMessageW(&quitMsg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)) {}

    EnableWindow(hDisableTarget, TRUE);
    SetForegroundWindow(hDisableTarget);

    if (hFont) DeleteObject(hFont);
    if (hFontBold) DeleteObject(hFontBold);
    if (hFontSmall) DeleteObject(hFontSmall);

    return state.accepted;
}

} // namespace rs_win_editor
