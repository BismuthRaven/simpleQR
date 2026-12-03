#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>

bool isSafeHttpUri(const std::wstring& text);
void showResultUi(const std::wstring& text, RECT selection);
void showNoQrUi(RECT selection);
