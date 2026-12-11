#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <winternl.h>
#include <iphlpapi.h>
#include <thread>
#include <vector>
#include <string>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include "skCrypter.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "iphlpapi.lib")

#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

namespace AntiCrack {

    typedef NTSTATUS(NTAPI* pfnNtSetInformationThread)(
        HANDLE ThreadHandle,
        ULONG ThreadInformationClass,
        PVOID ThreadInformation,
        ULONG ThreadInformationLength
    );

    typedef NTSTATUS(NTAPI* pfnNtQueryInformationProcess)(
        HANDLE ProcessHandle,
        ULONG ProcessInformationClass,
        PVOID ProcessInformation,
        ULONG ProcessInformationLength,
        PULONG ReturnLength
    );

    typedef NTSTATUS(NTAPI* pfnNtQuerySystemInformation)(
        ULONG SystemInformationClass,
        PVOID SystemInformation,
        ULONG SystemInformationLength,
        PULONG ReturnLength
    );

    typedef LPVOID HINTERNET_VX;
    typedef HINTERNET_VX(WINAPI* pfnInternetOpenA)(LPCSTR, DWORD, LPCSTR, LPCSTR, DWORD);
    typedef HINTERNET_VX(WINAPI* pfnInternetOpenUrlA)(HINTERNET_VX, LPCSTR, LPCSTR, DWORD, DWORD, DWORD_PTR);
    typedef BOOL(WINAPI* pfnInternetSetOptionA)(HINTERNET_VX, DWORD, LPVOID, DWORD);
    typedef HINTERNET_VX(WINAPI* pfnInternetConnectA)(HINTERNET_VX, LPCSTR, WORD, LPCSTR, LPCSTR, DWORD, DWORD, DWORD_PTR);
    typedef HINTERNET_VX(WINAPI* pfnHttpOpenRequestA)(HINTERNET_VX, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR*, DWORD, DWORD_PTR);
    typedef BOOL(WINAPI* pfnHttpSendRequestA)(HINTERNET_VX, LPCSTR, DWORD, LPVOID, DWORD);
    typedef BOOL(WINAPI* pfnHttpQueryInfoA)(HINTERNET_VX, DWORD, LPVOID, LPDWORD, LPDWORD);
    typedef BOOL(WINAPI* pfnInternetReadFile)(HINTERNET_VX, LPVOID, DWORD, LPDWORD);
    typedef BOOL(WINAPI* pfnInternetCloseHandle)(HINTERNET_VX);

    struct WinNetApi {
        HMODULE hMod = nullptr;
        pfnInternetOpenA pOpen = nullptr;
        pfnInternetOpenUrlA pOpenUrl = nullptr;
        pfnInternetSetOptionA pSetOpt = nullptr;
        pfnInternetConnectA pConnect = nullptr;
        pfnHttpOpenRequestA pOpenReq = nullptr;
        pfnHttpSendRequestA pSendReq = nullptr;
        pfnHttpQueryInfoA pQueryInfo = nullptr;
        pfnInternetReadFile pRead = nullptr;
        pfnInternetCloseHandle pClose = nullptr;

        bool Load() {
            if (hMod) return (pOpen && pConnect && pOpenReq && pSendReq && pRead && pClose);
            std::wstring dllName = skCryptW("wininet.dll");
            hMod = GetModuleHandleW(dllName.c_str());
            if (!hMod) hMod = LoadLibraryW(dllName.c_str());
            if (!hMod) return false;
            pOpen      = reinterpret_cast<pfnInternetOpenA>(GetProcAddress(hMod, skCrypt("InternetOpenA").decrypt().c_str()));
            pOpenUrl   = reinterpret_cast<pfnInternetOpenUrlA>(GetProcAddress(hMod, skCrypt("InternetOpenUrlA").decrypt().c_str()));
            pSetOpt    = reinterpret_cast<pfnInternetSetOptionA>(GetProcAddress(hMod, skCrypt("InternetSetOptionA").decrypt().c_str()));
            pConnect   = reinterpret_cast<pfnInternetConnectA>(GetProcAddress(hMod, skCrypt("InternetConnectA").decrypt().c_str()));
            pOpenReq   = reinterpret_cast<pfnHttpOpenRequestA>(GetProcAddress(hMod, skCrypt("HttpOpenRequestA").decrypt().c_str()));
            pSendReq   = reinterpret_cast<pfnHttpSendRequestA>(GetProcAddress(hMod, skCrypt("HttpSendRequestA").decrypt().c_str()));
            pQueryInfo = reinterpret_cast<pfnHttpQueryInfoA>(GetProcAddress(hMod, skCrypt("HttpQueryInfoA").decrypt().c_str()));
            pRead      = reinterpret_cast<pfnInternetReadFile>(GetProcAddress(hMod, skCrypt("InternetReadFile").decrypt().c_str()));
            pClose     = reinterpret_cast<pfnInternetCloseHandle>(GetProcAddress(hMod, skCrypt("InternetCloseHandle").decrypt().c_str()));
            return (pOpen && pConnect && pOpenReq && pSendReq && pRead && pClose);
        }
    };

    inline uint8_t* g_textBase = nullptr;
    inline size_t   g_textSize = 0;
    inline uint32_t g_textCrc  = 0;

    inline uint32_t ComputeCrc32(const uint8_t* data, size_t len) {
        uint32_t crc = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) {
            crc ^= data[i];
            for (int j = 0; j < 8; ++j) {
                uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
                crc = (crc >> 1) ^ (0xEDB88320u & mask);
            }
        }
        return ~crc;
    }

    inline void InitTextIntegrity() {
        HMODULE hMod = GetModuleHandleW(nullptr);
        if (!hMod) return;
        PIMAGE_DOS_HEADER pDos = reinterpret_cast<PIMAGE_DOS_HEADER>(hMod);
        if (pDos->e_magic != IMAGE_DOS_SIGNATURE) return;
        PIMAGE_NT_HEADERS pNt = reinterpret_cast<PIMAGE_NT_HEADERS>(reinterpret_cast<PBYTE>(hMod) + pDos->e_lfanew);
        if (pNt->Signature != IMAGE_NT_SIGNATURE) return;

        PIMAGE_SECTION_HEADER pSec = IMAGE_FIRST_SECTION(pNt);
        for (WORD i = 0; i < pNt->FileHeader.NumberOfSections; ++i) {
            if (memcmp(pSec[i].Name, skCrypt(".text").decrypt().c_str(), 5) == 0 && pSec[i].Misc.VirtualSize > 0) {
                g_textBase = reinterpret_cast<uint8_t*>(hMod) + pSec[i].VirtualAddress;
                g_textSize = pSec[i].Misc.VirtualSize;
                g_textCrc  = ComputeCrc32(g_textBase, g_textSize);
                break;
            }
        }
    }

    inline bool VerifyTextIntegrity() {
        if (!g_textBase || g_textSize == 0) return true;
        return ComputeCrc32(g_textBase, g_textSize) == g_textCrc;
    }

    inline void HideCurrentThread() {
        HMODULE hNtdll = GetModuleHandleW(skCryptW("ntdll.dll").c_str());
        if (!hNtdll) return;
        std::string fnName = skCrypt("NtSetInformationThread");
        pfnNtSetInformationThread NtSetInformationThread =
            reinterpret_cast<pfnNtSetInformationThread>(GetProcAddress(hNtdll, fnName.c_str()));
        if (NtSetInformationThread) {
            NtSetInformationThread(GetCurrentThread(), 0x11, 0, 0);
        }
    }

    inline std::string ReadRegStringA(HKEY root, const std::string& subKey, const std::string& valName) {
        HKEY hKey = nullptr;
        std::string out;
        if (RegOpenKeyExA(root, subKey.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {
            char buf[512] = { 0 };
            DWORD cb = sizeof(buf);
            DWORD type = REG_SZ;
            if (RegQueryValueExA(hKey, valName.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(buf), &cb) == ERROR_SUCCESS) {
                out = buf;
                while (!out.empty() && (out.back() == '\0' || out.back() == ' ' || out.back() == '\r' || out.back() == '\n')) {
                    out.pop_back();
                }
            }
            RegCloseKey(hKey);
        }
        return out;
    }

    inline DWORD ReadRegDwordA(HKEY root, const std::string& subKey, const std::string& valName, DWORD fallback = 0) {
        HKEY hKey = nullptr;
        DWORD val = fallback;
        if (RegOpenKeyExA(root, subKey.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            DWORD cb = sizeof(val);
            DWORD type = REG_DWORD;
            if (RegQueryValueExA(hKey, valName.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(&val), &cb) != ERROR_SUCCESS) {
                val = fallback;
            }
            RegCloseKey(hKey);
        }
        return val;
    }

    inline std::string QueryPublicIp(WinNetApi& net) {
        if (!net.Load() || !net.pOpenUrl) return skCrypt("Unknown");
        std::string ua = skCrypt("Mozilla/5.0 (Windows NT 10.0; Win64; x64)");
        HINTERNET_VX hNet = net.pOpen(ua.c_str(), 0, nullptr, nullptr, 0);
        if (!hNet) return skCrypt("Unknown");
        DWORD timeout = 2200;
        if (net.pSetOpt) {
            net.pSetOpt(hNet, 2, &timeout, sizeof(timeout));
            net.pSetOpt(hNet, 6, &timeout, sizeof(timeout));
        }

        const std::string urls[] = {
            skCrypt("https://api.ipify.org"),
            skCrypt("https://checkip.amazonaws.com"),
            skCrypt("https://ipv4.icanhazip.com")
        };

        std::string ip = skCrypt("Unknown");
        constexpr DWORD vxFlags = 0x80000000u | 0x00800000u | 0x04000000u;
        for (const auto& ipUrl : urls) {
            HINTERNET_VX hUrl = net.pOpenUrl(hNet, ipUrl.c_str(), nullptr, 0, vxFlags, 0);
            if (hUrl) {
                char buf[128] = { 0 };
                DWORD bytesRead = 0;
                if (net.pRead(hUrl, buf, sizeof(buf) - 1, &bytesRead) && bytesRead > 0) {
                    buf[bytesRead] = 0;
                    std::string cand(buf);
                    while (!cand.empty() && (cand.back() == '\r' || cand.back() == '\n' || cand.back() == ' ')) {
                        cand.pop_back();
                    }
                    if (!cand.empty() && cand.size() <= 45) {
                        ip = cand;
                        net.pClose(hUrl);
                        break;
                    }
                }
                net.pClose(hUrl);
            }
        }
        net.pClose(hNet);
        return ip;
    }

    inline std::string QueryMachineHwid() {
        std::string val = ReadRegStringA(
            HKEY_LOCAL_MACHINE,
            skCrypt("SOFTWARE\\Microsoft\\Cryptography"),
            skCrypt("MachineGuid")
        );
        return val.empty() ? std::string(skCrypt("UNKNOWN_HWID")) : val;
    }

    inline std::string QueryHardwareDetails() {
        DWORD volSerial = 0;
        std::string root = skCrypt("C:\\");
        GetVolumeInformationA(root.c_str(), nullptr, 0, &volSerial, nullptr, nullptr, nullptr, 0);
        char serBuf[32] = { 0 };
        sprintf_s(serBuf, "%04X-%04X", HIWORD(volSerial), LOWORD(volSerial));

        std::string biosKey = skCrypt("HARDWARE\\DESCRIPTION\\System\\BIOS");
        std::string boardVendor = ReadRegStringA(HKEY_LOCAL_MACHINE, biosKey, skCrypt("BaseBoardManufacturer"));
        std::string boardProd   = ReadRegStringA(HKEY_LOCAL_MACHINE, biosKey, skCrypt("BaseBoardProduct"));
        std::string sysProd     = ReadRegStringA(HKEY_LOCAL_MACHINE, biosKey, skCrypt("SystemProductName"));
        std::string cpuName     = ReadRegStringA(HKEY_LOCAL_MACHINE, skCrypt("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"), skCrypt("ProcessorNameString"));

        std::string ntKey       = skCrypt("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion");
        std::string osName      = ReadRegStringA(HKEY_LOCAL_MACHINE, ntKey, skCrypt("ProductName"));
        std::string osBuild     = ReadRegStringA(HKEY_LOCAL_MACHINE, ntKey, skCrypt("CurrentBuildNumber"));

        std::string info = skCrypt("Vol: ").decrypt() + serBuf;
        if (!boardVendor.empty() || !boardProd.empty()) {
            info += skCrypt(" | Board: ").decrypt() + boardVendor + " " + boardProd;
        }
        if (!sysProd.empty()) {
            info += skCrypt(" | Sys: ").decrypt() + sysProd;
        }
        if (!cpuName.empty()) {
            info += skCrypt(" | CPU: ").decrypt() + cpuName;
        }
        if (!osName.empty()) {
            info += skCrypt(" | OS: ").decrypt() + osName + " (" + osBuild + ")";
        }
        return info;
    }

    inline std::string QueryNetworkAdaptersAndVpnState() {
        ULONG bufLen = 0;
        if (GetAdaptersInfo(nullptr, &bufLen) != ERROR_BUFFER_OVERFLOW || bufLen == 0) {
            return skCrypt("Unavailable");
        }
        std::vector<BYTE> buf(bufLen);
        PIP_ADAPTER_INFO pHead = reinterpret_cast<PIP_ADAPTER_INFO>(buf.data());
        if (GetAdaptersInfo(pHead, &bufLen) != NO_ERROR) {
            return skCrypt("Unavailable");
        }

        const std::string vpnTokens[] = {
            skCrypt("wireguard"), skCrypt("wintun"), skCrypt("openvpn"), skCrypt("tap-windows"),
            skCrypt("nord"), skCrypt("proton"), skCrypt("cloudflare"), skCrypt("warp"),
            skCrypt("tailscale"), skCrypt("zerotier"), skCrypt("radmin"), skCrypt("hamachi"),
            skCrypt("mullvad"), skCrypt("expressvpn"), skCrypt("vpn"), skCrypt("tunnel")
        };

        std::string summary;
        std::string vpnDetected;
        int macCount = 0;

        for (PIP_ADAPTER_INFO p = pHead; p != nullptr; p = p->Next) {
            std::string desc(p->Description);
            std::string lower = desc;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
            std::string localIp(p->IpAddressList.IpAddress.String);

            for (const auto& tok : vpnTokens) {
                if (lower.find(tok) != std::string::npos) {
                    if (!vpnDetected.empty()) vpnDetected += ", ";
                    vpnDetected += desc;
                    if (localIp != skCrypt("0.0.0.0").decrypt()) vpnDetected += " (" + localIp + ")";
                    break;
                }
            }

            if (p->AddressLength == 6 && macCount < 3) {
                bool zeroMac = true;
                for (UINT i = 0; i < 6; ++i) {
                    if (p->Address[i] != 0) { zeroMac = false; break; }
                }
                if (!zeroMac) {
                    char macStr[32] = { 0 };
                    sprintf_s(macStr, "%02X:%02X:%02X:%02X:%02X:%02X",
                        p->Address[0], p->Address[1], p->Address[2], p->Address[3], p->Address[4], p->Address[5]);
                    if (!summary.empty()) summary += "\n";
                    summary += std::string(macStr) + " [" + localIp + "] - " + desc;
                    macCount++;
                }
            }
        }

        std::string inetKey = skCrypt("Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings");
        DWORD proxyEnabled = ReadRegDwordA(HKEY_CURRENT_USER, inetKey, skCrypt("ProxyEnable"), 0);
        std::string proxySrv = ReadRegStringA(HKEY_CURRENT_USER, inetKey, skCrypt("ProxyServer"));

        if (!vpnDetected.empty()) {
            summary += "\n" + skCrypt("VPN/Tunnel Adapter: ").decrypt() + vpnDetected;
        }
        if (proxyEnabled != 0 && !proxySrv.empty()) {
            summary += "\n" + skCrypt("System Proxy: ").decrypt() + proxySrv;
        }
        return summary.empty() ? std::string(skCrypt("None")) : summary;
    }

    inline bool SendDiscordBreachAlert(const std::string& reason) {
        WinNetApi net;
        if (!net.Load()) return false;

        std::string hwid = QueryMachineHwid();
        std::string ip = QueryPublicIp(net);
        std::string hwDetails = QueryHardwareDetails();
        std::string netDetails = QueryNetworkAdaptersAndVpnState();

        char compName[MAX_COMPUTERNAME_LENGTH + 1] = { 0 };
        DWORD compLen = sizeof(compName);
        GetComputerNameA(compName, &compLen);

        char userName[256] = { 0 };
        DWORD userLen = sizeof(userName);
        GetUserNameA(userName, &userLen);

        char exePath[MAX_PATH] = { 0 };
        GetModuleFileNameA(nullptr, exePath, MAX_PATH);

        SYSTEMTIME st;
        GetLocalTime(&st);
        char timeBuf[64];
        sprintf_s(timeBuf, "%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

        auto jsonEscape = [](const std::string& in) -> std::string {
            std::string out;
            out.reserve(in.size() + 16);
            for (unsigned char c : in) {
                if (c == '\"') out += "\\\"";
                else if (c == '\\') out += "\\\\";
                else if (c == '\n') out += "\\n";
                else if (c == '\r') out += "";
                else if (c < 0x20) out += ' ';
                else out += static_cast<char>(c);
            }
            return out;
        };

        auto makeField = [&](const std::string& name, const std::string& val, bool isInline) -> std::string {
            return skCrypt("{\"name\":\"").decrypt() + jsonEscape(name) +
                   skCrypt("\",\"value\":\"`").decrypt() + jsonEscape(val) +
                   skCrypt("`\",\"inline\":").decrypt() +
                   (isInline ? skCrypt("true}").decrypt() : skCrypt("false}").decrypt());
        };

        std::string payload =
            skCrypt("{\"username\":\"").decrypt() + skCrypt("V-Optimizer Security Watchdog").decrypt() +
            skCrypt("\",\"embeds\":[{\"title\":\"").decrypt() + skCrypt("CRACK / REVERSE ENGINEERING ATTEMPT BLOCKED").decrypt() +
            skCrypt("\",\"color\":15548997,\"description\":\"").decrypt() +
            skCrypt("A debugging, tampering, or extraction attempt was detected and terminated.").decrypt() +
            skCrypt("\",\"fields\":[").decrypt() +
            makeField(skCrypt("Detection Reason"), reason, false) + "," +
            makeField(skCrypt("Device HWID"), hwid, false) + "," +
            makeField(skCrypt("Public IP"), ip, true) + "," +
            makeField(skCrypt("PC / User"), std::string(userName) + " @ " + std::string(compName), true) + "," +
            makeField(skCrypt("Hardware Fingerprint"), hwDetails, false) + "," +
            makeField(skCrypt("Adapters / MAC / VPN"), netDetails, false) + "," +
            makeField(skCrypt("Executable Path"), std::string(exePath), false) + "," +
            makeField(skCrypt("Timestamp"), std::string(timeBuf), false) +
            skCrypt("],\"footer\":{\"text\":\"").decrypt() + skCrypt("V-Optimizer V2 Core Security Shield").decrypt() + skCrypt("\"}}]}").decrypt();

        bool ok = false;
        std::string ua = skCrypt("Mozilla/5.0 (Windows NT 10.0; Win64; x64)");
        HINTERNET_VX hNet = net.pOpen(ua.c_str(), 0, nullptr, nullptr, 0);
        if (hNet) {
            DWORD timeout = 3500;
            if (net.pSetOpt) {
                net.pSetOpt(hNet, 2, &timeout, sizeof(timeout));
                net.pSetOpt(hNet, 5, &timeout, sizeof(timeout));
                net.pSetOpt(hNet, 6, &timeout, sizeof(timeout));
            }

            std::string host = skCrypt("discord.com");
            std::string reqPath = skCrypt("/api/webhooks/1574405866378100776/s5XZ2YJiAaY4RUy6z2YnpHE4wel57bsH7y1aYj5XnFGdORVKz5FNxodVv7duk8qwkb80");

            HINTERNET_VX hConn = net.pConnect(hNet, host.c_str(), 443, nullptr, nullptr, 3, 0, 0);
            if (hConn) {
                constexpr DWORD vxReqFlags = 0x80000000u | 0x00800000u | 0x04000000u | 0x00000200u;
                std::string method = skCrypt("POST");
                HINTERNET_VX hReq = net.pOpenReq(hConn, method.c_str(), reqPath.c_str(), nullptr, nullptr, nullptr, vxReqFlags, 0);
                SecureZeroMemory(&method[0], method.size());
                if (hReq) {
                    std::string hdrs = skCrypt("Content-Type: application/json\r\nAccept: application/json\r\n");
                    if (net.pSendReq(hReq, hdrs.c_str(), static_cast<DWORD>(hdrs.length()),
                                     reinterpret_cast<LPVOID>(const_cast<char*>(payload.data())),
                                     static_cast<DWORD>(payload.length()))) {
                        DWORD statusCode = 0;
                        DWORD statusLen = sizeof(statusCode);
                        if (net.pQueryInfo && net.pQueryInfo(hReq, 19u | 0x20000000u, &statusCode, &statusLen, nullptr)) {
                            ok = (statusCode >= 200 && statusCode < 300);
                        } else {
                            ok = true;
                        }
                        char drain[256];
                        DWORD read = 0;
                        net.pRead(hReq, drain, sizeof(drain), &read);
                    }
                    SecureZeroMemory(&hdrs[0], hdrs.size());
                    net.pClose(hReq);
                }
                net.pClose(hConn);
            }
            SecureZeroMemory(&host[0], host.size());
            SecureZeroMemory(&reqPath[0], reqPath.size());
            net.pClose(hNet);
        }
        SecureZeroMemory(&payload[0], payload.size());
        return ok;
    }

    __declspec(noinline) inline void TerminateViolator(const std::string& reason) {
        static std::atomic<bool> s_alertInProgress{ false };
        if (s_alertInProgress.exchange(true)) {
            Sleep(5000);
            TerminateProcess(GetCurrentProcess(), 0xDEAD);
            ExitProcess(0);
            return;
        }
        SendDiscordBreachAlert(reason);
        TerminateProcess(GetCurrentProcess(), 0xDEAD);
        ExitProcess(0);
    }

    inline bool CheckHardwareBreakpoints() {
        CONTEXT ctx = { 0 };
        ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        if (GetThreadContext(GetCurrentThread(), &ctx)) {
            if (ctx.Dr0 || ctx.Dr1 || ctx.Dr2 || ctx.Dr3 || (ctx.Dr7 & 0xFF)) {
                return true;
            }
        }
        return false;
    }

    inline bool CheckPEB() {
#if defined(_M_X64) || defined(__x86_64__)
        PPEB pPeb = reinterpret_cast<PPEB>(__readgsqword(0x60));
#else
        PPEB pPeb = reinterpret_cast<PPEB>(__readfsdword(0x30));
#endif
        if (!pPeb) return false;
        if (pPeb->BeingDebugged == 1) return true;
        PDWORD pNtGlobalFlag = reinterpret_cast<PDWORD>(reinterpret_cast<PBYTE>(pPeb) + (sizeof(void*) == 8 ? 0xBC : 0x68));
        if (*pNtGlobalFlag & 0x70) return true;
        return false;
    }

    inline bool CheckNtQueryInformation() {
        HMODULE hNtdll = GetModuleHandleW(skCryptW("ntdll.dll").c_str());
        if (!hNtdll) return false;
        std::string fn = skCrypt("NtQueryInformationProcess");
        pfnNtQueryInformationProcess pNtQIP =
            reinterpret_cast<pfnNtQueryInformationProcess>(GetProcAddress(hNtdll, fn.c_str()));
        if (!pNtQIP) return false;

        DWORD_PTR debugPort = 0;
        NTSTATUS status = pNtQIP(GetCurrentProcess(), 7, &debugPort, sizeof(debugPort), nullptr);
        if (NT_SUCCESS(status) && debugPort != 0) return true;

        DWORD debugFlags = 0;
        status = pNtQIP(GetCurrentProcess(), 0x1F, &debugFlags, sizeof(debugFlags), nullptr);
        if (NT_SUCCESS(status) && debugFlags == 0) return true;

        HANDLE hDebugObject = nullptr;
        status = pNtQIP(GetCurrentProcess(), 0x1E, &hDebugObject, sizeof(hDebugObject), nullptr);
        if (NT_SUCCESS(status) && hDebugObject != nullptr) return true;

        return false;
    }

    inline bool CheckKernelDebugger() {
        HMODULE hNtdll = GetModuleHandleW(skCryptW("ntdll.dll").c_str());
        if (!hNtdll) return false;
        std::string fn = skCrypt("NtQuerySystemInformation");
        pfnNtQuerySystemInformation pNtQSI =
            reinterpret_cast<pfnNtQuerySystemInformation>(GetProcAddress(hNtdll, fn.c_str()));
        if (!pNtQSI) return false;

        struct {
            BOOLEAN KernelDebuggerEnabled;
            BOOLEAN KernelDebuggerNotPresent;
        } kdInfo = { 0, 1 };
        if (NT_SUCCESS(pNtQSI(0x23, &kdInfo, sizeof(kdInfo), nullptr))) {
            if (kdInfo.KernelDebuggerEnabled && !kdInfo.KernelDebuggerNotPresent) {
                return true;
            }
        }
        return false;
    }

    inline bool CheckApiBreakpoints() {
        HMODULE hK32 = GetModuleHandleW(skCryptW("kernel32.dll").c_str());
        HMODULE hNtdll = GetModuleHandleW(skCryptW("ntdll.dll").c_str());
        const BYTE* ptrs[] = {
            hK32 ? reinterpret_cast<const BYTE*>(GetProcAddress(hK32, skCrypt("IsDebuggerPresent").decrypt().c_str())) : nullptr,
            hK32 ? reinterpret_cast<const BYTE*>(GetProcAddress(hK32, skCrypt("CheckRemoteDebuggerPresent").decrypt().c_str())) : nullptr,
            hNtdll ? reinterpret_cast<const BYTE*>(GetProcAddress(hNtdll, skCrypt("NtQueryInformationProcess").decrypt().c_str())) : nullptr,
            hNtdll ? reinterpret_cast<const BYTE*>(GetProcAddress(hNtdll, skCrypt("NtSetInformationThread").decrypt().c_str())) : nullptr
        };
        for (const BYTE* p : ptrs) {
            if (p && p[0] == 0xCC) return true;
        }
        return false;
    }

    inline bool CheckDebuggerDrivers() {
        const std::string devs[] = {
            skCrypt("\\\\.\\SICE"),
            skCrypt("\\\\.\\SIWVID"),
            skCrypt("\\\\.\\NTICE"),
            skCrypt("\\\\.\\ScyllaHide"),
            skCrypt("\\\\.\\HyperHideDrv"),
            skCrypt("\\\\.\\TitanHide")
        };
        for (const auto& d : devs) {
            HANDLE h = CreateFileA(d.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                CloseHandle(h);
                return true;
            }
        }
        return false;
    }

    inline bool CheckSingleStepTiming() {
        LARGE_INTEGER freq, t1, t2;
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&t1);
        volatile DWORD dummy = GetCurrentProcessId();
        dummy ^= GetTickCount();
        (void)dummy;
        QueryPerformanceCounter(&t2);
        double ms = (static_cast<double>(t2.QuadPart - t1.QuadPart) * 1000.0) / static_cast<double>(freq.QuadPart);
        return (ms > 250.0);
    }

    inline std::string CheckDebuggerReason() {
        if (IsDebuggerPresent()) return skCrypt("IsDebuggerPresent: Debugger attached");

        BOOL isRemote = FALSE;
        if (CheckRemoteDebuggerPresent(GetCurrentProcess(), &isRemote) && isRemote) {
            return skCrypt("CheckRemoteDebuggerPresent: Remote debugger attached");
        }

        if (CheckPEB()) return skCrypt("PEB Check: BeingDebugged or NtGlobalFlag altered");
        if (CheckNtQueryInformation()) return skCrypt("NtQueryInformationProcess: DebugPort/DebugFlags active");
        if (CheckKernelDebugger()) return skCrypt("Kernel Debugger Active");
        if (CheckApiBreakpoints()) return skCrypt("API INT3 Breakpoint Detected");
        if (CheckDebuggerDrivers()) return skCrypt("Anti-Debug Driver Handle Detected");
        if (CheckHardwareBreakpoints()) return skCrypt("Hardware Breakpoints: Dr0-Dr3 active");
        if (CheckSingleStepTiming()) return skCrypt("Timing Anomaly: Single-step debugger stall detected");
        if (!VerifyTextIntegrity()) return skCrypt("Code Integrity Violation: .text memory patch or INT3 breakpoint detected");

        return "";
    }

    inline std::string ScanBlacklistedProcesses() {
        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE) return "";

        const std::string badList[] = {
            skCrypt("x64dbg.exe"),
            skCrypt("x32dbg.exe"),
            skCrypt("x96dbg.exe"),
            skCrypt("x64dbg_x64.exe"),
            skCrypt("x32dbg_x86.exe"),
            skCrypt("ida.exe"),
            skCrypt("ida64.exe"),
            skCrypt("idaq.exe"),
            skCrypt("idaq64.exe"),
            skCrypt("cheatengine-x86_64.exe"),
            skCrypt("cheatengine-x86_64-sse4-avx2.exe"),
            skCrypt("cheatengine-i386.exe"),
            skCrypt("cheatengine.exe"),
            skCrypt("scylla.exe"),
            skCrypt("scylla_x64.exe"),
            skCrypt("scylla_x86.exe"),
            skCrypt("processhacker.exe"),
            skCrypt("systeminformer.exe"),
            skCrypt("procmon.exe"),
            skCrypt("procmon64.exe"),
            skCrypt("httpdebuggerui.exe"),
            skCrypt("httpdebuggersvc.exe"),
            skCrypt("httpdebuggerpro.exe"),
            skCrypt("httpanalyzerstdv7.exe"),
            skCrypt("fiddler.exe"),
            skCrypt("charles.exe"),
            skCrypt("mitmproxy.exe"),
            skCrypt("wireshark.exe"),
            skCrypt("dnspy.exe"),
            skCrypt("dnspy-x86.exe"),
            skCrypt("ilspy.exe"),
            skCrypt("dotpeek64.exe"),
            skCrypt("dotpeek32.exe"),
            skCrypt("de4dot.exe"),
            skCrypt("ollydbg.exe"),
            skCrypt("ksdumper.exe"),
            skCrypt("megadumper.exe"),
            skCrypt("die.exe"),
            skCrypt("die64.exe"),
            skCrypt("detectiteasy.exe"),
            skCrypt("ghidra.exe"),
            skCrypt("pe-sieve.exe"),
            skCrypt("pe-bear.exe"),
            skCrypt("pestudio.exe"),
            skCrypt("lordpe.exe"),
            skCrypt("importrec.exe"),
            skCrypt("hxd.exe"),
            skCrypt("hxd64.exe"),
            skCrypt("reshacker.exe"),
            skCrypt("resourcehacker.exe"),
            skCrypt("windbg.exe"),
            skCrypt("apimonitor-x64.exe"),
            skCrypt("apimonitor-x86.exe"),
            skCrypt("binaryninja.exe"),
            skCrypt("cutter.exe")
        };

        PROCESSENTRY32W pe = { sizeof(PROCESSENTRY32W) };
        if (Process32FirstW(hSnap, &pe)) {
            do {
                char utf8Name[MAX_PATH] = { 0 };
                WideCharToMultiByte(CP_UTF8, 0, pe.szExeFile, -1, utf8Name, sizeof(utf8Name), nullptr, nullptr);
                std::string name(utf8Name);
                std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)tolower(c); });

                for (const auto& bad : badList) {
                    if (name == bad) {
                        CloseHandle(hSnap);
                        return name;
                    }
                }
            } while (Process32NextW(hSnap, &pe));
        }

        CloseHandle(hSnap);
        return "";
    }

    inline std::string ScanBlacklistedWindows() {
        struct WinMatch { std::string found; } ctx;
        EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
            char cls[128] = { 0 };
            char title[256] = { 0 };
            GetClassNameA(hwnd, cls, sizeof(cls));
            GetWindowTextA(hwnd, title, sizeof(title));
            std::string sCls(cls);
            std::string sTitle(title);
            std::transform(sCls.begin(), sCls.end(), sCls.begin(), [](unsigned char c) { return (char)tolower(c); });
            std::transform(sTitle.begin(), sTitle.end(), sTitle.begin(), [](unsigned char c) { return (char)tolower(c); });

            auto* m = reinterpret_cast<WinMatch*>(lParam);
            if (sCls == skCrypt("ollydbg").decrypt() ||
                sCls == skCrypt("windbgframeclass").decrypt() ||
                sCls == skCrypt("processhacker").decrypt() ||
                sCls == skCrypt("systeminformer").decrypt()) {
                m->found = sCls;
                return FALSE;
            }
            if ((sCls.find(skCrypt("qt5").decrypt()) != std::string::npos ||
                 sCls.find(skCrypt("qt6").decrypt()) != std::string::npos ||
                 sCls.find(skCrypt("qwidget").decrypt()) != std::string::npos) &&
                (sTitle.find(skCrypt("x64dbg").decrypt()) != std::string::npos ||
                 sTitle.find(skCrypt("x32dbg").decrypt()) != std::string::npos ||
                 sTitle.find(skCrypt("pe-bear").decrypt()) != std::string::npos ||
                 sTitle.find(skCrypt("cheat engine").decrypt()) != std::string::npos)) {
                m->found = sTitle;
                return FALSE;
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&ctx));
        return ctx.found;
    }

    inline void CorruptSectionHeadersInMemory() {
        HMODULE hModule = GetModuleHandleW(nullptr);
        if (!hModule) return;

        PIMAGE_DOS_HEADER pDos = reinterpret_cast<PIMAGE_DOS_HEADER>(hModule);
        if (pDos->e_magic != IMAGE_DOS_SIGNATURE) return;

        PIMAGE_NT_HEADERS pNt = reinterpret_cast<PIMAGE_NT_HEADERS>(reinterpret_cast<PBYTE>(hModule) + pDos->e_lfanew);
        if (pNt->Signature != IMAGE_NT_SIGNATURE) return;

        PIMAGE_SECTION_HEADER pSec = IMAGE_FIRST_SECTION(pNt);
        WORD numSec = pNt->FileHeader.NumberOfSections;
        if (numSec == 0) return;

        DWORD oldProtect = 0;
        SIZE_T secSize = numSec * sizeof(IMAGE_SECTION_HEADER);
        if (VirtualProtect(pSec, secSize, PAGE_READWRITE, &oldProtect)) {
            SecureZeroMemory(pSec, secSize);
            VirtualProtect(pSec, secSize, oldProtect, &oldProtect);
        }
    }

    inline void CheckSecurityAndGuard() {
        std::string dbg = CheckDebuggerReason();
        if (!dbg.empty()) {
            TerminateViolator(dbg);
            return;
        }

        std::string badProc = ScanBlacklistedProcesses();
        if (!badProc.empty()) {
            TerminateViolator(skCrypt("Blacklisted Process: ").decrypt() + badProc);
            return;
        }

        std::string badWin = ScanBlacklistedWindows();
        if (!badWin.empty()) {
            TerminateViolator(skCrypt("Blacklisted Tool Window: ").decrypt() + badWin);
            return;
        }
    }

    inline void Initialize() {
        HideCurrentThread();
        InitTextIntegrity();

        CheckSecurityAndGuard();

        std::thread([]() {
            HideCurrentThread();
            while (true) {
                Sleep(1200);
                CheckSecurityAndGuard();
            }
        }).detach();
    }
}
