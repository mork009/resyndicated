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
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "rs-kernel/ia/actions.h"
#include "rs-kernel/mgr/agentmanager.h"
#include "rs-kernel/mgr/mission_triad.h"
#include "rs-kernel/mgr/missionmanager.h"
#include "rs-kernel/mgr/modmanager.h"
#include "rs-kernel/mgr/weaponmanager.h"
#include "rs-kernel/model/leveldata.h"
#include "rs-kernel/model/mission.h"
#include "rs-kernel/model/ped.h"
#include "rs-engine/gfx/animationloader.h"
#include "rs-engine/gfx/animationmanager.h"
#include "rs-engine/gfx/tilemanager.h"
#include "rs-engine/appcontext.h"
#include "rs-engine/system/system.h"
#include "rs-utils/io/dernc.h"
#include "rs-utils/io/file.h"
#include "rs-utils/common.h"
#include "testcase.h"

using namespace rs_knl;

TEST_CASE("MissionTriad Resolution", "[editor][triad]") {
    SECTION("Resolve from gameXX.dat") {
        MissionTriadPaths paths;
        REQUIRE(MissionTriad::resolveFromAnyFile("C:/Missions/game100.dat", paths));
        REQUIRE(paths.missionId == 100);
        REQUIRE(paths.gameFile.filename().string() == "game100.dat");
        REQUIRE(paths.mapFile.filename().string() == "map100.dat");
        REQUIRE(paths.missFile.filename().string() == "miss100.dat");
    }

    SECTION("Resolve from mapXX.dat") {
        MissionTriadPaths paths;
        REQUIRE(MissionTriad::resolveFromAnyFile("C:/Missions/map100.dat", paths));
        REQUIRE(paths.missionId == 100);
        REQUIRE(paths.gameFile.filename().string() == "game100.dat");
        REQUIRE(paths.mapFile.filename().string() == "map100.dat");
        REQUIRE(paths.missFile.filename().string() == "miss100.dat");
    }

    SECTION("Resolve from missXX.dat") {
        MissionTriadPaths paths;
        REQUIRE(MissionTriad::resolveFromAnyFile("C:/Missions/miss100.dat", paths));
        REQUIRE(paths.missionId == 100);
        REQUIRE(paths.gameFile.filename().string() == "game100.dat");
        REQUIRE(paths.mapFile.filename().string() == "map100.dat");
        REQUIRE(paths.missFile.filename().string() == "miss100.dat");
    }

    SECTION("Resolve two-digit IDs") {
        MissionTriadPaths paths;
        REQUIRE(MissionTriad::resolveFromAnyFile("game07.dat", paths));
        REQUIRE(paths.missionId == 7);
    }

    SECTION("Invalid filename rejection") {
        MissionTriadPaths paths;
        REQUIRE_FALSE(MissionTriad::resolveFromAnyFile("", paths));
    }
}

TEST_CASE("MissionTriad Validation", "[editor][triad][requires-data]") {
    initTestDataFolders();
    SECTION("Vanilla Mission 1 Triad is Valid") {
        MissionTriadPaths paths = MissionTriad::resolveFromId(1);
        TriadValidationResult res = MissionTriad::validate(paths);
        REQUIRE(res.isValid);
        REQUIRE(res.gameOk);
        REQUIRE(res.mapOk);
        REQUIRE(res.missOk);
    }

    SECTION("Missing Triad Companion Detection") {
        MissionTriadPaths paths;
        paths.missionId = 999;
        paths.mapId = 999;
        paths.gameFile = "nonexistent_game999.dat";
        paths.mapFile = "nonexistent_map999.dat";
        paths.missFile = "nonexistent_miss999.dat";

        TriadValidationResult res = MissionTriad::validate(paths);
        REQUIRE_FALSE(res.isValid);
        REQUIRE_FALSE(res.gameOk);
        REQUIRE_FALSE(res.mapOk);
        REQUIRE_FALSE(res.missOk);
        REQUIRE_FALSE(res.summaryMessage.empty());
        // Verify proper Unicode bullet character and absence of mojibake (â€¢)
        REQUIRE(res.summaryMessage.find(L"\u2022") != std::wstring::npos);
        REQUIRE(res.summaryMessage.find(L"\u00E2\u20AC\u00A2") == std::wstring::npos);
    }
}

//! Original files keep their uppercase DOS names on case-sensitive filesystems.
static std::wstring toLower(std::wstring text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return text;
}

TEST_CASE("MissionTriad Overwrite Detection", "[editor][triad][requires-data]") {
    initTestDataFolders();
    SECTION("No files exist") {
        MissionTriadPaths paths;
        paths.gameFile = "nonexistent_dir/game9999.dat";
        paths.mapFile = "nonexistent_dir/map9999.dat";
        paths.missFile = "nonexistent_dir/miss9999.dat";

        TriadOverwriteInfo info = MissionTriad::checkOverwrite(paths);
        REQUIRE_FALSE(info.anyExists);
        REQUIRE_FALSE(info.gameExists);
        REQUIRE_FALSE(info.mapExists);
        REQUIRE_FALSE(info.missExists);
        REQUIRE(info.warningMessage.empty());
    }

    SECTION("All files exist (Vanilla Mission 1)") {
        MissionTriadPaths paths = MissionTriad::resolveFromId(1);
        TriadOverwriteInfo info = MissionTriad::checkOverwrite(paths);
        REQUIRE(info.anyExists);
        REQUIRE(info.gameExists);
        REQUIRE(info.mapExists);
        REQUIRE(info.missExists);
        REQUIRE(toLower(info.warningMessage).find(L"game01.dat") != std::wstring::npos);
        REQUIRE(toLower(info.warningMessage).find(L"map01.dat") != std::wstring::npos);
        REQUIRE(toLower(info.warningMessage).find(L"miss01.dat") != std::wstring::npos);
        REQUIRE(info.warningMessage.find(L"\u2022") != std::wstring::npos);
        REQUIRE(info.warningMessage.find(L"\u00E2\u20AC\u00A2") == std::wstring::npos);
    }

    SECTION("Single companion file exists (e.g. miss101.dat scenario)") {
        MissionTriadPaths paths = MissionTriad::resolveFromId(101);

        // In data/, miss101.dat exists from the user's test, while game101 and map101 do not
        TriadOverwriteInfo info = MissionTriad::checkOverwrite(paths);
        REQUIRE(info.anyExists);
        REQUIRE(info.missExists);
        REQUIRE_FALSE(info.gameExists);
        REQUIRE_FALSE(info.mapExists);
        REQUIRE(toLower(info.warningMessage).find(L"miss101.dat") != std::wstring::npos);
        REQUIRE(info.warningMessage.find(L"\u2022") != std::wstring::npos);
        REQUIRE(info.warningMessage.find(L"\u00E2\u20AC\u00A2") == std::wstring::npos);
    }
}

TEST_CASE("Custom Mission Triad & RNC Briefing Load", "[editor][triad][requires-data]") {
    initTestDataFolders();
    std::filesystem::path customGame22 = "synd/syndicat/data/custom/game22.dat";
    if (!std::filesystem::exists(customGame22)) {
        std::filesystem::path cur = std::filesystem::current_path();
        for (int i = 0; i < 6; ++i) {
            if (std::filesystem::exists(cur / "synd" / "syndicat" / "data" / "custom" / "game22.dat")) {
                customGame22 = cur / "synd" / "syndicat" / "data" / "custom" / "game22.dat";
                break;
            }
            if (!cur.has_parent_path() || cur == cur.parent_path()) break;
            cur = cur.parent_path();
        }
    }

    if (std::filesystem::exists(customGame22)) {
        MissionTriadPaths paths;
        REQUIRE(MissionTriad::resolveFromAnyFile(customGame22, paths));
        REQUIRE(paths.missionId == 22);

        TriadValidationResult val = MissionTriad::validate(paths);
        REQUIRE(val.isValid);
        REQUIRE(val.gameOk);
        REQUIRE(val.mapOk);
        REQUIRE(val.missOk);

        rs_eng::AppContext appCtx;
        MemoryTileManager tileMgr;
        MissionManager misMgr(&tileMgr);
        misMgr.mapManager().setCustomDataDir(customGame22.parent_path().string());

        MissionBriefing *pBriefDirect = misMgr.loadBriefingFromPath(paths.missFile.string());
        REQUIRE(pBriefDirect != nullptr);
        delete pBriefDirect;

        LevelData::LevelDataAll ld;
        REQUIRE(misMgr.load_level_data(paths.missionId, ld));
        Map *pMap = misMgr.mapManager().getMap(ld.mapinfos);
        REQUIRE(pMap != nullptr);

        MissionBriefing *pBrief = misMgr.loadBriefing(paths.missionId);
        REQUIRE(pBrief != nullptr);
        REQUIRE(pBrief->minimap() != nullptr);
        delete pBrief;

        misMgr.mapManager().setCustomDataDir("");
        misMgr.mapManager().clearCache();
    }
}

namespace {

bool readBinaryBytes(const std::filesystem::path &filePath, std::vector<uint8_t> &out) {
    std::ifstream in(filePath, std::ios::binary | std::ios::ate);
    if (!in.is_open()) return false;
    std::streamsize sz = in.tellg();
    if (sz < 0) return false;
    in.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(sz));
    if (sz == 0) return true;
    return static_cast<bool>(in.read(reinterpret_cast<char *>(out.data()), sz));
}

bool unpackIfRnc(const std::vector<uint8_t> &raw, std::vector<uint8_t> &unpacked) {
    if (raw.size() >= 18 && rnc::isRncCompressed(raw.data())) {
        size_t unpLen = 0;
        if (rnc::unpackedLength(raw.data(), unpLen) == rnc::kOk && unpLen > 0) {
            std::vector<uint8_t> buf = raw;
            unpacked.resize(unpLen);
            size_t realSize = 0;
            if (rnc::unpack(buf.data(), unpacked.data(), realSize) >= 0) {
                unpacked.resize(realSize);
                return true;
            }
        }
        return false;
    }
    unpacked = raw;
    return true;
}

std::string describeLevelDataOffset(size_t offset) {
    if (offset < 6) return "u01";
    if (offset < 32774) return "map";
    if (offset < 32776) return "offset_ref";
    if (offset < 56328) return "people[" + std::to_string((offset - 32776) / 92) + "]+" + std::to_string((offset - 32776) % 92);
    if (offset < 59016) return "cars[" + std::to_string((offset - 56328) / 42) + "]+" + std::to_string((offset - 56328) % 42);
    if (offset < 71016) return "statics[" + std::to_string((offset - 59016) / 30) + "]+" + std::to_string((offset - 59016) % 30);
    if (offset < 89448) return "weapons[" + std::to_string((offset - 71016) / 36) + "]+" + std::to_string((offset - 71016) % 36);
    if (offset < 97128) return "sfx[" + std::to_string((offset - 89448) / 30) + "]+" + std::to_string((offset - 89448) % 30);
    if (offset < 113512) return "scenarios[" + std::to_string((offset - 97128) / 8) + "]+" + std::to_string((offset - 97128) % 8);
    if (offset < 113960) return "u09";
    if (offset < 113974) return "mapinfos+" + std::to_string(offset - 113960);
    if (offset < 114058) return "objectives[" + std::to_string((offset - 113974) / 14) + "]+" + std::to_string((offset - 113974) % 14);
    if (offset < 116010) return "tactics+" + std::to_string(offset - 114058);
    return "trailing";
}

std::string formatBytesMismatch(const std::string &label,
                                  const std::vector<uint8_t> &expected,
                                  const std::vector<uint8_t> &actual,
                                  bool inspectLevelSections = false) {
    std::ostringstream os;
    os << label << ": expected " << expected.size() << " bytes, got " << actual.size() << " bytes";
    size_t minLen = (expected.size() < actual.size()) ? expected.size() : actual.size();
    size_t firstDiff = minLen;
    for (size_t i = 0; i < minLen; ++i) {
        if (expected[i] != actual[i]) {
            firstDiff = i;
            break;
        }
    }
    os << "; first compressed/raw diff at " << firstDiff;
    if (firstDiff < minLen) {
        os << " (exp=0x" << std::hex << static_cast<int>(expected[firstDiff])
           << " got=0x" << static_cast<int>(actual[firstDiff]) << std::dec << ")";
    }
    if (inspectLevelSections) {
        std::vector<uint8_t> expUnp, actUnp;
        bool okE = unpackIfRnc(expected, expUnp);
        bool okA = unpackIfRnc(actual, actUnp);
        if (okE && okA) {
            if (expUnp == actUnp) {
                os << "; UNPACKED PAYLOAD IDENTICAL (" << expUnp.size() << " bytes, RNC output differs)";
            } else {
                size_t uMin = (expUnp.size() < actUnp.size()) ? expUnp.size() : actUnp.size();
                size_t uDiff = uMin;
                for (size_t i = 0; i < uMin; ++i) {
                    if (expUnp[i] != actUnp[i]) {
                        uDiff = i;
                        break;
                    }
                }
                os << "; unpacked diff at " << uDiff << " (" << describeLevelDataOffset(uDiff) << ")"
                   << " exp=0x" << std::hex << (uDiff < uMin ? static_cast<int>(expUnp[uDiff]) : -1)
                   << " got=0x" << (uDiff < uMin ? static_cast<int>(actUnp[uDiff]) : -1) << std::dec;
            }
        }
    }
    return os.str();
}

struct TriadTempScope {
    std::filesystem::path dir;
    explicit TriadTempScope(const std::string &prefix) {
        dir = std::filesystem::temp_directory_path() / prefix;
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        std::filesystem::create_directories(dir, ec);
    }
    ~TriadTempScope() {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        initTestDataFolders();
    }
};

} // namespace

TEST_CASE("MissionTriad finds uppercase DOS files", "[editor][triad]") {
    TriadTempScope temp("resynd_triad_uppercase_test");
    const std::filesystem::path game = temp.dir / "GAME77.DAT";
    const std::filesystem::path map = temp.dir / "MAP78.DAT";
    const std::filesystem::path miss = temp.dir / "MISS77.DAT";

    // Mission 77 uses map 78: the map is only found if the game file has been read
    std::vector<char> level(113962, 0);
    level[113960] = 78;
    std::ofstream(game, std::ios::binary).write(level.data(), static_cast<std::streamsize>(level.size()));
    std::ofstream(map, std::ios::binary) << "map";
    std::ofstream(miss, std::ios::binary) << "miss";

    auto requireTriad = [&](const MissionTriadPaths &paths) {
        REQUIRE(paths.missionId == 77);
        REQUIRE(paths.mapId == 78);
        REQUIRE(std::filesystem::exists(paths.gameFile));
        REQUIRE(std::filesystem::exists(paths.mapFile));
        REQUIRE(std::filesystem::exists(paths.missFile));
        REQUIRE(std::filesystem::equivalent(paths.gameFile, game));
        REQUIRE(std::filesystem::equivalent(paths.mapFile, map));
        REQUIRE(std::filesystem::equivalent(paths.missFile, miss));
    };

    SECTION("From the mission id") {
        requireTriad(MissionTriad::resolveFromId(77, temp.dir));
    }

    SECTION("From the game file") {
        MissionTriadPaths paths;
        REQUIRE(MissionTriad::resolveFromAnyFile(game, paths));
        requireTriad(paths);
    }

    SECTION("From the briefing file") {
        MissionTriadPaths paths;
        REQUIRE(MissionTriad::resolveFromAnyFile(miss, paths));
        requireTriad(paths);
    }
}

TEST_CASE("Original mission triad bit-identical round-trip (local test assets)", "[triad][roundtrip][local][requires-data]") {
    std::string vanillaDir = getTestVanillaDataFolder();
    std::string datadiskDir = getTestDatadiskDataFolder();
    if (vanillaDir.empty() && datadiskDir.empty()) {
        SUCCEED("Isolated ./test original data folders not present; skipping local triad round-trip check");
        return;
    }

    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    TriadTempScope tmpScope("resynd_triad_roundtrip_test");

    std::string initDir = !vanillaDir.empty() ? vanillaDir : datadiskDir;
    rs_utl::File::setOriginalDataFolder(initDir);
    rs_eng::AnimationManager animMgr;
    rs_eng::OriginalFilesAnimationLoader animLoader;
    animLoader.loadAnimations(animMgr);

    rs_knl::ModManager modMgr;
    rs_knl::WeaponManager weaponMgr;
    rs_knl::AgentManager agentMgr;
    agentMgr.setModManager(&modMgr);
    agentMgr.setWeaponManager(&weaponMgr);

    struct DatasetEntry {
        std::string name;
        std::string path;
    };
    std::vector<DatasetEntry> datasets;
    if (!vanillaDir.empty()) datasets.push_back({"Vanilla", vanillaDir});
    if (!datadiskDir.empty()) datasets.push_back({"AmericanRevolt", datadiskDir});

    for (const auto &ds : datasets) {
        DYNAMIC_SECTION("Dataset: " << ds.name) {
            rs_utl::File::setOriginalDataFolder(ds.path);
            modMgr.reset();
            weaponMgr.reset();
            agentMgr.reset();

            MemoryTileManager tileMgr;
            MissionManager misMgr(&tileMgr);
            misMgr.mapManager().setApplyPatches(false);
            std::filesystem::path dataDir(ds.path);
            std::set<int> checkedMaps;

            for (int missionId = 1; missionId <= 50; ++missionId) {
                char gameName[32];
                std::snprintf(gameName, sizeof(gameName), "GAME%02d.DAT", missionId);
                std::filesystem::path origGamePath = dataDir / gameName;
                if (!std::filesystem::exists(origGamePath)) {
                    char gameNameLower[32];
                    std::snprintf(gameNameLower, sizeof(gameNameLower), "game%02d.dat", missionId);
                    origGamePath = dataDir / gameNameLower;
                }
                REQUIRE(std::filesystem::exists(origGamePath));

                auto pLd = std::make_unique<LevelData::LevelDataAll>();
                REQUIRE(misMgr.load_level_data(missionId, *pLd, origGamePath.string(), false));

                int mapId = rs_utl::READ_LE_UINT16(pLd->mapinfos.map);
                char mapName[32];
                std::snprintf(mapName, sizeof(mapName), "MAP%02d.DAT", mapId);
                std::filesystem::path origMapPath = dataDir / mapName;
                if (!std::filesystem::exists(origMapPath)) {
                    char mapNameLower[32];
                    std::snprintf(mapNameLower, sizeof(mapNameLower), "map%02d.dat", mapId);
                    origMapPath = dataDir / mapNameLower;
                }
                REQUIRE(std::filesystem::exists(origMapPath));

                std::unique_ptr<Mission> pMission(misMgr.create_mission(*pLd, origMapPath.string()));
                REQUIRE(pMission != nullptr);

                // 1. GAME<id>.DAT bit-identical post-RNC export
                std::filesystem::path tmpGamePath = tmpScope.dir / (ds.name + "_" + gameName);
                REQUIRE(MissionManager::exportMissionToBinary(pMission.get(), missionId, tmpGamePath.string()));

                std::vector<uint8_t> origGameBytes, expGameBytes;
                REQUIRE(readBinaryBytes(origGamePath, origGameBytes));
                REQUIRE(readBinaryBytes(tmpGamePath, expGameBytes));
                if (origGameBytes != expGameBytes) {
                    INFO(formatBytesMismatch(ds.name + " Mission " + std::to_string(missionId) + " GAME",
                                             origGameBytes, expGameBytes, true));
                    bool gameMatch = false;
                    CHECK(gameMatch);
                }

                // 2. MAP<mapId>.DAT bit-identical post-RNC export
                if (checkedMaps.insert(mapId).second && pMission->map()) {
                    std::filesystem::path tmpMapPath = tmpScope.dir / (ds.name + "_" + mapName);
                    REQUIRE(pMission->map()->exportBinary(tmpMapPath.string()));

                    std::vector<uint8_t> origMapBytes, expMapBytes;
                    REQUIRE(readBinaryBytes(origMapPath, origMapBytes));
                    REQUIRE(readBinaryBytes(tmpMapPath, expMapBytes));
                    if (origMapBytes != expMapBytes) {
                        INFO(formatBytesMismatch(ds.name + " Map " + std::to_string(mapId) + " MAP",
                                                 origMapBytes, expMapBytes, false));
                        bool mapMatch = false;
                        CHECK(mapMatch);
                    }
                }

                // Clean up Mission instance before next iteration
                pMission.reset();
            }
            misMgr.mapManager().clearCache();
        }
    }
}

TEST_CASE("Edited ped route serializes with original binary compatibility", "[triad][routes][requires-data]") {
    std::string vanillaDir = getTestVanillaDataFolder();
    if (vanillaDir.empty()) {
        SUCCEED("Isolated ./test original data folder not present; skipping local edited route compatibility check");
        return;
    }

    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    TriadTempScope tmpScope("resynd_triad_route_compat_test");
    rs_utl::File::setOriginalDataFolder(vanillaDir);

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

    MemoryTileManager tileMgr;
    MissionManager misMgr(&tileMgr);

    std::filesystem::path origGame1 = std::filesystem::path(vanillaDir) / "GAME01.DAT";
    std::filesystem::path origMap1 = std::filesystem::path(vanillaDir) / "MAP01.DAT";
    auto pLd = std::make_unique<LevelData::LevelDataAll>();
    REQUIRE(misMgr.load_level_data(1, *pLd, origGame1.string(), false));
    std::unique_ptr<Mission> pMission(misMgr.create_mission(*pLd, origMap1.string()));
    REQUIRE(pMission != nullptr);

    // Spawn a civilian (occupying slot >= 64) initially walking/wandering
    PedInstance *pCiv = pMission->spawnPed(PedInstance::kPedTypeCivilian, TilePoint(35, 35, 1, 128, 128), 0);
    REQUIRE(pCiv != nullptr);
    REQUIRE(pCiv->id() >= 64);
    pCiv->setInitialLevelState(LevelData::kPeopleStateWalking);

    ScriptStep wp1, wp2, wp3;
    wp1.type = LevelData::kScenarioTypeGoto;
    wp1.targetPos = TilePoint(35, 35, 1, 128, 128);
    wp2.type = LevelData::kScenarioTypeGoto;
    wp2.targetPos = TilePoint(37, 35, 1, 128, 128);
    wp3.type = LevelData::kScenarioTypeGoto;
    wp3.targetPos = TilePoint(37, 37, 1, 128, 128);

    // Case A: Loop Route (original auto-loop: no Type 9 in scenarios)
    pCiv->setScriptSteps({wp1, wp2, wp3});
    pCiv->setScriptReleaseToWander(false);
    MissionManager::buildScriptedActionsForPed(pMission.get(), pCiv);
    REQUIRE(pCiv->isScriptLooping());
    REQUIRE_FALSE(pCiv->isScriptReleaseToWander());

    uint16_t civSlot = pCiv->id();
    std::filesystem::path tmpGameLoop = tmpScope.dir / "GAME01_loop.DAT";
    REQUIRE(MissionManager::exportMissionToBinary(pMission.get(), 1, tmpGameLoop.string()));

    auto pVerifyLd = std::make_unique<LevelData::LevelDataAll>();
    REQUIRE(misMgr.load_level_data(1, *pVerifyLd, tmpGameLoop.string(), false));

    const LevelData::People &rawCiv = pVerifyLd->people[civSlot];
    uint16_t startOff = rs_utl::READ_LE_UINT16(rawCiv.offset_scenario_start);
    uint16_t currOff = rs_utl::READ_LE_UINT16(rawCiv.offset_scenario_curr);
    REQUIRE(startOff >= 8);
    CHECK(currOff == startOff);
    CHECK(rawCiv.status == 0x01);
    CHECK(rawCiv.unkn14[5] == 0x01);
    CHECK((rawCiv.state & LevelData::kPeopleStateWalking) == 0);

    size_t s0 = startOff / 8;
    REQUIRE(s0 + 2 < 2048);
    CHECK(pVerifyLd->scenarios[s0].type == LevelData::kScenarioTypeGoto);
    CHECK(rs_utl::READ_LE_UINT16(pVerifyLd->scenarios[s0].next) == static_cast<uint16_t>((s0 + 1) * 8));
    CHECK(pVerifyLd->scenarios[s0 + 1].type == LevelData::kScenarioTypeGoto);
    CHECK(rs_utl::READ_LE_UINT16(pVerifyLd->scenarios[s0 + 1].next) == static_cast<uint16_t>((s0 + 2) * 8));
    CHECK(pVerifyLd->scenarios[s0 + 2].type == LevelData::kScenarioTypeGoto);
    CHECK(rs_utl::READ_LE_UINT16(pVerifyLd->scenarios[s0 + 2].next) == 0);

    // Reload loop export via create_mission and verify runtime action chain ends with ResetScriptedAction
    {
        std::unique_ptr<Mission> pReloadedLoop(misMgr.create_mission(*pVerifyLd, origMap1.string()));
        REQUIRE(pReloadedLoop != nullptr);
        PedInstance *pReloadedCiv = nullptr;
        for (size_t i = 0; i < pReloadedLoop->numPeds(); ++i) {
            if (pReloadedLoop->ped(i) && pReloadedLoop->ped(i)->id() == civSlot) {
                pReloadedCiv = pReloadedLoop->ped(i);
                break;
            }
        }
        REQUIRE(pReloadedCiv != nullptr);
        CHECK(pReloadedCiv->isScriptLooping());
        CHECK_FALSE(pReloadedCiv->isScriptReleaseToWander());
        MovementAction *tailLoop = pReloadedCiv->defaultAction();
        REQUIRE(tailLoop != nullptr);
        while (tailLoop->next() != nullptr) tailLoop = tailLoop->next();
        CHECK(dynamic_cast<ResetScriptedAction *>(tailLoop) != nullptr);
    }

    // Switch back to original edited mission and toggle to Release to Wander (Type 9)
    pCiv->setScriptReleaseToWander(true);
    MissionManager::buildScriptedActionsForPed(pMission.get(), pCiv);
    CHECK_FALSE(pCiv->isScriptLooping());
    CHECK(pCiv->isScriptReleaseToWander());

    std::filesystem::path tmpGameWander = tmpScope.dir / "GAME01_wander.DAT";
    REQUIRE(MissionManager::exportMissionToBinary(pMission.get(), 1, tmpGameWander.string()));
    REQUIRE(misMgr.load_level_data(1, *pVerifyLd, tmpGameWander.string(), false));

    const LevelData::People &rawCivW = pVerifyLd->people[civSlot];
    uint16_t startOffW = rs_utl::READ_LE_UINT16(rawCivW.offset_scenario_start);
    size_t w0 = startOffW / 8;
    REQUIRE(w0 + 3 < 2048);
    CHECK(pVerifyLd->scenarios[w0 + 3].type == LevelData::kScenarioTypeReset);
    CHECK(rs_utl::READ_LE_UINT16(pVerifyLd->scenarios[w0 + 3].next) == 0);

    {
        std::unique_ptr<Mission> pReloadedWander(misMgr.create_mission(*pVerifyLd, origMap1.string()));
        REQUIRE(pReloadedWander != nullptr);
        PedInstance *pReloadedCivW = nullptr;
        for (size_t i = 0; i < pReloadedWander->numPeds(); ++i) {
            if (pReloadedWander->ped(i) && pReloadedWander->ped(i)->id() == civSlot) {
                pReloadedCivW = pReloadedWander->ped(i);
                break;
            }
        }
        REQUIRE(pReloadedCivW != nullptr);
        CHECK_FALSE(pReloadedCivW->isScriptLooping());
        CHECK(pReloadedCivW->isScriptReleaseToWander());
        MovementAction *tailWander = pReloadedCivW->defaultAction();
        REQUIRE(tailWander != nullptr);
        while (tailWander->next() != nullptr) tailWander = tailWander->next();
        CHECK(dynamic_cast<ReleaseToWanderAction *>(tailWander) != nullptr);
    }

    pMission.reset();
    misMgr.mapManager().clearCache();
}

TEST_CASE("Ped Movement and Route status/state_base forward compatibility on export", "[triad][routes][requires-data]") {
    std::string vanillaDir = getTestVanillaDataFolder();
    if (vanillaDir.empty()) {
        SUCCEED("Isolated ./test original data folder not present; skipping forward compatibility route/movement check");
        return;
    }

    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    TriadTempScope tmpScope("resynd_triad_movement_compat_test");
    rs_utl::File::setOriginalDataFolder(vanillaDir);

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

    MemoryTileManager tileMgr;
    MissionManager misMgr(&tileMgr);

    std::filesystem::path origGame2 = std::filesystem::path(vanillaDir) / "GAME02.DAT";
    std::filesystem::path origMap2 = std::filesystem::path(vanillaDir) / "MAP02.DAT";
    auto pLd = std::make_unique<LevelData::LevelDataAll>();
    REQUIRE(misMgr.load_level_data(2, *pLd, origGame2.string(), false));
    std::unique_ptr<Mission> pMission(misMgr.create_mission(*pLd, origMap2.string()));
    REQUIRE(pMission != nullptr);

    // 1. Newly spawned wandering Civilian -> status=0x1D, state_base=0x1D
    PedInstance *pNewWalk = pMission->spawnPed(PedInstance::kPedTypeCivilian, TilePoint(35, 35, 1, 128, 128), 0);
    REQUIRE(pNewWalk != nullptr);
    pNewWalk->setInitialLevelState(LevelData::kPeopleStateWalking);

    // 2. Newly spawned stationary Civilian -> status=0x00, state_base=0x00
    PedInstance *pNewStat = pMission->spawnPed(PedInstance::kPedTypeCivilian, TilePoint(36, 35, 1, 128, 128), 0);
    REQUIRE(pNewStat != nullptr);
    pNewStat->setInitialLevelState(0x00);

    // 3. Newly spawned Enemy Agent (even if 0x10 is forced) -> walking bit cleared
    PedInstance *pNewAgent = pMission->spawnPed(PedInstance::kPedTypeAgent, TilePoint(37, 35, 1, 128, 128), 0, 1, 5);
    REQUIRE(pNewAgent != nullptr);
    pNewAgent->setInitialLevelState(LevelData::kPeopleStateWalking);

    // 4. Find an existing wandering Civilian (status == 0x1D) and another to add a route to
    PedInstance *pToggleToStat = nullptr;
    PedInstance *pAddRouteFromWander = nullptr;
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        PedInstance *cand = pMission->ped(i);
        if (!cand || cand->isDead() || cand->type() != PedInstance::kPedTypeCivilian || cand->inVehicle()) continue;
        if (!cand->scriptSteps().empty()) continue;
        if (pLd->people[cand->id()].status == 0x1D && (pLd->people[cand->id()].state & LevelData::kPeopleStateWalking)) {
            if (!pToggleToStat) pToggleToStat = cand;
            else if (!pAddRouteFromWander) { pAddRouteFromWander = cand; break; }
        }
    }
    REQUIRE(pToggleToStat != nullptr);
    REQUIRE(pAddRouteFromWander != nullptr);

    pToggleToStat->setInitialLevelState(0x00);

    ScriptStep wp1, wp2;
    wp1.type = LevelData::kScenarioTypeGoto;
    wp1.targetPos = pAddRouteFromWander->position();
    wp2.type = LevelData::kScenarioTypeGoto;
    wp2.targetPos = TilePoint(pAddRouteFromWander->tileX() + 1, pAddRouteFromWander->tileY(), pAddRouteFromWander->tileZ(), 128, 128);
    pAddRouteFromWander->setScriptSteps({ wp1, wp2 });
    pAddRouteFromWander->setScriptReleaseToWander(false);

    std::filesystem::path tmpGame = tmpScope.dir / "GAME02_compat.DAT";
    REQUIRE(MissionManager::exportMissionToBinary(pMission.get(), 2, tmpGame.string()));

    auto pVerifyLd = std::make_unique<LevelData::LevelDataAll>();
    REQUIRE(misMgr.load_level_data(2, *pVerifyLd, tmpGame.string(), false));

    CHECK(pVerifyLd->people[pNewWalk->id()].state == LevelData::kPeopleStateWalking);
    CHECK(pVerifyLd->people[pNewWalk->id()].status == 0x1D);
    CHECK(pVerifyLd->people[pNewWalk->id()].unkn14[5] == 0x1D);

    CHECK(pVerifyLd->people[pNewStat->id()].state == 0x00);
    CHECK(pVerifyLd->people[pNewStat->id()].status == 0x00);
    CHECK(pVerifyLd->people[pNewStat->id()].unkn14[5] == 0x00);

    CHECK((pVerifyLd->people[pNewAgent->id()].state & LevelData::kPeopleStateWalking) == 0);

    CHECK(pVerifyLd->people[pToggleToStat->id()].state == 0x00);
    CHECK(pVerifyLd->people[pToggleToStat->id()].status == 0x00);
    CHECK(pVerifyLd->people[pToggleToStat->id()].unkn14[5] == 0x00);

    CHECK((pVerifyLd->people[pAddRouteFromWander->id()].state & LevelData::kPeopleStateWalking) == 0);
    CHECK(pVerifyLd->people[pAddRouteFromWander->id()].status == 0x01);
    CHECK(pVerifyLd->people[pAddRouteFromWander->id()].unkn14[5] == 0x01);

    // 5. Clear route on an existing routed mission-2 ped while keeping wandering -> restores 0x1D
    std::filesystem::path tmpGameCleared = tmpScope.dir / "GAME02_cleared.DAT";
    {
        std::unique_ptr<Mission> pFromRouted(misMgr.create_mission(*pVerifyLd, origMap2.string()));
        REQUIRE(pFromRouted != nullptr);
        PedInstance *pCleared = nullptr;
        for (size_t i = 0; i < pFromRouted->numPeds(); ++i) {
            if (pFromRouted->ped(i) && pFromRouted->ped(i)->id() == pAddRouteFromWander->id()) {
                pCleared = pFromRouted->ped(i);
                break;
            }
        }
        REQUIRE(pCleared != nullptr);
        pCleared->clearScriptSteps();
        pCleared->setInitialLevelState(LevelData::kPeopleStateWalking);
        REQUIRE(MissionManager::exportMissionToBinary(pFromRouted.get(), 2, tmpGameCleared.string()));
        REQUIRE(misMgr.load_level_data(2, *pVerifyLd, tmpGameCleared.string(), false));
        CHECK(pVerifyLd->people[pCleared->id()].status == 0x1D);
        CHECK(pVerifyLd->people[pCleared->id()].unkn14[5] == 0x1D);
        CHECK(rs_utl::READ_LE_UINT16(pVerifyLd->people[pCleared->id()].offset_scenario_start) == 0);
    }

    pMission.reset();
    misMgr.mapManager().clearCache();
}
