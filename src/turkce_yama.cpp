// TurkceYama - GTA VI text translation mod for ScriptHookVI.
//
// Lives in <game>\mods\TurkceYama\ together with its translation files (*.tsv). It redirects the one call
// the game makes to look a text up by its hash: if a translation for that hash is loaded, the translated
// string is returned, otherwise the game's own lookup runs untouched. No game file is changed.
//
// Translation files: UTF-8, one entry per line, TAB separated:
//     HASH_HEX <TAB> TRANSLATION
//     HASH_HEX <TAB> ORIGINAL <TAB> TRANSLATION      (skipped while the third column is empty)
// '#' starts a comment line. Escapes: \n \t \\ . A file named dump_en.tsv is never loaded.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>

#ifndef TRYAMA_TEST
#include "main.h"
#endif

#define MOD_NAME "TurkceYama"
#define MOD_VERSION "1.0.2"

// The game's lookup: the text object of 'hash' in text bank 'bank', or null if that bank does not hold it.
// A text object is a C++ object of the game: its first field is a table of 8 virtual functions. Function 1
// fills a small result block for the caller; the pointer to the text itself is at +0x18 of that block.
typedef void* (*LookupFn)(uint32_t bank, uint32_t hash);

// What the hook hands back instead: an object that passes every call on to the game's own object and
// only swaps the text pointer in the result of function 1.
struct Proxy { void** vtable; void* original; const char* text; };
static std::vector<Proxy> g_proxies;       // one per entry, same order as g_entries
static void* g_vtable[8];

struct Entry { uint32_t hash; uint32_t offset; };
static std::vector<Entry> g_entries;       // sorted by hash, read-only once the hook is in
static std::string g_pool;                 // all translated strings, NUL separated
static LookupFn g_original;
static wchar_t g_dir[MAX_PATH];
static bool cfg_enabled = true, cfg_safeFont = true, cfg_log = true;
static volatile LONG g_served;
static CRITICAL_SECTION g_lock;

static void Log(const char* fmt, ...)
{
    if (!cfg_log) return;
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%s\\" MOD_NAME L".log", g_dir);
    EnterCriticalSection(&g_lock);
    FILE* f = _wfopen(p, L"a");
    if (f) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
        va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
        fputc('\n', f); fclose(f);
    }
    LeaveCriticalSection(&g_lock);
}

// ---------------------------------------------------------------------------------------------- loading
// The game's EFIGS fonts have no glyphs for these six letters; c-cedilla, o and u umlaut are present.
static void AppendChar(std::string& out, const unsigned char*& p, const unsigned char* end)
{
    if (cfg_safeFont && p + 1 < end) {
        char r = 0;
        if (p[0] == 0xC4) { if (p[1] == 0x9F) r = 'g'; else if (p[1] == 0x9E) r = 'G'; else if (p[1] == 0xB1) r = 'i'; else if (p[1] == 0xB0) r = 'I'; }
        else if (p[0] == 0xC5) { if (p[1] == 0x9F) r = 's'; else if (p[1] == 0x9E) r = 'S'; }
        if (r) { out += r; p += 2; return; }
    }
    if (p[0] == '\\' && p + 1 < end) {
        if (p[1] == 'n') { out += '\n'; p += 2; return; }
        if (p[1] == 't') { out += '\t'; p += 2; return; }
        if (p[1] == '\\') { out += '\\'; p += 2; return; }
    }
    out += (char)*p++;
}

static int LoadFile(const wchar_t* path)
{
    FILE* f = _wfopen(path, L"rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    std::vector<unsigned char> buf(n > 0 ? n : 0);
    if (n > 0 && fread(buf.data(), 1, n, f) != (size_t)n) { fclose(f); return 0; }
    fclose(f);
    const unsigned char* p = buf.data(); const unsigned char* end = p + buf.size();
    if (end - p >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) p += 3;
    int count = 0;
    while (p < end) {
        const unsigned char* le = (const unsigned char*)memchr(p, '\n', end - p); if (!le) le = end;
        const unsigned char* next = le < end ? le + 1 : end;
        if (le > p && le[-1] == '\r') --le;
        const unsigned char* q = p;
        while (q < le && (*q == ' ')) ++q;
        if (q < le && *q != '#') {
            uint32_t hash = 0; int digits = 0;
            for (; q < le && digits < 8; ++q, ++digits) {
                unsigned c = *q, v;
                if (c >= '0' && c <= '9') v = c - '0'; else if (c >= 'a' && c <= 'f') v = c - 'a' + 10; else if (c >= 'A' && c <= 'F') v = c - 'A' + 10; else break;
                hash = hash << 4 | v;
            }
            if (digits > 0 && q < le && *q == '\t') {
                const unsigned char* text = q + 1;
                const unsigned char* tab2 = (const unsigned char*)memchr(text, '\t', le - text);
                if (tab2) text = tab2 + 1;                       // three columns: the translation is the last one
                if (text < le) {
                    Entry e = { hash, (uint32_t)g_pool.size() };
                    while (text < le) AppendChar(g_pool, text, le);
                    g_pool += '\0';
                    g_entries.push_back(e); ++count;
                }
            }
        }
        p = next;
    }
    return count;
}

static int LoadAll()
{
    std::vector<std::wstring> names;
    wchar_t pat[MAX_PATH]; swprintf(pat, MAX_PATH, L"%s\\*.tsv", g_dir);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (_wcsicmp(fd.cFileName, L"dump_en.tsv")) names.push_back(fd.cFileName); } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(names.begin(), names.end());
    int files = 0;
    for (auto& n : names) {
        wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%s\\%s", g_dir, n.c_str());
        int c = LoadFile(p);
        Log("%ls: %d entries", n.c_str(), c);
        if (c) ++files;
    }
    // Same hash twice: the entry loaded last wins.
    std::stable_sort(g_entries.begin(), g_entries.end(), [](const Entry& a, const Entry& b) { return a.hash < b.hash; });
    size_t w = 0;
    for (size_t i = 0; i < g_entries.size(); ++i) {
        if (i + 1 < g_entries.size() && g_entries[i + 1].hash == g_entries[i].hash) continue;
        g_entries[w++] = g_entries[i];
    }
    g_entries.resize(w);
    g_proxies.resize(w);
    for (size_t i = 0; i < w; ++i) g_proxies[i] = { g_vtable, nullptr, g_pool.data() + g_entries[i].offset };
    return files;
}

// ---------------------------------------------------------------------------------------------- the hook
typedef bool (*TextFn)(void* self, uint64_t a, uint64_t* result, uint64_t b);
static bool ProxyGetText(Proxy* self, uint64_t a, uint64_t* result, uint64_t b)
{
    void* o = self->original;
    if (!o || !result) return false;
    bool ok = ((TextFn)(*(void***)o)[1])(o, a, result, b);
    if (ok && self->text) result[3] = (uint64_t)self->text;
    return ok;
}

// The game walks its loaded text banks and asks each one for the hash until one answers. The original
// runs first, so a bank that does not hold the text still answers null and the walk goes on as before.
static void* Hooked(uint32_t bank, uint32_t hash)
{
    void* object = g_original(bank, hash);
    if (!object) return nullptr;
    auto it = std::lower_bound(g_entries.begin(), g_entries.end(), hash, [](const Entry& e, uint32_t h) { return e.hash < h; });
    if (it == g_entries.end() || it->hash != hash) return object;
    Proxy* p = &g_proxies[it - g_entries.begin()];
    p->original = object;
    if (InterlockedIncrement(&g_served) == 1) Log("first translation served (hash %08x)", hash);
    return p;
}

// mov ecx,[rsp+2C] / mov edx,esi (89 F2) / call lookup / dec r12 / test rax,rax
static const uint8_t SITE[] = { 0x8B, 0x4C, 0x24, 0x2C, 0x89, 0xF2, 0xE8, 0, 0, 0, 0, 0x49, 0xFF, 0xCC, 0x48, 0x85, 0xC0 };
static bool SiteAt(const uint8_t* p) { return !memcmp(p, SITE, 7) && !memcmp(p + 11, SITE + 11, 6); }

static uint8_t* FindSite(uint8_t* lo, uint8_t* hi, int* found)
{
    uint8_t* hit = nullptr; *found = 0;
    for (uint8_t* p = lo; p + sizeof SITE <= hi; ++p) {
        p = (uint8_t*)memchr(p, 0x8B, hi - sizeof SITE - p + 1); if (!p) break;
        if (SiteAt(p)) { if (!hit) hit = p; ++*found; }
    }
    return hit;
}

static uint8_t* AllocNear(uint8_t* target)
{
    SYSTEM_INFO si; GetSystemInfo(&si);
    uintptr_t g = si.dwAllocationGranularity, t = (uintptr_t)target & ~(g - 1);
    for (uintptr_t d = g; d < 0x7FF00000; d += g) {
        for (int s = 0; s < 2; ++s) {
            uintptr_t a = s ? t - d : t + d;
            if (s && d > t) continue;
            void* m = VirtualAlloc((void*)a, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (m) return (uint8_t*)m;
        }
    }
    return nullptr;
}

// Returns 0 on success. image/imageEnd bound the game module; the search runs over [lo, hi).
static int InstallHook(uint8_t* lo, uint8_t* hi, uint8_t* image, uint8_t* imageEnd)
{
    int found; uint8_t* site = FindSite(lo, hi, &found);
    if (found != 1) { Log("text lookup call not recognised (%d matches): this game build is not supported, nothing changed", found); return 1; }
    uint8_t* call = site + 6;
    int32_t rel; memcpy(&rel, call + 1, 4);
    uint8_t* target = call + 5 + rel;
    if (target < image || target >= imageEnd) {
        Log("the text lookup is already redirected by something else (the old winmm.dll patch?), nothing changed"); return 2;
    }
    uint8_t* stub = AllocNear(call);
    if (!stub) { Log("no memory near the game code for the jump stub, nothing changed"); return 3;}
    stub[0] = 0x48; stub[1] = 0xB8; void* h = (void*)Hooked; memcpy(stub + 2, &h, 8); stub[10] = 0xFF; stub[11] = 0xE0;   // mov rax,imm64 / jmp rax
    // Pass-through functions of the proxy: mov rcx,[rcx+8] / test rcx,rcx / je +6 / mov rax,[rcx] / jmp [rax+n*8] / xor eax,eax / ret
    for (int i = 0; i < 8; ++i) {
        uint8_t* t = stub + 16 + i * 24;
        const uint8_t code[] = { 0x48, 0x8B, 0x49, 0x08, 0x48, 0x85, 0xC9, 0x74, 0x06, 0x48, 0x8B, 0x01, 0xFF, 0x60, (uint8_t)(i * 8), 0x31, 0xC0, 0xC3 };
        memcpy(t, code, sizeof code);
        g_vtable[i] = t;
    }
    g_vtable[1] = (void*)ProxyGetText;
    DWORD old; VirtualProtect(stub, 4096, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), stub, 4096);
    g_original = (LookupFn)target;
    int32_t newRel = (int32_t)(stub - (call + 5));
    if (!VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old)) { Log("cannot make the call site writable (%lu), nothing changed", GetLastError()); return 4; }
    InterlockedExchange((volatile LONG*)(call + 1), newRel);
    DWORD tmp; VirtualProtect(call + 1, 4, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    Log("hook installed: call site +0x%llx, original lookup +0x%llx", (unsigned long long)(call - image), (unsigned long long)(target - image));
    return 0;
}

static bool IniFlag(const wchar_t* ini, const wchar_t* key, bool def) { return GetPrivateProfileIntW(L"" MOD_NAME, key, def ? 1 : 0, ini) != 0; }
static void LoadConfig()
{
    wchar_t ini[MAX_PATH]; swprintf(ini, MAX_PATH, L"%s\\" MOD_NAME L".ini", g_dir);
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) {
        FILE* f = _wfopen(ini, L"w");
        if (f) {
            fputs("; TurkceYama - changes apply the next time the game starts\n[" MOD_NAME "]\n"
                  "; 1 = translation on, 0 = off (original English)\nenabled=1\n"
                  "; 1 = replace the letters the game font lacks (g-breve, s-cedilla, dotless i, dotted I) with g/s/i/I\n"
                  "; 0 = raw UTF-8\nsafe_font=1\n"
                  "; 1 = write " MOD_NAME ".log\nlog=1\n", f);
            fclose(f);
        }
    }
    cfg_enabled = IniFlag(ini, L"enabled", true); cfg_safeFont = IniFlag(ini, L"safe_font", true);
    cfg_log = IniFlag(ini, L"log", true);
}

#ifndef TRYAMA_TEST
static DWORD WINAPI Worker(void*)
{
    LoadConfig();
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%s\\" MOD_NAME L".log", g_dir); DeleteFileW(p);
    Log(MOD_NAME " " MOD_VERSION " (ScriptHookVI %s)", shviVersion());
    if (!cfg_enabled) { Log("disabled in the ini, nothing changed"); return 0; }
    DWORD t0 = GetTickCount();
    int files = LoadAll();
    Log("%d files, %u entries, %u ms, safe_font=%d", files, (unsigned)g_entries.size(), (unsigned)(GetTickCount() - t0), (int)cfg_safeFont);
    if (g_entries.empty()) { Log("no translations found beside the mod, nothing changed"); return 0; }
    uint8_t* base = nullptr;
    for (int i = 0; i < 1200 && !base; ++i) {            // the game image appears a little after start
        ShviStatus st = { sizeof(ShviStatus) }; shviGetStatus(&st);
        base = (uint8_t*)st.gameBase; if (!base) Sleep(250);
    }
    if (!base) { Log("ScriptHookVI never reported the game image, nothing changed"); return 0; }
    auto dos = (IMAGE_DOS_HEADER*)base; auto nt = (IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    uint8_t* imageEnd = base + nt->OptionalHeader.SizeOfImage;
    auto sec = IMAGE_FIRST_SECTION(nt); int rc = 1;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        if (sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) { rc = InstallHook(base + sec[i].VirtualAddress, base + sec[i].VirtualAddress + sec[i].Misc.VirtualSize, base, imageEnd); break; }
    (void)rc;
    return 0;
}

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(mod);
        InitializeCriticalSection(&g_lock);
        GetModuleFileNameW(mod, g_dir, MAX_PATH);
        wchar_t* s = wcsrchr(g_dir, L'\\'); if (s) *s = 0;
        HANDLE h = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr); if (h) CloseHandle(h);
    }
    return TRUE;
}
#else
// Self-test: turkce_yama_test.exe <folder with tsv files> <hash hex> - builds a stand-in for the game's call
// site, installs the hook on it and checks both the translated and the pass-through path.
struct FakeText { void** vtable; uint32_t hash; char text[32]; };
static bool FakeGetText(FakeText* t, uint64_t, uint64_t* result, uint64_t) { result[3] = (uint64_t)t->text; return true; }
static uint64_t FakeOther(FakeText* t) { return 1000 + t->hash; }
static void* g_fakeVt[8] = { (void*)FakeOther, (void*)FakeGetText, (void*)FakeOther, (void*)FakeOther, (void*)FakeOther, (void*)FakeOther, (void*)FakeOther, (void*)FakeOther };
static void* FakeLookup(uint32_t bank, uint32_t hash)
{
    static FakeText t[2]; static int n;
    if (bank == 7) return nullptr;
    FakeText* o = &t[n++ & 1]; o->vtable = g_fakeVt; o->hash = hash; sprintf(o->text, "orig-%08x", hash); return o;
}
static const char* TextOf(void* object) { uint64_t r[6] = {}; return ((TextFn)(*(void***)object)[1])(object, 0, r, 0) ? (const char*)r[3] : nullptr; }
int wmain(int argc, wchar_t** argv)
{
    if (argc < 3) return 2;
    InitializeCriticalSection(&g_lock);
    wcscpy(g_dir, argv[1]); cfg_log = false; cfg_safeFont = true;
    DWORD t0 = GetTickCount(); int files = LoadAll();
    printf("%d files, %u entries, %lu ms, pool %u bytes\n", files, (unsigned)g_entries.size(), GetTickCount() - t0, (unsigned)g_pool.size());
    uint8_t* img = (uint8_t*)VirtualAlloc(nullptr, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    memset(img, 0xCC, 0x10000);
    // thunk to FakeLookup inside the "image", then the caller: push rsi/push r12/sub rsp,38/mov [rsp+2C],ecx/mov esi,edx/<site>/add rsp,38/pop r12/pop rsi/ret
    uint8_t* thunk = img + 0x100; thunk[0] = 0x48; thunk[1] = 0xB8; void* f = (void*)FakeLookup; memcpy(thunk + 2, &f, 8); thunk[10] = 0xFF; thunk[11] = 0xE0;
    uint8_t* fn = img + 0x200; uint8_t* p = fn;
    const uint8_t pre[] = { 0x56, 0x41, 0x54, 0x48, 0x83, 0xEC, 0x38, 0x89, 0x4C, 0x24, 0x2C, 0x8B, 0xF2 };
    memcpy(p, pre, sizeof pre); p += sizeof pre;
    memcpy(p, SITE, sizeof SITE); int32_t rel = (int32_t)(thunk - (p + 11)); memcpy(p + 7, &rel, 4); p += sizeof SITE;
    const uint8_t post[] = { 0x48, 0x83, 0xC4, 0x38, 0x41, 0x5C, 0x5E, 0xC3 };
    memcpy(p, post, sizeof post);
    auto call = (void* (*)(uint32_t, uint32_t))fn;
    uint32_t known = wcstoul(argv[2], nullptr, 16);
    bool ok = !strncmp(TextOf(call(3, known)), "orig-", 5);
    int rc = InstallHook(img, img + 0x10000, img, img + 0x10000);
    void* a = call(3, known); void* b = call(3, 0x00000001); void* c = call(7, known);
    std::string ta = a ? TextOf(a) : "(null)", tb = b ? TextOf(b) : "(null)";
    bool forwards = a != nullptr;
    for (int i = 0; a && i < 8; ++i) if (i != 1 && ((uint64_t (*)(void*))(*(void***)a)[i])(a) != 1000ull + known) forwards = false;
    printf("install=%d  %08x -> \"%s\"  00000001 -> \"%s\"  missing bank -> %p  other functions pass through: %d  served=%ld\n", rc, known, ta.c_str(), tb.c_str(), c, (int)forwards, g_served);
    ok = ok && rc == 0 && !c && forwards && strncmp(ta.c_str(), "orig-", 5) && tb == "orig-00000001" && g_served == 1 && InstallHook(img, img + 0x10000, img, img + 0x10000) == 2;
    puts(ok ? "RESULT: PASS" : "RESULT: FAIL");
    return ok ? 0 : 1;
}
#endif
