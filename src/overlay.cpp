#include "overlay.h"

#include <algorithm>

namespace
{
constexpr wchar_t kOverlayClass[] = L"simpleQR_Overlay";

struct OverlayState
{
    const ScreenCapture* capture = nullptr;
    HBITMAP dimBitmap = nullptr;
    POINT start{};
    POINT current{};
    bool dragging = false;
    std::optional<RECT> result;
};

HBITMAP createDimmedBitmap(const ScreenCapture& capture)
{
    HDC screenDc = GetDC(nullptr);
    if (screenDc == nullptr)
        return nullptr;

    HDC destDc = CreateCompatibleDC(screenDc);
    HDC srcDc = CreateCompatibleDC(screenDc);
    HBITMAP dimmed = CreateCompatibleBitmap(screenDc, capture.width, capture.height);
    if (destDc != nullptr && srcDc != nullptr && dimmed != nullptr)
    {
        HGDIOBJ prevDest = SelectObject(destDc, dimmed);
        HGDIOBJ prevSrc = SelectObject(srcDc, capture.hBitmap);

        PatBlt(destDc, 0, 0, capture.width, capture.height, BLACKNESS);

        BLENDFUNCTION blend{};
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 140; // ~45% black dim
        AlphaBlend(destDc, 0, 0, capture.width, capture.height,
            srcDc, 0, 0, capture.width, capture.height, blend);

        SelectObject(srcDc, prevSrc);
        SelectObject(destDc, prevDest);
    }
    else if (dimmed != nullptr)
    {
        DeleteObject(dimmed);
        dimmed = nullptr;
    }

    if (srcDc != nullptr)
        DeleteDC(srcDc);
    if (destDc != nullptr)
        DeleteDC(destDc);
    ReleaseDC(nullptr, screenDc);
    return dimmed;
}

void paintOverlay(HWND window)
{
    auto* state = static_cast<OverlayState*>(GetPropW(window, L"simpleQR.State"));
    if (state == nullptr || state->capture == nullptr)
        return;

    PAINTSTRUCT ps{};
    HDC target = BeginPaint(window, &ps);
    HDC back = CreateCompatibleDC(target);
    HBITMAP backBitmap = CreateCompatibleBitmap(target,
        state->capture->width, state->capture->height);
    HGDIOBJ previous = SelectObject(back, backBitmap);

    HDC source = CreateCompatibleDC(target);
    if (state->dimBitmap != nullptr)
    {
        HGDIOBJ previousDim = SelectObject(source, state->dimBitmap);
        BitBlt(back, 0, 0, state->capture->width, state->capture->height,
            source, 0, 0, SRCCOPY);
        SelectObject(source, previousDim);
    }

    HGDIOBJ previousSource = SelectObject(source, state->capture->hBitmap);
    if (state->dimBitmap == nullptr)
    {
        PatBlt(back, 0, 0, state->capture->width, state->capture->height, BLACKNESS);
        BLENDFUNCTION blend{};
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 140;
        AlphaBlend(back, 0, 0, state->capture->width, state->capture->height,
            source, 0, 0, state->capture->width, state->capture->height, blend);
    }

    if (state->dragging)
    {
        RECT selection{
            (std::min)(state->start.x, state->current.x),
            (std::min)(state->start.y, state->current.y),
            (std::max)(state->start.x, state->current.x),
            (std::max)(state->start.y, state->current.y)};
        if (selection.right > selection.left && selection.bottom > selection.top)
        {
            const int width = selection.right - selection.left;
            const int height = selection.bottom - selection.top;
            BitBlt(back, selection.left, selection.top, width, height,
                source, selection.left, selection.top, SRCCOPY);

            HPEN pen = CreatePen(PS_SOLID, 2, RGB(0, 120, 215));
            HGDIOBJ previousPen = SelectObject(back, pen);
            HGDIOBJ previousBrush = SelectObject(back, GetStockObject(NULL_BRUSH));
            Rectangle(back, selection.left, selection.top, selection.right, selection.bottom);
            SelectObject(back, previousBrush);
            SelectObject(back, previousPen);
            DeleteObject(pen);
        }
    }

    BitBlt(target, 0, 0, state->capture->width, state->capture->height,
        back, 0, 0, SRCCOPY);

    SelectObject(source, previousSource);
    DeleteDC(source);
    SelectObject(back, previous);
    DeleteObject(backBitmap);
    DeleteDC(back);
    EndPaint(window, &ps);
}

POINT screenToCapture(POINT point, const ScreenCapture& capture)
{
    return {point.x - capture.originX, point.y - capture.originY};
}

LRESULT CALLBACK overlayProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* state = static_cast<OverlayState*>(GetPropW(window, L"simpleQR.State"));
    switch (message)
    {
    case WM_LBUTTONDOWN:
        if (state != nullptr)
        {
            state->dragging = true;
            POINT point{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            ClientToScreen(window, &point);
            state->start = screenToCapture(point, *state->capture);
            state->current = state->start;
            SetCapture(window);
            InvalidateRect(window, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (state != nullptr && state->dragging)
        {
            POINT point{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            ClientToScreen(window, &point);
            state->current = screenToCapture(point, *state->capture);
            const LONG widthLimit = state->capture->width;
            const LONG heightLimit = state->capture->height;
            state->current.x = static_cast<LONG>((std::max)(static_cast<LONG>(0),
                (std::min)(static_cast<LONG>(state->current.x), widthLimit)));
            state->current.y = static_cast<LONG>((std::max)(static_cast<LONG>(0),
                (std::min)(static_cast<LONG>(state->current.y), heightLimit)));
            InvalidateRect(window, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (state != nullptr && state->dragging)
        {
            state->dragging = false;
            ReleaseCapture();
            RECT selection{
                (std::min)(state->start.x, state->current.x),
                (std::min)(state->start.y, state->current.y),
                (std::max)(state->start.x, state->current.x),
                (std::max)(state->start.y, state->current.y)};
            if (selection.right - selection.left >= 8 &&
                selection.bottom - selection.top >= 8)
            {
                state->result = selection;
            }
            else
            {
                state->result = std::nullopt;
            }
            PostMessageW(window, WM_APP + 1, 0, 0);
        }
        return 0;
    case WM_RBUTTONDOWN:
        if (state != nullptr)
            state->result = std::nullopt;
        if (message == WM_RBUTTONDOWN)
            PostMessageW(window, WM_APP + 1, 0, 0);
        return 0;
    case WM_CAPTURECHANGED:
        if (state != nullptr && state->dragging)
        {
            state->dragging = false;
            state->result = std::nullopt;
            PostMessageW(window, WM_APP + 1, 0, 0);
        }
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
        {
            if (state != nullptr)
                state->result = std::nullopt;
            PostMessageW(window, WM_APP + 1, 0, 0);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paintOverlay(window);
        return 0;
    case WM_APP + 1:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        return 0;
    default:
        return DefWindowProcW(window, message, wParam, lParam);
    }
}
}

std::optional<RECT> selectScreenRegion(HWND, const ScreenCapture& capture)
{
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = overlayProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    windowClass.lpszClassName = kOverlayClass;
    windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    RegisterClassExW(&windowClass);

    OverlayState state;
    state.capture = &capture;
    state.dimBitmap = createDimmedBitmap(capture);

    HWND window = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kOverlayClass,
        L"simpleQR",
        WS_POPUP,
        capture.originX,
        capture.originY,
        capture.width,
        capture.height,
        nullptr,
        nullptr,
        windowClass.hInstance,
        nullptr);
    if (window == nullptr)
    {
        if (state.dimBitmap != nullptr)
            DeleteObject(state.dimBitmap);
        UnregisterClassW(kOverlayClass, windowClass.hInstance);
        return std::nullopt;
    }

    SetPropW(window, L"simpleQR.State", &state);
    ShowWindow(window, SW_SHOWNOACTIVATE);
    SetWindowPos(window, HWND_TOPMOST, capture.originX, capture.originY,
        capture.width, capture.height, SWP_SHOWWINDOW);
    SetForegroundWindow(window);

    MSG message{};
    while (IsWindow(window) &&
        GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (state.dimBitmap != nullptr)
        DeleteObject(state.dimBitmap);
    RemovePropW(window, L"simpleQR.State");
    UnregisterClassW(kOverlayClass, windowClass.hInstance);
    return state.result;
}
