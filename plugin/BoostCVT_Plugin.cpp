// ============================================================================
// BoostCVT_Plugin.cpp — Native Windows x64 EmEditor Plug-in (C++17)
// Official EmEditor Plug-in SDK v26.5.0 (plugin.h / exports.def)
//
// Features:
//   - EP_USER_MSG wParam=1: In-process zero-clipboard multi-threaded conversion
//                           directly on EmEditor document memory (EE_GET_SEL_TEXTW
//                           / EE_INSERT_STRINGW) with RAM engine cache (mtime-validated).
//   - EP_USER_MSG wParam=2: High-speed external dictionary loader (LOAD_DICT) for
//                           V8 small/special selection modes (0ms fast-return when
//                           no newer files and no Jieba needed; zero clipboard touch).
//   - Direct clean implementation of all 7 exports.def entry points (no etlframe.h
//     frame-map drop issue when invoked dynamically via editor.ExecutePlugin).
// ============================================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _ASSERT
#define _ASSERT(x) ((void)0)
#endif

#include <windows.h>
#include <windowsx.h>
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wattributes"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#include "plugin.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include "BoostCVT_Core.hpp"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>
#include <string>
#include <vector>

static_assert(sizeof(wchar_t) == sizeof(char16_t), "Windows UTF-16LE wchar_t == char16_t required");

// Resource IDs (must match BoostCVT_Plugin.rc)
#define IDS_MENU_TEXT       101
#define IDS_STATUS_MESSAGE  102
#define IDS_PLUGIN_NAME     103
#define IDS_PLUGIN_VERSION  104
#define IDB_TOOLBAR_ICON       201
#define IDB_TOOLBAR_ICON_LARGE 202

namespace {

HINSTANCE g_hInst = nullptr;
std::atomic<bool> g_pinned{ false };

// Pin DLL into EmEditor.exe process so EngineCache stays warm in RAM across
// dynamic editor.ExecutePlugin() calls; OS reclaims cleanly when EmEditor exits.
void PinSelfModuleOnce() {
    bool expected = false;
    if (g_pinned.compare_exchange_strong(expected, true)) {
        HMODULE hMod = nullptr;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&PinSelfModuleOnce),
            &hMod
        );
    }
}

inline std::u16string WideToU16(LPCWSTR ws) {
    if (!ws) return u"";
    return std::u16string(reinterpret_cast<const char16_t*>(ws));
}

inline std::wstring U16ToWide(const std::u16string& s) {
    return std::wstring(reinterpret_cast<const wchar_t*>(s.data()), s.size());
}

std::vector<std::wstring> SplitPipe(const std::wstring& s) {
    std::vector<std::wstring> parts;
    size_t start = 0;
    while (true) {
        size_t pos = s.find(L'|', start);
        if (pos == std::wstring::npos) {
            parts.push_back(s.substr(start));
            break;
        }
        parts.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

std::string WideAsciiToUtf8(const std::wstring& s) {
    std::string out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        if (static_cast<unsigned int>(c) < 128U) out.push_back(static_cast<char>(c));
    }
    return out;
}

bool ParseBoolFlag(const std::wstring& s) {
    return (s == L"1" || s == L"true" || s == L"TRUE" || s == L"True");
}

int64_t ParseInt64(const std::wstring& s, int64_t defVal = 0) {
    if (s.empty()) return defVal;
    try {
        return std::stoll(s);
    } catch (...) {
        return defVal;
    }
}

int ParseInt32(const std::wstring& s, int defVal = 0) {
    if (s.empty()) return defVal;
    try {
        return std::stoi(s);
    } catch (...) {
        return defVal;
    }
}

// Win32 Clipboard writer (ONLY used by Task A LOAD_DICT when payload is generated)
bool SetClipboardTextU16(const std::u16string& text) {
    const size_t byteSize = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, byteSize);
    if (!hMem) return false;

    void* ptr = GlobalLock(hMem);
    if (!ptr) {
        GlobalFree(hMem);
        return false;
    }
    if (!text.empty()) {
        std::memcpy(ptr, text.data(), text.size() * sizeof(wchar_t));
    }
    reinterpret_cast<wchar_t*>(ptr)[text.size()] = L'\0';
    GlobalUnlock(hMem);

    bool opened = false;
    for (int retry = 0; retry < 10; ++retry) {
        if (OpenClipboard(nullptr)) {
            opened = true;
            break;
        }
        Sleep(10);
    }
    if (!opened) {
        GlobalFree(hMem);
        return false;
    }

    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
        CloseClipboard();
        GlobalFree(hMem);
        return false;
    }
    CloseClipboard();
    return true;
}

// Localized helper: 1028 = TC (zh-TW), 2052 = SC (zh-CN), else EN
inline const wchar_t* PickLang(UINT langId, const wchar_t* en, const wchar_t* tc, const wchar_t* sc) {
    if (langId == 1028 || langId == 3076 || langId == 5124) return tc;
    if (langId == 2052 || langId == 4100) return sc;
    return en;
}

std::wstring FormatElapsed2(double sec) {
    wchar_t buf[64];
    std::swprintf(buf, 64, L"%.2f", sec);
    return std::wstring(buf);
}

std::wstring FormatInt64(int64_t val) {
    wchar_t buf[64];
    std::swprintf(buf, 64, L"%lld", static_cast<long long>(val));
    return std::wstring(buf);
}

void ShowEditorTip(HWND hwndView, const std::wstring& msg) {
    TIP_INFO ti = {};
    ti.cbSize = sizeof(TIP_INFO);
    ti.pszTip = msg.c_str();
    ti.nFlags = SHOW_TIP_ACTIVE_STRING;
    Editor_ShowTip(hwndView, &ti);
}

void HideEditorTip(HWND hwndView) {
    TIP_INFO ti = {};
    ti.cbSize = sizeof(TIP_INFO);
    ti.pszTip = L"";
    ti.nFlags = SHOW_TIP_HIDE;
    Editor_ShowTip(hwndView, &ti);
}

// RAII Guard to always restore EmEditor UI state even on exception/early return
struct EditorUiGuard {
    HWND hwnd;
    BOOL origCombine;
    POINT_PTR origScroll;
    bool active;

    explicit EditorUiGuard(HWND h) : hwnd(h), origCombine(FALSE), origScroll{ 0, 0 }, active(false) {
        if (hwnd && IsWindow(hwnd)) {
            origCombine = static_cast<BOOL>(Editor_Info(hwnd, EI_GET_COMBINE_HISTORY, 0));
            Editor_GetScrollPos(hwnd, &origScroll);
            Editor_Info(hwnd, EI_COMBINE_HISTORY, static_cast<LPARAM>(TRUE));
            Editor_Redraw(hwnd, FALSE);
            active = true;
        }
    }

    ~EditorUiGuard() {
        Restore();
    }

    void Restore() {
        if (active && hwnd && IsWindow(hwnd)) {
            HideEditorTip(hwnd);
            Editor_SetScrollPos(hwnd, &origScroll);
            Editor_Info(hwnd, EI_COMBINE_HISTORY, static_cast<LPARAM>(origCombine));
            Editor_Redraw(hwnd, TRUE);
            active = false;
        }
    }
};

// ============================================================================
// Task A (wParam == 2): External Dictionary Loader (LOAD_DICT)
// Param format: dictMode|jseePath|needJieba|phraseExp|charExt
// Returns:
//   0  -> No newer external dict & no Jieba needed (zero clipboard touch!)
//   1  -> 9-block payload written to clipboard via |||BLOCK_SEP|||
//  -1  -> Error (macro falls back cleanly to legacy path)
// ============================================================================
LRESULT HandleLoadDict(LPCWSTR paramStr) {
    if (!paramStr || !paramStr[0]) return -1;
    try {
        std::vector<std::wstring> parts = SplitPipe(std::wstring(paramStr));
        if (parts.size() < 2) return -1;

        std::string dictMode = WideAsciiToUtf8(parts[0]);
        std::u16string jseePath = WideToU16(parts[1].c_str());
        bool needJieba = (parts.size() > 2) ? ParseBoolFlag(parts[2]) : false;
        bool phraseExp = (parts.size() > 3) ? ParseBoolFlag(parts[3]) : true;
        bool charExt = (parts.size() > 4) ? ParseBoolFlag(parts[4]) : true;

        std::u16string baseDir = boostcvt::GetParentDir(jseePath);
        std::u16string payload;
        int rc = boostcvt::LoadExternalDictPayload(baseDir, dictMode, jseePath, needJieba, phraseExp, charExt, payload);
        if (rc <= 0) {
            return rc; // 0 = no update needed (zero clipboard touch!), -1 = error
        }
        if (!SetClipboardTextU16(payload)) {
            return -1;
        }
        return 1;
    } catch (...) {
        return -1;
    }
}

// ============================================================================
// Task B (wParam == 1): In-Process Native Multi-Threaded Selection Conversion
// Param format:
//   mode|macroPath|isSim|isCtx|isVis|isExtDict|isJieba|hmmLimit|isPhraseExp|isCharExt|txtlen|langId|shiftFlag|altFlag
// Returns:
//   >= 0 : total replacement count (success; zero clipboard touched!)
//   < 0  : error (macro falls back cleanly to legacy BoostCVT.jsee / V8)
// ============================================================================
struct LineChunk {
    INT_PTR topY;
    INT_PTR bottomY;
    bool isFirst;
    bool isLast;
};

LRESULT HandleConvertSelection(HWND hwndView, LPCWSTR paramStr) {
    if (!hwndView || !IsWindow(hwndView) || !paramStr || !paramStr[0]) return -1;

    LARGE_INTEGER freq = {}, tStart = {};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&tStart);

    try {
        std::vector<std::wstring> parts = SplitPipe(std::wstring(paramStr));
        if (parts.size() < 10) return -1;

        boostcvt::EngineConfig cfg;
        cfg.mode = WideAsciiToUtf8(parts[0]);
        cfg.macroPath = WideToU16(parts[1].c_str());
        cfg.dictDir = boostcvt::GetParentDir(cfg.macroPath);
        bool isSim = ParseBoolFlag(parts[2]);
        cfg.isCtx = ParseBoolFlag(parts[3]);
        cfg.isVis = ParseBoolFlag(parts[4]);
        cfg.isExtDict = ParseBoolFlag(parts[5]);
        cfg.isJieba = ParseBoolFlag(parts[6]);
        cfg.hmmLimit = std::max(1, ParseInt32(parts[7], 50));
        cfg.isPhraseExp = ParseBoolFlag(parts[8]);
        cfg.isCharExt = ParseBoolFlag(parts[9]);
        int64_t passedTxtLen = (parts.size() > 10) ? ParseInt64(parts[10], 0) : 0;
        UINT langId = (parts.size() > 11) ? static_cast<UINT>(ParseInt32(parts[11], 0)) : 0;
        if (langId == 0) {
            langId = static_cast<UINT>(Editor_Info(hwndView, EI_GET_LANGUAGE, 0));
        }

        // Modifier keys: prefer explicit flags captured at macro invocation start
        if (parts.size() > 12 && !parts[12].empty()) {
            cfg.isShift = ParseBoolFlag(parts[12]);
        } else {
            cfg.isShift = (GetKeyState(VK_SHIFT) < 0);
        }
        if (parts.size() > 13 && !parts[13].empty()) {
            cfg.isAlt = ParseBoolFlag(parts[13]);
        } else {
            cfg.isAlt = (GetKeyState(VK_MENU) < 0);
        }

        // Dynamic thread count: clamp(logicalCores - 2, 2, 14)
        SYSTEM_INFO sysInfo = {};
        GetSystemInfo(&sysInfo);
        int logicalCores = static_cast<int>(sysInfo.dwNumberOfProcessors);
        int threadCount = logicalCores - 2;
        if (threadCount < 2) threadCount = 2;
        if (threadCount > 14) threadCount = 14;
        cfg.threadCount = threadCount;

        // Read selection endpoints in 0-based UTF-16 logical coordinates
        POINT_PTR ptTop = { 0, 0 };
        POINT_PTR ptBottom = { 0, 0 };
        Editor_GetSelStart(hwndView, POS_LOGICAL_W, &ptTop);
        Editor_GetSelEnd(hwndView, POS_LOGICAL_W, &ptBottom);

        if (ptTop.y == ptBottom.y && ptTop.x == ptBottom.x) {
            return 0; // Empty selection
        }
        if (ptBottom.y < ptTop.y || (ptBottom.y == ptTop.y && ptBottom.x < ptTop.x)) {
            std::swap(ptTop, ptBottom);
        }

        // Mode display names (matching T2S.jsee / BoostCVT.jsee)
        const wchar_t* modeEN = L"Conversion";
        const wchar_t* modeTC = L"轉換";
        const wchar_t* modeSC = L"转换";
        if (cfg.mode == "T2S") {
            modeEN = L"T2S"; modeTC = L"繁轉簡"; modeSC = L"繁转简";
        } else if (cfg.mode == "S2T") {
            modeEN = L"S2T"; modeTC = L"簡轉繁"; modeSC = L"简转繁";
        } else if (cfg.mode == "S2TE") {
            modeEN = L"S2TE"; modeTC = L"簡轉繁(擴充)"; modeSC = L"简转繁(扩充)";
        } else if (cfg.mode == "S2TWP") {
            modeEN = L"S2TWP"; modeTC = L"陸轉台"; modeSC = L"陆转台";
        } else if (cfg.mode == "TW2SP") {
            modeEN = L"TW2SP"; modeTC = L"台轉陸"; modeSC = L"台转陆";
        }
        const wchar_t* modeName = PickLang(langId, modeEN, modeTC, modeSC);

        // Build or retrieve cached engine from RAM (auto-invalidated on file mtime change)
        std::wstring initMsg = std::wstring(PickLang(
            langId,
            L"⏳ BoostCVT_Plugin preparing engine...",
            L"⏳ BoostCVT_Plugin 引擎準備中...",
            L"⏳ BoostCVT_Plugin 引擎准备中..."
        ));
        Editor_SetStatusW(hwndView, initMsg.c_str(), 0);

        std::string buildErr;
        std::shared_ptr<const boostcvt::CompiledEngine> engine = boostcvt::EngineCache::Instance().GetOrBuild(cfg, buildErr);
        if (!engine) {
            return -1;
        }

        const INT_PTR selectedLines = ptBottom.y - ptTop.y + 1;
        const int64_t SAFE_CHAR_LIMIT = 336000000LL;
        const int64_t SINGLE_CHUNK_DIRECT_LIMIT = 180000000LL;

        // Guard EmEditor UI state (CombineHistory=TRUE, Redraw=FALSE, save ScrollPos)
        EditorUiGuard guard(hwndView);

        // Determine chunking plan
        std::vector<LineChunk> chunkList;
        if (passedTxtLen > 0 && passedTxtLen <= SINGLE_CHUNK_DIRECT_LIMIT) {
            chunkList.push_back({ ptTop.y, ptBottom.y, true, true });
        } else {
            int64_t numChunks = 1;
            if (passedTxtLen > 0) {
                int64_t divisor = (passedTxtLen > 360000000LL) ? 240000000LL : 180000000LL;
                numChunks = (passedTxtLen + divisor - 1) / divisor;
                if (numChunks < 1) numChunks = 1;
            } else {
                if (selectedLines <= 2000) {
                    numChunks = std::max<int64_t>(1, (selectedLines + 399) / 400);
                } else if (selectedLines <= 10000) {
                    numChunks = 5 + (selectedLines - 2000) / 533;
                } else {
                    numChunks = std::min<int64_t>(100, 20 + (selectedLines - 10000) / 166333);
                }
            }

            INT_PTR linesPerChunk = static_cast<INT_PTR>((selectedLines + numChunks - 1) / numChunks);
            if (linesPerChunk < 1) linesPerChunk = 1;

            bool skipLenCheck = (passedTxtLen > 0 && passedTxtLen <= SAFE_CHAR_LIMIT);
            INT_PTR step = linesPerChunk;
            INT_PTR curTopY = ptTop.y;

            while (curTopY <= ptBottom.y) {
                INT_PTR curBotY = std::min<INT_PTR>(curTopY + step - 1, ptBottom.y);
                bool isFirst = (curTopY == ptTop.y);
                bool isLast = (curBotY == ptBottom.y);

                UINT_PTR buildLen = 0;
                if (!skipLenCheck) {
                    POINT_PTR ptA = { isFirst ? ptTop.x : 0, curTopY };
                    POINT_PTR ptB = { isLast ? ptBottom.x : 0, isLast ? curBotY : (curBotY + 1) };
                    Editor_SetCaretPosEx(hwndView, POS_LOGICAL_W, &ptA, FALSE);
                    Editor_SetCaretPosEx(hwndView, POS_LOGICAL_W, &ptB, TRUE);
                    UINT_PTR req = Editor_GetSelTextW(hwndView, 0, nullptr);
                    buildLen = (req > 0) ? (req - 1) : 0;

                    while (static_cast<int64_t>(buildLen) > SAFE_CHAR_LIMIT && curBotY > curTopY) {
                        step = std::max<INT_PTR>(1, step / 2);
                        curBotY = std::min<INT_PTR>(curTopY + step - 1, ptBottom.y);
                        isLast = (curBotY == ptBottom.y);
                        ptB = { isLast ? ptBottom.x : 0, isLast ? curBotY : (curBotY + 1) };
                        Editor_SetCaretPosEx(hwndView, POS_LOGICAL_W, &ptB, TRUE);
                        req = Editor_GetSelTextW(hwndView, 0, nullptr);
                        buildLen = (req > 0) ? (req - 1) : 0;
                    }
                }

                chunkList.push_back({ curTopY, curBotY, isFirst, isLast });

                if (!skipLenCheck && buildLen > 0 && static_cast<int64_t>(buildLen) < (SAFE_CHAR_LIMIT / 2)) {
                    step = std::min<INT_PTR>(linesPerChunk, step * 2);
                }
                curTopY = curBotY + 1;
            }
            // Bottom-to-top processing prevents lower-line edits from shifting upper chunk coordinates
            std::reverse(chunkList.begin(), chunkList.end());
        }

        // Reusable UTF-16 input buffer (zero clipboard, zero process spawn!)
        std::vector<char16_t> inBuf;
        POINT_PTR realBottom = ptBottom;
        int64_t totalReplaced = 0;
        const bool multiChunk = (chunkList.size() > 1);

        for (size_t ci = 0; ci < chunkList.size(); ++ci) {
            const LineChunk& chunk = chunkList[ci];

            if (multiChunk) {
                POINT_PTR ptA = { chunk.isFirst ? ptTop.x : 0, chunk.topY };
                POINT_PTR ptB = { chunk.isLast ? ptBottom.x : 0, chunk.isLast ? chunk.bottomY : (chunk.bottomY + 1) };
                Editor_SetCaretPosEx(hwndView, POS_LOGICAL_W, &ptA, FALSE);
                Editor_SetCaretPosEx(hwndView, POS_LOGICAL_W, &ptB, TRUE);
            }

            // Query exact required WCHAR buffer size (including NUL terminator)
            UINT_PTR reqChars = Editor_GetSelTextW(hwndView, 0, nullptr);
            if (reqChars <= 1) continue;

            // Progress feedback
            int progress = multiChunk
                ? std::min<int>(99, static_cast<int>(std::llround((static_cast<double>(ptBottom.y - chunk.topY + 1) / static_cast<double>(selectedLines)) * 99.0)))
                : 50;
            wchar_t progBuf[256];
            std::swprintf(
                progBuf, 256,
                PickLang(
                    langId,
                    L"⚡ BoostCVT_Plugin (%ls) %d%% [%d threads]...",
                    L"⚡ BoostCVT_Plugin (%ls) 轉換中 %d%% [%d 執行緒]...",
                    L"⚡ BoostCVT_Plugin (%ls) 转换中 %d%% [%d 线程]..."
                ),
                modeName, progress, threadCount
            );
            Editor_SetStatusW(hwndView, progBuf, 0);
            if (multiChunk) ShowEditorTip(hwndView, progBuf);

            // Read chunk directly from EmEditor document memory into C++ RAM
            inBuf.resize(reqChars);
            Editor_GetSelTextW(hwndView, reqChars, reinterpret_cast<LPWSTR>(inBuf.data()));
            inBuf[reqChars - 1] = 0;
            size_t actualLen = wcsnlen(reinterpret_cast<const wchar_t*>(inBuf.data()), reqChars - 1);
            if (actualLen == 0) continue;

            POINT_PTR ptSelEndBefore = { 0, 0 };
            Editor_GetSelEnd(hwndView, POS_LOGICAL_W, &ptSelEndBefore);

            // Execute native C++17 multi-threaded conversion
            boostcvt::ConvertResult res = engine->ConvertBuffer(inBuf.data(), actualLen, threadCount);

            if (res.replaceCount > 0) {
                totalReplaced += res.replaceCount;
                if (!isSim) {
                    // Replace current selection directly in-process (KEEP_SOURCE_RETURN_TYPE preserves CR/LF!)
                    Editor_InsertW(hwndView, reinterpret_cast<LPCWSTR>(res.output.data()), false);

                    POINT_PTR ptAfter = { 0, 0 };
                    Editor_GetCaretPos(hwndView, POS_LOGICAL_W, &ptAfter);
                    INT_PTR lineDelta = ptAfter.y - ptSelEndBefore.y;

                    if (chunk.isLast) {
                        realBottom = ptAfter;
                    } else {
                        realBottom.y += lineDelta;
                    }
                }
            }
        }

        // Restore exact selection covering converted range
        Editor_SetCaretPosEx(hwndView, POS_LOGICAL_W, &ptTop, FALSE);
        Editor_SetCaretPosEx(hwndView, POS_LOGICAL_W, &realBottom, TRUE);

        // Restore ScrollPos, CombineHistory, Redraw=TRUE, hide Tip
        guard.Restore();

        // Compute elapsed time and set completion status message
        LARGE_INTEGER tEnd = {};
        QueryPerformanceCounter(&tEnd);
        double elapsedSec = (freq.QuadPart > 0)
            ? static_cast<double>(tEnd.QuadPart - tStart.QuadPart) / static_cast<double>(freq.QuadPart)
            : 0.0;
        std::wstring elapsedStr = FormatElapsed2(elapsedSec);

        // Compose status suffixes matching BoostCVT.jsee conventions
        std::wstring suffixEN, suffixTC, suffixSC;
        if (cfg.isShift) {
            suffixEN = L"Standard dict only, ";
            suffixTC = L"僅標準詞庫，";
            suffixSC = L"仅标准词库，";
        } else if (cfg.isAlt) {
            suffixEN = L"TW variants skipped, ";
            suffixTC = L"已略過台灣字形，";
            suffixSC = L"已跳过台湾字形，";
        } else {
            if (cfg.mode == "S2T" || cfg.mode == "S2TE") {
                suffixEN = L"TW variants applied, ";
                suffixTC = L"已套用台灣字形，";
                suffixSC = L"已套用台湾字形，";
            } else if (cfg.mode == "T2S") {
                suffixEN = L"TW variants reversed, ";
                suffixTC = L"台灣字形已反轉，";
                suffixSC = L"台湾字形已反转，";
            }
        }

        std::wstring jiebaEN = engine->effectiveJieba ? L"Jieba applied, " : L"";
        std::wstring jiebaTC = engine->effectiveJieba ? L"結巴分詞，" : L"";
        std::wstring jiebaSC = engine->effectiveJieba ? L"结巴分词，" : L"";

        std::wstring logicEN = (cfg.isCtx && !cfg.isShift) ? L"Context logic applied, " : L"";
        std::wstring logicTC = (cfg.isCtx && !cfg.isShift) ? L"已套用語法邏輯，" : L"";
        std::wstring logicSC = (cfg.isCtx && !cfg.isShift) ? L"已套用语法逻辑，" : L"";

        bool effVis = cfg.isVis && !cfg.isShift && !engine->effectiveJieba;
        std::wstring visionEN = effVis ? L"Vision logic applied, " : L"";
        std::wstring visionTC = effVis ? L"視界邏輯，" : L"";
        std::wstring visionSC = effVis ? L"视界逻辑，" : L"";

        std::wstring simTagEN = isSim ? L"[Simulate] " : L"";
        std::wstring simTagTC = isSim ? L"[模擬] " : L"";
        std::wstring simTagSC = isSim ? L"[模拟] " : L"";

        std::wstring finalStatus;
        if (totalReplaced == 0) {
            if (langId == 1028 || langId == 3076 || langId == 5124) {
                finalStatus = L"ℹ️ 內容未包含需要變更的文字，未執行 " + std::wstring(modeTC) + L" 轉換 (耗時 " + elapsedStr + L" 秒)";
            } else if (langId == 2052 || langId == 4100) {
                finalStatus = L"ℹ️ 内容未包含需要变更的文本，未运行 " + std::wstring(modeSC) + L" 转换 (耗时 " + elapsedStr + L" 秒)";
            } else {
                finalStatus = L"ℹ️ No text requiring changes was found, so no conversion was made (" + elapsedStr + L" s).";
            }
        } else {
            std::wstring countStr = FormatInt64(totalReplaced);
            std::wstring thrStr = FormatInt64(threadCount);
            if (langId == 1028 || langId == 3076 || langId == 5124) {
                finalStatus = L"✅ " + simTagTC + L"BoostCVT_Plugin 轉換完成 (" + std::wstring(modeTC) + L"，" +
                              suffixTC + jiebaTC + logicTC + visionTC + L"共取代 " + countStr +
                              L" 處，耗時 " + elapsedStr + L" 秒，" + thrStr + L" 執行緒)";
            } else if (langId == 2052 || langId == 4100) {
                finalStatus = L"✅ " + simTagSC + L"BoostCVT_Plugin 转换完成 (" + std::wstring(modeSC) + L"，" +
                              suffixSC + jiebaSC + logicSC + visionSC + L"共替换 " + countStr +
                              L" 处，耗时 " + elapsedStr + L" 秒，" + thrStr + L" 线程)";
            } else {
                finalStatus = L"✅ " + simTagEN + L"BoostCVT_Plugin Conversion completed (" + std::wstring(modeEN) + L", " +
                              suffixEN + jiebaEN + logicEN + visionEN + countStr +
                              L" replacements in " + elapsedStr + L"s, " + thrStr + L" threads)";
            }
        }

        Editor_SetStatusW(hwndView, finalStatus.c_str(), 0);
        return static_cast<LRESULT>(std::min<int64_t>(totalReplaced, static_cast<int64_t>(INT_MAX)));
    } catch (...) {
        return -1;
    }
}

LRESULT CopyStringW(LPWSTR dst, size_t cchDst, const wchar_t* src) {
    size_t len = std::wcslen(src);
    if (dst && cchDst > 0) {
        size_t copyLen = std::min<size_t>(len, cchDst - 1);
        std::wmemcpy(dst, src, copyLen);
        dst[copyLen] = L'\0';
    }
    return static_cast<LRESULT>(len + 1);
}

LRESULT CopyStringA(LPSTR dst, size_t cchDst, const char* src) {
    size_t len = std::strlen(src);
    if (dst && cchDst > 0) {
        size_t copyLen = std::min<size_t>(len, cchDst - 1);
        std::memcpy(dst, src, copyLen);
        dst[copyLen] = '\0';
    }
    return static_cast<LRESULT>(len + 1);
}

} // anonymous namespace

// ============================================================================
// DLL Entry Point
// ============================================================================
BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID /*lpvReserved*/) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hInst = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}

// ============================================================================
// Official EmEditor Plug-in Exports (matching exports.def @1 .. @7)
// ============================================================================
extern "C" void __stdcall OnCommand(HWND hwndView) {
    if (hwndView && IsWindow(hwndView)) {
        UINT langId = static_cast<UINT>(Editor_Info(hwndView, EI_GET_LANGUAGE, 0));
        const wchar_t* msg = PickLang(
            langId,
            L"ℹ️ BoostCVT_Plugin v0.46.0 Native Engine is ready. Please run T2S.jsee / S2T.jsee macro.",
            L"ℹ️ BoostCVT_Plugin v0.46.0 原生引擎已就緒，請直接執行 T2S.jsee / S2T.jsee 巨集呼叫。",
            L"ℹ️ BoostCVT_Plugin v0.46.0 原生引擎已就绪，请直接运行 T2S.jsee / S2T.jsee 宏调用。"
        );
        Editor_SetStatusW(hwndView, msg, 0);
    }
}

extern "C" BOOL __stdcall QueryStatus(HWND /*hwndView*/, LPBOOL pbChecked) {
    if (pbChecked) *pbChecked = FALSE;
    return TRUE;
}

extern "C" void __stdcall OnEvents(HWND /*hwndView*/, UINT /*nEvent*/, LPARAM /*lParam*/) {
    // Stateless event hook; no per-frame map required so dynamic ExecutePlugin() never drops calls.
}

extern "C" UINT __stdcall GetMenuTextID() {
    return IDS_MENU_TEXT;
}

extern "C" UINT __stdcall GetStatusMessageID() {
    return IDS_STATUS_MESSAGE;
}

extern "C" UINT __stdcall GetBitmapID() {
    return IDB_TOOLBAR_ICON;
}

extern "C" LRESULT __stdcall PlugInProc(HWND hwnd, UINT nMsg, WPARAM wParam, LPARAM lParam) {
    switch (nMsg) {
    case EP_USER_MSG:
        PinSelfModuleOnce();
        if (wParam == 1) {
            return HandleConvertSelection(hwnd, reinterpret_cast<LPCWSTR>(lParam));
        }
        if (wParam == 2) {
            return HandleLoadDict(reinterpret_cast<LPCWSTR>(lParam));
        }
        return -1;

    case EP_GET_NAMEW:
        return CopyStringW(reinterpret_cast<LPWSTR>(lParam), static_cast<size_t>(wParam), L"BoostCVT_Plugin");

    case EP_GET_NAMEA:
        return CopyStringA(reinterpret_cast<LPSTR>(lParam), static_cast<size_t>(wParam), "BoostCVT_Plugin");

    case EP_GET_VERSIONW:
        return CopyStringW(reinterpret_cast<LPWSTR>(lParam), static_cast<size_t>(wParam), L"0.46.0");

    case EP_GET_VERSIONA:
        return CopyStringA(reinterpret_cast<LPSTR>(lParam), static_cast<size_t>(wParam), "0.46.0");

    case EP_GET_MENU_TEXT:
        return CopyStringW(reinterpret_cast<LPWSTR>(lParam), static_cast<size_t>(wParam), L"BoostCVT Native Engine");

    case EP_GET_STATUS_MESSAGE:
        return CopyStringW(reinterpret_cast<LPWSTR>(lParam), static_cast<size_t>(wParam), L"BoostCVT Native C++ Multi-Threaded OpenCC Engine");

    case EP_GET_BITMAP:
        if (wParam & BITMAP_LARGE) {
            return IDB_TOOLBAR_ICON_LARGE;
        }
        return IDB_TOOLBAR_ICON;

    case EP_GET_MASK:
        return RGB(255, 0, 255);

    case EP_GET_INFO:
        switch (wParam) {
        case EPGI_ALLOW_OPEN_SAME_GROUP:   return TRUE;
        case EPGI_ALLOW_MULTIPLE_INSTANCES:return TRUE;
        case EPGI_SUPPORT_EE_PRO:          return TRUE;
        case EPGI_USE_CUSTOM_BAR:          return FALSE;
        default:                           return 0;
        }

    case EP_QUERY_PROPERTIES:
        return FALSE;

    case EP_QUERY_UNINSTALL:
        return UNINSTALL_SIMPLE_DELETE;

    default:
        return 0;
    }
}
