// ==WindhawkMod==
// @id              dwm-thick-frames
// @name            DWM Thick Frames
// @description     Makes all window borders with DWM thick again, like Windows 8.1 and before.
// @version         1.1.0
// @include         dwm.exe
// @architecture    x86-64
// @compilerOptions -lgdi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# DWM Thick Frames

Makes window borders drawn by DWM thick again, like Windows 7 / 8.1.

**1.1.0:** added an exclusion list. Programs in the list keep the border they
draw themselves (thin), the way apps with custom-drawn frames (Discord, Steam,
Spotify, VS Code...) looked on Windows 7. Entries are executable names, case
does not matter, `*` and `?` wildcards are allowed (e.g. `PowerToys.*.exe`).
Restart a program after adding it to the list.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- clientedge: true
  $name: Expand for client edge
  $description: Expand the border by two pixels on each side for windows with the WS_EX_CLIENTEDGE style.
- excludedPrograms:
  - Discord.exe
  - DiscordPTB.exe
  - DiscordCanary.exe
  - Code.exe
  - Code - Insiders.exe
  - VSCodium.exe
  - Cursor.exe
  - Windsurf.exe
  - Slack.exe
  - Teams.exe
  - ms-teams.exe
  - Skype.exe
  - Signal.exe
  - Element.exe
  - WhatsApp.exe
  - Messenger.exe
  - Notion.exe
  - Obsidian.exe
  - Figma.exe
  - Postman.exe
  - Insomnia.exe
  - GitHubDesktop.exe
  - GitKraken.exe
  - Docker Desktop.exe
  - 1Password.exe
  - Bitwarden.exe
  - Todoist.exe
  - Evernote.exe
  - ChatGPT.exe
  - Spotify.exe
  - TIDAL.exe
  - Deezer.exe
  - YouTube Music.exe
  - Unity Hub.exe
  - Mattermost.exe
  - Lens.exe
  - steam.exe
  - steamwebhelper.exe
  - EpicGamesLauncher.exe
  - EADesktop.exe
  - Origin.exe
  - Battle.net.exe
  - GalaxyClient.exe
  - upc.exe
  - UbisoftConnect.exe
  - RiotClientUx.exe
  - Riot Client.exe
  - LeagueClientUx.exe
  - MinecraftLauncher.exe
  - XboxPcApp.exe
  - Telegram.exe
  - Viber.exe
  - Zoom.exe
  - WindowsTerminal.exe
  - devenv.exe
  - idea64.exe
  - pycharm64.exe
  - webstorm64.exe
  - rider64.exe
  - clion64.exe
  - goland64.exe
  - phpstorm64.exe
  - datagrip64.exe
  - rustrover64.exe
  - studio64.exe
  - Photoshop.exe
  - Illustrator.exe
  - AfterFX.exe
  - Adobe Premiere Pro.exe
  - Creative Cloud.exe
  - Adobe Desktop Service.exe
  - PowerToys.*.exe
  - winamp.exe
  - AIMP.exe
  - MSIAfterburner.exe
  - lghub.exe
  - RazerAppEngine.exe
  - iCUE.exe
  - NVIDIA app.exe
  - NVIDIA GeForce Experience.exe
  - RadeonSoftware.exe
  $name: Programs without thick frames
  $description: Executable names (wildcards * and ? allowed). Windows of these programs keep their own thin border. Restart the program after changing the list.
*/
// ==/WindhawkModSettings==

#define NOMINMAX
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <cwctype>

#include <windhawk_utils.h>
#include <uxtheme.h>
#include <windows.h>
#include <tlhelp32.h>

bool g_fClientEdge = false;

struct CWindowData : _LIST_ENTRY
{
    LPWSTR pszTitle;
    void *pIDwmWindow;
    HSPRITE hsprite;
    HWND hwnd;
    RECT rcWindow;
    MARGINS clientMargins;
    MARGINS marFrameInset;
    int borderThickness;
    DWORD dwStyle;
    DWORD dwExStyle;
};

#define CTopLevelWindow_m_pWindowData(pThis) (CWindowData *)*((ULONGLONG *)pThis + 91)
#define CTopLevelWindow_m_clientMargins(pThis) (PMARGINS)((LPBYTE)pThis + 628)

#define min(x, y) ((x) > (y)) ? (y) : (x)
#define max(x, y) ((x) > (y)) ? (x) : (y)

// ---------------------------------------------------------------------------
// Exclusion list
// ---------------------------------------------------------------------------

std::mutex g_mutex;
std::vector<std::wstring> g_excludedPatterns;           // lower-case patterns
std::unordered_map<DWORD, std::wstring> g_pidNames;      // pid -> lower-case exe name
std::unordered_map<DWORD, bool> g_pidExcluded;           // pid -> cached decision

static std::wstring ToLower(const std::wstring& s) {
    std::wstring r(s);
    for (auto& c : r) c = (wchar_t)towlower(c);
    return r;
}

// Simple wildcard match (* and ?), both strings already lower-case.
static bool WildMatch(const wchar_t* pat, const wchar_t* str) {
    const wchar_t* star = nullptr;
    const wchar_t* ss = str;
    while (*str) {
        if (*pat == L'?' || *pat == *str) { pat++; str++; continue; }
        if (*pat == L'*') { star = pat++; ss = str; continue; }
        if (star) { pat = star + 1; str = ++ss; continue; }
        return false;
    }
    while (*pat == L'*') pat++;
    return *pat == 0;
}

// Refreshes the pid -> exe name table. Toolhelp snapshots read the system
// process list and do not need to open the processes, which dwm.exe could
// not do for processes of the signed-in user.
static void RefreshProcessNamesLocked() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    g_pidNames.clear();
    PROCESSENTRY32W pe = { sizeof(pe) };
    if (Process32FirstW(snap, &pe)) {
        do {
            g_pidNames[pe.th32ProcessID] = ToLower(pe.szExeFile);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static bool IsWindowExcluded(HWND hwnd) {
    if (!hwnd) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return false;

    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_excludedPatterns.empty()) return false;

    auto cached = g_pidExcluded.find(pid);
    if (cached != g_pidExcluded.end()) return cached->second;

    auto it = g_pidNames.find(pid);
    if (it == g_pidNames.end()) {
        RefreshProcessNamesLocked();
        it = g_pidNames.find(pid);
        if (it == g_pidNames.end()) return false;
    }

    bool excluded = false;
    for (const auto& p : g_excludedPatterns) {
        if (WildMatch(p.c_str(), it->second.c_str())) { excluded = true; break; }
    }
    if (g_pidExcluded.size() > 2048) g_pidExcluded.clear();
    g_pidExcluded[pid] = excluded;
    if (excluded) Wh_Log(L"Keeping own frame for %s (pid %u)", it->second.c_str(), pid);
    return excluded;
}

// ---------------------------------------------------------------------------
// Hook
// ---------------------------------------------------------------------------

bool (*CTopLevelWindow_UpdateMarginsDependentOnStyle_orig)(void*);
bool CTopLevelWindow_UpdateMarginsDependentOnStyle_hook(void* pThis) {
    bool ret = CTopLevelWindow_UpdateMarginsDependentOnStyle_orig(pThis);
    CWindowData *pwdData = CTopLevelWindow_m_pWindowData(pThis);

    if (IsWindowExcluded(pwdData->hwnd)) {
        return ret;  // leave the program's own (thin) frame alone
    }

    DWORD dwStyle = pwdData->dwStyle;
    DWORD dwExStyle = pwdData->dwExStyle;

    RECT rcStandardFrame = { 0 };
    AdjustWindowRectEx(&rcStandardFrame, dwStyle | WS_THICKFRAME, FALSE, dwExStyle);

    MARGINS marOutside;
    int left = max(pwdData->clientMargins.cxLeftWidth, -rcStandardFrame.left);
    marOutside.cxLeftWidth = pwdData->clientMargins.cxLeftWidth - left;
    int right = max(pwdData->clientMargins.cxRightWidth, rcStandardFrame.right);
    marOutside.cxRightWidth = pwdData->clientMargins.cxRightWidth - right;
    int top = max(pwdData->clientMargins.cyTopHeight, -rcStandardFrame.top);
    marOutside.cyTopHeight = pwdData->clientMargins.cyTopHeight - top;
    int bottom = max(pwdData->clientMargins.cyBottomHeight, rcStandardFrame.bottom);
    marOutside.cyBottomHeight = pwdData->clientMargins.cyBottomHeight - bottom;

    if ((dwExStyle & WS_EX_CLIENTEDGE) && g_fClientEdge)
    {
        marOutside.cxLeftWidth -= 2;
        marOutside.cxRightWidth -= 2;
        marOutside.cyTopHeight -= 0;
        marOutside.cyBottomHeight -= 2;
    }

    if (pwdData->clientMargins.cxLeftWidth > 0
    && pwdData->clientMargins.cxRightWidth > 0
    && pwdData->clientMargins.cyTopHeight > 0
    && pwdData->clientMargins.cyBottomHeight > 0) {
        PMARGINS pmarClientMargins = CTopLevelWindow_m_clientMargins(pThis);
        pmarClientMargins->cxLeftWidth = marOutside.cxLeftWidth;
        pmarClientMargins->cxRightWidth = marOutside.cxRightWidth;
        pmarClientMargins->cyTopHeight = marOutside.cyTopHeight;
        pmarClientMargins->cyBottomHeight = marOutside.cyBottomHeight;
    }

    return ret;
}

WindhawkUtils::SYMBOL_HOOK uDWMDllHooks[] = {
    {
        {
            L"private: bool __cdecl CTopLevelWindow::UpdateMarginsDependentOnStyle(void)"
        },
        &CTopLevelWindow_UpdateMarginsDependentOnStyle_orig,
        CTopLevelWindow_UpdateMarginsDependentOnStyle_hook,
        false
    }
};

void UpdateSettings(void)
{
    g_fClientEdge = Wh_GetIntSetting(L"clientedge");

    std::vector<std::wstring> patterns;
    for (int i = 0; ; i++) {
        PCWSTR s = Wh_GetStringSetting(L"excludedPrograms[%d]", i);
        bool empty = !s || !*s;
        if (!empty) patterns.push_back(ToLower(s));
        Wh_FreeStringSetting(s);
        if (empty) break;
    }

    std::lock_guard<std::mutex> lock(g_mutex);
    g_excludedPatterns.swap(patterns);
    g_pidExcluded.clear();
    Wh_Log(L"Excluded programs: %u", (unsigned)g_excludedPatterns.size());
}

void Wh_ModSettingsChanged(void)
{
    UpdateSettings();
}

BOOL Wh_ModInit(void)
{
    Wh_Log(L"Init");
    UpdateSettings();

    HMODULE uDWM = LoadLibraryW(L"uDWM.dll");
    if (!uDWM)
    {
        Wh_Log(L"Failed to load uDWM.dll");
        return FALSE;
    }

    if (!WindhawkUtils::HookSymbols(uDWM, uDWMDllHooks, ARRAYSIZE(uDWMDllHooks)))
    {
        Wh_Log(L"Failed to hook one or more symbol functions in uDWM.dll");
        return FALSE;
    }

    return TRUE;
}
