#include "install.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <chrono>
#include <cwchar>
#include <cwctype>
#include <string>
#include <thread>

namespace
{
constexpr wchar_t kHostClass[] = L"simpleQR_Host";
constexpr UINT kQuitMessage = WM_APP + 1;
constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

HWND findHostWindow()
{
    HWND host = FindWindowExW(HWND_MESSAGE, nullptr, kHostClass, nullptr);
    if (host == nullptr)
        host = FindWindowW(kHostClass, nullptr);
    return host;
}

void requestRunningInstanceToQuit()
{
    HWND host = findHostWindow();
    if (host != nullptr)
        PostMessageW(host, kQuitMessage, 0, 0);
}

bool getCurrentExecutable(std::wstring& path)
{
    wchar_t buffer[MAX_PATH * 4]{};
    DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH * 4);
    if (length == 0 || length >= MAX_PATH * 4)
        return false;
    path.assign(buffer, length);
    return true;
}

bool getInstallDirectory(std::wstring& directory)
{
    wchar_t* localAppData = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData)))
        return false;
    directory = std::wstring(localAppData) + L"\\simpleQR";
    CoTaskMemFree(localAppData);
    return true;
}

bool getInstallTarget(std::wstring& target)
{
    std::wstring directory;
    if (!getInstallDirectory(directory))
        return false;
    target = directory + L"\\simpleQR.exe";
    return true;
}

bool waitForInstanceExit()
{
    requestRunningInstanceToQuit();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (findHostWindow() == nullptr)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    return findHostWindow() == nullptr;
}

bool setRunEntry(const std::wstring& target)
{
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr,
        0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;

    std::wstring value = L"\"" + target + L"\"";
    const LONG result = RegSetValueExW(key, L"simpleQR", 0, REG_SZ,
        reinterpret_cast<const BYTE*>(value.c_str()),
        static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

bool deleteRunEntry()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        return true;
    const LONG result = RegDeleteValueW(key, L"simpleQR");
    RegCloseKey(key);
    return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
}
}

InstallCommand readInstallCommand()
{
    int count = 0;
    wchar_t** args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (args == nullptr)
        return InstallCommand::Invalid;

    InstallCommand command = InstallCommand::Invalid;
    if (count == 1)
    {
        command = InstallCommand::Run;
        std::wstring currentExe;
        if (getCurrentExecutable(currentExe))
        {
            const std::size_t slash = currentExe.find_last_of(L"\\/");
            std::wstring filename = slash == std::wstring::npos
                ? currentExe
                : currentExe.substr(slash + 1);
            std::transform(filename.begin(), filename.end(), filename.begin(),
                [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
            if (filename.find(L"uninstall") != std::wstring::npos)
                command = InstallCommand::Uninstall;
            else if (filename.find(L"install") != std::wstring::npos ||
                     filename.find(L"setup") != std::wstring::npos)
                command = InstallCommand::Install;
        }
    }
    else if (count == 2)
    {
        if (_wcsicmp(args[1], L"--quit") == 0)
            command = InstallCommand::Quit;
        else if (_wcsicmp(args[1], L"--install") == 0)
            command = InstallCommand::Install;
        else if (_wcsicmp(args[1], L"--uninstall") == 0)
            command = InstallCommand::Uninstall;
    }
    LocalFree(args);
    return command;
}

int handleInstallCommand(InstallCommand command)
{
    if (command == InstallCommand::Quit)
    {
        return waitForInstanceExit() ? 0 : 1;
    }
    if (command != InstallCommand::Install &&
        command != InstallCommand::Uninstall)
        return -1;

    std::wstring currentExe;
    std::wstring targetExe;
    std::wstring installDirectory;
    if (!getCurrentExecutable(currentExe) ||
        !getInstallTarget(targetExe) ||
        !getInstallDirectory(installDirectory))
    {
        return 1;
    }

    if (command == InstallCommand::Install)
    {
        waitForInstanceExit();
        if (!CreateDirectoryW(installDirectory.c_str(), nullptr) &&
            GetLastError() != ERROR_ALREADY_EXISTS)
            return 1;

        if (_wcsicmp(currentExe.c_str(), targetExe.c_str()) != 0 &&
            !CopyFileW(currentExe.c_str(), targetExe.c_str(), FALSE))
            return 1;

        if (!setRunEntry(targetExe))
            return 1;

        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(targetExe.c_str(), nullptr, nullptr, nullptr,
            FALSE, DETACHED_PROCESS, nullptr, nullptr, &startup, &process))
            return 1;
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return 0;
    }

    waitForInstanceExit();
    if (!deleteRunEntry())
        return 1;

    const bool runningFromTarget =
        _wcsicmp(currentExe.c_str(), targetExe.c_str()) == 0;
    if (runningFromTarget)
    {
        wchar_t commandLine[2048]{};
        swprintf(commandLine, 2048,
            L"/d /c ping -n 2 127.0.0.1 >nul & del /f /q \"%s\" & rmdir \"%s\"",
            targetExe.c_str(), installDirectory.c_str());

        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION process{};
        if (CreateProcessW(L"C:\\Windows\\System32\\cmd.exe", commandLine,
            nullptr, nullptr, FALSE, CREATE_NO_WINDOW | DETACHED_PROCESS,
            nullptr, nullptr, &startup, &process))
        {
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
    }
    else
    {
        DeleteFileW(targetExe.c_str());
        RemoveDirectoryW(installDirectory.c_str());
    }
    return 0;
}
