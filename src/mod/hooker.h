#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include "../common/logger.h"

namespace km {

// Minimal self-contained x64 instruction length decoder + RIP-rel locator.
// Covers MSVC / IL2CPP prologues cleanly.
struct DecodedInsn {
    int length = 0;
    bool hasRipDisp32 = false;
    int ripDispOffset = 0;
    bool isRel32CallOrJmp = false;
    int rel32Offset = 0;
    bool isShortBranch = false;
};

inline DecodedInsn DecodeX64Insn(const uint8_t* p) {
    DecodedInsn d{};
    int i = 0;
    bool op66 = false;
    uint8_t rex = 0;

    // Legacy prefixes
    while (i < 15) {
        uint8_t b = p[i];
        if (b == 0x66) { op66 = true; ++i; }
        else if (b == 0x67 || b == 0xF0 || b == 0xF2 || b == 0xF3 ||
                 b == 0x2E || b == 0x3E || b == 0x26 || b == 0x36 ||
                 b == 0x64 || b == 0x65) { ++i; }
        else break;
    }
    // REX prefix
    if ((p[i] & 0xF0) == 0x40) {
        rex = p[i++];
    }
    bool rexW = (rex & 0x08) != 0;

    uint8_t op = p[i++];
    bool twoByte = false;
    if (op == 0x0F) {
        twoByte = true;
        op = p[i++];
    }

    auto decodeModRM = [&]() {
        uint8_t modrm = p[i++];
        uint8_t mod = (modrm >> 6) & 3;
        uint8_t rm = modrm & 7;
        if (mod != 3 && rm == 4) {
            uint8_t sib = p[i++];
            if (mod == 0 && (sib & 7) == 5) {
                i += 4; // disp32 (not RIP-relative)
            }
        }
        if (mod == 0 && rm == 5) {
            d.hasRipDisp32 = true;
            d.ripDispOffset = i;
            i += 4;
        } else if (mod == 1) {
            i += 1;
        } else if (mod == 2) {
            i += 4;
        }
    };

    if (!twoByte) {
        // PUSH/POP reg (50..5F), NOP (90), RET (C3)
        if ((op >= 0x50 && op <= 0x5F) || op == 0x90 || op == 0xC3 || op == 0xCC) {
            d.length = i;
            return d;
        }
        // Short Jcc (70..7F), JMP rel8 (EB)
        if ((op >= 0x70 && op <= 0x7F) || op == 0xEB) {
            d.isShortBranch = true;
            d.length = i + 1;
            return d;
        }
        // CALL rel32 (E8) / JMP rel32 (E9)
        if (op == 0xE8 || op == 0xE9) {
            d.isRel32CallOrJmp = true;
            d.rel32Offset = i;
            d.length = i + 4;
            return d;
        }
        // MOV reg, imm8 (B0..B7) / MOV reg, imm32/64 (B8..BF)
        if (op >= 0xB0 && op <= 0xB7) {
            d.length = i + 1;
            return d;
        }
        if (op >= 0xB8 && op <= 0xBF) {
            d.length = i + (rexW ? 8 : (op66 ? 2 : 4));
            return d;
        }
        // ALU/MOV/LEA/TEST/XCHG/CMP r/m, r or r, r/m (00..03, 08..0B, 10..13, 18..1B, 20..23, 28..2B, 30..33, 38..3B, 63, 84..8B, 8D, 8F)
        if (((op & 0xC4) == 0x00 && (op & 7) < 4) ||
            op == 0x63 || (op >= 0x84 && op <= 0x8B) || op == 0x8D || op == 0x8F) {
            decodeModRM();
            d.length = i;
            return d;
        }
        // Group 1: 80/82 (imm8), 81 (imm32/16), 83 (imm8)
        if (op == 0x80 || op == 0x82 || op == 0x83) {
            decodeModRM();
            d.length = i + 1;
            return d;
        }
        if (op == 0x81) {
            decodeModRM();
            d.length = i + (op66 ? 2 : 4);
            return d;
        }
        // MOV r/m, imm: C6 (imm8), C7 (imm32/16)
        if (op == 0xC6) {
            decodeModRM();
            d.length = i + 1;
            return d;
        }
        if (op == 0xC7) {
            decodeModRM();
            d.length = i + (op66 ? 2 : 4);
            return d;
        }
        // Shifts C0/C1 (imm8), D0..D3 (no imm)
        if (op == 0xC0 || op == 0xC1) {
            decodeModRM();
            d.length = i + 1;
            return d;
        }
        if (op >= 0xD0 && op <= 0xD3) {
            decodeModRM();
            d.length = i;
            return d;
        }
        // F6/F7 (TEST has imm8/imm32 when reg==0 or 1; NOT/NEG/MUL/DIV have no imm)
        if (op == 0xF6 || op == 0xF7) {
            uint8_t reg = (p[i] >> 3) & 7;
            decodeModRM();
            if (reg == 0 || reg == 1) {
                i += (op == 0xF6) ? 1 : (op66 ? 2 : 4);
            }
            d.length = i;
            return d;
        }
        // FF (INC/DEC/CALL/JMP/PUSH r/m64)
        if (op == 0xFF) {
            decodeModRM();
            d.length = i;
            return d;
        }
        // 68 (PUSH imm32), 6A (PUSH imm8), 69 (IMUL r, r/m, imm32), 6B (IMUL r, r/m, imm8)
        if (op == 0x6A) { d.length = i + 1; return d; }
        if (op == 0x68) { d.length = i + (op66 ? 2 : 4); return d; }
        if (op == 0x6B) { decodeModRM(); d.length = i + 1; return d; }
        if (op == 0x69) { decodeModRM(); d.length = i + (op66 ? 2 : 4); return d; }
        // AL/AX/EAX/RAX imm ALU (04/05, 0C/0D, ..., 3C/3D, A8/A9)
        if (((op & 0xC6) == 0x04 && (op & 7) >= 4) || op == 0xA8 || op == 0xA9) {
            d.length = i + ((op & 1) ? (op66 ? 2 : 4) : 1);
            return d;
        }
    } else {
        // 0F 80..8F: Jcc rel32
        if (op >= 0x80 && op <= 0x8F) {
            d.isRel32CallOrJmp = true;
            d.rel32Offset = i;
            d.length = i + 4;
            return d;
        }
        // 0F 10..17, 0F 28..2F, 0F 1F (NOP r/m), 0F 40..4F (CMOV), 0F 50..5F, 0F 6E/6F/7E/7F, 0F AF (IMUL), 0F B6/B7/BE/BF (MOVZX/MOVSX)
        if ((op >= 0x10 && op <= 0x17) || op == 0x1F ||
            (op >= 0x28 && op <= 0x2F) || (op >= 0x40 && op <= 0x4F) ||
            (op >= 0x50 && op <= 0x5F) || op == 0x6E || op == 0x6F ||
            op == 0x7E || op == 0x7F || op == 0xAF ||
            op == 0xB6 || op == 0xB7 || op == 0xBE || op == 0xBF ||
            (op >= 0x90 && op <= 0x9F)) {
            decodeModRM();
            d.length = i;
            return d;
        }
    }
    // Unknown opcode
    d.length = 0;
    return d;
}

class X64Hooker {
public:
    struct HookEntry {
        std::string name;
        uint8_t* target = nullptr;
        uint8_t* trampoline = nullptr;
        uint8_t originalBytes[32]{};
        size_t stolenLen = 0;
        bool installed = false;
    };

    static X64Hooker& Instance() {
        static X64Hooker inst;
        return inst;
    }

    bool InitNear(uintptr_t anchorAddr) {
        if (codePage_) return true;
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        uintptr_t gran = si.dwAllocationGranularity;
        uintptr_t minAddr = (anchorAddr > 0x60000000ULL) ? (anchorAddr - 0x60000000ULL) : gran;
        uintptr_t maxAddr = anchorAddr + 0x60000000ULL;

        // Search downward then upward for a free 64KB region within +-1.5GB
        auto tryRange = [&](uintptr_t start, uintptr_t end) -> uint8_t* {
            uintptr_t cur = (start + gran - 1) & ~(gran - 1);
            MEMORY_BASIC_INFORMATION mbi{};
            while (cur < end) {
                if (!VirtualQuery((void*)cur, &mbi, sizeof(mbi))) break;
                if (mbi.State == MEM_FREE && mbi.RegionSize >= 0x10000) {
                    uintptr_t cand = ((uintptr_t)mbi.BaseAddress + gran - 1) & ~(gran - 1);
                    if (cand + 0x10000 <= (uintptr_t)mbi.BaseAddress + mbi.RegionSize) {
                        void* mem = VirtualAlloc((void*)cand, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                        if (mem) return (uint8_t*)mem;
                    }
                }
                cur = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
            }
            return nullptr;
        };

        codePage_ = tryRange(anchorAddr, maxAddr);
        if (!codePage_) codePage_ = tryRange(minAddr, anchorAddr);
        if (!codePage_) {
            KM_LOG_ERROR("X64Hooker: Failed to allocate +-1.5GB relay page near 0x%llX", (unsigned long long)anchorAddr);
            return false;
        }
        codeCursor_ = 0;
        codeCap_ = 0x10000;
        KM_LOG_INFO("X64Hooker: Allocated RWX trampoline/relay page at 0x%llX (delta=%lld MB)",
            (unsigned long long)(uintptr_t)codePage_,
            (long long)((intptr_t)codePage_ - (intptr_t)anchorAddr) / (1024LL * 1024LL));
        return true;
    }

    template <typename Fn>
    bool Install(const char* name, void* targetPtr, void* detourPtr, Fn* outOrig) {
        if (!codePage_ || !targetPtr || !detourPtr || !outOrig) return false;
        uint8_t* target = (uint8_t*)targetPtr;

        // Decode instructions until stolenLen >= 5
        size_t stolen = 0;
        std::vector<DecodedInsn> insns;
        while (stolen < 5) {
            DecodedInsn d = DecodeX64Insn(target + stolen);
            if (d.length <= 0 || stolen + (size_t)d.length > 28) {
                KM_LOG_ERROR("Hook '%s' failed: unsupported prologue byte 0x%02X at +%zu",
                    name, target[stolen], stolen);
                return false;
            }
            if (d.isShortBranch) {
                KM_LOG_ERROR("Hook '%s' failed: short branch in first 5 bytes at +%zu", name, stolen);
                return false;
            }
            insns.push_back(d);
            stolen += (size_t)d.length;
        }

        // Reserve space in relay page: 16 bytes for relay + 64 bytes for trampoline
        codeCursor_ = (codeCursor_ + 15) & ~size_t(15);
        if (codeCursor_ + 96 > codeCap_) {
            KM_LOG_ERROR("Hook '%s' failed: relay page exhausted", name);
            return false;
        }
        uint8_t* relay = codePage_ + codeCursor_;
        uint8_t* tramp = relay + 16;
        codeCursor_ += 96;

        // Check rel32 reachability from target to relay
        int64_t rel = (int64_t)(relay - (target + 5));
        if (rel < INT32_MIN || rel > INT32_MAX) {
            KM_LOG_ERROR("Hook '%s' failed: relay out of rel32 range (%lld)", name, (long long)rel);
            return false;
        }

        // Write relay: FF 25 00 00 00 00 [detour64]
        relay[0] = 0xFF; relay[1] = 0x25;
        *(int32_t*)(relay + 2) = 0;
        *(uint64_t*)(relay + 6) = (uint64_t)(uintptr_t)detourPtr;

        // Build trampoline by copying stolen bytes and fixing any RIP-relative disp32
        memcpy(tramp, target, stolen);
        size_t off = 0;
        for (const auto& ins : insns) {
            if (ins.hasRipDisp32) {
                int32_t oldDisp = *(int32_t*)(target + off + ins.ripDispOffset);
                uintptr_t absTarget = (uintptr_t)(target + off + ins.length) + oldDisp;
                int64_t newDisp = (int64_t)absTarget - (int64_t)(uintptr_t)(tramp + off + ins.length);
                if (newDisp < INT32_MIN || newDisp > INT32_MAX) {
                    KM_LOG_ERROR("Hook '%s' failed: RIP-rel target out of range", name);
                    return false;
                }
                *(int32_t*)(tramp + off + ins.ripDispOffset) = (int32_t)newDisp;
            }
            if (ins.isRel32CallOrJmp) {
                int32_t oldRel = *(int32_t*)(target + off + ins.rel32Offset);
                uintptr_t absTarget = (uintptr_t)(target + off + ins.length) + oldRel;
                int64_t newRel = (int64_t)absTarget - (int64_t)(uintptr_t)(tramp + off + ins.length);
                if (newRel < INT32_MIN || newRel > INT32_MAX) {
                    KM_LOG_ERROR("Hook '%s' failed: rel32 call/jmp target out of range", name);
                    return false;
                }
                *(int32_t*)(tramp + off + ins.rel32Offset) = (int32_t)newRel;
            }
            off += (size_t)ins.length;
        }
        // Jump back to target + stolen: FF 25 00 00 00 00 [resume64]
        uint8_t* jb = tramp + stolen;
        jb[0] = 0xFF; jb[1] = 0x25;
        *(int32_t*)(jb + 2) = 0;
        *(uint64_t*)(jb + 6) = (uint64_t)(uintptr_t)(target + stolen);
        FlushInstructionCache(GetCurrentProcess(), relay, 96);

        // Save original bytes
        HookEntry entry;
        entry.name = name;
        entry.target = target;
        entry.trampoline = tramp;
        entry.stolenLen = stolen;
        memcpy(entry.originalBytes, target, stolen);

        // Set outOrig BEFORE patching target so detour can call original immediately
        *outOrig = reinterpret_cast<Fn>(tramp);

        // Patch target with E9 rel32 + NOPs
        DWORD oldProt = 0;
        if (!VirtualProtect(target, stolen, PAGE_EXECUTE_READWRITE, &oldProt)) {
            KM_LOG_ERROR("Hook '%s' VirtualProtect failed: err=%lu", name, GetLastError());
            *outOrig = nullptr;
            return false;
        }
        target[0] = 0xE9;
        *(int32_t*)(target + 1) = (int32_t)rel;
        for (size_t k = 5; k < stolen; ++k) target[k] = 0x90;
        DWORD dummy = 0;
        VirtualProtect(target, stolen, oldProt, &dummy);
        FlushInstructionCache(GetCurrentProcess(), target, stolen);

        entry.installed = true;
        hooks_.push_back(entry);
        KM_LOG_INFO("Hook INSTALLED: %-48s target=0x%llX stolen=%zu tramp=0x%llX",
            name, (unsigned long long)(uintptr_t)target, stolen, (unsigned long long)(uintptr_t)tramp);
        return true;
    }

    void UninstallAll() {
        for (auto it = hooks_.rbegin(); it != hooks_.rend(); ++it) {
            if (!it->installed || !it->target) continue;
            DWORD oldProt = 0;
            if (VirtualProtect(it->target, it->stolenLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
                memcpy(it->target, it->originalBytes, it->stolenLen);
                DWORD dummy = 0;
                VirtualProtect(it->target, it->stolenLen, oldProt, &dummy);
                FlushInstructionCache(GetCurrentProcess(), it->target, it->stolenLen);
                KM_LOG_INFO("Hook RESTORED: %s", it->name.c_str());
            } else {
                KM_LOG_ERROR("Hook restore failed for %s: err=%lu", it->name.c_str(), GetLastError());
            }
            it->installed = false;
        }
        hooks_.clear();
    }

    void FreeTrampolines() {
        if (codePage_) {
            VirtualFree(codePage_, 0, MEM_RELEASE);
            codePage_ = nullptr;
            codeCursor_ = 0;
            codeCap_ = 0;
        }
    }

    size_t Count() const { return hooks_.size(); }

private:
    X64Hooker() = default;
    uint8_t* codePage_ = nullptr;
    size_t codeCursor_ = 0;
    size_t codeCap_ = 0;
    std::vector<HookEntry> hooks_;
};

} // namespace km
