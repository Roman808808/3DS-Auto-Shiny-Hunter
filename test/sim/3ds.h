// Simulation stand-in for the libctru pieces the plugin uses (svcQueryMemory). Test-only.
#pragma once
#include "CTRPluginFramework.hpp"

typedef int32_t Result;
#define R_FAILED(r) ((r) < 0)
#define R_SUCCEEDED(r) ((r) >= 0)
enum { MEMPERM_READ = 1, MEMPERM_WRITE = 2 };
enum { MEMSTATE_FREE = 0, MEMSTATE_RESERVED = 1, MEMSTATE_IO = 2, MEMSTATE_PRIVATE = 5, MEMSTATE_LOCKED = 11 };
struct MemInfo { u32 base_addr, size, perm, state; };
struct PageInfo { u32 flags; };

inline int g_queryCount = 0;
inline uint64_t simTimeMs = 4005588600000ull;   // 2026-12-06 23:30:00
inline uint64_t osGetTime(void) { return simTimeMs; }

// Like the real call: returns the block containing addr, or the free gap around it.
inline Result svcQueryMemory(MemInfo *mi, PageInfo *pi, u32 addr)
{
    g_queryCount++;
    pi->flags = 0;
    u64 gapStart = 0, gapEnd = 0x100000000ull;
    for (const sim::Region &r : sim::regions)
    {
        u64 b = r.base, e = (u64)r.base + r.size;
        if (addr >= b && addr < e) { *mi = { r.base, r.size, r.perm, MEMSTATE_PRIVATE }; return 0; }
        if (e <= addr && e > gapStart) gapStart = e;
        if (b > addr && b < gapEnd) gapEnd = b;
    }
    *mi = { (u32)gapStart, (u32)(gapEnd - gapStart), 0, MEMSTATE_FREE };
    return 0;
}

// Power service (battery guard). The test sets the level (0-5), charging, and whether init fails.
inline u8 simBatteryLevel = 5, simCharging = 0;
inline bool simPtmFails = false;
inline int simPtmInits = 0;
inline Result ptmuInit(void) { simPtmInits++; return simPtmFails ? -1 : 0; }
inline Result PTMU_GetBatteryLevel(u8 *out) { *out = simBatteryLevel; return 0; }
inline Result PTMU_GetBatteryChargeState(u8 *out) { *out = simCharging; return 0; }
