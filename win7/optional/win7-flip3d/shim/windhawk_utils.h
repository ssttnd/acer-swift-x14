#pragma once
#include <string_view>
#include <vector>
namespace WindhawkUtils {
struct SYMBOL_HOOK { std::vector<std::wstring_view> names; template <class A, class B> SYMBOL_HOOK(std::vector<std::wstring_view> n, A, B, bool) : names(n) {} };
inline bool HookSymbols(HMODULE, const SYMBOL_HOOK*, size_t) { return false; }
}
