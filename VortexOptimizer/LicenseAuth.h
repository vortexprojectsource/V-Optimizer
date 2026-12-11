#pragma once
#include <windows.h>
#include <wininet.h>
#include <wincrypt.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <random>
#include "skCrypter.h"

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "crypt32.lib")

namespace LicenseAuth {

    inline std::string EscapeJson(const std::string& s) {
        std::string out;
        out.reserve(s.size() + 8);
        for (char c : s) {
            if (c == '\\') out += "\\\\";
            else if (c == '\"') out += "\\\"";
            else if (c == '\n') out += "\\n";
            else if (c == '\r') out += "\\r";
            else if (c == '\t') out += "\\t";
            else out += c;
        }
        return out;
    }

    inline std::string GetMachineHWID() {
        HKEY hKey = nullptr;
        std::string regPath = skCrypt("SOFTWARE\\Microsoft\\Cryptography");
        std::string valName = skCrypt("MachineGuid");
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, regPath.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {
            char buf[256] = { 0 };
            DWORD bufSize = sizeof(buf);
            DWORD type = REG_SZ;
            if (RegQueryValueExA(hKey, valName.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(buf), &bufSize) == ERROR_SUCCESS) {
                RegCloseKey(hKey);
                return std::string(buf);
            }
            RegCloseKey(hKey);
        }
        return skCrypt("VX-HWID-LOCAL-MACHINE");
    }

    inline std::wstring GetServerUrl() {
        return skCryptW("https://vxverifyauth.vercel.app");
    }

    struct VerifyResult {
        bool success = false;
        bool networkError = false;
        std::string message;
        std::string reason;
    };

    inline std::string ExtractJsonStrField(const std::string& json, const std::string& fieldName) {
        std::string needle = "\"" + fieldName + "\":\"";
        size_t pos = json.find(needle);
        if (pos == std::string::npos) {
            needle = "\"" + fieldName + "\": \"";
            pos = json.find(needle);
        }
        if (pos == std::string::npos) return "";
        pos += needle.size();
        std::string out;
        while (pos < json.size()) {
            char c = json[pos++];
            if (c == '\\' && pos < json.size()) {
                out += json[pos++];
                continue;
            }
            if (c == '"') break;
            out += c;
        }
        return out;
    }

    inline std::vector<BYTE> BuildSessionEntropy(const std::string& hwid) {
        std::string seed = skCrypt("VX_DPAPI_ENTROPY_V2::").decrypt() + hwid;
        std::vector<BYTE> digest(32, 0);
        HCRYPTPROV hProv = 0;
        HCRYPTHASH hHash = 0;
        if (CryptAcquireContextW(&hProv, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
            if (CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
                CryptHashData(hHash, reinterpret_cast<const BYTE*>(seed.data()), static_cast<DWORD>(seed.size()), 0);
                DWORD dLen = 32;
                CryptGetHashParam(hHash, HP_HASHVAL, digest.data(), &dLen, 0);
                CryptDestroyHash(hHash);
            }
            CryptReleaseContext(hProv, 0);
        }
        SecureZeroMemory(&seed[0], seed.size());
        return digest;
    }

    inline void ClearVerifiedSession() {
        std::wstring subKey = skCryptW("Software\\VOptimizer");
        std::wstring valName = skCryptW("SessionBlob");
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, subKey.c_str(), 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            RegDeleteValueW(hKey, valName.c_str());
            RegCloseKey(hKey);
        }
    }

    inline bool SaveVerifiedSession(const std::string& username, const std::string& password) {
        if (username.empty() || password.empty()) return false;
        if (username.find('\n') != std::string::npos || password.find('\n') != std::string::npos) return false;

        std::string hwid = GetMachineHWID();
        std::string plain = skCrypt("VXS2\n").decrypt() + hwid + "\n" + username + "\n" + password;
        std::vector<BYTE> entropy = BuildSessionEntropy(hwid);

        DATA_BLOB inBlob{ static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE*>(&plain[0]) };
        DATA_BLOB entBlob{ static_cast<DWORD>(entropy.size()), entropy.data() };
        DATA_BLOB outBlob{ 0, nullptr };

        BOOL ok = CryptProtectData(&inBlob, nullptr, &entBlob, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outBlob);
        SecureZeroMemory(&plain[0], plain.size());
        SecureZeroMemory(entropy.data(), entropy.size());
        if (!ok || !outBlob.pbData || outBlob.cbData == 0) {
            if (outBlob.pbData) LocalFree(outBlob.pbData);
            return false;
        }

        std::wstring subKey = skCryptW("Software\\VOptimizer");
        std::wstring valName = skCryptW("SessionBlob");
        HKEY hKey = nullptr;
        LSTATUS regSt = ERROR_ACCESS_DENIED;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, subKey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
            regSt = RegSetValueExW(hKey, valName.c_str(), 0, REG_BINARY, outBlob.pbData, outBlob.cbData);
            RegCloseKey(hKey);
        }
        SecureZeroMemory(outBlob.pbData, outBlob.cbData);
        LocalFree(outBlob.pbData);
        return (regSt == ERROR_SUCCESS);
    }

    inline bool LoadVerifiedSession(std::string& outUser, std::string& outPass) {
        outUser.clear();
        outPass.clear();

        std::wstring subKey = skCryptW("Software\\VOptimizer");
        std::wstring valName = skCryptW("SessionBlob");
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, subKey.c_str(), 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
            return false;
        }
        DWORD type = 0;
        DWORD cb = 0;
        if (RegQueryValueExW(hKey, valName.c_str(), nullptr, &type, nullptr, &cb) != ERROR_SUCCESS || type != REG_BINARY || cb == 0 || cb > 16384) {
            RegCloseKey(hKey);
            return false;
        }
        std::vector<BYTE> enc(cb);
        if (RegQueryValueExW(hKey, valName.c_str(), nullptr, &type, enc.data(), &cb) != ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return false;
        }
        RegCloseKey(hKey);

        std::string curHwid = GetMachineHWID();
        std::vector<BYTE> entropy = BuildSessionEntropy(curHwid);
        DATA_BLOB inBlob{ cb, enc.data() };
        DATA_BLOB entBlob{ static_cast<DWORD>(entropy.size()), entropy.data() };
        DATA_BLOB outBlob{ 0, nullptr };

        BOOL ok = CryptUnprotectData(&inBlob, nullptr, &entBlob, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outBlob);
        SecureZeroMemory(entropy.data(), entropy.size());
        if (!ok || !outBlob.pbData || outBlob.cbData == 0) {
            if (outBlob.pbData) LocalFree(outBlob.pbData);
            return false;
        }

        std::string plain(reinterpret_cast<const char*>(outBlob.pbData), outBlob.cbData);
        SecureZeroMemory(outBlob.pbData, outBlob.cbData);
        LocalFree(outBlob.pbData);

        bool valid = false;
        size_t p1 = plain.find('\n');
        size_t p2 = (p1 != std::string::npos) ? plain.find('\n', p1 + 1) : std::string::npos;
        size_t p3 = (p2 != std::string::npos) ? plain.find('\n', p2 + 1) : std::string::npos;
        if (p1 != std::string::npos && p2 != std::string::npos && p3 != std::string::npos) {
            std::string magic = plain.substr(0, p1);
            std::string hwid = plain.substr(p1 + 1, p2 - (p1 + 1));
            std::string usr = plain.substr(p2 + 1, p3 - (p2 + 1));
            std::string pwd = plain.substr(p3 + 1);
            if (magic == skCrypt("VXS2").decrypt() && hwid == curHwid && !usr.empty() && !pwd.empty()) {
                outUser = std::move(usr);
                outPass = std::move(pwd);
                valid = true;
            }
        }
        SecureZeroMemory(&plain[0], plain.size());
        return valid;
    }

    inline VerifyResult VerifyWithServer(const std::string& username, const std::string& password) {
        VerifyResult result;
        std::wstring serverUrl = GetServerUrl();
        std::string hwid = GetMachineHWID();

        if (serverUrl.empty()) {
            result.success = false;
            result.message = skCrypt("License server endpoint is not configured.");
            return result;
        }

        bool isHttps = (serverUrl.rfind(L"https://", 0) == 0);
        if (!isHttps) {
            result.success = false;
            result.message = skCrypt("Insecure license endpoint rejected.");
            return result;
        }
        std::wstring host;
        std::wstring reqPath = skCryptW("/api/verify");
        INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;

        size_t prefixLen = 8;
        std::wstring stripped = serverUrl.substr(prefixLen);
        size_t slashPos = stripped.find(L'/');
        if (slashPos != std::wstring::npos) {
            host = stripped.substr(0, slashPos);
            std::wstring extraPath = stripped.substr(slashPos);
            if (!extraPath.empty() && extraPath != L"/") {
                reqPath = extraPath + reqPath;
            }
        } else {
            host = stripped;
        }

        size_t colonPos = host.find(L':');
        if (colonPos != std::wstring::npos) {
            std::wstring portStr = host.substr(colonPos + 1);
            host = host.substr(0, colonPos);
            port = (INTERNET_PORT)_wtoi(portStr.c_str());
        }

        std::wstring ua = skCryptW("V-Optimizer-Client/2.0");
        HINTERNET hInternet = InternetOpenW(ua.c_str(), INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
        if (!hInternet) {
            result.success = false;
            result.networkError = true;
            result.message = skCrypt("Failed to initialize network client.");
            return result;
        }

        DWORD timeoutMs = 8000;
        InternetSetOptionW(hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, &timeoutMs, sizeof(timeoutMs));
        InternetSetOptionW(hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeoutMs, sizeof(timeoutMs));

        HINTERNET hConnect = InternetConnectW(hInternet, host.c_str(), port, nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
        if (!hConnect) {
            InternetCloseHandle(hInternet);
            result.success = false;
            result.networkError = true;
            result.message = skCrypt("Cannot connect to license server. Check connection.");
            return result;
        }

        DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE;
        HINTERNET hRequest = HttpOpenRequestW(hConnect, L"POST", reqPath.c_str(), nullptr, nullptr, nullptr, flags, 0);
        if (!hRequest) {
            InternetCloseHandle(hConnect);
            InternetCloseHandle(hInternet);
            result.success = false;
            result.networkError = true;
            result.message = skCrypt("Failed to open verification request.");
            return result;
        }

        std::string kUser = skCrypt("{\"username\":\"");
        std::string kPass = skCrypt("\",\"password\":\"");
        std::string kHwid = skCrypt("\",\"hwid\":\"");
        std::string kEnd  = skCrypt("\"}");
        std::string jsonBody = kUser + EscapeJson(username) + kPass + EscapeJson(password) + kHwid + EscapeJson(hwid) + kEnd;
        std::wstring headers = skCryptW("Content-Type: application/json\r\n");

        BOOL sent = HttpSendRequestW(hRequest, headers.c_str(), (DWORD)headers.length(), (LPVOID)jsonBody.c_str(), (DWORD)jsonBody.length());
        SecureZeroMemory(&jsonBody[0], jsonBody.size());
        if (!sent) {
            InternetCloseHandle(hRequest);
            InternetCloseHandle(hConnect);
            InternetCloseHandle(hInternet);
            result.success = false;
            result.networkError = true;
            result.message = skCrypt("Authentication request failed to reach server.");
            return result;
        }

        DWORD httpStatus = 0;
        DWORD statusLen = sizeof(httpStatus);
        HttpQueryInfoW(hRequest, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &httpStatus, &statusLen, nullptr);

        std::string responseBody;
        char buffer[4096];
        DWORD bytesRead = 0;
        while (InternetReadFile(hRequest, buffer, sizeof(buffer) - 1, &bytesRead) && bytesRead > 0) {
            buffer[bytesRead] = 0;
            responseBody.append(buffer, bytesRead);
        }

        InternetCloseHandle(hRequest);
        InternetCloseHandle(hConnect);
        InternetCloseHandle(hInternet);

        if (httpStatus == 0 || httpStatus >= 500) {
            result.networkError = (httpStatus == 0 || httpStatus == 502 || httpStatus == 503 || httpStatus == 504);
        }

        result.reason = ExtractJsonStrField(responseBody, skCrypt("reason").decrypt());
        result.message = ExtractJsonStrField(responseBody, skCrypt("message").decrypt());

        bool hasSuccessTrue = (responseBody.find(skCrypt("\"success\":true").decrypt()) != std::string::npos ||
                               responseBody.find(skCrypt("\"success\": true").decrypt()) != std::string::npos);
        bool hasSuccessFalse = (responseBody.find(skCrypt("\"success\":false").decrypt()) != std::string::npos ||
                                responseBody.find(skCrypt("\"success\": false").decrypt()) != std::string::npos);

        result.success = (httpStatus == 200 && hasSuccessTrue && !hasSuccessFalse && result.reason.empty());

        if (result.message.empty()) {
            result.message = result.success
                ? std::string(skCrypt("Authentication successful."))
                : std::string(skCrypt("License authentication rejected."));
        }

        return result;
    }
}
