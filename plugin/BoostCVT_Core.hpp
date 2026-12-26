// Project: OpenCC for EmEditor Native Plug-in (BoostCVT_Plugin)
// Core Engine Header: Portable C++17 Multi-Threaded Conversion Engine (FMM + Jieba + HMM + ContextLogic + PhraseLogic + VisionLogic)
// 100% bit-for-bit compatible with T2S.jsee / S2T.jsee / BoostCVT.cs v0.46.2

#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#include <thread>
#endif

namespace boostcvt {

// ============================================================================
// 1. Portable Thread Pool / Parallel Helper (Zero libwinpthread dependency on Windows)
// ============================================================================

inline void ParallelFor(int count, int maxThreads, const std::function<void(int)>& fn) {
    if (count <= 0) return;
    if (maxThreads <= 1 || count == 1) {
        for (int i = 0; i < count; ++i) fn(i);
        return;
    }
    int workers = (count < maxThreads) ? count : maxThreads;
#ifdef _WIN32
    struct TaskCtx {
        const std::function<void(int)>* fn;
        std::atomic<int> nextIdx{0};
        int count;
        static DWORD WINAPI Run(LPVOID param) {
            TaskCtx* c = static_cast<TaskCtx*>(param);
            while (true) {
                int idx = c->nextIdx.fetch_add(1, std::memory_order_relaxed);
                if (idx >= c->count) break;
                (*c->fn)(idx);
            }
            return 0;
        }
    };
    TaskCtx ctx;
    ctx.fn = &fn;
    ctx.count = count;

    std::vector<HANDLE> handles;
    handles.reserve(static_cast<size_t>(workers - 1));
    for (int w = 1; w < workers; ++w) {
        HANDLE h = CreateThread(nullptr, 0, &TaskCtx::Run, &ctx, 0, nullptr);
        if (h) handles.push_back(h);
    }
    // Current thread also participates as worker 0
    TaskCtx::Run(&ctx);
    if (!handles.empty()) {
        // WaitForMultipleObjects limit is MAXIMUM_WAIT_OBJECTS (64); workers <= 16
        WaitForMultipleObjects(static_cast<DWORD>(handles.size()), handles.data(), TRUE, INFINITE);
        for (HANDLE h : handles) CloseHandle(h);
    }
#else
    std::atomic<int> nextIdx{0};
    auto workerFn = [&]() {
        while (true) {
            int idx = nextIdx.fetch_add(1, std::memory_order_relaxed);
            if (idx >= count) break;
            fn(idx);
        }
    };
    std::vector<std::thread> threads;
    threads.reserve(static_cast<size_t>(workers - 1));
    for (int w = 1; w < workers; ++w) threads.emplace_back(workerFn);
    workerFn();
    for (auto& t : threads) t.join();
#endif
}

inline void ParallelWorkers(int workers, const std::function<void(int)>& fn) {
    if (workers <= 1) {
        fn(0);
        return;
    }
#ifdef _WIN32
    struct WorkerArg {
        const std::function<void(int)>* fn;
        int id;
        static DWORD WINAPI Run(LPVOID p) {
            WorkerArg* a = static_cast<WorkerArg*>(p);
            (*a->fn)(a->id);
            return 0;
        }
    };
    std::vector<WorkerArg> args(static_cast<size_t>(workers));
    std::vector<HANDLE> handles;
    handles.reserve(static_cast<size_t>(workers - 1));
    for (int w = 1; w < workers; ++w) {
        args[w].fn = &fn;
        args[w].id = w;
        HANDLE h = CreateThread(nullptr, 0, &WorkerArg::Run, &args[w], 0, nullptr);
        if (h) handles.push_back(h);
    }
    fn(0);
    if (!handles.empty()) {
        WaitForMultipleObjects(static_cast<DWORD>(handles.size()), handles.data(), TRUE, INFINITE);
        for (HANDLE h : handles) CloseHandle(h);
    }
#else
    std::vector<std::thread> threads;
    threads.reserve(static_cast<size_t>(workers - 1));
    for (int w = 1; w < workers; ++w) threads.emplace_back([&, w]() { fn(w); });
    fn(0);
    for (auto& t : threads) t.join();
#endif
}

// ============================================================================
// 2. UTF-8 <-> UTF-16 & Portable File Utilities
// ============================================================================

inline std::u16string Utf8ToUtf16(const char* data, size_t len) {
    std::u16string out;
    if (!data || len == 0) return out;
    size_t i = 0;
    // Strip UTF-8 BOM if present
    if (len >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB && (unsigned char)data[2] == 0xBF) {
        i = 3;
    }
    out.reserve(len - i);
    while (i < len) {
        unsigned char c = static_cast<unsigned char>(data[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char16_t>(c));
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < len) {
            uint32_t cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(data[i + 1]) & 0x3F);
            out.push_back(static_cast<char16_t>(cp));
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < len) {
            uint32_t cp = ((c & 0x0F) << 12) |
                          ((static_cast<unsigned char>(data[i + 1]) & 0x3F) << 6) |
                          (static_cast<unsigned char>(data[i + 2]) & 0x3F);
            out.push_back(static_cast<char16_t>(cp));
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < len) {
            uint32_t cp = ((c & 0x07) << 18) |
                          ((static_cast<unsigned char>(data[i + 1]) & 0x3F) << 12) |
                          ((static_cast<unsigned char>(data[i + 2]) & 0x3F) << 6) |
                          (static_cast<unsigned char>(data[i + 3]) & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                cp -= 0x10000;
                out.push_back(static_cast<char16_t>(0xD800 | (cp >> 10)));
                out.push_back(static_cast<char16_t>(0xDC00 | (cp & 0x3FF)));
            } else {
                out.push_back(static_cast<char16_t>(0xFFFD));
            }
            i += 4;
        } else {
            out.push_back(static_cast<char16_t>(0xFFFD));
            ++i;
        }
    }
    return out;
}

inline std::u16string Utf8ToUtf16(const std::string& s) {
    return Utf8ToUtf16(s.data(), s.size());
}

inline std::string Utf16ToUtf8(const char16_t* data, size_t len) {
    std::string out;
    out.reserve(len * 2);
    size_t i = 0;
    while (i < len) {
        uint32_t cp = data[i++];
        if (cp >= 0xD800 && cp <= 0xDBFF && i < len) {
            uint32_t lo = data[i];
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + (((cp - 0xD800) << 10) | (lo - 0xDC00));
                ++i;
            }
        }
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

inline std::string Utf16ToUtf8(const std::u16string& s) {
    return Utf16ToUtf8(s.data(), s.size());
}

inline std::u16string AsciiToUtf16(const char* s) {
    std::u16string r;
    if (!s) return r;
    while (*s) r.push_back(static_cast<char16_t>(static_cast<unsigned char>(*s++)));
    return r;
}

inline bool IsWs(char16_t c) {
    return c == u' ' || c == u'\t' || c == u'\r' || c == u'\n' || c == 0x3000 || c == 0x00A0 || c == 0xFEFF;
}

inline std::u16string TrimUtf16(const std::u16string& s) {
    size_t a = 0, b = s.size();
    while (a < b && IsWs(s[a])) ++a;
    while (b > a && IsWs(s[b - 1])) --b;
    return s.substr(a, b - a);
}

inline bool FileExistsAndTime(const std::u16string& path, uint64_t& mtimeOut) {
    mtimeOut = 0;
    if (path.empty()) return false;
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(reinterpret_cast<LPCWSTR>(path.c_str()), GetFileExInfoStandard, &fad)) {
        return false;
    }
    if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
    mtimeOut = (static_cast<uint64_t>(fad.ftLastWriteTime.dwHighDateTime) << 32) |
               static_cast<uint64_t>(fad.ftLastWriteTime.dwLowDateTime);
    return true;
#else
    std::string p8 = Utf16ToUtf8(path);
    struct stat st;
    if (stat(p8.c_str(), &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) return false;
    mtimeOut = static_cast<uint64_t>(st.st_mtime) * 10000000ULL;
    return true;
#endif
}

inline bool ReadUtf8FileToUtf16(const std::u16string& path, std::u16string& out) {
    out.clear();
    if (path.empty()) return false;
#ifdef _WIN32
    HANDLE hFile = CreateFileW(
        reinterpret_cast<LPCWSTR>(path.c_str()),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
        nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER liSize;
    if (!GetFileSizeEx(hFile, &liSize) || liSize.QuadPart <= 0) {
        CloseHandle(hFile);
        return (liSize.QuadPart == 0);
    }
    size_t fSize = static_cast<size_t>(liSize.QuadPart);
    std::string raw(fSize, '\0');
    size_t totalRead = 0;
    while (totalRead < fSize) {
        DWORD toRead = static_cast<DWORD>(std::min<size_t>(fSize - totalRead, 64 * 1024 * 1024));
        DWORD got = 0;
        if (!ReadFile(hFile, &raw[totalRead], toRead, &got, nullptr) || got == 0) break;
        totalRead += got;
    }
    CloseHandle(hFile);
    out = Utf8ToUtf16(raw.data(), totalRead);
    return true;
#else
    std::string p8 = Utf16ToUtf8(path);
    std::ifstream ifs(p8, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamsize sz = ifs.tellg();
    if (sz <= 0) return true;
    ifs.seekg(0, std::ios::beg);
    std::string raw(static_cast<size_t>(sz), '\0');
    if (!ifs.read(&raw[0], sz)) return false;
    out = Utf8ToUtf16(raw.data(), raw.size());
    return true;
#endif
}

inline std::u16string GetParentDir(const std::u16string& path) {
    size_t pos = path.find_last_of(u"\\/");
    if (pos == std::u16string::npos) return u"";
    return path.substr(0, pos);
}

inline std::u16string JoinPath(const std::u16string& dir, const std::u16string& child) {
    if (dir.empty()) return child;
    if (child.empty()) return dir;
    char16_t last = dir.back();
    if (last == u'\\' || last == u'/') return dir + child;
#ifdef _WIN32
    return dir + u"\\" + child;
#else
    return dir + u"/" + child;
#endif
}

// ============================================================================
// 3. CJK Compatibility Ideographs Normalization Tables (BMP + Plane 2)
// ============================================================================

struct CompatTables {
    std::vector<uint32_t> bmpMap; // base 0xF900
    std::vector<uint32_t> p2Map;  // base 0x2F800

    static const CompatTables& Instance() {
        static CompatTables inst;
        return inst;
    }

    inline uint32_t GetReplacement(uint32_t cp) const {
        if (cp >= 0xF900 && cp < 0xF900 + bmpMap.size()) {
            return bmpMap[cp - 0xF900];
        }
        if (cp >= 0x2F800 && cp < 0x2F800 + p2Map.size()) {
            return p2Map[cp - 0x2F800];
        }
        return 0;
    }

private:
    static void ParseHexCsv(const char* csv, std::vector<uint32_t>& out) {
        const char* p = csv;
        while (*p) {
            uint32_t val = 0;
            while (*p && *p != ',') {
                char c = *p++;
                val <<= 4;
                if (c >= '0' && c <= '9') val |= static_cast<uint32_t>(c - '0');
                else if (c >= 'A' && c <= 'F') val |= static_cast<uint32_t>(c - 'A' + 10);
                else if (c >= 'a' && c <= 'f') val |= static_cast<uint32_t>(c - 'a' + 10);
            }
            out.push_back(val);
            if (*p == ',') ++p;
        }
    }

    CompatTables() {
        static const char* kRawBmpHex =
            "8C48,66F4,8ECA,8CC8,6ED1,4E32,53E5,9F9C,9F9C,5951,91D1,5587,5948,61F6,7669,7F85,863F,87BA,88F8,908F,6A02,6D1B,70D9,73DE,843D,916A,99F1,4E82,5375,6B04,721B,862D,9E1E,5D50,6FEB,85CD,8964,62C9,81D8,881F,5ECA,6717,6D6A,72FC,90CE,4F86,51B7,52DE,64C4,6AD3,7210,76E7,8001,8606,865C,8DEF,9732,9B6F,9DFA,788C,797F,7DA0,83C9,9304,9E7F,8AD6,58DF,5F04,7C60,807E,7262,78CA,8CC2,96F7,58D8,5C62,6A13,6DDA,6F0F,7D2F,7E37,964B,52D2,808B,51DC,51CC,7A1C,7DBE,83F1,9675,8B80,62CF,6A02,8AFE,4E39,5BE7,6012,7387,7570,5317,78FB,4FBF,5FA9,4E0D,6CCC,6578,7D22,53C3,585E,7701,8449,8AAA,6BBA,8FB0,6C88,62FE,82E5,63A0,7565,4EAE,5169,51C9,6881,7CE7,826F,8AD2,91CF,52F5,5442,5973,5EEC,65C5,6FFE,792A,95AD,9A6A,9E97,9ECE,529B,66C6,6B77,8F62,5E74,6190,6200,649A,6F23,7149,7489,79CA,7DF4,806F,8F26,84EE,9023,934A,5217,52A3,54BD,70C8,88C2,8AAA,5EC9,5FF5,637B,6BAE,7C3E,7375,4EE4,56F9,5BE7,5DBA,601C,73B2,7469,7F9A,8046,9234,96F6,9748,9818,4F8B,79AE,91B4,96B8,60E1,4E86,50DA,5BEE,5C3F,6599,6A02,71CE,7642,84FC,907C,9F8D,6688,962E,5289,677B,67F3,6D41,6E9C,7409,7559,786B,7D10,985E,516D,622E,9678,502B,5D19,6DEA,8F2A,5F8B,6144,6817,7387,9686,5229,540F,5C65,6613,674E,68A8,6CE5,7406,75E2,7F79,88CF,88E1,91CC,96E2,533F,6EBA,541D,71D0,7498,85FA,96A3,9C57,9E9F,6797,6DCB,81E8,7ACB,7B20,7C92,72C0,7099,8B58,4EC0,8336,523A,5207,5EA6,62D3,7CD6,5B85,6D1E,66B4,8F3B,884C,964D,898B,5ED3,5140,55C0,0000,0000,585A,0000,6674,0000,0000,51DE,732A,76CA,793C,795E,7965,798F,9756,7CBE,7FBD,0000,8612,0000,8AF8,0000,0000,9038,90FD,0000,0000,0000,98EF,98FC,9928,9DB4,90DE,96B7,4FAE,50E7,514D,52C9,52E4,5351,559D,5606,5668,5840,58A8,5C64,5C6E,6094,6168,618E,61F2,654F,65E2,6691,6885,6D77,6E1A,6F22,716E,722B,7422,7891,793E,7949,7948,7950,7956,795D,798D,798E,7A40,7A81,7BC0,7DF4,7E09,7E41,7F72,8005,81ED,8279,8279,8457,8910,8996,8B01,8B39,8CD3,8D08,8FB6,9038,96E3,97FF,983B,6075,242EE,8218,0000,0000,4E26,51B5,5168,4F80,5145,5180,52C7,52FA,559D,5555,5599,55E2,585A,58B3,5944,5954,5A62,5B28,5ED2,5ED9,5F69,5FAD,60D8,614E,6108,618E,6160,61F2,6234,63C4,641C,6452,6556,6674,6717,671B,6756,6B79,6BBA,6D41,6EDB,6ECB,6F22,701E,716E,77A7,7235,72AF,732A,7471,7506,753B,761D,761F,76CA,76DB,76F4,774A,7740,78CC,7AB1,7BC0,7C7B,7D5B,7DF4,7F3E,8005,8352,83EF,8779,8941,8986,8996,8ABF,8AF8,8ACB,8B01,8AFE,8AED,8B39,8B8A,8D08,8F38,9072,9199,9276,967C,96E3,9756,97DB,97FF,980B,983B,9B12,9F9C,2284A,22844,233D5,3B9D,4018,4039,25249,25CD0,27ED3,9F43,9F8E";
        static const char* kRawP2Hex =
            "4E3D,4E38,4E41,20122,4F60,4FAE,4FBB,5002,507A,5099,50E7,50CF,349E,2063A,514D,5154,5164,5177,2051C,34B9,5167,518D,2054B,5197,51A4,4ECC,51AC,51B5,291DF,51F5,5203,34DF,523B,5246,5272,5277,3515,52C7,52C9,52E4,52FA,5305,5306,5317,5349,5351,535A,5373,537D,537F,537F,537F,20A2C,7070,53CA,53DF,20B63,53EB,53F1,5406,549E,5438,5448,5468,54A2,54F6,5510,5553,5563,5584,5584,5599,55AB,55B3,55C2,5716,5606,5717,5651,5674,5207,58EE,57CE,57F4,580D,578B,5832,5831,58AC,214E4,58F2,58F7,5906,591A,5922,5962,216A8,216EA,59EC,5A1B,5A27,59D8,5A66,36EE,36FC,5B08,5B3E,5B3E,219C8,5BC3,5BD8,5BE7,5BF3,21B18,5BFF,5C06,5F53,5C22,3781,5C60,5C6E,5CC0,5C8D,21DE4,5D43,21DE6,5D6E,5D6B,5D7C,5DE1,5DE2,382F,5DFD,5E28,5E3D,5E69,3862,22183,387C,5EB0,5EB3,5EB6,5ECA,2A392,5EFE,22331,22331,8201,5F22,5F22,38C7,232B8,261DA,5F62,5F6B,38E3,5F9A,5FCD,5FD7,5FF9,6081,393A,391C,6094,226D4,60C7,6148,614C,614E,614C,617A,618E,61B2,61A4,61AF,61DE,61F2,61F6,6210,621B,625D,62B1,62D4,6350,22B0C,633D,62FC,6368,6383,63E4,22BF1,6422,63C5,63A9,3A2E,6469,647E,649D,6477,3A6C,654F,656C,2300A,65E3,66F8,6649,3B19,6691,3B08,3AE4,5192,5195,6700,669C,80AD,43D9,6717,671B,6721,675E,6753,233C3,3B49,67FA,6785,6852,6885,2346D,688E,681F,6914,3B9D,6942,69A3,69EA,6AA8,236A3,6ADB,3C18,6B21,238A7,6B54,3C4E,6B72,6B9F,6BBA,6BBB,23A8D,21D0B,23AFA,6C4E,23CBC,6CBF,6CCD,6C67,6D16,6D3E,6D77,6D41,6D69,6D78,6D85,23D1E,6D34,6E2F,6E6E,3D33,6ECB,6EC7,23ED1,6DF9,6F6E,23F5E,23F8E,6FC6,7039,701E,701B,3D96,704A,707D,7077,70AD,20525,7145,24263,719C,243AB,7228,7235,7250,24608,7280,7295,24735,24814,737A,738B,3EAC,73A5,3EB8,3EB8,7447,745C,7471,7485,74CA,3F1B,7524,24C36,753E,24C92,7570,2219F,7610,24FA1,24FB8,25044,3FFC,4008,76F4,250F3,250F2,25119,25133,771E,771F,771F,774A,4039,778B,4046,4096,2541D,784E,788C,78CC,40E3,25626,7956,2569A,256C5,798F,79EB,412F,7A40,7A4A,7A4F,2597C,25AA7,25AA7,7AEE,4202,25BAB,7BC6,7BC9,4227,25C80,7CD2,42A0,7CE8,7CE3,7D00,25F86,7D63,4301,7DC7,7E02,7E45,4334,26228,26247,4359,262D9,7F7A,2633E,7F95,7FFA,8005,264DA,26523,8060,265A8,8070,2335F,43D5,80B2,8103,440B,813E,5AB5,267A7,267B5,23393,2339C,8201,8204,8F9E,446B,8291,828B,829D,52B3,82B1,82B3,82BD,82E6,26B3C,82E5,831D,8363,83AD,8323,83BD,83E7,8457,8353,83CA,83CC,83DC,26C36,26D6B,26CD5,452B,84F1,84F3,8516,273CA,8564,26F2C,455D,4561,26FB1,270D2,456B,8650,865C,8667,8669,86A9,8688,870E,86E2,8779,8728,876B,8786,45D7,87E1,8801,45F9,8860,8863,27667,88D7,88DE,4635,88FA,34BB,278AE,27966,46BE,46C7,8AA0,8AED,8B8A,8C55,27CA8,8CAB,8CC1,8D1B,8D77,27F2F,20804,8DCB,8DBC,8DF0,208DE,8ED4,8F38,285D2,285ED,9094,90F1,9111,2872E,911B,9238,92D7,92D8,927C,93F9,9415,28BFA,958B,4995,95B7,28D77,49E6,96C3,5DB2,9723,29145,2921A,4A6E,4A76,97E0,2940A,4AB2,29496,980B,980B,9829,295B6,98E2,4B33,9929,99A7,99C2,99FE,4BCE,29B30,9B12,9C40,9CFD,4CCE,4CED,9D67,2A0CE,4CF8,2A105,2A20E,2A291,9EBB,4D56,9EF9,9EFE,9F05,9F0F,9F16,9F3B,2A600";
        bmpMap.reserve(512);
        p2Map.reserve(560);
        ParseHexCsv(kRawBmpHex, bmpMap);
        ParseHexCsv(kRawP2Hex, p2Map);
    }
};

// ============================================================================
// 4. JSEE Structure Extractor (Zero-Regex O(N) Lexer matching BoostCVT.cs)
// ============================================================================

class JseeStructureExtractor {
public:
    explicit JseeStructureExtractor(const std::u16string& text) : src_(text) {
        IndexConstants();
    }

    bool TryGetConstString(const std::u16string& name, std::u16string& value) const {
        auto it = values_.find(name);
        if (it == values_.end()) return false;
        size_t p = it->second;
        if (p >= src_.size() || (src_[p] != u'"' && src_[p] != u'\'')) return false;
        size_t end = SkipQuoted(p);
        if (end <= p + 1 || src_[end - 1] != src_[p]) return false;
        value = src_.substr(p + 1, end - p - 2);
        return true;
    }

    bool TryGetConstTemplate(const std::u16string& name, std::u16string& value) const {
        auto it = values_.find(name);
        if (it == values_.end()) return false;
        size_t p = it->second;
        if (p >= src_.size() || src_[p] != u'`') return false;
        size_t end = SkipQuoted(p);
        if (end <= p + 1 || src_[end - 1] != u'`') return false;
        value = src_.substr(p + 1, end - p - 2);
        return true;
    }

    bool TryGetConstObjectBody(const std::u16string& name, std::u16string& body) const {
        auto it = values_.find(name);
        if (it == values_.end()) return false;
        size_t p = it->second;
        if (p >= src_.size() || src_[p] != u'{') return false;
        size_t end = MatchPair(p, u'{', u'}');
        if (end == std::u16string::npos) return false;
        body = src_.substr(p + 1, end - p - 1);
        return true;
    }

    bool TryGetConstSetBody(const std::u16string& name, std::u16string& body) const {
        auto it = values_.find(name);
        if (it == values_.end()) return false;
        size_t p = it->second;
        if (p + 3 > src_.size() || src_.compare(p, 3, u"new") != 0) return false;
        p = SkipTrivia(p + 3);
        if (p + 3 > src_.size() || src_.compare(p, 3, u"Set") != 0) return false;
        p = SkipTrivia(p + 3);
        if (p >= src_.size() || src_[p] != u'(') return false;
        p = SkipTrivia(p + 1);
        if (p >= src_.size() || src_[p] != u'[') return false;
        size_t end = MatchPair(p, u'[', u']');
        if (end == std::u16string::npos) return false;
        body = src_.substr(p + 1, end - p - 1);
        return true;
    }

private:
    const std::u16string& src_;
    std::unordered_map<std::u16string, size_t> values_;

    static bool IsIdStart(char16_t c) {
        return (c >= u'A' && c <= u'Z') || (c >= u'a' && c <= u'z') || c == u'_' || c == u'$';
    }
    static bool IsIdChar(char16_t c) {
        return IsIdStart(c) || (c >= u'0' && c <= u'9');
    }

    size_t SkipQuoted(size_t p) const {
        char16_t quote = src_[p++];
        size_t len = src_.size();
        bool escaped = false;
        while (p < len) {
            char16_t c = src_[p++];
            if (escaped) escaped = false;
            else if (c == u'\\') escaped = true;
            else if (c == quote) return p;
        }
        return len;
    }

    size_t SkipTrivia(size_t p) const {
        size_t len = src_.size();
        while (p < len) {
            if (IsWs(src_[p])) { ++p; continue; }
            if (p + 1 < len && src_[p] == u'/') {
                if (src_[p + 1] == u'/') {
                    p += 2;
                    while (p < len && src_[p] != u'\r' && src_[p] != u'\n') ++p;
                    continue;
                }
                if (src_[p + 1] == u'*') {
                    p += 2;
                    while (p + 1 < len && !(src_[p] == u'*' && src_[p + 1] == u'/')) ++p;
                    if (p + 1 < len) p += 2;
                    continue;
                }
            }
            break;
        }
        return p;
    }

    size_t MatchPair(size_t open, char16_t left, char16_t right) const {
        size_t len = src_.size();
        if (open >= len || src_[open] != left) return std::u16string::npos;
        int depth = 0;
        for (size_t p = open; p < len; ++p) {
            char16_t c = src_[p];
            if (c == u'"' || c == u'\'' || c == u'`') {
                size_t endQ = SkipQuoted(p);
                p = (endQ > 0) ? (endQ - 1) : len;
                continue;
            }
            if (p + 1 < len && c == u'/' && src_[p + 1] == u'/') {
                p += 2;
                while (p < len && src_[p] != u'\r' && src_[p] != u'\n') ++p;
                continue;
            }
            if (p + 1 < len && c == u'/' && src_[p + 1] == u'*') {
                p += 2;
                while (p + 1 < len && !(src_[p] == u'*' && src_[p + 1] == u'/')) ++p;
                if (p + 1 < len) ++p;
                continue;
            }
            if (c == left) ++depth;
            else if (c == right && --depth == 0) return p;
        }
        return std::u16string::npos;
    }

    void IndexConstants() {
        size_t p = 0, len = src_.size();
        while (p < len) {
            char16_t c = src_[p];
            if (c == u'"' || c == u'\'' || c == u'`') { p = SkipQuoted(p); continue; }
            if (p + 1 < len && c == u'/' && src_[p + 1] == u'/') {
                p += 2;
                while (p < len && src_[p] != u'\r' && src_[p] != u'\n') ++p;
                continue;
            }
            if (p + 1 < len && c == u'/' && src_[p + 1] == u'*') {
                p += 2;
                while (p + 1 < len && !(src_[p] == u'*' && src_[p + 1] == u'/')) ++p;
                if (p + 1 < len) p += 2;
                continue;
            }
            if (!IsIdStart(c)) { ++p; continue; }
            size_t tokStart = p++;
            while (p < len && IsIdChar(src_[p])) ++p;
            if (p - tokStart != 5 || src_.compare(tokStart, 5, u"const") != 0) continue;

            p = SkipTrivia(p);
            if (p >= len || !IsIdStart(src_[p])) continue;
            size_t nameStart = p++;
            while (p < len && IsIdChar(src_[p])) ++p;
            std::u16string name = src_.substr(nameStart, p - nameStart);
            p = SkipTrivia(p);
            if (p >= len || src_[p] != u'=') continue;
            p = SkipTrivia(p + 1);
            if (p < len && values_.find(name) == values_.end()) {
                values_.emplace(std::move(name), p);
            }
        }
    }
};

// ============================================================================
// 5. Data Structures: Arena TrieNode, ContextLogic, PhraseLogic, HMM
// ============================================================================

struct TrieNode;

struct ChildEntry {
    char16_t key = 0;
    TrieNode* node = nullptr;
};

static constexpr uint8_t NODE_FLAG_VALID_WORD    = 1;
static constexpr uint8_t NODE_FLAG_VISION_ANCHOR = 2;
static constexpr uint8_t NODE_FLAG_VISION_VOCAB  = 4;
static constexpr uint8_t NODE_FLAG_CTX_ANCHOR    = 8;

struct TrieNode {
    uint64_t fastMask1 = 0;
    uint64_t fastMask2 = 0;
    const char16_t* valuePtr = nullptr;
    uint16_t valueLen = 0;
    uint8_t flags = 0;
    uint8_t smallCount = 0; // 0=none, 1=inline single, 2..4=small array, >4=hash table (tableMask!=0)

    double logFreq = -18.0;
    double jiebaBaseScore = -18.0;

    char16_t singleKey = 0;
    uint32_t tableMask = 0;
    uint32_t tableCount = 0;
    TrieNode* singleNode = nullptr;
    ChildEntry* children = nullptr; // heap array (owned by TrieNodePool)

    inline bool HasChildren() const { return fastMask1 != 0; }
    inline bool HasValue() const { return valuePtr != nullptr; }
    inline bool IsValidWord() const { return (flags & NODE_FLAG_VALID_WORD) != 0; }
    inline bool IsVisionAnchor() const { return (flags & NODE_FLAG_VISION_ANCHOR) != 0; }
    inline bool IsVisionVocab() const { return (flags & NODE_FLAG_VISION_VOCAB) != 0; }
    inline bool IsContextAnchor() const { return (flags & NODE_FLAG_CTX_ANCHOR) != 0; }

    inline TrieNode* FindChild(char16_t key) const {
        uint32_t mask = tableMask;
        if (mask != 0) {
            uint32_t slot = (static_cast<uint32_t>(key) ^ (static_cast<uint32_t>(key) >> 7)) & mask;
            const ChildEntry* tbl = children;
            while (true) {
                TrieNode* n = tbl[slot].node;
                if (!n) return nullptr;
                if (tbl[slot].key == key) return n;
                slot = (slot + 1) & mask;
            }
        }
        uint8_t cnt = smallCount;
        if (cnt == 1) {
            return (singleKey == key) ? singleNode : nullptr;
        }
        if (cnt > 0) {
            const ChildEntry* tbl = children;
            if (tbl[0].key == key) return tbl[0].node;
            if (cnt > 1 && tbl[1].key == key) return tbl[1].node;
            if (cnt > 2 && tbl[2].key == key) return tbl[2].node;
            if (cnt > 3 && tbl[3].key == key) return tbl[3].node;
        }
        return nullptr;
    }
};

// Contiguous arena allocator for TrieNodes and ChildEntry arrays (per-worker lock-free!)
class TrieArena {
public:
    TrieArena() = default;
    ~TrieArena() {
        for (ChildEntry* p : childArrays_) delete[] p;
    }
    TrieArena(const TrieArena&) = delete;
    TrieArena& operator=(const TrieArena&) = delete;

    TrieNode* AllocNode() {
        nodes_.emplace_back();
        return &nodes_.back();
    }

    ChildEntry* AllocChildren(size_t count) {
        ChildEntry* p = new ChildEntry[count]();
        childArrays_.push_back(p);
        return p;
    }

    TrieNode* GetOrAddChild(TrieNode* parent, char16_t key) {
        if (parent->tableMask != 0) {
            uint32_t mask = parent->tableMask;
            uint32_t slot = (static_cast<uint32_t>(key) ^ (static_cast<uint32_t>(key) >> 7)) & mask;
            ChildEntry* tbl = parent->children;
            while (true) {
                TrieNode* n = tbl[slot].node;
                if (!n) {
                    if ((parent->tableCount + 1) * 8 >= (mask + 1) * 5) {
                        uint32_t newCap = (mask + 1) << 1;
                        uint32_t newMask = newCap - 1;
                        ChildEntry* newTbl = AllocChildren(newCap);
                        for (uint32_t i = 0; i <= mask; ++i) {
                            if (tbl[i].node) InsertHash(newTbl, newMask, tbl[i].key, tbl[i].node);
                        }
                        TrieNode* created = AllocNode();
                        InsertHash(newTbl, newMask, key, created);
                        parent->children = newTbl;
                        parent->tableMask = newMask;
                        parent->tableCount++;
                        return created;
                    }
                    TrieNode* created = AllocNode();
                    tbl[slot].key = key;
                    tbl[slot].node = created;
                    parent->tableCount++;
                    return created;
                }
                if (tbl[slot].key == key) return n;
                slot = (slot + 1) & mask;
            }
        }

        uint8_t cnt = parent->smallCount;
        if (cnt == 0) {
            TrieNode* created = AllocNode();
            parent->singleKey = key;
            parent->singleNode = created;
            parent->smallCount = 1;
            return created;
        }
        if (cnt == 1) {
            if (parent->singleKey == key) return parent->singleNode;
            ChildEntry* arr = AllocChildren(4);
            arr[0] = { parent->singleKey, parent->singleNode };
            TrieNode* created = AllocNode();
            arr[1] = { key, created };
            parent->children = arr;
            parent->singleNode = nullptr;
            parent->singleKey = 0;
            parent->smallCount = 2;
            return created;
        }
        ChildEntry* arr = parent->children;
        for (uint8_t i = 0; i < cnt; ++i) {
            if (arr[i].key == key) return arr[i].node;
        }
        if (cnt < 4) {
            TrieNode* created = AllocNode();
            arr[cnt] = { key, created };
            parent->smallCount = cnt + 1;
            return created;
        }
        // Upgrade 4 -> 16-slot power-of-2 open-addressed hash table
        ChildEntry* tbl = AllocChildren(16);
        uint32_t mask = 15;
        for (uint8_t i = 0; i < 4; ++i) InsertHash(tbl, mask, arr[i].key, arr[i].node);
        TrieNode* created = AllocNode();
        InsertHash(tbl, mask, key, created);
        parent->children = tbl;
        parent->tableMask = mask;
        parent->tableCount = 5;
        parent->smallCount = 5;
        return created;
    }

private:
    std::deque<TrieNode> nodes_;
    std::vector<ChildEntry*> childArrays_;

    static void InsertHash(ChildEntry* tbl, uint32_t mask, char16_t key, TrieNode* node) {
        uint32_t slot = (static_cast<uint32_t>(key) ^ (static_cast<uint32_t>(key) >> 7)) & mask;
        while (tbl[slot].node) slot = (slot + 1) & mask;
        tbl[slot].key = key;
        tbl[slot].node = node;
    }
};

struct ContextCondition {
    int offset = 0;
    bool isExclude = false;
    bool isSn2 = false;
    bool isSingleChar = false;
    char16_t singleChar = 0;
    uint64_t mask1 = 0;
    uint64_t mask2 = 0;
    std::u16string charSet;
    std::vector<uint32_t> hashTable;
    uint32_t hashMask = 0;

    void Compile() {
        if (isSn2 || charSet.empty()) return;
        if (charSet.size() == 1) {
            isSingleChar = true;
            singleChar = charSet[0];
            mask1 = 1ULL << (singleChar & 63);
            mask2 = 1ULL << ((singleChar >> 6) & 63);
            return;
        }
        uint64_t m1 = 0, m2 = 0;
        for (char16_t ch : charSet) {
            m1 |= 1ULL << (ch & 63);
            m2 |= 1ULL << ((ch >> 6) & 63);
        }
        mask1 = m1;
        mask2 = m2;
        if (charSet.size() > 8) {
            size_t sz = 16;
            size_t minSz = charSet.size() * 2;
            while (sz < minSz) sz <<= 1;
            hashTable.assign(sz, 0);
            hashMask = static_cast<uint32_t>(sz - 1);
            for (char16_t ch : charSet) {
                uint32_t val = static_cast<uint32_t>(ch) + 1;
                uint32_t slot = (static_cast<uint32_t>(ch) ^ (static_cast<uint32_t>(ch) >> 6)) & hashMask;
                while (hashTable[slot] != 0 && hashTable[slot] != val) {
                    slot = (slot + 1) & hashMask;
                }
                hashTable[slot] = val;
            }
        }
    }
};

struct ContextRule {
    std::vector<ContextCondition> conds;
    std::u16string target;
};

struct PhraseRule {
    std::u16string key;
    std::u16string target;
    std::vector<std::u16string> leftAtInc, leftContainsInc;
    std::vector<std::u16string> leftAtExc, leftContainsExc;
    std::vector<std::u16string> rightAtInc, rightContainsInc;
    std::vector<std::u16string> rightAtExc, rightContainsExc;
    int includeRuleCount = 0;
    int windowSize = 6;
    int punctMode = 1; // 1 = cross barriers, 0 = stop at barriers
    int lenThreshold = 4;
};

struct HmmModel {
    double start0 = -3.14e100, start1 = -3.14e100, start2 = -3.14e100, start3 = -3.14e100;
    double t00 = -3.14e100, t01 = -3.14e100, t02 = -3.14e100, t03 = -3.14e100;
    double t10 = -3.14e100, t11 = -3.14e100, t12 = -3.14e100, t13 = -3.14e100;
    double t20 = -3.14e100, t21 = -3.14e100, t22 = -3.14e100, t23 = -3.14e100;
    double t30 = -3.14e100, t31 = -3.14e100, t32 = -3.14e100, t33 = -3.14e100;
    std::vector<double> emitB, emitM, emitE, emitS;

    HmmModel() : emitB(65536, -3.14e100), emitM(65536, -3.14e100), emitE(65536, -3.14e100), emitS(65536, -3.14e100) {}

    double* GetEmit(int st) {
        if (st == 0) return emitB.data();
        if (st == 1) return emitM.data();
        if (st == 2) return emitE.data();
        return emitS.data();
    }
    void SetStart(int st, double v) {
        if (st == 0) start0 = v;
        else if (st == 1) start1 = v;
        else if (st == 2) start2 = v;
        else start3 = v;
    }
    void SetTrans(int f, int t, double v) {
        if (f == 0) { if (t == 0) t00 = v; else if (t == 1) t01 = v; else if (t == 2) t02 = v; else t03 = v; }
        else if (f == 1) { if (t == 0) t10 = v; else if (t == 1) t11 = v; else if (t == 2) t12 = v; else t13 = v; }
        else if (f == 2) { if (t == 0) t20 = v; else if (t == 1) t21 = v; else if (t == 2) t22 = v; else t23 = v; }
        else { if (t == 0) t30 = v; else if (t == 1) t31 = v; else if (t == 2) t32 = v; else t33 = v; }
    }
};

// ============================================================================
// 6. FastCharTable Bit Encoding Constants (identical to BoostCVT.cs v0.46.2)
// ============================================================================

static constexpr int32_t FAST_CHANGED_BIT      = 0x00010000;
static constexpr int32_t FAST_TRIE_ONLY_BIT    = static_cast<int32_t>(0x80000000u);
static constexpr int32_t FAST_FULL_COMPLEX_BIT = 0x40000000;
static constexpr int32_t FAST_COMPLEX_FLAG     = static_cast<int32_t>(0xC0000000u);
static constexpr int32_t FAST_COMPAT_FLAG      = static_cast<int32_t>(0xE0000000u);
static constexpr int     FAST_MASK_IDX_SHIFT   = 17;
static constexpr int32_t FAST_MASK_IDX_MASK    = 0x1FFF;

// ============================================================================
// 7. Conversion Configuration & Compiled Engine (Cacheable in RAM!)
// ============================================================================

struct EngineConfig {
    std::u16string macroPath;
    std::u16string dictDir; // directory containing dictionary/ (usually parent of macroPath or plugin DLL)
    std::string mode = "T2S"; // T2S, S2T, S2TE, S2TWP, TW2SP
    bool isCtx = true;
    bool isVis = false;
    bool isShift = false;
    bool isAlt = false;
    bool isExtDict = false;
    bool isJieba = false;
    int hmmLimit = 50;
    bool isPhraseExp = true;
    bool isCharExt = false;
    int threadCount = 4;

    std::string BuildKey() const {
        return Utf16ToUtf8(macroPath) + "|" + mode + "|" +
               (isCtx ? "1" : "0") + (isVis ? "1" : "0") + (isShift ? "1" : "0") +
               (isAlt ? "1" : "0") + (isExtDict ? "1" : "0") + (isJieba ? "1" : "0") +
               (isPhraseExp ? "1" : "0") + (isCharExt ? "1" : "0");
    }
};

struct FileStamp {
    std::u16string path;
    bool existed = false;
    uint64_t mtime = 0;
};

struct ConvertResult {
    std::vector<char16_t> output; // null-terminated at output[outLen] = 0
    size_t outLen = 0;
    int64_t replaceCount = 0;
    bool visionTriggered = false;
};

class CompiledEngine {
public:
    EngineConfig cfg;
    std::vector<FileStamp> watchedFiles;

    bool effectiveJieba = false;
    bool ctxEnabled = false;
    bool ctxLogicEnabled = false;
    bool visionEnabled = false;
    bool hasVisionAnchors = false;
    int fastSkipLimit = 0x80;

    // Owned storage
    std::unique_ptr<TrieArena> mainArena;
    std::vector<std::unique_ptr<TrieArena>> workerArenas;
    std::deque<std::u16string> valueStorage; // stable pointers for TrieNode::valuePtr
    std::vector<TrieNode*> rootNodes;        // 65536

    // Lookup tables
    std::vector<int32_t> fastTable;
    std::vector<int32_t> fastTableNoCompat;
    std::vector<int32_t> jiebaOpenccTable;
    std::vector<uint64_t> compactNextMask1;
    std::vector<uint64_t> compactNextMask2;
    std::vector<uint8_t> isAnchorStart;      // 65536

    // ContextLogic
    std::vector<std::vector<ContextRule>> contextRules; // 65536
    std::vector<uint8_t> hasContextLogic;               // 65536
    std::unordered_set<uint32_t> sn2Set;
    uint64_t sn2FirstMask1 = 0;
    uint64_t sn2FirstMask2 = 0;
    bool hasCompiledContextLogic = false;

    // PhraseLogic
    std::vector<std::vector<PhraseRule>> phraseRules; // 65536
    std::vector<uint8_t> hasPhraseLogicStart;         // 65536
    std::vector<int> maxPhraseThreshold;              // 65536
    std::vector<uint8_t> isBarrierSymbol;             // 65536

    // HMM
    std::unique_ptr<HmmModel> hmm;

    bool IsUpToDate() const {
        for (const auto& fs : watchedFiles) {
            uint64_t curMtime = 0;
            bool curExists = FileExistsAndTime(fs.path, curMtime);
            if (curExists != fs.existed || curMtime != fs.mtime) return false;
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // Build Engine from .jsee + optional external dictionary/ files
    // ------------------------------------------------------------------------
    bool Build(const EngineConfig& config, std::string& errOut) {
        cfg = config;
        watchedFiles.clear();

        uint64_t jseeMtime = 0;
        if (!FileExistsAndTime(cfg.macroPath, jseeMtime)) {
            errOut = "Macro file not found";
            return false;
        }
        watchedFiles.push_back({ cfg.macroPath, true, jseeMtime });

        std::u16string source;
        if (!ReadUtf8FileToUtf16(cfg.macroPath, source) || source.empty()) {
            errOut = "Failed to read macro file";
            return false;
        }

        JseeStructureExtractor extractor(source);
        std::u16string baseDir = cfg.dictDir.empty() ? GetParentDir(cfg.macroPath) : cfg.dictDir;
        std::u16string dictFolder = JoinPath(baseDir, u"dictionary");

        bool isS2T = (cfg.mode.find("S2T") != std::string::npos);
        bool isT2S = (cfg.mode.find("T2S") != std::string::npos);

        std::u16string fPhrase, fChar, fTWVariants, fPhraseExp, fException, fTWVariantsPhrases = u"TWVariantsPhrases.txt";
        if (cfg.mode == "T2S") {
            fPhrase = u"TSPhrases.txt"; fChar = u"TSCharacters.txt"; fTWVariants = u"TWVariants.txt";
            fPhraseExp = u"T2SrawPhraseExpandedData.txt"; fException = u"T2SrawExceptionData.txt";
            fTWVariantsPhrases = u"TWVariantsRevPhrases.txt";
        } else if (cfg.mode == "S2T") {
            fPhrase = u"STPhrases.txt"; fChar = u"STCharacters.txt"; fTWVariants = u"TWVariants.txt";
            fPhraseExp = u"S2TrawPhraseExpandedData.txt"; fException = u"S2TrawExceptionData.txt";
        } else if (cfg.mode == "S2TE") {
            fPhrase = u"STPhrases.txt"; fChar = u"STCharacters.txt"; fTWVariants = u"TWVariants.txt";
            fPhraseExp = u"S2TErawPhraseExpandedData.txt"; fException = u"S2TrawExceptionData.txt";
        } else if (cfg.mode == "S2TWP") {
            fPhrase = u"TWPhrases.txt"; fPhraseExp = u"S2TWPrawPhraseExpandedData.txt";
            fTWVariantsPhrases.clear();
        } else if (cfg.mode == "TW2SP") {
            fPhrase = u"TWPhrasesRev.txt"; fPhraseExp = u"TW2SPrawPhraseExpandedData.txt";
            fTWVariantsPhrases.clear();
        }

        std::u16string fJieba;
        if (cfg.isJieba) {
            std::u16string pBig = JoinPath(dictFolder, u"dict.txt.big");
            std::u16string pSmall = JoinPath(dictFolder, u"jieba.dict.utf8");
            uint64_t mBig = 0, mSmall = 0;
            bool hasBig = FileExistsAndTime(pBig, mBig);
            bool hasSmall = FileExistsAndTime(pSmall, mSmall);
            if (cfg.mode == "S2T" || cfg.mode == "S2TE") {
                fJieba = hasSmall ? u"jieba.dict.utf8" : (hasBig ? u"dict.txt.big" : u"");
            } else {
                fJieba = hasBig ? u"dict.txt.big" : (hasSmall ? u"jieba.dict.utf8" : u"");
            }
            watchedFiles.push_back({ pBig, hasBig, mBig });
            watchedFiles.push_back({ pSmall, hasSmall, mSmall });
        }
        std::u16string fUserDict = cfg.isJieba ? u"user.dict.utf8" : u"";
        std::u16string fHmm = cfg.isJieba ? u"hmm_model.utf8" : u"";

        auto LoadSmartBlock = [&](const std::u16string& blockName, const std::u16string& fileName, bool forceJieba) -> std::u16string {
            if (!fileName.empty()) {
                std::u16string txtPath = JoinPath(dictFolder, fileName);
                uint64_t txtMtime = 0;
                bool exists = FileExistsAndTime(txtPath, txtMtime);
                if (cfg.isExtDict || forceJieba) {
                    watchedFiles.push_back({ txtPath, exists, txtMtime });
                }
                if (forceJieba && exists) {
                    std::u16string content;
                    if (ReadUtf8FileToUtf16(txtPath, content)) return content;
                }
                if (cfg.isExtDict && exists && txtMtime > jseeMtime) {
                    std::u16string content;
                    if (ReadUtf8FileToUtf16(txtPath, content)) return content;
                }
            }
            std::u16string val;
            if (extractor.TryGetConstTemplate(blockName, val)) return val;
            return u"";
        };

        std::u16string rawTWVariantsStr = LoadSmartBlock(u"rawTWVariants", fTWVariants, false);
        std::u16string rawExceptionDataStr = LoadSmartBlock(u"rawExceptionData", fException, false);
        std::u16string rawPhraseExpandedDataStr = cfg.isPhraseExp ? LoadSmartBlock(u"rawPhraseExpandedData", fPhraseExp, false) : u"";
        std::u16string rawPhraseDataStr = LoadSmartBlock(u"rawPhraseData", fPhrase, false);
        std::u16string rawCharDataStr = LoadSmartBlock(u"rawCharData", fChar, false);
        std::u16string rawJiebaDataStr = cfg.isJieba ? LoadSmartBlock(u"rawJiebaData", fJieba, true) : u"";
        std::u16string rawUserDictDataStr = cfg.isJieba ? LoadSmartBlock(u"rawUserDictData", fUserDict, true) : u"";
        std::u16string rawHmmDataStr = cfg.isJieba ? LoadSmartBlock(u"rawHmmData", fHmm, true) : u"";
        std::u16string rawTWVariantsPhrasesStr = LoadSmartBlock(isT2S ? u"rawTWVariantsRevPhrases" : u"rawTWVariantsPhrases", fTWVariantsPhrases, false);

        if (rawPhraseDataStr.empty() && rawCharDataStr.empty() && (isS2T || isT2S)) {
            errOut = "Dictionary data missing";
            return false;
        }

        // Extract Vision / Context anchor sets
        std::unordered_set<std::u16string> visionAnchors, visionVocabs, ctxAnchors;
        if ((cfg.isVis || cfg.isJieba) && !cfg.isShift) {
            ExtractSet(extractor, u"VisionAnchors", visionAnchors);
            ExtractSet(extractor, u"VisionVocabs", visionVocabs);
        }
        if (cfg.isCtx && !cfg.isShift) {
            ExtractSet(extractor, u"ContextLogicAnchors", ctxAnchors);
        }

        std::unordered_map<std::u16string, std::u16string> finalDict;
        finalDict.reserve(16384);
        std::unordered_map<std::u16string, std::u16string> exceptionMap;
        std::unordered_set<std::u16string> lockedKeys;
        std::unordered_map<char16_t, char16_t> variantMap;
        std::unordered_map<char16_t, char16_t> twFwdMap;
        std::unordered_map<std::u16string, std::u16string> twPhrasesMap;
        std::unordered_map<char16_t, std::u16string> reverseCharMap;

        if (!cfg.isShift && !cfg.isAlt && (isS2T || isT2S)) {
            ParseSimpleTabLines(rawTWVariantsStr, [&](const std::u16string& k, const std::u16string& v) {
                if (!k.empty() && !v.empty()) {
                    if (isS2T) variantMap[k[0]] = v[0];
                    else {
                        if (variantMap.find(v[0]) == variantMap.end()) variantMap[v[0]] = k[0];
                        if (k[0] != v[0]) twFwdMap.emplace(k[0], v[0]);
                    }
                }
            }, true);
        }

        if ((isS2T || isT2S) && !cfg.isAlt && !cfg.isShift && !rawTWVariantsPhrasesStr.empty()) {
            ParseSimpleTabLines(rawTWVariantsPhrasesStr, [&](const std::u16string& k, const std::u16string& v) {
                if (!k.empty() && !v.empty()) twPhrasesMap[k] = v;
            }, true);
        }

        bool needApplyTW = isS2T && !cfg.isAlt && !cfg.isShift && !variantMap.empty();
        auto applyTWVariants = [&](const std::u16string& str) -> std::u16string {
            if (!needApplyTW || str.empty()) return str;
            bool changed = false;
            for (char16_t c : str) {
                if (variantMap.find(c) != variantMap.end()) { changed = true; break; }
            }
            if (!changed) return str;
            std::u16string res = str;
            for (char16_t& c : res) {
                auto it = variantMap.find(c);
                if (it != variantMap.end()) c = it->second;
            }
            return res;
        };

        // Compile ContextLogic
        contextRules.assign(65536, {});
        hasContextLogic.assign(65536, 0);
        sn2Set.clear();
        sn2FirstMask1 = 0;
        sn2FirstMask2 = 0;
        hasCompiledContextLogic = false;
        if (cfg.isCtx && !cfg.isShift) {
            CompileContextLogic(extractor, applyTWVariants);
        }

        if (!cfg.isShift && !rawExceptionDataStr.empty()) {
            ParseSimpleTabLines(rawExceptionDataStr, [&](const std::u16string& k, const std::u16string& v) {
                exceptionMap[k] = v;
                exceptionMap[v] = v;
                lockedKeys.insert(k);
                lockedKeys.insert(v);
            }, false);
        }

        bool needReverseCharMap = isS2T && !cfg.isAlt && !cfg.isShift && !twPhrasesMap.empty();
        bool hasContextAnchors = cfg.isCtx && !cfg.isShift && !ctxAnchors.empty();

        auto parseMainData = [&](const std::u16string& data, bool isCharFile, bool isLockedDict = false) {
            if (data.empty()) return;
            size_t dataLen = data.size();
            size_t pos = 0;
            bool lastLineWasTofuRisk = false;
            bool checkTofu = isCharFile && cfg.isCharExt;

            while (pos < dataLen) {
                size_t lineStart = pos;
                size_t lineEnd = data.find(u'\n', pos);
                if (lineEnd == std::u16string::npos) lineEnd = dataLen;
                size_t contentEnd = lineEnd;
                if (contentEnd > lineStart && data[contentEnd - 1] == u'\r') --contentEnd;
                pos = (lineEnd < dataLen) ? (lineEnd + 1) : dataLen;

                size_t trimStart = lineStart;
                while (trimStart < contentEnd && IsWs(data[trimStart])) ++trimStart;
                size_t trimEnd = contentEnd;
                while (trimEnd > trimStart && IsWs(data[trimEnd - 1])) --trimEnd;

                if (checkTofu) {
                    if (trimStart < trimEnd && data[trimStart] == u'#') {
                        if (trimEnd - trimStart >= 13 && data.compare(trimStart, 13, u"# @tofu-risk:") == 0) {
                            lastLineWasTofuRisk = true;
                        } else {
                            lastLineWasTofuRisk = false;
                        }
                        continue;
                    }
                    if (trimStart >= trimEnd) {
                        lastLineWasTofuRisk = false;
                        continue;
                    }
                } else {
                    if (trimStart >= trimEnd || data[lineStart] == u'#') continue;
                }

                size_t tabIdx = data.find(u'\t', lineStart);
                if (tabIdx == std::u16string::npos || tabIdx >= contentEnd) {
                    lastLineWasTofuRisk = false;
                    continue;
                }

                size_t kStart = lineStart, kEnd = tabIdx;
                while (kStart < kEnd && IsWs(data[kStart])) ++kStart;
                while (kEnd > kStart && IsWs(data[kEnd - 1])) --kEnd;
                std::u16string key = data.substr(kStart, kEnd - kStart);

                if (hasContextAnchors && ctxAnchors.find(key) != ctxAnchors.end()) {
                    lastLineWasTofuRisk = false;
                    continue;
                }

                size_t nextTab = data.find(u'\t', tabIdx + 1);
                size_t valStart = tabIdx + 1;
                size_t valEnd = (nextTab == std::u16string::npos || nextTab >= contentEnd) ? contentEnd : nextTab;

                std::u16string firstTarget;
                std::vector<std::u16string> valsForReverse;

                if (checkTofu && lastLineWasTofuRisk) {
                    std::vector<std::u16string> vals;
                    SplitSpaces(data, valStart, valEnd, vals);
                    if (!vals.empty() && vals[0] == key) {
                        vals.erase(vals.begin());
                    }
                    if (vals.empty()) {
                        lastLineWasTofuRisk = false;
                        continue;
                    }
                    firstTarget = vals[0];
                    if (needReverseCharMap && isCharFile && key.size() == 1) {
                        valsForReverse = std::move(vals);
                    }
                } else {
                    if (valStart >= valEnd) {
                        lastLineWasTofuRisk = false;
                        continue;
                    }
                    size_t spaceIdx = data.find(u' ', valStart);
                    size_t ftStart = valStart;
                    size_t ftEnd = (spaceIdx == std::u16string::npos || spaceIdx >= valEnd) ? valEnd : spaceIdx;
                    while (ftStart < ftEnd && IsWs(data[ftStart])) ++ftStart;
                    while (ftEnd > ftStart && IsWs(data[ftEnd - 1])) --ftEnd;
                    firstTarget = data.substr(ftStart, ftEnd - ftStart);
                    if (needReverseCharMap && isCharFile && key.size() == 1) {
                        SplitSpaces(data, valStart, valEnd, valsForReverse);
                    }
                }

                std::u16string target;
                auto exIt = exceptionMap.find(key);
                if (exIt != exceptionMap.end()) {
                    target = exIt->second;
                } else {
                    auto twpIt = isS2T ? twPhrasesMap.find(firstTarget) : twPhrasesMap.end();
                    if (isS2T && twpIt != twPhrasesMap.end()) target = twpIt->second;
                    else target = applyTWVariants(firstTarget);
                }

                if (isLockedDict && isT2S) {
                    lockedKeys.insert(key);
                }
                if (finalDict.find(key) == finalDict.end()) {
                    finalDict.emplace(key, target);
                }

                if (!valsForReverse.empty()) {
                    for (const auto& v : valsForReverse) {
                        if (!v.empty() && reverseCharMap.find(v[0]) == reverseCharMap.end()) {
                            reverseCharMap.emplace(v[0], key);
                        }
                    }
                }
                lastLineWasTofuRisk = false;
            }
        };

        if (!cfg.isShift) {
            parseMainData(rawExceptionDataStr, false, true);
            parseMainData(rawPhraseExpandedDataStr, false, true);
        }
        parseMainData(rawPhraseDataStr, false);
        if (cfg.mode != "S2TWP" && cfg.mode != "TW2SP") {
            parseMainData(rawCharDataStr, true);
        }

        // Load PhraseLogic
        phraseRules.assign(65536, {});
        hasPhraseLogicStart.assign(65536, 0);
        maxPhraseThreshold.assign(65536, 0);
        isBarrierSymbol.assign(65536, 0);
        LoadPhraseLogic(extractor, applyTWVariants);

        if (needReverseCharMap && !reverseCharMap.empty()) {
            for (const auto& kvp : twPhrasesMap) {
                const std::u16string& twKey = kvp.first;
                std::u16string scKey;
                scKey.reserve(twKey.size());
                for (char16_t tcChar : twKey) {
                    auto rIt = reverseCharMap.find(tcChar);
                    if (rIt != reverseCharMap.end()) {
                        scKey += rIt->second;
                    } else {
                        auto vIt = variantMap.find(tcChar);
                        char16_t normChar = (vIt != variantMap.end()) ? vIt->second : tcChar;
                        auto rIt2 = reverseCharMap.find(normChar);
                        if (rIt2 != reverseCharMap.end()) scKey += rIt2->second;
                        else scKey.push_back(normChar);
                    }
                }
                if (finalDict.find(scKey) == finalDict.end()) {
                    finalDict.emplace(std::move(scKey), kvp.second);
                }
            }
        }

        if (isS2T && !cfg.isAlt && !cfg.isShift) {
            for (const auto& kvp : variantMap) {
                std::u16string vK(1, kvp.first);
                if (finalDict.find(vK) == finalDict.end()) {
                    finalDict.emplace(std::move(vK), std::u16string(1, kvp.second));
                }
            }
        } else if (isT2S && !cfg.isAlt && !cfg.isShift) {
            auto baseTS = finalDict;
            size_t maxBaseLen = 1;
            for (const auto& kvp : baseTS) {
                if (kvp.first.size() > maxBaseLen) maxBaseLen = kvp.first.size();
            }
            auto applyBaseTS = [&](const std::u16string& str) -> std::u16string {
                std::u16string out;
                out.reserve(str.size());
                size_t i = 0, n = str.size();
                while (i < n) {
                    bool matched = false;
                    size_t tryMax = (n - i < maxBaseLen) ? (n - i) : maxBaseLen;
                    for (size_t l = tryMax; l >= 2; --l) {
                        auto it = baseTS.find(str.substr(i, l));
                        if (it != baseTS.end()) {
                            out += it->second;
                            i += l;
                            matched = true;
                            break;
                        }
                    }
                    if (!matched) {
                        auto it = baseTS.find(std::u16string(1, str[i]));
                        if (it != baseTS.end()) out += it->second;
                        else out.push_back(str[i]);
                        ++i;
                    }
                }
                return out;
            };
            // 1) TWVariantsRevPhrases takes priority over baseTS
            for (const auto& kvp : twPhrasesMap) {
                if (lockedKeys.find(kvp.first) == lockedKeys.end()) {
                    finalDict[kvp.first] = applyBaseTS(kvp.second);
                }
            }
            // 2) TWVariantsRev single chars override TSCharacters (e.g. 顎->齶->腭, 鯰->鮎->鲇, 著->着, 么->幺)
            for (const auto& kvp : variantMap) {
                if (kvp.first != kvp.second) {
                    std::u16string twChar(1, kvp.first);
                    if (lockedKeys.find(twChar) == lockedKeys.end()) {
                        std::u16string genericChar(1, kvp.second);
                        auto gIt = baseTS.find(genericChar);
                        finalDict[twChar] = (gIt != baseTS.end()) ? gIt->second : genericChar;
                    }
                }
            }
            // 3) Derived TW-variant keys for multi-char TSPhrases
            if (!twFwdMap.empty()) {
                for (const auto& kvp : baseTS) {
                    if (kvp.first.size() < 2) continue;
                    bool hasTw = false;
                    std::u16string tk = kvp.first;
                    for (size_t idx = 0; idx < tk.size(); ++idx) {
                        auto it = twFwdMap.find(tk[idx]);
                        if (it != twFwdMap.end()) {
                            tk[idx] = it->second;
                            hasTw = true;
                        }
                    }
                    if (hasTw && finalDict.find(tk) == finalDict.end()) {
                        auto exIt = exceptionMap.find(tk);
                        finalDict.emplace(std::move(tk), (exIt != exceptionMap.end()) ? exIt->second : kvp.second);
                    }
                }
            }
        }

        // Build OpenCC Trie
        mainArena.reset(new TrieArena());
        rootNodes.assign(65536, nullptr);
        valueStorage.clear();
        for (const auto& kvp : finalDict) {
            AddWord(*mainArena, kvp.first, &kvp.second, -18.0, 0);
        }

        fastSkipLimit = (cfg.mode == "S2TWP" || cfg.mode == "TW2SP") ? 0x21 : 0x80;
        ctxEnabled = cfg.isCtx && !cfg.isShift;
        ctxLogicEnabled = ctxEnabled && hasCompiledContextLogic;
        visionEnabled = cfg.isVis && !cfg.isShift;
        hasVisionAnchors = !visionAnchors.empty();
        effectiveJieba = cfg.isJieba && !rawJiebaDataStr.empty();

        // Build L2 fastTable / jiebaOpenccTable BEFORE injecting 580k Jieba words!
        if (!effectiveJieba) {
            fastTable.assign(65536, 0);
            fastTableNoCompat.assign(65536, 0);
            compactNextMask1.clear();
            compactNextMask2.clear();
            compactNextMask1.reserve(1024);
            compactNextMask2.reserve(1024);
            compactNextMask1.push_back(0ULL);
            compactNextMask2.push_back(0ULL);

            for (int c = 0; c < 65536; ++c) {
                int32_t normalEntry;
                if (c < fastSkipLimit) {
                    normalEntry = c;
                } else if ((ctxEnabled && hasPhraseLogicStart[c]) || (ctxLogicEnabled && hasContextLogic[c])) {
                    normalEntry = FAST_COMPLEX_FLAG;
                } else {
                    TrieNode* rn = rootNodes[c];
                    if (!rn) {
                        normalEntry = c;
                    } else if (rn->HasChildren()) {
                        if ((!rn->HasValue() || rn->valueLen == 1) &&
                            static_cast<int>(compactNextMask1.size()) <= FAST_MASK_IDX_MASK) {
                            int32_t mIdx = static_cast<int32_t>(compactNextMask1.size());
                            compactNextMask1.push_back(rn->fastMask1);
                            compactNextMask2.push_back(rn->fastMask2);
                            int32_t fallbackBits;
                            if (!rn->HasValue()) {
                                fallbackBits = c;
                            } else {
                                char16_t targetCh = rn->valuePtr[0];
                                fallbackBits = (targetCh == static_cast<char16_t>(c)) ? c : (FAST_CHANGED_BIT | static_cast<int32_t>(targetCh));
                            }
                            normalEntry = FAST_TRIE_ONLY_BIT | (mIdx << FAST_MASK_IDX_SHIFT) | fallbackBits;
                        } else {
                            normalEntry = FAST_COMPLEX_FLAG;
                        }
                    } else if (!rn->HasValue()) {
                        normalEntry = c;
                    } else if (rn->valueLen != 1) {
                        normalEntry = FAST_COMPLEX_FLAG;
                    } else {
                        char16_t targetCh = rn->valuePtr[0];
                        normalEntry = (targetCh == static_cast<char16_t>(c)) ? c : (FAST_CHANGED_BIT | static_cast<int32_t>(targetCh));
                    }
                }
                fastTableNoCompat[c] = normalEntry;
                bool isCompatRange = !cfg.isAlt && ((c >= 0xF900 && c <= 0xFAFF) || (c >= 0xD840 && c <= 0xD87F));
                fastTable[c] = isCompatRange ? FAST_COMPAT_FLAG : normalEntry;
            }
        } else {
            jiebaOpenccTable.assign(65536, 0);
            compactNextMask1.clear();
            compactNextMask2.clear();
            compactNextMask1.reserve(1024);
            compactNextMask2.reserve(1024);
            compactNextMask1.push_back(0ULL);
            compactNextMask2.push_back(0ULL);

            for (int c = 0; c < 65536; ++c) {
                int32_t entry;
                TrieNode* rn = rootNodes[c];
                if (ctxLogicEnabled && hasContextLogic[c]) {
                    entry = FAST_COMPLEX_FLAG;
                } else if (!rn) {
                    entry = c;
                } else if (rn->HasChildren()) {
                    if ((!rn->HasValue() || rn->valueLen == 1) &&
                        static_cast<int>(compactNextMask1.size()) <= FAST_MASK_IDX_MASK) {
                        int32_t mIdx = static_cast<int32_t>(compactNextMask1.size());
                        compactNextMask1.push_back(rn->fastMask1);
                        compactNextMask2.push_back(rn->fastMask2);
                        int32_t fallbackBits;
                        if (!rn->HasValue()) {
                            fallbackBits = c;
                        } else {
                            char16_t targetCh = rn->valuePtr[0];
                            fallbackBits = (targetCh == static_cast<char16_t>(c)) ? c : (FAST_CHANGED_BIT | static_cast<int32_t>(targetCh));
                        }
                        entry = FAST_TRIE_ONLY_BIT | (mIdx << FAST_MASK_IDX_SHIFT) | fallbackBits;
                    } else {
                        entry = FAST_COMPLEX_FLAG;
                    }
                } else if (!rn->HasValue()) {
                    entry = c;
                } else if (rn->valueLen != 1) {
                    entry = FAST_COMPLEX_FLAG;
                } else {
                    char16_t targetCh = rn->valuePtr[0];
                    entry = (targetCh == static_cast<char16_t>(c)) ? c : (FAST_CHANGED_BIT | static_cast<int32_t>(targetCh));
                }
                jiebaOpenccTable[c] = entry;
            }
        }

        // Inject Vision / Context anchor markers into Trie
        isAnchorStart.assign(65536, 0);
        for (const auto& s : visionAnchors) {
            if (!s.empty()) { isAnchorStart[s[0]] = 1; AddWord(*mainArena, s, nullptr, -18.0, NODE_FLAG_VISION_ANCHOR); }
        }
        for (const auto& s : visionVocabs) {
            if (!s.empty()) { isAnchorStart[s[0]] = 1; AddWord(*mainArena, s, nullptr, -18.0, NODE_FLAG_VISION_VOCAB); }
        }
        for (const auto& s : ctxAnchors) {
            if (!s.empty()) { isAnchorStart[s[0]] = 1; AddWord(*mainArena, s, nullptr, -18.0, NODE_FLAG_CTX_ANCHOR); }
        }

        // Parallel striped Jieba dict load + UserDict + HMM + JiebaBaseScore precompute
        if (effectiveJieba) {
            double logTotal = std::log(34732707.0);
            int loadWorkers = (rawJiebaDataStr.size() >= 131072 && cfg.threadCount > 1) ? std::min(cfg.threadCount, 8) : 1;
            workerArenas.clear();
            workerArenas.reserve(static_cast<size_t>(loadWorkers));
            for (int w = 0; w < loadWorkers; ++w) workerArenas.emplace_back(new TrieArena());

            ParallelWorkers(loadWorkers, [&](int workerId) {
                LoadJiebaStripe(*workerArenas[workerId], rawJiebaDataStr, logTotal, workerId, loadWorkers);
            });

            if (!rawUserDictDataStr.empty()) {
                LoadUserDict(*mainArena, rawUserDictDataStr, logTotal);
            }

            hmm = ParseHmmModel(rawHmmDataStr);
            PrecomputeJiebaScores();
        }

        return true;
    }

    // ------------------------------------------------------------------------
    // Convert UTF-16 buffer in parallel (zero clipboard, zero GC!)
    // ------------------------------------------------------------------------
    ConvertResult ConvertBuffer(const char16_t* inputBuf, size_t totalLen, int threadCount) const {
        ConvertResult res;
        if (!inputBuf || totalLen == 0) {
            res.output.push_back(0);
            return res;
        }
        if (threadCount < 1) threadCount = 1;

        // Micro-chunking (identical cut boundaries to BoostCVT.cs!)
        const size_t targetChunkSize = !effectiveJieba ? 262144 : 65536;
        std::vector<size_t> cuts;
        cuts.reserve((totalLen / targetChunkSize) + 4);
        cuts.push_back(0);
        size_t expectedPos = 0;

        while (expectedPos + targetChunkSize < totalLen) {
            size_t searchStart = expectedPos + targetChunkSize;
            size_t searchEnd = std::min(totalLen, searchStart + targetChunkSize * 3);
            size_t safeCut = std::u16string::npos;
            for (size_t p = searchStart; p < searchEnd; ++p) {
                if (inputBuf[p] == u'\n') { safeCut = p; break; }
            }
            if (safeCut != std::u16string::npos) {
                cuts.push_back(safeCut + 1);
                expectedPos = safeCut + 1;
            } else {
                size_t fallbackEnd = std::min(totalLen, expectedPos + targetChunkSize + 1025);
                size_t fallbackCut = std::u16string::npos;
                for (size_t c = expectedPos + targetChunkSize; c < fallbackEnd; ++c) {
                    if (inputBuf[c] < static_cast<char16_t>(fastSkipLimit)) { fallbackCut = c; break; }
                }
                if (fallbackCut != std::u16string::npos) {
                    cuts.push_back(fallbackCut + 1);
                    expectedPos = fallbackCut + 1;
                } else {
                    cuts.push_back(expectedPos + targetChunkSize);
                    expectedPos += targetChunkSize;
                }
            }
        }
        cuts.push_back(totalLen);
        int totalChunks = static_cast<int>(cuts.size() - 1);

        // Pre-allocate primary output buffer (same length + null terminator; direct write when unchanged length!)
        res.output.resize(totalLen + 1);
        char16_t* dstBase = res.output.data();

        std::vector<std::vector<char16_t>> overflowChunks(static_cast<size_t>(totalChunks));
        std::vector<uint8_t> hasOverflow(static_cast<size_t>(totalChunks), 0);
        std::vector<int64_t> chunkCounts(static_cast<size_t>(totalChunks), 0);
        std::atomic<int> anyOverflow{0};
        std::atomic<int> anyVisionTriggered{0};

        int workers = std::min(threadCount, totalChunks);
        if (workers < 1) workers = 1;

        std::atomic<int> nextChunk{0};
        ParallelWorkers(workers, [&](int /*workerId*/) {
            ThreadWorkspace ws;
            while (true) {
                int tIdx = nextChunk.fetch_add(1, std::memory_order_relaxed);
                if (tIdx >= totalChunks) break;

                size_t startOffset = cuts[tIdx];
                size_t endOffset = cuts[tIdx + 1];
                size_t rawLen = endOffset - startOffset;
                if (rawLen == 0) continue;

                bool localVision = false;
                bool chunkUsedOverflow = false;
                int64_t localCount = 0;

                if (effectiveJieba) {
                    ConvertJiebaChunk(inputBuf, totalLen, startOffset, rawLen,
                                      dstBase + startOffset, ws,
                                      overflowChunks[tIdx], chunkUsedOverflow, localCount);
                } else {
                    ConvertFmmChunk(inputBuf, totalLen, startOffset, rawLen,
                                    dstBase + startOffset, ws,
                                    overflowChunks[tIdx], chunkUsedOverflow, localCount, localVision);
                }

                chunkCounts[tIdx] = localCount;
                if (chunkUsedOverflow) {
                    hasOverflow[tIdx] = 1;
                    anyOverflow.store(1, std::memory_order_relaxed);
                }
                if (localVision) {
                    anyVisionTriggered.store(1, std::memory_order_relaxed);
                }
            }
        });

        int64_t totalCount = 0;
        for (int64_t c : chunkCounts) totalCount += c;
        res.replaceCount = totalCount;
        res.visionTriggered = (anyVisionTriggered.load(std::memory_order_relaxed) != 0);

        if (anyOverflow.load(std::memory_order_relaxed) == 0) {
            res.outLen = totalLen;
            res.output[totalLen] = 0;
            return res;
        }

        // Rare case: at least one micro-chunk changed length (e.g., BMP <-> surrogate pair)
        std::vector<size_t> outOffsets(static_cast<size_t>(totalChunks) + 1, 0);
        for (int t = 0; t < totalChunks; ++t) {
            size_t clen = hasOverflow[t] ? overflowChunks[t].size() : (cuts[t + 1] - cuts[t]);
            outOffsets[t + 1] = outOffsets[t] + clen;
        }
        size_t finalLen = outOffsets[totalChunks];
        std::vector<char16_t> assembled(finalLen + 1);
        char16_t* asmBase = assembled.data();

        ParallelFor(totalChunks, workers, [&](int t) {
            size_t dstOff = outOffsets[t];
            if (hasOverflow[t]) {
                if (!overflowChunks[t].empty()) {
                    std::memcpy(asmBase + dstOff, overflowChunks[t].data(), overflowChunks[t].size() * sizeof(char16_t));
                }
            } else {
                size_t srcOff = cuts[t];
                size_t clen = cuts[t + 1] - srcOff;
                if (clen > 0) {
                    std::memcpy(asmBase + dstOff, dstBase + srcOff, clen * sizeof(char16_t));
                }
            }
        });
        assembled[finalLen] = 0;
        res.output.swap(assembled);
        res.outLen = finalLen;
        return res;
    }

private:
    struct ThreadWorkspace {
        std::vector<char16_t> chunkOut;
        std::vector<char16_t> sb;
        std::vector<char16_t> fbSb;
        std::vector<char16_t> compatBuf;
        // Jieba / Viterbi buffers
        std::vector<double> routeScore;
        std::vector<int> routeNext;
        std::vector<TrieNode*> routeNode;
        std::vector<int> bpBuf;
        std::vector<int> spBuf;

        void EnsureChunkOut(size_t n) {
            if (chunkOut.size() < n) chunkOut.resize(std::max<size_t>(n + 4096, 262144));
        }
        void EnsureJieba(size_t n) {
            if (routeScore.size() < n + 1) {
                size_t sz = n + 4096;
                routeScore.resize(sz);
                routeNext.resize(sz);
                routeNode.resize(sz);
            }
        }
        void EnsureViterbi(size_t obsLen) {
            if (bpBuf.size() < obsLen * 4) {
                size_t sz = obsLen + 512;
                bpBuf.resize(sz * 4);
                spBuf.resize(sz);
            }
        }
    };

    static void SplitSpaces(const std::u16string& s, size_t start, size_t end, std::vector<std::u16string>& out) {
        out.clear();
        size_t p = start;
        while (p < end) {
            while (p < end && s[p] == u' ') ++p;
            if (p >= end) break;
            size_t wStart = p;
            while (p < end && s[p] != u' ') ++p;
            std::u16string tok = TrimUtf16(s.substr(wStart, p - wStart));
            if (!tok.empty()) out.push_back(std::move(tok));
        }
    }

    static void ParseSimpleTabLines(const std::u16string& data,
                                    const std::function<void(const std::u16string&, const std::u16string&)>& onPair,
                                    bool firstSpaceTokenOnly) {
        if (data.empty()) return;
        size_t dataLen = data.size();
        size_t pos = 0;
        while (pos < dataLen) {
            size_t lineEnd = data.find(u'\n', pos);
            if (lineEnd == std::u16string::npos) lineEnd = dataLen;
            size_t contentEnd = lineEnd;
            if (contentEnd > pos && data[contentEnd - 1] == u'\r') --contentEnd;
            size_t lineStart = pos;
            pos = (lineEnd < dataLen) ? (lineEnd + 1) : dataLen;

            size_t tStart = lineStart;
            while (tStart < contentEnd && IsWs(data[tStart])) ++tStart;
            if (tStart >= contentEnd || data[lineStart] == u'#') continue;

            size_t tabIdx = data.find(u'\t', lineStart);
            if (tabIdx == std::u16string::npos || tabIdx >= contentEnd) continue;

            size_t kStart = lineStart, kEnd = tabIdx;
            while (kStart < kEnd && IsWs(data[kStart])) ++kStart;
            while (kEnd > kStart && IsWs(data[kEnd - 1])) --kEnd;

            size_t nextTab = data.find(u'\t', tabIdx + 1);
            size_t vStart = tabIdx + 1;
            size_t vEnd = (nextTab == std::u16string::npos || nextTab >= contentEnd) ? contentEnd : nextTab;
            if (firstSpaceTokenOnly) {
                size_t sp = data.find(u' ', vStart);
                if (sp != std::u16string::npos && sp < vEnd) vEnd = sp;
            }
            while (vStart < vEnd && IsWs(data[vStart])) ++vStart;
            while (vEnd > vStart && IsWs(data[vEnd - 1])) --vEnd;

            if (kEnd > kStart && vEnd > vStart) {
                onPair(data.substr(kStart, kEnd - kStart), data.substr(vStart, vEnd - vStart));
            }
        }
    }

    static void ExtractSet(const JseeStructureExtractor& extractor, const std::u16string& name,
                           std::unordered_set<std::u16string>& out) {
        std::u16string body;
        if (!extractor.TryGetConstSetBody(name, body)) return;
        size_t p = 0, len = body.size();
        while (p < len) {
            char16_t c = body[p];
            if (c == u'"' || c == u'\'') {
                char16_t q = c;
                size_t start = ++p;
                while (p < len && body[p] != q) ++p;
                if (p > start) out.insert(body.substr(start, p - start));
                if (p < len) ++p;
            } else {
                ++p;
            }
        }
    }

    static bool ParseAsciiDouble(const char16_t* s, size_t len, double& outVal) {
        outVal = 0.0;
        if (len == 0) return false;
        size_t p = 0, end = len;
        while (p < end && (s[p] == u' ' || s[p] == u'\t')) ++p;
        while (end > p && (s[end - 1] == u' ' || s[end - 1] == u'\t')) --end;
        if (p >= end) return false;

        bool neg = false;
        if (s[p] == u'-') { neg = true; ++p; }
        else if (s[p] == u'+') { ++p; }
        if (p >= end) return false;

        int64_t intPart = 0;
        int digits = 0;
        bool hasAnyDigit = false;
        while (p < end && s[p] >= u'0' && s[p] <= u'9') {
            hasAnyDigit = true;
            if (digits < 15) intPart = intPart * 10 + (s[p] - u'0');
            else {
                // fallback to std::stod
                std::string tmp;
                tmp.reserve(end - p + 20);
                for (size_t i = 0; i < len; ++i) tmp.push_back(static_cast<char>(s[i] & 0x7F));
                try { outVal = std::stod(tmp); return true; } catch (...) { return false; }
            }
            ++digits;
            ++p;
        }
        double val = static_cast<double>(intPart);
        if (p < end && s[p] == u'.') {
            ++p;
            int64_t frac = 0;
            double scale = 1.0;
            int fDigits = 0;
            while (p < end && s[p] >= u'0' && s[p] <= u'9') {
                hasAnyDigit = true;
                if (fDigits < 15) {
                    frac = frac * 10 + (s[p] - u'0');
                    scale *= 10.0;
                    ++fDigits;
                }
                ++p;
            }
            if (fDigits > 0) val += static_cast<double>(frac) / scale;
        }
        if (!hasAnyDigit) return false;
        if (p < end) {
            if (s[p] == u'e' || s[p] == u'E') {
                std::string tmp;
                tmp.reserve(len);
                for (size_t i = 0; i < len; ++i) tmp.push_back(static_cast<char>(s[i] & 0x7F));
                try { outVal = std::stod(tmp); return true; } catch (...) { return false; }
            }
            return false;
        }
        outVal = neg ? -val : val;
        return true;
    }

    static bool ParseAsciiInt(const std::u16string& s, int& outVal) {
        std::u16string t = TrimUtf16(s);
        if (t.empty()) return false;
        size_t p = 0;
        bool neg = false;
        if (t[p] == u'-') { neg = true; ++p; }
        else if (t[p] == u'+') { ++p; }
        if (p >= t.size()) return false;
        int64_t val = 0;
        for (; p < t.size(); ++p) {
            if (t[p] < u'0' || t[p] > u'9') return false;
            val = val * 10 + (t[p] - u'0');
        }
        outVal = static_cast<int>(neg ? -val : val);
        return true;
    }

    static void ReplaceAll(std::u16string& s, const std::u16string& from, const std::u16string& to) {
        if (from.empty()) return;
        size_t pos = 0;
        while ((pos = s.find(from, pos)) != std::u16string::npos) {
            s.replace(pos, from.size(), to);
            pos += to.size();
        }
    }

    void CompileContextLogic(const JseeStructureExtractor& extractor,
                             const std::function<std::u16string(const std::u16string&)>& applyTWVariants) {
        std::u16string mVal, sn2Val, ctxBody;
        extractor.TryGetConstString(u"m", mVal);
        extractor.TryGetConstString(u"sn2", sn2Val);
        if (!sn2Val.empty()) {
            size_t p = 0, len = sn2Val.size();
            while (p < len) {
                size_t bar = sn2Val.find(u'|', p);
                if (bar == std::u16string::npos) bar = len;
                if (bar - p == 2) {
                    char16_t c0 = sn2Val[p], c1 = sn2Val[p + 1];
                    sn2Set.insert((static_cast<uint32_t>(c0) << 16) | static_cast<uint32_t>(c1));
                    sn2FirstMask1 |= 1ULL << (c0 & 63);
                    sn2FirstMask2 |= 1ULL << ((c0 >> 6) & 63);
                }
                p = (bar < len) ? (bar + 1) : len;
            }
        }
        if (!extractor.TryGetConstObjectBody(u"ContextLogicData", ctxBody)) return;

        // Parse entries:  "0xXXXX": [ "rule1", "rule2" ]  OR  "著": [ ... ]  OR  著: [ ... ]
        size_t p = 0, len = ctxBody.size();
        while (p < len) {
            while (p < len && (IsWs(ctxBody[p]) || ctxBody[p] == u',')) ++p;
            if (p >= len) break;
            if (p + 1 < len && ctxBody[p] == u'/' && ctxBody[p + 1] == u'/') {
                while (p < len && ctxBody[p] != u'\n') ++p;
                continue;
            }
            if (p + 1 < len && ctxBody[p] == u'/' && ctxBody[p + 1] == u'*') {
                p += 2;
                while (p + 1 < len && !(ctxBody[p] == u'*' && ctxBody[p + 1] == u'/')) ++p;
                if (p + 1 < len) p += 2;
                continue;
            }

            std::u16string idStr;
            if (ctxBody[p] == u'"' || ctxBody[p] == u'\'') {
                char16_t q = ctxBody[p++];
                size_t s = p;
                while (p < len && ctxBody[p] != q) ++p;
                idStr = ctxBody.substr(s, p - s);
                if (p < len) ++p;
            } else {
                size_t s = p;
                while (p < len && !IsWs(ctxBody[p]) && ctxBody[p] != u':') ++p;
                idStr = ctxBody.substr(s, p - s);
            }

            while (p < len && IsWs(ctxBody[p])) ++p;
            if (p >= len || ctxBody[p] != u':') { ++p; continue; }
            ++p;
            while (p < len && IsWs(ctxBody[p])) ++p;
            if (p >= len || ctxBody[p] != u'[') continue;
            ++p;

            char16_t anchorChar = 0;
            if (idStr.size() > 2 && idStr[0] == u'0' && (idStr[1] == u'x' || idStr[1] == u'X')) {
                uint32_t hexv = 0;
                for (size_t hi = 2; hi < idStr.size(); ++hi) {
                    char16_t hc = idStr[hi];
                    hexv <<= 4;
                    if (hc >= u'0' && hc <= u'9') hexv |= static_cast<uint32_t>(hc - u'0');
                    else if (hc >= u'A' && hc <= u'F') hexv |= static_cast<uint32_t>(hc - u'A' + 10);
                    else if (hc >= u'a' && hc <= u'f') hexv |= static_cast<uint32_t>(hc - u'a' + 10);
                }
                anchorChar = static_cast<char16_t>(hexv);
            } else if (!idStr.empty()) {
                anchorChar = idStr[0];
            }

            std::vector<ContextRule> orderedRules;
            while (p < len && ctxBody[p] != u']') {
                if (p + 1 < len && ctxBody[p] == u'/' && ctxBody[p + 1] == u'/') {
                    while (p < len && ctxBody[p] != u'\n') ++p;
                    continue;
                }
                if (ctxBody[p] == u'"' || ctxBody[p] == u'\'') {
                    char16_t q = ctxBody[p++];
                    size_t rs = p;
                    while (p < len && ctxBody[p] != q) ++p;
                    std::u16string line = TrimUtf16(ctxBody.substr(rs, p - rs));
                    if (p < len) ++p;

                    size_t arrow = line.find(u"=>");
                    if (arrow == std::u16string::npos) continue;
                    std::u16string condPart = TrimUtf16(line.substr(0, arrow));
                    std::u16string targetPart = TrimUtf16(line.substr(arrow + 2));

                    ContextRule rule;
                    rule.target = applyTWVariants(targetPart);
                    if (condPart.size() >= 7 && condPart.compare(0, 7, u"default") == 0) {
                        orderedRules.push_back(std::move(rule));
                        continue;
                    }

                    std::vector<std::u16string> tokens;
                    SplitSpaces(condPart, 0, condPart.size(), tokens);
                    for (auto& temp : tokens) {
                        ContextCondition cond;
                        if (!temp.empty() && temp[0] == u'!') {
                            cond.isExclude = true;
                            temp.erase(temp.begin());
                        }
                        size_t colon = temp.find(u':');
                        if (colon == std::u16string::npos) continue;
                        std::u16string offStr = TrimUtf16(temp.substr(0, colon));
                        cond.charSet = TrimUtf16(temp.substr(colon + 1));
                        ParseAsciiInt(offStr, cond.offset);
                        if (cond.charSet == u"@sn2") {
                            cond.isSn2 = true;
                        } else {
                            ReplaceAll(cond.charSet, u"@m", mVal);
                            ReplaceAll(cond.charSet, u"@s", u" \r\n");
                        }
                        cond.Compile();
                        rule.conds.push_back(std::move(cond));
                    }

                    if (rule.conds.size() > 1) {
                        std::sort(rule.conds.begin(), rule.conds.end(), [](const ContextCondition& a, const ContextCondition& b) {
                            if (a.isExclude != b.isExclude) return !a.isExclude;
                            size_t la = a.isSn2 ? 100 : a.charSet.size();
                            size_t lb = b.isSn2 ? 100 : b.charSet.size();
                            return la < lb;
                        });
                    }
                    orderedRules.push_back(std::move(rule));
                } else {
                    ++p;
                }
            }
            if (p < len && ctxBody[p] == u']') ++p;

            if (!orderedRules.empty() && anchorChar != 0) {
                contextRules[anchorChar] = std::move(orderedRules);
                hasContextLogic[anchorChar] = 1;
                hasCompiledContextLogic = true;
            }
        }
    }

    void LoadPhraseLogic(const JseeStructureExtractor& extractor,
                         const std::function<std::u16string(const std::u16string&)>& applyTWVariants) {
        const std::u16string barriers = u"。.，,！!？?；;…\n\r";
        for (char16_t b : barriers) isBarrierSymbol[b] = 1;

        std::u16string body;
        if (!extractor.TryGetConstObjectBody(u"PhraseLogic", body)) return;

        size_t p = 0, len = body.size();
        while (p < len) {
            while (p < len && (IsWs(body[p]) || body[p] == u',')) ++p;
            if (p >= len) break;
            if (p + 1 < len && body[p] == u'/' && body[p + 1] == u'/') {
                while (p < len && body[p] != u'\n') ++p;
                continue;
            }
            if (p + 1 < len && body[p] == u'/' && body[p + 1] == u'*') {
                p += 2;
                while (p + 1 < len && !(body[p] == u'*' && body[p + 1] == u'/')) ++p;
                if (p + 1 < len) p += 2;
                continue;
            }
            if (body[p] != u'"') { ++p; continue; }
            size_t ks = ++p;
            while (p < len && body[p] != u'"') ++p;
            std::u16string k = body.substr(ks, p - ks);
            if (p < len) ++p;

            while (p < len && IsWs(body[p])) ++p;
            if (p >= len || body[p] != u':') continue;
            ++p;
            while (p < len && IsWs(body[p])) ++p;
            if (p >= len || body[p] != u'"') continue;
            size_t vs = ++p;
            while (p < len && body[p] != u'"') ++p;
            std::u16string v = body.substr(vs, p - vs);
            if (p < len) ++p;

            for (char16_t& ch : v) if (ch == u'\t') ch = u' ';

            PhraseRule rule;
            rule.key = k;
            rule.windowSize = 6;
            rule.punctMode = 1;
            rule.lenThreshold = 4;

            // Parse optional trailing {w, p[, t]}
            size_t lb = v.rfind(u'{');
            size_t rb = (lb != std::u16string::npos) ? v.find(u'}', lb) : std::u16string::npos;
            if (lb != std::u16string::npos && rb != std::u16string::npos) {
                std::u16string inside = v.substr(lb + 1, rb - lb - 1);
                std::vector<int> nums;
                size_t ip = 0;
                while (ip < inside.size()) {
                    size_t cm = inside.find(u',', ip);
                    if (cm == std::u16string::npos) cm = inside.size();
                    int nv = 0;
                    if (ParseAsciiInt(inside.substr(ip, cm - ip), nv)) nums.push_back(nv);
                    ip = (cm < inside.size()) ? (cm + 1) : inside.size();
                }
                if (nums.size() >= 2 && nums[0] >= 1 && nums[0] <= 9 && (nums[1] == 0 || nums[1] == 1)) {
                    rule.windowSize = nums[0];
                    rule.punctMode = nums[1];
                    if (nums.size() >= 3 && nums[2] >= 4 && nums[2] <= 9) rule.lenThreshold = nums[2];
                    v = TrimUtf16(v.substr(0, lb));
                }
            }

            // Parse: "note target [leftTags] [rightTags]" (preserve empty [] blocks!)
            size_t b1Open = v.find(u'[');
            std::u16string headPart = (b1Open == std::u16string::npos) ? v : v.substr(0, b1Open);
            std::vector<std::u16string> headToks;
            SplitSpaces(headPart, 0, headPart.size(), headToks);
            std::u16string rawTarget = (headToks.size() > 1) ? headToks[1] : (headToks.empty() ? u"" : headToks[0]);
            rule.target = rawTarget.empty() ? rawTarget : applyTWVariants(rawTarget);

            auto parseTagBlock = [](const std::u16string& block,
                                    std::vector<std::u16string>& atInc, std::vector<std::u16string>& ctInc,
                                    std::vector<std::u16string>& atExc, std::vector<std::u16string>& ctExc) {
                size_t tp = 0, tlen = block.size();
                while (tp < tlen) {
                    size_t bar = block.find(u'|', tp);
                    if (bar == std::u16string::npos) bar = tlen;
                    std::u16string tag = block.substr(tp, bar - tp);
                    if (!tag.empty()) {
                        bool isEx = (tag[0] == u'!');
                        if (isEx) tag.erase(tag.begin());
                        if (!tag.empty()) {
                            bool isAt = (tag[0] == u'@');
                            if (isAt) tag.erase(tag.begin());
                            if (isEx) {
                                if (isAt) atExc.push_back(std::move(tag));
                                else ctExc.push_back(std::move(tag));
                            } else {
                                if (isAt) atInc.push_back(std::move(tag));
                                else ctInc.push_back(std::move(tag));
                            }
                        }
                    }
                    tp = (bar < tlen) ? (bar + 1) : tlen;
                }
            };

            if (b1Open != std::u16string::npos) {
                size_t b1Close = v.find(u']', b1Open + 1);
                if (b1Close != std::u16string::npos) {
                    parseTagBlock(v.substr(b1Open + 1, b1Close - b1Open - 1),
                                  rule.leftAtInc, rule.leftContainsInc, rule.leftAtExc, rule.leftContainsExc);
                    size_t b2Open = v.find(u'[', b1Close + 1);
                    if (b2Open != std::u16string::npos) {
                        size_t b2Close = v.find(u']', b2Open + 1);
                        if (b2Close != std::u16string::npos) {
                            parseTagBlock(v.substr(b2Open + 1, b2Close - b2Open - 1),
                                          rule.rightAtInc, rule.rightContainsInc, rule.rightAtExc, rule.rightContainsExc);
                        }
                    }
                }
            }

            rule.includeRuleCount = static_cast<int>(rule.leftAtInc.size() + rule.leftContainsInc.size() +
                                                     rule.rightAtInc.size() + rule.rightContainsInc.size());

            if (!k.empty()) {
                char16_t fc = k[0];
                if (!hasPhraseLogicStart[fc]) {
                    hasPhraseLogicStart[fc] = 1;
                    maxPhraseThreshold[fc] = 4;
                }
                if (rule.lenThreshold > maxPhraseThreshold[fc]) maxPhraseThreshold[fc] = rule.lenThreshold;
                phraseRules[fc].push_back(std::move(rule));
            }
        }
    }

    void AddWord(TrieArena& arena, const std::u16string& key, const std::u16string* val, double logFreq, uint8_t flag) {
        if (key.empty()) return;
        char16_t fc = key[0];
        if (!rootNodes[fc]) rootNodes[fc] = arena.AllocNode();
        TrieNode* cur = rootNodes[fc];
        for (size_t i = 1; i < key.size(); ++i) {
            char16_t ch = key[i];
            cur->fastMask1 |= 1ULL << (ch & 63);
            cur->fastMask2 |= 1ULL << ((ch >> 6) & 63);
            cur = arena.GetOrAddChild(cur, ch);
        }
        if (val) {
            valueStorage.push_back(*val);
            const std::u16string& stored = valueStorage.back();
            cur->valuePtr = stored.data();
            cur->valueLen = static_cast<uint16_t>(stored.size());
        }
        if (logFreq != -18.0) cur->logFreq = logFreq;
        cur->flags |= flag;
    }

    void LoadJiebaStripe(TrieArena& arena, const std::u16string& data, double logTotal, int workerId, int workerCount) {
        std::unordered_map<int, double> logCache;
        logCache.reserve(4096);
        size_t dataLen = data.size();
        size_t lineStart = 0;

        while (lineStart < dataLen) {
            size_t lineEnd = data.find(u'\n', lineStart);
            if (lineEnd == std::u16string::npos) lineEnd = dataLen;
            size_t contentEnd = lineEnd;
            if (contentEnd > lineStart && data[contentEnd - 1] == u'\r') --contentEnd;

            if (contentEnd > lineStart) {
                char16_t firstChar = data[lineStart];
                if (firstChar != u'#' && (workerCount <= 1 || (((firstChar >> 4) % workerCount) == workerId))) {
                    size_t sp1 = data.find(u' ', lineStart);
                    if (sp1 != std::u16string::npos && sp1 > lineStart && sp1 < contentEnd) {
                        size_t freqStart = sp1 + 1;
                        size_t sp2 = data.find(u' ', freqStart);
                        size_t freqEnd = (sp2 == std::u16string::npos || sp2 >= contentEnd) ? contentEnd : sp2;
                        double logFreq = 0.0;
                        if (TryGetJiebaLogFreq(data.data() + freqStart, freqEnd - freqStart, logTotal, logCache, logFreq)) {
                            if (!rootNodes[firstChar]) rootNodes[firstChar] = arena.AllocNode();
                            TrieNode* cur = rootNodes[firstChar];
                            for (size_t i = lineStart + 1; i < sp1; ++i) {
                                char16_t ch = data[i];
                                cur->fastMask1 |= 1ULL << (ch & 63);
                                cur->fastMask2 |= 1ULL << ((ch >> 6) & 63);
                                cur = arena.GetOrAddChild(cur, ch);
                            }
                            cur->logFreq = logFreq;
                        }
                    }
                }
            }
            lineStart = (lineEnd < dataLen) ? (lineEnd + 1) : dataLen;
        }
    }

    static bool TryGetJiebaLogFreq(const char16_t* s, size_t len, double logTotal,
                                   std::unordered_map<int, double>& cache, double& outLogFreq) {
        if (len == 0) return false;
        int64_t val = 0;
        bool isInt = true;
        for (size_t i = 0; i < len; ++i) {
            if (s[i] < u'0' || s[i] > u'9') { isInt = false; break; }
            val = val * 10 + (s[i] - u'0');
            if (val > 2000000000LL) { isInt = false; break; }
        }
        if (isInt && val > 0) {
            int iv = static_cast<int>(val);
            auto it = cache.find(iv);
            if (it != cache.end()) { outLogFreq = it->second; return true; }
            outLogFreq = std::log(static_cast<double>(iv)) - logTotal;
            cache.emplace(iv, outLogFreq);
            return true;
        }
        double freq = 0.0;
        if (!ParseAsciiDouble(s, len, freq) || freq <= 0.0) return false;
        outLogFreq = std::log(freq) - logTotal;
        return true;
    }

    void LoadUserDict(TrieArena& arena, const std::u16string& data, double logTotal) {
        std::unordered_map<int, double> cache;
        size_t pos = 0, len = data.size();
        while (pos < len) {
            size_t nl = data.find(u'\n', pos);
            if (nl == std::u16string::npos) nl = len;
            size_t ce = nl;
            if (ce > pos && data[ce - 1] == u'\r') --ce;
            std::u16string line = data.substr(pos, ce - pos);
            pos = (nl < len) ? (nl + 1) : len;

            std::u16string trimmed = TrimUtf16(line);
            if (trimmed.empty() || trimmed[0] == u'#') continue;
            size_t sp1 = line.find(u' ');
            std::u16string word = (sp1 == std::u16string::npos) ? line : line.substr(0, sp1);
            if (word.empty()) continue;
            double freq = 5000.0;
            if (sp1 != std::u16string::npos) {
                size_t fs = sp1 + 1;
                size_t sp2 = line.find(u' ', fs);
                size_t fe = (sp2 == std::u16string::npos) ? line.size() : sp2;
                double parsed = 0.0;
                if (ParseAsciiDouble(line.data() + fs, fe - fs, parsed) && parsed > 0.0) freq = parsed;
            }
            double lf = std::log(freq) - logTotal;
            AddWord(arena, word, nullptr, lf, 0);
        }
    }

    static std::unique_ptr<HmmModel> ParseHmmModel(const std::u16string& data) {
        if (data.empty()) return nullptr;
        std::unique_ptr<HmmModel> hmm(new HmmModel());
        std::vector<std::pair<size_t, size_t>> lines;
        lines.reserve(64);
        size_t pos = 0, len = data.size();
        while (pos <= len) {
            size_t nl = data.find(u'\n', pos);
            size_t end = (nl == std::u16string::npos) ? len : nl;
            size_t ce = end;
            if (ce > pos && data[ce - 1] == u'\r') --ce;
            lines.emplace_back(pos, ce);
            if (nl == std::u16string::npos) break;
            pos = nl + 1;
        }
        static const int fileStateToInternal[4] = { 0, 2, 1, 3 }; // B,E,M,S -> B=0,M=1,E=2,S=3
        static const char16_t fileStates[4] = { u'B', u'E', u'M', u'S' };
        size_t lc = lines.size();

        for (size_t i = 0; i < lc; ++i) {
            size_t ls = lines[i].first, le = lines[i].second;
            while (ls < le && IsWs(data[ls])) ++ls;
            while (le > ls && IsWs(data[le - 1])) --le;
            size_t tLen = le - ls;
            if (tLen == 0) continue;

            if (tLen == 11 && data.compare(ls, 11, u"#prob_start") == 0 && i + 1 < lc) {
                std::vector<std::u16string> vals;
                SplitSpaces(data, lines[i + 1].first, lines[i + 1].second, vals);
                for (size_t j = 0; j < 4 && j < vals.size(); ++j) {
                    double v = 0;
                    if (ParseAsciiDouble(vals[j].data(), vals[j].size(), v)) hmm->SetStart(fileStateToInternal[j], v);
                }
            } else if (tLen == 22 && data.compare(ls, 22, u"#prob_trans 4x4 matrix") == 0) {
                for (size_t j = 0; j < 4 && i + 1 + j < lc; ++j) {
                    std::vector<std::u16string> row;
                    SplitSpaces(data, lines[i + 1 + j].first, lines[i + 1 + j].second, row);
                    for (size_t k = 0; k < 4 && k < row.size(); ++k) {
                        double v = 0;
                        if (ParseAsciiDouble(row[k].data(), row[k].size(), v)) hmm->SetTrans(fileStateToInternal[j], fileStateToInternal[k], v);
                    }
                }
            } else if (tLen == 18 && data.compare(ls, 18, u"#prob_emit 4 lines") == 0) {
                for (int j = 0; j < 4; ++j) {
                    char16_t sc = fileStates[j];
                    double* emitArr = hmm->GetEmit(fileStateToInternal[j]);
                    size_t foundIdx = std::u16string::npos;
                    for (size_t k = i; k < lc; ++k) {
                        size_t ks = lines[k].first, ke = lines[k].second;
                        while (ks < ke && IsWs(data[ks])) ++ks;
                        while (ke > ks && IsWs(data[ke - 1])) --ke;
                        if (ke - ks == 2 && data[ks] == u'#' && data[ks + 1] == sc) { foundIdx = k; break; }
                    }
                    if (foundIdx != std::u16string::npos && foundIdx + 1 < lc) {
                        size_t p = lines[foundIdx + 1].first;
                        size_t rowEnd = lines[foundIdx + 1].second;
                        while (p < rowEnd) {
                            size_t comma = data.find(u',', p);
                            size_t pairEnd = (comma == std::u16string::npos || comma >= rowEnd) ? rowEnd : comma;
                            size_t colon = data.find(u':', p);
                            if (colon != std::u16string::npos && colon > p && colon + 1 < pairEnd) {
                                size_t colon2 = data.find(u':', colon + 1);
                                if (colon2 == std::u16string::npos || colon2 >= pairEnd) {
                                    double v = 0;
                                    if (ParseAsciiDouble(data.data() + colon + 1, pairEnd - (colon + 1), v)) {
                                        emitArr[data[p]] = v;
                                    }
                                }
                            }
                            if (comma == std::u16string::npos || comma >= rowEnd) break;
                            p = comma + 1;
                        }
                    }
                }
            }
        }
        return hmm;
    }

    static void PrepareNodeScoreRec(TrieNode* node, int wordLen, double rootPenalty) {
        double wf = node->logFreq;
        if (wf != -18.0 || node->HasValue()) node->flags |= NODE_FLAG_VALID_WORD;

        double dictBonus = 0.0;
        if (wordLen > 1 && node->HasValue()) {
            if (wordLen >= 4) dictBonus = 17.0;
            else if (wordLen == 3) dictBonus = 7.0;
            else dictBonus = 3.0;
        }
        double freqBonus = 0.0;
        if (wordLen > 1 && wf != -18.0) {
            if (wf > -9.2) freqBonus = 11.0;
            else if (wf > -9.9) freqBonus = 9.0;
            else if (wf > -10.3) freqBonus = 7.0;
            else if (wf > -11.0) freqBonus = 5.0;
            else if (wf > -13.3) freqBonus = 3.5;
            else if (wf > -15.5) freqBonus = 2.0;
            else if (wf > -16.5) freqBonus = 0.5;
            else freqBonus = 0.1;
            if (wordLen >= 4) freqBonus += 9.0;
            else if (wordLen == 3) freqBonus += 3.0;
        }
        double extra = 0.0;
        if (wordLen > 1) {
            if (node->IsVisionAnchor()) extra += (wordLen == 2) ? -2.5 : -0.5;
            if (node->IsContextAnchor()) extra += -0.5;
            if (node->IsVisionVocab()) extra += 15.0;
        } else {
            extra = rootPenalty;
        }
        node->jiebaBaseScore = wf + dictBonus + freqBonus + extra;

        if (node->tableMask != 0) {
            for (uint32_t i = 0; i <= node->tableMask; ++i) {
                if (node->children[i].node) PrepareNodeScoreRec(node->children[i].node, wordLen + 1, 0.0);
            }
        } else if (node->smallCount == 1) {
            PrepareNodeScoreRec(node->singleNode, wordLen + 1, 0.0);
        } else if (node->smallCount > 1) {
            for (uint8_t i = 0; i < node->smallCount; ++i) {
                PrepareNodeScoreRec(node->children[i].node, wordLen + 1, 0.0);
            }
        }
    }

    void PrecomputeJiebaScores() {
        static const std::u16string kOneToManyS2T = u"㐹万丑个丰了于云亘仆仇仑价仿伙余佛佣俊修借僵克党具冢冬冲凄准凌几凶出划别刮制勋千升卜占卤卷厂历厘参发只台叶叹吁吃合吊同后向吣呆周咨咸咽哄哗唇啮喂噪回团困坐坛坝坯埙堤复夫夸夹奸姜娘娴宁它家尝尸尽局岩岳巨布帘席干并幸广庵弥弦当录彩征径御志念恤恶愈愿戚扇才扎托扣折抵拐拿挂挨挽捆捍据搜摆斗斤斫旋昆暗曲札术朱朴杆杠杯杰松板极果枪柜栗核梁棱檗欲毁汇沈沾泛注浚涂涌淀游溪滟漓澄炼烟焰熏狸玩琅璇症皂矩确硷私秋种穗筑筱签糊系累纤绱绷耇胄背胜胡脏腊腌膻致舍艳芸苏苔苹范荐荡荫药获蒙蔑藤虫蚝蜡蝎表袅裥证谥谷豆象赝赞跖辟迹适郁酸采里鉴针钟钥钫钻铲链锄锫镋镎镢镰闲雕面须饥鹇洒虱湿袜";
        static const std::u16string kOneToManyT2S = u"么乾仝俱像儘剋劃劄勣叚吒哩喆噁噹坏堃夥崙廬彷徵戰扞擣於昇椀椏氾沈淼澂瀋瀰牴犇甦甯畫瞭礆祇祕筦箚絜綵線耑脩菉蒐薹藉蘋衹袷襬覆託訢諫諮譾讎谿貲買迺逕邨釐鉅鍊鍾鏇鑪钁開閒阪陞靦韝頫願颺餘餬餱餵驄鵰麪麴麵麼麽齧龢";
        std::vector<uint8_t> isOneToMany(65536, 0);
        const std::u16string& lst = (cfg.mode == "S2T" || cfg.mode == "S2TE") ? kOneToManyS2T : kOneToManyT2S;
        for (char16_t c : lst) isOneToMany[c] = 1;

        ParallelFor(256, cfg.threadCount, [&](int block) {
            int rStart = block << 8;
            int rEnd = rStart + 256;
            for (int ri = rStart; ri < rEnd; ++ri) {
                if (rootNodes[ri]) {
                    PrepareNodeScoreRec(rootNodes[ri], 1, isOneToMany[ri] ? -7.0 : 0.0);
                }
            }
        });
    }

    // ------------------------------------------------------------------------
    // Runtime Matchers: Compat, ContextLogic, PhraseLogic, Viterbi
    // ------------------------------------------------------------------------

    static bool TryResolveCompatChunk(const char16_t* inputBuf, size_t startOffset, size_t endOffset,
                                      size_t firstDetectPos, std::vector<char16_t>& outBuf, int64_t& compatCount) {
        const CompatTables& ct = CompatTables::Instance();
        compatCount = 0;
        bool anyActual = false;
        size_t k = firstDetectPos;
        while (k < endOffset) {
            char16_t ch = inputBuf[k];
            if (ch >= 0xF900 && ch <= 0xFAFF) {
                if (ct.GetReplacement(ch) != 0) { anyActual = true; break; }
                ++k;
            } else if (ch >= 0xD840 && ch <= 0xD87F && k + 1 < endOffset) {
                char16_t lo = inputBuf[k + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    uint32_t cp = 0x10000 + (((static_cast<uint32_t>(ch) - 0xD800) << 10) | (static_cast<uint32_t>(lo) - 0xDC00));
                    if (ct.GetReplacement(cp) != 0) { anyActual = true; break; }
                    k += 2;
                } else {
                    ++k;
                }
            } else {
                ++k;
            }
        }
        if (!anyActual) return false;

        outBuf.clear();
        outBuf.reserve(endOffset - startOffset + 16);
        k = startOffset;
        while (k < endOffset) {
            char16_t ch = inputBuf[k];
            uint32_t cp = ch;
            size_t step = 1;
            if (k + 1 < endOffset && ch >= 0xD800 && ch <= 0xDBFF) {
                char16_t lo = inputBuf[k + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + (((static_cast<uint32_t>(ch) - 0xD800) << 10) | (static_cast<uint32_t>(lo) - 0xDC00));
                    step = 2;
                }
            }
            uint32_t rep = ct.GetReplacement(cp);
            if (rep != 0) {
                if (rep <= 0xFFFF) {
                    outBuf.push_back(static_cast<char16_t>(rep));
                } else {
                    uint32_t v = rep - 0x10000;
                    outBuf.push_back(static_cast<char16_t>(0xD800 | (v >> 10)));
                    outBuf.push_back(static_cast<char16_t>(0xDC00 | (v & 0x3FF)));
                }
                ++compatCount;
            } else {
                outBuf.push_back(ch);
                if (step == 2) outBuf.push_back(inputBuf[k + 1]);
            }
            k += step;
        }
        return true;
    }

    const std::u16string* EvaluateContextLogic(char16_t anchorChar, size_t idx, const char16_t* text, size_t textLen) const {
        const auto& rules = contextRules[anchorChar];
        for (const auto& rule : rules) {
            bool isMatch = true;
            for (const auto& cond : rule.conds) {
                int64_t targetIdx = static_cast<int64_t>(idx) + cond.offset;
                if (cond.isSn2) {
                    bool exists = false;
                    if (targetIdx >= 0 && static_cast<size_t>(targetIdx + 1) < textLen) {
                        char16_t c0 = text[targetIdx];
                        if ((sn2FirstMask1 & (1ULL << (c0 & 63))) != 0 &&
                            (sn2FirstMask2 & (1ULL << ((c0 >> 6) & 63))) != 0) {
                            uint32_t key = (static_cast<uint32_t>(c0) << 16) | static_cast<uint32_t>(text[targetIdx + 1]);
                            if (sn2Set.find(key) != sn2Set.end()) exists = true;
                        }
                    }
                    if (cond.isExclude ? exists : !exists) { isMatch = false; break; }
                } else {
                    char16_t testChar = (targetIdx >= 0 && static_cast<size_t>(targetIdx) < textLen) ? text[targetIdx] : u' ';
                    bool charExists = false;
                    if (cond.isSingleChar) {
                        charExists = (testChar == cond.singleChar);
                    } else if ((cond.mask1 & (1ULL << (testChar & 63))) != 0 &&
                               (cond.mask2 & (1ULL << ((testChar >> 6) & 63))) != 0) {
                        if (!cond.hashTable.empty()) {
                            uint32_t needle = static_cast<uint32_t>(testChar) + 1;
                            uint32_t slot = (static_cast<uint32_t>(testChar) ^ (static_cast<uint32_t>(testChar) >> 6)) & cond.hashMask;
                            while (true) {
                                uint32_t entry = cond.hashTable[slot];
                                if (entry == 0) break;
                                if (entry == needle) { charExists = true; break; }
                                slot = (slot + 1) & cond.hashMask;
                            }
                        } else {
                            for (char16_t c : cond.charSet) {
                                if (c == testChar) { charExists = true; break; }
                            }
                        }
                    }
                    if (cond.isExclude ? charExists : !charExists) { isMatch = false; break; }
                }
            }
            if (isMatch) return &rule.target;
        }
        return nullptr;
    }

    static bool IsExactMatchAt(const char16_t* input, size_t inputLen, int64_t start, const std::u16string& target) {
        size_t tLen = target.size();
        if (start < 0 || static_cast<size_t>(start) + tLen > inputLen) return false;
        return std::memcmp(input + start, target.data(), tLen * sizeof(char16_t)) == 0;
    }

    static bool HasLeftAt(const char16_t* input, size_t inputLen, size_t absIdx, const std::vector<std::u16string>& tags) {
        for (const auto& t : tags) {
            if (IsExactMatchAt(input, inputLen, static_cast<int64_t>(absIdx) - static_cast<int64_t>(t.size()), t)) return true;
        }
        return false;
    }

    static bool HasRightAt(const char16_t* input, size_t inputLen, size_t rightStart, const std::vector<std::u16string>& tags) {
        for (const auto& t : tags) {
            if (IsExactMatchAt(input, inputLen, static_cast<int64_t>(rightStart), t)) return true;
        }
        return false;
    }

    static bool HasContains(const char16_t* src, size_t viewStart, size_t viewLen, const std::vector<std::u16string>& tags) {
        if (tags.empty() || viewLen == 0) return false;
        for (const auto& target : tags) {
            size_t tLen = target.size();
            if (tLen == 0) return true;
            if (tLen > viewLen) continue;
            char16_t first = target[0];
            size_t limit = viewStart + viewLen - tLen;
            for (size_t p = viewStart; p <= limit; ++p) {
                if (src[p] == first) {
                    if (tLen == 1 || std::memcmp(src + p + 1, target.data() + 1, (tLen - 1) * sizeof(char16_t)) == 0) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    bool TryApplyPhraseLogic(size_t i, size_t start, size_t len, const char16_t* input, size_t inputLen,
                             int64_t& localReplaceCount, const std::u16string*& matchedTarget, size_t& matchLen) const {
        char16_t fc = input[start + i];
        const auto& rules = phraseRules[fc];
        if (rules.empty()) return false;

        size_t absIdx = start + i;
        const PhraseRule* best = nullptr;
        size_t maxKLen = 0;
        for (const auto& rule : rules) {
            size_t kLen = rule.key.size();
            if (kLen > maxKLen && i + kLen <= len) {
                if (std::memcmp(input + absIdx, rule.key.data(), kLen * sizeof(char16_t)) == 0) {
                    maxKLen = kLen;
                    best = &rule;
                }
            }
        }
        if (!best) return false;

        size_t winSize = static_cast<size_t>(best->windowSize);
        bool barrierActive = (best->punctMode == 0);

        size_t leftStart = absIdx;
        size_t scanLeft = 0;
        while (leftStart > 0 && scanLeft < winSize) {
            if (barrierActive && isBarrierSymbol[input[leftStart - 1]]) break;
            --leftStart;
            ++scanLeft;
        }
        size_t leftLen = absIdx - leftStart;

        size_t rightStart = absIdx + maxKLen;
        size_t rightEndLimit = std::min(start + len, rightStart + winSize);
        size_t rightScanEnd = rightStart;
        while (rightScanEnd < rightEndLimit) {
            if (barrierActive && isBarrierSymbol[input[rightScanEnd]]) break;
            ++rightScanEnd;
        }
        size_t rightLen = rightScanEnd - rightStart;

        if (HasLeftAt(input, inputLen, absIdx, best->leftAtExc) ||
            HasContains(input, leftStart, leftLen, best->leftContainsExc) ||
            HasRightAt(input, inputLen, rightStart, best->rightAtExc) ||
            HasContains(input, rightStart, rightLen, best->rightContainsExc)) {
            return false;
        }

        bool triggered =
            HasLeftAt(input, inputLen, absIdx, best->leftAtInc) ||
            HasContains(input, leftStart, leftLen, best->leftContainsInc) ||
            HasRightAt(input, inputLen, rightStart, best->rightAtInc) ||
            HasContains(input, rightStart, rightLen, best->rightContainsInc);

        if (best->includeRuleCount == 0 || triggered) {
            ++localReplaceCount;
            matchedTarget = &best->target;
            matchLen = maxKLen;
            return true;
        }
        return false;
    }

    static void RunViterbi(const HmmModel* hmmPtr, ThreadWorkspace& ws, const char16_t* localInput,
                           size_t start, size_t startPtr, size_t obsLen) {
        int* routeNext = ws.routeNext.data();
        TrieNode** routeNode = ws.routeNode.data();
        if (!hmmPtr || obsLen == 0) {
            routeNext[startPtr] = static_cast<int>(startPtr + obsLen);
            routeNode[startPtr] = nullptr;
            return;
        }
        ws.EnsureViterbi(obsLen);
        int* bp = ws.bpBuf.data();
        int* sp = ws.spBuf.data();

        const double* emitB = hmmPtr->emitB.data();
        const double* emitM = hmmPtr->emitM.data();
        const double* emitE = hmmPtr->emitE.data();
        const double* emitS = hmmPtr->emitS.data();

        const double t00 = hmmPtr->t00, t01 = hmmPtr->t01, t02 = hmmPtr->t02, t03 = hmmPtr->t03;
        const double t10 = hmmPtr->t10, t11 = hmmPtr->t11, t12 = hmmPtr->t12, t13 = hmmPtr->t13;
        const double t20 = hmmPtr->t20, t21 = hmmPtr->t21, t22 = hmmPtr->t22, t23 = hmmPtr->t23;
        const double t30 = hmmPtr->t30, t31 = hmmPtr->t31, t32 = hmmPtr->t32, t33 = hmmPtr->t33;

        const char16_t* obs = localInput + start + startPtr;
        char16_t fc = obs[0];
        double v0 = hmmPtr->start0 + emitB[fc];
        double v1 = hmmPtr->start1 + emitM[fc];
        double v2 = hmmPtr->start2 + emitE[fc];
        double v3 = hmmPtr->start3 + emitS[fc];

        for (size_t t = 1; t < obsLen; ++t) {
            char16_t cc = obs[t];
            size_t bIdx = t * 4;

            double e0 = emitB[cc];
            double m0 = v0 + t00 + e0; int b0 = 0;
            double p = v1 + t10 + e0; if (p > m0) { m0 = p; b0 = 1; }
            p = v2 + t20 + e0; if (p > m0) { m0 = p; b0 = 2; }
            p = v3 + t30 + e0; if (p > m0) { m0 = p; b0 = 3; }
            bp[bIdx] = b0;

            double e1 = emitM[cc];
            double m1 = v0 + t01 + e1; int b1 = 0;
            p = v1 + t11 + e1; if (p > m1) { m1 = p; b1 = 1; }
            p = v2 + t21 + e1; if (p > m1) { m1 = p; b1 = 2; }
            p = v3 + t31 + e1; if (p > m1) { m1 = p; b1 = 3; }
            bp[bIdx + 1] = b1;

            double e2 = emitE[cc];
            double m2 = v0 + t02 + e2; int b2 = 0;
            p = v1 + t12 + e2; if (p > m2) { m2 = p; b2 = 1; }
            p = v2 + t22 + e2; if (p > m2) { m2 = p; b2 = 2; }
            p = v3 + t32 + e2; if (p > m2) { m2 = p; b2 = 3; }
            bp[bIdx + 2] = b2;

            double e3 = emitS[cc];
            double m3 = v0 + t03 + e3; int b3 = 0;
            p = v1 + t13 + e3; if (p > m3) { m3 = p; b3 = 1; }
            p = v2 + t23 + e3; if (p > m3) { m3 = p; b3 = 2; }
            p = v3 + t33 + e3; if (p > m3) { m3 = p; b3 = 3; }
            bp[bIdx + 3] = b3;

            v0 = m0; v1 = m1; v2 = m2; v3 = m3;
        }

        sp[obsLen - 1] = (v2 >= v3) ? 2 : 3;
        for (size_t t = obsLen - 1; t-- > 0;) {
            sp[t] = bp[(t + 1) * 4 + sp[t + 1]];
        }

        size_t begin = 0;
        for (size_t k = 0; k < obsLen; ++k) {
            int s = sp[k];
            if (s == 2 || s == 3) {
                size_t hwLen = k - begin + 1;
                routeNext[startPtr + begin] = static_cast<int>(startPtr + begin + hwLen);
                routeNode[startPtr + begin] = nullptr;
                begin = k + 1;
            }
        }
        if (begin < obsLen) {
            routeNext[startPtr + begin] = static_cast<int>(startPtr + obsLen);
            routeNode[startPtr + begin] = nullptr;
        }
    }

    // ------------------------------------------------------------------------
    // FMM Micro-Chunk Engine (L2 fastTable + L1 Compact Mask + Zero-Copy Write)
    // ------------------------------------------------------------------------
    void ConvertFmmChunk(const char16_t* inputBuf, size_t totalLen, size_t startOffset, size_t rawLen,
                         char16_t* directDst, ThreadWorkspace& ws,
                         std::vector<char16_t>& overflowOut, bool& useOverflow,
                         int64_t& localReplaceCount, bool& localVisionTriggered) const {
        ws.EnsureChunkOut(rawLen);
        char16_t* chunkOut = ws.chunkOut.data();
        const char16_t* localInput = inputBuf;
        size_t localTotalLen = totalLen;
        size_t start = startOffset;
        size_t len = rawLen;
        localReplaceCount = 0;
        useOverflow = false;
        ws.sb.clear();

        const int32_t* activeTable = fastTable.data();
        const int32_t* tableNoCompat = fastTableNoCompat.data();
        const uint64_t* nextM1 = compactNextMask1.data();
        const uint64_t* nextM2 = compactNextMask2.data();
        TrieNode* const* roots = rootNodes.data();

        auto appendSb = [&](const char16_t* ptr, size_t n) {
            if (n > 0) ws.sb.insert(ws.sb.end(), ptr, ptr + n);
        };

        size_t i = 0;
        while (i < len) {
            char16_t firstChar;
            int32_t entry;

            if (!useOverflow) {
                size_t sIdx = start + i;
                firstChar = localInput[sIdx];
                entry = activeTable[firstChar];
                if (entry >= 0) {
                    chunkOut[i] = static_cast<char16_t>(entry);
                    localReplaceCount += (entry >> 16);
                    ++i; ++sIdx;
                    while (i < len) {
                        firstChar = localInput[sIdx];
                        entry = activeTable[firstChar];
                        if (entry < 0) break;
                        chunkOut[i] = static_cast<char16_t>(entry);
                        localReplaceCount += (entry >> 16);
                        ++i; ++sIdx;
                    }
                    if (i >= len) break;
                }

                // L1 compact lookahead mask fast-reject
                if ((entry & FAST_FULL_COMPLEX_BIT) == 0) {
                    if (i + 1 >= len) {
                        chunkOut[i] = static_cast<char16_t>(entry);
                        localReplaceCount += (entry >> 16) & 1;
                        ++i;
                        break;
                    }
                    char16_t nextC = localInput[sIdx + 1];
                    int32_t mIdx = (entry >> FAST_MASK_IDX_SHIFT) & FAST_MASK_IDX_MASK;
                    if ((nextM1[mIdx] & (1ULL << (nextC & 63))) == 0 ||
                        (nextM2[mIdx] & (1ULL << ((nextC >> 6) & 63))) == 0) {
                        chunkOut[i] = static_cast<char16_t>(entry);
                        localReplaceCount += (entry >> 16) & 1;
                        ++i;
                        continue;
                    }
                }
            } else {
                firstChar = localInput[start + i];
                entry = activeTable[firstChar];
                if (entry >= 0) {
                    ws.sb.push_back(static_cast<char16_t>(entry));
                    localReplaceCount += (entry >> 16);
                    ++i;
                    continue;
                }
                if ((entry & FAST_FULL_COMPLEX_BIT) == 0) {
                    if (i + 1 >= len) {
                        ws.sb.push_back(static_cast<char16_t>(entry));
                        localReplaceCount += (entry >> 16) & 1;
                        ++i;
                        break;
                    }
                    char16_t nextC = localInput[start + i + 1];
                    int32_t mIdx = (entry >> FAST_MASK_IDX_SHIFT) & FAST_MASK_IDX_MASK;
                    if ((nextM1[mIdx] & (1ULL << (nextC & 63))) == 0 ||
                        (nextM2[mIdx] & (1ULL << ((nextC >> 6) & 63))) == 0) {
                        ws.sb.push_back(static_cast<char16_t>(entry));
                        localReplaceCount += (entry >> 16) & 1;
                        ++i;
                        continue;
                    }
                }
            }

            // Lazy compat trigger
            if (entry == FAST_COMPAT_FLAG) {
                activeTable = tableNoCompat;
                int64_t compatCount = 0;
                if (TryResolveCompatChunk(inputBuf, startOffset, startOffset + rawLen, startOffset + i, ws.compatBuf, compatCount)) {
                    localInput = ws.compatBuf.data();
                    localTotalLen = ws.compatBuf.size();
                    start = 0;
                    len = ws.compatBuf.size();
                    localReplaceCount = compatCount;
                    useOverflow = (len != rawLen);
                    ws.sb.clear();
                    i = 0;
                    continue;
                }
                entry = activeTable[firstChar];
                if (entry >= 0) {
                    if (useOverflow) ws.sb.push_back(static_cast<char16_t>(entry));
                    else chunkOut[i] = static_cast<char16_t>(entry);
                    localReplaceCount += (entry >> 16);
                    ++i;
                    continue;
                }
            }

            // Complex path: Trie longest match + PhraseLogic + VisionLogic + ContextLogic
            TrieNode* node = roots[firstChar];
            size_t longestMatchLen = 0;
            const char16_t* longestTargetPtr = nullptr;
            size_t longestTargetLen = 0;

            if (node) {
                if (node->HasValue()) {
                    longestMatchLen = 1;
                    longestTargetPtr = node->valuePtr;
                    longestTargetLen = node->valueLen;
                }
                if (node->fastMask1 != 0) {
                    size_t j = i + 1;
                    TrieNode* curr = node;
                    while (j < len) {
                        char16_t nextChar = localInput[start + j];
                        if ((curr->fastMask1 & (1ULL << (nextChar & 63))) == 0 ||
                            (curr->fastMask2 & (1ULL << ((nextChar >> 6) & 63))) == 0) break;
                        TrieNode* nxt = curr->FindChild(nextChar);
                        if (!nxt) break;
                        curr = nxt;
                        if (curr->HasValue()) {
                            longestMatchLen = j - i + 1;
                            longestTargetPtr = curr->valuePtr;
                            longestTargetLen = curr->valueLen;
                        }
                        if (curr->fastMask1 == 0) break;
                        ++j;
                    }
                }
            }

            // PhraseLogic
            if (ctxEnabled && hasPhraseLogicStart[firstChar]) {
                if (static_cast<int>(longestMatchLen) < maxPhraseThreshold[firstChar]) {
                    const std::u16string* pTarget = nullptr;
                    size_t pLen = 0;
                    if (TryApplyPhraseLogic(i, start, len, localInput, localTotalLen, localReplaceCount, pTarget, pLen)) {
                        if (useOverflow) {
                            appendSb(pTarget->data(), pTarget->size());
                        } else if (pTarget->size() == pLen) {
                            std::memcpy(chunkOut + i, pTarget->data(), pLen * sizeof(char16_t));
                        } else {
                            useOverflow = true;
                            if (i > 0) appendSb(chunkOut, i);
                            appendSb(pTarget->data(), pTarget->size());
                        }
                        i += pLen;
                        continue;
                    }
                }
            }

            // VisionLogic
            if (visionEnabled && longestMatchLen > 1 && isAnchorStart[firstChar]) {
                size_t foundALen = 0;
                TrieNode* aN = roots[firstChar];
                if (aN) {
                    if (aN->IsVisionAnchor()) foundALen = 1;
                    for (size_t k = 1; k < longestMatchLen; ++k) {
                        aN = aN->FindChild(localInput[start + i + k]);
                        if (!aN) break;
                        if (aN->IsVisionAnchor()) foundALen = k + 1;
                    }
                }
                if (foundALen > 1) {
                    localVisionTriggered = true;
                    if (longestMatchLen >= 4 && longestMatchLen > foundALen) foundALen = 0;
                }
                if (foundALen > 1) {
                    size_t vIdx = i + foundALen - 1;
                    size_t vWordLen = 0;
                    size_t vk = vIdx + 1;
                    TrieNode* vN = roots[localInput[start + vIdx]];
                    while (vk < len) {
                        if (vN) vN = vN->FindChild(localInput[start + vk]);
                        size_t subLen = vk - vIdx + 1;
                        if (vN && (vN->HasValue() || vN->IsVisionVocab())) vWordLen = subLen;
                        if (!vN && subLen > 6) break;
                        ++vk;
                    }
                    if (vWordLen > 0) {
                        bool stable = true;
                        size_t dIdx = vIdx + vWordLen - 1;
                        size_t dk = dIdx + 1;
                        TrieNode* dN = roots[localInput[start + dIdx]];
                        while (dk < len) {
                            if (dN) dN = dN->FindChild(localInput[start + dk]);
                            size_t subLen = dk - dIdx + 1;
                            if (dN && (dN->HasValue() || dN->IsVisionVocab())) { stable = false; break; }
                            if (!dN && subLen > 6) break;
                            ++dk;
                        }
                        if (stable) {
                            size_t bLen = 1;
                            TrieNode* bN = roots[firstChar];
                            if (bN) {
                                for (size_t k = 1; k < foundALen - 1; ++k) {
                                    bN = bN->FindChild(localInput[start + i + k]);
                                    if (!bN) break;
                                    if (bN->IsVisionAnchor()) bLen = k + 1;
                                }
                            }
                            longestMatchLen = (bLen < 2) ? 1 : bLen;
                            TrieNode* tN = roots[firstChar];
                            for (size_t k = 1; k < longestMatchLen && tN; ++k) {
                                tN = tN->FindChild(localInput[start + i + k]);
                            }
                            if (tN && tN->HasValue()) {
                                longestTargetPtr = tN->valuePtr;
                                longestTargetLen = tN->valueLen;
                            } else {
                                longestTargetPtr = nullptr;
                                longestTargetLen = 0;
                            }
                        }
                    }
                }
            }

            // ContextLogic
            if (ctxLogicEnabled && longestMatchLen <= 1 && hasContextLogic[firstChar]) {
                const std::u16string* lRes = EvaluateContextLogic(firstChar, start + i, localInput, localTotalLen);
                if (lRes) {
                    longestTargetPtr = lRes->data();
                    longestTargetLen = lRes->size();
                    longestMatchLen = 1;
                }
            }

            if (longestTargetPtr) {
                size_t matchLen = (longestMatchLen < 1) ? 1 : longestMatchLen;
                bool isChanged = (longestTargetLen != matchLen) ||
                                 (longestTargetLen == 1
                                      ? (longestTargetPtr[0] != firstChar)
                                      : (std::memcmp(longestTargetPtr, localInput + start + i, longestTargetLen * sizeof(char16_t)) != 0));
                if (isChanged) {
                    ++localReplaceCount;
                    if (useOverflow) {
                        appendSb(longestTargetPtr, longestTargetLen);
                    } else if (longestTargetLen == matchLen) {
                        if (longestTargetLen == 1) chunkOut[i] = longestTargetPtr[0];
                        else std::memcpy(chunkOut + i, longestTargetPtr, longestTargetLen * sizeof(char16_t));
                    } else {
                        useOverflow = true;
                        if (i > 0) appendSb(chunkOut, i);
                        appendSb(longestTargetPtr, longestTargetLen);
                    }
                } else {
                    if (useOverflow) appendSb(localInput + start + i, matchLen);
                    else if (matchLen == 1) chunkOut[i] = firstChar;
                    else std::memcpy(chunkOut + i, localInput + start + i, matchLen * sizeof(char16_t));
                }
                i += matchLen;
            } else {
                if (useOverflow) ws.sb.push_back(firstChar);
                else chunkOut[i] = firstChar;
                ++i;
            }
        }

        if (useOverflow) {
            overflowOut = ws.sb;
        } else {
            std::memcpy(directDst, chunkOut, rawLen * sizeof(char16_t));
        }
    }

    // ------------------------------------------------------------------------
    // Jieba + HMM Micro-Chunk Engine (exact parity with BoostCVT.cs v0.46.2)
    // ------------------------------------------------------------------------
    void ConvertJiebaChunk(const char16_t* inputBuf, size_t totalLen, size_t startOffset, size_t rawLen,
                           char16_t* directDst, ThreadWorkspace& ws,
                           std::vector<char16_t>& overflowOut, bool& useOverflow,
                           int64_t& localReplaceCount) const {
        ws.EnsureChunkOut(rawLen);
        char16_t* chunkOut = ws.chunkOut.data();
        const char16_t* localInput = inputBuf;
        size_t localTotalLen = totalLen;
        size_t start = startOffset;
        size_t len = rawLen;
        localReplaceCount = 0;
        useOverflow = false;
        bool compatChecked = cfg.isAlt;
        ws.sb.clear();

        TrieNode* const* roots = rootNodes.data();
        const int32_t* jTable = jiebaOpenccTable.data();
        const uint64_t* jM1 = compactNextMask1.data();
        const uint64_t* jM2 = compactNextMask2.data();

        auto appendSb = [&](const char16_t* ptr, size_t n) {
            if (n > 0) ws.sb.insert(ws.sb.end(), ptr, ptr + n);
        };
        auto appendFb = [&](const char16_t* ptr, size_t n) {
            if (n > 0) ws.fbSb.insert(ws.fbSb.end(), ptr, ptr + n);
        };

    restart_jieba:
        ws.EnsureJieba(len);
        double* routeScore = ws.routeScore.data();
        int* routeNext = ws.routeNext.data();
        TrieNode** routeNode = ws.routeNode.data();

        // Stage 1: DAG + DP backward pass
        routeScore[len] = 0.0;
        routeNext[len] = static_cast<int>(len);
        routeNode[len] = nullptr;

        for (size_t idx = len; idx-- > 0;) {
            char16_t fc = localInput[start + idx];
            if (fc < static_cast<char16_t>(fastSkipLimit)) {
                double rs = routeScore[idx + 1];
                routeScore[idx] = rs;
                while (idx > 0 && localInput[start + idx - 1] < static_cast<char16_t>(fastSkipLimit)) {
                    --idx;
                    routeScore[idx] = rs;
                }
                continue;
            }

            if (!compatChecked && ((fc >= 0xF900 && fc <= 0xFAFF) || (fc >= 0xD840 && fc <= 0xD87F))) {
                compatChecked = true;
                int64_t compatCount = 0;
                if (TryResolveCompatChunk(inputBuf, startOffset, startOffset + rawLen, startOffset, ws.compatBuf, compatCount)) {
                    localInput = ws.compatBuf.data();
                    localTotalLen = ws.compatBuf.size();
                    start = 0;
                    len = ws.compatBuf.size();
                    localReplaceCount = compatCount;
                    useOverflow = (len != rawLen);
                    ws.sb.clear();
                    goto restart_jieba;
                }
            }

            TrieNode* node = roots[fc];
            if (!node) {
                routeScore[idx] = -18.0 + routeScore[idx + 1];
                routeNext[idx] = static_cast<int>(idx + 1);
                routeNode[idx] = nullptr;
                continue;
            }

            double bestScore = node->jiebaBaseScore + routeScore[idx + 1];
            int bestNext = static_cast<int>(idx + 1);
            TrieNode* bestNode = node;

            if (node->fastMask1 != 0 && idx + 1 < len) {
                size_t j = idx + 1;
                TrieNode* curr = node;
                do {
                    char16_t nextChar = localInput[start + j];
                    if ((curr->fastMask1 & (1ULL << (nextChar & 63))) == 0 ||
                        (curr->fastMask2 & (1ULL << ((nextChar >> 6) & 63))) == 0) break;
                    TrieNode* nxtNode = curr->FindChild(nextChar);
                    if (!nxtNode) break;
                    curr = nxtNode;
                    if (curr->IsValidWord()) {
                        double score = curr->jiebaBaseScore + routeScore[j + 1];
                        if (score > bestScore) {
                            bestScore = score;
                            bestNext = static_cast<int>(j + 1);
                            bestNode = curr;
                        }
                    }
                    ++j;
                } while (j < len && curr->fastMask1 != 0);
            }

            routeScore[idx] = bestScore;
            routeNext[idx] = bestNext;
            routeNode[idx] = bestNode;
        }

        // Stage 1.5: HMM Viterbi on consecutive single CJK chars
        size_t ptr = 0;
        while (ptr < len) {
            if (localInput[start + ptr] < static_cast<char16_t>(fastSkipLimit)) {
                while (ptr < len && localInput[start + ptr] < static_cast<char16_t>(fastSkipLimit)) ++ptr;
                continue;
            }
            size_t nextPtr = static_cast<size_t>(routeNext[ptr]);
            size_t wLen = nextPtr - ptr;
            char16_t code = localInput[start + ptr];
            if (wLen == 1 && code >= 0x4E00 && code <= 0x9FFF) {
                size_t startPtr = ptr;
                size_t endPtr = nextPtr;
                while (endPtr < len) {
                    size_t nxt = static_cast<size_t>(routeNext[endPtr]);
                    char16_t ec = localInput[start + endPtr];
                    if (nxt - endPtr == 1 && ec >= 0x4E00 && ec <= 0x9FFF) endPtr = nxt;
                    else break;
                }
                size_t obsLen = endPtr - startPtr;
                if (obsLen > 1 && static_cast<int>(obsLen) <= cfg.hmmLimit) {
                    if (hmm) {
                        RunViterbi(hmm.get(), ws, localInput, start, startPtr, obsLen);
                    } else {
                        routeNext[startPtr] = static_cast<int>(endPtr);
                        routeNode[startPtr] = nullptr;
                    }
                }
                ptr = endPtr;
            } else {
                ptr = nextPtr;
            }
        }

        // Stage 2: Convert & emit using pure OpenCC flat table + zero-alloc fallback
        size_t extractIdx = 0;
        while (extractIdx < len) {
            char16_t fc = localInput[start + extractIdx];
            if (fc < static_cast<char16_t>(fastSkipLimit)) {
                size_t runStart = extractIdx;
                while (extractIdx < len && localInput[start + extractIdx] < static_cast<char16_t>(fastSkipLimit)) ++extractIdx;
                size_t runLen = extractIdx - runStart;
                if (useOverflow) appendSb(localInput + start + runStart, runLen);
                else std::memcpy(chunkOut + runStart, localInput + start + runStart, runLen * sizeof(char16_t));
                continue;
            }

            size_t nxt = static_cast<size_t>(routeNext[extractIdx]);

            if (ctxEnabled && hasPhraseLogicStart[fc]) {
                if (static_cast<int>(nxt - extractIdx) < maxPhraseThreshold[fc]) {
                    const std::u16string* pTarget = nullptr;
                    size_t pLen = 0;
                    if (TryApplyPhraseLogic(extractIdx, start, len, localInput, localTotalLen, localReplaceCount, pTarget, pLen)) {
                        if (useOverflow) {
                            appendSb(pTarget->data(), pTarget->size());
                        } else if (pTarget->size() == pLen) {
                            std::memcpy(chunkOut + extractIdx, pTarget->data(), pLen * sizeof(char16_t));
                        } else {
                            useOverflow = true;
                            if (extractIdx > 0) appendSb(chunkOut, extractIdx);
                            appendSb(pTarget->data(), pTarget->size());
                        }
                        extractIdx += pLen;
                        continue;
                    }
                }
            }

            size_t wLenOrig = nxt - extractIdx;
            if (hasVisionAnchors && wLenOrig > 1 && isAnchorStart[fc]) {
                bool isAnchor = false;
                TrieNode* aNode = roots[fc];
                if (aNode) {
                    for (size_t k = 1; k < wLenOrig && aNode; ++k) {
                        aNode = aNode->FindChild(localInput[start + extractIdx + k]);
                    }
                    if (aNode && aNode->IsVisionAnchor()) isAnchor = true;
                }
                if (isAnchor) {
                    size_t visionIdx = extractIdx + wLenOrig - 1;
                    size_t visionWordLen = 0;
                    size_t vk = visionIdx + 1;
                    TrieNode* contNode = roots[localInput[start + visionIdx]];
                    while (vk < len && (vk - visionIdx) <= 8) {
                        if (contNode) contNode = contNode->FindChild(localInput[start + vk]);
                        size_t curSubLen = vk - visionIdx + 1;
                        if (curSubLen > 1 && contNode) {
                            if (contNode->HasValue() || contNode->IsVisionVocab() || contNode->IsVisionAnchor()) {
                                visionWordLen = curSubLen;
                            }
                        }
                        if (!contNode) break;
                        ++vk;
                    }
                    if (visionWordLen > 1) {
                        bool isStable = true;
                        size_t stabIdx = visionIdx + visionWordLen - 1;
                        size_t sk = stabIdx + 1;
                        TrieNode* sNode = roots[localInput[start + stabIdx]];
                        while (sk < len && (sk - stabIdx) <= 8) {
                            if (sNode) {
                                sNode = sNode->FindChild(localInput[start + sk]);
                                if (sNode && sNode->IsVisionVocab()) { isStable = false; break; }
                            }
                            if (!sNode) break;
                            ++sk;
                        }
                        if (isStable) nxt = extractIdx + wLenOrig - 1;
                    }
                }
            }

            size_t wordLen = nxt - extractIdx;

            // Single-char fast path
            if (wordLen == 1) {
                int32_t jEntry = jTable[fc];
                if ((jEntry & FAST_FULL_COMPLEX_BIT) == 0) {
                    char16_t outCh = static_cast<char16_t>(jEntry);
                    localReplaceCount += (jEntry >> 16) & 1;
                    if (useOverflow) ws.sb.push_back(outCh);
                    else chunkOut[extractIdx] = outCh;
                    extractIdx = nxt;
                    continue;
                }
                const char16_t* sPtr = nullptr;
                size_t sLen = 0;
                TrieNode* node2 = roots[fc];
                if (ctxLogicEnabled && hasContextLogic[fc]) {
                    const std::u16string* lr = EvaluateContextLogic(fc, start + extractIdx, localInput, localTotalLen);
                    if (lr) { sPtr = lr->data(); sLen = lr->size(); }
                }
                if (!sPtr && node2 && node2->HasValue()) {
                    sPtr = node2->valuePtr;
                    sLen = node2->valueLen;
                }
                if (sPtr && (sLen != 1 || sPtr[0] != fc)) {
                    ++localReplaceCount;
                    if (useOverflow) {
                        appendSb(sPtr, sLen);
                    } else if (sLen == 1) {
                        chunkOut[extractIdx] = sPtr[0];
                    } else {
                        useOverflow = true;
                        if (extractIdx > 0) appendSb(chunkOut, extractIdx);
                        appendSb(sPtr, sLen);
                    }
                } else {
                    if (useOverflow) ws.sb.push_back(fc);
                    else chunkOut[extractIdx] = fc;
                }
                extractIdx = nxt;
                continue;
            }

            // Multi-char word path (reuses Stage 1 cachedNode!)
            const char16_t* openccPtr = nullptr;
            size_t openccLen = 0;
            TrieNode* cachedNode = (static_cast<size_t>(routeNext[extractIdx]) == nxt) ? routeNode[extractIdx] : nullptr;
            if (cachedNode) {
                if (cachedNode->HasValue()) { openccPtr = cachedNode->valuePtr; openccLen = cachedNode->valueLen; }
            } else {
                TrieNode* currNode = roots[fc];
                for (size_t k = 1; k < wordLen && currNode; ++k) {
                    currNode = currNode->FindChild(localInput[start + extractIdx + k]);
                }
                if (currNode && currNode->HasValue()) { openccPtr = currNode->valuePtr; openccLen = currNode->valueLen; }
            }

            if (openccPtr) {
                bool isChanged = (openccLen != wordLen) ||
                                 (std::memcmp(openccPtr, localInput + start + extractIdx, wordLen * sizeof(char16_t)) != 0);
                if (isChanged) {
                    ++localReplaceCount;
                    if (useOverflow) {
                        appendSb(openccPtr, openccLen);
                    } else if (openccLen == wordLen) {
                        std::memcpy(chunkOut + extractIdx, openccPtr, wordLen * sizeof(char16_t));
                    } else {
                        useOverflow = true;
                        if (extractIdx > 0) appendSb(chunkOut, extractIdx);
                        appendSb(openccPtr, openccLen);
                    }
                } else {
                    if (useOverflow) appendSb(localInput + start + extractIdx, wordLen);
                    else std::memcpy(chunkOut + extractIdx, localInput + start + extractIdx, wordLen * sizeof(char16_t));
                }
                extractIdx = nxt;
                continue;
            }

            // Multi-char zero-alloc Fallback using pure OpenCC flat table
            size_t subK = 0;
            bool wordChanged = false;
            bool wordUseFb = useOverflow;
            if (wordUseFb) ws.fbSb.clear();

            while (subK < wordLen) {
                size_t absPos = start + extractIdx + subK;
                char16_t ch = localInput[absPos];
                int32_t fEntry = jTable[ch];

                if (fEntry >= 0) {
                    char16_t outCh = static_cast<char16_t>(fEntry);
                    if ((fEntry & FAST_CHANGED_BIT) != 0) wordChanged = true;
                    if (wordUseFb) ws.fbSb.push_back(outCh);
                    else chunkOut[extractIdx + subK] = outCh;
                    ++subK;
                    continue;
                }
                if ((fEntry & FAST_FULL_COMPLEX_BIT) == 0) {
                    if (subK + 1 >= wordLen) {
                        char16_t outCh = static_cast<char16_t>(fEntry);
                        if ((fEntry & FAST_CHANGED_BIT) != 0) wordChanged = true;
                        if (wordUseFb) ws.fbSb.push_back(outCh);
                        else chunkOut[extractIdx + subK] = outCh;
                        ++subK;
                        break;
                    }
                    char16_t nextC = localInput[absPos + 1];
                    int32_t mIdx = (fEntry >> FAST_MASK_IDX_SHIFT) & FAST_MASK_IDX_MASK;
                    if ((jM1[mIdx] & (1ULL << (nextC & 63))) == 0 ||
                        (jM2[mIdx] & (1ULL << ((nextC >> 6) & 63))) == 0) {
                        char16_t outCh = static_cast<char16_t>(fEntry);
                        if ((fEntry & FAST_CHANGED_BIT) != 0) wordChanged = true;
                        if (wordUseFb) ws.fbSb.push_back(outCh);
                        else chunkOut[extractIdx + subK] = outCh;
                        ++subK;
                        continue;
                    }
                }

                size_t lmLen = 0;
                const char16_t* lmPtr = nullptr;
                size_t lmTLen = 0;
                TrieNode* fNode = roots[ch];
                if (fNode) {
                    if (fNode->HasValue()) { lmLen = 1; lmPtr = fNode->valuePtr; lmTLen = fNode->valueLen; }
                    if (fNode->fastMask1 != 0 && subK + 1 < wordLen) {
                        size_t scan = 1;
                        TrieNode* temp = fNode;
                        while (subK + scan < wordLen) {
                            char16_t nc = localInput[absPos + scan];
                            if ((temp->fastMask1 & (1ULL << (nc & 63))) == 0 ||
                                (temp->fastMask2 & (1ULL << ((nc >> 6) & 63))) == 0) break;
                            TrieNode* nextN = temp->FindChild(nc);
                            if (!nextN) break;
                            temp = nextN;
                            if (temp->HasValue()) { lmLen = scan + 1; lmPtr = temp->valuePtr; lmTLen = temp->valueLen; }
                            if (temp->fastMask1 == 0) break;
                            ++scan;
                        }
                    }
                }

                if (lmLen <= 1 && ctxLogicEnabled && hasContextLogic[ch]) {
                    const std::u16string* lr = EvaluateContextLogic(ch, absPos, localInput, localTotalLen);
                    if (lr) { lmPtr = lr->data(); lmTLen = lr->size(); lmLen = 1; }
                }

                size_t matchLen2 = (lmLen > 1) ? lmLen : 1;
                if (lmPtr) {
                    if (!wordChanged) {
                        if (lmTLen != matchLen2) wordChanged = true;
                        else if (lmTLen == 1) wordChanged = (lmPtr[0] != ch);
                        else if (std::memcmp(lmPtr, localInput + absPos, lmTLen * sizeof(char16_t)) != 0) wordChanged = true;
                    }
                    if (wordUseFb) {
                        appendFb(lmPtr, lmTLen);
                    } else if (lmTLen == matchLen2) {
                        if (lmTLen == 1) chunkOut[extractIdx + subK] = lmPtr[0];
                        else std::memcpy(chunkOut + extractIdx + subK, lmPtr, lmTLen * sizeof(char16_t));
                    } else {
                        wordUseFb = true;
                        ws.fbSb.clear();
                        if (subK > 0) appendFb(chunkOut + extractIdx, subK);
                        appendFb(lmPtr, lmTLen);
                    }
                } else {
                    if (wordUseFb) ws.fbSb.push_back(ch);
                    else chunkOut[extractIdx + subK] = ch;
                }
                subK += matchLen2;
            }

            if (wordChanged) ++localReplaceCount;
            if (wordUseFb) {
                if (!useOverflow) {
                    useOverflow = true;
                    if (extractIdx > 0) appendSb(chunkOut, extractIdx);
                }
                appendSb(ws.fbSb.data(), ws.fbSb.size());
            }
            extractIdx = nxt;
        }

        if (useOverflow) {
            overflowOut = ws.sb;
        } else {
            std::memcpy(directDst, chunkOut, rawLen * sizeof(char16_t));
        }
    }
};

// ============================================================================
// 8. In-Process RAM Engine Cache (0.00ms repeat startup + mtime auto-reload!)
// ============================================================================

class EngineCache {
public:
    static EngineCache& Instance() {
        static EngineCache* inst = new EngineCache(); // intentionally leaked for safe DllMain detach
        return *inst;
    }

    std::shared_ptr<CompiledEngine> GetOrBuild(const EngineConfig& cfg, std::string& errOut) {
        std::string key = cfg.BuildKey();
        {
            std::lock_guard<std::mutex> lock(mu_);
            auto it = cache_.find(key);
            if (it != cache_.end() && it->second->IsUpToDate()) {
                return it->second;
            }
        }
        auto eng = std::make_shared<CompiledEngine>();
        if (!eng->Build(cfg, errOut)) return nullptr;
        {
            std::lock_guard<std::mutex> lock(mu_);
            // Keep at most 4 cached engine configs to cap RAM cleanly
            if (cache_.size() >= 4 && cache_.find(key) == cache_.end()) {
                cache_.clear();
            }
            cache_[key] = eng;
        }
        return eng;
    }

private:
    std::mutex mu_;
    std::unordered_map<std::string, std::shared_ptr<CompiledEngine>> cache_;
};

// ============================================================================
// 9. Task A: External Dictionary Loader (LOAD_DICT for V8 small/special modes)
// ============================================================================

inline int LoadExternalDictPayload(const std::u16string& baseDir,
                                   const std::string& dictMode,
                                   const std::u16string& jseePath,
                                   bool needJieba,
                                   bool phraseExpEnabled,
                                   bool charactersExt,
                                   std::u16string& outPayload) {
    outPayload.clear();
    uint64_t jseeMtime = 0;
    FileExistsAndTime(jseePath, jseeMtime);

    std::u16string dictDir = JoinPath(baseDir, u"dictionary");
    std::u16string fPhrase, fChar, fTWVariants, fPhraseExp, fException, fTWVariantsPhrases = u"TWVariantsPhrases.txt";

    if (dictMode == "T2S") {
        fPhrase = u"TSPhrases.txt"; fChar = u"TSCharacters.txt"; fTWVariants = u"TWVariants.txt";
        fPhraseExp = u"T2SrawPhraseExpandedData.txt"; fException = u"T2SrawExceptionData.txt";
        fTWVariantsPhrases = u"TWVariantsRevPhrases.txt";
    } else if (dictMode == "S2T") {
        fPhrase = u"STPhrases.txt"; fChar = u"STCharacters.txt"; fTWVariants = u"TWVariants.txt";
        fPhraseExp = u"S2TrawPhraseExpandedData.txt"; fException = u"S2TrawExceptionData.txt";
    } else if (dictMode == "S2TE") {
        fPhrase = u"STPhrases.txt"; fChar = u"STCharacters.txt"; fTWVariants = u"TWVariants.txt";
        fPhraseExp = u"S2TErawPhraseExpandedData.txt"; fException = u"S2TrawExceptionData.txt";
    } else if (dictMode == "S2TWP") {
        fPhrase = u"TWPhrases.txt"; fPhraseExp = u"S2TWPrawPhraseExpandedData.txt";
        fTWVariantsPhrases.clear();
    } else if (dictMode == "TW2SP") {
        fPhrase = u"TWPhrasesRev.txt"; fPhraseExp = u"TW2SPrawPhraseExpandedData.txt";
        fTWVariantsPhrases.clear();
    }

    std::u16string fJieba;
    if (needJieba) {
        std::u16string pBig = JoinPath(dictDir, u"dict.txt.big");
        std::u16string pSmall = JoinPath(dictDir, u"jieba.dict.utf8");
        uint64_t mb = 0, ms = 0;
        bool hasBig = FileExistsAndTime(pBig, mb);
        bool hasSmall = FileExistsAndTime(pSmall, ms);
        if (dictMode == "S2T" || dictMode == "S2TE") {
            fJieba = hasSmall ? u"jieba.dict.utf8" : (hasBig ? u"dict.txt.big" : u"");
        } else {
            fJieba = hasBig ? u"dict.txt.big" : (hasSmall ? u"jieba.dict.utf8" : u"");
        }
    }
    std::u16string fUserDict = needJieba ? u"user.dict.utf8" : u"";
    std::u16string fHmm = needJieba ? u"hmm_model.utf8" : u"";

    const std::u16string checkFiles[9] = {
        fPhrase, fChar, fTWVariants, fPhraseExp, fException, fJieba, fUserDict, fHmm, fTWVariantsPhrases
    };
    bool hasNewerUpdate = false;
    for (int i = 0; i < 9; ++i) {
        if (!checkFiles[i].empty()) {
            uint64_t mt = 0;
            if (FileExistsAndTime(JoinPath(dictDir, checkFiles[i]), mt) && mt > jseeMtime) {
                hasNewerUpdate = true;
                break;
            }
        }
    }

    uint64_t tmpMt = 0;
    bool mustReadJieba = needJieba && !fJieba.empty() && FileExistsAndTime(JoinPath(dictDir, fJieba), tmpMt);
    bool mustReadUser = needJieba && FileExistsAndTime(JoinPath(dictDir, fUserDict), tmpMt);
    bool mustReadHmm = needJieba && FileExistsAndTime(JoinPath(dictDir, fHmm), tmpMt);

    if (!hasNewerUpdate && !mustReadJieba) {
        return 0; // Nothing newer and no Jieba needed -> 0ms fast return!
    }

    std::u16string sourceJsee;
    ReadUtf8FileToUtf16(jseePath, sourceJsee);
    JseeStructureExtractor extractor(sourceJsee);

    auto loadData = [&](const std::u16string& blockName, const std::u16string& fileName, bool force) -> std::u16string {
        if (fileName.empty()) return u"";
        std::u16string txtPath = JoinPath(dictDir, fileName);
        uint64_t mt = 0;
        if (!FileExistsAndTime(txtPath, mt)) return u"";
        if (force || (hasNewerUpdate && mt > jseeMtime)) {
            std::u16string c;
            ReadUtf8FileToUtf16(txtPath, c);
            return c;
        }
        if (!hasNewerUpdate && !force) return u"";
        if (!sourceJsee.empty()) {
            std::u16string v;
            if (extractor.TryGetConstTemplate(blockName, v)) return v;
        }
        return u"";
    };

    std::u16string phraseData = loadData(u"rawPhraseData", fPhrase, false);
    std::u16string charData = loadData(u"rawCharData", fChar, false);
    std::u16string twVariants = loadData(u"rawTWVariants", fTWVariants, false);
    std::u16string phraseExpData = phraseExpEnabled ? loadData(u"rawPhraseExpandedData", fPhraseExp, false) : u"";
    std::u16string exceptionData = loadData(u"rawExceptionData", fException, false);
    std::u16string jiebaData = loadData(u"rawJiebaData", fJieba, mustReadJieba);
    std::u16string userDictData = loadData(u"rawUserDictData", fUserDict, mustReadUser);
    std::u16string hmmData = loadData(u"rawHmmData", fHmm, mustReadHmm);
    std::u16string twVariantsPhrasesData = loadData(dictMode == "T2S" ? u"rawTWVariantsRevPhrases" : u"rawTWVariantsPhrases", fTWVariantsPhrases, false);

    if (charactersExt && !charData.empty()) {
        std::u16string clean;
        clean.reserve(charData.size());
        bool lastLineWasTofu = false;
        size_t pos = 0, len = charData.size();
        while (pos < len) {
            size_t nl = charData.find(u'\n', pos);
            if (nl == std::u16string::npos) nl = len;
            size_t ce = nl;
            if (ce > pos && charData[ce - 1] == u'\r') --ce;
            std::u16string line = charData.substr(pos, ce - pos);
            pos = (nl < len) ? (nl + 1) : len;

            std::u16string trimL = TrimUtf16(line);
            if (trimL.size() >= 13 && trimL.compare(0, 13, u"# @tofu-risk:") == 0) {
                lastLineWasTofu = true;
                clean += line;
                clean += u"\r\n";
                continue;
            }
            if (!trimL.empty() && trimL[0] == u'#') {
                lastLineWasTofu = false;
                clean += line;
                clean += u"\r\n";
                continue;
            }
            size_t tabIdx = line.find(u'\t');
            if (lastLineWasTofu && tabIdx != std::u16string::npos) {
                std::u16string key = TrimUtf16(line.substr(0, tabIdx));
                std::u16string rest = line.substr(tabIdx + 1);
                std::vector<std::u16string> vals;
                size_t p = 0;
                while (p < rest.size()) {
                    while (p < rest.size() && rest[p] == u' ') ++p;
                    if (p >= rest.size()) break;
                    size_t ws = p;
                    while (p < rest.size() && rest[p] != u' ') ++p;
                    std::u16string tk = TrimUtf16(rest.substr(ws, p - ws));
                    if (!tk.empty()) vals.push_back(std::move(tk));
                }
                if (!vals.empty() && vals[0] == key) vals.erase(vals.begin());
                if (!vals.empty()) {
                    clean += key;
                    clean.push_back(u'\t');
                    for (size_t vi = 0; vi < vals.size(); ++vi) {
                        if (vi > 0) clean.push_back(u' ');
                        clean += vals[vi];
                    }
                    clean += u"\r\n";
                }
            } else {
                clean += line;
                clean += u"\r\n";
            }
            lastLineWasTofu = false;
        }
        charData.swap(clean);
    }

    const std::u16string sep = u"|||BLOCK_SEP|||";
    outPayload.reserve(phraseData.size() + charData.size() + twVariants.size() + phraseExpData.size() +
                       exceptionData.size() + jiebaData.size() + userDictData.size() + hmmData.size() +
                       twVariantsPhrasesData.size() + 256);
    outPayload += phraseData; outPayload += sep;
    outPayload += charData; outPayload += sep;
    outPayload += twVariants; outPayload += sep;
    outPayload += phraseExpData; outPayload += sep;
    outPayload += exceptionData; outPayload += sep;
    outPayload += jiebaData; outPayload += sep;
    outPayload += userDictData; outPayload += sep;
    outPayload += hmmData; outPayload += sep;
    outPayload += twVariantsPhrasesData;
    return 1;
}

} // namespace boostcvt
