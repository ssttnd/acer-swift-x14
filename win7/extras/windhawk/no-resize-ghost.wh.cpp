// ==WindhawkMod==
// @id              no-resize-ghost
// @name            No ghost window on maximize
// @description     Wipes the second copy of the old contents that flashes inside a window while it is being maximized
// @version         1.0.0
// @author          ssttnd
// @include         *
// @exclude         dwm.exe
// @exclude         csrss.exe
// @exclude         winlogon.exe
// @exclude         LogonUI.exe
// @exclude         consent.exe
// @compilerOptions -luser32 -lgdi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
When a window grows, Windows copies its old contents to the new top left corner, but the picture at the old place stays too,
and a small second window is seen inside the big one until the program has painted.
The mod fills only that leftover with the background colour. It never waits and does not hide the window.
*/
// ==/WindhawkModReadme==

#include <windows.h>

thread_local HWND t_wnd;
thread_local RECT t_old;

void Before(HWND h, const WINDOWPOS* p) {
    if (!p || (p->flags & SWP_NOSIZE)) return;
    LONG_PTR style = GetWindowLongPtrW(h, GWL_STYLE);
    if ((style & WS_CHILD) || !(style & WS_THICKFRAME) || !IsWindowVisible(h) || IsIconic(h)) return;
    RECT r; if (!GetWindowRect(h, &r)) return;
    if (p->cx - (r.right - r.left) < 200 && p->cy - (r.bottom - r.top) < 200) return;
    t_wnd = h; t_old = r;
}

void Wipe(HWND h) {
    RECT now, client; POINT o{};
    if (!GetWindowRect(h, &now) || EqualRect(&now, &t_old)) return;  // not moved yet
    t_wnd = nullptr;
    if (now.left == t_old.left && now.top == t_old.top) return;      // both copies are the same one
    if (!GetClientRect(h, &client) || !ClientToScreen(h, &o)) return;
    HDC dc = GetDCEx(h, nullptr, DCX_WINDOW | DCX_CACHE); if (!dc) return;
    int w = t_old.right - t_old.left, ht = t_old.bottom - t_old.top, x = t_old.left - now.left, y = t_old.top - now.top;
    RECT area{o.x - now.left, o.y - now.top, o.x - now.left + client.right, o.y - now.top + client.bottom};
    HRGN left = CreateRectRgn(x, y, x + w, y + ht), keep = CreateRectRgn(0, 0, w, ht), in = CreateRectRgnIndirect(&area);
    CombineRgn(left, left, keep, RGN_DIFF); CombineRgn(left, left, in, RGN_AND);
    HBRUSH b = (HBRUSH)GetClassLongPtrW(h, GCLP_HBRBACKGROUND), own = nullptr;
    if (!b) {  // the colour that surrounds the leftover
        COLORREF c = GetPixel(dc, area.right - 4, area.bottom - 4);
        b = own = CreateSolidBrush(c == CLR_INVALID ? GetSysColor(COLOR_WINDOW) : c);
    } else if ((ULONG_PTR)b <= 31) b = GetSysColorBrush((int)(ULONG_PTR)b - 1);
    FillRgn(dc, left, b); GdiFlush();
    if (own) DeleteObject(own);
    DeleteObject(left); DeleteObject(keep); DeleteObject(in); ReleaseDC(h, dc);
}

using Def_t = LRESULT(WINAPI*)(HWND, UINT, WPARAM, LPARAM);
Def_t DefW_o, DefA_o;
LRESULT Run(Def_t def, HWND h, UINT m, WPARAM w, LPARAM l) {
    if (t_wnd == h && (m == WM_NCPAINT || m == WM_ERASEBKGND || m == WM_WINDOWPOSCHANGED)) Wipe(h);
    LRESULT r = def(h, m, w, l);
    if (m == WM_WINDOWPOSCHANGING) Before(h, (WINDOWPOS*)l);
    return r;
}
LRESULT WINAPI DefW_h(HWND h, UINT m, WPARAM w, LPARAM l) { return Run(DefW_o, h, m, w, l); }
LRESULT WINAPI DefA_h(HWND h, UINT m, WPARAM w, LPARAM l) { return Run(DefA_o, h, m, w, l); }

BOOL Wh_ModInit() {
    Wh_SetFunctionHook((void*)DefWindowProcW, (void*)DefW_h, (void**)&DefW_o);
    Wh_SetFunctionHook((void*)DefWindowProcA, (void*)DefA_h, (void**)&DefA_o);
    return TRUE;
}
