#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace vortex::payload {

struct VisualConfig {
    int preset = 0;
    char presetName[64] = "Neutral (Off)";
    float sat = 1.0f;
    float con = 1.0f;
    float shp = 0.0f;
    float warm = 0.0f;
    float bloom = 0.0f;
    float lift = 0.0f;
    float mblur = 0.0f;
    float vig = 0.0f;
    float hdr = 0.0f;
    float amb = 0.0f;
    int tweaks = 1;
    int smooth = 1;
    int fxdump = 0;
    int sensi = 10;
    int unload = 0;

    bool IsIdentityVisuals() const {
        return std::fabs(sat - 1.0f) < 0.005f &&
               std::fabs(con - 1.0f) < 0.005f &&
               shp < 0.005f &&
               std::fabs(warm) < 0.005f &&
               bloom < 0.005f &&
               lift < 0.005f &&
               mblur < 0.005f &&
               vig < 0.005f &&
               hdr < 0.005f &&
               amb < 0.005f;
    }

    bool ShouldEnhance() const {
        return (tweaks != 0 || mblur > 0.005f) && !IsIdentityVisuals();
    }
};

class ConfigStore {
public:
    static ConfigStore& Instance() {
        static ConfigStore* inst = new ConfigStore();
        return *inst;
    }

    VisualConfig GetSnapshot(bool allowReload = true) {
        if (allowReload) {
            MaybeReload();
        }
        AcquireSRWLockShared(&m_lock);
        VisualConfig copy = m_cfg;
        ReleaseSRWLockShared(&m_lock);
        return copy;
    }

    static float ParseFloatAscii(const char* s, float fallback) {
        if (!s) return fallback;
        while (*s == ' ' || *s == '\t') ++s;
        if (!*s) return fallback;

        bool neg = false;
        if (*s == '-') { neg = true; ++s; }
        else if (*s == '+') { ++s; }

        bool hasDigits = false;
        double val = 0.0;
        while (*s >= '0' && *s <= '9') {
            hasDigits = true;
            val = val * 10.0 + (*s - '0');
            ++s;
        }
        if (*s == '.' || *s == ',') {
            ++s;
            double frac = 0.1;
            while (*s >= '0' && *s <= '9') {
                hasDigits = true;
                val += (*s - '0') * frac;
                frac *= 0.1;
                ++s;
            }
        }
        if (!hasDigits) return fallback;
        float res = static_cast<float>(neg ? -val : val);
        return std::isfinite(res) ? res : fallback;
    }

    static int ParseIntAscii(const char* s, int fallback) {
        if (!s) return fallback;
        while (*s == ' ' || *s == '\t') ++s;
        if (!*s) return fallback;
        bool neg = false;
        if (*s == '-') { neg = true; ++s; }
        else if (*s == '+') { ++s; }
        if (*s < '0' || *s > '9') return fallback;
        long long v = 0;
        while (*s >= '0' && *s <= '9') {
            v = v * 10 + (*s - '0');
            ++s;
        }
        return static_cast<int>(neg ? -v : v);
    }

    static void Clamp(VisualConfig& c) {
        auto cf = [](float v, float lo, float hi) {
            return (std::max)(lo, (std::min)(hi, v));
        };
        c.preset = (std::max)(0, (std::min)(5, c.preset));
        c.sat = cf(c.sat, 0.50f, 1.80f);
        c.con = cf(c.con, 0.50f, 1.60f);
        c.shp = cf(c.shp, 0.00f, 2.00f);
        c.warm = cf(c.warm, -0.50f, 0.50f);
        c.bloom = cf(c.bloom, 0.00f, 1.00f);
        c.lift = cf(c.lift, 0.00f, 0.35f);
        c.mblur = cf(c.mblur, 0.00f, 1.00f);
        c.vig = cf(c.vig, 0.00f, 1.00f);
        c.hdr = cf(c.hdr, 0.00f, 1.00f);
        c.amb = cf(c.amb, 0.00f, 1.00f);
        c.tweaks = c.tweaks ? 1 : 0;
        c.smooth = c.smooth ? 1 : 0;
        c.fxdump = c.fxdump ? 1 : 0;
        c.sensi = (std::max)(1, (std::min)(20, c.sensi));
    }

    static void GetProgramDataFile(const wchar_t* filename, wchar_t* outBuf, size_t cch) {
        wchar_t pd[MAX_PATH] = L"C:\\ProgramData";
        DWORD n = GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) {
            wcscpy_s(pd, L"C:\\ProgramData");
        }
        swprintf_s(outBuf, cch, L"%s\\%s", pd, filename);
    }

    void ForceReloadNow() {
        ULONGLONG now = GetTickCount64();
        ReloadFromDisk(now);
    }

private:
    ConfigStore() {
        InitializeSRWLock(&m_lock);
        ForceReloadNow();
    }

    void MaybeReload() {
        ULONGLONG now = GetTickCount64();
        ULONGLONG last = static_cast<ULONGLONG>(InterlockedCompareExchange64(&m_lastCheckMs, 0, 0));
        if (now - last < 200) return;
        if (InterlockedCompareExchange64(&m_lastCheckMs, static_cast<LONGLONG>(now), static_cast<LONGLONG>(last)) != static_cast<LONGLONG>(last)) {
            return;
        }
        ReloadFromDisk(now);
    }

    void ReloadFromDisk(ULONGLONG now) {
        wchar_t path[MAX_PATH];
        GetProgramDataFile(L"vx.ini", path, MAX_PATH);

        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fad)) {
            return;
        }
        ULONGLONG stamp = (static_cast<ULONGLONG>(fad.ftLastWriteTime.dwHighDateTime) << 32) |
                          fad.ftLastWriteTime.dwLowDateTime;
        ULONGLONG sizeStamp = (static_cast<ULONGLONG>(fad.nFileSizeLow) << 40) ^ stamp;
        if (sizeStamp == m_lastFileStamp && m_hasLoadedOnce) {
            return;
        }

        HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) {
            return;
        }

        char buf[4096];
        DWORD bytesRead = 0;
        BOOL ok = ReadFile(hFile, buf, sizeof(buf) - 1, &bytesRead, nullptr);
        CloseHandle(hFile);
        if (!ok) return;
        buf[bytesRead] = '\0';

        VisualConfig next;
        char* ctx = nullptr;
        char* line = strtok_s(buf, "\r\n", &ctx);
        while (line) {
            char* eq = std::strchr(line, '=');
            if (eq) {
                *eq = '\0';
                const char* k = line;
                const char* v = eq + 1;
                if (std::strcmp(k, "preset") == 0) next.preset = ParseIntAscii(v, next.preset);
                else if (std::strcmp(k, "presetname") == 0) {
                    strncpy_s(next.presetName, sizeof(next.presetName), v, _TRUNCATE);
                }
                else if (std::strcmp(k, "sat") == 0) next.sat = ParseFloatAscii(v, next.sat);
                else if (std::strcmp(k, "con") == 0) next.con = ParseFloatAscii(v, next.con);
                else if (std::strcmp(k, "shp") == 0) next.shp = ParseFloatAscii(v, next.shp);
                else if (std::strcmp(k, "warm") == 0) next.warm = ParseFloatAscii(v, next.warm);
                else if (std::strcmp(k, "bloom") == 0) next.bloom = ParseFloatAscii(v, next.bloom);
                else if (std::strcmp(k, "lift") == 0) next.lift = ParseFloatAscii(v, next.lift);
                else if (std::strcmp(k, "mblur") == 0) next.mblur = ParseFloatAscii(v, next.mblur);
                else if (std::strcmp(k, "vig") == 0) next.vig = ParseFloatAscii(v, next.vig);
                else if (std::strcmp(k, "hdr") == 0) next.hdr = ParseFloatAscii(v, next.hdr);
                else if (std::strcmp(k, "amb") == 0) next.amb = ParseFloatAscii(v, next.amb);
                else if (std::strcmp(k, "tweaks") == 0) next.tweaks = ParseIntAscii(v, next.tweaks);
                else if (std::strcmp(k, "smooth") == 0) next.smooth = ParseIntAscii(v, next.smooth);
                else if (std::strcmp(k, "fxdump") == 0) next.fxdump = ParseIntAscii(v, next.fxdump);
                else if (std::strcmp(k, "sensi") == 0) next.sensi = ParseIntAscii(v, next.sensi);
                else if (std::strcmp(k, "unload") == 0) next.unload = ParseIntAscii(v, next.unload);
            }
            line = strtok_s(nullptr, "\r\n", &ctx);
        }

        Clamp(next);

        AcquireSRWLockExclusive(&m_lock);
        m_cfg = next;
        m_lastFileStamp = sizeStamp;
        m_hasLoadedOnce = true;
        ReleaseSRWLockExclusive(&m_lock);
        (void)now;
    }

    SRWLOCK m_lock{};
    VisualConfig m_cfg{};
    volatile LONGLONG m_lastCheckMs = 0;
    ULONGLONG m_lastFileStamp = 0;
    bool m_hasLoadedOnce = false;
};

} // namespace vortex::payload
