#pragma once
﻿#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <optional>
#include <vector>

struct ScreenCapture
{
    int originX = 0;
    int originY = 0;
    int width = 0;
    int height = 0;
    HBITMAP hBitmap = nullptr;
    std::uint32_t* pixels = nullptr;

    ScreenCapture() = default;
    ~ScreenCapture();

    ScreenCapture(const ScreenCapture&) = delete;
    ScreenCapture& operator=(const ScreenCapture&) = delete;
    ScreenCapture(ScreenCapture&& other) noexcept;
    ScreenCapture& operator=(ScreenCapture&& other) noexcept;
};

std::optional<ScreenCapture> captureVirtualScreen();

std::vector<std::uint8_t> cropToGrayscale(
    const ScreenCapture& capture,
    RECT selection,
    int& outWidth,
    int& outHeight);
