#pragma once
#include <cstdint>
#include <optional>
#include <string>

std::optional<std::string> decodeQr(
    const std::uint8_t* gray,
    int width,
    int height);
