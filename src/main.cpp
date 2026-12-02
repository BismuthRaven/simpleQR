#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <cwchar>

namespace
{
constexpr wchar_t kWindowClassName[] = L"simpleQR_Host";
constexpr wchar_t kMutexName[] = L"Local\\simpleQR_SingleInstance";
constexpr UINT kHotkeyId = 1;
constexpr UINT kQuitMessage = WM_APP + 1;

enum class Command
{
    Run,
    Quit,
    Invalid
};

LRESULT CALLBACK hostWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_HOTKEY:
        if (wParam == kHotkeyId)
        {
            OutputDebugStringW(L"simpleQR: hotkey received; capture workflow is not implemented yet.\n");
        }
        return 0;
    case kQuitMessage:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, wParam, lParam);
    }
}

Command readCommandLine()
{
    int argumentCount = 0;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (arguments == nullptr)
    {
        return Command::Invalid;
    }

    Command command = Command::Invalid;
    if (argumentCount == 1)
    {
        command = Command::Run;
    }
    else if (argumentCount == 2 && _wcsicmp(arguments[1], L"--quit") == 0)
    {
        command = Command::Quit;
    }

    LocalFree(arguments);
    return command;
}

void requestRunningInstanceToQuit()
{
    HWND hostWindow = FindWindowExW(HWND_MESSAGE, nullptr, kWindowClassName, nullptr);
    if (hostWindow != nullptr)
    {
        PostMessageW(hostWindow, kQuitMessage, 0, 0);
    }
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    const Command command = readCommandLine();
    if (command == Command::Invalid)
    {
        MessageBoxW(nullptr, L"This scaffold supports normal startup and --quit. Install and uninstall are not implemented yet.",
            L"simpleQR", MB_OK | MB_ICONERROR);
        return 2;
    }

    SetLastError(ERROR_SUCCESS);
    HANDLE instanceMutex = CreateMutexW(nullptr, FALSE, kMutexName);
    if (instanceMutex == nullptr)
    {
        MessageBoxW(nullptr, L"Could not create the single-instance mutex.", L"simpleQR", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (command == Command::Quit)
        {
            requestRunningInstanceToQuit();
        }
        CloseHandle(instanceMutex);
        return 0;
    }

    if (command == Command::Quit)
    {
        CloseHandle(instanceMutex);
        return 0;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = hostWindowProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = kWindowClassName;
    if (RegisterClassExW(&windowClass) == 0)
    {
        MessageBoxW(nullptr, L"Could not register the host window class.", L"simpleQR", MB_OK | MB_ICONERROR);
        CloseHandle(instanceMutex);
        return 1;
    }

    HWND hostWindow = CreateWindowExW(
        0,
        kWindowClassName,
        L"simpleQR",
        0,
        0,
        0,
        0,
        0,
        HWND_MESSAGE,
        nullptr,
        windowClass.hInstance,
        nullptr);
    if (hostWindow == nullptr)
    {
        MessageBoxW(nullptr, L"Could not create the message-only host window.", L"simpleQR", MB_OK | MB_ICONERROR);
        UnregisterClassW(kWindowClassName, windowClass.hInstance);
        CloseHandle(instanceMutex);
        return 1;
    }

    if (!RegisterHotKey(hostWindow, kHotkeyId, MOD_WIN | MOD_SHIFT | MOD_NOREPEAT, 'Q'))
    {
        MessageBoxW(nullptr, L"Win+Shift+Q is unavailable. Close the conflicting application and try again.",
            L"simpleQR", MB_OK | MB_ICONERROR);
        DestroyWindow(hostWindow);
        UnregisterClassW(kWindowClassName, windowClass.hInstance);
        CloseHandle(instanceMutex);
        return 1;
    }

    MSG message{};
    int messageResult = 0;
    while ((messageResult = GetMessageW(&message, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    UnregisterHotKey(hostWindow, kHotkeyId);
    UnregisterClassW(kWindowClassName, windowClass.hInstance);
    CloseHandle(instanceMutex);
    if (messageResult == -1)
    {
        MessageBoxW(nullptr, L"The host message loop failed.", L"simpleQR", MB_OK | MB_ICONERROR);
    }
    return messageResult == -1 ? 1 : 0;
}
