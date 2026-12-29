// ==WindhawkMod==
// @id              logon-finger-hint
// @name            Fingerprint line on the Windows 7 sign-in screen
// @description     AuthUX shows only the password tile; this adds Windows' own "scan an enrolled finger" line under the password box
// @version         1.3.0
// @author          ssttnd
// @github          https://github.com/ssttnd
// @include         LogonUI.exe
// @compilerOptions -lwtsapi32 -lgdi32 -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Fingerprint line on the Windows 7 sign-in screen
The AuthUX sign-in screen draws one tile per user: the password. The fingerprint reader works
at the same time, but nothing says so, not even when a finger was not recognised. The mod adds the text of Windows' own fingerprint
provider under the password box: one for logging on, another for unlocking.
When a scan fails, the provider's message replaces the line for two seconds. After a good scan AuthUX opens the
fingerprint tile, which has a line of its own, so ours is only shown next to a visible password box.
That tile says "To sign in with your fingerprint, set up a PIN first" when the finger is tied to a password instead of
a PIN, although the finger was accepted; the mod puts the provider's own "Hello" there.
Nothing is shown when the user has no recorded finger, when logging on with a fingerprint
is turned off, or on the "change password" screen. No files are changed.
*/
// ==/WindhawkModReadme==

#include <windows.h>
#include <wtsapi32.h>

using Element = void; using Parser = void;
struct Dui {
    HRESULT (WINAPI *Create)(UINT, Element*, DWORD*, Element**); HRESULT (WINAPI *Add)(Element*, Element*); Element* (WINAPI *Find)(Element*, ATOM); ATOM (WINAPI *Id)(PCWSTR);
    HRESULT (WINAPI *Content)(Element*, PCWSTR); HRESULT (WINAPI *Font)(Element*, PCWSTR); HRESULT (WINAPI *Shadow)(Element*, int); HRESULT (WINAPI *Align)(Element*, int); HRESULT (WINAPI *Margin)(Element*, int, int, int, int);
    HRESULT (WINAPI *Color)(Element*, COLORREF); HRESULT (WINAPI *Accessible)(Element*, bool); HRESULT (WINAPI *Role)(Element*, int); HRESULT (WINAPI *Name)(Element*, PCWSTR); HRESULT (WINAPI *SetId)(Element*, PCWSTR); HRESULT (WINAPI *LayoutPos)(Element*, int); HRESULT (WINAPI *Visible)(Element*, bool); bool (WINAPI *IsVisible)(Element*); HRESULT (WINAPI *Class)(Element*, PCWSTR);
} D;
static bool LoadDui(HMODULE m) {
    struct { void** f; const char* n; } t[] = {{(void**)&D.Create, "?Create@Element@DirectUI@@SAJIPEAV12@PEAKPEAPEAV12@@Z"}, {(void**)&D.Add, "?Add@Element@DirectUI@@QEAAJPEAV12@@Z"}, {(void**)&D.Find, "?FindDescendent@Element@DirectUI@@QEAAPEAV12@G@Z"}, {(void**)&D.Id, "StrToID"},
        {(void**)&D.Content, "?SetContentString@Element@DirectUI@@QEAAJPEBG@Z"}, {(void**)&D.Font, "?SetFont@Element@DirectUI@@QEAAJPEBG@Z"}, {(void**)&D.Shadow, "?SetShadowIntensity@Element@DirectUI@@QEAAJH@Z"}, {(void**)&D.Align, "?SetContentAlign@Element@DirectUI@@QEAAJH@Z"}, {(void**)&D.Margin, "?SetMargin@Element@DirectUI@@QEAAJHHHH@Z"},
        {(void**)&D.Color, "?SetForegroundColor@Element@DirectUI@@QEAAJK@Z"}, {(void**)&D.Accessible, "?SetAccessible@Element@DirectUI@@QEAAJ_N@Z"}, {(void**)&D.Role, "?SetAccRole@Element@DirectUI@@QEAAJH@Z"}, {(void**)&D.Name, "?SetAccName@Element@DirectUI@@QEAAJPEBG@Z"}, {(void**)&D.SetId, "?SetID@Element@DirectUI@@QEAAJPEBG@Z"}, {(void**)&D.LayoutPos, "?SetLayoutPos@Element@DirectUI@@QEAAJH@Z"}, {(void**)&D.Visible, "?SetVisible@Element@DirectUI@@QEAAJ_N@Z"}, {(void**)&D.IsVisible, "?GetVisible@Element@DirectUI@@QEAA_NXZ"}, {(void**)&D.Class, "?SetClass@Element@DirectUI@@QEAAJPEBG@Z"}};
    for (auto& x : t) if (!(*x.f = (void*)GetProcAddress(m, x.n))) { Wh_Log(L"missing %S", x.n); return false; }
    return true;
}

static DWORD Reg(PCWSTR key, PCWSTR value, DWORD other) { DWORD v = 0, n = sizeof v; return RegGetValueW(HKEY_LOCAL_MACHINE, key, value, RRF_RT_REG_DWORD, nullptr, &v, &n) ? other : v; }
static bool FingerReady() {
    #define BIO L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WinBio\\"
    if (!Reg(BIO L"Credential Provider", L"Enabled", 1) || !Reg(L"SOFTWARE\\Policies\\Microsoft\\Biometrics", L"Enabled", 1) || !Reg(L"SOFTWARE\\Policies\\Microsoft\\Biometrics\\Credential Provider", L"Enabled", 1)) return false;
    WCHAR sid[200], key[400]; DWORD n = sizeof sid; if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI", L"LastLoggedOnUserSID", RRF_RT_REG_SZ, nullptr, sid, &n)) return false;
    wsprintfW(key, BIO L"AccountInfo\\%s", sid); return Reg(key, L"EnrolledFactors", 0) & 8; // WINBIO_TYPE_FINGERPRINT
}
enum Kind { LogOn, Unlock, Other };
static Kind Scenario() {
    DWORD session = 0, n = 0; ProcessIdToSessionId(GetCurrentProcessId(), &session); WTSINFOEXW* i = nullptr; Kind k = LogOn;
    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, session, WTSSessionInfoEx, (LPWSTR*)&i, &n) && i) { auto& s = i->Data.WTSInfoExLevel1; if (s.UserName[0]) k = s.SessionFlags == WTS_SESSIONSTATE_LOCK ? Unlock : Other; Wh_Log(L"user %d flags %d", s.UserName[0] != 0, s.SessionFlags); WTSFreeMemory(i); }
    return k;
}
static bool Text(Kind k, PWSTR out, int size) { // the provider's own words, so they follow its file
    HMODULE m = LoadLibraryExW(L"BioCredProv.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE); if (!m) return false;
    int n = LoadStringW(m, k == Unlock ? 3 : 2, out, size); FreeLibrary(m); return n > 0;
}
#define LINE L"FingerHintLine"
static void AddLine(Element* tile, PCWSTR text) { // in the frame that is only visible when the tile is opened; the tile puts its own fields before it
    Element* frame = D.Find(tile, D.Id(L"NonSelectorFieldsFrame")); Element* e = nullptr; if (!frame || FAILED(D.Create(0, frame, nullptr, &e)) || !e) { Wh_Log(L"no place for the line"); return; }
    HDC dc = GetDC(nullptr); int dpi = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(nullptr, dc);
    D.Content(e, text); D.Font(e, L"9;normal;shadow;Segoe UI"); D.Shadow(e, 75); D.Color(e, RGB(255, 255, 255)); D.Align(e, 1 /* top, centre */); D.Margin(e, 0, MulDiv(8, dpi, 96), 0, 0); D.SetId(e, LINE); D.LayoutPos(e, -3); D.Visible(e, false); // shown by Check
    D.Accessible(e, true); D.Role(e, 41); D.Name(e, text);
    HRESULT hr = D.Add(frame, e); Wh_Log(L"added: %08X %s", hr, text); // not inside Wh_Log: its arguments are skipped when logging is off
}

using LoadString_t = int (WINAPI*)(HINSTANCE, UINT, PWSTR, int); static LoadString_t LoadString_o;
// The provider loads a message from its own file at the moment it has something to say, usually on its own thread.
static HWND g_wnd; static DWORD g_ui; static Element* g_main; static Kind g_kind = LogOn;
enum { MSG_SAY = WM_APP + 1, MSG_CHECK };
static bool Failure(UINT id) { return id == 101 || id == 110 || id == 111 || (id >= 143 && id <= 159); }
static HMODULE Provider() { return GetModuleHandleW(L"BioCredProv.dll"); }
static Element* Line() { return g_main ? D.Find(g_main, D.Id(LINE)) : nullptr; } // looked up each time: tiles come and go
static void Say(PCWSTR t) { if (Element* e = Line()) { D.Content(e, t); D.Name(e, t); } }
static int g_edits; // password boxes of the newest tile; each gets a name to be found by
static void Check() { // once the tile is complete
    Element* e = Line(); if (!e) return; bool on = false; WCHAR n[40];
    for (int i = 0; i < g_edits && !on; i++) { wsprintfW(n, L"FingerHintBox%d", i); Element* x = D.Find(g_main, D.Id(n)); on = x && D.IsVisible(x); }
    Wh_Log(L"password boxes %d, visible %d", g_edits, on); D.LayoutPos(e, on ? -1 /* auto */ : -3 /* none */); D.Visible(e, on);
}
static LRESULT CALLBACK Proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    WCHAR t[300];
    if (m == MSG_SAY) { HMODULE p = Provider(); if (p && LoadString_o(p, (UINT)a, t, ARRAYSIZE(t)) > 0) { Say(t); SetTimer(w, 1, 2000, nullptr); } return 0; }
    if (m == WM_TIMER) { KillTimer(w, 1); if (Text(g_kind, t, ARRAYSIZE(t))) Say(t); return 0; }
    if (m == MSG_CHECK) { Check(); return 0; }
    return DefWindowProcW(w, m, a, b);
}
static void Listen() { // on the thread that owns the screen
    if (g_wnd) return;
    WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"FingerHintLine"; RegisterClassW(&c);
    g_ui = GetCurrentThreadId(); g_wnd = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
}

int WINAPI LoadString_h(HINSTANCE m, UINT id, PWSTR s, int n) {
    int r = LoadString_o(m, id, s, n);
    if (r > 0 && g_wnd && Failure(id) && m == Provider()) { Wh_Log(L"message %u", id); PostMessageW(g_wnd, MSG_SAY, id, 0); }
    return r;
}
using SetClass_t = HRESULT (WINAPI*)(Element*, PCWSTR); SetClass_t SetClass_o;
HRESULT WINAPI SetClass_h(Element* e, PCWSTR s) {
    HRESULT hr = SetClass_o(e, s);
    if (g_wnd && GetCurrentThreadId() == g_ui && s && !lstrcmpW(s, L"PasswordEdit")) { WCHAR n[40]; wsprintfW(n, L"FingerHintBox%d", g_edits++); D.SetId(e, n); PostMessageW(g_wnd, MSG_CHECK, 0, 0); }
    return hr;
}

static bool Hello(PWSTR out, int size) { // the provider's "Hello %1!s!" with the name shown on the tile
    HMODULE p = Provider(); WCHAR f[100], name[200]; DWORD n = sizeof name; if (!p || LoadString_o(p, 10, f, ARRAYSIZE(f)) <= 0) return false;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI", L"LastLoggedOnDisplayName", RRF_RT_REG_SZ, nullptr, name, &n) || !name[0]) return false;
    DWORD_PTR a[] = {(DWORD_PTR)name}; return FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, f, 0, 0, out, size, (va_list*)a) > 0;
}
using SetContent_t = HRESULT (WINAPI*)(Element*, PCWSTR); SetContent_t SetContent_o;
HRESULT WINAPI SetContent_h(Element* e, PCWSTR s) {
    WCHAR pin[300], t[300]; HMODULE p = Provider();
    if (g_wnd && GetCurrentThreadId() == g_ui && s && *s && p && ((LoadString_o(p, 112, pin, ARRAYSIZE(pin)) > 0 && !lstrcmpW(s, pin)) || !wcsncmp(s, L"To sign in", 10)) && Hello(t, ARRAYSIZE(t))) { Wh_Log(L"instead of: %s", s); s = t; }
    return SetContent_o(e, s);
}

using CreateElement_t = HRESULT (WINAPI*)(Parser*, PCWSTR, Element*, Element*, DWORD*, Element**); CreateElement_t CreateElement_o;
HRESULT WINAPI CreateElement_h(Parser* p, PCWSTR id, Element* a, Element* b, DWORD* c, Element** out) {
    HRESULT hr = CreateElement_o(p, id, a, b, c, out);
    if (FAILED(hr) || IS_INTRESOURCE(id) || !(a || (out && *out))) return hr;
    if (!lstrcmpW(id, L"MainFrame")) g_main = a ? a : *out; // a: an existing element the layout is put into
    else if (!lstrcmpW(id, L"UserTileTemplate") && out && *out) {
        WCHAR t[300]; Kind k = Scenario();
        if (k != Other && FingerReady() && Text(k, t, ARRAYSIZE(t))) { g_kind = k; Listen(); g_edits = 0; AddLine(*out, t); PostMessageW(g_wnd, MSG_CHECK, 0, 0); }
    }
    return hr;
}
BOOL Wh_ModInit() {
    HMODULE m = LoadLibraryExW(L"dui70.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), k = GetModuleHandleW(L"kernelbase.dll");
    void* f = m ? (void*)GetProcAddress(m, "?CreateElement@DUIXmlParser@DirectUI@@QEAAJPEBGPEAVElement@2@1PEAKPEAPEAV32@@Z") : nullptr; void* s = k ? (void*)GetProcAddress(k, "LoadStringW") : nullptr;
    return f && s && LoadDui(m) && Wh_SetFunctionHook(f, (void*)CreateElement_h, (void**)&CreateElement_o)
        && Wh_SetFunctionHook((void*)D.Class, (void*)SetClass_h, (void**)&SetClass_o) && Wh_SetFunctionHook((void*)D.Content, (void*)SetContent_h, (void**)&SetContent_o) && Wh_SetFunctionHook(s, (void*)LoadString_h, (void**)&LoadString_o);
}
