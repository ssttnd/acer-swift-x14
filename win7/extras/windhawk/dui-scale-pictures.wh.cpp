// ==WindhawkMod==
// @id              dui-scale-pictures
// @name            Scale pictures in classic windows
// @description     Makes icons and pictures in Control Panel style (DirectUI) windows follow the display scale instead of staying at their 96 DPI size
// @version         1.2.0
// @author          ssttnd
// @github          https://github.com/ssttnd
// @include         explorer.exe
// @include         control.exe
// @include         rundll32.exe
// @include         msdt.exe
// @include         StikyNot.exe
// @include         Magnify.exe
// @include         perfmon.exe
// @include         resmon.exe
// @include         sdclt.exe
// @include         DevicePairingWizard.exe
// @include         WorkFolders.exe
// @include         UserAccountControlSettings.exe
// @compilerOptions -lgdi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Scale pictures in classic windows
Windows 7 layouts give some icons a size in raw pixels (`icon(1,48,48)`) and some
pictures no size at all, so they stay tiny when the display scale is above 100%.
The mod changes them to the scaled form (`48rp`, `sgraphic`) while a layout is being loaded.
Sizes that already follow the scale are left alone, so it works at any scale and
does nothing at 100%. No files are changed.

Enlarged versions of pictures are used when they exist:
`%ProgramData%\Windhawk\hidpi-art\<module>\<id>.bmp` (32 bpp, any size above the original).
*/
// ==/WindhawkModReadme==

#include <windhawk_utils.h>
#include <math.h>
#include <string>
#include <vector>
using std::wstring;

static int g_dpi = 96;

static bool IdChar(wchar_t c) { return iswalnum(c) || c == L'_'; }
static wstring Trim(const wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
    return a == wstring::npos ? L"" : s.substr(a, b - a + 1);
}
static bool Digits(const wstring& s) {
    if (s.empty()) return false;
    for (wchar_t c : s) if (c < L'0' || c > L'9') return false;
    return true;
}

static bool BitmapSize(HMODULE m, int id, int* w, int* h) {
    HRSRC r = FindResourceW(m, MAKEINTRESOURCEW(id), RT_BITMAP);
    HGLOBAL g = r && SizeofResource(m, r) > sizeof(BITMAPINFOHEADER) ? LoadResource(m, r) : nullptr;
    auto bi = g ? (BITMAPINFOHEADER*)LockResource(g) : nullptr;
    if (!bi || bi->biSize < sizeof(BITMAPINFOHEADER)) return false;
    *w = bi->biWidth; *h = abs(bi->biHeight);
    return *w > 0 && *h > 0 && *w < 2000 && *h < 2000;
}

// name of the attribute whose value contains position p
static bool InContent(const wchar_t* s, size_t p) {
    while (p && s[p] != L'"') { if (s[p] == L'<' || s[p] == L'>') return false; p--; }
    if (!p) return false;
    p--;
    while (p && iswspace(s[p])) p--;
    if (s[p] != L'=') return false;
    do { if (!p) return false; p--; } while (iswspace(s[p]));
    size_t e = p + 1;
    while (p && IdChar(s[p - 1])) p--;
    return e - p == 7 && !_wcsnicmp(s + p, L"content", 7);
}

static bool Rewrite(const wchar_t* s, HMODULE inst, wstring& out) {
    size_t n = wcslen(s), last = 0;
    static const struct { const wchar_t* t; int len; bool icon; } kinds[] = {
        {L"icon(", 5, true}, {L"graphic(", 8, false}, {L"resbmp(", 7, false}, {L"rcbmp(", 6, false}};
    for (size_t i = 0; i < n; i++) {
        if (s[i] != L'i' && s[i] != L'g' && s[i] != L'r') continue;
        if (i && IdChar(s[i - 1])) continue;
        for (auto& k : kinds) {
            if (wcsncmp(s + i, k.t, k.len)) continue;
            std::vector<wstring> a(1);
            size_t p = i + k.len; int depth = 0;
            for (; p < n && p < i + 400; p++) {
                if (s[p] == L')' && !depth) break;
                if (s[p] == L'(') depth++;
                if (s[p] == L')') depth--;
                if (s[p] == L',' && !depth) a.emplace_back(); else a.back() += s[p];
            }
            if (p >= n || s[p] != L')') break;
            bool hit = false;
            if (k.icon) {
                if (a.size() > 2) {
                    wstring w = Trim(a[1]), h = Trim(a[2]);
                    if (Digits(w) && Digits(h) && w != L"0" && h != L"0") { a[1] = w + L"rp"; a[2] = h + L"rp"; hit = true; }
                }
            } else if ((a.size() < 5 || (Trim(a[3]) == L"0" && Trim(a[4]) == L"0")) && InContent(s, i)) {
                HMODULE m = inst;
                wstring lib = Trim(a.back());
                bool own = false;
                if (!lib.compare(0, 8, L"library(")) {
                    lib = Trim(lib.substr(8, lib.find(L')') - 8));
                    m = GetModuleHandleW(lib.c_str());
                    if (!m) { m = LoadLibraryExW(lib.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_SEARCH_SYSTEM32); own = m != nullptr; }
                }
                int id = (int)wcstol(Trim(a[0]).c_str(), nullptr, 0), w, h;
                if (m && id > 0 && BitmapSize(m, id, &w, &h)) hit = true;
                if (own) FreeLibrary(m);
            }
            if (hit) {
                out.append(s + last, i - last).append(k.icon ? k.t : L"sgraphic(");  // sgraphic is the scaled form of graphic
                for (size_t q = 0; q < a.size(); q++) { if (q) out += L','; out += a[q]; }
                out += L')'; last = p + 1;
                Wh_Log(L"%s", out.c_str() + out.size() - std::min<size_t>(out.size(), 70));
            }
            i = p;
            break;
        }
    }
    if (!last) return false;
    out.append(s + last);
    return true;
}

using SetXML_t = HRESULT(__fastcall*)(void*, PCWSTR, HINSTANCE, HINSTANCE);
static HRESULT Load(SetXML_t f, void* t, PCWSTR xml, HINSTANCE a, HINSTANCE b) {
    if (xml) {
        wstring out; bool changed = false;
        try { changed = Rewrite(xml, a ? a : b, out); } catch (...) { changed = false; }
        if (changed) {
            HRESULT hr = f(t, out.c_str(), a, b);
            if (SUCCEEDED(hr)) return hr;
            Wh_Log(L"changed layout refused: %08X", hr);
        }
    }
    return f(t, xml, a, b);
}
// Windows 7 modules bring their own copies of DirectUI under other names
static const wchar_t* const g_names[] = {L"dui70.dll", L"dui71.dll", L"dui77.dll", L"dui78.dll", L"dui16.dll", L"dui17.dll", L"dui81.dll"};
constexpr int kLibs = 7;
static SetXML_t g_orig[kLibs * 2];
static LONG g_done[kLibs];
template <int N> static HRESULT __fastcall Hook(void* t, PCWSTR x, HINSTANCE a, HINSTANCE b) { return Load(g_orig[N], t, x, a, b); }
static const SetXML_t g_hooks[kLibs * 2] = {Hook<0>, Hook<1>, Hook<2>, Hook<3>, Hook<4>, Hook<5>, Hook<6>, Hook<7>, Hook<8>, Hook<9>, Hook<10>, Hook<11>, Hook<12>, Hook<13>};
static bool HookLibraries() {
    bool any = false;
    for (int i = 0; i < kLibs; i++) {
        if (g_done[i]) continue;
        HMODULE m = GetModuleHandleW(g_names[i]);
        if (!m || InterlockedExchange(&g_done[i], 1)) continue;
        void* a = (void*)GetProcAddress(m, "?SetXML@DUIXmlParser@DirectUI@@QEAAJPEBGPEAUHINSTANCE__@@1@Z");
        void* b = (void*)GetProcAddress(m, "?SetPreprocessedXML@DUIXmlParser@DirectUI@@QEAAJPEBGPEAUHINSTANCE__@@1@Z");
        if (a) any |= !!Wh_SetFunctionHook(a, (void*)g_hooks[i * 2], (void**)&g_orig[i * 2]);
        if (b && b != a) any |= !!Wh_SetFunctionHook(b, (void*)g_hooks[i * 2 + 1], (void**)&g_orig[i * 2 + 1]);
        Wh_Log(L"%s hooked", g_names[i]);
    }
    return any;
}
using LoadLibraryExW_t = decltype(&LoadLibraryExW);
static LoadLibraryExW_t LoadLibraryExW_orig;
static HMODULE WINAPI LoadLibraryExW_hook(LPCWSTR n, HANDLE h, DWORD f) {
    HMODULE m = LoadLibraryExW_orig(n, h, f);
    DWORD err = GetLastError();
    if (m && !((ULONG_PTR)m & 3) && HookLibraries()) Wh_ApplyHookOperations();
    SetLastError(err);
    return m;
}
struct Pic { int w = 0, h = 0; std::vector<DWORD> p; };
static bool Pixels(HBITMAP b, Pic& o) {
    BITMAP bm;
    if (!b || !GetObjectW(b, sizeof bm, &bm) || bm.bmBitsPixel != 32) return false;
    o.w = bm.bmWidth; o.h = abs(bm.bmHeight); o.p.resize((size_t)o.w * o.h);
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), o.w, -o.h, 1, 32, BI_RGB}};
    HDC dc = GetDC(nullptr);
    int r = GetDIBits(dc, b, 0, o.h, o.p.data(), &bi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    return r == o.h;
}
static float Cubic(float x) {
    x = fabsf(x);
    return x < 1 ? 1.5f * x * x * x - 2.5f * x * x + 1 : x < 2 ? -.5f * x * x * x + 2.5f * x * x - 4 * x + 2 : 0;
}
// colours are weighted by alpha, so transparent pixels do not leave a fringe
static HBITMAP Resize(const Pic& s, int W, int H) {
    bool pre = true, alpha = false;
    for (DWORD c : s.p) {
        BYTE a = c >> 24; if (a) alpha = true;
        if ((BYTE)c > a || (BYTE)(c >> 8) > a || (BYTE)(c >> 16) > a) pre = false;
    }
    std::vector<float> t((size_t)W * s.h * 4), v((size_t)s.w * s.h * 4);
    for (size_t i = 0; i < s.p.size(); i++) {
        DWORD c = s.p[i]; float a = alpha ? (c >> 24) : 255.f, m = pre || !alpha ? 1.f : a / 255;
        v[i * 4] = (BYTE)c * m; v[i * 4 + 1] = (BYTE)(c >> 8) * m; v[i * 4 + 2] = (BYTE)(c >> 16) * m; v[i * 4 + 3] = a;
    }
    auto pass = [](const std::vector<float>& in, std::vector<float>& out, int n, int N, int lines, int step, int lstep, int ostep, int olstep) {
        float k = (float)n / N, f = k > 1 ? k : 1;
        for (int x = 0; x < N; x++) {
            float c = (x + .5f) * k - .5f; int lo = (int)ceilf(c - 2 * f), hi = (int)floorf(c + 2 * f);
            for (int l = 0; l < lines; l++) {
                float r[4] = {}, sum = 0;
                for (int j = lo; j <= hi; j++) {
                    float w = Cubic((j - c) / f); int q = j < 0 ? 0 : j >= n ? n - 1 : j;
                    const float* p = &in[((size_t)l * lstep + (size_t)q * step) * 4];
                    for (int e = 0; e < 4; e++) r[e] += p[e] * w;
                    sum += w;
                }
                for (int e = 0; e < 4; e++) out[((size_t)l * olstep + (size_t)x * ostep) * 4 + e] = r[e] / sum;
            }
        }
    };
    std::vector<float> o((size_t)W * H * 4);
    pass(v, t, s.w, W, s.h, 1, s.w, 1, W);
    pass(t, o, s.h, H, W, W, 1, W, 1);
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), W, H, 1, 32, BI_RGB}};
    void* bits; HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!b) return nullptr;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float* q = &o[((size_t)y * W + x) * 4]; float a = std::min(255.f, std::max(0.f, q[3]));
        float m = pre || !alpha ? 1 : a > 0 ? 255 / a : 0, top = pre && alpha ? a : 255.f;
        auto u = [&](float z) { return (DWORD)lroundf(std::min(top, std::max(0.f, z * m))); };
        ((DWORD*)bits)[(size_t)(H - 1 - y) * W + x] = u(q[0]) | u(q[1]) << 8 | u(q[2]) << 16 | (alpha ? (DWORD)lroundf(a) << 24 : 0);
    }
    return b;
}

using LoadImageW_t = decltype(&LoadImageW);
static LoadImageW_t LoadImageW_orig;
static HANDLE WINAPI LoadImageW_hook(HINSTANCE m, LPCWSTR name, UINT type, int cx, int cy, UINT f) {
    int w, h;
    if (type == IMAGE_BITMAP && m && IS_INTRESOURCE(name) && cx > 0 && cy > 0 && !(f & LR_LOADFROMFILE) && g_dpi > 96 &&
        BitmapSize(m, LOWORD(name), &w, &h) && abs(cx - MulDiv(w, g_dpi, 96)) < 2 && abs(cy - MulDiv(h, g_dpi, 96)) < 2) {
        try {
            wchar_t path[MAX_PATH], file[MAX_PATH]; Pic p; bool ok = false;
            if (GetModuleFileNameW(m, path, MAX_PATH)) {
                wchar_t* base = wcsrchr(path, L'\\'); wchar_t root[MAX_PATH];
                if (GetEnvironmentVariableW(L"ProgramData", root, MAX_PATH) && base &&
                    _snwprintf_s(file, _TRUNCATE, L"%s\\Windhawk\\hidpi-art\\%s\\%d.bmp", root, base + 1, LOWORD(name)) > 0) {
                    HBITMAP b = (HBITMAP)LoadImageW_orig(nullptr, file, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
                    ok = Pixels(b, p); if (b) DeleteObject(b);
                }
            }
            if (!ok) { HBITMAP b = (HBITMAP)LoadImageW_orig(m, name, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION); ok = Pixels(b, p); if (b) DeleteObject(b); }
            if (ok) if (HBITMAP r = Resize(p, cx, cy)) return r;
        } catch (...) {}
    }
    return LoadImageW_orig(m, name, type, cx, cy, f);
}

// The battery module enlarges its 40 px pictures by itself and roughly
static Pic g_batArt;
using StretchBlt_t = decltype(&StretchBlt);
static StretchBlt_t StretchBlt_orig;
static BOOL WINAPI StretchBlt_hook(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, int sw, int sh, DWORD rop) {
    BITMAP bm;
    if (rop == SRCCOPY && w > sw && h > sh && w < 8000 && h < 400 && sw > 0 && sh > 0 && sx >= 0 && sy >= 0 &&
        GetObjectW(GetCurrentObject(s, OBJ_BITMAP), sizeof bm, &bm) && bm.bmWidth * 4 == g_batArt.w && abs(bm.bmHeight) * 4 == g_batArt.h &&
        (sx + sw) * 4 <= g_batArt.w && (sy + sh) * 4 <= g_batArt.h) {
        try {
            Pic p; p.w = sw * 4; p.h = sh * 4; p.p.resize((size_t)p.w * p.h);
            for (int j = 0; j < p.h; j++) memcpy(&p.p[(size_t)j * p.w], &g_batArt.p[(size_t)(sy * 4 + j) * g_batArt.w + sx * 4], (size_t)p.w * 4);
            if (HBITMAP b = Resize(p, w, h)) {
                HDC c = CreateCompatibleDC(d); HGDIOBJ o = SelectObject(c, b);
                BOOL ok = BitBlt(d, x, y, w, h, c, 0, 0, SRCCOPY);
                SelectObject(c, o); DeleteDC(c); DeleteObject(b);
                Wh_Log(L"battery %dx%d -> %dx%d", sw, sh, w, h);
                if (ok) return TRUE;
            }
        } catch (...) {}
    }
    return StretchBlt_orig(d, x, y, w, h, s, sx, sy, sw, sh, rop);
}
static void InitBattery() {
    wchar_t exe[MAX_PATH] = L"", file[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t* n = wcsrchr(exe, L'\\');
    if (!n || _wcsicmp(n + 1, L"explorer.exe") || !ExpandEnvironmentStringsW(L"%ProgramData%\\Windhawk\\hidpi-art\\batmeter.dll\\352.bmp", file, MAX_PATH)) return;
    HBITMAP b = (HBITMAP)LoadImageW(nullptr, file, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    bool ok = Pixels(b, g_batArt); if (b) DeleteObject(b);
    if (ok) WindhawkUtils::SetFunctionHook(StretchBlt, StretchBlt_hook, &StretchBlt_orig);
}

BOOL Wh_ModInit() {
    HDC dc = GetDC(nullptr);
    if (dc) { g_dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(nullptr, dc); }
    Wh_Log(L"dpi %d", g_dpi);
    if (g_dpi <= 96) return FALSE;
    InitBattery();
    HookLibraries();
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
    auto p = kb ? (LoadLibraryExW_t)GetProcAddress(kb, "LoadLibraryExW") : nullptr;
    if (p) WindhawkUtils::SetFunctionHook(p, LoadLibraryExW_hook, &LoadLibraryExW_orig);
    WindhawkUtils::SetFunctionHook(LoadImageW, LoadImageW_hook, &LoadImageW_orig);
    return TRUE;
}