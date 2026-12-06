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
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "rs-kernel/mgr/agentmanager.h"
#include "rs-kernel/mgr/missionmanager.h"
#include "rs-kernel/mgr/modmanager.h"
#include "rs-kernel/mgr/weaponmanager.h"
#include "rs-kernel/model/leveldata.h"
#include "rs-kernel/model/mission.h"
#include "rs-engine/gfx/animationloader.h"
#include "rs-engine/gfx/animationmanager.h"
#include "rs-engine/appcontext.h"
#include "rs-engine/system/system.h"
#include "rs-utils/common.h"
#include "rs-utils/io/file.h"
#include "briefing_io.h"
#include "editor_commands.h"
#include "testcase.h"

using namespace rs_knl;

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

std::string formatBytesMismatch(const std::string &label,
                                  const std::vector<uint8_t> &expected,
                                  const std::vector<uint8_t> &actual) {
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
    return os.str();
}

struct BriefingTempScope {
    std::filesystem::path dir;
    explicit BriefingTempScope(const std::string &prefix) {
        dir = std::filesystem::temp_directory_path() / prefix;
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        std::filesystem::create_directories(dir, ec);
    }
    ~BriefingTempScope() {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        initTestDataFolders();
    }
};

} // namespace

TEST_CASE("Original mission briefing bit-identical round-trip (local test assets)", "[editor][briefing][roundtrip][local][requires-data]") {
    std::string vanillaDir = getTestVanillaDataFolder();
    std::string datadiskDir = getTestDatadiskDataFolder();
    if (vanillaDir.empty() && datadiskDir.empty()) {
        SUCCEED("Isolated ./test original data folders not present; skipping local briefing round-trip check");
        return;
    }

    BriefingTempScope tmpScope("resynd_briefing_roundtrip_test");

    struct DatasetEntry {
        std::string name;
        std::string path;
    };
    std::vector<DatasetEntry> datasets;
    if (!vanillaDir.empty()) datasets.push_back({"Vanilla", vanillaDir});
    if (!datadiskDir.empty()) datasets.push_back({"AmericanRevolt", datadiskDir});

    MemoryTileManager tileMgr;
    MissionManager misMgr(&tileMgr);

    for (const auto &ds : datasets) {
        DYNAMIC_SECTION("Dataset: " << ds.name) {
            rs_utl::File::setOriginalDataFolder(ds.path);
            std::filesystem::path dataDir(ds.path);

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

                rs_win_editor::MissionPropertiesData props;
                props.missionId = missionId;
                props.mapId = mapId;
                props.sourceDir = dataDir;
                REQUIRE(rs_win_editor::BriefingIO::loadAllBriefingLanguages(missionId, dataDir, props));

                for (int langIdx = 0; langIdx < 4; ++langIdx) {
                    std::string missFile = rs_win_editor::BriefingIO::getBriefingFilename(missionId, langIdx);
                    std::filesystem::path origMissPath = dataDir / missFile;
                    if (!std::filesystem::exists(origMissPath)) {
                        for (auto &ch : missFile) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                        origMissPath = dataDir / missFile;
                    }
                    if (!std::filesystem::exists(origMissPath)) continue;

                    REQUIRE(props.langs[langIdx].available);
                    std::filesystem::path tmpMissPath = tmpScope.dir / (ds.name + "_" + origMissPath.filename().string());
                    REQUIRE(rs_win_editor::BriefingIO::saveBriefingLangToPath(tmpMissPath.string(), props, langIdx));

                    std::vector<uint8_t> origMissBytes, expMissBytes;
                    REQUIRE(readBinaryBytes(origMissPath, origMissBytes));
                    REQUIRE(readBinaryBytes(tmpMissPath, expMissBytes));
                    if (origMissBytes != expMissBytes) {
                        INFO(formatBytesMismatch(ds.name + " Mission " + std::to_string(missionId) + " " + origMissPath.filename().string(),
                                                 origMissBytes, expMissBytes));
                        bool missMatch = false;
                        CHECK(missMatch);
                    }
                }
            }
        }
    }
}

TEST_CASE("Edit-save-revert triad round-trip preserves CP437 briefings and empty air tiles", "[editor][triad][revert][requires-data]") {
    std::string vanillaDir = getTestVanillaDataFolder();
    if (vanillaDir.empty()) {
        SUCCEED("Isolated ./test original data folder not present; skipping local edit-save-revert check");
        return;
    }

    rs_eng::AppContext appCtx;
    auto pSys = rs_eng::System::createSystem();
    BriefingTempScope tmpScope("resynd_triad_revert_test");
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

    std::filesystem::path dataDir(vanillaDir);

    SECTION("CP437 non-English briefing edit-save-reload-revert-save is bit-identical") {
        rs_win_editor::MissionPropertiesData props;
        props.missionId = 2;
        props.mapId = 2;
        props.sourceDir = dataDir;
        REQUIRE(rs_win_editor::BriefingIO::loadAllBriefingLanguages(2, dataDir, props));

        // Verify Italian (lang 2) '1º SQUADRA' and German (lang 3) 'SPÄHTRUPP' decode accurately
        std::wstring itWide = rs_win_editor::BriefingIO::cp437ToWString(props.langs[2].baseBriefing);
        std::wstring deWide = rs_win_editor::BriefingIO::cp437ToWString(props.langs[3].baseBriefing);
        CHECK(itWide.find(L"1\u00BA SQUADRA") != std::wstring::npos);
        CHECK(deWide.find(L"SP\u00C4HTRUPP") != std::wstring::npos);
        CHECK(itWide.find(L'\uFFFD') == std::wstring::npos);
        CHECK(deWide.find(L'\uFFFD') == std::wstring::npos);

        // Edit across all 4 languages via the exact CP437 UI conversion path and save to temp dir
        for (int langIdx = 0; langIdx < 4; ++langIdx) {
            REQUIRE(props.langs[langIdx].available);
            props.syncLangToActive(langIdx);

            std::wstring baseW = rs_win_editor::BriefingIO::cp437ToWString(props.baseBriefing);
            std::wstring info3W = rs_win_editor::BriefingIO::cp437ToWString(props.info3Briefing);
            baseW += L" EDIT";
            if (!info3W.empty()) info3W += L" EDIT";

            props.baseBriefing = rs_win_editor::BriefingIO::wStringToCp437(baseW);
            if (!info3W.empty()) props.info3Briefing = rs_win_editor::BriefingIO::wStringToCp437(info3W);
            props.syncActiveToLang(langIdx);
            props.langs[langIdx].modified = true;

            std::filesystem::path editPath = tmpScope.dir / rs_win_editor::BriefingIO::getBriefingFilename(2, langIdx);
            REQUIRE(rs_win_editor::BriefingIO::saveBriefingLangToPath(editPath.string(), props, langIdx));
        }

        // Reload from edited temp files, revert edits via UI conversion helpers, and re-save
        rs_win_editor::MissionPropertiesData reloaded;
        reloaded.missionId = 2;
        reloaded.mapId = 2;
        reloaded.sourceDir = tmpScope.dir;
        REQUIRE(rs_win_editor::BriefingIO::loadAllBriefingLanguages(2, tmpScope.dir, reloaded));

        for (int langIdx = 0; langIdx < 4; ++langIdx) {
            REQUIRE(reloaded.langs[langIdx].available);
            reloaded.syncLangToActive(langIdx);

            std::wstring baseW = rs_win_editor::BriefingIO::cp437ToWString(reloaded.baseBriefing);
            std::wstring info3W = rs_win_editor::BriefingIO::cp437ToWString(reloaded.info3Briefing);
            REQUIRE(baseW.size() >= 5);
            REQUIRE(baseW.substr(baseW.size() - 5) == L" EDIT");
            baseW.erase(baseW.size() - 5);
            if (!info3W.empty()) {
                REQUIRE(info3W.size() >= 5);
                REQUIRE(info3W.substr(info3W.size() - 5) == L" EDIT");
                info3W.erase(info3W.size() - 5);
            }

            reloaded.baseBriefing = rs_win_editor::BriefingIO::wStringToCp437(baseW);
            if (!info3W.empty()) reloaded.info3Briefing = rs_win_editor::BriefingIO::wStringToCp437(info3W);
            reloaded.syncActiveToLang(langIdx);
            reloaded.langs[langIdx].modified = true;

            std::string fname = rs_win_editor::BriefingIO::getBriefingFilename(2, langIdx);
            std::filesystem::path revertedPath = tmpScope.dir / ("reverted_" + fname);
            REQUIRE(rs_win_editor::BriefingIO::saveBriefingLangToPath(revertedPath.string(), reloaded, langIdx));

            for (auto &ch : fname) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            std::filesystem::path origPath = dataDir / fname;
            std::vector<uint8_t> origBytes, revBytes;
            REQUIRE(readBinaryBytes(origPath, origBytes));
            REQUIRE(readBinaryBytes(revertedPath, revBytes));
            if (origBytes != revBytes) {
                INFO(formatBytesMismatch("Mission 2 revert " + fname, origBytes, revBytes));
                bool match = false;
                CHECK(match);
            }
        }
    }

    SECTION("Map tile paint-save-delete-save restores canonical empty air tile bit-identically") {
        MemoryTileManager tileMgr;
        MissionManager misMgr(&tileMgr);
        misMgr.mapManager().setApplyPatches(false);

        std::filesystem::path origGame2 = dataDir / "GAME02.DAT";
        std::filesystem::path origMap2 = dataDir / "MAP02.DAT";
        auto pLd = std::make_unique<LevelData::LevelDataAll>();
        REQUIRE(misMgr.load_level_data(2, *pLd, origGame2.string(), false));
        std::unique_ptr<Mission> pMission(misMgr.create_mission(*pLd, origMap2.string()));
        REQUIRE(pMission != nullptr);
        REQUIRE(pMission->map() != nullptr);

        // Paint tiles at (43, 61, 2) and (43, 62, 2) and save
        REQUIRE(pMission->map()->setTileAt(43, 61, 2, 41));
        REQUIRE(pMission->map()->setTileAt(43, 62, 2, 36));
        std::filesystem::path editedMap2 = tmpScope.dir / "MAP02_edited.DAT";
        REQUIRE(pMission->map()->exportBinary(editedMap2.string()));

        // Delete those two tiles using getEmptyTileIdForCell (same as WinMapViewport::deleteSelection)
        uint8_t empty1 = rs_win_editor::getEmptyTileIdForCell(pMission->map(), 43, 61, 2);
        uint8_t empty2 = rs_win_editor::getEmptyTileIdForCell(pMission->map(), 43, 62, 2);
        CHECK(empty1 == 3);
        CHECK(empty2 == 3);
        REQUIRE(pMission->map()->setTileAt(43, 61, 2, empty1));
        REQUIRE(pMission->map()->setTileAt(43, 62, 2, empty2));

        std::filesystem::path revertedMap2 = tmpScope.dir / "MAP02_reverted.DAT";
        REQUIRE(pMission->map()->exportBinary(revertedMap2.string()));

        std::vector<uint8_t> origMapBytes, revMapBytes;
        REQUIRE(readBinaryBytes(origMap2, origMapBytes));
        REQUIRE(readBinaryBytes(revertedMap2, revMapBytes));
        if (origMapBytes != revMapBytes) {
            INFO(formatBytesMismatch("MAP02 revert", origMapBytes, revMapBytes));
            bool match = false;
            CHECK(match);
        }

        pMission.reset();
        misMgr.mapManager().clearCache();
    }
}
