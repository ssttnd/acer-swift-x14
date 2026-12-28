#pragma once
// The few Windhawk calls Flip3DComp makes, so that it builds as an ordinary program. Settings stay at their defaults (0).
#include <windows.h>
#define WH_MOD_ID L"flip3d"
#define Wh_Log(...) ((void)0)
inline int Wh_GetIntSetting(PCWSTR, ...) { return 0; }
inline BOOL Wh_SetFunctionHook(void*, void*, void**) { return FALSE; }
