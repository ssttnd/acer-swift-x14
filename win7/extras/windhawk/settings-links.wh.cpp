// ==WindhawkMod==
// @id              settings-links
// @name            Settings links open Control Panel
// @description     ms-settings: links open the matching Windows 7 Control Panel page instead of the Windows 10 Settings app
// @version         1.0.0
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

using ShellExecuteExW_t = decltype(&ShellExecuteExW);
ShellExecuteExW_t ShellExecuteExW_Original;
BOOL WINAPI ShellExecuteExW_Hook(SHELLEXECUTEINFOW* s) {
    WCHAR args[100];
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
