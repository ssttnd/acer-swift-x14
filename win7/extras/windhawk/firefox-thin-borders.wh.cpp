// ==WindhawkMod==
// @id              firefox-thin-borders
// @name            Firefox thin window borders
// @description     Removes the wide left/right/bottom window borders Firefox 135+ keeps when it draws its own title bar (custom themes like Geckium)
// @version         1.0.23
// @include         firefox.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lcomctl32 -lgdi32 -luxtheme
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Firefox thin window borders

Firefox 135 removed the `chromemargin` attribute that themes such as Geckium,
Echelon or BeautyFox used to get rid of the side and bottom window borders.
Since then those borders are always present, and with a Windows 7 style
theme they show up as thick glass strips.

This mod makes the Firefox window content cover those borders (the same way
Chromium does), only when Firefox draws its own title bar and the window is
not maximized. Resizing by dragging the window edges keeps working.

It also stops Windows from drawing its own window icon and title in the
glass area behind the tab strip (visible when the window is maximized).
*/
// ==/WindhawkModReadme==

#include <windhawk_utils.h>
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>

// Stop Windows from drawing its own icon, title and caption buttons in the glass
// area behind the tab strip (visible when the window is maximized).
static void HideSystemCaption(HWND hWnd) {
    const DWORD f = WTNCA_NODRAWICON | WTNCA_NODRAWCAPTION | WTNCA_NOSYSMENU;
    WTA_OPTIONS o = { f, f };
    SetWindowThemeAttribute(hWnd, WTA_NONCLIENT, &o, sizeof(o));
}

static const UINT_PTR kMaxFixTimer = 0x4642;  // 'FB'
static const UINT_PTR kRestoreTimer = 0x4643;

// Make Firefox recompute its non-client layout for the current window state.
static bool g_inRecalc = false;
static bool g_shrinkClient = false;  // client 1px shorter while set

static void RecalcFrame(HWND hWnd) {
    if (g_inRecalc) return;
    g_inRecalc = true;
    HideSystemCaption(hWnd);
    SetWindowPos(hWnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                     SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    // Firefox only re-lays out its content after a real size change, so
    // resize the window by one pixel and back.
    RECT w;
    GetWindowRect(hWnd, &w);
    const UINT f = SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    g_shrinkClient = true;
    SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    // The size goes back on a timer: Firefox must paint the smaller size first.
    SetTimer(hWnd, kRestoreTimer, 120, nullptr);
}

static bool IsTargetWindow(HWND hWnd) {
    if (!hWnd || (GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_CHILD)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hWnd, &pid);
    if (pid != GetCurrentProcessId()) return false;
    wchar_t cls[64] = {};
    GetClassNameW(hWnd, cls, ARRAYSIZE(cls));
    if (wcscmp(cls, L"MozillaWindowClass") != 0) return false;
    LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
    return (style & WS_THICKFRAME) && (style & WS_CAPTION);
}

static int ResizeBorder(HWND hWnd) {
    UINT dpi = GetDpiForWindow(hWnd);
    if (!dpi) dpi = 96;
    return GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
           GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
}

static UINT WindowDpi(HWND hWnd) {
    UINT dpi = GetDpiForWindow(hWnd);
    return dpi ? dpi : 96;
}

// Corner shape copied pixel by pixel from the frames the system theme draws
// for other windows (Notepad, 200% scale). For each row counted from the
// corner row: where the dark outline starts and where the window content
// starts. Row 0 is outline only. Rows past `n`: outline at 0, content at 1.
// Measured Notepad frame: outline 3,2,1,0,0,0 / content -,5,3,2,2,1.
// Made one step rounder on request:
//   row:      0  1  2  3  4  5  6
//   outline:  4  3  2  1  1  0  0
//   content:  -  6  4  3  2  2  1
struct CornerProfile { int n; int outline[8]; int content[8]; };
static CornerProfile Profile(HWND hWnd) {
    UINT dpi = WindowDpi(hWnd);
    if (dpi >= 168) return { 7, { 4, 3, 2, 1, 1, 0, 0 }, { 0, 6, 4, 3, 2, 2, 1 } };
    if (dpi >= 120) return { 5, { 3, 2, 1, 0, 0 }, { 0, 4, 3, 2, 1 } };
    return { 3, { 2, 1, 0 }, { 0, 3, 1 } };
}
static int CornerRow(const CornerProfile& p, int y, int h) {
    if (y < p.n) return y;
    if (h - 1 - y < p.n) return h - 1 - y;
    return -1;
}
// Outer edge (first outline pixel) of row y, same for left and right.
static int EdgeInset(const CornerProfile& p, int y, int h) {
    int r = CornerRow(p, y, h);
    return r < 0 ? 0 : p.outline[r];
}
// Last outline pixel of row y; the visible content starts right after it.
// Rows 0 and h-1 are entirely outline.
static int OutlineEnd(const CornerProfile& p, int y, int h) {
    int r = CornerRow(p, y, h);
    return r < 0 ? 0 : p.content[r] - 1;
}

// The visible Firefox area is the outline shape shrunk by one pixel; the
// one-pixel dark outline itself is drawn by the shadow window underneath,
// like the dark edge of the system frames. Square when maximized.
static void UpdateCorners(HWND hWnd) {
    if (IsZoomed(hWnd) || IsIconic(hWnd)) {
        SetWindowRgn(hWnd, nullptr, TRUE);
        return;
    }
    RECT wr;
    GetWindowRect(hWnd, &wr);
    int w = wr.right - wr.left, h = wr.bottom - wr.top;
    if (w <= 4 || h <= 4) return;
    CornerProfile p = Profile(hWnd);

    // One rect per corner row plus one for the middle.
    int rows = 2 * (p.n + 1) + 1;
    size_t bytes = sizeof(RGNDATAHEADER) + rows * sizeof(RECT);
    auto* data = static_cast<RGNDATA*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes));
    if (!data) return;
    RECT* rc = reinterpret_cast<RECT*>(data->Buffer);
    int count = 0;
    auto addRow = [&](int y) {
        int in = OutlineEnd(p, y, h) + 1;
        rc[count++] = { in, y, w - in, y + 1 };
    };
    int top = p.n + 1, bottom = h - 1 - (p.n + 1);
    for (int y = 1; y < top; y++) addRow(y);                 // y=0 is outline
    rc[count++] = { 1, top, w - 1, bottom + 1 };             // middle
    for (int y = bottom + 1; y < h - 1; y++) addRow(y);       // y=h-1 is outline
    data->rdh.dwSize = sizeof(RGNDATAHEADER);
    data->rdh.iType = RDH_RECTANGLES;
    data->rdh.nCount = count;
    data->rdh.nRgnSize = count * sizeof(RECT);
    data->rdh.rcBound = { 0, 0, w, h };
    HRGN rgn = ExtCreateRegion(nullptr, (DWORD)(sizeof(RGNDATAHEADER) + count * sizeof(RECT)), data);
    HeapFree(GetProcessHeap(), 0, data);
    if (rgn && !SetWindowRgn(hWnd, rgn, TRUE)) DeleteObject(rgn);  // system owns it on success
}

// Radius used for the soft shadow only.
static int CornerRadius(HWND hWnd) { return Profile(hWnd).outline[0] + 2; }

// ---------------------------------------------------------------------------
// Shadow. A window region turns off the DWM shadow, so a click-through
// layered window with a soft shadow is kept right below the Firefox window.
// Its window procedure is DefWindowProcW, so nothing breaks if the mod is
// unloaded while it exists.
// ---------------------------------------------------------------------------

static const wchar_t kShadowClass[] = L"FxThinBordersShadow";
static const wchar_t kShadowProp[] = L"FxThinBordersShadow";
static const wchar_t kShadowSizeProp[] = L"FxThinBordersShadowSize";

static int ShadowSize(HWND hWnd) { return MulDiv(14, WindowDpi(hWnd), 96); }

static HWND GetShadow(HWND hWnd) {
    return static_cast<HWND>(GetPropW(hWnd, kShadowProp));
}

static HWND EnsureShadow(HWND hWnd) {
    HWND sh = GetShadow(hWnd);
    if (sh && IsWindow(sh)) return sh;
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = kShadowClass;
        RegisterClassExW(&wc);
        registered = true;
    }
    sh = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW |
                             WS_EX_NOACTIVATE,
                         kShadowClass, L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                         nullptr, GetModuleHandleW(nullptr), nullptr);
    if (sh) SetPropW(hWnd, kShadowProp, sh);
    return sh;
}

// Distance from point to a rounded rectangle (0 inside).
static float RoundRectDistance(float x, float y, float l, float t, float r,
                               float b, float rad) {
    float cx = x < l + rad ? l + rad : (x > r - rad ? r - rad : x);
    float cy = y < t + rad ? t + rad : (y > b - rad ? b - rad : y);
    float dx = x - cx, dy = y - cy;
    float d = __builtin_sqrtf(dx * dx + dy * dy) - rad;
    return d > 0 ? d : 0;
}

static void RenderShadow(HWND sh, int w, int h, int s, int radius,
                         const CornerProfile& p) {
    int W = w + 2 * s, H = h + 2 * s;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp) { DeleteDC(mem); ReleaseDC(nullptr, screen); return; }
    HGDIOBJ old = SelectObject(mem, bmp);
    auto* px = static_cast<UINT32*>(bits);

    // Shadow falls slightly downwards, like Windows 7.
    float l = (float)s, t = (float)s + s * 0.15f, r = (float)(s + w),
          b = (float)(s + h) + s * 0.15f;
    const float maxAlpha = 0.38f;
    for (int y = 0; y < H; y++) {
        bool innerRow = y > s + radius && y < s + h - radius;
        for (int x = 0; x < W; x++) {
            // Skip the area covered by the window itself.
            if (innerRow && x > s + radius && x < s + w - radius) {
                x = s + w - radius - 1;
                continue;
            }
            float d = RoundRectDistance(x + 0.5f, y + 0.5f, l, t, r, b, (float)radius);
            float a = 0;
            if (d < s) {
                float k = 1.0f - d / s;
                a = maxAlpha * k * k;
            }
            UINT32 A = (UINT32)(a * 255.0f + 0.5f);
            px[y * W + x] = A << 24;  // premultiplied black
        }
    }

    // One-pixel dark outline along the window edge, following the corner
    // profile (color of the dark edge of the system frames).
    const UINT32 oa = 225, orr = 14, og = 22, ob = 33;
    const UINT32 outline = (oa << 24) | ((orr * oa / 255) << 16) |
                           ((og * oa / 255) << 8) | (ob * oa / 255);
    auto put = [&](int x, int y) {
        if (x >= 0 && x < w && y >= 0 && y < h) px[(y + s) * W + (x + s)] = outline;
    };
    for (int y = 0; y < h; y++) {
        int a = EdgeInset(p, y, h);
        if (y == 0 || y == h - 1) {
            for (int x = a; x < w - a; x++) put(x, y);
            continue;
        }
        int e = OutlineEnd(p, y, h);
        for (int x = a; x <= e; x++) { put(x, y); put(w - 1 - x, y); }
    }

    POINT src = { 0, 0 };
    SIZE size = { W, H };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(sh, screen, nullptr, &size, mem, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
}

static void UpdateShadow(HWND hWnd) {
    bool show = IsWindowVisible(hWnd) && !IsIconic(hWnd) && !IsZoomed(hWnd);
    HWND sh = show ? EnsureShadow(hWnd) : GetShadow(hWnd);
    if (!sh) return;
    if (!show) {
        ShowWindow(sh, SW_HIDE);
        return;
    }
    RECT wr;
    GetWindowRect(hWnd, &wr);
    int w = wr.right - wr.left, h = wr.bottom - wr.top;
    int s = ShadowSize(hWnd);
    // Re-render only when the size changes; moving just repositions.
    DWORD_PTR key = ((DWORD_PTR)(UINT16)w << 32) | ((DWORD_PTR)(UINT16)h << 16) | (UINT16)s;
    if ((DWORD_PTR)GetPropW(hWnd, kShadowSizeProp) != key) {
        RenderShadow(sh, w, h, s, CornerRadius(hWnd), Profile(hWnd));
        SetPropW(hWnd, kShadowSizeProp, (HANDLE)key);
    }
    SetWindowPos(sh, hWnd, wr.left - s, wr.top - s, w + 2 * s, h + 2 * s,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
}

static void DestroyShadow(HWND hWnd) {
    HWND sh = GetShadow(hWnd);
    RemovePropW(hWnd, kShadowProp);
    RemovePropW(hWnd, kShadowSizeProp);
    if (sh && IsWindow(sh)) {
        // DestroyWindow only works on the owning thread; WM_CLOSE is handled
        // by DefWindowProcW there.
        if (GetWindowThreadProcessId(sh, nullptr) == GetCurrentThreadId())
            DestroyWindow(sh);
        else
            PostMessageW(sh, WM_CLOSE, 0, 0);
    }
}

static LRESULT CALLBACK SubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam,
                                     LPARAM lParam, DWORD_PTR) {
    switch (uMsg) {
        case WM_SIZE: {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            UpdateCorners(hWnd);
            UpdateShadow(hWnd);
            // Right after maximizing, Firefox lays its content out with the
            // restored window's frame offset (content shifted by the border
            // width, the system caption showing above it). Recalculating the
            // frame once fixes it; the property keeps it to one pass per
            // maximize.
            // Every maximize: recalc right away and again once a drag/snap has
            // settled. g_inRecalc keeps the 1px nudge from re-triggering this.
            if (wParam == SIZE_MAXIMIZED && !g_inRecalc) {
                HideSystemCaption(hWnd);
                PostMessageW(hWnd, WM_APP + 0x4F, 0, 0);
                SetTimer(hWnd, kMaxFixTimer, 250, nullptr);
            }
            return res;
        }
        case WM_APP + 0x4F:
            RecalcFrame(hWnd);
            return 0;
        case WM_TIMER:
            if (wParam == kRestoreTimer) {
                KillTimer(hWnd, kRestoreTimer);
                g_shrinkClient = false;
                SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                g_inRecalc = false;
                return 0;
            }
            if (wParam == kMaxFixTimer) {
                KillTimer(hWnd, kMaxFixTimer);
                if (IsZoomed(hWnd)) RecalcFrame(hWnd);
                return 0;
            }
            break;
        case WM_EXITSIZEMOVE: {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (IsZoomed(hWnd)) RecalcFrame(hWnd);
            return res;
        }
        case WM_WINDOWPOSCHANGED: {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            UpdateShadow(hWnd);
            return res;
        }
        case WM_DPICHANGED: {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            UpdateCorners(hWnd);
            return res;
        }
        case WM_NCPAINT:
            // Maximized: no non-client frame at all, nothing to paint.
            if (IsZoomed(hWnd)) return 0;
            break;
        case WM_NCACTIVATE:
            // lParam -1 keeps DefWindowProc from repainting the frame.
            if (IsZoomed(hWnd)) return DefWindowProcW(hWnd, uMsg, wParam, -1);
            break;
        case WM_NCCALCSIZE:
            if (wParam && g_shrinkClient && IsZoomed(hWnd)) {
                LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
                reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam)->rgrc[0].bottom -= 1;
                return res;
            }
            if (wParam && !IsZoomed(hWnd)) {
                auto* p = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
                RECT win = p->rgrc[0];
                LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
                // Only when Firefox draws its own title bar: the client area
                // already starts at the top of the window.
                if (p->rgrc[0].top == win.top) {
                    p->rgrc[0].left = win.left;
                    p->rgrc[0].right = win.right;
                    p->rgrc[0].bottom = win.bottom;
                }
                return res;
            }
            break;

        case WM_NCHITTEST: {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (res != HTCLIENT || IsZoomed(hWnd)) return res;
            RECT wr;
            GetWindowRect(hWnd, &wr);
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            int b = ResizeBorder(hWnd);
            bool left = pt.x < wr.left + b;
            bool right = pt.x >= wr.right - b;
            bool bottom = pt.y >= wr.bottom - b;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (bottom) return HTBOTTOM;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            return res;
        }

        case WM_THEMECHANGED:
        case WM_DWMCOMPOSITIONCHANGED: {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            HideSystemCaption(hWnd);
            return res;
        }

        case WM_NCDESTROY:
            DestroyShadow(hWnd);
            WindhawkUtils::RemoveWindowSubclassFromAnyThread(hWnd, SubclassProc);
            break;
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

static void Attach(HWND hWnd) {
    if (!IsTargetWindow(hWnd)) return;
    HideSystemCaption(hWnd);
    if (WindhawkUtils::SetWindowSubclassFromAnyThread(hWnd, SubclassProc, 0)) {
        SetWindowPos(hWnd, nullptr, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        UpdateCorners(hWnd);
        // Shadow windows must be created on the Firefox window's own thread.
        if (GetWindowThreadProcessId(hWnd, nullptr) == GetCurrentThreadId())
            UpdateShadow(hWnd);
        else
            PostMessageW(hWnd, WM_SIZE, IsZoomed(hWnd) ? SIZE_MAXIMIZED : SIZE_RESTORED, 0);
    }
}

static BOOL CALLBACK EnumAttach(HWND hWnd, LPARAM) { Attach(hWnd); return TRUE; }
static BOOL CALLBACK EnumDetach(HWND hWnd, LPARAM) {
    if (IsTargetWindow(hWnd)) {
        WindhawkUtils::RemoveWindowSubclassFromAnyThread(hWnd, SubclassProc);
        DestroyShadow(hWnd);
        SetWindowRgn(hWnd, nullptr, TRUE);
        SetWindowPos(hWnd, nullptr, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
    return TRUE;
}

static VOID CALLBACK DeferredAttachProc(HWND, UINT, UINT_PTR idEvent, DWORD) {
    KillTimer(nullptr, idEvent);
    EnumThreadWindows(GetCurrentThreadId(), EnumAttach, 0);
}

using CreateWindowExW_t = decltype(&CreateWindowExW);
CreateWindowExW_t CreateWindowExW_orig;
HWND WINAPI CreateWindowExW_hook(DWORD dwExStyle, LPCWSTR lpClassName,
                                 LPCWSTR lpWindowName, DWORD dwStyle, int X,
                                 int Y, int nWidth, int nHeight,
                                 HWND hWndParent, HMENU hMenu,
                                 HINSTANCE hInstance, LPVOID lpParam) {
    HWND hWnd = CreateWindowExW_orig(dwExStyle, lpClassName, lpWindowName,
                                     dwStyle, X, Y, nWidth, nHeight, hWndParent,
                                     hMenu, hInstance, lpParam);
    // Firefox replaces the window procedure right after CreateWindowExW
    // returns, which would drop a subclass installed here. Attach a moment
    // later on the same thread instead.
    if (IsTargetWindow(hWnd)) {
        SetTimer(nullptr, 0, 50, DeferredAttachProc);
    }
    return hWnd;
}

BOOL Wh_ModInit() {
    Wh_Log(L"Init");
    WindhawkUtils::SetFunctionHook(CreateWindowExW, CreateWindowExW_hook,
                                   &CreateWindowExW_orig);
    return TRUE;
}

void Wh_ModAfterInit() {
    EnumWindows(EnumAttach, 0);
}

void Wh_ModUninit() {
    Wh_Log(L"Uninit");
    EnumWindows(EnumDetach, 0);
}
