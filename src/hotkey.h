#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

inline constexpr UINT kScanHotkeyId = 1;

bool registerScanHotkey(HWND hostWindow);
void unregisterScanHotkey(HWND hostWindow);
