#include "capture.h"
#define WIN32_LEAN_AND_MEAN
#include "capture.h"

#include <algorithm>
#include <utility>

ScreenCapture::~ScreenCapture()
{
    if (hBitmap != nullptr)
    {
        DeleteObject(hBitmap);
        hBitmap = nullptr;
        pixels = nullptr;
    }
}

ScreenCapture::ScreenCapture(ScreenCapture&& other) noexcept
    : originX(std::exchange(other.originX, 0))
    , originY(std::exchange(other.originY, 0))
    , width(std::exchange(other.width, 0))
    , height(std::exchange(other.height, 0))
    , hBitmap(std::exchange(other.hBitmap, nullptr))
    , pixels(std::exchange(other.pixels, nullptr))
{
}

ScreenCapture& ScreenCapture::operator=(ScreenCapture&& other) noexcept
{
    if (this != &other)
    {
        if (hBitmap != nullptr)
        {
            DeleteObject(hBitmap);
        }

        originX = std::exchange(other.originX, 0);
        originY = std::exchange(other.originY, 0);
        width = std::exchange(other.width, 0);
        height = std::exchange(other.height, 0);
        hBitmap = std::exchange(other.hBitmap, nullptr);
        pixels = std::exchange(other.pixels, nullptr);
    }
    return *this;
}

std::optional<ScreenCapture> captureVirtualScreen()
{
    const int originX = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int originY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    if (width <= 0 || height <= 0)
    {
        return std::nullopt;
    }

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(bitmapInfo.bmiHeader);
    bitmapInfo.bmiHeader.biWidth = width;
    bitmapInfo.bmiHeader.biHeight = -height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    void* pixelData = nullptr;
    HDC screenDc = GetDC(nullptr);
    if (screenDc == nullptr)
    {
        return std::nullopt;
    }

    HDC memoryDc = CreateCompatibleDC(screenDc);
    if (memoryDc == nullptr)
    {
        ReleaseDC(nullptr, screenDc);
        return std::nullopt;
    }

    HBITMAP bitmap = CreateDIBSection(
        screenDc,
        &bitmapInfo,
        DIB_RGB_COLORS,
        &pixelData,
        nullptr,
        0);
    if (bitmap == nullptr || pixelData == nullptr)
    {
        if (bitmap != nullptr)
        {
            DeleteObject(bitmap);
        }
        DeleteDC(memoryDc);
        ReleaseDC(nullptr, screenDc);
        return std::nullopt;
    }

    HGDIOBJ previousBitmap = SelectObject(memoryDc, bitmap);
    if (previousBitmap == nullptr)
    {
        DeleteObject(bitmap);
        DeleteDC(memoryDc);
        ReleaseDC(nullptr, screenDc);
        return std::nullopt;
    }

    const BOOL copied = BitBlt(
        memoryDc,
        0,
        0,
        width,
        height,
        screenDc,
        originX,
        originY,
        SRCCOPY | CAPTUREBLT);

    SelectObject(memoryDc, previousBitmap);
    DeleteDC(memoryDc);
    ReleaseDC(nullptr, screenDc);

    if (copied == FALSE)
    {
        DeleteObject(bitmap);
        return std::nullopt;
    }

    ScreenCapture capture;
    capture.originX = originX;
    capture.originY = originY;
    capture.width = width;
    capture.height = height;
    capture.hBitmap = bitmap;
    capture.pixels = static_cast<std::uint32_t*>(pixelData);
    return capture;
}

std::vector<std::uint8_t> cropToGrayscale(
    const ScreenCapture& capture,
    RECT selection,
    int& outWidth,
    int& outHeight)
{
    outWidth = 0;
    outHeight = 0;

    if (capture.pixels == nullptr || capture.width <= 0 || capture.height <= 0)
    {
        return {};
    }

    if (selection.left > selection.right)
    {
        std::swap(selection.left, selection.right);
    }
    if (selection.top > selection.bottom)
    {
        std::swap(selection.top, selection.bottom);
    }

    selection.left = std::clamp(selection.left, 0, capture.width);
    selection.right = std::clamp(selection.right, 0, capture.width);
    selection.top = std::clamp(selection.top, 0, capture.height);
    selection.bottom = std::clamp(selection.bottom, 0, capture.height);

    outWidth = selection.right - selection.left;
    outHeight = selection.bottom - selection.top;
    if (outWidth <= 0 || outHeight <= 0)
    {
        outWidth = 0;
        outHeight = 0;
        return {};
    }

    std::vector<std::uint8_t> grayscale;
    grayscale.reserve(static_cast<std::size_t>(outWidth) *
        static_cast<std::size_t>(outHeight));

    for (int y = selection.top; y < selection.bottom; ++y)
    {
        const std::uint32_t* row = capture.pixels +
            static_cast<std::size_t>(y) * static_cast<std::size_t>(capture.width);

        for (int x = selection.left; x < selection.right; ++x)
        {
            const std::uint32_t pixel = row[x];
            const unsigned red = (pixel >> 16) & 0xFFu;
            const unsigned green = (pixel >> 8) & 0xFFu;
            const unsigned blue = pixel & 0xFFu;
            grayscale.push_back(static_cast<std::uint8_t>(
                (77u * red + 150u * green + 29u * blue) >> 8));
        }
    }

    return grayscale;
}
