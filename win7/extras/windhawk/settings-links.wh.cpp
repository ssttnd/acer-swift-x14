// ==WindhawkMod==
// @id              settings-links
// @name            Settings links and Store programs
// @description     ms-settings: links open the matching Windows 7 Control Panel page, and Store programs start from the Windows 7 taskbar
// @version         1.1.0
// @author          ssttnd
// @include         *
// @exclude         dwm.exe
// @exclude         csrss.exe
// @exclude         winlogon.exe
// @exclude         LogonUI.exe
// @exclude         consent.exe
// @compilerOptions -lshell32 -lshlwapi -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
One hook on ShellExecuteEx, which programs and Windows itself use to open links. A page that has no Windows 7
counterpart (privacy, for example) still opens in Settings, so nothing becomes unreachable.

Jump list entries of Store programs name a package (Family_publisher!App) instead of a file. The Windows 7 taskbar passes
that name on as a file and "Windows can't open this file" appears; here the package is started with the entry's arguments.
*/
// ==/WindhawkModReadme==

#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>

struct Page { PCWSTR start, item; };  // the first line whose text begins the page name wins
const Page kPages[] = {
    {L"windowsupdate", L"Microsoft.WindowsUpdate"}, {L"appsfeatures", L"Microsoft.ProgramsAndFeatures"}, {L"optionalfeatures", L"Microsoft.ProgramsAndFeatures"},
    {L"defaultapps", L"Microsoft.DefaultPrograms"}, {L"display", L"Microsoft.Display"}, {L"screenrotation", L"Microsoft.Display"}, {L"nightlight", L"Microsoft.Display"},
    {L"sound", L"Microsoft.Sound"}, {L"apps-volume", L"Microsoft.Sound"}, {L"network-proxy", L"Microsoft.InternetOptions"}, {L"network", L"Microsoft.NetworkAndSharingCenter"},
    {L"bluetooth", L"Microsoft.DevicesAndPrinters"}, {L"connecteddevices", L"Microsoft.DevicesAndPrinters"}, {L"devices", L"Microsoft.DevicesAndPrinters"}, {L"printers", L"Microsoft.DevicesAndPrinters"},
    {L"mousetouchpad", L"Microsoft.Mouse"}, {L"devices-touchpad", L"Microsoft.Mouse"}, {L"typing", L"Microsoft.Keyboard"}, {L"autoplay", L"Microsoft.AutoPlay"},
    {L"powersleep", L"Microsoft.PowerOptions"}, {L"batterysaver", L"Microsoft.PowerOptions"},
    {L"personalization-start", L"Microsoft.Taskbar"}, {L"personalization", L"Microsoft.Personalization"}, {L"colors", L"Microsoft.Personalization"}, {L"themes", L"Microsoft.Personalization"}, {L"lockscreen", L"Microsoft.Personalization"}, {L"fonts", L"Microsoft.Fonts"},
    {L"taskbar", L"Microsoft.Taskbar"}, {L"notifications", L"Microsoft.NotificationAreaIcons"}, {L"dateandtime", L"Microsoft.DateAndTime"}, {L"regionformatting", L"Microsoft.RegionAndLanguage"}, {L"regionlanguage", L"Microsoft.RegionAndLanguage"}, {L"keyboard", L"Microsoft.RegionAndLanguage"},
    {L"easeofaccess", L"Microsoft.EaseOfAccessCenter"}, {L"speech", L"Microsoft.SpeechRecognition"},
    {L"yourinfo", L"Microsoft.UserAccounts"}, {L"signinoptions", L"Microsoft.UserAccounts"}, {L"emailandaccounts", L"Microsoft.UserAccounts"}, {L"otherusers", L"Microsoft.UserAccounts"},
    {L"windowsdefender", L"Microsoft.WindowsDefender"}, {L"backup", L"Microsoft.BackupAndRestore"}, {L"recovery", L"Microsoft.Recovery"}, {L"troubleshoot", L"Microsoft.Troubleshooting"}, {L"about", L"Microsoft.System"},
};

// Arguments for control.exe, or nullptr when Settings has to open; an empty page is Control Panel itself.
bool Find(PCWSTR link, WCHAR (&args)[100]) {
    if (!link || StrCmpNIW(link, L"ms-settings:", 12)) return false;
    link += 12; while (*link == L'/') link++;
    args[0] = 0; if (!*link || *link == L'?') return true;
    for (auto& p : kPages)
        if (!StrCmpNIW(link, p.start, lstrlenW(p.start))) { wsprintfW(args, L"/name %s", p.item); return true; }
    return false;
}

// "Family_1234567890abc!App", possibly behind a folder that the shell put in front; a real file with such a name is left alone.
PCWSTR StoreApp(PCWSTR file) {
    if (!file) return nullptr;
    PCWSTR name = PathFindFileNameW(file), bang = StrChrW(name, L'!'), us = StrChrW(name, L'_');
    if (!bang || !us || bang - us != 14 || !bang[1] || lstrlenW(name) > 200) return nullptr;
    for (PCWSTR c = us + 1; c < bang; c++) if (!((*c >= L'0' && *c <= L'9') || (*c >= L'a' && *c <= L'z'))) return nullptr;
    return PathFileExistsW(file) ? nullptr : name;
}

// IApplicationActivationManager, reached without linking ole32 into every program.
struct Activator : IUnknown { virtual HRESULT STDMETHODCALLTYPE ActivateApplication(PCWSTR id, PCWSTR args, int options, DWORD* pid) = 0; };
bool StartStoreApp(PCWSTR id, PCWSTR args) {
    static const GUID cls = {0x45BA127D, 0x10A8, 0x46EA, {0x8A, 0xB7, 0x56, 0xEA, 0x90, 0x78, 0x94, 0x3C}}, iid = {0x2E941141, 0x7F97, 0x4756, {0xBA, 0x1D, 0x9D, 0xEC, 0xDE, 0x89, 0x4A, 0x3D}};
    HMODULE m = LoadLibraryExW(L"ole32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return false;
    auto init = (HRESULT(WINAPI*)(void*, DWORD))GetProcAddress(m, "CoInitializeEx"); auto uninit = (void(WINAPI*)())GetProcAddress(m, "CoUninitialize");
    auto create = (HRESULT(WINAPI*)(REFGUID, IUnknown*, DWORD, REFGUID, void**))GetProcAddress(m, "CoCreateInstance");
    if (!init || !uninit || !create) return false;
    HRESULT co = init(nullptr, 2), hr; Activator* a = nullptr; DWORD pid = 0;
    hr = create(cls, nullptr, CLSCTX_ALL, iid, (void**)&a);
    if (SUCCEEDED(hr)) { AllowSetForegroundWindow(ASFW_ANY); hr = a->ActivateApplication(id, args, 0, &pid); a->Release(); }
    if (SUCCEEDED(co)) uninit();
    Wh_Log(L"%s %s: %08X", id, args ? args : L"", hr);
    return SUCCEEDED(hr);
}

using ShellExecuteExW_t = decltype(&ShellExecuteExW);
ShellExecuteExW_t ShellExecuteExW_Original;
BOOL WINAPI ShellExecuteExW_Hook(SHELLEXECUTEINFOW* s) {
    WCHAR args[100];
    if (s && s->cbSize == sizeof(*s) && (s->fMask & SEE_MASK_INVOKEIDLIST) != SEE_MASK_IDLIST)
        if (PCWSTR id = StoreApp(s->lpFile); id && StartStoreApp(id, s->lpParameters)) { s->hInstApp = (HINSTANCE)33; s->hProcess = nullptr; return TRUE; }
    if (!s || s->cbSize != sizeof(*s) || (s->fMask & SEE_MASK_INVOKEIDLIST) == SEE_MASK_IDLIST || !Find(s->lpFile, args)) return ShellExecuteExW_Original(s);
    SHELLEXECUTEINFOW c = *s;
    c.fMask &= ~(SEE_MASK_INVOKEIDLIST | SEE_MASK_CLASSKEY); c.lpVerb = nullptr; c.lpFile = L"control.exe"; c.lpParameters = args; c.lpDirectory = nullptr;
    if (!c.nShow) c.nShow = SW_SHOWNORMAL;
    BOOL ok = ShellExecuteExW_Original(&c); DWORD e = GetLastError();
    s->hInstApp = c.hInstApp; s->hProcess = c.hProcess; SetLastError(e); return ok;
}

BOOL Wh_ModInit() {
    HMODULE m = GetModuleHandleW(L"shell32.dll"); if (!m) return FALSE;  // nothing here opens links
    void* f = (void*)GetProcAddress(m, "ShellExecuteExW");
    return f && Wh_SetFunctionHook(f, (void*)ShellExecuteExW_Hook, (void**)&ShellExecuteExW_Original);
}
