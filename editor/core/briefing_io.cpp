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

#include "briefing_io.h"

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "rs-utils/io/dernc.h"
#include "rs-utils/io/file.h"

namespace rs_win_editor {

namespace {

constexpr uint16_t kCp437HighToUnicode[128] = {
    // 0x80..0x8F
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
    0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
    // 0x90..0x9F
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
    0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
    // 0xA0..0xAF
    0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
    0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
    // 0xB0..0xBF
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
    0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
    // 0xC0..0xCF
    0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F,
    0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
    // 0xD0..0xDF
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B,
    0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
    // 0xE0..0xEF
    0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,
    0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
    // 0xF0..0xFF
    0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248,
    0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0
};

} // namespace

std::wstring BriefingIO::cp437ToWString(const std::string &str) {
    std::wstring result;
    result.reserve(str.size());
    for (unsigned char uc : str) {
        if (uc < 0x80) {
            result.push_back(static_cast<wchar_t>(uc));
        } else {
            result.push_back(static_cast<wchar_t>(kCp437HighToUnicode[uc - 0x80]));
        }
    }
    return result;
}

std::string BriefingIO::wStringToCp437(const std::wstring &wstr) {
    std::string result;
    result.reserve(wstr.size());
    for (wchar_t wc : wstr) {
        uint32_t cp = static_cast<uint32_t>(wc);
        if (cp < 0x80) {
            result.push_back(static_cast<char>(cp));
            continue;
        }
        bool matched = false;
        for (int i = 0; i < 128; ++i) {
            if (kCp437HighToUnicode[i] == cp) {
                result.push_back(static_cast<char>(0x80 + i));
                matched = true;
                break;
            }
        }
        if (matched) continue;

        switch (cp) {
            case 0x00C0: result.push_back(static_cast<char>(0x85)); break; // À -> à
            case 0x00C1: result.push_back(static_cast<char>(0xA0)); break; // Á -> á
            case 0x00C2: result.push_back(static_cast<char>(0x83)); break; // Â -> â
            case 0x00C8: result.push_back(static_cast<char>(0x8A)); break; // È -> è
            case 0x00CA: result.push_back(static_cast<char>(0x88)); break; // Ê -> ê
            case 0x00CB: result.push_back(static_cast<char>(0x89)); break; // Ë -> ë
            case 0x00CC: result.push_back(static_cast<char>(0x8D)); break; // Ì -> ì
            case 0x00CD: result.push_back(static_cast<char>(0xA1)); break; // Í -> í
            case 0x00CE: result.push_back(static_cast<char>(0x8C)); break; // Î -> î
            case 0x00CF: result.push_back(static_cast<char>(0x8B)); break; // Ï -> ï
            case 0x00D2: result.push_back(static_cast<char>(0x95)); break; // Ò -> ò
            case 0x00D3: result.push_back(static_cast<char>(0xA2)); break; // Ó -> ó
            case 0x00D4: result.push_back(static_cast<char>(0x93)); break; // Ô -> ô
            case 0x00D9: result.push_back(static_cast<char>(0x97)); break; // Ù -> ù
            case 0x00DA: result.push_back(static_cast<char>(0xA3)); break; // Ú -> ú
            case 0x00DB: result.push_back(static_cast<char>(0x96)); break; // Û -> û
            default:     result.push_back('?'); break;
        }
    }
    return result;
}

void BriefingIO::setDefaultBriefingTemplateForLang(MissionBriefingLang &lang) {
    lang.available = true;
    lang.modified = false;
    lang.sessionEdited = false;
    lang.wasCompressed = false;
    lang.loadedInfoCost1 = 100;
    lang.loadedInfoCost2 = 250;
    lang.loadedInfoCost3 = 400;
    lang.loadedEnhCost1 = 100;
    lang.loadedEnhCost2 = 250;
    lang.loadedEnhCost3 = 400;
    lang.baseBriefing = "MISSION OBJECTIVE:\nInfiltrate the target area and complete all assigned tasks.\nEliminate any hostile syndicate agents.";
    lang.info1Briefing = "INTEL LEVEL 1:\nSecurity forces have been alerted. Patrols frequent the main road.";
    lang.info2Briefing = "INTEL LEVEL 2:\nTarget coordinates confirmed. Heavy vehicle parked nearby.";
    lang.info3Briefing = "TACTICS:\nA single agent can infiltrate the area discreetly. Maintain backup outside if needed.";
    lang.infoCostLines = { "100", "250", "400" };
    lang.enhCostLines = { "100", "250", "400" };
    lang.briefingSections = { lang.baseBriefing, lang.info1Briefing, lang.info2Briefing, lang.info3Briefing };
    lang.pipeSeps.clear();
    lang.rawHeaderSection0.clear();
    lang.rawHeaderSection1.clear();
}

void BriefingIO::setDefaultBriefingTemplate(MissionPropertiesData &data) {
    data.infoCost1 = 100;
    data.infoCost2 = 250;
    data.infoCost3 = 400;
    data.enhCost1 = 100;
    data.enhCost2 = 250;
    data.enhCost3 = 400;
    int curLang = (data.language >= 0 && data.language <= 3) ? data.language : 0;
    setDefaultBriefingTemplateForLang(data.langs[curLang]);
    data.syncLangToActive(curLang);
}

bool BriefingIO::parseBriefingBufferToLang(const uint8_t *loaded, size_t size, MissionPropertiesData &data, int langIdx, bool wasCompressed) {
    if (!loaded || size == 0 || langIdx < 0 || langIdx > 3) {
        return false;
    }

    const char *buf = reinterpret_cast<const char*>(loaded);
    std::string content(buf, size);

    std::vector<std::string> sections;
    std::vector<std::string> pipeSeps;
    size_t pos = 0;
    while (true) {
        size_t nextPipe = content.find('|', pos);
        if (nextPipe == std::string::npos) {
            sections.push_back(content.substr(pos));
            break;
        }
        sections.push_back(content.substr(pos, nextPipe - pos));
        size_t sepStart = nextPipe;
        pos = nextPipe + 1;
        if (pos < content.size() && content[pos] == '\r') pos++;
        if (pos < content.size() && content[pos] == '\n') pos++;
        pipeSeps.push_back(content.substr(sepStart, pos - sepStart));
    }

    auto &langSlot = data.langs[langIdx];
    langSlot.available = true;
    langSlot.modified = false;
    langSlot.sessionEdited = false;
    langSlot.wasCompressed = wasCompressed;
    langSlot.pipeSeps = std::move(pipeSeps);
    langSlot.rawHeaderSection0 = (!sections.empty()) ? sections[0] : "";
    langSlot.rawHeaderSection1 = (sections.size() > 1) ? sections[1] : "";

    // Parse info costs lines (reset costs first so 2-tier missions don't retain a phantom 400)
    int parsedInfo1 = 0, parsedInfo2 = 0, parsedInfo3 = 0;
    langSlot.infoCostLines.clear();
    if (!sections.empty()) {
        std::istringstream iss(sections[0]);
        std::string line;
        while (std::getline(iss, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
            if (!line.empty()) langSlot.infoCostLines.push_back(line);
        }
        if (langSlot.infoCostLines.size() > 0) parsedInfo1 = std::atoi(langSlot.infoCostLines[0].c_str());
        if (langSlot.infoCostLines.size() > 1) parsedInfo2 = std::atoi(langSlot.infoCostLines[1].c_str());
        if (langSlot.infoCostLines.size() > 2) parsedInfo3 = std::atoi(langSlot.infoCostLines[2].c_str());
    }
    langSlot.loadedInfoCost1 = parsedInfo1;
    langSlot.loadedInfoCost2 = parsedInfo2;
    langSlot.loadedInfoCost3 = parsedInfo3;

    // Parse enh costs lines
    int parsedEnh1 = 0, parsedEnh2 = 0, parsedEnh3 = 0;
    langSlot.enhCostLines.clear();
    if (sections.size() > 1) {
        std::istringstream iss(sections[1]);
        std::string line;
        while (std::getline(iss, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
            if (!line.empty()) langSlot.enhCostLines.push_back(line);
        }
        if (langSlot.enhCostLines.size() > 0) parsedEnh1 = std::atoi(langSlot.enhCostLines[0].c_str());
        if (langSlot.enhCostLines.size() > 1) parsedEnh2 = std::atoi(langSlot.enhCostLines[1].c_str());
        if (langSlot.enhCostLines.size() > 2) parsedEnh3 = std::atoi(langSlot.enhCostLines[2].c_str());
    }
    langSlot.loadedEnhCost1 = parsedEnh1;
    langSlot.loadedEnhCost2 = parsedEnh2;
    langSlot.loadedEnhCost3 = parsedEnh3;

    if (langIdx == data.language || !data.langs[data.language].available) {
        data.infoCost1 = parsedInfo1;
        data.infoCost2 = parsedInfo2;
        data.infoCost3 = parsedInfo3;
        data.enhCost1 = parsedEnh1;
        data.enhCost2 = parsedEnh2;
        data.enhCost3 = parsedEnh3;
    }

    // Parse briefing text sections (sections 2+)
    langSlot.briefingSections.clear();
    for (size_t i = 2; i < sections.size(); ++i) {
        langSlot.briefingSections.push_back(sections[i]);
    }

    auto trimEnd = [](const std::string &s) {
        std::string res = s;
        while (!res.empty() && (res.back() == '\n' || res.back() == '\r')) res.pop_back();
        return res;
    };

    langSlot.baseBriefing = langSlot.briefingSections.size() > 0 ? trimEnd(langSlot.briefingSections[0]) : "";
    langSlot.info1Briefing = langSlot.briefingSections.size() > 1 ? trimEnd(langSlot.briefingSections[1]) : "";
    langSlot.info2Briefing = langSlot.briefingSections.size() > 2 ? trimEnd(langSlot.briefingSections[2]) : "";
    langSlot.info3Briefing = langSlot.briefingSections.size() > 3 ? trimEnd(langSlot.briefingSections[3]) : "";

    if (langIdx == data.language) {
        data.syncLangToActive(langIdx);
    }

    return true;
}

bool BriefingIO::loadBriefingLangFromPath(const std::string &path, MissionPropertiesData &data, int langIdx) {
    if (path.empty() || !std::filesystem::exists(path) || langIdx < 0 || langIdx > 3) {
        return false;
    }

    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in.is_open()) return false;
    std::streamsize sz = in.tellg();
    if (sz <= 0) return false;
    in.seekg(0, std::ios::beg);

    std::vector<uint8_t> buffer(static_cast<size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(buffer.data()), sz)) return false;

    if (rnc::isRncCompressed(buffer.data())) {
        size_t unpLen = 0;
        if (rnc::unpackedLength(buffer.data(), unpLen) == rnc::kOk && unpLen > 0) {
            std::vector<uint8_t> unpacked(unpLen);
            size_t realSize = 0;
            if (rnc::unpack(buffer.data(), unpacked.data(), realSize) >= 0 && realSize > 0) {
                return parseBriefingBufferToLang(unpacked.data(), realSize, data, langIdx, true);
            }
        }
    }

    return parseBriefingBufferToLang(buffer.data(), buffer.size(), data, langIdx, false);
}

bool BriefingIO::loadBriefingDataFromPath(const std::string &path, MissionPropertiesData &data) {
    if (path.empty() || !std::filesystem::exists(path)) {
        setDefaultBriefingTemplate(data);
        return false;
    }
    bool ok = loadBriefingLangFromPath(path, data, data.language);
    if (!ok) {
        setDefaultBriefingTemplate(data);
    }
    return ok;
}

bool BriefingIO::loadBriefingData(int missionId, int language, MissionPropertiesData &data, const std::filesystem::path &dir) {
    std::filesystem::path searchDir = !dir.empty() ? dir : data.sourceDir;
    std::string filename = getBriefingFilename(missionId, language);

    if (!searchDir.empty()) {
        std::filesystem::path customCandidate = searchDir / filename;
        if (std::filesystem::exists(customCandidate)) {
            return loadBriefingLangFromPath(customCandidate.string(), data, language);
        }
    }

    std::string fullPath = rs_utl::File::getOriginalDataFullPath(filename);
    if (std::filesystem::exists(fullPath)) {
        return loadBriefingLangFromPath(fullPath, data, language);
    }

    size_t size = 0;
    uint8_t *loaded = rs_utl::File::loadOriginalFile(filename, size);
    if (!loaded || size == 0) {
        setDefaultBriefingTemplate(data);
        return false;
    }

    bool res = parseBriefingBufferToLang(loaded, size, data, language, false);
    delete[] loaded;
    return res;
}

bool BriefingIO::loadAllBriefingLanguages(int missionId, const std::filesystem::path &dir, MissionPropertiesData &data) {
    bool anyLoaded = false;
    for (int i = 0; i < 4; ++i) {
        std::string filename = getBriefingFilename(missionId, i);
        bool loaded = false;

        if (!dir.empty()) {
            std::filesystem::path candidate = dir / filename;
            if (std::filesystem::exists(candidate)) {
                loaded = loadBriefingLangFromPath(candidate.string(), data, i);
            }
        }

        if (!loaded) {
            std::string fullPath = rs_utl::File::getOriginalDataFullPath(filename);
            if (std::filesystem::exists(fullPath)) {
                loaded = loadBriefingLangFromPath(fullPath, data, i);
            }
        }

        if (!loaded) {
            size_t size = 0;
            uint8_t *packed = rs_utl::File::loadOriginalFile(filename, size);
            if (packed && size > 0) {
                loaded = parseBriefingBufferToLang(packed, size, data, i, false);
                delete[] packed;
            }
        }

        if (loaded) {
            data.langs[i].available = true;
            data.langs[i].modified = false;
            data.langs[i].sessionEdited = false;
            anyLoaded = true;
        } else {
            data.langs[i].available = false;
            data.langs[i].modified = false;
            data.langs[i].sessionEdited = false;
        }
    }

    if (!data.langs[0].available) {
        setDefaultBriefingTemplateForLang(data.langs[0]);
        data.langs[0].available = true;
        data.langs[0].sessionEdited = false;
    }

    if (data.language < 0 || data.language > 3 || !data.langs[data.language].available) {
        data.language = 0;
    }
    data.syncLangToActive(data.language);
    if (data.langs[data.language].available && !data.langs[data.language].infoCostLines.empty()) {
        data.infoCost1 = data.langs[data.language].loadedInfoCost1;
        data.infoCost2 = data.langs[data.language].loadedInfoCost2;
        data.infoCost3 = data.langs[data.language].loadedInfoCost3;
        data.enhCost1 = data.langs[data.language].loadedEnhCost1;
        data.enhCost2 = data.langs[data.language].loadedEnhCost2;
        data.enhCost3 = data.langs[data.language].loadedEnhCost3;
    }

    return anyLoaded;
}

bool BriefingIO::saveBriefingLangToPath(const std::string &path, const MissionPropertiesData &data, int langIdx) {
    if (path.empty() || langIdx < 0 || langIdx > 3) return false;

    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) return false;

    const auto &langData = data.langs[langIdx];

    bool isActiveLang = (langIdx == data.language);
    bool infoCostsChanged = isActiveLang &&
                            (data.infoCost1 != langData.loadedInfoCost1 ||
                             data.infoCost2 != langData.loadedInfoCost2 ||
                             data.infoCost3 != langData.loadedInfoCost3);
    bool enhCostsChanged = isActiveLang &&
                           (data.enhCost1 != langData.loadedEnhCost1 ||
                            data.enhCost2 != langData.loadedEnhCost2 ||
                            data.enhCost3 != langData.loadedEnhCost3);

    std::vector<std::string> outInfoCosts = langData.infoCostLines;
    if (infoCostsChanged || (!langData.pipeSeps.empty() ? false : outInfoCosts.empty())) {
        if (outInfoCosts.empty()) {
            if (data.infoCost1 > 0 || data.infoCost2 > 0 || data.infoCost3 > 0) {
                outInfoCosts.push_back(std::to_string(data.infoCost1));
                if (data.infoCost2 > 0 || data.infoCost3 > 0) outInfoCosts.push_back(std::to_string(data.infoCost2));
                if (data.infoCost3 > 0) outInfoCosts.push_back(std::to_string(data.infoCost3));
            }
        } else {
            outInfoCosts[0] = std::to_string(data.infoCost1);
            if (outInfoCosts.size() > 1) outInfoCosts[1] = std::to_string(data.infoCost2);
            else if (data.infoCost2 > 0 || data.infoCost3 > 0) outInfoCosts.push_back(std::to_string(data.infoCost2));
            if (outInfoCosts.size() > 2) outInfoCosts[2] = std::to_string(data.infoCost3);
            else if (data.infoCost3 > 0) outInfoCosts.push_back(std::to_string(data.infoCost3));
        }
    }

    auto updateCostWithSuffix = [](std::string &target, int val) {
        std::string suffix;
        for (char c : target) {
            if (c < '0' || c > '9') suffix += c;
        }
        target = std::to_string(val) + suffix;
    };
    std::vector<std::string> outEnhCosts = langData.enhCostLines;
    if (enhCostsChanged || (!langData.pipeSeps.empty() ? false : outEnhCosts.empty())) {
        if (outEnhCosts.empty()) {
            if (data.enhCost1 > 0 || data.enhCost2 > 0 || data.enhCost3 > 0) {
                outEnhCosts.push_back(std::to_string(data.enhCost1));
                if (data.enhCost2 > 0 || data.enhCost3 > 0) outEnhCosts.push_back(std::to_string(data.enhCost2));
                if (data.enhCost3 > 0) outEnhCosts.push_back(std::to_string(data.enhCost3));
            }
        } else {
            updateCostWithSuffix(outEnhCosts[0], data.enhCost1);
            if (outEnhCosts.size() > 1) updateCostWithSuffix(outEnhCosts[1], data.enhCost2);
            else if (data.enhCost2 > 0 || data.enhCost3 > 0) outEnhCosts.push_back(std::to_string(data.enhCost2));
            if (outEnhCosts.size() > 2) updateCostWithSuffix(outEnhCosts[2], data.enhCost3);
            else if (data.enhCost3 > 0) outEnhCosts.push_back(std::to_string(data.enhCost3));
        }
    }

    std::vector<std::string> outSections = langData.briefingSections;

    auto syncSection = [](std::string &rawSec, const std::string &uiSec) {
        auto trimEnd = [](const std::string &s) {
            std::string res = s;
            while (!res.empty() && (res.back() == '\n' || res.back() == '\r')) res.pop_back();
            return res;
        };

        if (trimEnd(rawSec) == trimEnd(uiSec)) {
            return;
        }
        size_t origContentEnd = rawSec.size();
        while (origContentEnd > 0 && (rawSec[origContentEnd - 1] == '\n' || rawSec[origContentEnd - 1] == '\r')) {
            --origContentEnd;
        }
        std::string origSuffix = rawSec.substr(origContentEnd);

        rawSec = trimEnd(uiSec);
        if (!rawSec.empty()) {
            rawSec += !origSuffix.empty() ? origSuffix : "\n\n";
        }
    };

    if (outSections.size() < 1) outSections.resize(1);
    syncSection(outSections[0], langData.baseBriefing);

    if (outSections.size() < 2 && !langData.info1Briefing.empty()) outSections.resize(2);
    if (outSections.size() >= 2) syncSection(outSections[1], langData.info1Briefing);

    if (outSections.size() < 3 && !langData.info2Briefing.empty()) outSections.resize(3);
    if (outSections.size() >= 3) syncSection(outSections[2], langData.info2Briefing);

    if (outSections.size() < 4 && !langData.info3Briefing.empty()) outSections.resize(4);
    if (outSections.size() >= 4) syncSection(outSections[3], langData.info3Briefing);

    std::ostringstream ss;
    auto sepAt = [&](size_t idx) -> std::string {
        if (idx < langData.pipeSeps.size()) return langData.pipeSeps[idx];
        return "|\n";
    };

    if (!infoCostsChanged && !langData.pipeSeps.empty()) {
        ss << langData.rawHeaderSection0;
    } else {
        for (const auto &line : outInfoCosts) {
            ss << line << "\n";
        }
    }
    ss << sepAt(0);

    // Note: some rare files (e.g. AR Italian MISS213) only have 1 pipe separator and no enh section.
    if (langData.pipeSeps.size() != 1 || enhCostsChanged || !outEnhCosts.empty()) {
        if (!enhCostsChanged && !langData.pipeSeps.empty()) {
            ss << langData.rawHeaderSection1;
        } else {
            for (const auto &line : outEnhCosts) {
                ss << line << "\n";
            }
        }
        ss << sepAt(1);
    }

    for (size_t i = 0; i < outSections.size(); ++i) {
        if (i > 0) {
            ss << sepAt(i + 1);
        }
        if (langData.pipeSeps.empty() && !outSections[i].empty() && outSections[i].back() != '\n') {
            outSections[i] += '\n';
        }
        ss << outSections[i];
    }

    std::string rawContent = ss.str();
    if (langData.wasCompressed) {
        std::vector<uint8_t> packed;
        rnc::RncRetCode rc = rnc::pack(reinterpret_cast<const uint8_t*>(rawContent.data()), rawContent.size(), packed);
        if (rc == rnc::kOk && !packed.empty()) {
            out.write(reinterpret_cast<const char*>(packed.data()), packed.size());
        } else {
            out.write(rawContent.data(), rawContent.size());
        }
    } else {
        out.write(rawContent.data(), rawContent.size());
    }

    out.close();
    return true;
}

bool BriefingIO::saveBriefingDataToPath(const std::string &path, const MissionPropertiesData &data) {
    return saveBriefingLangToPath(path, data, data.language);
}

bool BriefingIO::saveBriefingData(int missionId, int language, const MissionPropertiesData &data, const std::string &customPath) {
    std::string filename = customPath.empty() ?
        rs_utl::File::getOriginalDataFullPath(getBriefingFilename(missionId, language)) :
        customPath;
    return saveBriefingLangToPath(filename, data, language);
}

} // namespace rs_win_editor
