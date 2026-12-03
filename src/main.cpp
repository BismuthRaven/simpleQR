#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <cwchar>
#include <optional>
#include <string>

#include "capture.h"
#include "hotkey.h"
#include "install.h"
#include "overlay.h"
#include "qr_decoder.h"
#include "result_ui.h"

namespace
{
constexpr wchar_t kWindowClassName[] = L"simpleQR_Host";
constexpr wchar_t kMutexName[] = L"Local\\simpleQR_SingleInstance";
constexpr UINT kQuitMessage = WM_APP + 1;

enum class HostState
{
    Idle,
    Capturing,
    Selecting,
    Decoding,
    Result
};

HostState g_state = HostState::Idle;

std::wstring utf8ToResult(const std::string& text)
{
    if (text.empty())
        return {};

    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0)
    {
        length = MultiByteToWideChar(CP_ACP, 0,
            text.c_str(), static_cast<int>(text.size()), nullptr, 0);
        if (length <= 0)
            return {};
        std::wstring result(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(CP_ACP, 0, text.c_str(),
            static_cast<int>(text.size()), result.data(), length);
        return result;
    }

    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        text.c_str(), static_cast<int>(text.size()), result.data(), length);
    return result;
}

void runScanWorkflow(HWND hostWindow)
{
    if (g_state != HostState::Idle)
        return;

    g_state = HostState::Capturing;
    std::optional<ScreenCapture> capture = captureVirtualScreen();
    if (!capture)
    {
        g_state = HostState::Idle;
        return;
    }

    g_state = HostState::Selecting;
    std::optional<RECT> selection = selectScreenRegion(hostWindow, *capture);
    if (!selection)
    {
        capture.reset();
        SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
        g_state = HostState::Idle;
        return;
    }

    g_state = HostState::Decoding;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> gray =
        cropToGrayscale(*capture, *selection, width, height);
    const RECT screenSelection{
        selection->left + capture->originX,
        selection->top + capture->originY,
        selection->right + capture->originX,
        selection->bottom + capture->originY};
    capture.reset();

    std::optional<std::string> decoded =
        decodeQr(gray.data(), width, height);
    gray.clear();
    gray.shrink_to_fit();

    g_state = HostState::Result;
    if (decoded)
        showResultUi(utf8ToResult(*decoded), screenSelection);
    else
        showNoQrUi(screenSelection);

    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
    g_state = HostState::Idle;
}

LRESULT CALLBACK hostWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_HOTKEY:
        if (wParam == kScanHotkeyId)
            runScanWorkflow(window);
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
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    const InstallCommand command = readInstallCommand();
    if (command == InstallCommand::Invalid)
    {
        MessageBoxW(nullptr, L"Usage: simpleQR [--install | --uninstall | --quit]",
            L"simpleQR", MB_OK | MB_ICONERROR);
        return 2;
    }
    if (command == InstallCommand::Install ||
        command == InstallCommand::Uninstall ||
        command == InstallCommand::Quit)
    {
        return handleInstallCommand(command);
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

    if (!registerScanHotkey(hostWindow))
    {
        MessageBoxW(nullptr, L"Win+Shift+Q is unavailable. Close the conflicting application and try again.",
            L"simpleQR", MB_OK | MB_ICONERROR);
        DestroyWindow(hostWindow);
        UnregisterClassW(kWindowClassName, windowClass.hInstance);
        CloseHandle(instanceMutex);
        return 1;
    }

    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));

    MSG message{};
    int messageResult = 0;
    while ((messageResult = GetMessageW(&message, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    unregisterScanHotkey(hostWindow);
    UnregisterClassW(kWindowClassName, windowClass.hInstance);
    CloseHandle(instanceMutex);
    if (messageResult == -1)
    {
        MessageBoxW(nullptr, L"The host message loop failed.", L"simpleQR", MB_OK | MB_ICONERROR);
    }
    return messageResult == -1 ? 1 : 0;
}
