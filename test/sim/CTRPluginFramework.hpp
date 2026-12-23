// Simulation stand-in for CTRPluginFramework: fake memory, real files under a temp root,
// recorded notifications and key presses. Used by test_hunt.cpp only.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include <cstdlib>
#include <sys/mman.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;

namespace CTRPluginFramework { struct Screen; }

namespace sim {
inline u32 memBase = 0x33F70000, memSize = 0x20000;
inline u8 *mem = nullptr;   // party region, mapped by the test at memBase
// Fake game memory lives at the real 3DS addresses, so the scanner's direct reads work.
struct Region { u32 base, size; u8 *ptr; u32 perm; };   // perm: 1 read, 2 write
inline std::vector<Region> regions;
inline u8 *Map(u32 base, u32 size, u32 perm = 3)
{
    void *want = reinterpret_cast<void *>((uintptr_t)base);
    int prot = perm ? (PROT_READ | PROT_WRITE) : PROT_NONE;   // perm 0: any read crashes the test
    void *p = mmap(want, size, prot, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p != want) { std::perror("mmap"); std::exit(3); }
    regions.push_back({ base, size, (u8 *)p, perm });
    return (u8 *)p;
}
inline std::vector<std::string> notes;
inline u32 keysDown = 0, injected = 0, injectCount = 0, resetPresses = 0, writes16 = 0;
inline u32 kbValue = 0, kbOpened = 0; inline bool kbCancel = false; inline std::string kbTitle;
inline int hookResult = 0; inline u32 hookTarget = 0, hookFlags = 0;
inline std::string root = "/tmp/shsim";
inline u64 titleId = 0x00040000001B5000ull;
inline void (*callback)(void) = nullptr;
    inline bool (*onOpening)(void) = nullptr;
inline std::function<bool(const CTRPluginFramework::Screen &)> osd;       // the first OSD callback (the badge)
inline std::vector<std::function<bool(const CTRPluginFramework::Screen &)>> osds;   // all of them, in order
inline std::vector<std::string> drawn;                                     // text drawn by DrawSysfont
inline std::string Path(const std::string &p) { std::string s = p; for (char &c : s) if (c == '/') c = '_'; return root + "/" + s; }
}

namespace CTRPluginFramework {
// Like the real CTRPF: a plain (signed int) enum, so CPadDown (bit 31) is negative.
enum Key { A=1, B=2, Select=4, Start=8, DPadRight=16, DPadLeft=32, DPadUp=64, DPadDown=128, R=256, L=512, X=1024, Y=2048,
           CPadRight=1<<28, CPadLeft=1<<29, CPadUp=1<<30, CPadDown=(int)0x80000000 };
struct Controller {
    static bool IsKeysDown(u32 k) { return (sim::keysDown & k) == k; }
    static u32 GetKeysDown(bool = true) { return sim::keysDown; }
    static void InjectKey(u32 k) { sim::injected |= k; sim::injectCount++; if (k == (Key::L | Key::R | Key::Start)) sim::resetPresses++; }
};
// Hooks: records what the plugin asks for; sim::hookResult decides whether Enable() works.
enum { USE_LR_TO_RETURN = 1 << 0, EXECUTE_OI_BEFORE_CB = 1 << 1, EXECUTE_OI_AFTER_CB = 1 << 2, MITM_MODE = 1 << 3, WRAP_SUB = 1 << 4 };
enum class HookResult { Success, InvalidContext, InvalidAddress, AddressAlreadyHooked, TooManyHooks, HookParamsError,
                        TargetInstructionCannotBeHandledAutomatically };
struct Hook {
    u32 target = 0, callback = 0, flags = 0; bool enabled = false;
    Hook &Initialize(u32 t, u32 cb) { target = t; callback = cb; return *this; }
    Hook &SetFlags(u32 f) { flags = f; return *this; }
    HookResult Enable() { enabled = sim::hookResult == 0; sim::hookTarget = target; sim::hookFlags = flags; return (HookResult)sim::hookResult; }
};
// Keyboard: the test sets the value typed, or cancels.
struct Keyboard {
    std::string title;
    explicit Keyboard(const std::string &t) : title(t) {}
    void IsHexadecimal(bool) {}
    int Open(u32 &out) { sim::kbOpened++; sim::kbTitle = title; if (sim::kbCancel) return -1; out = sim::kbValue; return 0; }
};
struct Process {
    static bool Read32(u32 a, u32 &v) {
        for (const sim::Region &r : sim::regions)
            if (r.perm && a >= r.base && (u64)a + 4 <= (u64)r.base + r.size) { std::memcpy(&v, r.ptr + (a - r.base), 4); return true; }
        return false;
    }
    static bool Read8(u32 a, u8 &v) {
        for (const sim::Region &r : sim::regions)
            if (r.perm && a >= r.base && (u64)a + 1 <= (u64)r.base + r.size) { v = r.ptr[a - r.base]; return true; }
        return false;
    }
    static bool Read16(u32 a, u16 &v) {
        for (const sim::Region &r : sim::regions)
            if (r.perm && a >= r.base && (u64)a + 2 <= (u64)r.base + r.size) { std::memcpy(&v, r.ptr + (a - r.base), 2); return true; }
        return false;
    }
    static bool Write16(u32 a, u16 v) {
        for (const sim::Region &r : sim::regions)
            if ((r.perm & 2) && a >= r.base && (u64)a + 2 <= (u64)r.base + r.size) { std::memcpy(r.ptr + (a - r.base), &v, 2); sim::writes16++; return true; }
        return false;
    }
    static u64 GetTitleID() { return sim::titleId; }
};
struct Color { u8 r,g,b,a; Color(u8 r_, u8 g_, u8 b_, u8 a_=255):r(r_),g(g_),b(b_),a(a_){} };
struct Screen { bool IsTop = true; void DrawRect(int,int,int,int,const Color&,bool=true) const {} int DrawSysfont(const std::string &t,int,int,const Color&) const { sim::drawn.push_back(t); return 0; }
                 int Draw(const std::string &t,unsigned,unsigned,const Color&,const Color&) const { sim::drawn.push_back(t); return 0; } };
struct OSD {
    static int Notify(const std::string &s) { sim::notes.push_back(s); return 0; }
    static void Run(bool (*f)(const Screen &)) { if (sim::osds.empty()) sim::osd = f; sim::osds.push_back(f); }
};
struct Utils { static std::string Format(const char *f, ...) { char b[512]; va_list a; va_start(a,f); vsnprintf(b,512,f,a); va_end(a); return b; } };
struct File {
    enum { READ=1, WRITE=2, CREATE=4, RWC=7, APPEND=8, TRUNCATE=16 };
    FILE *fp = nullptr;
    static int Open(File &f, const std::string &p, int mode) {
        f.fp = std::fopen(sim::Path(p).c_str(), (mode & TRUNCATE) ? "wb" : (mode & APPEND) ? "ab" : "rb");
        return f.fp ? 0 : -1;
    }
    u64 GetSize() const { long c = std::ftell(fp); std::fseek(fp, 0, SEEK_END); long s = std::ftell(fp); std::fseek(fp, c, SEEK_SET); return (u64)s; }
    int Read(void *d, u32 n) { return std::fread(d, 1, n, fp) == n ? 0 : -1; }
    int Write(const void *d, u32 n) { return std::fwrite(d, 1, n, fp) == n ? 0 : -1; }
    int Close() { if (fp) std::fclose(fp); fp = nullptr; return 0; }
};
struct FwkSettings { bool AllowSearchEngine; };
using FuncPointer = void(*)(void);
struct PluginMenu {
    bool (*OnOpening)(void) = nullptr;
    PluginMenu(std::string, u32, u32, u32, std::string = "") {}
    void SynchronizeWithFrame(bool) {}
    void Callback(FuncPointer f) { sim::callback = f; }
    int Run() { sim::onOpening = OnOpening; return 0; }
};
}
