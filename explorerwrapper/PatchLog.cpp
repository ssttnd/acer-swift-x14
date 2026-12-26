#include "dbgprint.h"
#include "OptionConfig.h"
#include "OSVersion.h"
#include "PatchLog.h"

// We need the real functions in here
#undef FindPattern
#undef ChangeImportedPattern
#undef MH_CreateHook

// NOTE: DllMain is our entry point, so the CRT never runs static constructors.
// Everything here has to be fine with being zero-initialised.

#define MAX_ENTRIES 96
#define MAX_MODULES 32
#define MAX_LOG_SIZE (512 * 1024)

struct PatchEntry
{
	const char* function;
	const char* target; // NULL if the signature was passed as a literal, and so has no name
	HMODULE module;
	uintptr_t address; // 0 if no signature has matched
	int matches;
};

// Patches that are only expected to be found on some builds
struct PatchRange
{
	const char* function;
	ULONG minBuild;
	ULONG maxBuild;
};

static const PatchRange s_ranges[] =
{
	{ "RemoveGetClassIdForShellTarget", 0, 10073 },
	{ "DisableWinXMenu", 10074, 21995 },
	{ "DisableWin11HardwareConfirmators", 21996, MAXDWORD },
	{ "HookShell32", 19041, 26099 },
};

static bool s_opened;
static HANDLE s_file;
static PatchEntry s_entries[MAX_ENTRIES];
static int s_entryCount;
static int s_droppedEntries;
static int s_hookFailures;
static HMODULE s_modules[MAX_MODULES];
static int s_moduleCount;

static void Log(const char* format, ...);

static void OpenLog()
{
	s_opened = true;

	DWORD enabled = 1;
	DWORD size = sizeof(enabled);
	RegGetValueW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"PatchLog", RRF_RT_REG_DWORD, NULL, &enabled, &size);
	if (!enabled)
		return;

	WCHAR path[MAX_PATH];
	DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
	if (!length || length > MAX_PATH - 40)
		return;

	lstrcatW(path, L"\\explorer7");
	CreateDirectoryW(path, NULL);
	lstrcatW(path, L"\\patchlog.txt");

	// Keep one previous file, so that this can't grow forever
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (GetFileAttributesExW(path, GetFileExInfoStandard, &data) && data.nFileSizeLow > MAX_LOG_SIZE)
	{
		WCHAR oldPath[MAX_PATH];
		lstrcpyW(oldPath, path);
		lstrcatW(oldPath, L".old");
		MoveFileExW(path, oldPath, MOVEFILE_REPLACE_EXISTING);
	}

	// Append, as a crashing shell gets restarted and we don't want to lose the log of the crash
	HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE)
		return;
	s_file = file;

	SYSTEMTIME time;
	GetLocalTime(&time);
	Log("");
	Log("==== explorer7 patch log, %04d-%02d-%02d %02d:%02d:%02d ====", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
	Log("Windows build %lu.%lu, wrapper compiled %s", g_osVersion.BuildNumber(), g_osVersion.BuildRevision(), __DATE__);
}

static bool IsLogEnabled()
{
	if (!s_opened)
		OpenLog();
	return s_file != NULL;
}

// Lines are written straight away, so that everything up to a crash is kept
static void Log(const char* format, ...)
{
	if (!IsLogEnabled())
		return;

	// wvsprintfA never writes more than 1024 characters
	char line[1024 + 32];
	int length = wsprintfA(line, "[%lu] ", GetCurrentProcessId());

	va_list args;
	va_start(args, format);
	length += wvsprintfA(line + length, format, args);
	va_end(args);

	line[length++] = '\r';
	line[length++] = '\n';

	DWORD written;
	WriteFile(s_file, line, length, &written, NULL);
}

static void GetModuleName(HMODULE module, char (&name)[64])
{
	lstrcpyA(name, "(no module)");
	if (!module)
		return;

	char path[MAX_PATH];
	DWORD length = GetModuleFileNameA(module, path, MAX_PATH);
	if (!length || length >= MAX_PATH)
		return;

	const char* file = path;
	for (const char* c = path; *c; ++c)
	{
		if (*c == '\\')
			file = c + 1;
	}
	lstrcpynA(name, file, sizeof(name));
}

static PIMAGE_NT_HEADERS GetHeaders(HMODULE module)
{
	return (PIMAGE_NT_HEADERS)((char*)module + ((PIMAGE_DOS_HEADER)module)->e_lfanew);
}

// The timestamp and size identify the exact DLL on Microsoft's symbol server
static void LogModule(HMODULE module)
{
	for (int i = 0; i < s_moduleCount; ++i)
	{
		if (s_modules[i] == module)
			return;
	}

	if (s_moduleCount == MAX_MODULES)
		return;
	s_modules[s_moduleCount++] = module;

	char name[64];
	GetModuleName(module, name);
	PIMAGE_NT_HEADERS headers = GetHeaders(module);
	Log("MODULE   %s timestamp=%08lX size=%lX", name, headers->FileHeader.TimeDateStamp, headers->OptionalHeader.SizeOfImage);
}

// FindPattern takes the first match, so more than one means that we may be patching the wrong thing.
// Only looks from the first match to the end of the section containing it.
static int CountMatches(HMODULE module, uintptr_t first, const char* signature)
{
	PIMAGE_NT_HEADERS headers = GetHeaders(module);
	PIMAGE_SECTION_HEADER section = IMAGE_FIRST_SECTION(headers);
	uintptr_t end = 0;
	for (WORD i = 0; i < headers->FileHeader.NumberOfSections; ++i)
	{
		uintptr_t start = (uintptr_t)module + section[i].VirtualAddress;
		if (first >= start && first < start + section[i].Misc.VirtualSize)
			end = start + section[i].Misc.VirtualSize;
	}

	int matches = 1;
	wiktorArray<int>* pattern = patternToByte(signature);
	for (uintptr_t address = first + 1; address + pattern->size <= end && matches < 10; ++address)
	{
		const unsigned char* bytes = (const unsigned char*)address;
		size_t i = 0;
		while (i < (size_t)pattern->size && (pattern->data[i] == -1 || pattern->data[i] == bytes[i]))
			++i;
		if (i == (size_t)pattern->size)
			++matches;
	}
	delete pattern;

	return matches;
}

static bool IsSameTarget(const char* a, const char* b)
{
	if (!a || !b)
		return a == b;
	return lstrcmpA(a, b) == 0;
}

static void RecordPattern(const char* function, const char* target, HMODULE module, uintptr_t address, int matches)
{
	PatchEntry* entry = NULL;
	for (int i = 0; i < s_entryCount && !entry; ++i)
	{
		PatchEntry* e = &s_entries[i];
		if (e->module == module && lstrcmpA(e->function, function) == 0 && IsSameTarget(e->target, target))
			entry = e;
	}

	if (!entry)
	{
		if (s_entryCount == MAX_ENTRIES)
		{
			++s_droppedEntries;
			return;
		}
		entry = &s_entries[s_entryCount++];
		entry->function = function;
		entry->target = target;
		entry->module = module;
	}

	if (address && !entry->address)
	{
		entry->address = address;
		entry->matches = matches;
	}
}

uintptr_t PatchLog_FindPattern(const char* function, const char* target, uintptr_t baseAddress, const char* signature)
{
	// Also applies to modules that have been removed from Windows
	if (!IsLogEnabled())
		return baseAddress ? FindPattern(baseAddress, signature) : NULL;

	if (target[0] == '"')
		target = NULL;

	HMODULE module = (HMODULE)baseAddress;
	if (module)
		LogModule(module);

	uintptr_t address = module ? FindPattern(baseAddress, signature) : NULL;
	int matches = address ? CountMatches(module, address, signature) : 0;
	RecordPattern(function, target, module, address, matches);

	char name[64];
	GetModuleName(module, name);
	if (address)
		Log("FOUND    %s %s at %s+%lX, matches: %d", function, target ? target : "", name, (DWORD)(address - baseAddress), matches);
	else
		Log("NO MATCH %s %s in %s: %.80s", function, target ? target : "", name, signature);

	return address;
}

static void GetAddressName(void* address, char (&name)[96])
{
	HMODULE module = NULL;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)address, &module);

	char moduleName[64];
	GetModuleName(module, moduleName);
	wsprintfA(name, "%s+%lX", moduleName, module ? (DWORD)((char*)address - (char*)module) : 0);
}

void PatchLog_ChangeImportedPattern(const char* function, void* address, const unsigned char* newBytes, SIZE_T size)
{
	if (address && IsLogEnabled())
	{
		char name[96];
		GetAddressName(address, name);
		Log("PATCH    %s: %lu bytes at %s", function, (DWORD)size, name);
	}

	ChangeImportedPattern(address, newBytes, size);
}

BOOL PatchLog_ChangeImportedAddress(const char* function, const char* target, HMODULE hModule, LPSTR modulename, FARPROC origfunc, FARPROC newfunc)
{
	BOOL result = ChangeImportedAddress_FARPROC(hModule, modulename, origfunc, newfunc);

	if (IsLogEnabled())
	{
		char name[64];
		GetModuleName(hModule, name);
		Log("%s %s: %s imported from %s by %s", result ? "IMPORT  " : "NO IMPORT", function, target, modulename, name);
	}

	return result;
}

MH_STATUS PatchLog_CreateHook(const char* function, const char* target, LPVOID pTarget, LPVOID pDetour, LPVOID* ppOriginal)
{
	MH_STATUS status = MH_CreateHook(pTarget, pDetour, ppOriginal);

	if (IsLogEnabled())
	{
		if (status == MH_OK)
		{
			char name[96];
			GetAddressName(pTarget, name);
			Log("HOOK     %s: %s at %s", function, target, name);
		}
		else
		{
			++s_hookFailures;
			Log("HOOK FAILED %s: %s, %s", function, target, MH_StatusToString(status));
		}
	}

	return status;
}

void PatchLog_Options()
{
	Log("OPTIONS  EnableImmersive=%d StoreAppsOnTaskbar=%d StoreAppsInStart=%d UseTaskbarPinning=%d",
		s_EnableImmersiveShellStack, s_ShowStoreAppsOnTaskbar, s_ShowStoreAppsInStart, s_UseTaskbarPinning);
	Log("OPTIONS  ColorizationOptions=%d AcrylicColorization=%d DisableComposition=%d ClassicTheme=%d",
		s_ColorizationOptions, s_AcrylicAlt, s_DisableComposition, s_ClassicTheme);
}

static bool IsExpectedOnThisBuild(const char* function)
{
	ULONG build = g_osVersion.BuildNumber();
	for (int i = 0; i < ARRAYSIZE(s_ranges); ++i)
	{
		if (lstrcmpA(s_ranges[i].function, function) == 0)
			return build >= s_ranges[i].minBuild && build <= s_ranges[i].maxBuild;
	}
	return true;
}

void PatchLog_Summary(MH_STATUS enableStatus)
{
	if (!IsLogEnabled())
		return;

	int ok = 0, ambiguous = 0, missing = 0, notNeeded = 0;

	Log("---- Summary ----");
	for (int i = 0; i < s_entryCount; ++i)
	{
		PatchEntry* entry = &s_entries[i];
		const char* state;
		if (entry->address && entry->matches == 1)
		{
			state = "OK        ";
			++ok;
		}
		else if (entry->address)
		{
			state = "AMBIGUOUS ";
			++ambiguous;
		}
		else if (IsExpectedOnThisBuild(entry->function))
		{
			state = "MISSING   ";
			++missing;
		}
		else
		{
			state = "NOT NEEDED";
			++notNeeded;
		}

		char name[64];
		GetModuleName(entry->module, name);
		Log("%s %s %s (%s)", state, entry->function, entry->target ? entry->target : "", name);
	}

	if (s_droppedEntries)
		Log("%d lookups did not fit in this summary, see above", s_droppedEntries);
	if (enableStatus != MH_OK)
		Log("ENABLING HOOKS FAILED: %s", MH_StatusToString(enableStatus));
	Log("Patterns: %d ok, %d ambiguous, %d missing, %d not needed. Failed hooks: %d", ok, ambiguous, missing, notNeeded, s_hookFailures);
	Log("Startup patches finished");
}
