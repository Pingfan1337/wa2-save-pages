// Only the two matching 1.01 / CK-GAL 2.01 packs have been compared.
// Their 187 .bnr programs match byte for byte. Text rows are language-specific.
#include <string_view>
#include <cstdio>

namespace wa2lang {
using View = std::string_view;
static bool japanese;
static constexpr DWORD Size = 348112, Script = 79060, Scene = 132056, Pack = 132124;
static constexpr DWORD Line = 70338, Speaker = 71364, Choice = 71444;

static int WINAPI dialog(HWND wnd, const char* text, const char* title, UINT flags) {
    wchar_t t[512]{}, h[256]{};
    if (text && title && MultiByteToWideChar(932,0,text,-1,t,512) &&
        MultiByteToWideChar(932,0,title,-1,h,256))
        return MessageBoxW(wnd,t,h,flags);
    return MessageBoxA(wnd,text,title,flags);
}

static bool knownPack(const wchar_t* path, DWORD size, const char* expected) {
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if (f==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n{};
    HANDLE m=nullptr;
    if (GetFileSizeEx(f,&n) && n.QuadPart==size)
        m=CreateFileMappingW(f,nullptr,PAGE_READONLY,0,0,nullptr);
    CloseHandle(f);
    if (!m) return false;
    BYTE* p=static_cast<BYTE*>(MapViewOfFile(m,FILE_MAP_READ,0,0,size));
    CloseHandle(m);
    if (!p) return false;
    BYTE digest[32]{};
    bool ok=BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,p,size,digest,32)==0;
    UnmapViewOfFile(p);
    char hex[65]{};
    for (int i=0;i<32;i++) sprintf_s(hex+2*i,3,"%02x",digest[i]);
    return ok && !strcmp(hex,expected);
}
static bool pairAvailable() {
    return knownPack(L"script.pak",4737168,"3445cf57d0c3b611380769a13745bde01e7557fd5467237a37d882be299f6d63") &&
           knownPack(L"ck-gal.pak",4851549,"8c52fd631008221216b983e005fb379dcaf1935355a504e1c2c88afdb4e1c7e0");
}

static const char* other() { return japanese ? "ck-gal" : "script"; }
static const char* current() { return japanese ? "script" : "ck-gal"; }

// Use the game's own resource reader. Do not export any text or graphics.
struct Rows {
    char* mem = nullptr;
    View tail;
    Rows(const char* pack, const char* scene) {
        using Read = DWORD(__cdecl*)(const char*,const char*,char**);
        auto size=reinterpret_cast<Read>(0x437310)(pack,scene,&mem);
        if (size && mem) tail=View(mem,strnlen(mem,size));
    }
    Rows(const Rows&)=delete;
    ~Rows() { if(mem) HeapFree(GetProcessHeap(),0,mem); }
    View next() {
        auto i=tail.find(',');
        auto row=tail.substr(0,i);
        tail.remove_prefix(i==View::npos ? tail.size() : i+1);
        return row;
    }
};

static void translate(char* dst, size_t capacity, View text) {
    if (!text.empty() && text.size()<capacity) {
        memset(dst,0,capacity);
        memcpy(dst,text.data(),text.size());
    }
}

static void display(const char* file, char* buf, DWORD count) {
    // Read just the saved dialogue and script name. Never open a save for writing.
    HANDLE h=CreateFileA(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if (h==INVALID_HANDLE_VALUE) return;
    char scene[80]{}, lines[1090]{};
    DWORD got=0;
    LARGE_INTEGER length{};
    bool ok=GetFileSizeEx(h,&length) && length.QuadPart==Size &&
        SetFilePointer(h,Scene,nullptr,FILE_BEGIN)==Scene &&
        ReadFile(h,scene,sizeof scene,&got,nullptr) && got==sizeof scene &&
        !memcmp(scene+Pack-Scene,other(),7) &&
        SetFilePointer(h,Line,nullptr,FILE_BEGIN)==Line &&
        ReadFile(h,lines,sizeof lines,&got,nullptr) && got==sizeof lines;
    CloseHandle(h);
    if (!ok) return;
    auto n=strnlen(scene,32);
    if (!n || n>=32 || strspn(scene,"0123456789_")!=n) return;
    memcpy(scene+n,".txt",5);
    Rows src(japanese?"ck-gal.pak":"script.pak",scene);
    Rows dst(japanese?"script.pak":"ck-gal.pak",scene);
    View original(lines,strnlen(lines,1024));
    View name(lines+Speaker-Line,strnlen(lines+Speaker-Line,64));
    View line, speaker, options[8]{};
    int choices=0;
    if (count==Script && buf[71432]) {
        memcpy(&choices,buf+71440,4);
        if (choices<0 || choices>8) choices=0;
    }
    while (!src.tail.empty() && !dst.tail.empty()) {
        auto a=src.next(), b=dst.next();
        if (a.empty() || b.empty()) continue;
        if (a==original) line=b;
        if (a==name) speaker=b;
        for (int i=0;i<choices;i++) {
            auto s=buf+Choice+256*i;
            if (a==View(s,strnlen(s,256))) options[i]=b;
        }
    }
    if (!src.tail.empty() || !dst.tail.empty()) return;
    if (count==Script) {
        translate(buf+Line,1024,line);
        translate(buf+Speaker,64,speaker);
        for (int i=0;i<choices;i++) translate(buf+Choice+256*i,256,options[i]);
    } else if (!line.empty()) {
        // The header holds a short first-line preview. Keep CP932 pairs intact.
        size_t k=0;
        while(k<line.size() && k<24 && line[k]!='\\' && line[k]!='<') {
            size_t width=IsDBCSLeadByteEx(932,static_cast<BYTE>(line[k]))?2:1;
            if (k+width>line.size() || k+width>24) break;
            k+=width;
        }
        translate(buf+24,64,line.substr(0,k));
    }
}
static DWORD __cdecl header(const char* file,char* buf,DWORD count) {
    using Read=DWORD(__cdecl*)(const char*,char*,DWORD);
    auto n=reinterpret_cast<Read>(0x44c4c0)(file,buf,count);
    if (n==count && (count==65624 || count==Script) && !memcmp(buf,"\x02\0\0\0",4))
        display(file,buf,count);
    return n;
}

static DWORD __cdecl scenario(const char* file,char** buf) {
    using Read=DWORD(__cdecl*)(const char*,char**);
    auto n=reinterpret_cast<Read>(0x44c520)(file,buf);
    if (n==Size && *buf && !memcmp(*buf,"\x02\0\0\0",4) &&
        !memcmp(*buf+Script,"1.00",4) && !memcmp(*buf+Pack,other(),7)) {
        // WA2's private read buffer is discarded immediately after loading.
        for (size_t pos=Pack;pos+7<=Size;pos+=53648)
            if (!memcmp(*buf+pos,other(),7)) memcpy(*buf+pos,current(),7);
    }
    return n;
}
}
