#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "capture.h"

#include <optional>

std::optional<RECT> selectScreenRegion(HWND owner, const ScreenCapture& capture);
