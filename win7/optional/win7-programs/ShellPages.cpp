// Shows "Windows Update" and "Get Programs" as pages of the Control Panel window itself.
// Explorer loads this file and moves between the pages on its own (address bar, Back, Forward); the contents are
// drawn by Win7Programs.exe in a child window, so an error there can't take Explorer down.
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <string>
#include <new>

static const CLSID kUpdate = {0x36eef7db, 0x88ad, 0x4e81, {0xad, 0x49, 0x0e, 0x31, 0x3f, 0x0c, 0x35, 0xf8}};
static const CLSID kPrograms = {0x6b0b2f0e, 0x5f0c, 0x4c57, {0x9a, 0x3d, 0x41, 0x7e, 0x6d, 0x2c, 0x90, 0xb7}};
static HINSTANCE g_inst;
static LONG g_refs;
static const WCHAR kHost[] = L"Win7ProgramsView";
static const UINT WM_GO = WM_APP + 1;

#ifdef TRACE
static void Log(PCWSTR f, ...) {
    WCHAR b[1200], p[MAX_PATH]; va_list a; va_start(a, f); wvsprintfW(b, f, a); va_end(a);
    GetTempPathW(MAX_PATH, p); lstrcatW(p, L"shellpages.log"); FILE* o = _wfopen(p, L"a, ccs=UTF-8"); if (o) { fwprintf(o, L"%ls\n", b); fclose(o); }
}
static void LogIid(PCWSTR w, REFIID i) { WCHAR s[50]; StringFromGUID2(i, s, 50); Log(L"%s %s", w, s); }
#else
#define Log(...) ((void)0)
#define LogIid(...) ((void)0)
#endif

// ---- items: { cb, mark, text }
#pragma pack(push, 1)
struct Item { USHORT cb; DWORD mark; WCHAR text[1]; };
#pragma pack(pop)
static const DWORD kMark = 0x37504757;  // "WGP7"
static const Item* Mine(PCUIDLIST_RELATIVE p) {
    auto i = (const Item*)p; if (!i || i->cb < 8 || i->mark != kMark || (i->cb & 1)) return nullptr;
    return *(const WCHAR UNALIGNED*)((const BYTE*)i + i->cb - 2) == 0 ? i : nullptr;
}
static std::wstring Text(const Item* i) { std::wstring s((i->cb - 6) / 2, 0); memcpy(&s[0], (const BYTE*)i + 6, i->cb - 6); s.resize(lstrlenW(s.c_str())); return s; }
static PITEMID_CHILD Make(const std::wstring& s) {
    size_t cb = 6 + (s.size() + 1) * 2; if (cb > 1000) return nullptr;
    auto p = (BYTE*)CoTaskMemAlloc(cb + 2); if (!p) return nullptr; ZeroMemory(p, cb + 2);
    *(USHORT*)p = (USHORT)cb; memcpy(p + 2, &kMark, 4); memcpy(p + 6, s.c_str(), (s.size() + 1) * 2); return (PITEMID_CHILD)p;
}
static bool Starts(const std::wstring& s, PCWSTR p) { return !s.compare(0, lstrlenW(p), p); }
static bool Good(const std::wstring& s) {
    if (s.size() > 300) return false;
    for (WCHAR c : s) if (c < 32) return false;
    return s == L"get" || s == L"installed" || s == L"update" || s == L"updatehistory" || Starts(s, L"find:") || Starts(s, L"store:");
}
static std::wstring Title(const std::wstring& p) {
    return p == L"installed" ? L"Installed Programs" : p == L"updatehistory" ? L"View update history" : p == L"update" ? L"Windows Update"
         : Starts(p, L"find:") ? L"Search: " + p.substr(5) : Starts(p, L"store:") ? L"Microsoft Store: " + p.substr(6) : L"Get Programs";
}
static HRESULT Str(const std::wstring& s, STRRET* r) { r->uType = STRRET_WSTR; return SHStrDupW(s.c_str(), &r->pOleStr); }

struct Unk { LONG n = 1; Unk() { InterlockedIncrement(&g_refs); } virtual ~Unk() { InterlockedDecrement(&g_refs); } };
#define REFS STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&n); } STDMETHODIMP_(ULONG) Release() { LONG r = InterlockedDecrement(&n); if (!r) delete this; return r; }

static std::wstring Exe() {
    WCHAR p[MAX_PATH]; GetModuleFileNameW(g_inst, p, MAX_PATH); PathRemoveFileSpecW(p); PathAppendW(p, L"Win7Programs.exe"); return p;
}
// Gives the page to the running program, or starts it.
static void Fill(HWND host, const std::wstring& page) {
    std::wstring m = std::to_wstring((unsigned long long)(ULONG_PTR)host) + L"|" + page;
    HWND s = FindWindowExW(HWND_MESSAGE, nullptr, nullptr, IsUserAnAdmin() ? L"Win7ProgramsServer admin" : L"Win7ProgramsServer")  /* only one with the same rights can draw here */;
    if (s) {
        DWORD pid = 0; GetWindowThreadProcessId(s, &pid); AllowSetForegroundWindow(pid);
        COPYDATASTRUCT c{1, (DWORD)((m.size() + 1) * 2), &m[0]}; DWORD_PTR r = 0;
        if (SendMessageTimeoutW(s, WM_COPYDATA, (WPARAM)host, (LPARAM)&c, SMTO_ABORTIFHUNG, 1500, &r) && r == 1) return;
    }
    std::wstring cmd = L"\"" + Exe() + L"\" /host "; WCHAR h[8];
    for (WCHAR c : m) { wsprintfW(h, L"%04x", c); cmd += h; }
    STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{};
    if (CreateProcessW(Exe().c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}

struct View final : Unk, IShellView {
    IShellBrowser* site = nullptr; HWND wnd = nullptr; PIDLIST_ABSOLUTE base; std::wstring page; FOLDERSETTINGS fs{FVM_ICON, 0};
    View(PCIDLIST_ABSOLUTE b, const std::wstring& p) : base(ILCloneFull(b)), page(p) {}
    ~View() { if (site) site->Release(); ILFree(base); }
    REFS
    STDMETHODIMP QueryInterface(REFIID i, void** o) { if (i == IID_IUnknown || i == IID_IOleWindow || i == IID_IShellView) { *o = (IShellView*)this; AddRef(); return S_OK; }
        LogIid(L"view?", i); *o = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP GetWindow(HWND* h) { *h = wnd; return wnd ? S_OK : E_FAIL; }
    STDMETHODIMP ContextSensitiveHelp(BOOL) { return E_NOTIMPL; }
    STDMETHODIMP TranslateAccelerator(MSG*) { return S_FALSE; }
    STDMETHODIMP EnableModeless(BOOL) { return S_OK; }
    STDMETHODIMP UIActivate(UINT) { return S_OK; }
    STDMETHODIMP Refresh() { if (wnd) Fill(wnd, page); return S_OK; }
    STDMETHODIMP CreateViewWindow(IShellView*, LPCFOLDERSETTINGS f, IShellBrowser* b, RECT* r, HWND* out) {
        *out = nullptr; HWND parent; if (!b || FAILED(b->GetWindow(&parent))) return E_FAIL;
        site = b; site->AddRef(); if (f) fs = *f;
        WNDCLASSW wc{}; wc.lpfnWndProc = Proc; wc.hInstance = g_inst; wc.lpszClassName = kHost; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&wc);
        wnd = CreateWindowExW(WS_EX_CONTROLPARENT, kHost, L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_TABSTOP, r->left, r->top, r->right - r->left, r->bottom - r->top, parent, nullptr, g_inst, this);
        if (!wnd) return E_FAIL;
        Fill(wnd, page); ShowWindow(wnd, SW_SHOW); *out = wnd; return S_OK;
    }
    STDMETHODIMP DestroyViewWindow() { if (wnd) { HWND h = wnd; wnd = nullptr; DestroyWindow(h); } if (site) { site->Release(); site = nullptr; } return S_OK; }
    STDMETHODIMP GetCurrentInfo(LPFOLDERSETTINGS f) { *f = fs; return S_OK; }
    STDMETHODIMP AddPropertySheetPages(DWORD, LPFNSVADDPROPSHEETPAGE, LPARAM) { return S_OK; }
    STDMETHODIMP SaveViewState() { return S_OK; }
    STDMETHODIMP SelectItem(PCUITEMID_CHILD, SVSIF) { return S_OK; }
    STDMETHODIMP GetItemObject(UINT, REFIID i, void** o) { LogIid(L"itemobject", i); *o = nullptr; return E_NOTIMPL; }

    void Go(const std::wstring& to) {
        if (!site) return; PIDLIST_ABSOLUTE p = nullptr;
        if (Starts(to, L"cp:")) SHParseDisplayName(to.c_str() + 3, nullptr, &p, 0, nullptr);
        else if (Good(to)) {
            bool upd = Starts(to, L"update"); WCHAR id[50]; StringFromGUID2(upd ? kUpdate : kPrograms, id, 50);
            std::wstring n = std::wstring(L"::{26EE0668-A00A-44D7-9371-BEB064C98683}\\0\\::") + id; if (to != L"update" && to != L"get") n += L"\\" + to;
            SHParseDisplayName(n.c_str(), nullptr, &p, 0, nullptr);
        }
        if (p) { IShellBrowser* s = site; s->AddRef(); s->BrowseObject(p, SBSP_SAMEBROWSER | SBSP_ABSOLUTE); s->Release(); ILFree(p); }
    }
    static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        auto v = (View*)GetWindowLongPtrW(h, GWLP_USERDATA); HWND in = ::GetWindow(h, GW_CHILD);
        switch (m) {
        case WM_SIZE: if (in) SetWindowPos(in, nullptr, 0, 0, LOWORD(l), HIWORD(l), SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS); return 0;
        case WM_SETFOCUS: if (in) PostMessageW(in, WM_APP + 2, 0, 0); return 0;
        case WM_ERASEBKGND: {  // the same colours as the page, so nothing flashes before it is drawn
            RECT r; GetClientRect(h, &r); int x = MulDiv(200, GetDeviceCaps((HDC)w, LOGPIXELSX), 96); TRIVERTEX t[2] = {{0, 0, 0xd900, 0xe500, 0xf300, 0}, {x, r.bottom, 0xe600, 0xf200, 0xfe00, 0}};
            GRADIENT_RECT g{0, 1}; GradientFill((HDC)w, t, 2, &g, 1, GRADIENT_FILL_RECT_V); r.left = x; FillRect((HDC)w, &r, GetSysColorBrush(COLOR_WINDOW)); return 1; }
        case WM_COPYDATA: {    // the program asks for another page; leave its call before moving
            auto c = (COPYDATASTRUCT*)l; if (c->dwData != 2 || c->cbData < 4 || c->cbData > 2000 || (c->cbData & 1)) return 0;
            auto s = new (std::nothrow) std::wstring((WCHAR*)c->lpData, c->cbData / 2 - 1); if (!s) return 0; if (!PostMessageW(h, WM_GO, 0, (LPARAM)s)) delete s; return 1; }
        case WM_GO: { auto s = (std::wstring*)l; if (v) { v->AddRef(); v->Go(*s); v->Release(); } delete s; return 0; }
        case WM_NCDESTROY: SetWindowLongPtrW(h, GWLP_USERDATA, 0); break;
        }
        return DefWindowProcW(h, m, w, l);
    }
};

// Explorer asks the folder which parts its window has. The interfaces are not documented: this is the object Explorer itself
// makes when a folder has no answer, only with another kind of window: just the page, without the folder list, command bar and details pane.
static const IID kLayout = {0x176c11b1, 0x4302, 0x4164, {0x84, 0x30, 0xd5, 0xa9, 0xf0, 0xee, 0xac, 0xdb}};
static const CLSID kCommonLayout = {0xc206f324, 0xbb45, 0x4765, {0x93, 0xff, 0x3b, 0xca, 0x73, 0x06, 0xff, 0x2e}};
struct __declspec(novtable) ICommonLayout : IUnknown { virtual HRESULT WINAPI SetKind(int kind) = 0; };
static const IID kCommonLayoutIid = {0xd72ff553, 0xae8f, 0x4dae, {0x9e, 0xe8, 0x83, 0x3a, 0x9e, 0x02, 0x5c, 0xb0}};
// The definition itself: Explorer takes the parts of its window from this text. The stock text also has the folder list, the details pane
// and the preview pane; here is only the page.
struct __declspec(novtable) ILayout : IUnknown { virtual HRESULT WINAPI GetText(IStream** s) = 0; virtual HRESULT WINAPI Other(const void* id, int* found, void** o) = 0; };
struct PageLayout final : Unk, ILayout {
    ILayout* stock; explicit PageLayout(ILayout* s) : stock(s) {}
    ~PageLayout() { stock->Release(); }
    REFS
    STDMETHODIMP QueryInterface(REFIID i, void** o) { if (i == IID_IUnknown || i == kLayout) { *o = (ILayout*)this; AddRef(); return S_OK; } LogIid(L"layout?", i); *o = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP GetText(IStream** o) {
        static const WCHAR t[] = L"<duixml>\r\n<Element resid=\"FolderLayout\" layout=\"shellborderlayout()\" sheet=\"genericlayoutstyle\">\r\n"
            L"<Element id=\"atom(ViewHostContainer)\" layoutpos=\"Client\" sheet=\"genericlayoutstyle\" layout=\"filllayout()\">\r\n"
            L"<ViewHost id=\"atom(clientviewhost)\" layout=\"borderlayout()\">\r\n</ViewHost>\r\n</Element>\r\n</Element>\r\n</duixml>\r\n";
        IUnknown* u = nullptr; HRESULT h = stock->GetText((IStream**)&u); if (FAILED(h) || !u) return h;
        IStream* s = nullptr; LARGE_INTEGER z{}; ULARGE_INTEGER n; n.QuadPart = sizeof t; ULONG w = 0;
        // any refusal leaves the stock text
        if (SUCCEEDED(u->QueryInterface(IID_PPV_ARGS(&s)))) { HRESULT a = s->SetSize(n), b = s->Seek(z, STREAM_SEEK_SET, nullptr), c = s->Write(t, sizeof t, &w); s->Seek(z, STREAM_SEEK_SET, nullptr); Log(L"text %x %x %x", a, b, c); (void)a; (void)b; (void)c; s->Release(); }
        *o = (IStream*)u; return h;
    }
    STDMETHODIMP Other(const void* id, int* found, void** o) { return stock->Other(id, found, o); }
};
static HRESULT Layout(void** o) {
    ICommonLayout* c; HRESULT h = CoCreateInstance(kCommonLayout, nullptr, CLSCTX_INPROC_SERVER, kCommonLayoutIid, (void**)&c); if (FAILED(h)) return h;
    h = c->SetKind(16); ILayout* l = nullptr; if (SUCCEEDED(h)) h = c->QueryInterface(kLayout, (void**)&l); c->Release();
    if (SUCCEEDED(h)) { auto p = new (std::nothrow) PageLayout(l); *o = p ? (ILayout*)p : l; } Log(L"layout %x", h); return h;
}

struct PageFolder final
 : Unk, IShellFolder2, IPersistFolder2 {
    CLSID id; PIDLIST_ABSOLUTE pidl = nullptr; std::wstring page;
    explicit PageFolder(REFCLSID c) : id(c), page(IsEqualCLSID(c, kUpdate) ? L"update" : L"get") {}
    ~PageFolder() { ILFree(pidl); }
    REFS
    STDMETHODIMP QueryInterface(REFIID i, void** o) {
        if (i == IID_IUnknown || i == IID_IShellFolder || i == IID_IShellFolder2) *o = (IShellFolder2*)this;
        else if (i == IID_IPersist || i == IID_IPersistFolder || i == IID_IPersistFolder2) *o = (IPersistFolder2*)this;
        else { LogIid(L"folder?", i); *o = nullptr; return E_NOINTERFACE; }
        AddRef(); return S_OK;
    }
    STDMETHODIMP GetClassID(CLSID* c) { *c = id; return S_OK; }
    STDMETHODIMP Initialize(PCIDLIST_ABSOLUTE p) { ILFree(pidl); pidl = ILCloneFull(p); return pidl ? S_OK : E_OUTOFMEMORY; }
    STDMETHODIMP GetCurFolder(PIDLIST_ABSOLUTE* p) { *p = nullptr; if (!pidl) return S_FALSE; *p = ILCloneFull(pidl); return *p ? S_OK : E_OUTOFMEMORY; }

    STDMETHODIMP ParseDisplayName(HWND, IBindCtx*, PWSTR n, ULONG* eaten, PIDLIST_RELATIVE* p, ULONG* attr) {
        *p = nullptr; std::wstring s(n ? n : L""); if (!Good(s)) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        if (eaten) *eaten = (ULONG)s.size(); *p = (PIDLIST_RELATIVE)Make(s); if (attr) *attr &= SFGAO_FOLDER | SFGAO_BROWSABLE; return *p ? S_OK : E_OUTOFMEMORY;
    }
    STDMETHODIMP EnumObjects(HWND, SHCONTF, IEnumIDList** e) { *e = nullptr; return S_FALSE; }
    STDMETHODIMP BindToObject(PCUIDLIST_RELATIVE p, IBindCtx*, REFIID i, void** o) {
        *o = nullptr; auto it = Mine(p); if (!it || !ILIsEmpty(ILNext(p))) return E_INVALIDARG;
        std::wstring s = Text(it); if (!Good(s)) return E_INVALIDARG;
        auto f = new (std::nothrow) PageFolder(id); if (!f) return E_OUTOFMEMORY; f->page = s; f->pidl = ILCombine(pidl, p); HRESULT h = f->QueryInterface(i, o); f->Release(); return h;
    }
    STDMETHODIMP BindToStorage(PCUIDLIST_RELATIVE, IBindCtx*, REFIID, void** o) { *o = nullptr; return E_NOTIMPL; }
    STDMETHODIMP CompareIDs(LPARAM, PCUIDLIST_RELATIVE a, PCUIDLIST_RELATIVE b) { auto x = Mine(a), y = Mine(b); int r = x && y ? lstrcmpiW(Text(x).c_str(), Text(y).c_str()) : (x != nullptr) - (y != nullptr); return MAKE_HRESULT(SEVERITY_SUCCESS, 0, (USHORT)(short)r); }
    STDMETHODIMP CreateViewObject(HWND, REFIID i, void** o) {
        *o = nullptr; if (i == kLayout) return Layout(o);
        if (i != IID_IShellView) { LogIid(L"viewobject", i); return E_NOINTERFACE; }
        auto v = new (std::nothrow) View(pidl, page); if (!v) return E_OUTOFMEMORY; HRESULT h = v->QueryInterface(i, o); v->Release(); return h;
    }
    STDMETHODIMP GetAttributesOf(UINT, PCUITEMID_CHILD_ARRAY, SFGAOF* a) { *a &= SFGAO_FOLDER | SFGAO_BROWSABLE; return S_OK; }
    STDMETHODIMP GetUIObjectOf(HWND, UINT c, PCUITEMID_CHILD_ARRAY p, REFIID i, UINT*, void** o) {
        *o = nullptr; if (c != 1 || !Mine(p[0]) || (i != IID_IExtractIconW && i != IID_IExtractIconA)) return E_NOINTERFACE;
        IDefaultExtractIconInit* d; HRESULT h = SHCreateDefaultExtractIcon(IID_PPV_ARGS(&d)); if (FAILED(h)) return h;
        bool u = IsEqualCLSID(id, kUpdate); d->SetNormalIcon(u ? L"wucltux.dll" : L"appwiz.cpl", u ? -1 : -1500); h = d->QueryInterface(i, o); d->Release(); return h;
    }
    STDMETHODIMP GetDisplayNameOf(PCUITEMID_CHILD p, SHGDNF f, STRRET* r) {
        auto i = Mine(p); if (!i) return E_INVALIDARG; std::wstring s = Text(i); if (!(f & SHGDN_FORPARSING) || (f & SHGDN_FORADDRESSBAR)) return Str(Title(s), r);
        if (f & SHGDN_INFOLDER) return Str(s, r);
        PWSTR n; HRESULT h = SHGetNameFromIDList(pidl, SIGDN_DESKTOPABSOLUTEPARSING, &n); if (FAILED(h)) return h; h = Str(std::wstring(n) + L"\\" + s, r); CoTaskMemFree(n); return h;
    }
    STDMETHODIMP SetNameOf(HWND, PCUITEMID_CHILD, PCWSTR, SHGDNF, PITEMID_CHILD*) { return E_NOTIMPL; }
    STDMETHODIMP GetDefaultSearchGUID(GUID*) { return E_NOTIMPL; }
    STDMETHODIMP EnumSearches(IEnumExtraSearch** e) { *e = nullptr; return E_NOTIMPL; }
    STDMETHODIMP GetDefaultColumn(DWORD, ULONG* a, ULONG* b) { *a = *b = 0; return S_OK; }
    STDMETHODIMP GetDefaultColumnState(UINT, SHCOLSTATEF*) { return E_NOTIMPL; }
    STDMETHODIMP GetDetailsEx(PCUITEMID_CHILD, const SHCOLUMNID*, VARIANT*) { return E_NOTIMPL; }
    STDMETHODIMP GetDetailsOf(PCUITEMID_CHILD, UINT, SHELLDETAILS*) { return E_NOTIMPL; }
    STDMETHODIMP MapColumnToSCID(UINT, SHCOLUMNID*) { return E_NOTIMPL; }
};

struct Factory final : Unk, IClassFactory {
    CLSID id; explicit Factory(REFCLSID c) : id(c) {}
    REFS
    STDMETHODIMP QueryInterface(REFIID i, void** o) { if (i == IID_IUnknown || i == IID_IClassFactory) { *o = (IClassFactory*)this; AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP CreateInstance(IUnknown* u, REFIID i, void** o) { *o = nullptr; if (u) return CLASS_E_NOAGGREGATION; auto f = new (std::nothrow) PageFolder(id); if (!f) return E_OUTOFMEMORY; HRESULT h = f->QueryInterface(i, o); f->Release(); return h; }
    STDMETHODIMP LockServer(BOOL l) { l ? InterlockedIncrement(&g_refs) : InterlockedDecrement(&g_refs); return S_OK; }
};
extern "C" __declspec(dllexport) HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID i, void** o) {
    *o = nullptr; if (!IsEqualCLSID(c, kUpdate) && !IsEqualCLSID(c, kPrograms)) return CLASS_E_CLASSNOTAVAILABLE;
    auto f = new (std::nothrow) Factory(c); if (!f) return E_OUTOFMEMORY; HRESULT h = f->QueryInterface(i, o); f->Release(); return h;
}
extern "C" __declspec(dllexport) HRESULT WINAPI DllCanUnloadNow() { return S_FALSE; }  // window classes stay registered
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) { if (r == DLL_PROCESS_ATTACH) { g_inst = h; DisableThreadLibraryCalls(h); } return TRUE; }
