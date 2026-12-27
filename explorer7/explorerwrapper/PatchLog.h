#pragma once
#include "common.h"
#include <cstdint>
#include "MinHook.h"

// Patch diagnostics
//
// explorer7 locates most of what it patches by byte pattern, and silently skips whatever it can't find.
// This records what was found, patched and hooked, so that a Windows update breaking a pattern is visible.
//
// Output: %LOCALAPPDATA%\explorer7\patchlog.txt. Set PatchLog = 0 (see README) to turn it off.
//
// This header is included at the end of dbgprint.h, and redirects the patching functions through the logger
// by macro, so call sites don't need to do anything. Patterns are grouped by calling function, module and the
// name of the variable holding the signature: a group counts as found once any of its signatures matches.
// Where that grouping would be wrong or unclear, use FindPatternAs to name the target explicitly.

uintptr_t PatchLog_FindPattern(const char* function, const char* target, uintptr_t baseAddress, const char* signature);
void PatchLog_ChangeImportedPattern(const char* function, void* address, const unsigned char* newBytes, SIZE_T size);
BOOL PatchLog_ChangeImportedAddress(const char* function, const char* target, HMODULE hModule, LPSTR modulename, FARPROC origfunc, FARPROC newfunc);
MH_STATUS PatchLog_CreateHook(const char* function, const char* target, LPVOID pTarget, LPVOID pDetour, LPVOID* ppOriginal);

// Call once the user's options are loaded
void PatchLog_Options();

// Call once all startup patches are done
void PatchLog_Summary(MH_STATUS enableStatus);

#define FindPattern(baseAddress, signature) PatchLog_FindPattern(__FUNCTION__, #signature, baseAddress, signature)
#define FindPatternAs(target, baseAddress, signature) PatchLog_FindPattern(__FUNCTION__, target, baseAddress, signature)
#define ChangeImportedPattern(address, newBytes, size) PatchLog_ChangeImportedPattern(__FUNCTION__, address, newBytes, size)
#define MH_CreateHook(pTarget, pDetour, ppOriginal) PatchLog_CreateHook(__FUNCTION__, #pTarget, (LPVOID)(pTarget), (LPVOID)(pDetour), ppOriginal)

#undef ChangeImportedAddress
#define ChangeImportedAddress(hModule, modulename, origproc, newproc) PatchLog_ChangeImportedAddress(__FUNCTION__, #origproc, hModule, modulename, (FARPROC)origproc, (FARPROC)newproc)
