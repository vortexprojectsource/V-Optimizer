#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include "skCrypter.h"

#define IDR_VPAK 901

namespace VpakLoader {

    inline std::unordered_map<std::wstring, std::vector<BYTE>>& GetAssetMap() {
        static std::unordered_map<std::wstring, std::vector<BYTE>> s_map;
        return s_map;
    }

    inline bool& IsLoadedFlag() {
        static bool s_loaded = false;
        return s_loaded;
    }

    inline std::wstring Utf8ToLowerWide(const char* ptr, size_t len) {
        if (!ptr || len == 0) return L"";
        int wlen = MultiByteToWideChar(CP_UTF8, 0, ptr, (int)len, nullptr, 0);
        std::wstring ws(wlen, 0);
        MultiByteToWideChar(CP_UTF8, 0, ptr, (int)len, &ws[0], wlen);
        for (auto& c : ws) {
            if (c == L'\\') c = L'/';
            else if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
        }
        return ws;
    }

    inline bool LoadFromEmbeddedResource() {
        if (IsLoadedFlag()) return true;

        HMODULE hMod = GetModuleHandleW(nullptr);
        HRSRC hRes = FindResourceW(hMod, MAKEINTRESOURCEW(IDR_VPAK), RT_RCDATA);
        if (!hRes) return false;

        DWORD resSize = SizeofResource(hMod, hRes);
        if (resSize < 4) return false;

        HGLOBAL hMem = LoadResource(hMod, hRes);
        if (!hMem) return false;

        const BYTE* pLocked = static_cast<const BYTE*>(LockResource(hMem));
        if (!pLocked) return false;

        std::vector<BYTE> buf(pLocked, pLocked + resSize);

        uint32_t s = 0x9E3779B9u;
        for (size_t i = 0; i < buf.size(); ++i) {
            s = (s * 1664525u + 1013904223u) ^ static_cast<uint32_t>(i & 0xFFu);
            uint8_t k = static_cast<uint8_t>(((s >> 16) ^ (s >> 8) ^ 0xA5u) & 0xFFu);
            buf[i] ^= k;
        }

        size_t pos = 0;
        if (buf.size() < 4) return false;
        uint32_t fileCount = 0;
        memcpy(&fileCount, buf.data() + pos, 4);
        pos += 4;

        auto& assets = GetAssetMap();
        assets.clear();
        assets.reserve(fileCount);

        for (uint32_t idx = 0; idx < fileCount; ++idx) {
            if (pos + 2 > buf.size()) break;
            uint16_t pathLen = 0;
            memcpy(&pathLen, buf.data() + pos, 2);
            pos += 2;
            if (pos + pathLen + 4 > buf.size()) break;

            std::wstring relPath = Utf8ToLowerWide(reinterpret_cast<const char*>(buf.data() + pos), pathLen);
            pos += pathLen;

            uint32_t dataLen = 0;
            memcpy(&dataLen, buf.data() + pos, 4);
            pos += 4;
            if (pos + dataLen > buf.size()) break;

            std::vector<BYTE> content(buf.data() + pos, buf.data() + pos + dataLen);
            assets.emplace(std::move(relPath), std::move(content));
            pos += dataLen;
        }

        SecureZeroMemory(buf.data(), buf.size());
        IsLoadedFlag() = !assets.empty();
        return IsLoadedFlag();
    }

    inline const std::vector<BYTE>* FindAsset(const std::wstring& relPathIn) {
        std::wstring key = relPathIn;
        for (auto& c : key) {
            if (c == L'\\') c = L'/';
            else if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
        }
        while (!key.empty() && key[0] == L'/') key.erase(0, 1);
        size_t q = key.find_first_of(L"?#");
        if (q != std::wstring::npos) key = key.substr(0, q);
        if (key.empty()) key = L"index.html";

        auto& assets = GetAssetMap();
        auto it = assets.find(key);
        return (it != assets.end()) ? &it->second : nullptr;
    }

    inline std::wstring GetMimeType(const std::wstring& path) {
        size_t dot = path.rfind(L'.');
        std::wstring ext = (dot != std::wstring::npos) ? path.substr(dot) : L"";
        for (auto& c : ext) if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');

        if (ext == L".html" || ext == L".htm") return L"text/html; charset=utf-8";
        if (ext == L".js")   return L"application/javascript; charset=utf-8";
        if (ext == L".css")  return L"text/css; charset=utf-8";
        if (ext == L".json") return L"application/json; charset=utf-8";
        if (ext == L".png")  return L"image/png";
        if (ext == L".jpg" || ext == L".jpeg") return L"image/jpeg";
        if (ext == L".svg")  return L"image/svg+xml";
        if (ext == L".ico")  return L"image/x-icon";
        if (ext == L".webp") return L"image/webp";
        return L"application/octet-stream";
    }
}
