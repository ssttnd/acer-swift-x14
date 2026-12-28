// ==WindhawkMod==
// @id              store-shortcuts-taskbar
// @name            Store programs can be pinned to the Windows 7 taskbar
// @description     Finds the Start menu shortcut of a Microsoft Store program when Windows has no valid one, so its jump list gets the program's name and "Pin this program to taskbar"
// @version         1.0.0
// @author          ssttnd
// @include         explorer.exe
// @compilerOptions -lole32 -lshell32 -lshlwapi -luuid -lpropsys
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
The Windows 7 taskbar asks the system for the best shortcut of a program. For a Store program (Family_publisher!App) the
answer is empty, or a pinned shortcut that was deleted long ago. Then this mod looks through the Start menu itself.
The shortcuts are made by New-StoreShortcut.ps1.
*/
// ==/WindhawkModReadme==

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <propkey.h>
#include <propvarutil.h>
#include <string>

using Best_t = HRESULT(WINAPI*)(void*, PCWSTR, IShellItem**);
Best_t Best_Original;

static bool Works(IShellItem* i) {
    PWSTR p = nullptr; if (FAILED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) return true;  // not a file: nothing to check
    bool ok = PathFileExistsW(p); CoTaskMemFree(p); return ok;
}
static bool Same(PCWSTR file, PCWSTR id) {
    IPropertyStore* s; if (FAILED(SHGetPropertyStoreFromParsingName(file, nullptr, GPS_DEFAULT, IID_PPV_ARGS(&s)))) return false;
    PROPVARIANT v; PropVariantInit(&v); bool ok = SUCCEEDED(s->GetValue(PKEY_AppUserModel_ID, &v)) && v.vt == VT_LPWSTR && !lstrcmpiW(v.pwszVal, id);
    PropVariantClear(&v); s->Release(); return ok;
}
HRESULT WINAPI Best_Hook(void* self, PCWSTR id, IShellItem** out) {
    HRESULT h = Best_Original(self, id, out);
    if (!id || !out || !StrChrW(id, L'!') || (SUCCEEDED(h) && *out && Works(*out))) return h;
    PWSTR dir = nullptr; if (FAILED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &dir))) return h;
    std::wstring d(dir); CoTaskMemFree(dir); WIN32_FIND_DATAW f; HANDLE s = FindFirstFileW((d + L"\\*.lnk").c_str(), &f); if (s == INVALID_HANDLE_VALUE) return h;
    do {
        std::wstring p = d + L"\\" + f.cFileName; IShellItem* i = nullptr;
        if (Same(p.c_str(), id) && SUCCEEDED(SHCreateItemFromParsingName(p.c_str(), nullptr, IID_PPV_ARGS(&i)))) {
            if (SUCCEEDED(h) && *out) (*out)->Release();
            *out = i; h = S_OK; Wh_Log(L"%s -> %s", id, p.c_str()); break;
        }
    } while (FindNextFileW(s, &f));
    FindClose(s); return h;
}

BOOL Wh_ModInit() {
    static const CLSID cls = {0x660B90C8, 0x73A9, 0x4B58, {0x8C, 0xAE, 0x35, 0x5B, 0x7F, 0x55, 0x34, 0x1B}};
    static const IID iid = {0xDE25675A, 0x72DE, 0x44B4, {0x93, 0x73, 0x05, 0x17, 0x04, 0x50, 0xC1, 0x40}};  // IAppResolver of Windows 8 and later
    HMODULE m = LoadLibraryExW(L"appresolver.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return FALSE;
    auto get = (HRESULT(WINAPI*)(REFCLSID, REFIID, void**))GetProcAddress(m, "DllGetClassObject"); IClassFactory* f = nullptr; IUnknown* r = nullptr;
    if (!get || FAILED(get(cls, IID_PPV_ARGS(&f)))) return FALSE;
    HRESULT h = f->CreateInstance(nullptr, iid, (void**)&r); f->Release(); if (FAILED(h)) { Wh_Log(L"no resolver %08X", h); return FALSE; }
    void* best = (*(void***)r)[8]; r->Release();  // GetBestShortcutForAppID
    return Wh_SetFunctionHook(best, (void*)Best_Hook, (void**)&Best_Original);
}
