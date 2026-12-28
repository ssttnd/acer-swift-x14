// Flip 3D as a program of its own: runs in the background and answers Win+Tab. "Flip3D.exe /open" opens it like the Windows 7 shortcut.
#include "flip3dcomp.wh.cpp"
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int) {
    if (wcsstr(args, L"/open")) { InitializeModuleGlobals(); return ForwardSwitcherActivation(true, false) ? 0 : 1; }
    CreateMutexW(nullptr, TRUE, L"Local\\Win7Flip3D");
    if (GetLastError() == ERROR_ALREADY_EXISTS || !WhTool_ModInit()) return 1;
    Sleep(INFINITE); return 0;
}
