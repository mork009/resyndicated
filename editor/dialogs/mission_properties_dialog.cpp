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

#include "mission_properties_dialog.h"
#include "dialog_theme.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <format>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>

#include "rs-utils/io/file.h"
#include "rs-utils/io/dernc.h"

namespace rs_win_editor {

namespace {

std::wstring toWString(const std::string &str) {
    if (str.empty()) return L"";
    int numChars = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), static_cast<int>(str.length()), nullptr, 0);
    if (numChars <= 0) {
        return std::wstring(str.begin(), str.end());
    }
    std::wstring result(numChars, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), static_cast<int>(str.length()), &result[0], numChars);
    return result;
}

std::wstring normalizeLineEndingsToWin(const std::string &s) {
    std::wstring ws = BriefingIO::cp437ToWString(s);
    std::wstring out;
    out.reserve(ws.size() + 32);
    for (size_t i = 0; i < ws.size(); ++i) {
        if (ws[i] == L'\r') {
            continue;
        }
        if (ws[i] == L'\n') {
            out += L"\r\n";
        } else {
            out += ws[i];
        }
    }
    return out;
}

std::string normalizeLineEndingsToUnix(const std::wstring &ws) {
    std::wstring clean;
    clean.reserve(ws.size());
    for (size_t i = 0; i < ws.size(); ++i) {
        if (ws[i] == L'\r') continue;
        clean += ws[i];
    }
    return BriefingIO::wStringToCp437(clean);
}

struct PropDialogState {
    HWND hParent = nullptr;
    HWND hDlg = nullptr;

    HWND hComboLang = nullptr;

    HWND hEditInfo1 = nullptr;
    HWND hEditInfo2 = nullptr;
    HWND hEditInfo3 = nullptr;
    HWND hEditEnh1 = nullptr;
    HWND hEditEnh2 = nullptr;
    HWND hEditEnh3 = nullptr;

    HWND hEditBaseBrief = nullptr;
    HWND hEditInfo1Brief = nullptr;
    HWND hEditInfo2Brief = nullptr;
    HWND hEditInfo3Brief = nullptr;

    HWND hBtnSave = nullptr;
    HWND hBtnReload = nullptr;
    HWND hBtnCancel = nullptr;

    HWND hLabelMissionId = nullptr;
    HWND hLabelBaseBrief = nullptr;
    HWND hLabelInfo1Brief = nullptr;
    HWND hLabelInfo2Brief = nullptr;
    HWND hLabelInfo3Brief = nullptr;

    HFONT hFont = nullptr;
    HFONT hFontBold = nullptr;
    MissionPropertiesData *pData = nullptr;
    bool accepted = false;
};

void populateFields(PropDialogState *pState) {
    if (!pState || !pState->pData) return;
    const auto &d = *pState->pData;

    ComboBox_SetCurSel(pState->hComboLang, d.language);

    SetWindowTextW(pState->hEditInfo1, std::to_wstring(d.infoCost1).c_str());
    SetWindowTextW(pState->hEditInfo2, std::to_wstring(d.infoCost2).c_str());
    SetWindowTextW(pState->hEditInfo3, std::to_wstring(d.infoCost3).c_str());
    SetWindowTextW(pState->hEditEnh1, std::to_wstring(d.enhCost1).c_str());
    SetWindowTextW(pState->hEditEnh2, std::to_wstring(d.enhCost2).c_str());
    SetWindowTextW(pState->hEditEnh3, std::to_wstring(d.enhCost3).c_str());

    SetWindowTextW(pState->hEditBaseBrief, normalizeLineEndingsToWin(d.baseBriefing).c_str());
    SetWindowTextW(pState->hEditInfo1Brief, normalizeLineEndingsToWin(d.info1Briefing).c_str());
    SetWindowTextW(pState->hEditInfo2Brief, normalizeLineEndingsToWin(d.info2Briefing).c_str());
    SetWindowTextW(pState->hEditInfo3Brief, normalizeLineEndingsToWin(d.info3Briefing).c_str());
}

void readFields(PropDialogState *pState) {
    if (!pState || !pState->pData) return;
    auto &d = *pState->pData;

    wchar_t buf[1024];

    d.language = ComboBox_GetCurSel(pState->hComboLang);
    if (d.language < 0 || d.language > 3) d.language = 0;

    GetWindowTextW(pState->hEditInfo1, buf, 64);
    d.infoCost1 = _wtoi(buf);
    GetWindowTextW(pState->hEditInfo2, buf, 64);
    d.infoCost2 = _wtoi(buf);
    GetWindowTextW(pState->hEditInfo3, buf, 64);
    d.infoCost3 = _wtoi(buf);

    GetWindowTextW(pState->hEditEnh1, buf, 64);
    d.enhCost1 = _wtoi(buf);
    GetWindowTextW(pState->hEditEnh2, buf, 64);
    d.enhCost2 = _wtoi(buf);
    GetWindowTextW(pState->hEditEnh3, buf, 64);
    d.enhCost3 = _wtoi(buf);

    int len = GetWindowTextLengthW(pState->hEditBaseBrief);
    std::wstring wtext(len + 1, 0);
    GetWindowTextW(pState->hEditBaseBrief, &wtext[0], len + 1);
    wtext.resize(len);
    d.baseBriefing = normalizeLineEndingsToUnix(wtext);

    len = GetWindowTextLengthW(pState->hEditInfo1Brief);
    wtext.assign(len + 1, 0);
    GetWindowTextW(pState->hEditInfo1Brief, &wtext[0], len + 1);
    wtext.resize(len);
    d.info1Briefing = normalizeLineEndingsToUnix(wtext);

    len = GetWindowTextLengthW(pState->hEditInfo2Brief);
    wtext.assign(len + 1, 0);
    GetWindowTextW(pState->hEditInfo2Brief, &wtext[0], len + 1);
    wtext.resize(len);
    d.info2Briefing = normalizeLineEndingsToUnix(wtext);

    len = GetWindowTextLengthW(pState->hEditInfo3Brief);
    wtext.assign(len + 1, 0);
    GetWindowTextW(pState->hEditInfo3Brief, &wtext[0], len + 1);
    wtext.resize(len);
    d.info3Briefing = normalizeLineEndingsToUnix(wtext);
}

LRESULT CALLBACK DialogProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    PropDialogState *pState = reinterpret_cast<PropDialogState*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));

    if (msg == WM_CTLCOLORSTATIC && pState) {
        HWND hChild = reinterpret_cast<HWND>(lParam);
        if (hChild == pState->hLabelBaseBrief || hChild == pState->hLabelInfo1Brief ||
            hChild == pState->hLabelInfo2Brief || hChild == pState->hLabelInfo3Brief ||
            hChild == pState->hLabelMissionId) {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, RGB(0, 220, 245)); // Syndicate Cyan for briefing headers
            SetBkMode(hdc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
        }
    }

    bool handled = false;
    LRESULT lr = handleDialogColorMessages(hWnd, msg, wParam, lParam, handled);
    if (handled) return lr;

    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW *cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            pState = reinterpret_cast<PropDialogState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pState));
            return DefWindowProcW(hWnd, msg, wParam, lParam);
        }

        case WM_CREATE: {
            pState->hDlg = hWnd;
            HINSTANCE hInst = GetModuleHandleW(nullptr);

            pState->hFont = CreateFontW(
                -12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
            );
            pState->hFontBold = CreateFontW(
                -12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
            );

            // 1. GroupBox Mission & Briefing Language
            CreateWindowExW(0, WC_BUTTONW, L"Mission Briefing Language",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                16, 12, 592, 56, hWnd, nullptr, hInst, nullptr);

            std::wstring missIdStr = std::format(L"Mission ID: {:02}", pState->pData->missionId);
            pState->hLabelMissionId = CreateWindowExW(0, WC_STATICW, missIdStr.c_str(),
                WS_CHILD | WS_VISIBLE, 32, 36, 130, 20, hWnd, nullptr, hInst, nullptr);

            CreateWindowExW(0, WC_STATICW, L"Briefing Language:",
                WS_CHILD | WS_VISIBLE, 172, 36, 130, 20, hWnd, nullptr, hInst, nullptr);
            pState->hComboLang = CreateWindowExW(0, WC_COMBOBOXW, L"",
                WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 308, 34, 284, 140, hWnd, nullptr, hInst, nullptr);

            for (int i = 0; i < 4; ++i) {
                std::string fname = MissionPropertiesDialog::getBriefingFilename(pState->pData->missionId, i);
                std::wstring item = std::format(L"{} ({})", MissionPropertiesDialog::getLanguageName(i), toWString(fname));
                ComboBox_AddString(pState->hComboLang, item.c_str());
            }
            ComboBox_SetCurSel(pState->hComboLang, (pState->pData->language >= 0 && pState->pData->language <= 3) ? pState->pData->language : 0);

            // 2. GroupBox Intel & Enhancement Costs
            CreateWindowExW(0, WC_BUTTONW, L"Intelligence && Enhancements",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                16, 76, 592, 82, hWnd, nullptr, hInst, nullptr);

            CreateWindowExW(0, WC_STATICW, L"Info 1 ($):", WS_CHILD | WS_VISIBLE, 32, 100, 70, 20, hWnd, nullptr, hInst, nullptr);
            pState->hEditInfo1 = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"100",
                WS_CHILD | WS_VISIBLE | ES_NUMBER, 104, 98, 65, 22, hWnd, nullptr, hInst, nullptr);

            CreateWindowExW(0, WC_STATICW, L"Info 2 ($):", WS_CHILD | WS_VISIBLE, 195, 100, 70, 20, hWnd, nullptr, hInst, nullptr);
            pState->hEditInfo2 = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"250",
                WS_CHILD | WS_VISIBLE | ES_NUMBER, 268, 98, 65, 22, hWnd, nullptr, hInst, nullptr);

            CreateWindowExW(0, WC_STATICW, L"Info 3 ($):", WS_CHILD | WS_VISIBLE, 358, 100, 70, 20, hWnd, nullptr, hInst, nullptr);
            pState->hEditInfo3 = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"400",
                WS_CHILD | WS_VISIBLE | ES_NUMBER, 431, 98, 65, 22, hWnd, nullptr, hInst, nullptr);

            CreateWindowExW(0, WC_STATICW, L"Enh 1 ($):", WS_CHILD | WS_VISIBLE, 32, 128, 70, 20, hWnd, nullptr, hInst, nullptr);
            pState->hEditEnh1 = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"100",
                WS_CHILD | WS_VISIBLE | ES_NUMBER, 104, 126, 65, 22, hWnd, nullptr, hInst, nullptr);

            CreateWindowExW(0, WC_STATICW, L"Enh 2 ($):", WS_CHILD | WS_VISIBLE, 195, 128, 70, 20, hWnd, nullptr, hInst, nullptr);
            pState->hEditEnh2 = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"250",
                WS_CHILD | WS_VISIBLE | ES_NUMBER, 268, 126, 65, 22, hWnd, nullptr, hInst, nullptr);

            CreateWindowExW(0, WC_STATICW, L"Enh 3 ($):", WS_CHILD | WS_VISIBLE, 358, 128, 70, 20, hWnd, nullptr, hInst, nullptr);
            pState->hEditEnh3 = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"400",
                WS_CHILD | WS_VISIBLE | ES_NUMBER, 431, 126, 65, 22, hWnd, nullptr, hInst, nullptr);

            // 3. GroupBox Briefing Texts
            CreateWindowExW(0, WC_BUTTONW, L"Mission Briefing Content",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                16, 166, 592, 442, hWnd, nullptr, hInst, nullptr);

            pState->hLabelBaseBrief = CreateWindowExW(0, WC_STATICW, L"Base Mission Briefing:",
                WS_CHILD | WS_VISIBLE, 32, 188, 250, 16, hWnd, nullptr, hInst, nullptr);
            pState->hEditBaseBrief = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"",
                WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                32, 208, 560, 96, hWnd, nullptr, hInst, nullptr);

            pState->hLabelInfo1Brief = CreateWindowExW(0, WC_STATICW, L"Level 1 Intelligence Text:",
                WS_CHILD | WS_VISIBLE, 32, 312, 250, 16, hWnd, nullptr, hInst, nullptr);
            pState->hEditInfo1Brief = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"",
                WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                32, 332, 560, 70, hWnd, nullptr, hInst, nullptr);

            pState->hLabelInfo2Brief = CreateWindowExW(0, WC_STATICW, L"Level 2 Intelligence Text:",
                WS_CHILD | WS_VISIBLE, 32, 410, 250, 16, hWnd, nullptr, hInst, nullptr);
            pState->hEditInfo2Brief = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"",
                WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                32, 430, 560, 70, hWnd, nullptr, hInst, nullptr);

            pState->hLabelInfo3Brief = CreateWindowExW(0, WC_STATICW, L"Level 3 Intelligence Text:",
                WS_CHILD | WS_VISIBLE, 32, 508, 250, 16, hWnd, nullptr, hInst, nullptr);
            pState->hEditInfo3Brief = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"",
                WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                32, 528, 560, 70, hWnd, nullptr, hInst, nullptr);

            // 4. Buttons
            pState->hBtnSave = CreateWindowExW(0, WC_BUTTONW, L"Save",
                WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                290, 618, 100, 28, hWnd, reinterpret_cast<HMENU>(IDOK), hInst, nullptr);

            pState->hBtnReload = CreateWindowExW(0, WC_BUTTONW, L"Reset",
                WS_CHILD | WS_VISIBLE,
                400, 618, 100, 28, hWnd, reinterpret_cast<HMENU>(102), hInst, nullptr);

            pState->hBtnCancel = CreateWindowExW(0, WC_BUTTONW, L"Cancel",
                WS_CHILD | WS_VISIBLE,
                508, 618, 100, 28, hWnd, reinterpret_cast<HMENU>(IDCANCEL), hInst, nullptr);

            // Set font on all child controls
            EnumChildWindows(hWnd, [](HWND hChild, LPARAM lp) -> BOOL {
                HFONT font = reinterpret_cast<HFONT>(lp);
                SendMessageW(hChild, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
                return TRUE;
            }, reinterpret_cast<LPARAM>(pState->hFont));

            // Set bold font on prominent labels
            if (pState->hFontBold) {
                SendMessageW(pState->hLabelMissionId, WM_SETFONT, reinterpret_cast<WPARAM>(pState->hFontBold), TRUE);
                SendMessageW(pState->hLabelBaseBrief, WM_SETFONT, reinterpret_cast<WPARAM>(pState->hFontBold), TRUE);
                SendMessageW(pState->hLabelInfo1Brief, WM_SETFONT, reinterpret_cast<WPARAM>(pState->hLabelInfo1Brief ? pState->hFontBold : pState->hFont), TRUE);
                SendMessageW(pState->hLabelInfo2Brief, WM_SETFONT, reinterpret_cast<WPARAM>(pState->hFontBold), TRUE);
                SendMessageW(pState->hLabelInfo3Brief, WM_SETFONT, reinterpret_cast<WPARAM>(pState->hFontBold), TRUE);
            }

            populateFields(pState);
            applyDialogTheme(hWnd);
            return 0;
        }

        case WM_COMMAND: {
            WORD id = LOWORD(wParam);
            WORD code = HIWORD(wParam);

            if (reinterpret_cast<HWND>(lParam) == pState->hComboLang && code == CBN_SELCHANGE) {
                int newLang = ComboBox_GetCurSel(pState->hComboLang);
                int prevLang = pState->pData->language;
                if (newLang != prevLang && newLang >= 0 && newLang <= 3) {
                    readFields(pState);
                    pState->pData->syncActiveToLang(prevLang);
                    pState->pData->langs[prevLang].modified = true;
                    pState->pData->langs[prevLang].sessionEdited = true;

                    if (!pState->pData->langs[newLang].available) {
                        std::string targetFile = MissionPropertiesDialog::getBriefingFilename(pState->pData->missionId, newLang);
                        std::wstring prompt = std::format(
                            L"The {} briefing ({}) has not been created yet.\n\n"
                            L"Would you like to copy the current English briefing as a starting template to translate?",
                            MissionPropertiesDialog::getLanguageName(newLang),
                            toWString(targetFile));
                        int ans = showEditorMessageBox(hWnd, prompt.c_str(), L"Create Language Translation",
                            MB_YESNOCANCEL | MB_ICONQUESTION);
                        if (ans == IDCANCEL) {
                            ComboBox_SetCurSel(pState->hComboLang, prevLang);
                            return 0;
                        }
                        if (ans == IDYES && pState->pData->langs[0].available) {
                            pState->pData->langs[newLang] = pState->pData->langs[0];
                        } else {
                            BriefingIO::setDefaultBriefingTemplateForLang(pState->pData->langs[newLang]);
                        }
                        pState->pData->langs[newLang].available = true;
                        pState->pData->langs[newLang].modified = true;
                        pState->pData->langs[newLang].sessionEdited = true;
                    }

                    pState->pData->syncLangToActive(newLang);
                    populateFields(pState);
                }
                return 0;
            }

            if (id == 102) { // Reload
                int curLang = ComboBox_GetCurSel(pState->hComboLang);
                if (curLang < 0 || curLang > 3) curLang = 0;
                pState->pData->language = curLang;

                // Reload all briefing languages from source directory (or fallback paths)
                MissionPropertiesDialog::loadAllBriefingLanguages(
                    pState->pData->missionId,
                    pState->pData->sourceDir,
                    *pState->pData
                );

                // Ensure active language is synced
                if (curLang >= 0 && curLang <= 3 && pState->pData->langs[curLang].available) {
                    pState->pData->syncLangToActive(curLang);
                } else {
                    pState->pData->syncLangToActive(pState->pData->language);
                }

                populateFields(pState);
                InvalidateRect(hWnd, nullptr, TRUE);
                UpdateWindow(hWnd);
                return 0;
            }

            if (id == IDOK) {
                readFields(pState);
                pState->pData->syncActiveToLang(pState->pData->language);
                pState->pData->langs[pState->pData->language].modified = true;
                pState->pData->langs[pState->pData->language].sessionEdited = true;
                pState->accepted = true;
                DestroyWindow(hWnd);
                return 0;
            }

            if (id == IDCANCEL) {
                DestroyWindow(hWnd);
                return 0;
            }
            break;
        }

        case WM_DESTROY: {
            if (pState && pState->hFont) {
                DeleteObject(pState->hFont);
                pState->hFont = nullptr;
            }
            if (pState && pState->hFontBold) {
                DeleteObject(pState->hFontBold);
                pState->hFontBold = nullptr;
            }
            return 0;
        }
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

} // namespace

bool MissionPropertiesDialog::show(HWND hParent, MissionPropertiesData &data) {
    static bool s_registered = false;
    const wchar_t *kClassName = L"ReSyndicatedMissionPropertiesDlgClass";
    HINSTANCE hInstance = GetModuleHandleW(nullptr);

    if (!s_registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = DialogProc;
        wc.hInstance = hInstance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = CreateSolidBrush(kColorDlgBg);
        wc.lpszClassName = kClassName;
        RegisterClassExW(&wc);
        s_registered = true;
    }

    PropDialogState state;
    state.hParent = hParent;
    state.pData = &data;

    RECT rcParent = {};
    GetWindowRect(hParent, &rcParent);
    int dlgW = 636;
    int dlgH = 694;
    int dlgX = rcParent.left + ((rcParent.right - rcParent.left) - dlgW) / 2;
    int dlgY = rcParent.top + ((rcParent.bottom - rcParent.top) - dlgH) / 2;
    if (dlgX < 0) dlgX = 0;
    if (dlgY < 0) dlgY = 0;

    std::wstring title = std::format(L"Mission {} Properties & Briefing Editor", data.missionId);

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        kClassName,
        title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        dlgX, dlgY, dlgW, dlgH,
        hParent, nullptr, hInstance, &state
    );

    if (!hDlg) return false;

    applyDialogTheme(hDlg);

    EnableWindow(hParent, FALSE);
    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            DestroyWindow(hDlg);
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(hParent, TRUE);
    SetForegroundWindow(hParent);
    SetFocus(hParent);

    return state.accepted;
}

} // namespace rs_win_editor
