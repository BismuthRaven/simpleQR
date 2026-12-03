#include "result_ui.h"

#include <shellapi.h>

#include <algorithm>
#include <cstring>
#include <cwctype>
#include <string>

namespace
{
constexpr wchar_t kResultClass[] = L"simpleQR_Result";
constexpr wchar_t kNoQrClass[] = L"simpleQR_NoQr";
constexpr UINT_PTR kCopyButtonId = 1001;
constexpr UINT_PTR kOpenLinkButtonId = 1002;
constexpr UINT_PTR kNoQrDismissTimerId = 1;
constexpr UINT kNoQrDismissDelayMs = 1500;

struct ResultState
{
    std::wstring text;
    bool safeUri = false;
    bool active = false;
    HFONT font = nullptr;
    HWND editControl = nullptr;
    HWND copyButton = nullptr;
    HWND openLinkButton = nullptr;
};

struct NoQrState
{
    HFONT font = nullptr;
};

std::wstring trimWhitespace(const std::wstring& text)
{
    std::size_t first = 0;
    while (first < text.size() &&
        (text[first] == L' ' || text[first] == L'\t' ||
         text[first] == L'\r' || text[first] == L'\n'))
        ++first;

    std::size_t last = text.size();
    while (last > first &&
        (text[last - 1] == L' ' || text[last - 1] == L'\t' ||
         text[last - 1] == L'\r' || text[last - 1] == L'\n'))
        --last;

    return text.substr(first, last - first);
}

std::wstring toCrlf(const std::wstring& text)
{
    std::wstring normalized;
    normalized.reserve(text.size() + 8);
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r'))
            normalized.push_back(L'\r');
        normalized.push_back(text[i]);
    }
    return normalized;
}

int scaleForDpi(int px, UINT dpi)
{
    return MulDiv(px, static_cast<int>(dpi), 96);
}

UINT getMonitorDpiForPoint(POINT pt)
{
    // Obtain initial DPI via temporary popup or system fallback before window exists
    HMODULE shcore = GetModuleHandleW(L"shcore.dll");
    if (shcore == nullptr)
        shcore = LoadLibraryW(L"shcore.dll");
    if (shcore != nullptr)
    {
        using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
        auto fn = reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(shcore, "GetDpiForMonitor"));
        if (fn != nullptr)
        {
            HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
            UINT dpiX = 96;
            UINT dpiY = 96;
            if (SUCCEEDED(fn(monitor, 0 /* MDT_EFFECTIVE_DPI */, &dpiX, &dpiY)) && dpiX > 0)
                return dpiX;
        }
    }
    return GetDpiForSystem();
}

HFONT createMessageFontForDpi(UINT dpi)
{
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi))
        return CreateFontIndirectW(&metrics.lfMessageFont);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0))
        return CreateFontIndirectW(&metrics.lfMessageFont);
    return static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
}

void destroyFontIfOwned(HFONT font)
{
    if (font != nullptr && font != GetStockObject(DEFAULT_GUI_FONT))
        DeleteObject(font);
}

void copyText(HWND window, const std::wstring& text)
{
    if (!OpenClipboard(window))
        return;
    EmptyClipboard();
    const std::size_t byteCount = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, byteCount);
    if (memory != nullptr)
    {
        void* destination = GlobalLock(memory);
        if (destination != nullptr)
        {
            std::memcpy(destination, text.c_str(), byteCount);
            GlobalUnlock(memory);
            if (SetClipboardData(CF_UNICODETEXT, memory) == nullptr)
                GlobalFree(memory);
        }
        else
        {
            GlobalFree(memory);
        }
    }
    CloseClipboard();
}

RECT clampWindowRect(RECT wanted, POINT anchor)
{
    HMONITOR monitor = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (!GetMonitorInfoW(monitor, &monitorInfo))
        return wanted;

    const int width = wanted.right - wanted.left;
    const int height = wanted.bottom - wanted.top;
    wanted.left = (std::max)(monitorInfo.rcWork.left,
        (std::min)(wanted.left, monitorInfo.rcWork.right - width));
    wanted.top = (std::max)(monitorInfo.rcWork.top,
        (std::min)(wanted.top, monitorInfo.rcWork.bottom - height));
    wanted.right = wanted.left + width;
    wanted.bottom = wanted.top + height;
    return wanted;
}

void layoutResultControls(HWND window, ResultState& state)
{
    const UINT dpi = GetDpiForWindow(window);
    RECT client{};
    GetClientRect(window, &client);
    const int clientW = client.right - client.left;
    const int clientH = client.bottom - client.top;

    const int margin = scaleForDpi(10, dpi);
    const int gap = scaleForDpi(8, dpi);
    const int buttonW = scaleForDpi(92, dpi);
    const int buttonH = scaleForDpi(26, dpi);
    const int buttonY = (std::max)(margin, clientH - margin - buttonH);
    const int editH = (std::max)(scaleForDpi(48, dpi), buttonY - margin - gap);

    if (state.editControl != nullptr)
    {
        SetWindowPos(state.editControl, nullptr,
            margin, margin, (std::max)(40, clientW - 2 * margin), editH,
            SWP_NOZORDER | SWP_NOACTIVATE);
    }

    if (state.safeUri && state.openLinkButton != nullptr)
    {
        SetWindowPos(state.openLinkButton, nullptr,
            clientW - margin - buttonW, buttonY, buttonW, buttonH,
            SWP_NOZORDER | SWP_NOACTIVATE);
        if (state.copyButton != nullptr)
        {
            SetWindowPos(state.copyButton, nullptr,
                clientW - margin - 2 * buttonW - gap, buttonY, buttonW, buttonH,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    else if (state.copyButton != nullptr)
    {
        SetWindowPos(state.copyButton, nullptr,
            clientW - margin - buttonW, buttonY, buttonW, buttonH,
            SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

LRESULT CALLBACK resultProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* state = static_cast<ResultState*>(GetPropW(window, L"simpleQR.ResultState"));
    switch (message)
    {
    case WM_COMMAND:
        if (LOWORD(wParam) == kCopyButtonId || (LOWORD(wParam) == IDOK && state != nullptr && !state->safeUri))
        {
            if (state != nullptr)
                copyText(window, state->text);
            DestroyWindow(window);
            return 0;
        }
        if (LOWORD(wParam) == kOpenLinkButtonId || (LOWORD(wParam) == IDOK && state != nullptr && state->safeUri))
        {
            if (state != nullptr)
            {
                ShellExecuteW(nullptr, L"open", trimWhitespace(state->text).c_str(),
                    nullptr, nullptr, SW_SHOWNORMAL);
            }
            DestroyWindow(window);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            DestroyWindow(window);
            return 0;
        }
        break;
    case WM_ACTIVATE:
        if (state != nullptr)
        {
            if (LOWORD(wParam) != WA_INACTIVE)
                state->active = true;
            else if (state->active)
                DestroyWindow(window);
        }
        return 0;
    case WM_DPICHANGED:
        if (state != nullptr)
        {
            const UINT newDpi = HIWORD(wParam);
            const auto* suggested = reinterpret_cast<const RECT*>(lParam);
            destroyFontIfOwned(state->font);
            state->font = createMessageFontForDpi(newDpi);
            if (state->editControl != nullptr)
                SendMessageW(state->editControl, WM_SETFONT, reinterpret_cast<WPARAM>(state->font), TRUE);
            if (state->copyButton != nullptr)
                SendMessageW(state->copyButton, WM_SETFONT, reinterpret_cast<WPARAM>(state->font), TRUE);
            if (state->openLinkButton != nullptr)
                SendMessageW(state->openLinkButton, WM_SETFONT, reinterpret_cast<WPARAM>(state->font), TRUE);
            SetWindowPos(window, nullptr,
                suggested->left, suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
            layoutResultControls(window, *state);
        }
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkColor(reinterpret_cast<HDC>(wParam), GetSysColor(COLOR_WINDOW));
        SetTextColor(reinterpret_cast<HDC>(wParam), GetSysColor(COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (state != nullptr)
        {
            RemovePropW(window, L"simpleQR.ResultState");
            destroyFontIfOwned(state->font);
            delete state;
        }
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK noQrProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* state = static_cast<NoQrState*>(GetPropW(window, L"simpleQR.NoQrState"));
    switch (message)
    {
    case WM_TIMER:
        if (wParam == kNoQrDismissTimerId)
            DestroyWindow(window);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE || wParam == VK_RETURN || wParam == VK_SPACE)
        {
            DestroyWindow(window);
            return 0;
        }
        break;
    case WM_PAINT:
    {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        RECT client{};
        GetClientRect(window, &client);

        HBRUSH bgBrush = CreateSolidBrush(RGB(36, 36, 36));
        FillRect(dc, &client, bgBrush);
        DeleteObject(bgBrush);

        HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(90, 90, 90));
        HGDIOBJ prevPen = SelectObject(dc, borderPen);
        HGDIOBJ prevBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, client.left, client.top, client.right, client.bottom);
        SelectObject(dc, prevBrush);
        SelectObject(dc, prevPen);
        DeleteObject(borderPen);

        HGDIOBJ prevFont = state != nullptr && state->font != nullptr
            ? SelectObject(dc, state->font)
            : nullptr;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(245, 245, 245));
        DrawTextW(dc, L"No QR code found", -1, &client,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (prevFont != nullptr)
            SelectObject(dc, prevFont);

        EndPaint(window, &ps);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(window, kNoQrDismissTimerId);
        if (state != nullptr)
        {
            RemovePropW(window, L"simpleQR.NoQrState");
            destroyFontIfOwned(state->font);
            delete state;
        }
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}

bool isSafeHttpUri(const std::wstring& text)
{
    std::wstring uri = trimWhitespace(text);
    if (uri.empty())
        return false;

    for (wchar_t character : uri)
    {
        if (character <= 32 || character == 127)
            return false;
    }

    std::wstring lower = uri;
    std::transform(lower.begin(), lower.end(), lower.begin(),
        [](wchar_t character) { return static_cast<wchar_t>(std::towlower(character)); });

    if (lower.compare(0, 7, L"http://") != 0 &&
        lower.compare(0, 8, L"https://") != 0)
        return false;

    const std::size_t authorityStart = lower.find(L"://") + 3;
    if (authorityStart >= uri.size())
        return false;

    const std::size_t authorityEnd = uri.find_first_of(L"/?#", authorityStart);
    const std::wstring authority = uri.substr(authorityStart,
        authorityEnd == std::wstring::npos
            ? uri.size() - authorityStart
            : authorityEnd - authorityStart);
    if (authority.empty() || authority.find(L'\\') != std::wstring::npos)
        return false;

    const std::size_t atPos = authority.rfind(L'@');
    const std::wstring hostPort = atPos == std::wstring::npos
        ? authority
        : authority.substr(atPos + 1);
    return !hostPort.empty() && hostPort.front() != L':';
}

void showResultUi(const std::wstring& text, RECT selection)
{
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = resultProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kResultClass;
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    RegisterClassExW(&windowClass);

    auto* state = new ResultState;
    state->text = text;
    state->safeUri = isSafeHttpUri(text);

    const POINT anchor{selection.left, selection.bottom};
    const UINT initialDpi = getMonitorDpiForPoint(anchor);
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    const DWORD exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW;

    RECT desiredClient{0, 0, scaleForDpi(380, initialDpi), scaleForDpi(150, initialDpi)};
    AdjustWindowRectExForDpi(&desiredClient, style, FALSE, exStyle, initialDpi);
    const int winWidth = desiredClient.right - desiredClient.left;
    const int winHeight = desiredClient.bottom - desiredClient.top;
    const int offset = scaleForDpi(10, initialDpi);

    RECT wanted{
        selection.left,
        selection.bottom + offset,
        selection.left + winWidth,
        selection.bottom + offset + winHeight};
    wanted = clampWindowRect(wanted, anchor);

    HWND window = CreateWindowExW(
        exStyle,
        kResultClass,
        L"simpleQR",
        style,
        wanted.left,
        wanted.top,
        wanted.right - wanted.left,
        wanted.bottom - wanted.top,
        nullptr,
        nullptr,
        instance,
        nullptr);
    if (window == nullptr)
    {
        delete state;
        UnregisterClassW(kResultClass, instance);
        return;
    }

    SetPropW(window, L"simpleQR.ResultState", state);

    const UINT windowDpi = GetDpiForWindow(window);
    state->font = createMessageFontForDpi(windowDpi);

    const std::wstring displayText = toCrlf(text);
    state->editControl = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", displayText.c_str(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        0, 0, 0, 0,
        window, nullptr, instance, nullptr);

    state->copyButton = CreateWindowExW(
        0, L"BUTTON", L"Copy",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | (state->safeUri ? BS_PUSHBUTTON : BS_DEFPUSHBUTTON),
        0, 0, 0, 0,
        window, reinterpret_cast<HMENU>(kCopyButtonId),
        instance, nullptr);

    if (state->safeUri)
    {
        state->openLinkButton = CreateWindowExW(
            0, L"BUTTON", L"Open Link",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            0, 0, 0, 0,
            window, reinterpret_cast<HMENU>(kOpenLinkButtonId),
            instance, nullptr);
    }

    if (state->editControl != nullptr)
        SendMessageW(state->editControl, WM_SETFONT, reinterpret_cast<WPARAM>(state->font), FALSE);
    if (state->copyButton != nullptr)
        SendMessageW(state->copyButton, WM_SETFONT, reinterpret_cast<WPARAM>(state->font), FALSE);
    if (state->openLinkButton != nullptr)
        SendMessageW(state->openLinkButton, WM_SETFONT, reinterpret_cast<WPARAM>(state->font), FALSE);

    layoutResultControls(window, *state);

    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
    SetFocus(state->safeUri && state->openLinkButton != nullptr
        ? state->openLinkButton
        : state->copyButton);
    state->active = (GetForegroundWindow() == window);

    MSG message{};
    while (IsWindow(window) && GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE)
        {
            DestroyWindow(window);
            break;
        }
        if (!IsDialogMessageW(window, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    UnregisterClassW(kResultClass, instance);
}

void showNoQrUi(RECT selection)
{
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = noQrProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kNoQrClass;
    RegisterClassExW(&windowClass);

    auto* state = new NoQrState;
    const POINT anchor{selection.left, selection.bottom};
    const UINT dpi = getMonitorDpiForPoint(anchor);
    state->font = createMessageFontForDpi(dpi);

    const int width = scaleForDpi(180, dpi);
    const int height = scaleForDpi(40, dpi);
    const int offset = scaleForDpi(10, dpi);

    RECT wanted{
        selection.left,
        selection.bottom + offset,
        selection.left + width,
        selection.bottom + offset + height};
    wanted = clampWindowRect(wanted, anchor);

    HWND window = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kNoQrClass,
        L"simpleQR",
        WS_POPUP,
        wanted.left,
        wanted.top,
        wanted.right - wanted.left,
        wanted.bottom - wanted.top,
        nullptr,
        nullptr,
        instance,
        nullptr);
    if (window == nullptr)
    {
        destroyFontIfOwned(state->font);
        delete state;
        UnregisterClassW(kNoQrClass, instance);
        return;
    }

    SetPropW(window, L"simpleQR.NoQrState", state);
    SetTimer(window, kNoQrDismissTimerId, kNoQrDismissDelayMs, nullptr);

    ShowWindow(window, SW_SHOWNOACTIVATE);

    MSG message{};
    while (IsWindow(window) && GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    UnregisterClassW(kNoQrClass, instance);
}
