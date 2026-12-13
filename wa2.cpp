// WHITE ALBUM2 100-page save menu, Win32 only. No DllMain work.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <bcrypt.h>
#include <cstring>
#include <cwchar>

static_assert(sizeof(void*) == 4, "Use the x86 Native Tools prompt");
struct MenuPart { unsigned offset; const BYTE* data; unsigned length; };
#include "menu.inc"
#include "language.h"

namespace {
constexpr DWORD MenuSize = 0x4000;
constexpr DWORD MenuFileOffset = 0x1a400;
constexpr DWORD MenuRva = 0x1b000;

bool activate() {
    auto host = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if (reinterpret_cast<ULONG_PTR>(host) != 0x400000) return false;
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    const wchar_t* name = wcsrchr(path, L'\\');
    if (!name) return false;
    bool jp = _wcsicmp(name+1, L"WA2.exe") == 0;
    if (!jp && _wcsicmp(name+1, L"WA2_chs.exe") != 0) return false;
    DWORD size = jp ? 1220608 : 1220096;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER bytes{};
    HANDLE map = nullptr;
    if (GetFileSizeEx(file, &bytes) && bytes.QuadPart == size)
        map = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    CloseHandle(file);
    if (!map) return false;
    auto image = static_cast<BYTE*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, size));
    CloseHandle(map);
    if (!image) return false;

    BYTE digest[32];
    BYTE* menu = host + MenuRva;
    bool match = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, image, size,
                            digest, sizeof digest) == 0 &&
                 memcmp(digest, jp ? WA2_sha : WA2_chs_sha, sizeof digest) == 0;
    MEMORY_BASIC_INFORMATION m{};
    match = match && VirtualQuery(menu, &m, sizeof m) == sizeof m &&
            m.AllocationBase == host && m.Type == MEM_IMAGE &&
            m.Protect == PAGE_EXECUTE_READ &&
            static_cast<BYTE*>(m.BaseAddress) + m.RegionSize >= menu + MenuSize &&
            memcmp(menu, image + MenuFileOffset, MenuSize) == 0;
    for (auto& p : changes)
        if (p.offset >= MenuSize || p.length > MenuSize - p.offset) match = false;

    // WA2 calls this during graphics initialization, before creating the save UI.
    // Validate the complete region first. Always put the original permissions back.
    DWORD protection = 0, unused = 0;
    bool applied = false;
    if (match && VirtualProtect(menu, MenuSize, PAGE_READWRITE, &protection)) {
        for (auto& p : changes) memcpy(menu + p.offset, p.data, p.length);
        applied = FlushInstructionCache(GetCurrentProcess(), menu, MenuSize) &&
                  VirtualProtect(menu, MenuSize, protection, &unused);
        if (!applied) {
            for (auto& p : changes)
                memcpy(menu + p.offset, image + MenuFileOffset + p.offset, p.length);
            FlushInstructionCache(GetCurrentProcess(), menu, MenuSize);
            VirtualProtect(menu, MenuSize, protection, &unused);
        }
    }
    if (applied) {
        // The two text paths are optional. Validate every location before changing
        // either member of the pair. No save or system-data write site is changed.
        wa2lang::japanese = jp;
        const bool pair = wa2lang::pairAvailable();
        struct Site { DWORD rva; uintptr_t fn; unsigned width; };
        const Site sites[] = {
            {0x23579, uintptr_t(wa2lang::header), 5},
            {0x245f5, uintptr_t(wa2lang::header), 5},
            {0x24641, uintptr_t(wa2lang::scenario), 5},
            {0x4c05d, uintptr_t(wa2lang::dialog), 6}
        };
        bool clean=true;
        for (auto& s : sites)
            if (memcmp(host+s.rva,image+s.rva-0xc00,s.width)) clean=false;
        DWORD textOld=0, boxOld=0;
        bool text=clean && pair && VirtualProtect(host+0x23000,8192,PAGE_EXECUTE_READWRITE,&textOld);
        bool box=clean && jp && VirtualProtect(host+0x4c000,4096,PAGE_EXECUTE_READWRITE,&boxOld);
        for (auto& s : sites) {
            if (!(s.width==6 ? box : text)) continue;
            BYTE* p=host+s.rva;
            auto relative=s.fn-uintptr_t(p+5);
            p[0]=0xe8;
            memcpy(p+1,&relative,4);
            if (s.width==6) p[5]=0x90;
        }
        if(text || box) FlushInstructionCache(GetCurrentProcess(),nullptr,0);
        if(text) VirtualProtect(host+0x23000,8192,textOld,&unused);
        if(box) VirtualProtect(host+0x4c000,4096,boxOld,&unused);
    }
    UnmapViewOfFile(image);
    return applied;
}

// Use the Windows implementation for rendering. The two supported executables
// import only this D3D9 entry point. Rendering needs no per-frame callbacks.
using Create9 = void* (WINAPI*)(UINT);
Create9 windowsD3D() {
    wchar_t path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH || wcscat_s(path, L"\\d3d9.dll")) return nullptr;
    auto lib = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return lib ? reinterpret_cast<Create9>(GetProcAddress(lib, "Direct3DCreate9")) : nullptr;
}
}

extern "C" void* WINAPI WA2Create9(UINT sdk) {
    static auto create = windowsD3D();
    if (!create || create == WA2Create9) return nullptr;
    void* d3d = create(sdk);
    // Graphics overlays can be the immediate caller. Verify the actual host in activate().
    if (d3d && sdk == 32) {
        static const bool installed = activate();
        (void)installed;
    }
    return d3d;
}
