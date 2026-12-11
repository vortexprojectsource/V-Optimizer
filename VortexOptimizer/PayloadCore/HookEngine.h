#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstring>
#include <vector>

namespace vortex::payload {

struct DecodedInsn {
    uint32_t len = 0;
    uint32_t dispOff = 0;
    uint32_t dispSize = 0;
    bool isRipRel = false;
    bool isRelCall = false; // E8 rel32
    bool isRelJmp = false;  // E9 rel32
    bool isShortJmp = false; // EB rel8 or 7x rel8 or E0..E3
    bool isCondRel32 = false; // 0F 8x rel32
    bool valid = false;
};

inline DecodedInsn DecodeX64Insn(const uint8_t* code) {
    DecodedInsn r{};
    uint32_t i = 0;
    bool op66 = false;
    bool addr67 = false;
    uint8_t rex = 0;

    // Legacy prefixes (up to 4)
    for (int p = 0; p < 5; ++p) {
        uint8_t b = code[i];
        if (b == 0x66) { op66 = true; ++i; }
        else if (b == 0x67) { addr67 = true; ++i; }
        else if (b == 0xF0 || b == 0xF2 || b == 0xF3 ||
                 b == 0x26 || b == 0x2E || b == 0x36 || b == 0x3E ||
                 b == 0x64 || b == 0x65) { ++i; }
        else break;
    }

    // Optional REX prefix in 64-bit mode
    if ((code[i] & 0xF0) == 0x40) {
        rex = code[i];
        ++i;
    }
    bool rexW = (rex & 0x08) != 0;

    uint8_t op = code[i++];
    bool twoByte = false;
    bool threeByte38 = false;
    bool threeByte3A = false;
    if (op == 0x0F) {
        twoByte = true;
        op = code[i++];
        if (op == 0x38) { threeByte38 = true; op = code[i++]; }
        else if (op == 0x3A) { threeByte3A = true; op = code[i++]; }
    }

    auto parseModRM = [&]() -> uint8_t {
        uint8_t modrm = code[i++];
        uint8_t mod = (modrm >> 6) & 3;
        uint8_t reg = (modrm >> 3) & 7;
        uint8_t rm = modrm & 7;
        if (mod != 3) {
            if (rm == 4 && !addr67) {
                uint8_t sib = code[i++];
                uint8_t base = sib & 7;
                if (mod == 0 && base == 5) {
                    r.dispOff = i;
                    r.dispSize = 4;
                    i += 4;
                }
            } else if (mod == 0 && rm == 5) {
                r.isRipRel = true;
                r.dispOff = i;
                r.dispSize = 4;
                i += 4;
            }
            if (mod == 1) {
                r.dispOff = i;
                r.dispSize = 1;
                i += 1;
            } else if (mod == 2) {
                r.dispOff = i;
                r.dispSize = 4;
                i += 4;
            }
        }
        return reg;
    };

    if (threeByte38) {
        parseModRM();
        r.len = i;
        r.valid = true;
        return r;
    }
    if (threeByte3A) {
        parseModRM();
        i += 1; // imm8
        r.len = i;
        r.valid = true;
        return r;
    }

    if (twoByte) {
        if (op >= 0x80 && op <= 0x8F) {
            r.isCondRel32 = true;
            r.dispOff = i;
            r.dispSize = 4;
            i += 4;
        } else if (op == 0x1E || op == 0x1F) {
            // ENDBR64 (F3 0F 1E FA) or multi-byte NOP (0F 1F ...)
            parseModRM();
        } else if ((op >= 0x10 && op <= 0x2F) ||
                   (op >= 0x40 && op <= 0x7F) ||
                   (op >= 0x90 && op <= 0x9F) ||
                   (op >= 0xA3 && op <= 0xAF && op != 0xA6 && op != 0xA7 && op != 0xA8 && op != 0xA9) ||
                   (op >= 0xB0 && op <= 0xBF)) {
            bool hasImm8 = (op == 0x70 || op == 0x71 || op == 0x72 || op == 0x73 ||
                            op == 0xA4 || op == 0xAC || op == 0xBA || op == 0xC2 ||
                            op == 0xC4 || op == 0xC5 || op == 0xC6);
            parseModRM();
            if (hasImm8) i += 1;
        } else if (op == 0x05 || op == 0x07 || op == 0x08 || op == 0x09 || op == 0x0B ||
                   (op >= 0xA0 && op <= 0xA2) || op == 0xA8 || op == 0xA9 || op == 0x31) {
            // No ModRM
        } else {
            // Other 0F opcodes: bail conservatively if unknown
            return r;
        }
        r.len = i;
        r.valid = (i <= 15);
        return r;
    }

    // 1-byte opcodes
    uint32_t immSize = op66 ? 2u : 4u;
    switch (op) {
    // No operands / 1-byte reg encoded
    case 0x50: case 0x51: case 0x52: case 0x53:
    case 0x54: case 0x55: case 0x56: case 0x57:
    case 0x58: case 0x59: case 0x5A: case 0x5B:
    case 0x5C: case 0x5D: case 0x5E: case 0x5F:
    case 0x90: case 0x98: case 0x99: case 0x9C: case 0x9D:
    case 0xC3: case 0xC9: case 0xCC: case 0xF4: case 0xF5: case 0xF8: case 0xF9: case 0xFC: case 0xFD:
        break;

    // ModRM without immediate
    case 0x00: case 0x01: case 0x02: case 0x03:
    case 0x08: case 0x09: case 0x0A: case 0x0B:
    case 0x10: case 0x11: case 0x12: case 0x13:
    case 0x18: case 0x19: case 0x1A: case 0x1B:
    case 0x20: case 0x21: case 0x22: case 0x23:
    case 0x28: case 0x29: case 0x2A: case 0x2B:
    case 0x30: case 0x31: case 0x32: case 0x33:
    case 0x38: case 0x39: case 0x3A: case 0x3B:
    case 0x63: case 0x84: case 0x85: case 0x86: case 0x87:
    case 0x88: case 0x89: case 0x8A: case 0x8B: case 0x8C: case 0x8D: case 0x8E: case 0x8F:
    case 0xD1: case 0xD3: case 0xFE: case 0xFF:
        parseModRM();
        break;

    // Group 1 / Group 2 / C6 / C7 with immediate
    case 0x80: case 0x82: case 0x83:
    case 0xC0: case 0xC1: case 0xC6:
        parseModRM();
        i += 1;
        break;

    case 0x81: case 0x69: case 0xC7:
        parseModRM();
        i += immSize;
        break;

    case 0x6B:
        parseModRM();
        i += 1;
        break;

    case 0xF6: {
        uint8_t reg = parseModRM();
        if (reg == 0 || reg == 1) i += 1;
        break;
    }
    case 0xF7: {
        uint8_t reg = parseModRM();
        if (reg == 0 || reg == 1) i += immSize;
        break;
    }

    // Accumulator imm
    case 0x04: case 0x0C: case 0x14: case 0x1C:
    case 0x24: case 0x2C: case 0x34: case 0x3C:
    case 0x6A: case 0xA8:
        i += 1;
        break;

    case 0x05: case 0x0D: case 0x15: case 0x1D:
    case 0x25: case 0x2D: case 0x35: case 0x3D:
    case 0x68: case 0xA9:
        i += immSize;
        break;

    // B0..B7 mov r8, imm8
    case 0xB0: case 0xB1: case 0xB2: case 0xB3:
    case 0xB4: case 0xB5: case 0xB6: case 0xB7:
        i += 1;
        break;

    // B8..BF mov r, imm32/imm64 (imm16 with 66)
    case 0xB8: case 0xB9: case 0xBA: case 0xBB:
    case 0xBC: case 0xBD: case 0xBE: case 0xBF:
        i += rexW ? 8u : immSize;
        break;

    // E8 call rel32 / E9 jmp rel32
    case 0xE8:
        r.isRelCall = true;
        r.dispOff = i;
        r.dispSize = 4;
        i += 4;
        break;
    case 0xE9:
        r.isRelJmp = true;
        r.dispOff = i;
        r.dispSize = 4;
        i += 4;
        break;

    // Short branches 70..7F, EB, E0..E3
    case 0x70: case 0x71: case 0x72: case 0x73:
    case 0x74: case 0x75: case 0x76: case 0x77:
    case 0x78: case 0x79: case 0x7A: case 0x7B:
    case 0x7C: case 0x7D: case 0x7E: case 0x7F:
    case 0xE0: case 0xE1: case 0xE2: case 0xE3:
    case 0xEB:
        r.isShortJmp = true;
        r.dispOff = i;
        r.dispSize = 1;
        i += 1;
        break;

    case 0xC2:
        i += 2;
        break;

    default:
        return r;
    }

    r.len = i;
    r.valid = (i > 0 && i <= 15);
    return r;
}

class HookEngine {
public:
    struct HookEntry {
        void* target = nullptr;
        void* detour = nullptr;
        void* trampoline = nullptr;
        uint8_t origBytes[32]{};
        uint32_t patchLen = 0;
        bool active = false;
        char name[64]{};
    };

    struct VTableEntry {
        void** slot = nullptr;
        void* original = nullptr;
        void* detour = nullptr;
        bool active = false;
        char name[64]{};
    };

    static void* UnwrapThunk(void* addr) {
        uint8_t* p = static_cast<uint8_t*>(addr);
        for (int hop = 0; hop < 6 && p; ++hop) {
            // FF 25 disp32 -> jmp qword ptr [rip + disp32]
            if (p[0] == 0xFF && p[1] == 0x25) {
                int32_t disp = 0;
                std::memcpy(&disp, p + 2, 4);
                void** ptr = reinterpret_cast<void**>(p + 6 + disp);
                if (!ptr || IsBadReadPtr(ptr, sizeof(void*))) break;
                p = static_cast<uint8_t*>(*ptr);
                continue;
            }
            // REX + FF 25 disp32 -> 48 FF 25 disp32
            if ((p[0] & 0xF0) == 0x40 && p[1] == 0xFF && p[2] == 0x25) {
                int32_t disp = 0;
                std::memcpy(&disp, p + 3, 4);
                void** ptr = reinterpret_cast<void**>(p + 7 + disp);
                if (!ptr || IsBadReadPtr(ptr, sizeof(void*))) break;
                p = static_cast<uint8_t*>(*ptr);
                continue;
            }
            // E9 rel32
            if (p[0] == 0xE9) {
                int32_t disp = 0;
                std::memcpy(&disp, p + 1, 4);
                uint8_t* next = p + 5 + disp;
                p = next;
                continue;
            }
            // 48 B8 [imm64] FF E0
            if (p[0] == 0x48 && p[1] == 0xB8 && p[10] == 0xFF && p[11] == 0xE0) {
                uint64_t next = 0;
                std::memcpy(&next, p + 2, 8);
                p = reinterpret_cast<uint8_t*>(next);
                continue;
            }
            break;
        }
        return p;
    }

    static bool IsExecutable(const void* addr) {
        if (!addr) return false;
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) return false;
        if (mbi.State != MEM_COMMIT) return false;
        const DWORD execFlags = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
        return (mbi.Protect & execFlags) != 0;
    }

    ~HookEngine() {
        RemoveAll();
    }

    bool InstallInline(const char* name, void* rawTarget, void* detour, void** outOrig, bool unwrap = true) {
        if (!rawTarget || !detour || !outOrig) return false;
        void* target = unwrap ? UnwrapThunk(rawTarget) : rawTarget;
        if (!IsExecutable(target)) return false;

        // Deduplicate by resolved target address
        for (const auto& h : m_hooks) {
            if (h.target == target && h.active) {
                *outOrig = h.trampoline;
                return true;
            }
        }

        const uint8_t* src = static_cast<const uint8_t*>(target);
        uint32_t copied = 0;
        std::vector<DecodedInsn> insns;
        while (copied < 5) {
            DecodedInsn d = DecodeX64Insn(src + copied);
            if (!d.valid || d.isShortJmp) {
                return false;
            }
            insns.push_back(d);
            copied += d.len;
            if (copied > 24) return false;
        }

        // Reserve nearby page (+/- 1.5GB) so a 5-byte E9 jump works
        uint8_t* slab = AllocNear(target, 4096);
        if (!slab) return false;

        // Layout inside slab:
        // [0..63]   Trampoline (relocated stolen bytes + FF 25 jmp back)
        // [64..127] Relay (FF 25 00000000 [detour64])
        uint8_t* tramp = slab;
        uint8_t* relay = slab + 64;

        uint32_t oldOff = 0;
        uint32_t newOff = 0;
        for (const auto& d : insns) {
            const uint8_t* oldIp = src + oldOff;
            uint8_t* newIp = tramp + newOff;
            std::memcpy(newIp, oldIp, d.len);

            if (d.isRipRel && d.dispSize == 4) {
                int32_t origDisp = 0;
                std::memcpy(&origDisp, oldIp + d.dispOff, 4);
                int64_t targetMem = reinterpret_cast<int64_t>(oldIp + d.len) + origDisp;
                int64_t newDisp = targetMem - reinterpret_cast<int64_t>(newIp + d.len);
                if (newDisp < INT32_MIN || newDisp > INT32_MAX) {
                    VirtualFree(slab, 0, MEM_RELEASE);
                    return false;
                }
                int32_t nd = static_cast<int32_t>(newDisp);
                std::memcpy(newIp + d.dispOff, &nd, 4);
            } else if ((d.isRelCall || d.isRelJmp) && d.dispSize == 4) {
                int32_t origRel = 0;
                std::memcpy(&origRel, oldIp + d.dispOff, 4);
                int64_t dest = reinterpret_cast<int64_t>(oldIp + d.len) + origRel;
                if (d.isRelCall) {
                    // Emit CALL qword ptr [rip+2]; JMP +8; dq dest
                    int64_t newRel = dest - reinterpret_cast<int64_t>(newIp + d.len);
                    if (newRel >= INT32_MIN && newRel <= INT32_MAX) {
                        int32_t nr = static_cast<int32_t>(newRel);
                        std::memcpy(newIp + d.dispOff, &nr, 4);
                    } else {
                        VirtualFree(slab, 0, MEM_RELEASE);
                        return false;
                    }
                } else {
                    int64_t newRel = dest - reinterpret_cast<int64_t>(newIp + d.len);
                    if (newRel >= INT32_MIN && newRel <= INT32_MAX) {
                        int32_t nr = static_cast<int32_t>(newRel);
                        std::memcpy(newIp + d.dispOff, &nr, 4);
                    } else {
                        VirtualFree(slab, 0, MEM_RELEASE);
                        return false;
                    }
                }
            } else if (d.isCondRel32 && d.dispSize == 4) {
                int32_t origRel = 0;
                std::memcpy(&origRel, oldIp + d.dispOff, 4);
                int64_t dest = reinterpret_cast<int64_t>(oldIp + d.len) + origRel;
                int64_t newRel = dest - reinterpret_cast<int64_t>(newIp + d.len);
                if (newRel < INT32_MIN || newRel > INT32_MAX) {
                    VirtualFree(slab, 0, MEM_RELEASE);
                    return false;
                }
                int32_t nr = static_cast<int32_t>(newRel);
                std::memcpy(newIp + d.dispOff, &nr, 4);
            }

            oldOff += d.len;
            newOff += d.len;
        }

        // Emit jump back from trampoline to target + copied
        uint64_t retAddr = reinterpret_cast<uint64_t>(src + copied);
        tramp[newOff + 0] = 0xFF;
        tramp[newOff + 1] = 0x25;
        uint32_t zero = 0;
        std::memcpy(tramp + newOff + 2, &zero, 4);
        std::memcpy(tramp + newOff + 6, &retAddr, 8);

        // Emit relay -> detour
        uint64_t detourAddr = reinterpret_cast<uint64_t>(detour);
        relay[0] = 0xFF;
        relay[1] = 0x25;
        std::memcpy(relay + 2, &zero, 4);
        std::memcpy(relay + 6, &detourAddr, 8);

        int64_t relToRelay = reinterpret_cast<int64_t>(relay) - (reinterpret_cast<int64_t>(target) + 5);
        if (relToRelay < INT32_MIN || relToRelay > INT32_MAX) {
            VirtualFree(slab, 0, MEM_RELEASE);
            return false;
        }

        HookEntry entry{};
        entry.target = target;
        entry.detour = detour;
        entry.trampoline = tramp;
        entry.patchLen = copied;
        std::memcpy(entry.origBytes, src, copied);
        strncpy_s(entry.name, sizeof(entry.name), name ? name : "hook", _TRUNCATE);

        *outOrig = tramp;

        DWORD oldProt = 0;
        if (!VirtualProtect(target, copied, PAGE_EXECUTE_READWRITE, &oldProt)) {
            VirtualFree(slab, 0, MEM_RELEASE);
            *outOrig = nullptr;
            return false;
        }

        std::vector<HANDLE> suspended = SuspendOtherThreads();
        uint8_t* dst = static_cast<uint8_t*>(target);
        dst[0] = 0xE9;
        int32_t rel32 = static_cast<int32_t>(relToRelay);
        std::memcpy(dst + 1, &rel32, 4);
        for (uint32_t k = 5; k < copied; ++k) dst[k] = 0x90;
        FlushInstructionCache(GetCurrentProcess(), target, copied);
        ResumeThreads(suspended);

        DWORD dummy = 0;
        VirtualProtect(target, copied, oldProt, &dummy);

        entry.active = true;
        m_hooks.push_back(entry);
        return true;
    }

    bool InstallVTable(const char* name, void** slot, void* detour, void** outOrig) {
        if (!slot || !detour || !outOrig) return false;
        for (const auto& vt : m_vtables) {
            if (vt.slot == slot && vt.active) {
                *outOrig = vt.original;
                return true;
            }
        }
        DWORD oldProt = 0;
        if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProt)) return false;
        void* orig = *slot;
        *outOrig = orig;
        *slot = detour;
        DWORD dummy = 0;
        VirtualProtect(slot, sizeof(void*), oldProt, &dummy);

        VTableEntry ve{};
        ve.slot = slot;
        ve.original = orig;
        ve.detour = detour;
        ve.active = true;
        strncpy_s(ve.name, sizeof(ve.name), name ? name : "vt", _TRUNCATE);
        m_vtables.push_back(ve);
        return true;
    }

    void RemoveAll(bool suspendThreads = true) {
        for (auto it = m_vtables.rbegin(); it != m_vtables.rend(); ++it) {
            if (!it->active || !it->slot) continue;
            DWORD oldProt = 0;
            if (VirtualProtect(it->slot, sizeof(void*), PAGE_READWRITE, &oldProt)) {
                if (*it->slot == it->detour) {
                    *it->slot = it->original;
                }
                DWORD dummy = 0;
                VirtualProtect(it->slot, sizeof(void*), oldProt, &dummy);
            }
            it->active = false;
        }
        m_vtables.clear();

        if (!m_hooks.empty()) {
            std::vector<HANDLE> suspended;
            if (suspendThreads) suspended = SuspendOtherThreads();
            for (auto it = m_hooks.rbegin(); it != m_hooks.rend(); ++it) {
                if (!it->active || !it->target) continue;
                DWORD oldProt = 0;
                if (VirtualProtect(it->target, it->patchLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
                    std::memcpy(it->target, it->origBytes, it->patchLen);
                    FlushInstructionCache(GetCurrentProcess(), it->target, it->patchLen);
                    DWORD dummy = 0;
                    VirtualProtect(it->target, it->patchLen, oldProt, &dummy);
                }
                it->active = false;
            }
            if (suspendThreads) {
                ResumeThreads(suspended);
                Sleep(20);
                for (auto& h : m_hooks) {
                    if (h.trampoline) VirtualFree(h.trampoline, 0, MEM_RELEASE);
                }
            }
            m_hooks.clear();
        }
    }

    size_t ActiveCount() const { return m_hooks.size() + m_vtables.size(); }

private:
    static uint8_t* AllocNear(void* target, size_t size) {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        uintptr_t center = reinterpret_cast<uintptr_t>(target);
        uintptr_t gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 65536;
        uintptr_t lo = (center > 0x50000000ULL) ? (center - 0x50000000ULL) : reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress);
        uintptr_t hi = center + 0x50000000ULL;
        if (hi < center || hi > reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress)) {
            hi = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);
        }

        // Search upward from center then downward
        MEMORY_BASIC_INFORMATION mbi{};
        for (uintptr_t addr = (center & ~(gran - 1)); addr < hi; ) {
            if (VirtualQuery(reinterpret_cast<void*>(addr), &mbi, sizeof(mbi)) == 0) break;
            if (mbi.State == MEM_FREE && mbi.RegionSize >= size) {
                uintptr_t tryAddr = (reinterpret_cast<uintptr_t>(mbi.BaseAddress) + gran - 1) & ~(gran - 1);
                if (tryAddr + size <= reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize) {
                    void* p = VirtualAlloc(reinterpret_cast<void*>(tryAddr), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                    if (p) return static_cast<uint8_t*>(p);
                }
            }
            uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
            if (next <= addr) break;
            addr = next;
        }
        for (uintptr_t addr = (center & ~(gran - 1)); addr > lo; ) {
            if (VirtualQuery(reinterpret_cast<void*>(addr), &mbi, sizeof(mbi)) == 0) break;
            if (mbi.State == MEM_FREE && mbi.RegionSize >= size) {
                uintptr_t tryAddr = (reinterpret_cast<uintptr_t>(mbi.BaseAddress) + gran - 1) & ~(gran - 1);
                void* p = VirtualAlloc(reinterpret_cast<void*>(tryAddr), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (p) return static_cast<uint8_t*>(p);
            }
            if (addr <= gran * 16) break;
            uintptr_t base = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
            addr = (base > gran) ? (base - gran) : 0;
        }
        return nullptr;
    }

    static std::vector<HANDLE> SuspendOtherThreads() {
        std::vector<HANDLE> out;
        DWORD pid = GetCurrentProcessId();
        DWORD tid = GetCurrentThreadId();
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) return out;
        THREADENTRY32 te{};
        te.dwSize = sizeof(te);
        if (Thread32First(snap, &te)) {
            do {
                if (te.th32OwnerProcessID == pid && te.th32ThreadID != tid) {
                    HANDLE hTh = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
                    if (hTh) {
                        if (SuspendThread(hTh) != static_cast<DWORD>(-1)) {
                            out.push_back(hTh);
                        } else {
                            CloseHandle(hTh);
                        }
                    }
                }
            } while (Thread32Next(snap, &te));
        }
        CloseHandle(snap);
        return out;
    }

    static void ResumeThreads(std::vector<HANDLE>& handles) {
        for (HANDLE h : handles) {
            ResumeThread(h);
            CloseHandle(h);
        }
        handles.clear();
    }

    std::vector<HookEntry> m_hooks;
    std::vector<VTableEntry> m_vtables;
};

} // namespace vortex::payload
