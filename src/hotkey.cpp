#include "hotkey.h"

bool registerScanHotkey(HWND hostWindow)
{
    return RegisterHotKey(hostWindow, kScanHotkeyId, MOD_WIN | MOD_SHIFT | MOD_NOREPEAT, 'Q') != FALSE;
}

void unregisterScanHotkey(HWND hostWindow)
{
    UnregisterHotKey(hostWindow, kScanHotkeyId);
}
