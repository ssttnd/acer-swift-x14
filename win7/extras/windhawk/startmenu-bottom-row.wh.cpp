// ==WindhawkMod==
// @id              startmenu-bottom-row
// @name            Start menu search box height on scaled screens
// @description     Keeps the search box and the Shut down button of the Windows 7 Start menu at their Windows 7 proportions at 125-200%
// @version         1.1.0
// @author          ssttnd
// @include         explorer.exe
// @compilerOptions -luxtheme -lgdi32 -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
The Windows 7 Start menu takes the height of its bottom row from the theme (54) and multiplies it by the screen scale. The margins
around the search box and the Shut down button (11 above, 19 below) stay in pixels, so all the extra height went into the box and the
button: 78 pixels at 200% instead of 48. This mod makes the row, and the whole menu, lower by that difference. At 100% nothing changes.
*/
// ==/WindhawkModReadme==

#include <windows.h>
#include <uxtheme.h>

using Rect_t = HRESULT(WINAPI*)(HTHEME, int, int, int, RECT*);
Rect_t Rect_Original;
HRESULT WINAPI Rect_Hook(HTHEME h, int part, int state, int prop, RECT* r) {
    HRESULT x = Rect_Original(h, part, state, prop, r);
    if (FAILED(x) || prop != 5002 /* TMT_DEFAULTPANESIZE */) return x;
    HDC d = GetDC(nullptr); int dpi = GetDeviceCaps(d, LOGPIXELSY); ReleaseDC(nullptr, d);
    int extra = 30 - MulDiv(30, 96, dpi);
    bool row = r->bottom - r->top == 54 && (part == 14 || part == 15 || part == 18 || part == 19);  // log off pane, search box; plain and composited
    Wh_Log(L"part %d: %dx%d", part, r->right - r->left, r->bottom - r->top);
    if (extra > 0 && (part == 0 || row)) r->bottom -= extra;
    return x;
}
BOOL Wh_ModInit() { return Wh_SetFunctionHook((void*)GetProcAddress(LoadLibraryW(L"uxtheme.dll"), "GetThemeRect"), (void*)Rect_Hook, (void**)&Rect_Original); }
