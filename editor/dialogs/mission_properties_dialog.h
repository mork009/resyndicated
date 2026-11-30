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

#ifndef EDITOR_MISSION_PROPERTIES_DIALOG_H_
#define EDITOR_MISSION_PROPERTIES_DIALOG_H_

#include <windows.h>
#include <string>
#include <vector>
#include <filesystem>
#include <format>

#include "briefing_io.h"

namespace rs_win_editor {

class MissionPropertiesDialog {
public:
    static bool show(HWND hParent, MissionPropertiesData &data);
    static bool loadBriefingData(int missionId, int language, MissionPropertiesData &data, const std::filesystem::path &dir = {}) {
        return BriefingIO::loadBriefingData(missionId, language, data, dir);
    }
    static bool loadAllBriefingLanguages(int missionId, const std::filesystem::path &dir, MissionPropertiesData &data) {
        return BriefingIO::loadAllBriefingLanguages(missionId, dir, data);
    }
    static bool saveBriefingData(int missionId, int language, const MissionPropertiesData &data, const std::string &customPath = "") {
        return BriefingIO::saveBriefingData(missionId, language, data, customPath);
    }
    static bool loadBriefingDataFromPath(const std::string &path, MissionPropertiesData &data) {
        return BriefingIO::loadBriefingDataFromPath(path, data);
    }
    static bool loadBriefingLangFromPath(const std::string &path, MissionPropertiesData &data, int langIdx) {
        return BriefingIO::loadBriefingLangFromPath(path, data, langIdx);
    }
    static bool saveBriefingDataToPath(const std::string &path, const MissionPropertiesData &data) {
        return BriefingIO::saveBriefingDataToPath(path, data);
    }
    static bool saveBriefingLangToPath(const std::string &path, const MissionPropertiesData &data, int langIdx) {
        return BriefingIO::saveBriefingLangToPath(path, data, langIdx);
    }
    static inline std::string getBriefingFilename(int missionId, int language) {
        return BriefingIO::getBriefingFilename(missionId, language);
    }
    static inline const wchar_t* getLanguageName(int language) {
        return BriefingIO::getLanguageName(language);
    }
};

} // namespace rs_win_editor

#endif // EDITOR_MISSION_PROPERTIES_DIALOG_H_
